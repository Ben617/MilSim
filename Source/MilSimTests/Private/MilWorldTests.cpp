#include "Misc/AutomationTest.h"
#include "UObject/GCObjectScopeGuard.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilTerrainActor.h"
#include "MilRoadActor.h"
#include "EngineUtils.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldDescription.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilWorldGenerator.h"
#include "MilWorldPreview.h"
#include "MilGridPath.h"
#include "MilSettlement.h"
#include "MilStructure.h"
#include "MilNavigationSystem.h"
#include "MilWorldSubsystem.h"
#include "NavigationSystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel W Weltbau und Weltgenerierung (docs/CONCEPT_WORLD.md)

namespace MilWorldTest
{
	UWorld* World() { return AutomationCommon::GetAnyGameWorld(); }

	FGameplayTag Surface(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(*FString::Printf(TEXT("MilSim.Surface.%s"), Name));
	}

	// Kleine Beschreibung im Speicher: 400 x 400 m, Huegel in der Mitte
	UMilWorldDescription* MakeDescription()
	{
		UMilWorldDescription* Description = NewObject<UMilWorldDescription>();
		Description->InitGrid(400.f, 400.f, 10.f, 20.f, Surface(TEXT("Terrain")));
		Description->AddHill(FVector2D::ZeroVector, 10000.f, 3000.f);	// 100 m Radius, 30 m hoch
		Description->PaintSurfaceRect(Surface(TEXT("Forest")), FVector2D(15000.f, 0.f), FVector2D(4000.f, 4000.f));
		FMilWorldZone West, East;
		West.Side = 0;
		West.Center = FVector2D(-15000.f, 0.f);
		East.Side = 1;
		East.Center = FVector2D(15000.f, 0.f);
		Description->Zones = { West, East };
		return Description;
	}
}

// W-M1 (rein): Hoehenfeld, Flaechenkarte, Pruefung der Beschreibung; W-M2: Steigung bremst
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldDescriptionTest, "MilSim.Core.World.Description",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldDescriptionTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	UMilWorldDescription* Description = MakeDescription();
	TestTrue(TEXT("Hoehenfeld angelegt"), Description->HeightField.IsValid());
	TestEqual(TEXT("Groesse in Metern"), Description->SizeMeters().X, 400.0);
	TestEqual(TEXT("Suedwest-Ecke"), Description->OriginCm().X, -20000.0);

	// Huegel: in der Mitte am hoechsten, am Rand des Huegels wieder eben
	const float Center = Description->HeightAt(FVector::ZeroVector);
	const float Flank = Description->HeightAt(FVector(5000.f, 0.f, 0.f));
	const float Outside = Description->HeightAt(FVector(15000.f, 0.f, 0.f));
	AddInfo(FString::Printf(TEXT("Hoehen: Mitte %.0f, Flanke %.0f, aussen %.0f cm"), Center, Flank, Outside));
	TestTrue(TEXT("Huegel in der Mitte"), Center > 2900.f && Center <= 3100.f);
	TestTrue(TEXT("Flanke dazwischen"), Flank > 1000.f && Flank < Center);
	TestTrue(TEXT("ausserhalb eben"), Outside < 1.f);
	TestTrue(TEXT("ausserhalb der Karte geklemmt"), Description->HeightAt(FVector(500000.f, 0.f, 0.f)) < 1.f);
	TestFalse(TEXT("Punkt ausserhalb erkannt"), Description->Contains(FVector(500000.f, 0.f, 0.f)));

	// Neigung: Kuppe und Fuss flach, Flanke steil
	const float SlopeTop = Description->SlopeDegreesAt(FVector::ZeroVector);
	const float SlopeFlank = Description->SlopeDegreesAt(FVector(5000.f, 0.f, 0.f));
	AddInfo(FString::Printf(TEXT("Neigung: Kuppe %.1f Grad, Flanke %.1f Grad"), SlopeTop, SlopeFlank));
	TestTrue(TEXT("Kuppe flach"), SlopeTop < 3.f);
	TestTrue(TEXT("Flanke geneigt"), SlopeFlank > 10.f);

	// Flaechenkarte
	TestEqual(TEXT("Grundflaeche offenes Gelaende"), Description->SurfaceAt(FVector(-15000.f, 0.f, 0.f)), Surface(TEXT("Terrain")));
	TestEqual(TEXT("gemaltes Rechteck ist Wald"), Description->SurfaceAt(FVector(15000.f, 0.f, 0.f)), Surface(TEXT("Forest")));
	TestEqual(TEXT("daneben wieder offen"), Description->SurfaceAt(FVector(5000.f, 0.f, 0.f)), Surface(TEXT("Terrain")));

	// Pruefung
	TArray<FString> Problems;
	TestTrue(TEXT("Beschreibung in Ordnung"), Description->Validate(Problems));
	Description->Zones.Reset();
	FMilWorldRoad Outside2;
	Outside2.Points = { FVector2D(0.f, 0.f), FVector2D(900000.f, 0.f) };
	Description->Roads.Add(Outside2);
	Problems.Reset();
	TestFalse(TEXT("fehlender Aufstellungsraum und Strasse ausserhalb werden gemeldet"), Description->Validate(Problems));
	TestEqual(TEXT("zwei Beanstandungen"), Problems.Num(), 2);

	// Steigung bremst (W-M2)
	using namespace MilSim::World;
	TestEqual(TEXT("eben: volle Fahrt"), SlopeSpeedFactor(2.f, 30.f, false), 1.f);
	TestTrue(TEXT("am Hang langsamer"), SlopeSpeedFactor(20.f, 30.f, false) < 0.7f);
	TestTrue(TEXT("Kette kommt besser"), SlopeSpeedFactor(20.f, 35.f, true) > SlopeSpeedFactor(20.f, 30.f, false));
	TestEqual(TEXT("zu steil: unbefahrbar"), SlopeSpeedFactor(40.f, 30.f, true), 0.f);
	TestEqual(TEXT("Richtung spielt keine Rolle (bergab wie bergauf)"), SlopeSpeedFactor(-20.f, 30.f, false), SlopeSpeedFactor(20.f, 30.f, false));
	return true;
}

// W-M1: Weltbauer - aus der Beschreibung entsteht eine spielbare Karte (Gelaende, Strassen, Bauwerke, Flaechenkarte, Raeume)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldBuildTest, "MilSim.Game.Integration.WorldBuild",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldBuildTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!WorldSubsystem || !WorldSubsystem->GetDescription())
		{
			return false;	// warten, bis der Weltbauer gelaufen ist
		}
		const UMilWorldDescription* Description = WorldSubsystem->GetDescription();
		TestTrue(TEXT("Welt gebaut"), WorldSubsystem->HasRelief() && WorldSubsystem->HasSurfaceMap());
		TArray<FString> Problems;
		TestTrue(TEXT("Beschreibung in Ordnung"), Description->Validate(Problems));
		for (const FString& Problem : Problems)
		{
			AddError(Problem);
		}
		AMilTerrainActor* Terrain = WorldSubsystem->GetTerrain();
		if (!TestNotNull(TEXT("Gelaende erzeugt"), Terrain))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Gelaende: %d Eckpunkte in %d Abschnitten, %.0f x %.0f m"),
			Terrain->NumVertices, Terrain->NumSections, Description->SizeMeters().X, Description->SizeMeters().Y));
		TestTrue(TEXT("Gelaende hat Netz"), Terrain->NumVertices > 1000 && Terrain->NumSections > 1);
		TestEqual(TEXT("Strassen gebaut"), WorldSubsystem->NumBuiltRoads(), Description->Roads.Num());
		TestEqual(TEXT("Bauwerke gebaut"), WorldSubsystem->NumBuiltStructures(), Description->Structures.Num());

		// Hoehe: Huegel in der Mitte liegt ueber dem Rand, und die Spurabfrage trifft das Gelaende auf derselben Hoehe
		const float Hill = WorldSubsystem->GetHeightAt(FVector::ZeroVector);
		const float Edge = WorldSubsystem->GetHeightAt(FVector(-70000.f, 0.f, 0.f));
		AddInfo(FString::Printf(TEXT("Hoehe Huegel %.0f cm, Westrand %.0f cm"), Hill, Edge));
		TestTrue(TEXT("Huegel ragt heraus"), Hill > Edge + 3000.f);
		FHitResult Hit;
		const bool bHit = W->LineTraceSingleByChannel(Hit, FVector(0.f, 0.f, Hill + 20000.f), FVector(0.f, 0.f, Hill - 20000.f), ECC_WorldStatic);
		TestTrue(TEXT("Gelaende hat Kollision"), bHit);
		if (bHit)
		{
			TestTrue(FString::Printf(TEXT("Spur trifft die Hoehe des Hoehenfelds (%.0f vs. %.0f)"), Hit.ImpactPoint.Z, Hill),
				FMath::Abs(Hit.ImpactPoint.Z - Hill) < 100.f);
		}

		// Flaechenkarte beantwortet die Untergrundabfrage (statt Volumen)
		UMilSurfaceSubsystem* Surfaces = W->GetSubsystem<UMilSurfaceSubsystem>();
		TestEqual(TEXT("Wald aus der Flaechenkarte"), Surfaces->GetSurfaceAt(FVector(-40000.f, 40000.f, 0.f)), Surface(TEXT("Forest")));
		TestEqual(TEXT("Schlamm aus der Flaechenkarte"), Surfaces->GetSurfaceAt(FVector(20000.f, -45000.f, 0.f)), Surface(TEXT("Mud")));
		TestEqual(TEXT("Schnee auf dem Huegel"), Surfaces->GetSurfaceAt(FVector(0.f, 0.f, 0.f)), Surface(TEXT("Snow")));
		TestEqual(TEXT("Strasse schlaegt die Flaechenkarte"), Surfaces->GetSurfaceAt(FVector(-50000.f, -20000.f, 0.f)), Surface(TEXT("Road")));

		// Spielinformation
		const FMilWorldZone* West = WorldSubsystem->FindDeploymentZone(0);
		const FMilWorldZone* East = WorldSubsystem->FindDeploymentZone(1);
		TestTrue(TEXT("zwei Aufstellungsraeume"), West && East && West->Center.X < East->Center.X);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// W-M2: Relief in der Simulation - der Huegel verdeckt die Sicht (Hinterhang), die Steigung bremst das Fahrzeug,
