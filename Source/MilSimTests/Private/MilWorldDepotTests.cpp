#include "Misc/AutomationTest.h"
#include "UObject/GCObjectScopeGuard.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilLogisticsSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilStructure.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldGenerator.h"
#include "MilWorldPreview.h"
#include "MilWorldSubsystem.h"
#include "NavigationSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// W-M10: Depot-Werkzeug im Karteneditor (Wunsch des Benutzers 2026-11-09).
// Anlass: ein im Karteneditor gebautes Gefecht hatte keine Quelle fuer Baumaterial ausser den Fahrzeugen der
// Kraeftewahl. Bewiesen wird die ganze Kette: Depot in der Beschreibung -> Pruefung -> Vorschaubild ->
// Weltbauer -> Logistik -> ein Pioniertrupp OHNE Fahrzeug baut daraus ein Bauwerk mit Materialbedarf.

namespace MilWorldDepotTest
{
	UMilWorldDescription* MakeWorld()
	{
		UMilWorldDescription* World = NewObject<UMilWorldDescription>();
		FMilWorldGenParams Params;
		Params.Seed = 77;
		Params.SizeMetersX = 1500.f;
		Params.SizeMetersY = 1000.f;
		Params.CellSizeMeters = 10.f;
		Params.SurfaceCellSizeMeters = 20.f;
		Params.DropletsPerSqKm = 5000;
		Params.SettlementsPerSqKm = 0.f;
		UMilWorldGenerator::GenerateReliefAndWater(World, Params);
		return World;
	}

	// Ein Punkt an Land bzw. im Wasser (die erzeugte Welt hat beides nicht an festen Stellen)
	bool FindPoint(const UMilWorldDescription& World, bool bWater, FVector2D& Out, const FVector2D& Near = FVector2D::ZeroVector)
	{
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		double Best = TNumericLimits<double>::Max();
		bool bFound = false;
		const FVector2D Size = World.HeightField.SizeCm();
		for (double X = -Size.X * 0.45; X <= Size.X * 0.45; X += 2500.0)
		{
			for (double Y = -Size.Y * 0.45; Y <= Size.Y * 0.45; Y += 2500.0)
			{
				const FVector2D At = World.Center + FVector2D(X, Y);
				if ((World.SurfaceAt(FVector(At.X, At.Y, 0.f)) == Water) != bWater)
				{
					continue;
				}
				const double Distance = FVector2D::Distance(At, Near);
				if (Distance < Best)
				{
					Best = Distance;
					Out = At;
					bFound = true;
				}
			}
		}
		return bFound;
	}

