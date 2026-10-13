#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilFormationSubsystem.h"
#include "MilFormationTrail.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleList.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Korrekturen K-M1: Spur des Ankers und Plaetze in Spur-Koordinaten (Nachfolgerprinzip)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationTrailTest, "MilSim.Core.Corrections.FormationTrail",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationTrailTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	// Vorbelegung: gerade Spur hinter dem Anker (Blick +X) -> Platz 5 m dahinter, 2 m rechts
	FTrail Trail;
	Trail.Reset(FVector::ZeroVector, 0.f);
	FVector Slot = TrailSlot(Trail, FVector::ZeroVector, FVector2D(-500.f, 200.f));
	TestTrue(FString::Printf(TEXT("Gerade: 5 m hinten, 2 m rechts (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(-500.f, 200.f, 0.f), 1.f));
	// Elemente vor dem Anker: geradlinig in Laufrichtung
	Slot = TrailSlot(Trail, FVector::ZeroVector, FVector2D(300.f, -100.f));
	TestTrue(TEXT("Vor dem Anker: in Laufrichtung"), Slot.Equals(FVector(300.f, -100.f, 0.f), 1.f));

	// L-Kurve: 20 m nach +X, dann 10 m nach +Y (Rechtskurve); Anker bei (2000, 1000)
	for (int32 k = 1; k <= 20; ++k) { Trail.Record(FVector(k * 100.f, 0.f, 0.f)); }
	for (int32 k = 1; k <= 10; ++k) { Trail.Record(FVector(2000.f, k * 100.f, 0.f)); }
	const FVector Anchor(2000.f, 1000.f, 0.f);
	Slot = TrailSlot(Trail, Anchor, FVector2D(-500.f, 0.f));
	TestTrue(FString::Printf(TEXT("5 m hinten: auf dem zweiten Schenkel (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(2000.f, 500.f, 0.f), 5.f));
	Slot = TrailSlot(Trail, Anchor, FVector2D(-1500.f, 0.f));
	TestTrue(FString::Printf(TEXT("15 m hinten: auf dem ersten Schenkel, vor der Kurve (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(1500.f, 0.f, 0.f), 5.f));
	Slot = TrailSlot(Trail, Anchor, FVector2D(-1500.f, -300.f));
	TestTrue(FString::Printf(TEXT("15 m hinten, 3 m links: quer zur dortigen Richtung (%s)"), *Slot.ToCompactString()), Slot.Equals(FVector(1500.f, -300.f, 0.f), 5.f));
	// Innenseite der Kurve (rechts = +Y bei Fahrt +X): Querversatz auf den Kurvenradius begrenzt
	const FVector Inner = TrailSlot(Trail, Anchor, FVector2D(-1000.f, 2000.f));
	const FVector Outer = TrailSlot(Trail, Anchor, FVector2D(-1000.f, -2000.f));
	const float InnerOffset = static_cast<float>(FVector::Dist2D(Inner, TrailSlot(Trail, Anchor, FVector2D(-1000.f, 0.f))));
	const float OuterOffset = static_cast<float>(FVector::Dist2D(Outer, TrailSlot(Trail, Anchor, FVector2D(-1000.f, 0.f))));
	TestTrue(FString::Printf(TEXT("Innen begrenzt (%.0f cm), aussen voll (%.0f cm)"), InnerOffset, OuterOffset), InnerOffset < 1900.f && FMath::IsNearlyEqual(OuterOffset, 2000.f, 5.f));
	// Hinter dem Spurende geradlinig verlaengert
	FVector Location, Direction;
	Trail.Sample(Anchor, 100000.f, Location, Direction);
	TestTrue(TEXT("Hinter dem Spurende: Richtung bleibt +X"), Direction.Equals(FVector(1.f, 0.f, 0.f), 0.01f));
	// Spur begrenzt
	FTrail Long;
	for (int32 k = 0; k < 1000; ++k) { Long.Record(FVector(k * 100.f, 0.f, 0.f)); }
	TestTrue(TEXT("Spurlaenge begrenzt"), Long.Points.Num() <= FTrail::MaxPoints);
	return true;
}

// K-M1: Zug (Gruppen nebeneinander) laeuft eine 90-Grad-Kurve - die Elemente folgen der Spur, kaum Rueckwaertslaufen, alle kommen an
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationCurveIntegrationTest, "MilSim.Game.Integration.FormationCurve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationCurveIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs()) { if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> PlatoonUnits;
		Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
		auto Submit = [&](const FGameplayTag& Type, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = PlatoonUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};
		// Verbaende nebeneinander (breit), einnehmen lassen; dann 40 m geradeaus und waehrend der Fahrt Ziel 40 m zur Seite (Kurve)
		Submit(MilSimTags::Command_SetFormation, FVector::ZeroVector, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.LineOfUnits")));
		Simulation->RunStepsImmediately(300);
		FVector Start;
		Store.ComputeCentroid(PlatoonUnits, Start);
		Submit(MilSimTags::Command_Move, Start + FVector(4000.f, 0.f, 0.f), FGameplayTag());
		Simulation->RunStepsImmediately(160);
		Submit(MilSimTags::Command_Move, Start + FVector(4000.f, 4000.f, 0.f), FGameplayTag());
		const FMilUnitId Leader = Model.FindOrg(Platoon)->Commander;
		int32 Samples = 0, Backward = 0;
		for (int32 Step = 0; Step < 400; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			const int32 LeaderIndex = Store.IndexOf(Leader);
			const FVector AnchorVelocity = LeaderIndex != INDEX_NONE ? Store.GetMovements()[LeaderIndex].Velocity : FVector::ZeroVector;
			if (AnchorVelocity.SizeSquared2D() < FMath::Square(50.f))
			{
				continue;
			}
			for (const FMilUnitId U : PlatoonUnits)
			{
				const FVector V = Store.GetMovements()[Store.IndexOf(U)].Velocity;
				if (U == Leader || V.SizeSquared2D() < FMath::Square(50.f))
				{
					continue;
				}
				++Samples;
				Backward += FVector::DotProduct(V.GetSafeNormal2D(), AnchorVelocity.GetSafeNormal2D()) < -0.3f ? 1 : 0;
			}
		}
		const float Fraction = Samples > 0 ? static_cast<float>(Backward) / Samples : 0.f;
		TestTrue(FString::Printf(TEXT("Kaum Rueckwaertslaufen in der Kurve (%.1f %% von %d)"), Fraction * 100.f, Samples), Samples > 100 && Fraction < 0.05f);
		Simulation->RunStepsImmediately(600);
		FVector End;
		Store.ComputeCentroid(PlatoonUnits, End);
		TestTrue(FString::Printf(TEXT("Zug angekommen (%.0f m vom Ziel)"), FVector::Dist2D(End, Start + FVector(4000.f, 4000.f, 0.f)) / 100.f),
			FVector::Dist2D(End, Start + FVector(4000.f, 4000.f, 0.f)) < 2000.f);
		int32 Moving = 0;
		for (const FMilUnitId U : PlatoonUnits) { Moving += Store.FindOrderState(U)->State == MilSimTags::UnitState_Moving ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("Nach 30 s laufen noch %d"), Moving));
		Simulation->RunStepsImmediately(1200);
		Moving = 0;
		for (const FMilUnitId U : PlatoonUnits)
		{
			if (Store.FindOrderState(U)->State == MilSimTags::UnitState_Moving)
			{
				++Moving;
				AddInfo(FString::Printf(TEXT("laeuft noch: %s bei %s, Pfad %d"), *U.ToString(), *Store.FindTransform(U)->Location.ToCompactString(),
					Store.FindPath(U) ? Store.FindPath(U)->HasRemainingWaypoints() : -1));
			}
		}
		TestTrue(FString::Printf(TEXT("Alle eingenommen (%d laufen noch)"), Moving), Moving <= 2);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// K-M2: Formationswechsel ohne Gewusel - nebeneinander -> hintereinander -> Block: kurze Wege, kaum Richtungsumkehr, alle schnell eingenommen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationChangeIntegrationTest, "MilSim.Game.Integration.FormationChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationChangeIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs()) { if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> PlatoonUnits;
		Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
		// Platz fuer tiefe Formationen (hintereinander ~150 m): Zug nach Osten verlegen (Navmesh der Testkarte +-100 m)
		{
			FMilCommandRequest Move;
			Move.IssuerFaction = Blue;
			Move.CommandType = MilSimTags::Command_Move;
			Move.Units = PlatoonUnits;
			Move.TargetLocation = FVector(7000.f, 0.f, 0.f);
			Commands->SubmitRequest(Move);
		}
		Simulation->RunStepsImmediately(1200);
		for (const TCHAR* Formation : { TEXT("MilSim.Formation.LineOfUnits"), TEXT("MilSim.Formation.ColumnOfUnits"), TEXT("MilSim.Formation.FileBlock") })
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_SetFormation;
			Request.Units = PlatoonUnits;
			Request.ParameterTag = FGameplayTag::RequestGameplayTag(Formation);
			Commands->SubmitRequest(Request);
			TArray<FVector> Start, Previous, LastVelocity;
			TArray<float> Walked;
			TArray<int32> Reversals;
			for (const FMilUnitId U : PlatoonUnits)
			{
				Start.Add(Store.FindTransform(U)->Location);
				Previous.Add(Start.Last());
				LastVelocity.Add(FVector::ZeroVector);
				Walked.Add(0.f);
				Reversals.Add(0);
			}
			int32 SettledAt = -1;
			for (int32 Step = 0; Step < 2400; ++Step)
			{
				Simulation->RunStepsImmediately(1);
				int32 Moving = 0;
				for (int32 k = 0; k < PlatoonUnits.Num(); ++k)
				{
					const FVector Now = Store.FindTransform(PlatoonUnits[k])->Location;
					const FVector Velocity = (Now - Previous[k]) * FVector(1.f, 1.f, 0.f);
					Walked[k] += static_cast<float>(Velocity.Size());
					if (Velocity.SizeSquared() > FMath::Square(2.f) && LastVelocity[k].SizeSquared() > FMath::Square(2.f)
						&& FVector::DotProduct(Velocity.GetSafeNormal(), LastVelocity[k].GetSafeNormal()) < -0.5f)
					{
						++Reversals[k];
					}
					if (Velocity.SizeSquared() > FMath::Square(2.f)) { LastVelocity[k] = Velocity; }
					Previous[k] = Now;
					Moving += Store.FindOrderState(PlatoonUnits[k])->State == MilSimTags::UnitState_Moving ? 1 : 0;
				}
				if (Moving == 0 && Step > 5) { SettledAt = Step; break; }
			}
			float WorstRatio = 0.f, SumRatio = 0.f;
			int32 MaxReversals = 0, TotalReversals = 0;
			for (int32 k = 0; k < PlatoonUnits.Num(); ++k)
			{
				const float Direct = static_cast<float>(FVector::Dist2D(Start[k], Store.FindTransform(PlatoonUnits[k])->Location));
				WorstRatio = FMath::Max(WorstRatio, Walked[k] / (Direct + 300.f));
				SumRatio += Walked[k] / (Direct + 300.f);
				MaxReversals = FMath::Max(MaxReversals, Reversals[k]);
				TotalReversals += Reversals[k];
			}
			float TotalWalked = 0.f;
			for (const float W : Walked) { TotalWalked += W; }
			AddInfo(FString::Printf(TEXT("%s: eingenommen nach %d Schritten, Weg gesamt %.0f m, Verhaeltnis %.2f, Umkehr %d (max %d)"), Formation, SettledAt,
				TotalWalked / 100.f, WorstRatio, TotalReversals, MaxReversals));
			for (int32 k = 0; k < PlatoonUnits.Num(); ++k)
			{
				if (Reversals[k] >= 5)
				{
					const FMilUnitId U = PlatoonUnits[k];
					const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(U);
					const FMilUnitTransform* A = Slot && Slot->Anchor.IsValid() ? Store.FindTransform(Slot->Anchor) : nullptr;
					const FMilUnitPath* Path = Store.FindPath(U);
					AddInfo(FString::Printf(TEXT("  Umkehr %d: %s@%s Anker %s@%s Versatz %s wp=%d/%d route=%d state=%s"), Reversals[k], *U.ToString(),
						*Store.FindTransform(U)->Location.ToCompactString(), Slot ? *Slot->Anchor.ToString() : TEXT("-"), A ? *A->Location.ToCompactString() : TEXT("-"),
						Slot ? *Slot->Offset.ToString() : TEXT("-"), Path->NextWaypoint, Path->Waypoints.Num(), Path->bFormationRoute ? 1 : 0,
						*Store.FindOrderState(U)->State.ToString()));
				}
			}
			TestTrue(FString::Printf(TEXT("%s: Formation wurde gewechselt (Weg %.0f m)"), Formation, TotalWalked / 100.f), TotalWalked > 2000.f || FCString::Strcmp(Formation, TEXT("MilSim.Formation.LineOfUnits")) == 0);
			TestTrue(FString::Printf(TEXT("%s: alle eingenommen nach %d Schritten"), Formation, SettledAt), SettledAt >= 0 && SettledAt < 2400);
			const float MeanRatio = SumRatio / FMath::Max(1, PlatoonUnits.Num());
			TestTrue(FString::Printf(TEXT("%s: Wege kurz (Mittel %.2f, schlechtestes %.2f x Luftlinie)"), Formation, MeanRatio, WorstRatio), MeanRatio < 1.3f && WorstRatio < 3.f);
			TestTrue(FString::Printf(TEXT("%s: kaum Richtungsumkehr (gesamt %d, hoechstens %d je Soldat)"), Formation, TotalReversals, MaxReversals), MaxReversals <= 3);
			Simulation->RunStepsImmediately(40);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// K-M3: Einsatzregel je Verband mit Vererbung - Unterverbaende ohne eigene Regel folgen, manuell geaenderte behalten ihre
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilROEInheritanceIntegrationTest, "MilSim.Game.Integration.ROEInheritance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilROEInheritanceIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs()) { if (Model.FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> PlatoonUnits;
		Model.CollectUnitsRecursive(Platoon, PlatoonUnits);
		const FMilOrgNode* PlatoonNode = Model.FindOrg(Platoon);
		if (!TestTrue(TEXT("Zug mit mindestens zwei Unterverbaenden"), PlatoonNode && PlatoonNode->Children.Num() >= 2))
		{
			return true;
		}
		TArray<FMilUnitId> SquadA, SquadB;
		Model.CollectUnitsRecursive(PlatoonNode->Children[0], SquadA);
		Model.CollectUnitsRecursive(PlatoonNode->Children[1], SquadB);
		auto Submit = [&](TConstArrayView<FMilUnitId> Selection, const FGameplayTag& ROE)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_SetROE;
			Request.Units = TArray<FMilUnitId>(Selection);
			Request.ParameterTag = ROE;
			Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
		};
		auto CountHold = [&](TConstArrayView<FMilUnitId> Group)
		{
			int32 Hold = 0;
			for (const FMilUnitId U : Group) { Hold += Store.FindCombat(U)->ROE == MilSimTags::ROE_HoldFire ? 1 : 0; }
			return Hold;
		};
		// 1) Zug halten -> alle halten (Unterverbaende uebernehmen)
		Submit(PlatoonUnits, MilSimTags::ROE_HoldFire);
		TestEqual(TEXT("Zug halten: alle halten"), CountHold(PlatoonUnits), PlatoonUnits.Num());
		TestTrue(TEXT("Gruppe B uebernimmt"), Commands->DescribeROE(SquadB[0]).Contains(TEXT("uebernommen")));
		// 2) Gruppe A frei -> nur sie frei
		Submit(SquadA, MilSimTags::ROE_FireAtWill);
		TestEqual(TEXT("Gruppe A frei"), CountHold(SquadA), 0);
		TestEqual(TEXT("Gruppe B haelt weiter"), CountHold(SquadB), SquadB.Num());
		TestTrue(TEXT("Gruppe A hat eigene Regel"), Commands->DescribeROE(SquadA[0]).Contains(TEXT("Verband")));
		// 3) Zug frei, dann halten -> Gruppe A behaelt ihre (frei), Gruppe B folgt
		Submit(PlatoonUnits, MilSimTags::ROE_FireAtWill);
		TestEqual(TEXT("Zug frei: B frei"), CountHold(SquadB), 0);
		Submit(PlatoonUnits, MilSimTags::ROE_HoldFire);
		TestEqual(TEXT("Zug halten: B haelt"), CountHold(SquadB), SquadB.Num());
		TestEqual(TEXT("Zug halten: manuell geaenderte Gruppe A bleibt frei"), CountHold(SquadA), 0);
		// 4) Einzelner Soldat aus B frei -> nur er
		Submit({ SquadB[0] }, MilSimTags::ROE_FireAtWill);
		TestEqual(TEXT("Einzelner Soldat frei"), CountHold(SquadB), SquadB.Num() - 1);
		TestTrue(TEXT("Soldat hat eigene Einstellung"), Commands->DescribeROE(SquadB[0]).Contains(TEXT("eigene")));
		// 5) Uebernehmen fuer Gruppe A und den Soldaten -> folgen dem Zug (halten)
		Submit(SquadA, MilSimTags::ROE_Inherit);
		Submit({ SquadB[0] }, MilSimTags::ROE_Inherit);
		TestEqual(TEXT("Nach Uebernehmen halten alle"), CountHold(PlatoonUnits), PlatoonUnits.Num());
		// 6) Voruebergehende Regel (Taktik/KI) aendert keine eigene Einstellung; Neuberechnung stellt die Verbandsregel her
		FMilCommandRequest Temporary;
		Temporary.IssuerFaction = Blue;
		Temporary.CommandType = MilSimTags::Command_SetROE;
		Temporary.Units = SquadB;
		Temporary.ParameterTag = MilSimTags::ROE_FireAtWill;
		Temporary.bTemporaryROE = true;
		Commands->SubmitRequest(Temporary);
		Simulation->RunStepsImmediately(1);
		TestEqual(TEXT("Voruebergehend frei"), CountHold(SquadB), 0);
		Commands->RefreshROE(SquadB);
		TestEqual(TEXT("Nach Neuberechnung haelt B wieder"), CountHold(SquadB), SquadB.Num());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// K-M4: Verfuegbarkeit der Befehle (nur moegliche Aktionen) und K-M6: Feueranforderung an eine gewaehlte Waffe
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCommandAvailabilityIntegrationTest, "MilSim.Game.Integration.CommandAvailability",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCommandAvailabilityIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs()) { if (Orgs->GetModel().FindOrg(Root)->Faction == Blue) { Platoon = Root; } }
		TArray<FMilUnitId> PlatoonUnits;
		Orgs->GetModel().CollectUnitsRecursive(Platoon, PlatoonUnits);

		// 1) Zug zu Fuss, ohne Steilfeuerwaffe: Bewegen/Haltung/Aufsitzen/Nahkampf ja, Absitzen und Feueranforderung nein
		FGameplayTagContainer Available;
		Commands->GetAvailableCommands(Blue, PlatoonUnits, {}, Available);
		TestTrue(TEXT("Bewegen verfuegbar"), Available.HasTagExact(MilSimTags::Command_Move));
		TestTrue(TEXT("Haltung verfuegbar"), Available.HasTagExact(MilSimTags::Command_SetPosture));
		TestTrue(TEXT("Einsatzregel verfuegbar"), Available.HasTagExact(MilSimTags::Command_SetROE));
		TestTrue(TEXT("Aufsitzen verfuegbar (zu Fuss)"), Available.HasTagExact(MilSimTags::Command_Mount));
		TestTrue(TEXT("Nahkampf verfuegbar"), Available.HasTagExact(MilSimTags::Command_CloseCombat));
		TestTrue(TEXT("Formation verfuegbar (ganzer Zug)"), Available.HasTagExact(MilSimTags::Command_SetFormation));
		TestFalse(TEXT("Absitzen nicht verfuegbar (niemand im Fahrzeug)"), Available.HasTagExact(MilSimTags::Command_Dismount));
		TestFalse(TEXT("Feueranforderung ohne Steilfeuerwaffe nicht verfuegbar"), Available.HasTagExact(MilSimTags::Command_FireMission));
		bool bAnyGrenade = false;
		for (const FMilUnitId U : PlatoonUnits) { bAnyGrenade |= Store.FindCombat(U)->Grenades > 0; }
		TestEqual(TEXT("Handgranate genau dann, wenn jemand Handgranaten hat"), Available.HasTagExact(MilSimTags::Command_Grenade), bAnyGrenade);
		// Einzelner Soldat: keine Formation (kein vollstaendiger Verband)
		Commands->GetAvailableCommands(Blue, { PlatoonUnits.Last() }, {}, Available);
		TestFalse(TEXT("Einzelner Soldat: keine Formation"), Available.HasTagExact(MilSimTags::Command_SetFormation));
		// Fremde Einheiten: nichts
		Commands->GetAvailableCommands(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red")), PlatoonUnits, {}, Available);
		TestTrue(TEXT("Fremde Auswahl: keine Befehle"), Available.IsEmpty());

		// 2) Zwei Moersertrupps: A nah am Ziel, B weiter weg; beide in Rufweite des Zuges
		auto SpawnMortar = [&](const FVector& Location)
		{
			const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamMortar.DA_Org_TeamMortar"));
			TArray<FMilUnitId> Members;
			if (Template)
			{
				const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Location), 250.f);
				Simulation->RunStepsImmediately(2);
				Orgs->GetModel().CollectUnitsRecursive(Team, Members);
			}
			const FMilUnitId* Gunner = Members.FindByPredicate([&](FMilUnitId U)
			{
				const FMilUnitSecondary* S = Store.FindSecondary(U);
				return S && S->Weapon && S->Weapon->Secondary.bIndirect;
			});
			return Gunner ? *Gunner : FMilUnitId();
		};
		const FMilUnitId GunnerA = SpawnMortar(FVector(-15000.f, -3000.f, 0.f));
		const FMilUnitId GunnerB = SpawnMortar(FVector(-18000.f, 3000.f, 0.f));
		if (!TestTrue(TEXT("Zwei Moerserschuetzen"), GunnerA.IsValid() && GunnerB.IsValid()))
		{
			return true;
		}
		Commands->GetAvailableCommands(Blue, PlatoonUnits, {}, Available);
		TestTrue(TEXT("Feueranforderung mit erreichbarem Moerser verfuegbar"), Available.HasTagExact(MilSimTags::Command_FireMission));
		TArray<UMilCombatSubsystem::FFireSupportOption> Options;
		Combat->CollectFireSupport(Blue, PlatoonUnits, nullptr, Options);
		TestEqual(TEXT("Zwei Steilfeuerwaffen in der Liste"), Options.Num(), 2);

		// Gewaehlte Waffe B (nicht die naechste): nur B erhaelt den Auftrag
		const FVector Target(30000.f, 0.f, 0.f);
		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_FireMission;
		Request.Units = PlatoonUnits;
		Request.TargetLocation = Target;
		Request.TargetUnit = GunnerB;
		TestTrue(TEXT("Feueranforderung an B angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		Simulation->RunStepsImmediately(1);
		TestTrue(TEXT("B hat den Feuerauftrag"), Store.FindSecondary(GunnerB)->Mission.IsActive());
		TestFalse(TEXT("A hat keinen Feuerauftrag"), Store.FindSecondary(GunnerA)->Mission.IsActive());
		// B feuert (nach dem Aufbau)
		MilTest::SetCombatEnabled(true);
		const int32 ShotsBefore = Combat->GetFactionStats(Blue).IndirectShots;
		const int32 AmmoA = Store.FindSecondary(GunnerA)->Ammo, AmmoB = Store.FindSecondary(GunnerB)->Ammo;
		Simulation->RunStepsImmediately(600);
		TestTrue(TEXT("Steilfeuer abgegeben"), Combat->GetFactionStats(Blue).IndirectShots > ShotsBefore);
		TestTrue(TEXT("Gewaehlter Moerser B hat gefeuert"), Store.FindSecondary(GunnerB)->Ammo < AmmoB);
		TestEqual(TEXT("Moerser A hat nicht gefeuert"), Store.FindSecondary(GunnerA)->Ammo, AmmoA);
		// Ohne Wahl: automatisch die freie naechste (A)
		Request.TargetUnit = FMilUnitId();
		Commands->SubmitRequest(Request);
		Simulation->RunStepsImmediately(1);
		TestTrue(TEXT("Automatisch: A uebernimmt"), Store.FindSecondary(GunnerA)->Mission.IsActive());
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// K-M5: Fahrzeugliste des Panels gegen den Fahrzeugspeicher (Anzahl, Filter, Zustaende)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleListIntegrationTest, "MilSim.Game.Integration.VehicleList",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleListIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>();
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilVehicleDefinition* Jeep = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Jeep.DA_Vehicle_Jeep"));
		if (!TestNotNull(TEXT("Jeep-Definition"), Jeep))
		{
			return true;
		}
		// Zwei blaue, ein rotes Fahrzeug zusaetzlich; eines der blauen beschaedigt (Antrieb zerstoert), halber Kraftstoff
		auto Spawn = [&](const FGameplayTag& Faction, const FVector& Location, float Fuel)
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = Faction;
			Params.Location = Location;
			Params.FuelFraction = Fuel;
			return Vehicles->CreateVehicle(*Jeep, Params);
		};
		const FMilVehicleId BlueA = Spawn(Blue, FVector(-5000.f, 2000.f, 0.f), 1.f);
		const FMilVehicleId BlueB = Spawn(Blue, FVector(-5000.f, 4000.f, 0.f), 0.5f);
		Spawn(Red, FVector(20000.f, 0.f, 0.f), 1.f);
		Simulation->RunStepsImmediately(1);
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		FMilVehicleRuntime* RuntimeB = VStore.FindRuntimeMutable(BlueB);
		for (int32 z = 0; z < Jeep->Zones.Num(); ++z)
		{
			if (Jeep->Zones[z].Zone == MilSimTags::VehicleZone_Mobility)
			{
				RuntimeB->ZoneHealth[z] = 0.f;
			}
		}
		int32 BlueInStore = 0;
		for (const FMilVehicleIdentity& Identity : VStore.GetIdentities()) { BlueInStore += Identity.Faction == Blue ? 1 : 0; }

		TArray<FMilVehicleListEntry> All, Own, Damaged;
		MilSim::VehicleList::Build(World, EMilVehicleListFilter::All, Blue, All);
		MilSim::VehicleList::Build(World, EMilVehicleListFilter::Own, Blue, Own);
		MilSim::VehicleList::Build(World, EMilVehicleListFilter::Damaged, Blue, Damaged);
		TestEqual(TEXT("Alle: so viele wie im Fahrzeugspeicher"), All.Num(), VStore.Num());
		TestEqual(TEXT("Eigene: alle blauen"), Own.Num(), BlueInStore);
		const FMilVehicleListEntry* EntryA = Own.FindByPredicate([&](const FMilVehicleListEntry& E) { return E.Id == BlueA; });
		const FMilVehicleListEntry* EntryB = Own.FindByPredicate([&](const FMilVehicleListEntry& E) { return E.Id == BlueB; });
		if (TestNotNull(TEXT("Fahrzeug A in der Liste"), EntryA) && TestNotNull(TEXT("Fahrzeug B in der Liste"), EntryB))
		{
			TestEqual(TEXT("A: Kraftstoff voll"), EntryA->FuelFraction, 1.f, 0.01f);
			TestEqual(TEXT("B: halber Kraftstoff"), EntryB->FuelFraction, 0.5f, 0.01f);
			TestEqual(TEXT("A: Sitze wie Definition"), EntryA->Seats, Jeep->Seats.Num());
			TestEqual(TEXT("A: unbesetzt"), EntryA->Crew, 0);
			TestFalse(TEXT("A: ohne Fahrer nicht einsatzbereit"), EntryA->IsReady());
			TestTrue(TEXT("B: bewegungsunfaehig"), EntryB->bImmobile);
			TestTrue(TEXT("B: Anzeige nennt bewegungsunfaehig"), EntryB->Describe().Contains(TEXT("bewegungsunfaehig")));
		}
		TestTrue(TEXT("Beschaedigt: B enthalten"), Damaged.ContainsByPredicate([&](const FMilVehicleListEntry& E) { return E.Id == BlueB; }));
		TestFalse(TEXT("Beschaedigt: A nicht enthalten"), Damaged.ContainsByPredicate([&](const FMilVehicleListEntry& E) { return E.Id == BlueA; }));
		// Sortierung: Fraktion, dann Verband
		for (int32 k = 1; k < All.Num(); ++k)
		{
			if (All[k - 1].Faction.ToString() > All[k].Faction.ToString())
			{
				AddError(TEXT("Liste nicht nach Fraktion sortiert"));
				break;
			}
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