// ein zu steiler Hang ist unbefahrbar
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldReliefTest, "MilSim.Game.Integration.WorldRelief",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldReliefTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!WorldSubsystem || !WorldSubsystem->HasRelief())
		{
			return false;
		}
		UMilCombatSubsystem* Combat = W->GetSubsystem<UMilCombatSubsystem>();
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		UMilVehicleMovementSubsystem* Movement = W->GetSubsystem<UMilVehicleMovementSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();

		// Sicht: zwei Soldatenaugen beiderseits des Huegels sehen sich nicht, auf der Kuppe dagegen schon
		auto Eye = [WorldSubsystem](float X, float Y)
		{
			return FVector(X, Y, WorldSubsystem->GetHeightAt(FVector(X, Y, 0.f)) + 160.f);
		};
		const FVector South = Eye(0.f, -40000.f), North = Eye(0.f, 40000.f), Top = Eye(0.f, 0.f);
		const FVector SouthFlank = Eye(0.f, -15000.f);
		const FVector Above = Top + FVector(0.f, 0.f, 2000.f);	// Beobachter 20 m hoch (Mast, Drohne)
		AddInfo(FString::Printf(TEXT("Hoehen: Sued %.0f, Suedhang %.0f, Kuppe %.0f, Nord %.0f cm"), South.Z, SouthFlank.Z, Top.Z, North.Z));
		TestFalse(TEXT("der Huegel verdeckt die Sicht ueber ihn hinweg"), Combat->HasLineOfSight(South, North));
		TestTrue(TEXT("am Suedhang sehen sich beide Stellungen"), Combat->HasLineOfSight(South, SouthFlank));
		TestFalse(TEXT("der Hinterhang bleibt von Sueden verdeckt"), Combat->HasLineOfSight(SouthFlank, Eye(0.f, 15000.f)));
		TestTrue(TEXT("von oben (20 m) ist beides einzusehen"), Combat->HasLineOfSight(Above, South) && Combat->HasLineOfSight(Above, North));

		// Steigung bremst: dasselbe Fahrzeug faehrt eben weiter als den Hang hinauf
		const UMilVehicleDefinition* Truck = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Truck.DA_Vehicle_Truck"));
		if (!TestNotNull(TEXT("Lkw vorhanden"), Truck))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		auto Drive = [&](const FVector& From, const FVector& To, int32 Steps) -> float
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = Blue;
			Params.Location = FVector(From.X, From.Y, WorldSubsystem->GetHeightAt(From));
			Params.FuelFraction = 1.f;
			const FMilVehicleId Vehicle = Vehicles->CreateVehicle(*Truck, Params);
			const int32 Index = Vehicles->GetStore().IndexOf(Vehicle);
			FMilVehicleStore& Store = Vehicles->GetStoreMutable();
			Store.GetStatesMutable()[Index].bAutonomous = true;
			FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
			Motion.Waypoints = { FVector(To.X, To.Y, WorldSubsystem->GetHeightAt(To)) };
			Motion.NextWaypoint = 0;
			Motion.DesiredSpeed = Truck->Movement.CruiseSpeed;
			Store.GetTransformsMutable()[Index].Yaw = static_cast<float>((To - From).GetSafeNormal2D().Rotation().Yaw);
			const FVector Start = Store.GetTransforms()[Index].Location;
			Simulation->RunStepsImmediately(Steps);
			const float Distance = static_cast<float>(FVector::Dist2D(Vehicles->GetStore().GetTransforms()[Index].Location, Start));
			Store.GetStatesMutable()[Vehicles->GetStore().IndexOf(Vehicle)].bDestroyed = true;	// aus dem Weg
			return Distance;
		};
		// Eben: im Westen der Karte; Hang: von Sueden auf den Huegel zu
		const float Flat = Drive(FVector(-60000.f, -40000.f, 0.f), FVector(-20000.f, -40000.f, 0.f), 200);
		const float Uphill = Drive(FVector(0.f, -22000.f, 0.f), FVector(0.f, -2000.f, 0.f), 200);
		const float SlopeAtHang = WorldSubsystem->GetSlopeDegreesAt(FVector(0.f, -15000.f, 0.f));
		AddInfo(FString::Printf(TEXT("10 s Fahrt: eben %.0f cm, Hang (%.1f Grad) %.0f cm"), Flat, SlopeAtHang, Uphill));
		TestTrue(TEXT("der Hang ist geneigt"), SlopeAtHang > 8.f);
		TestTrue(TEXT("am Hang kommt der Lkw weniger weit"), Uphill < Flat * 0.9f);
		TestTrue(TEXT("er faehrt aber ueberhaupt"), Uphill > 1000.f);

		// Zu steil: der Hang vor einer kuenstlich steilen Flanke haelt das Fahrzeug an
		const float Steep = MilSim::World::SlopeSpeedFactor(SlopeAtHang + 40.f, Truck->Movement.MaxSlopeDegrees, false);
		TestEqual(TEXT("oberhalb der zulaessigen Steigung geht nichts mehr"), Steep, 0.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}


// W-M3 (rein): gewichtete Rasterwegsuche, Fahrtkosten und Gelaendesichtlinie
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldCoarsePathTest, "MilSim.Core.World.CoarsePath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldCoarsePathTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::World;
	// Fahrtkosten: Wasser und zu steil gesperrt, Strasse am billigsten, Wald und Schlamm teurer
	TestEqual(TEXT("Wasser gesperrt"), TravelCost(0.f, false, true, false, false, 30.f), 0.f);
	TestEqual(TEXT("zu steil gesperrt"), TravelCost(45.f, false, false, false, false, 30.f), 0.f);
	TestEqual(TEXT("Strasse billig"), TravelCost(20.f, true, false, false, false, 30.f), RoadCost);
	TestTrue(TEXT("Hang teurer als eben"), TravelCost(20.f, false, false, false, false, 30.f) > TravelCost(0.f, false, false, false, false, 30.f));
	TestTrue(TEXT("Wald teurer als offen"), TravelCost(0.f, false, false, true, false, 30.f) > TravelCost(0.f, false, false, false, false, 30.f));
	TestTrue(TEXT("Schlamm teurer als offen"), TravelCost(0.f, false, false, false, true, 30.f) > TravelCost(0.f, false, false, false, false, 30.f));

	// Wegsuche: Wand mit Luecke bei y = 5, dort zugleich eine billige Spur
	auto Cost = [](const FIntPoint& Cell) -> float
	{
		if (Cell.X < -20 || Cell.X > 20 || Cell.Y < -20 || Cell.Y > 20)
		{
			return 0.f;
		}
		if (Cell.X == 0 && Cell.Y != 5)
		{
			return 0.f;
		}
		return Cell.Y == 5 ? 0.5f : 1.f;
	};
	TArray<FIntPoint> Cells;
	TestTrue(TEXT("Weg gefunden"), MilSim::GridPath::FindPathWeighted(FIntPoint(-10, 0), FIntPoint(10, 0), Cost, 5000, Cells));
	TestTrue(TEXT("Weg beginnt und endet richtig"), Cells.Num() > 2 && Cells[0] == FIntPoint(-10, 0) && Cells.Last() == FIntPoint(10, 0));
	TestTrue(TEXT("Weg nimmt die Luecke"), Cells.Contains(FIntPoint(0, 5)));
	for (const FIntPoint& Cell : Cells)
	{
		if (Cost(Cell) <= 0.f)
		{
			AddError(FString::Printf(TEXT("Weg laeuft durch eine gesperrte Zelle %s"), *Cell.ToString()));
			break;
		}
	}
	auto Closed = [](const FIntPoint& Cell) -> float { return (Cell.X == 0 || FMath::Abs(Cell.X) > 20 || FMath::Abs(Cell.Y) > 20) ? 0.f : 1.f; };
	Cells.Reset();
	TestFalse(TEXT("ohne Luecke kein Weg"), MilSim::GridPath::FindPathWeighted(FIntPoint(-10, 0), FIntPoint(10, 0), Closed, 5000, Cells));

	// Gelaendesichtlinie gegen das Hoehenfeld (gilt auch ohne aufgebautes Netz)
	UMilWorldDescription* Description = MilWorldTest::MakeDescription();
	const float Top = Description->HeightAt(FVector::ZeroVector);
	TestFalse(TEXT("der Huegel sperrt die Sicht"), Description->IsTerrainClear(FVector(0.f, -18000.f, 200.f), FVector(0.f, 18000.f, 200.f)));
	TestTrue(TEXT("darueber hinweg ist frei"), Description->IsTerrainClear(FVector(0.f, -18000.f, Top + 1000.f), FVector(0.f, 18000.f, Top + 1000.f)));
	TestTrue(TEXT("neben dem Huegel ist frei"), Description->IsTerrainClear(FVector(18000.f, -18000.f, 200.f), FVector(18000.f, 18000.f, 200.f)));
	return true;
}

