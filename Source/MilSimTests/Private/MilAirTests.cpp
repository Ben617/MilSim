#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilAir.h"
#include "MilCombatSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel C Luftstreitkraefte (docs/CONCEPT_AIR.md)

namespace MilAirTest
{
	UWorld* World() { return AutomationCommon::GetAnyGameWorld(); }

	const UMilVehicleDefinition* LoadVehicle(const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	}

	const UMilWeaponDefinition* LoadWeapon(const TCHAR* Name)
	{
		return LoadObject<UMilWeaponDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Weapons/%s.%s"), Name, Name));
	}
}

// C-M1: Hoehenstufen, Reichweite der Waffen nach oben, Erfassbarkeit, Taeuschkoerper, Notlandung (rein)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirBandsTest, "MilSim.Core.Air.Bands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirBandsTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	FMilAirBands Bands;
	TestEqual(TEXT("Tiefflug 25 m"), MilSim::Air::BandAltitude(EMilAltitudeBand::NapOfEarth, Bands), 2500.f);
	TestEqual(TEXT("am Boden 0"), MilSim::Air::BandAltitude(EMilAltitudeBand::Ground, Bands), 0.f);
	TestTrue(TEXT("Hoch ueber Normal"), MilSim::Air::BandAltitude(EMilAltitudeBand::High, Bands) > MilSim::Air::BandAltitude(EMilAltitudeBand::Low, Bands));
	TestTrue(TEXT("Stufe aus der Hoehe"), MilSim::Air::BandOfAltitude(0.f, Bands) == EMilAltitudeBand::Ground
		&& MilSim::Air::BandOfAltitude(2600.f, Bands) == EMilAltitudeBand::NapOfEarth
		&& MilSim::Air::BandOfAltitude(11000.f, Bands) == EMilAltitudeBand::Low
		&& MilSim::Air::BandOfAltitude(60000.f, Bands) == EMilAltitudeBand::High);
	// Reichweite nach oben
	TestTrue(TEXT("Gewehr nur im Tiefflug"), MilSim::Air::CanReach(EMilAirReach::NapOfEarth, EMilAltitudeBand::NapOfEarth)
		&& !MilSim::Air::CanReach(EMilAirReach::NapOfEarth, EMilAltitudeBand::Low)
		&& !MilSim::Air::CanReach(EMilAirReach::NapOfEarth, EMilAltitudeBand::High));
	TestTrue(TEXT("schweres MG bis zur normalen Hoehe"), MilSim::Air::CanReach(EMilAirReach::Low, EMilAltitudeBand::Low)
		&& !MilSim::Air::CanReach(EMilAirReach::Low, EMilAltitudeBand::High));
	TestTrue(TEXT("Flugabwehr in allen Hoehen"), MilSim::Air::CanReach(EMilAirReach::High, EMilAltitudeBand::High));
	TestFalse(TEXT("Panzerkanone nicht gegen Luftziele"), MilSim::Air::CanReach(EMilAirReach::None, EMilAltitudeBand::NapOfEarth));
	TestTrue(TEXT("am Boden trifft jede Waffe"), MilSim::Air::CanReach(EMilAirReach::None, EMilAltitudeBand::Ground));
	// Erfassbarkeit
	TestTrue(TEXT("Tiefflug schlechter zu sehen als hoch"), MilSim::Air::DetectionFactor(EMilAltitudeBand::NapOfEarth) < MilSim::Air::DetectionFactor(EMilAltitudeBand::High));
	// Taeuschkoerper: verbrauchen sich, wirken nicht immer, ohne Vorrat nie
	FRandomStream Random(1234);
	int32 Remaining = 4, Defeated = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		Defeated += MilSim::Air::DefeatsMissile(Remaining, 0.5f, Random) ? 1 : 0;
	}
	TestEqual(TEXT("vier Saetze verbraucht"), Remaining, 0);
	TestTrue(FString::Printf(TEXT("manche wirken (%d von 4)"), Defeated), Defeated >= 1 && Defeated <= 3);
	TestFalse(TEXT("ohne Vorrat keine Wirkung"), MilSim::Air::DefeatsMissile(Remaining, 1.f, Random));
	// Notlandung nur fuer Drehfluegler
	TestTrue(TEXT("Hubschrauber notlandet"), MilSim::Air::CanForceLand(true, 0.2f));
	TestFalse(TEXT("unbeschaedigt keine Notlandung"), MilSim::Air::CanForceLand(true, 0.9f));
	TestFalse(TEXT("Starrfluegler stuerzt ab"), MilSim::Air::CanForceLand(false, 0.2f));

	// Inhalte: Reichweiten und Flugwerte gesetzt
	const UMilWeaponDefinition* Rifle = LoadWeapon(TEXT("DA_Weapon_Rifle"));
	const UMilWeaponDefinition* Sam = LoadWeapon(TEXT("DA_Weapon_SAM"));
	const UMilWeaponDefinition* Cannon = LoadWeapon(TEXT("DA_Weapon_TankCannon"));
	TestTrue(TEXT("Gewehr: Tiefflug"), Rifle && Rifle->Stats.AirReach == EMilAirReach::NapOfEarth);
	TestTrue(TEXT("Flugabwehr-Flugkoerper: alle Hoehen"), Sam && Sam->Stats.AirReach == EMilAirReach::High);
	TestTrue(TEXT("Panzerkanone: keine Luftziele"), Cannon && Cannon->Stats.AirReach == EMilAirReach::None);
	const UMilVehicleDefinition* Heli = LoadVehicle(TEXT("DA_Vehicle_TransportHeli"));
	TestTrue(TEXT("Hubschrauber: Drehfluegler mit Taeuschkoerpern"), Heli && Heli->Flight.bRotaryWing && Heli->Flight.Countermeasures > 0);
	return true;
}

