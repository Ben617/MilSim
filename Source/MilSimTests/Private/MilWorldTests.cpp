#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilTerrainActor.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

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

#endif // WITH_DEV_AUTOMATION_TESTS