// W-M3: grosse Karte (20 x 40 km) - Gelaende und Navmesh folgen den Einheiten, Fernwegplanung ueber das Kostenraster
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldLargeMapTest, "MilSim.Game.Integration.WorldLargeMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldLargeMapTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("grosse Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Brigade"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!WorldSubsystem || !WorldSubsystem->GetDescription())
		{
			return false;
		}
		const UMilWorldDescription* Description = WorldSubsystem->GetDescription();
		AMilTerrainActor* Terrain = WorldSubsystem->GetTerrain();
		TestEqual(TEXT("20 km breit"), static_cast<int32>(FMath::RoundToInt(Description->SizeMeters().X)), 20000);
		TestEqual(TEXT("40 km tief"), static_cast<int32>(FMath::RoundToInt(Description->SizeMeters().Y)), 40000);
		TestTrue(TEXT("Karte streamt"), WorldSubsystem->IsStreaming());
		if (!TestNotNull(TEXT("Gelaende erzeugt"), Terrain))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Gelaende: %d Kacheln insgesamt, %d aufgebaut (%d nah), %d Eckpunkte; %d Interessenpunkte, %d Rufer"),
			Terrain->NumTiles, Terrain->NumSections, Terrain->NumNearTiles(), Terrain->NumVertices,
			WorldSubsystem->NumInterestPoints(), WorldSubsystem->NumInvokers()));
		TestTrue(TEXT("die Karte hat viele Kacheln"), Terrain->NumTiles > 400);
		TestTrue(TEXT("es steht nur ein Teil davon"), Terrain->NumSections > 0 && Terrain->NumSections < Terrain->NumTiles / 4);
		TestTrue(TEXT("nahe Kacheln sind wenige"), Terrain->NumNearTiles() <= 24);
		TestEqual(TEXT("ein Rufer je Interessenpunkt"), WorldSubsystem->NumInvokers(), WorldSubsystem->NumInterestPoints());
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
		TestTrue(TEXT("Navmesh waechst nur um die Rufer"),
			Cast<UMilNavigationSystem>(Navigation) != nullptr && Navigation->IsActiveTilesGenerationEnabled());

		// Hoehe und Sicht gelten auch dort, wo keine Kachel steht
		const FVector FarSouth(0.f, -1800000.f, 0.f);
		TestTrue(TEXT("Hoehe weit entfernt bekannt"), WorldSubsystem->GetHeightAt(FarSouth) != 0.f);
		FHitResult Hit;
		TestFalse(TEXT("dort steht kein Gelaendenetz"),
			W->LineTraceSingleByChannel(Hit, FarSouth + FVector(0.f, 0.f, 50000.f), FarSouth - FVector(0.f, 0.f, 50000.f), ECC_WorldStatic));

		// Fernwegplanung: vom Aufstellungsraum Nord zum Ziel in der Mitte ueber das Kostenraster
		const FMilWorldZone* North = WorldSubsystem->FindDeploymentZone(0);
		if (!TestNotNull(TEXT("Aufstellungsraum Nord"), North))
		{
			return true;
		}
		const FVector Start(North->Center.X, North->Center.Y, 0.f);
		const FVector Goal(0.f, 0.f, 0.f);
		TArray<FVector> Path;
		const double Before = FPlatformTime::Seconds();
		const bool bFound = WorldSubsystem->FindCoarsePath(Start, Goal, 30.f, Path);
		const double Seconds = FPlatformTime::Seconds() - Before;
		float Length = 0.f;
		FVector Last = Start;
		for (const FVector& Point : Path)
		{
			Length += static_cast<float>(FVector::Dist2D(Last, Point));
			Last = Point;
		}
		AddInfo(FString::Printf(TEXT("Fernweg: %d Punkte, %.1f km in %.0f ms (Luftlinie %.1f km)"), Path.Num(), Length / 100000.f,
			Seconds * 1000.0, FVector::Dist2D(Start, Goal) / 100000.f));
		TestTrue(TEXT("grober Weg gefunden"), bFound && Path.Num() > 1);
		if (bFound)
		{
			TestTrue(TEXT("Weg endet am Ziel"), FVector::Dist2D(Path.Last(), Goal) < 2000.f);
			TestTrue(TEXT("Weg ist nicht wesentlich laenger als die Luftlinie"), Length < FVector::Dist2D(Start, Goal) * 2.f);
			TestTrue(TEXT("Wegsuche bleibt unter einer Sekunde"), Seconds < 1.0);
			for (const FVector& Point : Path)
			{
				if (WorldSubsystem->CoarseCost(Point, 30.f) <= 0.f)
				{
					AddError(FString::Printf(TEXT("Fernweg laeuft durch unpassierbares Gelaende bei %s"), *Point.ToCompactString()));
					break;
				}
			}
		}

		// Streaming zieht nach: ein Fahrzeug weit im Sueden holt dort Kacheln heran
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		const UMilVehicleDefinition* Truck = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Truck.DA_Vehicle_Truck"));
		if (!TestNotNull(TEXT("Lkw vorhanden"), Truck))
		{
			return true;
		}
		FMilVehicleSpawnParams Params;
		Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		Params.Location = FVector(FarSouth.X, FarSouth.Y, WorldSubsystem->GetHeightAt(FarSouth));
		Params.FuelFraction = 1.f;
		Vehicles->CreateVehicle(*Truck, Params);
		const int32 ChangesBefore = WorldSubsystem->NumStreamingChanges();
		Simulation->RunStepsImmediately(40);	// 2 s: das Streaming prueft im Sekundentakt
		AddInfo(FString::Printf(TEXT("nach dem Spawn: %d Kacheln aufgebaut, %d Aenderungen"), Terrain->NumSections,
			WorldSubsystem->NumStreamingChanges() - ChangesBefore));
		TestTrue(TEXT("Streaming hat nachgezogen"), WorldSubsystem->NumStreamingChanges() > ChangesBefore);
		TestTrue(TEXT("dort steht jetzt Gelaende"),
			W->LineTraceSingleByChannel(Hit, Params.Location + FVector(0.f, 0.f, 50000.f), Params.Location - FVector(0.f, 0.f, 50000.f), ECC_WorldStatic));

		// KG-M4: Strassen streamen mit - Abschnitte nahe den Interessenpunkten stehen, ferne nicht. Das Zeitbudget
		// baut je Sekunde nur einen Teil; nach einigen Sekunden muss alles Nahe stehen.
		int32 Built = 0, Total = 0;
		auto Check = [&](bool bReport) -> bool
		{
			WorldSubsystem->CountRoadChunks(Built, Total);
			TArray<FVector> Points;
			for (const AActor* Invoker : TActorRange<AActor>(W))
			{
				if (Invoker->GetActorLabel().StartsWith(TEXT("NavInvoker_")))
				{
					Points.Add(Invoker->GetActorLocation());
				}
			}
			int32 NearMissing = 0, FarBuilt = 0, WithRibbon = 0, NotStreamed = 0;
			for (AMilRoadActor* Road : TActorRange<AMilRoadActor>(W))
			{
				NotStreamed += Road->bStreamChunks ? 0 : 1;
				for (int32 c = 0; c < Road->NumChunks(); ++c)
				{
					const float Distance = Road->ChunkDistance(c, Points);
					NearMissing += Distance < MilSim::Roads::StreamRadiusCm * 0.9f && !Road->IsChunkBuilt(c) ? 1 : 0;
					FarBuilt += Distance > MilSim::Roads::StreamRadiusCm * MilSim::Roads::StreamReleaseFactor * 1.1f && Road->IsChunkBuilt(c) ? 1 : 0;
				}
				WithRibbon += Road->GetRibbonTriangles() > 0 ? 1 : 0;
			}
			if (bReport)
			{
				AddInfo(FString::Printf(TEXT("Strassen: %d von %d Abschnitten gebaut (%d Strassen mit Band, %d Rufer); nah ohne Bau %d, fern gebaut %d"),
					Built, Total, WithRibbon, Points.Num(), NearMissing, FarBuilt));
				TestEqual(TEXT("alle Strassen streamen"), NotStreamed, 0);
				TestTrue(TEXT("die Karte hat Strassenabschnitte"), Total > 0);
				TestTrue(TEXT("nur ein Teil der Abschnitte steht"), Built > 0 && Built < Total);
				TestEqual(TEXT("jeder nahe Abschnitt steht"), NearMissing, 0);
				TestEqual(TEXT("kein ferner Abschnitt steht"), FarBuilt, 0);
			}
			return NearMissing == 0;
		};
		for (int32 Second = 0; Second < 20 && !Check(false); ++Second)
		{
			Simulation->RunStepsImmediately(20);
		}
		Check(true);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}


