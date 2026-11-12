#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilForceCatalog.h"
#include "MilPlaceholderBodyComponent.h"
#include "MilRealData.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleLook.h"
#include "MilVehicleRepresentation.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleModel.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"

#if WITH_DEV_AUTOMATION_TESTS

// FM-1: Verschmutzung und Anstrich (rein)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleLookMathTest, "MilSim.Core.VehicleLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleLookMathTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::VehicleLook;
	const FMilVehicleLookParams Params;
	const FGameplayTag Mud = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"));
	const FGameplayTag Terrain = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"));
	const FGameplayTag Road = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"));
	const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));

	// 1) Raten: Schlamm > Gelaende > 0 > Strasse > Wasser
	TestTrue(TEXT("eingebaute Raten vorhanden"), DefaultDirtRates().Num() >= 6);
	TestTrue(TEXT("Schlamm schmutzt mehr als Gelaende"), RateFor(Params, Mud) > RateFor(Params, Terrain));
	TestTrue(TEXT("Gelaende schmutzt"), RateFor(Params, Terrain) > 0.f);
	TestTrue(TEXT("Strasse macht sauber"), RateFor(Params, Road) < 0.f);
	TestTrue(TEXT("Wasser waescht am staerksten"), RateFor(Params, Water) < RateFor(Params, Road));
	TestEqual(TEXT("unbekannter Untergrund: Vorgabe"), RateFor(Params, FGameplayTag()), Params.DefaultRatePerSecond, 1e-6f);

	// 2) Fortschreiben: volle Fahrt im Schlamm, 30 s
	const float Full = Params.FullDirtSpeedKmh * 100000.f / 3600.f;
	const float AfterMud = UpdateDirt(Params, 0.2f, Mud, Full, 0.f, 30.f);
	TestEqual(TEXT("Schlamm: Rate mal Zeit"), AfterMud, 0.2f + RateFor(Params, Mud) * 30.f, 1e-4f);
	TestEqual(TEXT("halbe Fahrt, halbe Zunahme"), UpdateDirt(Params, 0.2f, Mud, Full * 0.5f, 0.f, 30.f), 0.2f + RateFor(Params, Mud) * 15.f, 1e-4f);
	TestEqual(TEXT("rueckwaerts zaehlt wie vorwaerts"), UpdateDirt(Params, 0.2f, Mud, -Full, 0.f, 30.f), AfterMud, 1e-5f);
	TestEqual(TEXT("im Stand trocken: unveraendert"), UpdateDirt(Params, 0.4f, Mud, 0.f, 0.f, 100.f), 0.4f, 1e-6f);
	TestEqual(TEXT("ueber volle Fahrt hinaus nicht mehr"), UpdateDirt(Params, 0.2f, Mud, Full * 3.f, 0.f, 30.f), AfterMud, 1e-5f);
	TestEqual(TEXT("nasser Boden: doppelt"), UpdateDirt(Params, 0.2f, Mud, Full, 1.f, 10.f),
		0.2f + (RateFor(Params, Mud) * Params.WetGroundFactor - Params.RainWashPerSecond) * 10.f, 1e-4f);
	TestTrue(TEXT("Regen waescht im Stand"), UpdateDirt(Params, 0.5f, Terrain, 0.f, 1.f, 60.f) < 0.5f);
	TestTrue(TEXT("Strasse macht sauber"), UpdateDirt(Params, 0.5f, Road, Full, 0.f, 60.f) < 0.5f);
	TestEqual(TEXT("nie ueber 1"), UpdateDirt(Params, 0.9f, Mud, Full, 1.f, 1000.f), 1.f, 1e-6f);
	TestEqual(TEXT("nie unter 0"), UpdateDirt(Params, 0.1f, Water, Full, 0.f, 1000.f), 0.f, 1e-6f);
	TestEqual(TEXT("negative Zeit aendert nichts"), UpdateDirt(Params, 0.3f, Mud, Full, 0.f, -5.f), 0.3f, 1e-6f);

	// 3) Anstrichfarben: fehlende werden mit der letzten aufgefuellt
	FMilCamouflage Camo;
	TestFalse(TEXT("ohne Farben nicht gesetzt"), Camo.IsSet());
	TestEqual(TEXT("ohne Farben: Rueckfall"), CamoColor(Camo, 2, FLinearColor::Red), FLinearColor::Red);
	Camo.Colors = { FLinearColor::Green, FLinearColor::Blue };
	TestEqual(TEXT("Farbe 1"), CamoColor(Camo, 1, FLinearColor::Red), FLinearColor::Blue);
	TestEqual(TEXT("Farbe 3 = letzte"), CamoColor(Camo, 3, FLinearColor::Red), FLinearColor::Blue);
	return true;
}

