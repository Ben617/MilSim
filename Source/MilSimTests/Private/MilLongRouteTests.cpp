#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilSurfaceSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilNavigationUtils.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"
#include "NavigationSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Frage des Benutzers (2026-11-10): "Funktioniert jetzt das Pathfinding ueber lange Strecken mit Hindernissen?"
// Gemessen wird nicht der Plan allein, sondern der **gelaufene** Weg: eine Gruppe zu Fuss und eine aufgesessene
// Gruppe legen in einer erzeugten Welt 1,5 km zurueck, quer durch eine Ortschaft. Die Strecke wird so gewaehlt,
// dass der grobe Plan durch moeglichst viele Gebaeude fuehrt (schlimmster Fall). Zahlen: Strecke im Inneren
// von Gebaeuden, Strecke im offenen Wasser, Abstand zum Ziel am Ende.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLongRouteTest, "MilSim.Game.Integration.LongRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	struct FFootprint
	{
		FVector2D Center = FVector2D::ZeroVector;
		FVector2D Half = FVector2D::ZeroVector;
		float Yaw = 0.f;
	};

	struct FLongRouteState
	{
		TArray<FFootprint> Buildings;
		TArray<FVector2D> Crossings;
		FVector Start = FVector::ZeroVector;
		FVector Goal = FVector::ZeroVector;
		bool bRoute = false;
		// laufende Messung
		TArray<FMilUnitId> Units;
		TArray<FMilVehicleId> Vehicles;
		TArray<FVector> Last;
		double InsideCm = 0.0;
		double WetCm = 0.0;
		double WalkedCm = 0.0;
		double PhaseStart = 0.0;
		double LastNavOk = 0.0;
		int32 Steps = 0;
		int32 Waits = 0;
		double LastReport = 0.0;
	};

	bool InsideBuilding(const FLongRouteState& State, const FVector& At, float Shrink)
	{
		for (const FFootprint& B : State.Buildings)
		{
			const FVector2D Local = (FVector2D(At.X, At.Y) - B.Center).GetRotated(-B.Yaw);
			if (FMath::Abs(Local.X) < B.Half.X - Shrink && FMath::Abs(Local.Y) < B.Half.Y - Shrink)
			{
				return true;
			}
		}
		return false;
	}

	bool OpenWater(const FLongRouteState& State, UMilSurfaceSubsystem& Surfaces, const FVector& At)
	{
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		if (Surfaces.GetSurfaceAt(At) != Water)
		{
			return false;
		}
		for (const FVector2D& C : State.Crossings)
		{
			if (FVector2D::Distance(C, FVector2D(At.X, At.Y)) < 6000.f)
			{
				return false;
			}
		}
		return true;
	}

	// Strecke eines Linienzugs im Inneren von Gebaeuden (alle 50 cm abgetastet)
	double InsideLength(const FLongRouteState& State, const FVector& From, const TArray<FVector>& Path)
	{
		double Inside = 0.0;
		FVector Last = From;
		for (const FVector& Point : Path)
		{
			const double Length = FVector::Dist2D(Last, Point);
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 50.0));
			for (int32 k = 1; k <= Steps; ++k)
			{
				Inside += InsideBuilding(State, FMath::Lerp(Last, Point, static_cast<float>(k) / Steps), 50.f) ? Length / Steps : 0.0;
			}
			Last = Point;
		}
		return Inside;
	}

	TArray<FVector> Positions(UWorld* W, const FLongRouteState& State)
	{
		TArray<FVector> Out;
		if (!State.Vehicles.IsEmpty())
		{
			const FMilVehicleStore& VStore = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
			for (const FMilVehicleId V : State.Vehicles)
			{
				Out.Add(VStore.FindTransform(V)->Location);
			}
			return Out;
		}
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		for (const FMilUnitId U : State.Units)
		{
			Out.Add(Store.FindTransform(U)->Location);
		}
		return Out;
	}

	FVector Centroid(const TArray<FVector>& Points)
	{
		FVector Sum = FVector::ZeroVector;
		for (const FVector& P : Points) { Sum += P; }
		return Points.IsEmpty() ? Sum : Sum / Points.Num();
	}

	void Measure(UWorld* W, FLongRouteState& State)
	{
		UMilSurfaceSubsystem* Surfaces = W->GetSubsystem<UMilSurfaceSubsystem>();
		const TArray<FVector> Now = Positions(W, State);
		const float Shrink = State.Vehicles.IsEmpty() ? 50.f : 0.f;
		for (int32 k = 0; k < Now.Num() && k < State.Last.Num(); ++k)
		{
			const double Moved = FVector::Dist2D(State.Last[k], Now[k]);
			State.WalkedCm += Moved;
			State.InsideCm += InsideBuilding(State, Now[k], Shrink) ? Moved : 0.0;
			State.WetCm += OpenWater(State, *Surfaces, Now[k]) ? Moved : 0.0;
		}
		State.Last = Now;
	}

	// Ein Abschnitt "bewegen bis zur Ankunft": Die Simulation laeuft so schnell, wie das Navmesh um die Truppe
	// nachkommt (es entsteht asynchron um die Rufer; im Spiel hat es dafuer die Echtzeit).
	bool Advance(UWorld* W, FLongRouteState& State, const FVector& Target, double MaxWallSeconds)
	{
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
		const double Now = FPlatformTime::Seconds();
		if (State.PhaseStart <= 0.0)
		{
			State.PhaseStart = Now;
			State.LastNavOk = Now;
			State.Last = Positions(W, State);
		}
		const FVector Center = Centroid(State.Last);
		if (FVector::Dist2D(Center, Target) < 3000.f || Now - State.PhaseStart > MaxWallSeconds || State.Steps > 90000)
		{
			return true;
		}
		const FVector Ahead = Center + (Target - Center).GetSafeNormal2D() * 15000.f;
		FNavLocation Projected;
		const bool bNav = Navigation && Navigation->ProjectPointToNavigation(Ahead, Projected, FVector(3000.f, 3000.f, 2000.f));
		if (bNav)
		{
			State.LastNavOk = Now;
		}
		else if (Now - State.LastNavOk < 3.0)
		{
			++State.Waits;
			Simulation->RunStepsImmediately(1);	// die Rufer muessen weiter gepflegt werden
			++State.Steps;
			Measure(W, State);
			return false;
		}
		for (int32 k = 0; k < 10; ++k)
		{
			Simulation->RunStepsImmediately(1);
			++State.Steps;
			Measure(W, State);
		}
		return false;
	}

	void BeginPhase(FLongRouteState& State)
	{
		State.Last.Reset();
		State.InsideCm = State.WetCm = State.WalkedCm = 0.0;
		State.PhaseStart = State.LastNavOk = 0.0;
		State.Steps = State.Waits = 0;
	}
}