// W-M4 (rein): Weltbau-Werkzeuge - Fluss, Strasse, Flaechen, Einebnen, Raeume - und die erweiterte Pruefung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldToolsTest, "MilSim.Core.World.Tools",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldToolsTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	World->InitGrid(600.f, 600.f, 10.f, 20.f, Surface(TEXT("Terrain")));
	World->AddHill(FVector2D::ZeroVector, 30000.f, 4000.f);	// Kuppe in der Mitte

	// Fluss: schneidet ein Bett und malt Wasser
	const float BeforeRiver = World->HeightAt(FVector(-20000.f, 0.f, 0.f));
	const int32 Changed = World->AddRiver({ FVector2D(-20000.f, -31000.f), FVector2D(-20000.f, 31000.f) }, 1500.f, 300.f);  // ueber die ganze Karte
	const float AfterRiver = World->HeightAt(FVector(-20000.f, 0.f, 0.f));
	AddInfo(FString::Printf(TEXT("Fluss: %d Stuetzstellen, Sohle %.0f statt %.0f cm"), Changed, AfterRiver, BeforeRiver));
	TestTrue(TEXT("Flussbett ist eingeschnitten"), Changed > 0 && AfterRiver < BeforeRiver - 200.f);
	TestEqual(TEXT("Flussbett ist Wasser"), World->SurfaceAt(FVector(-20000.f, 0.f, 0.f)), Surface(TEXT("Water")));
	TestNotEqual(TEXT("daneben kein Wasser"), World->SurfaceAt(FVector(-14000.f, 0.f, 0.f)), Surface(TEXT("Water")));

	// Strasse: planiert die Trasse (quer zur Strasse wird es eben)
	World->AddRoad({ FVector2D(-28000.f, 10000.f), FVector2D(28000.f, 10000.f) }, 1, 800.f, true);
	TestEqual(TEXT("Strasse eingetragen"), World->Roads.Num(), 1);
	const float OnRoad = World->HeightAt(FVector(0.f, 10000.f, 0.f));
	const float NextToRoad = World->HeightAt(FVector(600.f, 10000.f, 0.f));
	TestTrue(TEXT("die Fahrbahn ist quer eben"), FMath::Abs(OnRoad - NextToRoad) < 20.f);
	TestTrue(TEXT("die Strasse folgt dem Gelaende (Kuppe hoeher als Rand)"), OnRoad > World->HeightAt(FVector(-28000.f, 10000.f, 0.f)));

	// Flaechen malen
	World->PaintSurfaceCircle(Surface(TEXT("Forest")), FVector2D(20000.f, 20000.f), 6000.f);
	TestEqual(TEXT("Kreis gemalt"), World->SurfaceAt(FVector(20000.f, 20000.f, 0.f)), Surface(TEXT("Forest")));
	TestNotEqual(TEXT("ausserhalb des Kreises nicht"), World->SurfaceAt(FVector(20000.f, 29000.f, 0.f)), Surface(TEXT("Forest")));
	World->PaintSurfaceLine(Surface(TEXT("Mud")), { FVector2D(-15000.f, -20000.f), FVector2D(25000.f, -20000.f) }, 2000.f);	// oestlich des Flusses (spaeteres Malen ueberschreibt)
	TestEqual(TEXT("Linie gemalt"), World->SurfaceAt(FVector(0.f, -20000.f, 0.f)), Surface(TEXT("Mud")));

	// Einebnen
	World->FlattenArea(FVector2D(0.f, 0.f), 5000.f, 1000.f);
	TestTrue(TEXT("Flaeche eingeebnet"), FMath::Abs(World->HeightAt(FVector::ZeroVector) - 1000.f) < 50.f
		&& FMath::Abs(World->HeightAt(FVector(3000.f, 0.f, 0.f)) - 1000.f) < 50.f);

	// Raeume setzen: Seite ersetzt, Ziel haengt an
	World->SetZone(0, FVector2D(-25000.f, 0.f), FVector2D(2000.f, 8000.f), FText::FromString(TEXT("West")));
	World->SetZone(1, FVector2D(25000.f, 0.f), FVector2D(2000.f, 8000.f), FText::FromString(TEXT("Ost")));
	World->SetZone(0, FVector2D(-26000.f, 0.f), FVector2D(2000.f, 8000.f), FText::FromString(TEXT("West 2")));
	World->SetZone(-1, FVector2D(0.f, 0.f), FVector2D(1000.f, 1000.f), FText::FromString(TEXT("Ziel")));
	TestEqual(TEXT("drei Raeume (West ersetzt)"), World->Zones.Num(), 3);
	const FMilWorldZone* WestZone = World->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 0; });
	TestTrue(TEXT("West wurde ersetzt"), WestZone && FMath::IsNearlyEqual(static_cast<float>(WestZone->Center.X), -26000.f));

	// Pruefung: der Fluss trennt die Raeume (das grobe Raster sieht ihn, weil er die ganze Karte durchschneidet)
	TArray<FString> Problems;
	World->Validate(Problems);
	const bool bSeparated = Problems.ContainsByPredicate([](const FString& P) { return P.Contains(TEXT("nicht miteinander verbunden")); });
	AddInfo(FString::Printf(TEXT("Pruefung ohne Bruecke: %d Beanstandungen"), Problems.Num()));
	TestTrue(TEXT("die Pruefung meldet die getrennten Raeume"), bSeparated);

	// Mit Bruecke ueber den Fluss ist der Weg frei
	UMilStructureDefinition* Bridge = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Bridge.DA_Terrain_Bridge"));
	if (TestNotNull(TEXT("Bruecke vorhanden"), Bridge))
	{
		World->AddStructure(Bridge, FVector2D(-20000.f, 10000.f), 0.f);
		Problems.Reset();
		World->Validate(Problems);
		for (const FString& Problem : Problems)
		{
			AddInfo(FString::Printf(TEXT("Beanstandung: %s"), *Problem));
		}
		TestTrue(TEXT("mit Bruecke sind die Raeume verbunden"),
			!Problems.ContainsByPredicate([](const FString& P) { return P.Contains(TEXT("nicht miteinander verbunden")); }));
	}

	// Gebaeude im Wasser wird gemeldet
	UMilStructureDefinition* House = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Building_House.DA_Building_House"));
	if (TestNotNull(TEXT("Haus vorhanden"), House))
	{
		World->AddStructure(House, FVector2D(-20000.f, -10000.f), 0.f);
		Problems.Reset();
		World->Validate(Problems);
		TestTrue(TEXT("Gebaeude im Wasser wird gemeldet"),
			Problems.ContainsByPredicate([](const FString& P) { return P.Contains(TEXT("steht im Wasser")); }));
	}
	return true;
}