	TArray<FMilInventoryItem> Stock(float BuildMaterial)
	{
		FMilInventoryItem Item;
		Item.Supply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"));
		Item.Amount = BuildMaterial;
		return { Item };
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldDepotCoreTest, "MilSim.Core.World.Depot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldDepotCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldDepotTest;
	UMilWorldDescription* World = MakeWorld();
	FGCObjectScopeGuard Keep(World);

	FVector2D Land, Water;
	if (!TestTrue(TEXT("die Testwelt hat Land"), FindPoint(*World, false, Land)))
	{
		return true;
	}

	auto DepotProblems = [World]()
	{
		TArray<FString> Problems;
		World->Validate(Problems);
		int32 Count = 0;
		for (const FString& Problem : Problems)
		{
			Count += Problem.StartsWith(TEXT("Depot")) ? 1 : 0;
		}
		return Count;
	};

	// 1. Setzen: Seite, Ort, Bestand, Name
	const int32 First = World->AddDepot(0, Land, Stock(600.f), 3000.f);
	TestEqual(TEXT("ein Depot"), World->Depots.Num(), 1);
	TestEqual(TEXT("Seite Blau"), World->Depots[First].Side, 0);
	TestEqual(TEXT("Bestand uebernommen"), World->Depots[First].Stock.Num(), 1);
	TestEqual(TEXT("Name gezaehlt"), World->Depots[First].DisplayName.ToString(), FString(TEXT("Depot Blau 1")));
	TestEqual(TEXT("Depot an Land: nichts zu beanstanden"), DepotProblems(), 0);

	// 2. Klick in den Ladebereich desselben Depots VERSETZT es. Der Editor kennt kein Rueckgaengig -
	//    ohne das stuende nach jedem Fehlklick ein zweites Depot daneben.
	const FVector2D Nudged = Land + FVector2D(1500.f, 0.f);
	const int32 Again = World->AddDepot(0, Nudged, Stock(600.f), 3000.f);
	TestEqual(TEXT("versetzt statt verdoppelt"), World->Depots.Num(), 1);
	TestEqual(TEXT("derselbe Eintrag"), Again, First);
	TestTrue(TEXT("am neuen Ort"), World->Depots[First].Location.Equals(Nudged, 0.1));

	// 3. Die andere Seite am selben Fleck ist ein eigenes Depot (umkaempfter Ort)
	World->AddDepot(1, Nudged, Stock(100.f), 3000.f);
	TestEqual(TEXT("zweite Seite: zweites Depot"), World->Depots.Num(), 2);
	TestEqual(TEXT("Name der roten Seite"), World->Depots[1].DisplayName.ToString(), FString(TEXT("Depot Rot 1")));

	// 4. Vorschaubild zeigt das Depot in der Farbe der Seite
	World->Depots.RemoveAt(1);
	TArray<FColor> Pixels;
	int32 SizeY = 0;
	MilSim::WorldPreview::Render(*World, 300, Pixels, SizeY);
	const FVector2D Local = World->Depots[First].Location - World->OriginCm();
	const FVector2D Size = World->HeightField.SizeCm();
	const int32 Px = FMath::RoundToInt(Local.X / Size.X * 300);
	const int32 Py = FMath::RoundToInt((1.0 - Local.Y / Size.Y) * SizeY);
	bool bBlueNear = false;
	for (int32 Dy = -3; Dy <= 3; ++Dy)
	{
		for (int32 Dx = -3; Dx <= 3; ++Dx)
		{
			const int32 X = Px + Dx, Y = Py + Dy;
			if (X >= 0 && Y >= 0 && X < 300 && Y < SizeY)
			{
				bBlueNear |= Pixels[Y * 300 + X] == FColor(70, 110, 220);
			}
		}
	}
	TestTrue(TEXT("Vorschaubild zeigt das Depot in Blau"), bBlueNear);

	// 5. Pruefung: im Wasser, ausserhalb, ohne Seite
	if (FindPoint(*World, true, Water))
	{
		World->AddDepot(1, Water, Stock(10.f), 3000.f);
		TestEqual(TEXT("Depot im Wasser wird beanstandet"), DepotProblems(), 1);
		World->Depots.Pop();
	}
	else
	{
		AddInfo(TEXT("Testwelt ohne Wasser - Wasserpruefung uebersprungen"));
	}
	World->AddDepot(1, World->Center + World->HeightField.SizeCm() * 2.0, Stock(10.f), 3000.f);
	TestEqual(TEXT("Depot ausserhalb wird beanstandet"), DepotProblems(), 1);
	World->Depots.Pop();
	World->AddDepot(-1, Land + FVector2D(20000.f, 0.f), Stock(10.f), 3000.f);
	TestTrue(TEXT("Depot ohne Seite wird beanstandet"), DepotProblems() >= 1);
	World->Depots.Pop();

	// 6. Entfernen
	TestFalse(TEXT("weit weg steht keins"), World->RemoveDepotAt(Land + FVector2D(50000.f, 50000.f), 3000.f));
	TestTrue(TEXT("am Ort steht eins"), World->RemoveDepotAt(Nudged + FVector2D(500.f, 0.f), 3000.f));
	TestEqual(TEXT("danach keines mehr"), World->Depots.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldDepotBattleTest, "MilSim.Game.Integration.WorldDepot",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldDepotBattleTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldDepotTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	struct FPending
	{
		bool bReady = false;
		FVector Ground = FVector::ZeroVector;
		TArray<FMilUnitId> Pioneers;
		int32 Depot = INDEX_NONE;
		float MaterialBefore = 0.f;
		int32 Frames = 0;
		double StartSeconds = 0.0;
	};
	TSharedPtr<FPending> Pending = MakeShared<FPending>();
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Pending]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !WorldSubsystem || !Instance)
		{
			return false;
		}
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"));