// C-M1: im Spiel - Hoehenstufe wird angeflogen, nur Waffen mit genug Reichweite nehmen das Luftziel auf, Notlandung nach schwerem Treffer
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirAltitudeTest, "MilSim.Game.Integration.AirAltitude",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirAltitudeTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = World();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		const UMilVehicleDefinition* Definition = LoadVehicle(TEXT("DA_Vehicle_TransportHeli"));
		if (!TestNotNull(TEXT("Transporthubschrauber"), Definition))
		{
			return true;
		}
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		UMilVehicleMovementSubsystem* Movement = W->GetSubsystem<UMilVehicleMovementSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		// Gruppe (Luft) mit Hubschrauber und Besatzung: ohne Piloten sinkt das Luftfahrzeug zu Boden
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_SquadAir.DA_Org_SquadAir"));
		if (!TestNotNull(TEXT("Gruppe (Luft)"), Template))
		{
			return true;
		}
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")),
			FTransform(FVector(0.f, 8000.f, 0.f)), 250.f);
		W->GetSubsystem<UMilCrewSubsystem>()->MountImmediately(Org);
		Simulation->RunStepsImmediately(4);
		TArray<FMilVehicleId> OrgVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Org, OrgVehicles);
		const FMilVehicleId Heli = OrgVehicles.IsEmpty() ? FMilVehicleId() : OrgVehicles[0];
		if (!TestTrue(TEXT("Hubschrauber mit Besatzung"), Heli.IsValid() && Movement->CanDrive(Heli)))
		{
			return true;
		}
		FMilVehicleStore& Store = Vehicles->GetStoreMutable();
		const int32 Index = Store.IndexOf(Heli);
		TestTrue(TEXT("Hoehenstufe aus der Definition"), Store.GetMotions()[Index].Band == Definition->Flight.DefaultBand);
		TestTrue(TEXT("Taeuschkoerper geladen"), Store.GetRuntimes()[Index].Countermeasures == Definition->Flight.Countermeasures);
		// In die Luft und auf Tiefflug: die Stufe wird angeflogen
		Store.GetMotionsMutable()[Index].bAirborne = true;
		Store.GetMotionsMutable()[Index].Altitude = Movement->GetBandAltitude(EMilAltitudeBand::Low);
		TestEqual(TEXT("Hoehenstufe befohlen"), Movement->SetAltitudeBand({ Heli }, EMilAltitudeBand::NapOfEarth), 1);
		Simulation->RunStepsImmediately(400);
		const float Nap = Movement->GetBandAltitude(EMilAltitudeBand::NapOfEarth);
		AddInfo(FString::Printf(TEXT("Hoehe nach dem Sinken: %.0f cm (Soll %.0f)"), Store.GetMotions()[Index].Altitude, Nap));
		TestTrue(TEXT("im Tiefflug"), FMath::IsNearlyEqual(Store.GetMotions()[Index].Altitude, Nap, 300.f));
		TestTrue(TEXT("Stufe aus der Hoehe erkannt"), MilSim::Air::BandOfAltitude(Store.GetMotions()[Index].Altitude,
			GetDefault<UMilSimSettings>()->AirBands) == EMilAltitudeBand::NapOfEarth);
		// Hoch: steigt wieder
		Movement->SetAltitudeBand({ Heli }, EMilAltitudeBand::High);
		Simulation->RunStepsImmediately(2000);
		const float High = Movement->GetBandAltitude(EMilAltitudeBand::High);
		AddInfo(FString::Printf(TEXT("Hoehe nach dem Steigen: %.0f cm (Soll %.0f)"), Store.GetMotions()[Index].Altitude, High));
		TestTrue(TEXT("auf grosser Hoehe"), Store.GetMotions()[Index].Altitude > High * 0.9f);
		// Notlandung: schwerer Treffer setzt den Hubschrauber zu Boden
		UMilCombatSubsystem* Combat = W->GetSubsystem<UMilCombatSubsystem>();
		for (int32 k = 0; k < 40 && !Store.GetStates()[Index].bForcedLanding && !Store.GetStates()[Index].bDestroyed; ++k)
		{
			Combat->ApplyVehicleHit(Index, 120.f, 200.f, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red")), FGameplayTag(), FVector(1.f, 0.f, 0.f));
		}
		TestTrue(TEXT("Notlandung ausgeloest"), Store.GetStates()[Index].bForcedLanding || Store.GetStates()[Index].bDestroyed);
		if (Store.GetStates()[Index].bForcedLanding && !Store.GetStates()[Index].bDestroyed)
		{
			Simulation->RunStepsImmediately(2000);
			AddInfo(FString::Printf(TEXT("Hoehe nach der Notlandung: %.0f cm"), Store.GetMotions()[Index].Altitude));
			TestFalse(TEXT("am Boden"), Store.GetMotions()[Index].bAirborne);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