// W-M4: Die hand gebaute Karte laeuft - Werkzeuge, Vorschaubild und die erzeugte Karte
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldHandmadeTest, "MilSim.Game.Integration.WorldHandmade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldHandmadeTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	UMilWorldDescription* Valley = LoadObject<UMilWorldDescription>(nullptr, TEXT("/Game/MilSim/Data/Worlds/DA_World_Valley.DA_World_Valley"));
	if (!TestNotNull(TEXT("hand gebaute Welt vorhanden"), Valley))
	{
		return false;
	}
	TestFalse(TEXT("Vorschaubild eingetragen"), Valley->Preview.IsNull());
	TestTrue(TEXT("Vorschaubild ladbar"), Valley->Preview.LoadSynchronous() != nullptr);
	TArray<FString> Problems;
	TestTrue(TEXT("Beschreibung in Ordnung"), Valley->Validate(Problems));
	for (const FString& Problem : Problems)
	{
		AddError(Problem);
	}
	TestTrue(TEXT("Dorf und Uebergaenge gesetzt"), Valley->Structures.Num() > 20);
	TestTrue(TEXT("Strassen gezeichnet"), Valley->Roads.Num() >= 2);
	TestEqual(TEXT("Bachbett ist Wasser"), Valley->SurfaceAt(FVector(-2000.f, 0.f, 0.f)), Surface(TEXT("Water")));

	if (!TestTrue(TEXT("Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!WorldSubsystem || !WorldSubsystem->GetDescription())
		{
			return false;
		}
		const UMilWorldDescription* Description = WorldSubsystem->GetDescription();
		TestEqual(TEXT("2,4 km breit"), static_cast<int32>(FMath::RoundToInt(Description->SizeMeters().X)), 2400);
		TestTrue(TEXT("Bauwerke gebaut"), WorldSubsystem->NumBuiltStructures() == Description->Structures.Num());
		TestTrue(TEXT("Strassen gebaut"), WorldSubsystem->NumBuiltRoads() == Description->Roads.Num());
		// Das Bachbett liegt tiefer als das Ufer
		const float Bed = WorldSubsystem->GetHeightAt(FVector(-2000.f, 0.f, 0.f));
		const float Bank = WorldSubsystem->GetHeightAt(FVector(-3500.f, 0.f, 0.f));
		AddInfo(FString::Printf(TEXT("Bach %.0f cm, Ufer %.0f cm"), Bed, Bank));
		TestTrue(TEXT("der Bach liegt tiefer als das Ufer"), Bed < Bank - 50.f);
		// Fahrzeugweg von West nach Ost fuehrt ueber die Bruecke (Wasser sonst gesperrt)
		TArray<FVector> Path;
		const FMilWorldZone* West = WorldSubsystem->FindDeploymentZone(0);
		const FMilWorldZone* East = WorldSubsystem->FindDeploymentZone(1);
		if (TestTrue(TEXT("beide Raeume vorhanden"), West && East))
		{
			const bool bFound = WorldSubsystem->FindCoarsePath(FVector(West->Center.X, West->Center.Y, 0.f),
				FVector(East->Center.X, East->Center.Y, 0.f), 30.f, Path);
			AddInfo(FString::Printf(TEXT("Weg West-Ost: %s, %d Punkte"), bFound ? TEXT("gefunden") : TEXT("keiner"), Path.Num()));
			TestTrue(TEXT("Weg ueber das Tal gefunden"), bFound);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}


// W-M5 (rein): Generator fuer Relief und Wasser - reproduzierbar, Fluesse laufen bergab, Senken haben Abfluss
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldGeneratorTest, "MilSim.Core.World.Generator",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldGeneratorTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;

	// Rauschen: reproduzierbar, im Band [-1, 1], unterschiedliche Startwerte ergeben unterschiedliche Karten
	TestEqual(TEXT("Rauschen ist reproduzierbar"), MilSim::WorldGen::Fractal2D(7, 1.25f, -0.5f, 4), MilSim::WorldGen::Fractal2D(7, 1.25f, -0.5f, 4));
	TestNotEqual(TEXT("anderer Startwert, anderes Rauschen"), MilSim::WorldGen::Fractal2D(7, 1.25f, -0.5f, 4), MilSim::WorldGen::Fractal2D(8, 1.25f, -0.5f, 4));
	float Min = 1.f, Max = -1.f;
	for (int32 k = 0; k < 2000; ++k)
	{
		const float Value = MilSim::WorldGen::Fractal2D(3, k * 0.37f, k * 0.11f, 5);
		Min = FMath::Min(Min, Value);
		Max = FMath::Max(Max, Value);
	}
	TestTrue(TEXT("Rauschen bleibt im Band"), Min >= -1.f && Max <= 1.f && Max - Min > 0.5f);

	// Senken fuellen: eine Mulde bekommt Abfluss, die Hoehen sinken dabei nie
	const int32 Count = 16;
	TArray<float> Heights;
	Heights.Init(1000.f, Count * Count);
	for (int32 Y = 6; Y <= 9; ++Y)
	{
		for (int32 X = 6; X <= 9; ++X)
		{
			Heights[Y * Count + X] = 200.f;		// Loch in der Mitte
		}
	}
	TArray<float> Filled;
	const int32 Raised = MilSim::WorldGen::FillSinks(Heights, Count, Count, Filled);
	AddInfo(FString::Printf(TEXT("Senke: %d Zellen angehoben, Lochhoehe %.1f statt %.1f"), Raised, Filled[8 * Count + 8], Heights[8 * Count + 8]));
	TestTrue(TEXT("die Senke wurde gefuellt"), Raised >= 16 && Filled[8 * Count + 8] > 900.f);
	bool bNeverLower = true;
	for (int32 Index = 0; Index < Heights.Num(); ++Index)
	{
		bNeverLower &= Filled[Index] >= Heights[Index] - KINDA_SMALL_NUMBER;
	}
	TestTrue(TEXT("Fuellen senkt nie ab"), bNeverLower);

	// Abfluss: jede Zelle hat einen Weg zum Rand, das Einzugsgebiet waechst nach unten
	TArray<int32> Downstream, Flow;
	MilSim::WorldGen::FlowAccumulation(Filled, Count, Count, Downstream, Flow);
	bool bReachesBorder = true;
	for (int32 Index = 0; Index < Filled.Num() && bReachesBorder; ++Index)
	{
		int32 Current = Index, Steps = 0;
		while (Downstream[Current] != INDEX_NONE && Steps < 1000)
		{
			Current = Downstream[Current];
			++Steps;
		}
		bReachesBorder = Downstream[Current] == INDEX_NONE;
	}
	TestTrue(TEXT("jede Zelle entwaessert zum Rand"), bReachesBorder);

	// Ganzer Lauf auf einer kleinen Karte
	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	FMilWorldGenParams Params;
	Params.Seed = 4711;
	Params.SizeMetersX = 1000.f;
	Params.SizeMetersY = 1000.f;
	Params.CellSizeMeters = 8.f;
	Params.SurfaceCellSizeMeters = 16.f;
	Params.TerrainKind = EMilTerrainKind::Hills;
	Params.DropletsPerSqKm = 8000;
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateReliefAndWater(World, Params);
	AddInfo(FString::Printf(TEXT("Generator: %.0f bis %.0f m, %d Flusszellen, %d Seezellen, %d gefuellte Senken, %.0f ms"),
		Report.MinHeightMeters, Report.MaxHeightMeters, Report.RiverCells, Report.LakeCells, Report.FilledSinks, Report.Seconds * 1000.f));
	TestTrue(TEXT("Hoehenfeld erzeugt"), World->HeightField.IsValid());
	TestTrue(TEXT("Relief hat Hoehenunterschied"), Report.MaxHeightMeters - Report.MinHeightMeters > 10.f);
	TestTrue(TEXT("es gibt Fliessgewaesser"), Report.RiverCells > 0);
	TestEqual(TEXT("Wasser ist in der Flaechenkarte"), World->SurfaceMap.Legend.Contains(Surface(TEXT("Water"))), true);
	TestTrue(TEXT("Lauf bleibt unter 10 s"), Report.Seconds < 10.f);

	// Reproduzierbar: gleicher Startwert = gleiche Karte, anderer Startwert = andere Karte
	UMilWorldDescription* Again = NewObject<UMilWorldDescription>();
	UMilWorldGenerator::GenerateReliefAndWater(Again, Params);
	TestEqual(TEXT("gleicher Startwert: gleiche Stuetzstellen"), Again->HeightField.Samples, World->HeightField.Samples);
	FMilWorldGenParams Other = Params;
	Other.Seed = 4712;
	UMilWorldDescription* Different = NewObject<UMilWorldDescription>();
	UMilWorldGenerator::GenerateReliefAndWater(Different, Other);
	TestNotEqual(TEXT("anderer Startwert: andere Karte"), Different->HeightField.Samples, World->HeightField.Samples);

	// Fluesse laufen bergab: auf dem Weg entlang der Wasserzellen darf es nicht nennenswert bergauf gehen
	int32 Checked = 0, Rising = 0;
	const FMilWorldSurfaceMap& Map = World->SurfaceMap;
	for (int32 Y = 1; Y + 1 < Map.CountY; ++Y)
	{
		for (int32 X = 1; X + 1 < Map.CountX; ++X)
		{
			const FVector At(World->OriginCm().X + (X + 0.5f) * Map.CellSize, World->OriginCm().Y + (Y + 0.5f) * Map.CellSize, 0.f);
			if (World->SurfaceAt(At) != Surface(TEXT("Water")))
			{
				continue;
			}
			// tiefster Wassernachbar: er darf nicht hoeher liegen als diese Zelle plus Spielraum
			float Lowest = TNumericLimits<float>::Max();
			for (int32 Dy = -1; Dy <= 1; ++Dy)
			{
				for (int32 Dx = -1; Dx <= 1; ++Dx)
				{
					if (Dx == 0 && Dy == 0)
					{
						continue;
					}
					const FVector Neighbour(At.X + Dx * Map.CellSize, At.Y + Dy * Map.CellSize, 0.f);
					if (World->SurfaceAt(Neighbour) == Surface(TEXT("Water")))
					{
						Lowest = FMath::Min(Lowest, World->HeightAt(Neighbour));
					}
				}
			}
			if (Lowest == TNumericLimits<float>::Max())
			{
				continue;
			}
			++Checked;
			Rising += Lowest > World->HeightAt(At) + 200.f ? 1 : 0;	// mehr als 2 m hoeher = Wasser muesste bergauf
		}
	}
	AddInfo(FString::Printf(TEXT("Wasserzellen geprueft: %d, davon ohne tieferen Nachbarn: %d"), Checked, Rising));
	TestTrue(TEXT("Wasser hat Nachbarn geprueft"), Checked > 20);
	TestTrue(TEXT("Wasser laeuft bergab"), Rising * 20 < Checked);	// hoechstens 5 % Ausreisser (Seen, Kartenrand)

	// Flachland ist flacher als Huegelland
	FMilWorldGenParams FlatParams = Params;
	FlatParams.TerrainKind = EMilTerrainKind::Flat;
	UMilWorldDescription* Flat = NewObject<UMilWorldDescription>();
	const FMilWorldGenReport FlatReport = UMilWorldGenerator::GenerateReliefAndWater(Flat, FlatParams);
	AddInfo(FString::Printf(TEXT("Flachland %.0f m Unterschied, Huegelland %.0f m"),
		FlatReport.MaxHeightMeters - FlatReport.MinHeightMeters, Report.MaxHeightMeters - Report.MinHeightMeters));
	TestTrue(TEXT("Flachland hat weniger Hoehenunterschied"),
		FlatReport.MaxHeightMeters - FlatReport.MinHeightMeters < Report.MaxHeightMeters - Report.MinHeightMeters);
	return true;
}


// W-M6 (rein): Siedlungen und Strassennetz - Orte auf ebenem, trockenem Grund, alle verbunden, Bruecken an Querungen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldSettlementsTest, "MilSim.Core.World.Settlements",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldSettlementsTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	UMilSettlementBlock* Village = LoadObject<UMilSettlementBlock>(nullptr, TEXT("/Game/MilSim/Data/Settlements/DA_Settlement_Village.DA_Settlement_Village"));
	UMilSettlementBlock* Farm = LoadObject<UMilSettlementBlock>(nullptr, TEXT("/Game/MilSim/Data/Settlements/DA_Settlement_Farm.DA_Settlement_Farm"));
	UMilStructureDefinition* Bridge = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Bridge.DA_Terrain_Bridge"));
	if (!TestTrue(TEXT("Bausteine und Bruecke vorhanden"), Village && Farm && Bridge))
	{
		return false;
	}
	FMilWorldGenParams Params;
	Params.Seed = 90210;
	Params.SizeMetersX = 3000.f;
	Params.SizeMetersY = 3000.f;
	Params.CellSizeMeters = 10.f;
	Params.SurfaceCellSizeMeters = 20.f;
	Params.TerrainKind = EMilTerrainKind::Hills;
	Params.DropletsPerSqKm = 8000;
	Params.SettlementsPerSqKm = 0.8f;
	Params.MinSettlementSpacingMeters = 700.f;
	Params.SettlementBlocks = { Village, Farm };
	Params.BridgeDefinition = Bridge;
	Params.RoadCellSizeMeters = 60.f;

	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	UMilWorldGenerator::GenerateReliefAndWater(World, Params);
	const int32 StructuresBefore = World->Structures.Num();
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateSettlementsAndRoads(World, Params);
	AddInfo(FString::Printf(TEXT("Siedlungen: %d Orte, %d Gebaeude, %d Strassen (%.1f km), %d Bruecken, %.0f ms"),
		Report.Settlements, Report.Buildings, Report.Roads, Report.RoadKilometers, Report.Bridges, Report.Seconds * 1000.f));
	TestTrue(TEXT("mehrere Orte angelegt"), Report.Settlements >= 3);
	TestTrue(TEXT("Gebaeude gesetzt"), Report.Buildings > 0 && World->Structures.Num() > StructuresBefore);
	TestTrue(TEXT("Strassen gebaut"), Report.Roads >= Report.Settlements - 1 && World->Roads.Num() >= Report.Roads);
	TestTrue(TEXT("Strassennetz hat Laenge"), Report.RoadKilometers > 1.f);

	// Orte stehen nicht im Wasser und nicht am Steilhang
	int32 InWater = 0, TooSteep = 0;
	for (int32 k = StructuresBefore; k < World->Structures.Num(); ++k)
	{
		const UMilStructureDefinition* Definition = World->Structures[k].Definition.LoadSynchronous();
		if (Definition && (Definition->BridgeLoadTons > 0.f || Definition->bFord))
		{
			continue;	// Bruecken und Furten gehoeren ins Wasser
		}
		const FVector At(World->Structures[k].Location.X, World->Structures[k].Location.Y, 0.f);
		InWater += World->SurfaceAt(At) == Surface(TEXT("Water")) ? 1 : 0;
		TooSteep += World->SlopeDegreesAt(At) > 20.f ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Gebaeude im Wasser: %d, am Steilhang: %d"), InWater, TooSteep));
	TestEqual(TEXT("kein Gebaeude im Wasser"), InWater, 0);
	TestEqual(TEXT("kein Gebaeude am Steilhang"), TooSteep, 0);

	// Alle Orte sind ueber Land verbunden (Bruecken machen die Fluesse passierbar)
	TArray<FVector2D> Centres;
	for (const FMilWorldRoad& Road : World->Roads)
	{
		if (!Road.Points.IsEmpty() && Road.RoadClass <= 1)	// nur die geplanten Verbindungen, nicht die Ortsstrassen
		{
			Centres.AddUnique(Road.Points[0]);
			Centres.AddUnique(Road.Points.Last());
		}
	}
	int32 Unreachable = 0;
	for (int32 k = 1; k < Centres.Num(); ++k)
	{
		Unreachable += World->IsReachable(Centres[0], Centres[k]) ? 0 : 1;
	}
	AddInfo(FString::Printf(TEXT("Strassenenden: %d, davon unerreichbar: %d"), Centres.Num(), Unreachable));
	TestEqual(TEXT("alle Orte sind verbunden"), Unreachable, 0);

	// Wo eine Strasse Wasser quert, steht eine Bruecke
	int32 Crossings = 0, WithoutBridge = 0;
	for (const FMilWorldRoad& Road : World->Roads)
	{
		for (int32 k = 0; k + 1 < Road.Points.Num(); ++k)
		{
			const float Length = FVector2D::Distance(Road.Points[k], Road.Points[k + 1]);
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / 2000.f));
			for (int32 n = 0; n <= Steps; ++n)
			{
				const FVector2D At = FMath::Lerp(Road.Points[k], Road.Points[k + 1], static_cast<float>(n) / Steps);
				if (World->SurfaceAt(FVector(At.X, At.Y, 0.f)) != Surface(TEXT("Water")))
				{
					continue;
				}
				++Crossings;
				bool bBridge = false;
				for (const FMilWorldStructure& Entry : World->Structures)
				{
					if (FVector2D::Distance(Entry.Location, At) > 12000.f)
					{
						continue;
					}
					const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
					bBridge = bBridge || (Definition && (Definition->BridgeLoadTons > 0.f || Definition->bFord));
				}
				WithoutBridge += bBridge ? 0 : 1;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("Wasserquerungen der Strassen: %d, ohne Uebergang in 120 m: %d"), Crossings, WithoutBridge));
	TestEqual(TEXT("jede Wasserquerung hat einen Uebergang"), WithoutBridge, 0);

	// Reproduzierbar
	UMilWorldDescription* Again = NewObject<UMilWorldDescription>();
	UMilWorldGenerator::GenerateReliefAndWater(Again, Params);
	const FMilWorldGenReport AgainReport = UMilWorldGenerator::GenerateSettlementsAndRoads(Again, Params);
	TestEqual(TEXT("gleicher Startwert: gleiche Zahl Orte"), AgainReport.Settlements, Report.Settlements);
	TestEqual(TEXT("gleicher Startwert: gleiche Zahl Bauwerke"), Again->Structures.Num(), World->Structures.Num());
	TestEqual(TEXT("gleicher Startwert: gleiche Zahl Strassen"), Again->Roads.Num(), World->Roads.Num());
	return true;
}


// W-M7 (rein): Landnutzung und Spielinformation - Wald, Felder mit Hecken, Sumpf am Ufer, Raeume und Ziele
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldLandUseTest, "MilSim.Core.World.LandUse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldLandUseTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	UMilSettlementBlock* Village = LoadObject<UMilSettlementBlock>(nullptr, TEXT("/Game/MilSim/Data/Settlements/DA_Settlement_Village.DA_Settlement_Village"));
	UMilStructureDefinition* Bridge = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Bridge.DA_Terrain_Bridge"));
	UMilStructureDefinition* Hedge = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Terrain_Hedge.DA_Terrain_Hedge"));
	if (!TestTrue(TEXT("Bausteine, Bruecke und Hecke vorhanden"), Village && Bridge && Hedge))
	{
		return false;
	}
	FMilWorldGenParams Params;
	Params.Seed = 1234;
	Params.SizeMetersX = 3000.f;
	Params.SizeMetersY = 2000.f;
	Params.CellSizeMeters = 10.f;
	Params.SurfaceCellSizeMeters = 20.f;
	Params.DropletsPerSqKm = 8000;
	Params.SettlementsPerSqKm = 0.8f;
	Params.MinSettlementSpacingMeters = 700.f;
	Params.SettlementBlocks = { Village };
	Params.BridgeDefinition = Bridge;
	Params.HedgeDefinition = Hedge;
	Params.RoadCellSizeMeters = 60.f;
	Params.ForestFraction = 0.25f;
	Params.MarshWidthMeters = 40.f;
	Params.ObjectiveCount = 3;

	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateWorld(World, Params);
	AddInfo(FString::Printf(TEXT("Welt: %d Orte, %d Gebaeude, %.1f km Strasse, %d Bruecken; %d Waldzellen, %d Parzellen, %d Hecken, %d Sumpfzellen, %d Ziele, %.0f ms"),
		Report.Settlements, Report.Buildings, Report.RoadKilometers, Report.Bridges, Report.ForestCells,
		Report.FieldParcels, Report.Hedges, Report.MarshCells, Report.Objectives, Report.Seconds * 1000.f));

	// Wald: ungefaehr der gewuenschte Anteil, nicht im Wasser
	const int32 Cells = World->SurfaceMap.CountX * World->SurfaceMap.CountY;
	const float ForestShare = static_cast<float>(Report.ForestCells) / FMath::Max(1, Cells);
	AddInfo(FString::Printf(TEXT("Waldanteil %.0f %% (gewuenscht %.0f %%)"), ForestShare * 100.f, Params.ForestFraction * 100.f));
	TestTrue(TEXT("Waldanteil liegt im Rahmen"), ForestShare > Params.ForestFraction * 0.4f && ForestShare < Params.ForestFraction * 1.6f);
	int32 ForestInWater = 0, MarshChecked = 0, MarshFarFromWater = 0;
	for (int32 Y = 0; Y < World->SurfaceMap.CountY; ++Y)
	{
		for (int32 X = 0; X < World->SurfaceMap.CountX; ++X)
		{
			const FVector At(World->OriginCm().X + (X + 0.5f) * World->SurfaceMap.CellSize,
				World->OriginCm().Y + (Y + 0.5f) * World->SurfaceMap.CellSize, 0.f);
			const FGameplayTag Here = World->SurfaceAt(At);
			if (Here == Surface(TEXT("Mud")))
			{
				++MarshChecked;
				bool bNearWater = false;
				for (int32 Dy = -4; Dy <= 4 && !bNearWater; ++Dy)
				{
					for (int32 Dx = -4; Dx <= 4 && !bNearWater; ++Dx)
					{
						bNearWater = World->SurfaceAt(FVector(At.X + Dx * World->SurfaceMap.CellSize,
							At.Y + Dy * World->SurfaceMap.CellSize, 0.f)) == Surface(TEXT("Water"));
					}
				}
				MarshFarFromWater += bNearWater ? 0 : 1;
			}
		}
	}
	TestEqual(TEXT("kein Wald im Wasser"), ForestInWater, 0);
	TestTrue(TEXT("Sumpf liegt am Wasser"), MarshChecked == 0 || MarshFarFromWater * 10 < MarshChecked);

	// Felder und Hecken
	TestTrue(TEXT("Parzellen rund um die Orte"), Report.FieldParcels > 0);
	TestTrue(TEXT("Hecken gesetzt"), Report.Hedges > 0);

	// Aufstellungsraeume: gegenueberliegend, nicht im Wasser, voneinander erreichbar
	const FMilWorldZone* A = World->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 0; });
	const FMilWorldZone* B = World->Zones.FindByPredicate([](const FMilWorldZone& Z) { return Z.Side == 1; });
	if (!TestTrue(TEXT("zwei Aufstellungsraeume gesetzt"), A && B))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Raeume: %s und %s"), *A->Center.ToString(), *B->Center.ToString()));
	TestTrue(TEXT("die Raeume liegen weit auseinander"),
		FVector2D::Distance(A->Center, B->Center) > FMath::Min(Params.SizeMetersX, Params.SizeMetersY) * 100.f);
	TestNotEqual(TEXT("Raum 0 nicht im Wasser"), World->SurfaceAt(FVector(A->Center.X, A->Center.Y, 0.f)), Surface(TEXT("Water")));
	TestNotEqual(TEXT("Raum 1 nicht im Wasser"), World->SurfaceAt(FVector(B->Center.X, B->Center.Y, 0.f)), Surface(TEXT("Water")));

	// Ziele und Name
	TestEqual(TEXT("Ziele gesetzt"), Report.Objectives, Params.ObjectiveCount);
	TestFalse(TEXT("Kartenname vergeben"), World->DisplayName.IsEmpty());
	AddInfo(FString::Printf(TEXT("Kartenname: %s"), *World->DisplayName.ToString()));

	// Die ganze Karte haelt der Pruefung stand (Raeume und Ziele erreichbar, nichts im Wasser)
	TArray<FString> Problems;
	const bool bValid = World->Validate(Problems);
	for (const FString& Problem : Problems)
	{
		AddError(FString::Printf(TEXT("Pruefung: %s"), *Problem));
	}
	TestTrue(TEXT("generierte Karte besteht die Pruefung"), bValid);

	// Reproduzierbar
	UMilWorldDescription* Again = NewObject<UMilWorldDescription>();
	const FMilWorldGenReport AgainReport = UMilWorldGenerator::GenerateWorld(Again, Params);
	TestEqual(TEXT("gleicher Startwert: gleiche Waldzellen"), AgainReport.ForestCells, Report.ForestCells);
	TestEqual(TEXT("gleicher Startwert: gleiche Parzellen"), AgainReport.FieldParcels, Report.FieldParcels);
	TestEqual(TEXT("gleicher Startwert: gleiche Bauwerke"), Again->Structures.Num(), World->Structures.Num());
	return true;
}