		// Der Standardbestand des Werkzeugs kommt aus den Einstellungen und muss Baumaterial fuehren -
		// sonst loest das Werkzeug genau das Problem nicht, fuer das es gebaut wurde.
		float DefaultMaterial = 0.f;
		for (const FMilInventoryItem& Item : Settings->EditorDepotStock)
		{
			DefaultMaterial += Item.Supply == Material ? Item.Amount : 0.f;
		}
		TestTrue(FString::Printf(TEXT("Standardbestand fuehrt Baumaterial (%.0f)"), DefaultMaterial), DefaultMaterial > 0.f);

		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 555;
		Setup.World.SizeMetersX = 1500.f;
		Setup.World.SizeMetersY = 1500.f;
		Setup.World.SettlementsPerSqKm = 0.f;
		Setup.Options.bPlacementPhase = false;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad");
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force };

		// Welt wie im Karteneditor: erzeugen, dann je Seite ein Depot setzen (Blau mit dem Standardbestand)
		UMilWorldDescription* Edited = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(Edited, MilSim::Scenario::MakeGenParams(Setup.World));
		FVector2D BlueAt = FVector2D::ZeroVector, RedAt = FVector2D::ZeroVector;
		// Beide Depots in den Aufstellungsraum ihrer Seite - dort setzt man sie auch im Spiel, und dort stehen
		// die Kraefte, um die herum das Navmesh der erzeugten Welt entsteht.
		const FMilWorldZone* BlueZone = Edited->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 0; });
		const FMilWorldZone* RedZone = Edited->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 1; });
		if (!TestTrue(TEXT("Land fuer zwei Depots"), BlueZone && RedZone
			&& FindPoint(*Edited, false, BlueAt, BlueZone->Center) && FindPoint(*Edited, false, RedAt, RedZone->Center)))
		{
			return true;
		}
		Edited->AddDepot(0, BlueAt, Settings->EditorDepotStock, 3000.f);
		Edited->AddDepot(1, RedAt, Stock(50.f), 3000.f);
		Instance->SetEditedWorld(Edited);

		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Gefecht mit Depots aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error)))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}
		TestEqual(TEXT("zwei Depots gebaut"), WorldSubsystem->NumBuiltDepots(), 2);

		UMilLogisticsSubsystem* Logistics = W->GetSubsystem<UMilLogisticsSubsystem>();
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = W->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		const FVector BlueGround(BlueAt.X, BlueAt.Y, WorldSubsystem->GetHeightAt(FVector(BlueAt.X, BlueAt.Y, 0.f)));
		const FVector RedGround(RedAt.X, RedAt.Y, WorldSubsystem->GetHeightAt(FVector(RedAt.X, RedAt.Y, 0.f)));

		// Die Seite wird zur Fraktion der Aufstellung, der Bestand kommt an
		const int32 BlueDepot = Logistics->FindDepotAt(BlueGround, Blue);
		const int32 RedDepot = Logistics->FindDepotAt(RedGround, Red);
		if (!TestTrue(TEXT("blaues Depot bei der Logistik angemeldet"), BlueDepot != INDEX_NONE)
			|| !TestTrue(TEXT("rotes Depot bei der Logistik angemeldet"), RedDepot != INDEX_NONE))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}
		TestEqual(TEXT("Blau sieht das rote Depot nicht als eigenes"), Logistics->FindDepotAt(RedGround, Blue), (int32)INDEX_NONE);
		TestEqual(TEXT("Standardbestand an Baumaterial ist da"), Logistics->GetDepots()[BlueDepot].Stock.Get(Material), DefaultMaterial, 0.01f);
		TestEqual(TEXT("eigener Bestand des roten Depots"), Logistics->GetDepots()[RedDepot].Stock.Get(Material), 50.f, 0.01f);
		TestTrue(TEXT("Depot steht auf dem Gelaende"),
			FMath::Abs(Logistics->GetDepots()[BlueDepot].Location.Z - BlueGround.Z) < 200.f);

		// Der Zweck: ein Pioniertrupp OHNE Fahrzeug baut am Depot ein Bauwerk mit Materialbedarf
		const UMilStructureDefinition* SandbagDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Sandbag")));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Sandsack-Definition"), SandbagDef) || !TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}
		Pending->bReady = true;
		Pending->Ground = BlueGround;
		Pending->Depot = BlueDepot;
		Pending->MaterialBefore = DefaultMaterial;
		return true;
	}));

	// Zweiter Schritt, eigener Befehl: das Navmesh der frisch erzeugten Welt entsteht ueber mehrere Frames.
	// Ein Baubefehl im selben Frame scheitert an "ausserhalb des begehbaren Gelaendes" - das ist richtig so
	// und im Spiel ohne Belang (der Spieler baut nicht im ersten Frame), der Test muss aber darauf warten.
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Pending]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Pending->bReady || !W)
		{
			if (Instance) { Instance->SetEditedWorld(nullptr); }
			return true;	// der erste Schritt hat schon berichtet
		}
		UMilLogisticsSubsystem* Logistics = W->GetSubsystem<UMilLogisticsSubsystem>();
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilCommandSubsystem* Commands = W->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"));
		const UMilStructureDefinition* SandbagDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Sandbag")));
		// Erst das Navmesh am Depot abwarten (nach WANDUHR: ohne Grafik laufen hunderte Frames in einer Sekunde,
		// das Navmesh entsteht aber asynchron auf Arbeitsfaeden). Die Simulation laeuft dabei weiter, wie im Spiel.
		UMilWorldSubsystem* WorldSubsystem = W->GetSubsystem<UMilWorldSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
		FNavLocation Projected;
		// Nicht nur der eine Punkt: das Navmesh um den Rufer muss fertig sein (keine offenen Bauauftraege). Seit das
		// Navmesh wirklich nur um die Rufer entsteht (2026-11-10), liegt der erste Punkt nach Sekunden, die
		// Nachbarkacheln aber erst kurz danach - Folger ohne Navmesh unter den Fuessen kommen nicht voran.
		if (!Navigation || !Navigation->ProjectPointToNavigation(Pending->Ground, Projected, FVector(300.f, 300.f, 400.f))
			|| Navigation->GetNumRemainingBuildTasks() > 0)
		{
			++Pending->Frames;
			if (Pending->StartSeconds <= 0.0)
			{
				Pending->StartSeconds = FPlatformTime::Seconds();
			}
			if (FPlatformTime::Seconds() - Pending->StartSeconds < 90.0)
			{
				Simulation->RunStepsImmediately(1);
				return false;
			}
			AddError(TEXT("am Depot entstand in 90 s kein Navmesh"));
			Instance->SetEditedWorld(nullptr);
			return true;
		}

		// Jetzt erst der Pioniertrupp - OHNE Fahrzeug, damit das Material nur aus dem Depot kommen kann.
		// Erst jetzt, damit zwischen Aufstellen und Baubefehl nichts anderes ueber ihn verfuegt.
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Sandsack-Definition"), SandbagDef) || !TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}
		const int32 VehiclesBefore = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore().Num();
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, Pending->Ground + FVector(600.f, 0.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TestEqual(TEXT("der Trupp bringt kein Fahrzeug mit"), W->GetSubsystem<UMilVehicleSubsystem>()->GetStore().Num(), VehiclesBefore);
		Orgs->GetModel().CollectUnitsRecursive(Team, Pending->Pioneers);

		// Bauplatz im Ladebereich des Depots, auf Gelaendehoehe (die erzeugte Welt ist huegelig)
		FVector Site = FVector::ZeroVector;
		FString Reason;
		bool bFound = false;
		for (int32 k = 0; k < 16 && !bFound; ++k)
		{
			const float Angle = k * (2.f * PI / 8.f);
			const float Distance = k < 8 ? 1500.f : 2500.f;
			FVector Candidate = Pending->Ground + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Distance;
			Candidate.Z = WorldSubsystem->GetHeightAt(Candidate);
			if (Engineering->CanPlaceStructure(*SandbagDef, Candidate, 0.f, &Reason))
			{
				Site = Candidate;
				bFound = true;
			}
		}
		if (!TestTrue(FString::Printf(TEXT("Bauplatz am Depot gefunden (%s)"), *Reason), bFound))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Build;
		Request.ParameterTag = SandbagDef->StructureType;
		Request.Units = Pending->Pioneers;
		Request.TargetLocation = Site;
		Request.bHasTargetYaw = true;
		Request.TargetYaw = 0.f;
		const int32 StructuresBefore = Engineering->GetStructures().Num();
		TestTrue(TEXT("Bauen angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		Simulation->RunStepsImmediately(1);
		if (TestEqual(TEXT("eine Baustelle"), Engineering->GetStructures().Num(), StructuresBefore + 1))
		{
			int32 Steps = 0;
			for (; Steps < 4000 && Engineering->IsUnderConstruction(StructuresBefore); ++Steps)
			{
				Simulation->RunStepsImmediately(1);
			}
			TestEqual(TEXT("Sandsackstellung fertig - Material nur aus dem Depot"),
				Engineering->GetStructures()[StructuresBefore].BuildProgress, 1.f, 0.001f);
			TestEqual(TEXT("das Depot hat das Material hergegeben"), Logistics->GetDepots()[Pending->Depot].Stock.Get(Material),
				Pending->MaterialBefore - SandbagDef->BuildMaterial, 0.01f);
			{
				const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
				FString Where;
				for (const FMilUnitId U : Pending->Pioneers)
				{
					const int32 i = Store.IndexOf(U);
					if (i != INDEX_NONE)
					{
						const FVector L = Store.GetTransforms()[i].Location;
						Where += FString::Printf(TEXT("[%.0f cm, dZ %.0f] "), FVector::Dist2D(L, Site), L.Z - Site.Z);
					}
				}
				AddInfo(FString::Printf(TEXT("Pioniere zum Bauplatz: %s"), *Where));
			}
			AddInfo(FString::Printf(TEXT("Sandsackstellung am Depot nach %.0f s (Navmesh nach %d Frames), Depot %.0f -> %.0f Einheiten"),
				Steps / 20.f, Pending->Frames, Pending->MaterialBefore, Logistics->GetDepots()[Pending->Depot].Stock.Get(Material)));
		}
		Instance->SetEditedWorld(nullptr);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