bool FMilLongRouteTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	const TSharedRef<FLongRouteState> State = MakeShared<FLongRouteState>();
	const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

	// 1) Welt, Strecke, Plan
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Blue]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* Worlds = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilSurfaceSubsystem* Surfaces = W ? W->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		if (!Worlds || !Surfaces || !Commands)
		{
			return false;
		}
		FMilWorldGenSetup Setup;
		Setup.SettlementsPerSqKm = 0.8f;
		FMilWorldGenReport Report;
		FString Reason;
		if (!TestTrue(FString::Printf(TEXT("Welt erzeugt (%s)"), *Reason),
			Worlds->GenerateAndBuild(MilSim::Scenario::MakeGenParams(Setup), &Report, &Reason)))
		{
			return true;
		}
		const UMilWorldDescription* Description = Worlds->GetDescription();
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		for (const FMilWorldStructure& Entry : Description->Structures)
		{
			const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
			if (!Definition)
			{
				continue;
			}
			if (Definition->BridgeLoadTons > 0.f || Definition->bFord)
			{
				State->Crossings.Add(Entry.Location);
			}
			else if (Definition->Height >= 200.f && FMath::Min(Definition->HalfExtent.X, Definition->HalfExtent.Y) >= 250.f)
			{
				State->Buildings.Add({ Entry.Location, Definition->HalfExtent, Entry.Yaw });
			}
		}
		AddInfo(FString::Printf(TEXT("Welt %.0f x %.0f m: %d Gebaeude, %d Uebergaenge, Navmesh um Rufer %s"),
			Description->HeightField.SizeCm().X / 100.f, Description->HeightField.SizeCm().Y / 100.f,
			State->Buildings.Num(), State->Crossings.Num(), Worlds->UsesNavInvokers() ? TEXT("an") : TEXT("aus")));
		if (!TestTrue(TEXT("die Welt hat Gebaeude"), !State->Buildings.IsEmpty()))
		{
			return true;
		}
		auto Raise = [&](const FVector2D& At) { return FVector(At.X, At.Y, Worlds->GetHeightAt(FVector(At.X, At.Y, 0.f))); };
		auto Usable = [&](const FVector& At)
		{
			// Auch kein Sumpf: Radfahrzeuge kommen dort nicht hinein (2026-11-13: mit der neuen Welt lag ein Ziel im
			// Sumpf - die Infanterie kam an, die Jeeps hielten zu Recht 68 m davor)
			static const FGameplayTag Mud = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"), false);
			return Description->Contains(At) && Surfaces->GetSurfaceAt(At) != Water && Surfaces->GetSurfaceAt(At) != Mud
				&& !InsideBuilding(*State, At, -500.f);
		};
		// Schlimmster Fall: die Strecke, deren grober Plan am laengsten durch Gebaeude fuehrt
		double Worst = -1.0;
		constexpr float Reach = 75000.f;	// 750 m zu jeder Seite = 1,5 km, also ueber der Schwelle der Fernwegplanung
		for (int32 b = 0; b < State->Buildings.Num() && b < 60; ++b)
		{
			for (int32 d = 0; d < 4; ++d)
			{
				const FVector2D Dir = FVector2D(1.f, 0.f).GetRotated(d * 45.f);
				const FVector From = Raise(State->Buildings[b].Center - Dir * Reach);
				const FVector To = Raise(State->Buildings[b].Center + Dir * Reach);
				if (!Usable(From) || !Usable(To))
				{
					continue;
				}
				// Nur Strecken, die die Grobplanung ueberhaupt verbinden kann (Kuesten und Fluesse ohne Uebergang
				// trennen sonst Start und Ziel - geprueft wird hier das Verhalten in Orten, nicht die Erreichbarkeit)
				TArray<FVector> Probe;
				if (!Worlds->FindCoarsePath(From, To, 25.f, Probe))
				{
					continue;
				}
				TArray<FVector> Plan;
				Commands->BuildPath(From, To, Plan);
				const double Inside = InsideLength(*State, From, Plan);
				if (Inside > Worst)
				{
					Worst = Inside;
					State->Start = From;
					State->Goal = To;
					State->bRoute = true;
				}
			}
		}
		if (!TestTrue(TEXT("eine Strecke durch eine Ortschaft gefunden"), State->bRoute))
		{
			return true;
		}
		TArray<FVector> Plan;
		Commands->BuildPath(State->Start, State->Goal, Plan);
		AddInfo(FString::Printf(TEXT("Strecke %.0f m Luftlinie; Plan beim Befehl: %d Wegpunkte, %.0f m im Inneren von Gebaeuden; Luftlinie: %.0f m"),
			FVector::Dist2D(State->Start, State->Goal) / 100.f, Plan.Num(), Worst / 100.f,
			InsideLength(*State, State->Start, { State->Goal }) / 100.f));
		return true;
	}));

	// Ein Durchgang: aufstellen, Navmesh abwarten, (aufsitzen,) marschieren, messen
	auto AddRun = [this, State, Blue](const TCHAR* TemplatePath, bool bMounted, bool bReverse)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Blue, TemplatePath, bMounted, bReverse]()
		{
			UWorld* W = AutomationCommon::GetAnyGameWorld();
			if (!State->bRoute)
			{
				return true;
			}
			UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
			UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TemplatePath);
			if (!TestNotNull(TEXT("Gliederung geladen"), Template))
			{
				State->bRoute = false;
				return true;
			}
			const FVector From = bReverse ? State->Goal : State->Start;
			const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, From), 250.f);
			Simulation->RunStepsImmediately(2);
			State->Units.Reset();
			State->Vehicles.Reset();
			Orgs->GetModel().CollectUnitsRecursive(Org, State->Units);
			if (bMounted)
			{
				State->Vehicles = Orgs->GetModel().FindOrg(Org)->Vehicles;
			}
			BeginPhase(*State);
			State->LastReport = 0.0;
			return true;
		}));
		// Navmesh am Start abwarten (Wanduhr)
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, bReverse]()
		{
			UWorld* W = AutomationCommon::GetAnyGameWorld();
			if (!State->bRoute)
			{
				return true;
			}
			if (State->PhaseStart <= 0.0)
			{
				State->PhaseStart = FPlatformTime::Seconds();
			}
			UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
			FNavLocation Projected;
			const FVector From = bReverse ? State->Goal : State->Start;
			W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(1);
			const double Waited = FPlatformTime::Seconds() - State->PhaseStart;
			FVector ForVehicle;
			const bool bInfantry = Navigation && Navigation->ProjectPointToNavigation(From, Projected, FVector(500.f, 500.f, 1000.f));
			const bool bVehicle = MilSim::Navigation::ProjectForAgent(W, From, 150.f, 250.f, ForVehicle, FVector(500.f, 500.f, 1000.f));
			if (Waited - State->LastReport > 15.0 || (bInfantry && bVehicle))
			{
				State->LastReport = Waited;
				AddInfo(FString::Printf(TEXT("Navmesh am Start nach %.0f s: Infanterie %s, Fahrzeug %s; offene Bauauftraege %d, laufend %d"),
					Waited, bInfantry ? TEXT("ja") : TEXT("nein"), bVehicle ? TEXT("ja") : TEXT("nein"),
					Navigation ? Navigation->GetNumRemainingBuildTasks() : -1, Navigation ? Navigation->GetNumRunningBuildTasks() : -1));
			}
			if (bInfantry && bVehicle)
			{
				return true;
			}
			if (Waited > 400.0)
			{
				AddError(TEXT("am Start entstand in 400 s kein Navmesh"));
				State->bRoute = false;
				return true;
			}
			return false;
		}));
		if (bMounted)
		{
			ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Blue]()
			{
				UWorld* W = AutomationCommon::GetAnyGameWorld();
				if (!State->bRoute)
				{
					return true;
				}
				FMilCommandRequest Request;
				Request.IssuerFaction = Blue;
				Request.CommandType = MilSimTags::Command_Mount;
				Request.Units = State->Units;
				W->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
				const UMilCrewSubsystem* Crew = W->GetSubsystem<UMilCrewSubsystem>();
				UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
				int32 Mounted = 0;
				for (int32 Steps = 0; Steps < 1500 && Mounted < State->Units.Num(); ++Steps)
				{
					Simulation->RunStepsImmediately(1);
					Mounted = 0;
					for (const FMilUnitId U : State->Units) { Mounted += Crew->IsMounted(U) ? 1 : 0; }
				}
				TestEqual(TEXT("aufgesessen"), Mounted, State->Units.Num());
				return true;
			}));
		}
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Blue, bReverse]()
		{
			UWorld* W = AutomationCommon::GetAnyGameWorld();
			if (!State->bRoute)
			{
				return true;
			}
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Move;
			Request.Units = State->Units;
			Request.TargetLocation = bReverse ? State->Start : State->Goal;
			TestTrue(TEXT("Marschbefehl angenommen"), W->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request).IsAccepted());
			W->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(2);
			for (const FMilVehicleId V : State->Vehicles)
			{
				const FMilVehicleStore& VStore = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
				const FMilVehicleMotion* Motion = VStore.FindMotion(V);
				FString Points;
				FVector Last = VStore.FindTransform(V)->Location;
				for (const FVector& P : Motion->Waypoints)
				{
					Points += FString::Printf(TEXT(" %.0f"), FVector::Dist2D(Last, P) / 100.f);
					Last = P;
				}
				AddInfo(FString::Printf(TEXT("  Fahrzeug %s nach dem Befehl: %d Wegpunkte, Abschnitte in m:%s; Ende %.0f m vor dem Ziel"),
					*V.ToString(), Motion->Waypoints.Num(), *Points, FVector::Dist2D(Last, Request.TargetLocation) / 100.f));
			}
			BeginPhase(*State);
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, bMounted, bReverse]()
		{
			UWorld* W = AutomationCommon::GetAnyGameWorld();
			if (!State->bRoute)
			{
				return true;
			}
			const FVector Target = bReverse ? State->Start : State->Goal;
			if (!Advance(W, *State, Target, 420.0))
			{
				return false;
			}
			const int32 Count = FMath::Max(1, State->Last.Num());
			const double Rest = FVector::Dist2D(Centroid(State->Last), Target);
			const TCHAR* Who = bMounted ? TEXT("Fahrzeuge") : TEXT("Infanterie");
			AddInfo(FString::Printf(TEXT("%s: %d Schritte (%d Wartetakte auf das Navmesh), je Element %.0f m gelaufen, %.1f m in Gebaeuden, %.1f m im offenen Wasser, Rest zum Ziel %.0f m"),
				Who, State->Steps, State->Waits, State->WalkedCm / Count / 100.f, State->InsideCm / Count / 100.f,
				State->WetCm / Count / 100.f, Rest / 100.f));
			if (bMounted)
			{
				// Diagnose: wo steht jedes Fahrzeug, und was hat es noch vor?
				const FMilVehicleStore& VStore = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
				UMilSurfaceSubsystem* Surfaces = W->GetSubsystem<UMilSurfaceSubsystem>();
				for (const FMilVehicleId V : State->Vehicles)
				{
					const FMilVehicleTransform* Transform = VStore.FindTransform(V);
					const FMilVehicleMotion* Motion = VStore.FindMotion(V);
					FVector OnNav;
					const bool bNav = MilSim::Navigation::ProjectForAgent(W, Transform->Location, 150.f, 250.f, OnNav, FVector(300.f, 300.f, 500.f));
					const bool bHasNext = Motion->Waypoints.IsValidIndex(Motion->NextWaypoint);
					// Was liegt voraus (Richtung Ziel, 10 und 20 m)? Wasser, Steigung, Uebergang
					if (const UMilWorldSubsystem* Worlds = W->GetSubsystem<UMilWorldSubsystem>(); Worlds && Worlds->GetDescription())
					{
						const UMilWorldDescription* D = Worlds->GetDescription();
						const FVector Dir = ((State->Goal - Transform->Location) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
						FString Ahead;
						for (const float Dist : { 0.f, 1000.f, 2000.f, 3000.f })
						{
							const FVector P = Transform->Location + Dir * Dist;
							Ahead += FString::Printf(TEXT(" [%.0f m: %s, %.0f Grad, Tiefe %.0f]"), Dist / 100.f, *D->SurfaceAt(P).ToString(),
								D->SlopeDegreesAt(P), D->WaterDepthAt(P));
						}
						AddInfo(FString::Printf(TEXT("  Fahrzeug %s bei %s, Ziel %s, voraus:%s"), *V.ToString(), *Transform->Location.ToCompactString(),
							*State->Goal.ToCompactString(), *Ahead));
					}
					AddInfo(FString::Printf(TEXT("  Fahrzeug %s: %.0f m vor dem Ziel, Tempo %.0f cm/s (Soll %.0f), Wegpunkt %d/%d%s, Untergrund %s, Navmesh %s, im Gebaeude %s, folgt %s"),
						*V.ToString(), FVector::Dist2D(Transform->Location, Target) / 100.f, Motion->Speed, Motion->DesiredSpeed,
						Motion->NextWaypoint, Motion->Waypoints.Num(),
						bHasNext ? *FString::Printf(TEXT(" (naechster in %.0f m)"), FVector::Dist2D(Transform->Location, Motion->Waypoints[Motion->NextWaypoint]) / 100.f) : TEXT(""),
						*Surfaces->GetSurfaceAt(Transform->Location).ToString(), bNav ? TEXT("ja") : TEXT("nein"),
						InsideBuilding(*State, Transform->Location, 0.f) ? TEXT("ja") : TEXT("nein"),
						Motion->FollowVehicle.IsValid() ? *Motion->FollowVehicle.ToString() : TEXT("-")));
					// Was liegt auf der Geraden zum Ziel? (Wasser, Steigung gegen die Grenze des Fahrzeugs)
					UMilWorldSubsystem* Worlds = W->GetSubsystem<UMilWorldSubsystem>();
					static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
					float MaxSlope = 0.f, FirstWater = -1.f;
					for (float D = 0.f; D <= 3000.f; D += 100.f)
					{
						const FVector At = Transform->Location + (Target - Transform->Location).GetSafeNormal2D() * D;
						MaxSlope = FMath::Max(MaxSlope, Worlds->GetSlopeDegreesAt(At));
						if (FirstWater < 0.f && Surfaces->GetSurfaceAt(At) == Water)
						{
							FirstWater = D;
						}
					}
					AddInfo(FString::Printf(TEXT("    voraus (30 m Richtung Ziel): groesste Steigung %.1f Grad (Fahrzeug darf %.1f), Wasser %s"),
						MaxSlope, VStore.FindDefinition(V)->Movement.MaxSlopeDegrees,
						FirstWater >= 0.f ? *FString::Printf(TEXT("ab %.0f m"), FirstWater / 100.f) : TEXT("keins")));
				}
			}
			TestTrue(FString::Printf(TEXT("%s am Ziel (Rest %.0f m)"), Who, Rest / 100.f), Rest < 6000.0);
			TestTrue(FString::Printf(TEXT("%s nicht durch Gebaeude (%.1f m je Element)"), Who, State->InsideCm / Count / 100.f),
				State->InsideCm / Count < 300.0);
			TestTrue(FString::Printf(TEXT("%s nicht durch offenes Wasser (%.1f m je Element)"), Who, State->WetCm / Count / 100.f),
				State->WetCm / Count < 1000.0);
			return true;
		}));
	};
	AddRun(TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"), false, false);
	AddRun(TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadMot.DA_Org_SquadMot"), true, false);

	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