// W-M8: Karte zur Laufzeit erzeugen - leere Grundkarte, Welt aus Startwert und Parametern, Kraefte in den erzeugten
// Aufstellungsraeumen; gleicher Startwert ergibt dieselbe Karte wie im Commandlet.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldRuntimeTest, "MilSim.Game.Integration.WorldRuntime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldRuntimeTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	// Dieselben Parameter wie im Commandlet-Lauf: das Ergebnis muss gleich sein
	FMilWorldGenSetup WorldSetup;
	WorldSetup.Seed = 20261024;
	WorldSetup.SizeMetersX = 2000.f;
	WorldSetup.SizeMetersY = 2000.f;
	WorldSetup.TerrainKind = EMilTerrainKind::Hills;
	WorldSetup.SettlementsPerSqKm = 0.5f;
	WorldSetup.ForestFraction = 0.2f;

	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	TestFalse(TEXT("Grundkarte in den Projekteinstellungen eingetragen"), Settings->GeneratedMapInfo.ToString().IsEmpty());
	TestTrue(TEXT("Ortschaftsbausteine fuer den Generator eingetragen"), Settings->GeneratorSettlementBlocks.Num() > 0);
	const UMilMapInfo* MapInfo = Settings->GeneratedMapInfo.LoadSynchronous();
	if (!TestNotNull(TEXT("Karteninfo der Grundkarte ladbar"), MapInfo))
	{
		return false;
	}
	TestTrue(TEXT("die Grundkarte hat selbst keine Aufstellungsraeume"), MapInfo->Zones.IsEmpty());

	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, WorldSetup]()
	{
		UWorld* W = World();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		if (!Scenario || !WorldSubsystem)
		{
			return false;
		}
		// Die leere Grundkarte hat vor dem Aufbau keine Welt
		TestFalse(TEXT("Grundkarte startet ohne Welt"), WorldSubsystem->HasRelief());

		// Vergleichslauf wie im Commandlet (im selben Lauf, damit die Speicherbereinigung ihn nicht wegraeumt)
		UMilWorldDescription* Reference = NewObject<UMilWorldDescription>(GetTransientPackage());
		FGCObjectScopeGuard KeepReference(Reference);
		const FMilWorldGenReport ReferenceReport = UMilWorldGenerator::GenerateWorld(Reference, MilSim::Scenario::MakeGenParams(WorldSetup));
		AddInfo(FString::Printf(TEXT("Vergleichslauf: %d Orte, %d Gebaeude, %.1f km Strasse, %d Ziele, %.0f ms"),
			ReferenceReport.Settlements, ReferenceReport.Buildings, ReferenceReport.RoadKilometers, ReferenceReport.Objectives,
			ReferenceReport.Seconds * 1000.f));

		// Aufstellung mit Weltgenerierung aufbauen
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World = WorldSetup;
		Setup.Options.bPlacementPhase = false;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon");
		Force.Count = 1;
		Force.bMounted = false;
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force };
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Szenario mit erzeugter Welt aufgebaut (%s)"), *Error),
			Scenario->BuildScenario(Setup, &Error)))
		{
			return true;
		}
		const UMilWorldDescription* Built = WorldSubsystem->GetDescription();
		if (!TestNotNull(TEXT("Welt erzeugt"), Built))
		{
			return true;
		}
		AddInfo(FString::Printf(TEXT("Erzeugt: %s, %.0f x %.0f m, %d Bauwerke, %d Strassen, %d Raeume"),
			*Built->DisplayName.ToString(), Built->SizeMeters().X, Built->SizeMeters().Y,
			Built->Structures.Num(), Built->Roads.Num(), Built->Zones.Num()));

		// Gleicher Startwert = gleiche Karte wie im Vergleichslauf
		TestEqual(TEXT("gleiche Hoehenstuetzstellen wie im Commandlet"), Built->HeightField.Samples, Reference->HeightField.Samples);
		TestEqual(TEXT("gleiche Zahl Bauwerke"), Built->Structures.Num(), Reference->Structures.Num());
		TestEqual(TEXT("gleiche Zahl Strassen"), Built->Roads.Num(), Reference->Roads.Num());
		TestTrue(TEXT("Gelaende steht"), WorldSubsystem->GetTerrain() != nullptr && WorldSubsystem->HasRelief());
		TestTrue(TEXT("Bauwerke gebaut"), WorldSubsystem->NumBuiltStructures() == Built->Structures.Num());

		// Aufstellungsraeume kommen aus dem Generator, die Kraefte stehen darin
		const FMilDeploymentZone* Blue = Scenario->FindZone(0);
		const FMilDeploymentZone* Red = Scenario->FindZone(1);
		if (!TestTrue(TEXT("zwei Aufstellungsraeume aus dem Generator"), Blue && Red))
		{
			return true;
		}
		TestTrue(TEXT("die Raeume liegen auseinander"), FVector2D::Distance(Blue->Center, Red->Center) > 100000.f);
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		TestTrue(TEXT("Kraefte beider Seiten erzeugt"), Store.Num() > 20);
		int32 Outside = 0, Checked = 0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const FMilDeploymentZone* Zone = Side == 0 ? Blue : Red;
			for (const FMilOrgId Org : Scenario->GetSideOrgs(Side))
			{
				TArray<FMilUnitId> Units;
				W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Org, Units);
				FVector Centroid;
				if (Store.ComputeCentroid(Units, Centroid))
				{
					++Checked;
					const FVector2D Delta = FVector2D(Centroid.X, Centroid.Y) - Zone->Center;
					Outside += (FMath::Abs(Delta.X) > Zone->HalfExtent.X * 1.5f || FMath::Abs(Delta.Y) > Zone->HalfExtent.Y * 1.5f) ? 1 : 0;
				}
			}
		}
		AddInfo(FString::Printf(TEXT("Raum Blau %s (%.0f x %.0f m), Raum Rot %s"), *Blue->Center.ToString(),
			Blue->HalfExtent.X / 50.f, Blue->HalfExtent.Y / 50.f, *Red->Center.ToString()));
		AddInfo(FString::Printf(TEXT("Verbaende geprueft: %d, ausserhalb des Raums: %d"), Checked, Outside));
		TestTrue(TEXT("Verbaende stehen in ihren Raeumen"), Checked > 0 && Outside == 0);

		// Die Einheiten stehen auf dem erzeugten Gelaende (Hoehe aus dem Hoehenfeld)
		int32 OffGround = 0;
		for (const FMilUnitTransform& Transform : Store.GetTransforms())
		{
			OffGround += FMath::Abs(Transform.Location.Z - WorldSubsystem->GetHeightAt(Transform.Location)) > 500.f ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("Einheiten nicht auf Gelaendehoehe: %d von %d"), OffGround, Store.Num()));
		TestTrue(TEXT("die Einheiten stehen auf dem Gelaende"), OffGround * 4 < Store.Num());

		// Wasser ist fuer die Wegsuche gesperrt (Spieltest: Einheiten liefen in den Fluss). Der Weltbauer legt dafuer
		// Sperrquader (NavArea_Null) ueber alle Wasserflaechen der Flaechenkarte.
		{
			static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
			const FMilWorldSurfaceMap& Map = Built->SurfaceMap;
			const FVector2D Origin = Built->OriginCm();
			int32 WaterCells = 0, Covered = 0, LandChecked = 0, LandCovered = 0, OpenAwayFromCrossing = 0;
			for (int32 Cell = 0; Cell < Map.Cells.Num(); ++Cell)
			{
				const bool bWater = Map.Legend.IsValidIndex(Map.Cells[Cell]) && Map.Legend[Map.Cells[Cell]] == Water;
				const int32 X = Cell % Map.CountX, Y = Cell / Map.CountX;
				const FVector At(Origin.X + (X + 0.5f) * Map.CellSize, Origin.Y + (Y + 0.5f) * Map.CellSize, 0.f);
				if (bWater)
				{
					++WaterCells;
					const bool bBlocked = WorldSubsystem->IsWaterBlockedAt(FVector(At.X, At.Y, Built->HeightAt(At)));
					Covered += bBlocked ? 1 : 0;
					// Offene Wasserzellen darf es nur an einer Querung geben (dort muss das Navmesh durchgehen)
					if (!bBlocked)
					{
						bool bAtCrossing = false;
						for (const FMilWorldStructure& Entry : Built->Structures)
						{
							const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
							if (!Definition || (Definition->BridgeLoadTons <= 0.f && !Definition->bFord))
							{
								continue;
							}
							const float Reach = static_cast<float>(Definition->HalfExtent.Size()) + 600.f;
							bAtCrossing = bAtCrossing || FVector2D::DistSquared(Entry.Location, FVector2D(At.X, At.Y)) < FMath::Square(Reach * 1.5f);
						}
						OpenAwayFromCrossing += bAtCrossing ? 0 : 1;
					}
				}
				else if (LandChecked < 200 && (Cell % 37) == 0)	// Stichprobe auf Land
				{
					++LandChecked;
					LandCovered += WorldSubsystem->IsWaterBlockedAt(FVector(At.X, At.Y, Built->HeightAt(At))) ? 1 : 0;
				}
			}
			AddInfo(FString::Printf(TEXT("Wassersperren: %d Quader, %d von %d Wasserzellen gesperrt (%d offen ausserhalb einer Querung); Landstichprobe %d von %d gesperrt"),
				WorldSubsystem->NumWaterVolumes(), Covered, WaterCells, OpenAwayFromCrossing, LandCovered, LandChecked));
			TestTrue(TEXT("Wasserflaechen vorhanden"), WaterCells > 0);
			TestTrue(TEXT("Sperrquader gebaut"), WorldSubsystem->NumWaterVolumes() > 0);
			// Offen bleibt das Wasser nur unter Bruecken und Furten - sonst endet jeder Weg am Ufer
			TestEqual(TEXT("Wasser nur an Querungen offen"), OpenAwayFromCrossing, 0);
			TestTrue(TEXT("der grosse Teil des Wassers ist gesperrt"), Covered * 20 >= WaterCells * 19);
			TestEqual(TEXT("Land bleibt frei"), LandCovered, 0);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}