namespace
{
	struct FVehicleSnapshot
	{
		TArray<FVector> Locations;
		TArray<float> Yaws, Speeds, Fuel;
		TArray<bool> Destroyed;

		static FVehicleSnapshot Take(const FMilVehicleStore& Store)
		{
			FVehicleSnapshot S;
			for (int32 i = 0; i < Store.Num(); ++i)
			{
				S.Locations.Add(Store.GetTransforms()[i].Location);
				S.Yaws.Add(Store.GetTransforms()[i].Yaw);
				S.Speeds.Add(Store.GetMotions()[i].Speed);
				S.Fuel.Add(Store.GetStates()[i].Fuel);
				S.Destroyed.Add(Store.GetStates()[i].bDestroyed);
			}
			return S;
		}

		bool operator==(const FVehicleSnapshot& O) const
		{
			return Locations == O.Locations && Yaws == O.Yaws && Speeds == O.Speeds && Fuel == O.Fuel && Destroyed == O.Destroyed;
		}
	};

	float ScalarOf(UMaterialInstanceDynamic* Material, FName Name)
	{
		float Value = -1.f;
		if (Material)
		{
			Material->GetScalarParameterValue(FHashedMaterialParameterInfo(Name), Value);
		}
		return Value;
	}
}

// FM-1: Werkstoffsystem an echten Fahrzeugen. "Verschmutzung steigt mit der Fahrt, Simulation unveraendert":
// Die Verschmutzung lebt im Darstellungs-Actor; der Fahrzeugspeicher ist vor und nach dem Fortschreiben gleich.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleLookWorldTest, "MilSim.Game.Integration.VehicleLook",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleLookWorldTest::RunTest(const FString& Parameters)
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
		UMilVehicleRepresentationSubsystem* Representation = World->GetSubsystem<UMilVehicleRepresentationSubsystem>();
		const UMilVehicleDefinition* Leopard = LoadObject<UMilVehicleDefinition>(nullptr,
			TEXT("/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_DEU_Leopard2A7.DA_Vehicle_DEU_Leopard2A7"));
		const UMilVehicleDefinition* Jeep = LoadObject<UMilVehicleDefinition>(nullptr, TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Jeep.DA_Vehicle_Jeep"));
		if (!TestNotNull(TEXT("Leopard"), Leopard) || !TestNotNull(TEXT("Jeep"), Jeep) || !TestNotNull(TEXT("Darstellung"), Representation))
		{
			return true;
		}
		FMilVehicleSpawnParams Params;
		Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		Params.Location = FVector(-5000.f, 3000.f, 0.f);
		const FMilVehicleId TankId = Vehicles->CreateVehicle(*Leopard, Params);
		Params.Location = FVector(-5000.f, 6000.f, 0.f);
		const FMilVehicleId JeepId = Vehicles->CreateVehicle(*Jeep, Params);
		Simulation->RunStepsImmediately(1);
		AMilVehicleRepresentationActor* Tank = Representation->FindActor(TankId);
		AMilVehicleRepresentationActor* Car = Representation->FindActor(JeepId);
		if (!TestNotNull(TEXT("Panzer dargestellt"), Tank) || !TestNotNull(TEXT("Jeep dargestellt"), Car))
		{
			return true;
		}
		if (!TestTrue(TEXT("Vorlagenmaterial M_MilVehicle geladen"), Tank->UsesLookMaterial() && Car->UsesLookMaterial()))
		{
			return true;
		}
		const FMilVehicleLookParams& Look = GetDefault<UMilSimSettings>()->VehicleLook;
		TestEqual(TEXT("Ausgangsverschmutzung"), Tank->GetDirt(), Look.StartDirt, 1e-4f);

		// Anstrich: der Leopard traegt den Anstrich Deutschlands, der Jeep den allgemeinen
		TArray<const UMilNationDefinition*> Nations;
		UMilForceCatalog::FindNations(Nations);
		const UMilNationDefinition* const* Germany = Nations.FindByPredicate([&](const UMilNationDefinition* N) { return N && N->Nation == Leopard->Real.Nation; });
		if (TestNotNull(TEXT("Nation des Leopard"), Germany) && TestTrue(TEXT("Deutschland hat einen Anstrich"), (*Germany)->Camouflage.IsSet()))
		{
			// Seit FM-5 ist der Leopard ein echtes Modell: dann traegt die Wanne des Modells den Anstrich, sonst die
			// Gruppen des Platzhalters
			TArray<UMaterialInstanceDynamic*> HullMaterials;
			if (Tank->UsesModel())
			{
				HullMaterials.Add(Cast<UMaterialInstanceDynamic>(Tank->GetModelHull()->GetMaterial(0)));
			}
			for (int32 g = 0; g < Tank->GetPlaceholderBody()->GetDrawGroupCount(); ++g)
			{
				HullMaterials.Add(Tank->GetPlaceholderBody()->GetGroupMaterial(g));
			}
			bool bFoundCamo = false;
			for (UMaterialInstanceDynamic* Material : HullMaterials)
			{
				FLinearColor Color0;
				if (Material && ScalarOf(Material, TEXT("CamoAmount")) > 0.5f
					&& Material->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("CamoColor0")), Color0))
				{
					bFoundCamo = true;
					TestTrue(TEXT("Wanne: Farbe 0 der Nation"), Color0.Equals((*Germany)->Camouflage.Colors[0], 1e-3f));
				}
			}
			TestTrue(TEXT("Wanne traegt den Anstrich"), bFoundCamo);
		}

		// Fahrt: Verschmutzung steigt; der Fahrzeugspeicher bleibt unberuehrt
		FMilVehicleStore& Store = Vehicles->GetStoreMutable();
		const int32 TankIndex = Store.IndexOf(TankId);
		Store.GetMotionsMutable()[TankIndex].Speed = 1000.f;	// 36 km/h
		const FVehicleSnapshot Before = FVehicleSnapshot::Take(Store);
		const float DirtBefore = Tank->GetDirt();
		const float CarBefore = Car->GetDirt();
		for (int32 k = 0; k < 60; ++k)
		{
			Representation->UpdateLook(1.f);
		}
		TestTrue(FString::Printf(TEXT("Panzer: Verschmutzung steigt mit der Fahrt (%.3f -> %.3f)"), DirtBefore, Tank->GetDirt()), Tank->GetDirt() > DirtBefore + 0.05f);
		TestEqual(TEXT("Jeep im Stand: unveraendert"), Car->GetDirt(), CarBefore, 1e-5f);
		TestTrue(TEXT("Material hat den Wert bekommen"), FMath::Abs(Tank->GetAppliedDirt() - Tank->GetDirt()) <= Look.ApplyThreshold + 1e-4f);
		TestTrue(TEXT("Fahrzeugspeicher unveraendert (Darstellung schreibt nicht zurueck)"), FVehicleSnapshot::Take(Store) == Before);
		Store.GetMotionsMutable()[TankIndex].Speed = 0.f;

		// Zerstoert: ausgebrannter Werkstoff statt Toenung
		Tank->SetDestroyed(true);
		TestEqual(TEXT("zerstoert: Brand 1"), Tank->GetBurn(), 1.f, 1e-6f);
		UMaterialInstanceDynamic* BurnMaterial = Tank->UsesModel() ? Cast<UMaterialInstanceDynamic>(Tank->GetModelHull()->GetMaterial(0))
			: Tank->GetPlaceholderBody()->GetGroupMaterial(0);
		TestEqual(TEXT("zerstoert: im Material"), ScalarOf(BurnMaterial, TEXT("Burn")), 1.f, 1e-6f);
		Tank->SetDestroyed(false);
		TestEqual(TEXT("wieder heil: Brand 0"), Tank->GetBurn(), 0.f, 1e-6f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// FM-3: Echtes Modell im Spiel. Der Boxer hat einen Eintrag im Modellkatalog: Wanne und drehbare Waffenstation statt
// Platzhalter, Station im Drehpunkt-Socket, Werkstoff (Detailkarte, Schmutz, Brand) an beiden Teilen. Ohne Modelle
// (Einstellung aus) bleibt er Platzhalter.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleModelWorldTest, "MilSim.Game.Integration.VehicleModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilVehicleModelWorldTest::RunTest(const FString& Parameters)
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
		UMilVehicleRepresentationSubsystem* Representation = World->GetSubsystem<UMilVehicleRepresentationSubsystem>();
		const UMilVehicleDefinition* Boxer = LoadObject<UMilVehicleDefinition>(nullptr,
			TEXT("/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_DEU_Boxer.DA_Vehicle_DEU_Boxer"));
		if (!TestNotNull(TEXT("Boxer"), Boxer) || !TestNotNull(TEXT("Darstellung"), Representation))
		{
			return true;
		}
		const FMilVehicleModel* Entry = Representation->ResolveModel(*Boxer);
		if (!TestNotNull(TEXT("Boxer im Modellkatalog (import_vehicle_models.py gelaufen?)"), Entry))
		{
			return true;
		}
		FMilVehicleSpawnParams Params;
		Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		Params.Location = FVector(-5000.f, 3000.f, 0.f);
		const FMilVehicleId Id = Vehicles->CreateVehicle(*Boxer, Params);
		Simulation->RunStepsImmediately(1);
		AMilVehicleRepresentationActor* Actor = Representation->FindActor(Id);
		if (!TestNotNull(TEXT("Boxer dargestellt"), Actor) || !TestTrue(TEXT("echtes Modell statt Platzhalter"), Actor->UsesModel()))
		{
			return true;
		}
		UStaticMeshComponent* Hull = Actor->GetModelHull();
		TestFalse(TEXT("kein zusammengesetzter Platzhalter"), Actor->GetPlaceholderBody()->IsBuilt());
		TestEqual(TEXT("Wanne ohne Kollision (Auswahl bleibt am Quader)"), Hull->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
		TestTrue(TEXT("Wanne wirft Schatten"), Hull->CastShadow);

		// Station im Drehpunkt-Socket, dreht um die Hochachse ohne zu wandern
		UStaticMeshComponent* Station = Actor->GetStationComponent(0);
		const UStaticMeshSocket* Pivot = Hull->GetStaticMesh()->FindSocket(FMilVehicleModel::TurretSocket(0));
		if (TestNotNull(TEXT("Stationsteil"), Station) && TestNotNull(TEXT("Socket Turret in der Wanne"), Pivot))
		{
			TestTrue(TEXT("Station im Drehpunkt"), Station->GetRelativeLocation().Equals(Pivot->RelativeLocation, 0.1));
			Actor->SetStationYaw(0, 90.f);
			TestEqual(TEXT("Station dreht"), Station->GetRelativeRotation().Yaw, 90.0, 0.01);
			TestTrue(TEXT("Station bleibt im Drehpunkt"), Station->GetRelativeLocation().Equals(Pivot->RelativeLocation, 0.1));
			TestNotNull(TEXT("Muendung am Stationsteil"), Station->GetStaticMesh()->FindSocket(TEXT("Muzzle_0")));
		}

		// Werkstoff: Instanz mit Detailkarte, Anstrich, Schmutz und Brand an Wanne und Station
		UMaterialInstanceDynamic* HullMaterial = Cast<UMaterialInstanceDynamic>(Hull->GetMaterial(0));
		UMaterialInstanceDynamic* StationMaterial = Station ? Cast<UMaterialInstanceDynamic>(Station->GetMaterial(0)) : nullptr;
		if (TestNotNull(TEXT("Wanne: dynamische Instanz"), HullMaterial) && TestNotNull(TEXT("Station: dynamische Instanz"), StationMaterial))
		{
			TestEqual(TEXT("Detailkarte an"), ScalarOf(HullMaterial, TEXT("UseDetailMap")), 1.f, 1e-6f);
			TestEqual(TEXT("Anstrich an"), ScalarOf(HullMaterial, TEXT("CamoAmount")), 1.f, 1e-6f);
			Actor->SetDirt(0.8f);
			TestEqual(TEXT("Schmutz an der Wanne"), ScalarOf(HullMaterial, TEXT("Dirt")), 0.8f, 1e-4f);
			TestEqual(TEXT("Schmutz an der Station"), ScalarOf(StationMaterial, TEXT("Dirt")), 0.8f, 1e-4f);
			Actor->SetDestroyed(true);
			TestEqual(TEXT("Brand an der Wanne"), ScalarOf(HullMaterial, TEXT("Burn")), 1.f, 1e-6f);
			Actor->SetDestroyed(false);
		}

		// FM-5: Hubschrauber mit drehendem Rotor in der Nabe; zerstoert steht er still
		const UMilVehicleDefinition* Apache = LoadObject<UMilVehicleDefinition>(nullptr,
			TEXT("/Game/MilSim/Data/Real/Aircraft/DA_Vehicle_USA_AH64E.DA_Vehicle_USA_AH64E"));
		if (TestNotNull(TEXT("AH-64E"), Apache) && Representation->ResolveModel(*Apache))
		{
			Params.Location = FVector(-9000.f, 3000.f, 0.f);
			const FMilVehicleId HeliId = Vehicles->CreateVehicle(*Apache, Params);
			Simulation->RunStepsImmediately(1);
			AMilVehicleRepresentationActor* Heli = Representation->FindActor(HeliId);
			UStaticMeshComponent* Rotor = Heli ? Heli->GetRotorComponent() : nullptr;
			if (TestNotNull(TEXT("Hubschrauber mit Rotor"), Rotor))
			{
				const UStaticMeshSocket* Hub = Heli->GetModelHull()->GetStaticMesh()->FindSocket(FMilVehicleModel::RotorSocket());
				TestTrue(TEXT("Rotor in der Nabe"), Hub && Rotor->GetRelativeLocation().Equals(Hub->RelativeLocation, 0.1));
				const double Before = Rotor->GetRelativeRotation().Yaw;
				Heli->UpdateRotor(0.1f);
				TestTrue(TEXT("Rotor dreht"), !FMath::IsNearlyEqual(Rotor->GetRelativeRotation().Yaw, Before, 1.0));
				Heli->SetDestroyed(true);
				const double Stopped = Rotor->GetRelativeRotation().Yaw;
				Heli->UpdateRotor(0.1f);
				TestEqual(TEXT("zerstoert: Rotor steht"), Rotor->GetRelativeRotation().Yaw, Stopped, 1e-6);
			}
		}

		// Einstellung aus: derselbe Typ als Platzhalter
		UMilSimSettings* Settings = GetMutableDefault<UMilSimSettings>();
		Settings->bUseVehicleModels = false;
		Params.Location = FVector(-5000.f, 6000.f, 0.f);
		const FMilVehicleId PlainId = Vehicles->CreateVehicle(*Boxer, Params);
		Simulation->RunStepsImmediately(1);
		Settings->bUseVehicleModels = true;
		AMilVehicleRepresentationActor* Plain = Representation->FindActor(PlainId);
		if (TestNotNull(TEXT("zweiter Boxer dargestellt"), Plain))
		{
			TestFalse(TEXT("Modelle aus: Platzhalter"), Plain->UsesModel());
			TestTrue(TEXT("Modelle aus: zusammengesetzter Platzhalter"), Plain->GetPlaceholderBody()->IsBuilt());
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