// W-M9: Vorschaubild und Karteneditor - die Werkzeuge wirken auf die erzeugte Welt, und eine im Menue bearbeitete
// Welt wird beim Gefecht gebaut (statt aus dem Startwert neu erzeugt).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldEditorTest, "MilSim.Core.World.Preview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldEditorTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	UMilWorldDescription* World = NewObject<UMilWorldDescription>();
	FGCObjectScopeGuard Keep(World);
	FMilWorldGenParams Params;
	Params.Seed = 77;
	Params.SizeMetersX = 1500.f;
	Params.SizeMetersY = 1000.f;
	Params.CellSizeMeters = 10.f;
	Params.SurfaceCellSizeMeters = 20.f;
	Params.DropletsPerSqKm = 5000;
	Params.SettlementsPerSqKm = 0.f;	// nur Gelaende und Wasser: die Werkzeuge bauen den Rest
	UMilWorldGenerator::GenerateReliefAndWater(World, Params);

	// Vorschaubild: Seitenverhaeltnis, Farben, Zuordnung Bild <-> Welt
	TArray<FColor> Pixels;
	int32 SizeY = 0;
	MilSim::WorldPreview::Render(*World, 300, Pixels, SizeY);
	AddInfo(FString::Printf(TEXT("Vorschau: 300 x %d Bildpunkte"), SizeY));
	TestEqual(TEXT("Bildgroesse folgt der Karte (Hoehe = Nord-Sued)"), SizeY,
		static_cast<int32>(FMath::Clamp(FMath::RoundToInt(300.0 * World->HeightField.SizeCm().X / World->HeightField.SizeCm().Y), 64, 4096)));
	TestEqual(TEXT("alle Bildpunkte gezeichnet"), Pixels.Num(), 300 * SizeY);
	bool bAnyColor = false;
	for (const FColor& Color : Pixels)
	{
		bAnyColor |= Color.A == 255 && (Color.R > 0 || Color.G > 0 || Color.B > 0);
	}
	TestTrue(TEXT("Bild ist nicht leer"), bAnyColor);
	// oben links im Bild = Nordwesten der Karte
	const FVector2D NorthWest = MilSim::WorldPreview::ImageToWorld(*World, 300, SizeY, FVector2D(0.f, 0.f));
	const FVector2D SouthEast = MilSim::WorldPreview::ImageToWorld(*World, 300, SizeY, FVector2D(299.f, SizeY - 1.f));
	TestTrue(TEXT("oben links ist Nordwesten (Norden +X, Westen -Y)"), NorthWest.X > SouthEast.X && NorthWest.Y < SouthEast.Y);
	TestTrue(TEXT("die Ecken liegen in der Karte"), World->Contains(FVector(NorthWest.X, NorthWest.Y, 0.f))
		&& World->Contains(FVector(SouthEast.X, SouthEast.Y, 0.f)));

	// Werkzeuge des Editors auf der erzeugten Welt
	const int32 RoadsBefore = World->Roads.Num();
	World->AddRoad({ FVector2D(-60000.f, 0.f), FVector2D(60000.f, 0.f) }, 1, 700.f, true);
	TestEqual(TEXT("Strasse gezeichnet"), World->Roads.Num(), RoadsBefore + 1);
	UMilSettlementBlock* Village = LoadObject<UMilSettlementBlock>(nullptr, TEXT("/Game/MilSim/Data/Settlements/DA_Settlement_Village.DA_Settlement_Village"));
	if (TestNotNull(TEXT("Ortschaftsbaustein vorhanden"), Village))
	{
		const int32 Before = World->Structures.Num();
		TestTrue(TEXT("Ortschaft gesetzt"), World->PlaceSettlement(Village, FVector2D(0.f, 20000.f), 0.f, true, true) > 0);
		TestTrue(TEXT("Bauwerke dazugekommen"), World->Structures.Num() > Before);
	}
	World->SetZone(0, FVector2D(-60000.f, 0.f), FVector2D(10000.f, 20000.f), FText::FromString(TEXT("Blau")));
	World->SetZone(1, FVector2D(60000.f, 0.f), FVector2D(10000.f, 20000.f), FText::FromString(TEXT("Rot")));
	TArray<FString> Problems = World->CheckWorld();
	for (const FString& Problem : Problems)
	{
		AddInfo(FString::Printf(TEXT("Pruefung meldet: %s"), *Problem));
	}
	TestTrue(TEXT("bearbeitete Welt besteht die Pruefung"), Problems.IsEmpty());

	// Das Bild aendert sich mit der Welt
	TArray<FColor> After;
	int32 AfterY = 0;
	MilSim::WorldPreview::Render(*World, 300, After, AfterY);
	TestNotEqual(TEXT("die Vorschau zeigt die Aenderungen"), After, Pixels);
	return true;
}

// W-M9: eine im Menue bearbeitete Welt geht ins Gefecht (statt aus dem Startwert neu erzeugt zu werden)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWorldEditedBattleTest, "MilSim.Game.Integration.WorldEdited",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilWorldEditedBattleTest::RunTest(const FString& Parameters)
{
	using namespace MilWorldTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilWorldSubsystem* WorldSubsystem = W ? W->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !WorldSubsystem || !Instance)
		{
			return false;
		}
		// Welt wie im Karteneditor erzeugen und bearbeiten
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(Settings->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 555;
		Setup.World.SizeMetersX = 1500.f;
		Setup.World.SizeMetersY = 1500.f;
		Setup.World.SettlementsPerSqKm = 0.5f;
		Setup.Options.bPlacementPhase = false;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad");
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force };

		UMilWorldDescription* Edited = NewObject<UMilWorldDescription>(Instance);
		UMilWorldGenerator::GenerateWorld(Edited, MilSim::Scenario::MakeGenParams(Setup.World));
		const int32 RoadsBefore = Edited->Roads.Num();
		Edited->AddRoad({ FVector2D(-70000.f, 30000.f), FVector2D(70000.f, 30000.f) }, 1, 700.f, true);	// Aenderung des Spielers
		// Gedrehter Aufstellungsraum (Karteneditor: Rechteck ziehen und mit dem Mausrad drehen)
		Edited->SetZone(0, FVector2D(-50000.f, 0.f), FVector2D(20000.f, 10000.f), FText::FromString(TEXT("Blau")), 30.f);
		Instance->SetEditedWorld(Edited);

		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Gefecht mit bearbeiteter Welt aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error)))
		{
			Instance->SetEditedWorld(nullptr);
			return true;
		}
		TestTrue(TEXT("die bearbeitete Welt wurde gebaut"), WorldSubsystem->GetDescription() == Edited);
		TestEqual(TEXT("die Aenderung ist in der Welt"), WorldSubsystem->GetDescription()->Roads.Num(), RoadsBefore + 1);
		TestEqual(TEXT("Strassen gebaut"), WorldSubsystem->NumBuiltRoads(), RoadsBefore + 1);
		TestTrue(TEXT("Kraefte stehen"), W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() > 10);
		// Die Drehung des Raums wird zur Front des Aufstellungsraums
		const FMilDeploymentZone* BlueZone = Scenario->FindZone(0);
		if (TestNotNull(TEXT("blauer Raum vorhanden"), BlueZone))
		{
			AddInfo(FString::Printf(TEXT("Raum Blau: Front %.0f Grad, %.0f x %.0f m"), BlueZone->FacingYaw,
				BlueZone->HalfExtent.X / 50.f, BlueZone->HalfExtent.Y / 50.f));
			TestTrue(TEXT("die Drehung aus dem Editor ist die Front"), FMath::IsNearlyEqual(BlueZone->FacingYaw, 30.f, 0.5f));
		}
		Instance->SetEditedWorld(nullptr);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
