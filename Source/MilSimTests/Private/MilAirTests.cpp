#include "Misc/AutomationTest.h"
#include "MilLogisticsSubsystem.h"
#include "MilAirLift.h"
#include "MilVehicleSystemsSubsystem.h"
#include "MilDroneSubsystem.h"
#include "MilAirSupportSubsystem.h"
#include "MilStructureActor.h"
#include "MilPerceptionSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilAir.h"
#include "MilAirMunition.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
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

	const UMilAirMunitionDefinition* LoadMunition(const TCHAR* Name)
	{
		return LoadObject<UMilAirMunitionDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/AirMunitions/%s.%s"), Name, Name));
	}

	const UMilAirLoadout* LoadLoadout(const TCHAR* Name)
	{
		return LoadObject<UMilAirLoadout>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/AirMunitions/%s.%s"), Name, Name));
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

// C-M2: Raketen und Bomben - Streuung nach Abwurfhoehe und Lenkung, Abwurfreihe, Submunition mit Blindgaengern (rein)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirMunitionTest, "MilSim.Core.Air.Munition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirMunitionTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	const UMilAirMunitionDefinition* Bomb = LoadMunition(TEXT("DA_AirMunition_Bomb500"));
	const UMilAirMunitionDefinition* Laser = LoadMunition(TEXT("DA_AirMunition_LGB500"));
	const UMilAirMunitionDefinition* Cluster = LoadMunition(TEXT("DA_AirMunition_Cluster"));
	const UMilAirMunitionDefinition* Bunker = LoadMunition(TEXT("DA_AirMunition_BunkerBuster"));
	if (!TestTrue(TEXT("Munition vorhanden"), Bomb && Laser && Cluster && Bunker))
	{
		return false;
	}
	// Streuung: ungelenkt waechst sie mit der Abwurfhoehe, gelenkt bleibt sie klein
	const float LowDrop = MilSim::AirMunition::Dispersion(*Bomb, 10000.f, 10000.f, false);
	const float HighDrop = MilSim::AirMunition::Dispersion(*Bomb, 100000.f, 10000.f, false);
	const float Fast = MilSim::AirMunition::Dispersion(*Bomb, 10000.f, 30000.f, false);
	AddInfo(FString::Printf(TEXT("Freifallbombe: 100 m -> %.0f m, 1000 m -> %.0f m, schnell -> %.0f m"), LowDrop / 100.f, HighDrop / 100.f, Fast / 100.f));
	TestTrue(TEXT("hoeher geworfen streut mehr"), HighDrop > LowDrop * 2.f);
	TestTrue(TEXT("schneller geworfen streut mehr"), Fast > LowDrop);
	const float Marked = MilSim::AirMunition::Dispersion(*Laser, 100000.f, 30000.f, true);
	const float Unmarked = MilSim::AirMunition::Dispersion(*Laser, 100000.f, 30000.f, false);
	AddInfo(FString::Printf(TEXT("Gelenkte Bombe: markiert %.0f m, ohne Markierung %.0f m"), Marked / 100.f, Unmarked / 100.f));
	TestTrue(TEXT("markiert sehr genau"), Marked <= Laser->BaseDispersion && Marked < HighDrop * 0.2f);
	TestTrue(TEXT("ohne Markierung deutlich ungenauer"), Unmarked > Marked * 5.f);
	// Abwurfreihe: Punkte entlang der Anflugachse, Mitte auf dem Ziel
	TArray<FVector> Stick;
	MilSim::AirMunition::StickPoints(FVector(1000.f, 2000.f, 0.f), FVector(1.f, 0.f, 0.f), 4, 3000.f, Stick);
	TestEqual(TEXT("vier Punkte in der Reihe"), Stick.Num(), 4);
	TestTrue(TEXT("Reihe laeuft entlang der Achse"), FMath::IsNearlyEqual(Stick[1].X - Stick[0].X, 3000.f, 1.f) && FMath::IsNearlyEqual(Stick[0].Y, 2000.f, 1.f));
	TestTrue(TEXT("Mitte auf dem Ziel"), FMath::IsNearlyEqual((Stick[0].X + Stick[3].X) * 0.5f, 1000.f, 1.f));
	// Submunition: Wirkteile in der Flaeche, einige Blindgaenger
	FRandomStream Random(99);
	TArray<FVector> Live, Duds;
	const int32 LiveCount = MilSim::AirMunition::SubmunitionPoints(*Cluster, FVector::ZeroVector, Random, Live, Duds);
	AddInfo(FString::Printf(TEXT("Streubombe: %d scharf, %d Blindgaenger"), LiveCount, Duds.Num()));
	TestEqual(TEXT("alle Wirkteile verteilt"), LiveCount + Duds.Num(), Cluster->Submunitions);
	TestTrue(TEXT("einige Blindgaenger"), Duds.Num() > 0 && Duds.Num() < Cluster->Submunitions / 2);
	bool bInside = true;
	for (const FVector& Point : Live) { bInside &= FVector::Dist2D(Point, FVector::ZeroVector) <= Cluster->SubmunitionRadius + 1.f; }
	TestTrue(TEXT("Wirkteile in der Flaeche"), bInside);
	// Katalog: bunkerbrechend mit hohem Durchschlag, Beladungen vollstaendig
	TestTrue(TEXT("bunkerbrechend: Durchschlag und Bauwerksfaktor"), Bunker->Penetration > 500.f && Bunker->StructureDamageFactor > 2.f);
	const UMilAirLoadout* AntiTank = LoadLoadout(TEXT("DA_AirLoadout_AntiTank"));
	const UMilAirLoadout* Carpet = LoadLoadout(TEXT("DA_AirLoadout_CarpetBombing"));
	TestTrue(TEXT("Beladung Panzerjagd"), AntiTank && AntiTank->TotalRounds() == 8);
	TestTrue(TEXT("Beladung Bombenteppich"), Carpet && Carpet->TotalRounds() >= 20);
	return true;
}

// C-M2: im Spiel - Abwurfreihe trifft die Flaeche, gelenkte Bombe trifft das markierte Ziel, Streubombe hinterlaesst Blindgaenger,
// bunkerbrechende Bombe zerstoert ein Gebaeude, Brand moeglich
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirStrikeTest, "MilSim.Game.Integration.AirStrike",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirStrikeTest::RunTest(const FString& Parameters)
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
		UMilCombatSubsystem* Combat = W->GetSubsystem<UMilCombatSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = W->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// Freifallbomben in Reihe auf eine rote Gruppe
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		const UMilAirMunitionDefinition* Bomb = LoadMunition(TEXT("DA_AirMunition_Bomb500"));
		if (!TestTrue(TEXT("Gruppe und Bombe"), SquadTemplate && Bomb))
		{
			return true;
		}
		const FVector TargetAt(-4000.f, 4000.f, 0.f);
		const FMilOrgId RedSquad = Orgs->SpawnFromTemplate(*SquadTemplate, Red, FTransform(TargetAt), 150.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(RedSquad, RedUnits);
		int32 AliveBefore = 0;
		for (const FMilUnitId U : RedUnits) { AliveBefore += Store.CanAct(U) ? 1 : 0; }
		FMilAirRelease Release;
		Release.Munition = Bomb;
		Release.Count = 4;
		Release.Spacing = 2000.f;
		Release.ReleaseLocation = TargetAt + FVector(-12000.f, 0.f, 20000.f);
		Release.Direction = FVector(1.f, 0.f, 0.f);
		Release.Speed = 15000.f;
		Release.Target = TargetAt;
		Release.Faction = Blue;
		Release.Seed = 4711;
		TestEqual(TEXT("vier Bomben geloest"), Combat->ReleaseAirMunition(Release), 4);
		TestTrue(TEXT("Bomben im Flug"), Combat->NumAirMunitionsInFlight() == 4);
		Simulation->RunStepsImmediately(200);
		TestEqual(TEXT("alle eingeschlagen"), Combat->NumAirMunitionsInFlight(), 0);
		int32 AliveAfter = 0;
		for (const FMilUnitId U : RedUnits) { AliveAfter += Store.CanAct(U) ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("Bombenreihe: %d von %d Soldaten ausgefallen"), AliveBefore - AliveAfter, AliveBefore));
		TestTrue(TEXT("Bombenreihe wirkt"), AliveAfter < AliveBefore);

		// Gelenkte Bombe auf ein markiertes Fahrzeug: Volltreffer
		const UMilVehicleDefinition* TankDef = LoadVehicle(TEXT("DA_Vehicle_Tank"));
		const UMilAirMunitionDefinition* Laser = LoadMunition(TEXT("DA_AirMunition_ATGM"));
		if (TestTrue(TEXT("Panzer und Flugkoerper"), TankDef && Laser))
		{
			FMilVehicleSpawnParams Params;
			Params.Faction = Red;
			Params.Location = FVector(4000.f, -4000.f, 0.f);
			const FMilVehicleId Tank = W->GetSubsystem<UMilVehicleSubsystem>()->CreateVehicle(*TankDef, Params);
			const int32 Before = Combat->GetFactionStats(Blue).VehicleHits;
			FMilAirRelease Guided;
			Guided.Munition = Laser;
			Guided.Count = 1;
			Guided.ReleaseLocation = Params.Location + FVector(-8000.f, 0.f, 10000.f);
			Guided.Direction = FVector(1.f, 0.f, 0.f);
			Guided.Speed = 8000.f;
			Guided.Target = Params.Location;
			Guided.TargetVehicle = Tank;
			Guided.bMarked = true;
			Guided.Faction = Blue;
			Guided.Seed = 23;
			Combat->ReleaseAirMunition(Guided);
			Simulation->RunStepsImmediately(200);
			TestTrue(TEXT("gelenkter Flugkoerper trifft das markierte Fahrzeug"), Combat->GetFactionStats(Blue).VehicleHits > Before);
		}

		// Streubombe: Blindgaenger bleiben als Gefahr liegen
		const UMilAirMunitionDefinition* Cluster = LoadMunition(TEXT("DA_AirMunition_Cluster"));
		if (TestNotNull(TEXT("Streubombe"), Cluster))
		{
			const int32 FieldsBefore = Engineering->GetMinefields().Num();
			FMilAirRelease Area;
			Area.Munition = Cluster;
			Area.Count = 1;
			Area.ReleaseLocation = FVector(0.f, -8000.f, 15000.f);
			Area.Target = FVector(0.f, -8000.f, 0.f);
			Area.Speed = 12000.f;
			Area.Faction = Blue;
			Area.Seed = 77;
			Combat->ReleaseAirMunition(Area);
			Simulation->RunStepsImmediately(200);
			TestTrue(TEXT("Blindgaenger als Gefahr liegen geblieben"), Engineering->GetMinefields().Num() > FieldsBefore);
		}

		// Bunkerbrechende Bombe auf eine Scheune: zerstoert sie (und kann sie entzuenden)
		const UMilStructureDefinition* Barn = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Building_Barn.DA_Building_Barn"));
		const UMilAirMunitionDefinition* Bunker = LoadMunition(TEXT("DA_AirMunition_BunkerBuster"));
		if (TestTrue(TEXT("Scheune und bunkerbrechende Bombe"), Barn && Bunker))
		{
			const FVector BarnAt(6000.f, 6000.f, 0.f);
			const int32 Index = Engineering->RegisterStructure(*Barn, BarnAt, 0.f, Red);
			FMilAirRelease Heavy;
			Heavy.Munition = Bunker;
			Heavy.Count = 1;
			Heavy.ReleaseLocation = BarnAt + FVector(-6000.f, 0.f, 12000.f);
			Heavy.Target = BarnAt;
			Heavy.bMarked = true;
			Heavy.Speed = 10000.f;
			Heavy.Faction = Blue;
			Heavy.Seed = 5;
			Combat->ReleaseAirMunition(Heavy);
			Simulation->RunStepsImmediately(300);
			const FMilStructureState& State = Engineering->GetStructures()[Index];
			AddInfo(FString::Printf(TEXT("Scheune nach dem Treffer: Zustand %.0f, zerstoert %d, Brand %.2f"), State.Health, State.bDestroyed, State.Fire));
			TestTrue(TEXT("Scheune schwer getroffen"), State.bDestroyed || State.Health < Barn->MaxHealth * 0.5f);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// C-M3: Kampfhubschrauber - Deckungsflug im Tiefflug, Pop-up-Angriff hinter Deckung (Hochhaus), Panzerabwehr-Flugkoerper trifft
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAttackHelicopterTest, "MilSim.Game.Integration.AttackHelicopter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAttackHelicopterTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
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
		const UMilVehicleDefinition* HeliDef = LoadVehicle(TEXT("DA_Vehicle_AttackHeli"));
		const UMilVehicleDefinition* TankDef = LoadVehicle(TEXT("DA_Vehicle_Tank"));
		const UMilOrgTemplate* CrewTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_AttackHeliCrew.DA_Org_AttackHeliCrew"));
		const UMilStructureDefinition* Highrise = LoadObject<UMilStructureDefinition>(nullptr, TEXT("/Game/MilSim/Data/Structures/DA_Building_Highrise.DA_Building_Highrise"));
		if (!TestTrue(TEXT("Kampfhubschrauber, Panzer, Besatzung, Hochhaus"), HeliDef && TankDef && CrewTemplate && Highrise))
		{
			return true;
		}
		TestTrue(TEXT("Deckungsflug und Pop-up vorgesehen"), HeliDef->Flight.bPopUpAttack
			&& HeliDef->Flight.DefaultBand == EMilAltitudeBand::NapOfEarth && HeliDef->Flight.Countermeasures > 0);
		TestEqual(TEXT("zwei Waffenstationen (Bordkanone, Flugkoerper)"), HeliDef->WeaponStations.Num(), 2);

		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		UMilVehicleMovementSubsystem* Movement = W->GetSubsystem<UMilVehicleMovementSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCombatSubsystem* Combat = W->GetSubsystem<UMilCombatSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// Hochhaus (30 m) zwischen Hubschrauber und Panzer: im Tiefflug (25 m) keine Sicht, nach dem Pop-up (100 m) schon
		const FVector HeliAt(-20000.f, 0.f, 0.f), BuildingAt(-11000.f, 0.f, 0.f), TankAt(12000.f, 0.f, 0.f);
		const FTransform BuildingTransform(FRotator::ZeroRotator, BuildingAt + FVector(0.f, 0.f, Highrise->GetTotalHeight() * 0.5f));
		AMilStructureActor* Building = W->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), BuildingTransform);
		Building->Definition = Highrise;
		Building->FinishSpawning(BuildingTransform);
		FMilVehicleSpawnParams TankParams;
		TankParams.Faction = Red;
		TankParams.Location = TankAt;
		const FMilVehicleId Tank = Vehicles->CreateVehicle(*TankDef, TankParams);
		const FMilOrgId Crew = Orgs->SpawnFromTemplate(*CrewTemplate, Blue, FTransform(HeliAt), 150.f);
		W->GetSubsystem<UMilCrewSubsystem>()->MountImmediately(Crew);
		Simulation->RunStepsImmediately(4);
		TArray<FMilVehicleId> CrewVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Crew, CrewVehicles);
		const FMilVehicleId Heli = CrewVehicles.IsEmpty() ? FMilVehicleId() : CrewVehicles[0];
		if (!TestTrue(TEXT("Kampfhubschrauber mit Besatzung"), Heli.IsValid() && Movement->CanDrive(Heli)))
		{
			return true;
		}
		FMilVehicleStore& Store = Vehicles->GetStoreMutable();
		const int32 Index = Store.IndexOf(Heli);
		// In die Luft, Deckungsflug
		Store.GetMotionsMutable()[Index].bAirborne = true;
		Store.GetMotionsMutable()[Index].Altitude = Movement->GetBandAltitude(EMilAltitudeBand::NapOfEarth);
		Movement->SetAltitudeBand({ Heli }, EMilAltitudeBand::NapOfEarth);
		TestTrue(TEXT("Deckungsstufe Tiefflug befohlen"), Store.GetMotions()[Index].Band == EMilAltitudeBand::NapOfEarth
			&& Store.GetMotions()[Index].BaseBand == EMilAltitudeBand::NapOfEarth);
		// Der Panzer ist bekannt (Aufklaerung) -> Pop-up, weil das Hochhaus die Sicht nimmt
		W->GetSubsystem<UMilPerceptionSubsystem>()->ReportVehicleSeen(Blue, Tank, TankAt);
		int32 Steps = 0;
		for (; Steps < 200 && Store.GetMotions()[Index].PopUpLeft <= 0.f; ++Steps)
		{
			W->GetSubsystem<UMilPerceptionSubsystem>()->ReportVehicleSeen(Blue, Tank, TankAt);
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Pop-up nach %.1f s, Hoehe %.0f cm"), Steps / 20.f, Store.GetMotions()[Index].Altitude));
		TestTrue(TEXT("Hubschrauber steigt zum Pop-up"), Store.GetMotions()[Index].PopUpLeft > 0.f
			&& Store.GetMotions()[Index].Band == EMilAltitudeBand::Low);
		// Waehrend des Pop-up feuert er auf den Panzer
		const int32 HitsBefore = Combat->GetFactionStats(Blue).VehicleHits;
		for (int32 k = 0; k < 900 && Combat->GetFactionStats(Blue).VehicleHits == HitsBefore; ++k)
		{
			W->GetSubsystem<UMilPerceptionSubsystem>()->ReportVehicleSeen(Blue, Tank, TankAt);
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Treffer auf den Panzer: %d"), Combat->GetFactionStats(Blue).VehicleHits - HitsBefore));
		TestTrue(TEXT("Kampfhubschrauber trifft den Panzer"), Combat->GetFactionStats(Blue).VehicleHits > HitsBefore);
		// Nach der Pop-up-Zeit sinkt er wieder in den Deckungsflug
		for (int32 k = 0; k < 400 && Store.GetMotions()[Index].PopUpLeft > 0.f; ++k)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestTrue(TEXT("sinkt wieder in den Deckungsflug"), Store.GetMotions()[Index].Band == EMilAltitudeBand::NapOfEarth);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// C-M4: Luftnahunterstuetzung - Anforderung vom Kartenrand, Anflug, Loesen ueber dem Ziel, Rueckflug; Vorrat begrenzt;
// Fliegerleittrupp markiert Ziele (nur er darf das); Erdkampfflugzeug nimmt ueber dem Gefechtsfeld ein weiteres Ziel an
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCloseAirSupportTest, "MilSim.Game.Integration.CloseAirSupport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCloseAirSupportTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Land_Test"))))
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
		const UMilVehicleDefinition* CasDef = LoadVehicle(TEXT("DA_Vehicle_CAS"));
		const UMilAirLoadout* Loadout = LoadLoadout(TEXT("DA_AirLoadout_GroundAttack"));
		const UMilOrgTemplate* FacTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamFAC.DA_Org_TeamFAC"));
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestTrue(TEXT("Erdkampfflugzeug, Beladung, Fliegerleittrupp, Gruppe"), CasDef && Loadout && FacTemplate && SquadTemplate))
		{
			return true;
		}
		TestFalse(TEXT("Erdkampfflugzeug ist ein Starrfluegler"), CasDef->Flight.bRotaryWing);
		UMilAirSupportSubsystem* AirSupport = W->GetSubsystem<UMilAirSupportSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// Vorrat: zwei Einsaetze, kurzer Anflug
		FMilAirSupportStock Stock;
		Stock.Faction = Blue;
		Stock.Aircraft = TSoftObjectPtr<UMilVehicleDefinition>(FSoftObjectPath(CasDef));
		Stock.Loadout = TSoftObjectPtr<UMilAirLoadout>(FSoftObjectPath(Loadout));
		Stock.Missions = 2;
		Stock.ApproachSeconds = 5.f;
		Stock.StationSeconds = 120.f;
		AirSupport->SetStock(Stock);
		TestEqual(TEXT("zwei Einsaetze verfuegbar"), AirSupport->GetMissionsLeft(Blue), 2);

		// Fliegerleittrupp und ein rotes Ziel
		const FVector TargetAt(20000.f, 30000.f, 0.f);
		TArray<FMilUnitId> FacUnits, RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(Orgs->SpawnFromTemplate(*FacTemplate, Blue, FTransform(FVector(-20000.f, 30000.f, 0.f)), 150.f), FacUnits);
		Orgs->GetModel().CollectUnitsRecursive(Orgs->SpawnFromTemplate(*SquadTemplate, Red, FTransform(TargetAt), 150.f), RedUnits);
		Simulation->RunStepsImmediately(2);
		// Markieren darf nur der Fliegerleittrupp
		FString Reason;
		TestFalse(TEXT("gewoehnlicher Soldat markiert nicht"), AirSupport->MarkTarget(RedUnits[0], TargetAt, FMilVehicleId(), 60.f, &Reason));
		TestTrue(FString::Printf(TEXT("Fliegerleittrupp markiert (%s)"), *Reason), AirSupport->MarkTarget(FacUnits[0], TargetAt, FMilVehicleId(), 120.f, &Reason));
		TestTrue(TEXT("Ziel gilt als markiert"), AirSupport->IsMarked(Blue, TargetAt, FMilVehicleId()));

		// Einsatz anfordern
		int32 AliveBefore = 0;
		for (const FMilUnitId U : RedUnits) { AliveBefore += Store.CanAct(U) ? 1 : 0; }
		const int32 Mission = AirSupport->RequestStrike(Blue, TargetAt, FMilVehicleId(), &Reason);
		if (!TestTrue(FString::Printf(TEXT("Einsatz angenommen (%s)"), *Reason), Mission != INDEX_NONE))
		{
			return true;
		}
		TestEqual(TEXT("Vorrat verbraucht"), AirSupport->GetMissionsLeft(Blue), 1);
		TestTrue(TEXT("im Anflug"), AirSupport->FindMission(Mission)->State == EMilAirMissionState::Approaching);
		// Anflug abwarten: das Flugzeug erscheint am Kartenrand
		int32 Steps = 0;
		for (; Steps < 300 && AirSupport->FindMission(Mission)->State == EMilAirMissionState::Approaching; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		const FMilAirMission* Active = AirSupport->FindMission(Mission);
		if (!TestTrue(FString::Printf(TEXT("Flugzeug ueber dem Gefechtsfeld nach %.1f s"), Steps / 20.f), Active && Active->Aircraft.IsValid()))
		{
			return true;
		}
		const FMilVehicleStore& VStore = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const int32 Index = VStore.IndexOf(Active->Aircraft);
		const FVector Entry = VStore.GetTransforms()[Index].Location;
		AddInfo(FString::Printf(TEXT("Eintritt bei %s, Entfernung zum Ziel %.0f m"), *Entry.ToCompactString(), FVector::Dist2D(Entry, TargetAt) / 100.f));
		TestTrue(TEXT("kommt vom Kartenrand"), FVector::Dist2D(Entry, TargetAt) > 50000.f);
		TestTrue(TEXT("fliegt in grosser Hoehe"), VStore.GetMotions()[Index].bAirborne && VStore.GetMotions()[Index].Altitude > 10000.f);
		// Anflug und Waffenwirkung
		for (Steps = 0; Steps < 2000 && AirSupport->FindMission(Mission) && AirSupport->FindMission(Mission)->RoundsLeft > 0; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		int32 AliveAfter = 0;
		for (const FMilUnitId U : RedUnits) { AliveAfter += Store.CanAct(U) ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("Nach dem Einsatz: %d von %d Soldaten ausgefallen (%.1f s)"), AliveBefore - AliveAfter, AliveBefore, Steps / 20.f));
		TestTrue(TEXT("Waffen geloest"), AirSupport->FindMission(Mission) == nullptr || AirSupport->FindMission(Mission)->RoundsLeft == 0);
		// Einschlaege abwarten
		Simulation->RunStepsImmediately(200);
		AliveAfter = 0;
		for (const FMilUnitId U : RedUnits) { AliveAfter += Store.CanAct(U) ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("Luftnahunterstuetzung wirkt (%d von %d ausgefallen)"), AliveBefore - AliveAfter, AliveBefore), AliveAfter < AliveBefore);
		// Rueckflug und Abflug
		for (Steps = 0; Steps < 4000 && AirSupport->NumActiveMissions() > 0; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Einsatz beendet nach weiteren %.1f s"), Steps / 20.f));
		TestEqual(TEXT("Flugzeug abgeflogen"), AirSupport->NumActiveMissions(), 0);
		// Vorrat erschoepft: keine weiteren Einsaetze
		TestTrue(TEXT("zweiter Einsatz moeglich"), AirSupport->RequestStrike(Blue, TargetAt) != INDEX_NONE);
		TestEqual(TEXT("Vorrat leer"), AirSupport->GetMissionsLeft(Blue), 0);
		TestEqual(TEXT("ohne Vorrat keine Anforderung"), AirSupport->RequestStrike(Blue, TargetAt, FMilVehicleId(), &Reason), INDEX_NONE);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// C-M5: Drohnen - Aufklaerungsdrohne kreist und deckt den Gegner auf, Loitering Munition stuerzt sich ins Ziel,
// ohne Verbindung kehrt die Drohne zurueck
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDroneTest, "MilSim.Game.Integration.Drones",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilDroneTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Land_Test"))))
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
		const UMilVehicleDefinition* ReconDef = LoadVehicle(TEXT("DA_Vehicle_ReconUAV"));
		const UMilVehicleDefinition* LoiterDef = LoadVehicle(TEXT("DA_Vehicle_LoiteringMunition"));
		const UMilVehicleDefinition* SmallDef = LoadVehicle(TEXT("DA_Vehicle_SmallUAV"));
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		const UMilVehicleDefinition* TankDef = LoadVehicle(TEXT("DA_Vehicle_Tank"));
		if (!TestTrue(TEXT("Drohnen, Gruppe, Panzer"), ReconDef && LoiterDef && SmallDef && SquadTemplate && TankDef))
		{
			return true;
		}
		TestTrue(TEXT("Drohnenwerte gesetzt"), ReconDef->Drone.bIsDrone && LoiterDef->Drone.bExpendable && SmallDef->Drone.ControlRange > 0.f);
		UMilDroneSubsystem* Drones = W->GetSubsystem<UMilDroneSubsystem>();
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		UMilPerceptionSubsystem* Perception = W->GetSubsystem<UMilPerceptionSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// Bediener (blau) und ein rotes Ziel weit weg
		const FVector OperatorAt(-30000.f, 20000.f, 0.f), EnemyAt(20000.f, 20000.f, 0.f);
		TArray<FMilUnitId> Crew, RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(Orgs->SpawnFromTemplate(*SquadTemplate, Blue, FTransform(OperatorAt), 150.f), Crew);
		Orgs->GetModel().CollectUnitsRecursive(Orgs->SpawnFromTemplate(*SquadTemplate, Red, FTransform(EnemyAt), 150.f), RedUnits);
		Simulation->RunStepsImmediately(2);

		// Aufklaerungsdrohne (ohne Verbindungsgrenze) kreist ueber dem Gegner und deckt ihn auf
		FMilVehicleSpawnParams Params;
		Params.Faction = Blue;
		Params.Location = OperatorAt;
		Params.FuelFraction = 1.f;
		const FMilVehicleId Recon = Vehicles->CreateVehicle(*ReconDef, Params);
		FString Reason;
		TestTrue(FString::Printf(TEXT("Drohne in Betrieb (%s)"), *Reason), Drones->Deploy(Recon, Crew[0], &Reason));
		TestTrue(TEXT("Aufklaerungsauftrag"), Drones->Loiter(Recon, EnemyAt, &Reason));
		const int32 Before = Drones->NumContactsReported();
		int32 Steps = 0;
		for (; Steps < 2400 && Drones->NumContactsReported() == Before; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Drohne meldet nach %.1f s (%d Kontakte)"), Steps / 20.f, Drones->NumContactsReported() - Before));
		TestTrue(TEXT("Drohne deckt den Gegner auf"), Drones->NumContactsReported() > Before);
		const FMilContactList* Known = Perception->FindContacts(Blue);
		TestTrue(TEXT("Gegner im Lagebild"), Known && Known->Find(RedUnits[0]) != nullptr);
		TestTrue(TEXT("Drohne kreist"), Drones->Find(Recon) && Drones->Find(Recon)->Task == EMilDroneTask::Loiter);

		// Loitering Munition stuerzt sich in einen Panzer
		FMilVehicleSpawnParams TankParams;
		TankParams.Faction = Red;
		TankParams.Location = EnemyAt + FVector(3000.f, 0.f, 0.f);
		const FMilVehicleId Tank = Vehicles->CreateVehicle(*TankDef, TankParams);
		Params.Location = OperatorAt + FVector(0.f, 2000.f, 0.f);
		const FMilVehicleId Loiter = Vehicles->CreateVehicle(*LoiterDef, Params);
		TestTrue(TEXT("Loitering Munition in Betrieb"), Drones->Deploy(Loiter, Crew[0], &Reason));
		TestTrue(TEXT("Ziel zugewiesen"), Drones->AssignTarget(Loiter, TankParams.Location, Tank, &Reason));
		const int32 HitsBefore = W->GetSubsystem<UMilCombatSubsystem>()->GetFactionStats(Blue).VehicleHits;
		for (Steps = 0; Steps < 4000 && Vehicles->GetStore().IndexOf(Loiter) != INDEX_NONE; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Loitering Munition schlaegt nach %.1f s ein"), Steps / 20.f));
		TestEqual(TEXT("Loitering Munition verbraucht sich"), Vehicles->GetStore().IndexOf(Loiter), INDEX_NONE);
		Simulation->RunStepsImmediately(100);
		TestTrue(TEXT("Treffer auf den Panzer"), W->GetSubsystem<UMilCombatSubsystem>()->GetFactionStats(Blue).VehicleHits > HitsBefore);

		// Kleindrohne mit kurzer Verbindung: ausser Reichweite kehrt sie zurueck
		Params.Location = OperatorAt;
		const FMilVehicleId Small = Vehicles->CreateVehicle(*SmallDef, Params);
		TestTrue(TEXT("Kleindrohne in Betrieb"), Drones->Deploy(Small, Crew[0], &Reason));
		Drones->Loiter(Small, EnemyAt, &Reason); // 500 m weg, die Verbindung der Kleindrohne reicht nur 300 m
		for (Steps = 0; Steps < 3000 && Drones->Find(Small) && Drones->Find(Small)->Task != EMilDroneTask::Returning; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Kleindrohne kehrt nach %.1f s zurueck"), Steps / 20.f));
		TestTrue(TEXT("ohne Verbindung kehrt die Kleindrohne zurueck"), Drones->Find(Small) && Drones->Find(Small)->Task == EMilDroneTask::Returning);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// C-M6: Bomber und Abstandswaffen - Bombenteppich deckt eine Flaeche, Abstandswaffen werden weit vor dem Ziel geloest,
// Anti-Radar-Flugkoerper trifft das strahlende Radar und verliert das abgeschaltete
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBomberTest, "MilSim.Game.Integration.Bomber",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilBomberTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	// Katalog und Abstandsweiten (rein)
	const UMilAirMunitionDefinition* Glide = LoadMunition(TEXT("DA_AirMunition_Glide"));
	const UMilAirMunitionDefinition* Cruise = LoadMunition(TEXT("DA_AirMunition_Cruise"));
	const UMilAirMunitionDefinition* Arm = LoadMunition(TEXT("DA_AirMunition_ARM"));
	const UMilAirMunitionDefinition* Bomb = LoadMunition(TEXT("DA_AirMunition_Bomb500"));
	if (!TestTrue(TEXT("Munition vorhanden"), Glide && Cruise && Arm && Bomb))
	{
		return false;
	}
	TestTrue(TEXT("Gleitbombe als Abstandswaffe"), Glide->StandoffRange > 500000.f);
	TestTrue(TEXT("Marschflugkoerper mit grosser Abstandsweite"), Cruise->StandoffRange > Glide->StandoffRange);
	TestEqual(TEXT("Freifallbombe ohne Abstandsweite"), Bomb->StandoffRange, 0.f);
	for (const TCHAR* Name : { TEXT("DA_Vehicle_TacticalBomber"), TEXT("DA_Vehicle_Bomber"), TEXT("DA_Vehicle_StrategicBomber") })
	{
		const UMilVehicleDefinition* Definition = LoadVehicle(Name);
		TestTrue(FString::Printf(TEXT("%s: Starrfluegler mit Taeuschkoerpern"), Name), Definition && !Definition->Flight.bRotaryWing
			&& Definition->Flight.Countermeasures > 0);
	}

	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Land_Test"))))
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
		UMilCombatSubsystem* Combat = W->GetSubsystem<UMilCombatSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		UMilVehicleSystemsSubsystem* Systems = W->GetSubsystem<UMilVehicleSystemsSubsystem>();
		UMilAirSupportSubsystem* AirSupport = W->GetSubsystem<UMilAirSupportSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// Bombenteppich: 24 Bomben in einer Reihe decken eine lange Flaeche
		const UMilAirMunitionDefinition* Bomb500 = LoadMunition(TEXT("DA_AirMunition_Bomb500"));
		const FVector CarpetAt(0.f, -20000.f, 0.f);
		FMilAirRelease Carpet;
		Carpet.Munition = Bomb500;
		Carpet.Count = 24;
		Carpet.Spacing = 2000.f;
		Carpet.ReleaseLocation = CarpetAt + FVector(-30000.f, 0.f, 50000.f);
		Carpet.Direction = FVector(1.f, 0.f, 0.f);
		Carpet.Speed = 24000.f;
		Carpet.Target = CarpetAt;
		Carpet.Faction = Blue;
		Carpet.Seed = 1234;
		TestEqual(TEXT("24 Bomben geloest"), Combat->ReleaseAirMunition(Carpet), 24);
		Simulation->RunStepsImmediately(300);
		TestEqual(TEXT("Teppich eingeschlagen"), Combat->NumAirMunitionsInFlight(), 0);

		// Anti-Radar-Flugkoerper gegen ein strahlendes Radar
		const UMilVehicleDefinition* RadarDef = LoadVehicle(TEXT("DA_Vehicle_RadarTruck"));
		const UMilAirMunitionDefinition* Arm = LoadMunition(TEXT("DA_AirMunition_ARM"));
		if (!TestTrue(TEXT("Radarfahrzeug und Anti-Radar-Flugkoerper"), RadarDef && Arm))
		{
			return true;
		}
		// Radarfahrzeug mit Besatzung: es muss erst aufbauen (SetupSeconds), bevor es strahlt
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const UMilOrgTemplate* RadarCrew = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_RadarTruckCrew.DA_Org_RadarTruckCrew"));
		if (!TestNotNull(TEXT("Radarbesatzung"), RadarCrew))
		{
			return true;
		}
		const FVector RadarAt(30000.f, -20000.f, 0.f);
		const FMilOrgId RadarOrg = Orgs->SpawnFromTemplate(*RadarCrew, Red, FTransform(RadarAt), 250.f);
		W->GetSubsystem<UMilCrewSubsystem>()->MountImmediately(RadarOrg);
		TArray<FMilVehicleId> RadarVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(RadarOrg, RadarVehicles);
		if (!TestTrue(TEXT("Radarfahrzeug erzeugt"), !RadarVehicles.IsEmpty()))
		{
			return true;
		}
		const FMilVehicleId Radar = RadarVehicles[0];
		FMilVehicleSpawnParams RadarParams;
		RadarParams.Faction = Red;
		RadarParams.Location = RadarAt;
		Simulation->RunStepsImmediately(200 * 20); // Aufbau abwarten
		TestTrue(TEXT("Radar strahlt"), Systems->IsRadarActive(Radar));
		TestEqual(TEXT("strahlendes Radar gefunden"), Systems->FindEmittingRadar(Blue, RadarParams.Location + FVector(-50000.f, 0.f, 0.f), 500000.f), Radar);
		const int32 HitsBefore = Combat->GetFactionStats(Blue).VehicleHits;
		FMilAirRelease Sead;
		Sead.Munition = Arm;
		Sead.Count = 1;
		Sead.ReleaseLocation = RadarParams.Location + FVector(-40000.f, 0.f, 40000.f);
		Sead.Direction = FVector(1.f, 0.f, 0.f);
		Sead.Target = RadarParams.Location;
		Sead.TargetVehicle = Radar;
		Sead.Faction = Blue;
		Sead.Seed = 7;
		Combat->ReleaseAirMunition(Sead);
		Simulation->RunStepsImmediately(200);
		TestTrue(TEXT("Anti-Radar-Flugkoerper trifft das strahlende Radar"), Combat->GetFactionStats(Blue).VehicleHits > HitsBefore);

		// Radar abgeschaltet: der naechste Flugkoerper verliert es
		const FMilVehicleId Radar2 = Radar;
		Systems->SetRadarActive(Radar2, false);
		Simulation->RunStepsImmediately(40);
		TestFalse(TEXT("abgeschaltetes Radar strahlt nicht"), Systems->IsRadarActive(Radar2));
		TestFalse(TEXT("abgeschaltetes Radar ist kein Ziel mehr"), Systems->FindEmittingRadar(Blue, RadarParams.Location + FVector(-50000.f, 0.f, 0.f), 500000.f) == Radar2);
		const int32 HitsBefore2 = Combat->GetFactionStats(Blue).VehicleHits;
		Sead.TargetVehicle = Radar2;
		Sead.Seed = 11;
		Combat->ReleaseAirMunition(Sead);
		Simulation->RunStepsImmediately(200);
		TestEqual(TEXT("Flugkoerper verliert das abgeschaltete Radar"), Combat->GetFactionStats(Blue).VehicleHits, HitsBefore2);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// C-M7: Lasten und Fallschirm - schwerer Hubschrauber traegt einen Jeep am Haken (langsamer) und setzt ihn ab,
// Transportflugzeug wirft Fallschirmjaeger ab (Streuung) und Versorgungsgut als Depot
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirLiftTest, "MilSim.Game.Integration.AirLift",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirLiftTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Land_Test"))))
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
		const UMilVehicleDefinition* HeavyDef = LoadVehicle(TEXT("DA_Vehicle_HeavyHeli"));
		const UMilVehicleDefinition* PlaneDef = LoadVehicle(TEXT("DA_Vehicle_TransportPlane"));
		const UMilVehicleDefinition* JeepDef = LoadVehicle(TEXT("DA_Vehicle_Jeep"));
		const UMilVehicleDefinition* TankDef = LoadVehicle(TEXT("DA_Vehicle_Tank"));
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestTrue(TEXT("Luftfahrzeuge, Jeep, Panzer, Gruppe"), HeavyDef && PlaneDef && JeepDef && TankDef && SquadTemplate))
		{
			return true;
		}
		TestTrue(TEXT("schwerer Hubschrauber mit Lasthaken"), HeavyDef->SlingLoadCapacityKg >= 5000.f);
		UMilAirLiftSubsystem* AirLift = W->GetSubsystem<UMilAirLiftSubsystem>();
		UMilVehicleSubsystem* Vehicles = W->GetSubsystem<UMilVehicleSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

		// Aussenlast: Jeep am Haken, Panzer zu schwer
		const FVector LiftAt(-20000.f, 10000.f, 0.f);
		FMilVehicleSpawnParams Params;
		Params.Faction = Blue;
		Params.Location = LiftAt;
		Params.FuelFraction = 1.f;
		const FMilVehicleId Heli = Vehicles->CreateVehicle(*HeavyDef, Params);
		const FMilVehicleId Jeep = Vehicles->CreateVehicle(*JeepDef, Params);
		const FMilVehicleId Tank = Vehicles->CreateVehicle(*TankDef, Params);
		FString Reason;
		TestFalse(TEXT("Panzer zu schwer fuer den Haken"), AirLift->Hook(Heli, Tank, &Reason));
		TestTrue(FString::Printf(TEXT("Jeep am Haken (%s)"), *Reason), AirLift->Hook(Heli, Jeep, &Reason));
		TestTrue(TEXT("Traeger fliegt langsamer"), AirLift->GetSpeedFactor(Heli) < 1.f);
		// Steigen: die Last haengt darunter
		FMilVehicleStore& Store = Vehicles->GetStoreMutable();
		const int32 HeliIndex = Store.IndexOf(Heli);
		Store.GetMotionsMutable()[HeliIndex].bAirborne = true;
		Store.GetStatesMutable()[HeliIndex].bAutonomous = true;	// ohne Besatzung im Test
		Store.GetMotionsMutable()[HeliIndex].Altitude = 500.f;
		Simulation->RunStepsImmediately(100);
		const int32 JeepIndex = Store.IndexOf(Jeep);
		const FVector HeliAt = Store.GetTransforms()[HeliIndex].Location;
		const FVector JeepAt = Store.GetTransforms()[JeepIndex].Location;
		AddInfo(FString::Printf(TEXT("Traeger %s, Last %s"), *HeliAt.ToCompactString(), *JeepAt.ToCompactString()));
		TestTrue(TEXT("Last haengt unter dem Traeger"), FVector::Dist2D(HeliAt, JeepAt) < 500.f && JeepAt.Z < HeliAt.Z + 1.f);
		TestFalse(TEXT("zu hoch zum Absetzen"), AirLift->Release(Heli, &Reason));
		Store.GetMotionsMutable()[HeliIndex].Altitude = 800.f; // tief gehen
		TestTrue(FString::Printf(TEXT("Last abgesetzt (%s)"), *Reason), AirLift->Release(Heli, &Reason));
		TestEqual(TEXT("kein Haken mehr belegt"), AirLift->NumSlingLoads(), 0);

		// Fallschirmabsprung: das Transportflugzeug gehoert der Gruppe (nur eigene Fahrzeuge werden bestiegen)
		const FMilOrgId SquadOrg = Orgs->SpawnFromTemplate(*SquadTemplate, Blue, FTransform(LiftAt), 150.f);
		TArray<FMilUnitId> Squad;
		Orgs->GetModel().CollectUnitsRecursive(SquadOrg, Squad);
		Simulation->RunStepsImmediately(2);
		FMilVehicleSpawnParams PlaneParams = Params;
		PlaneParams.Org = SquadOrg;
		const FMilVehicleId Plane = Vehicles->CreateVehicle(*PlaneDef, PlaneParams);
		Orgs->GetModelMutable().AssignVehicle(Plane, SquadOrg); // das Flugzeug gehoert zur Gruppe
		const int32 PlaneIndex = Store.IndexOf(Plane);
		Store.GetStatesMutable()[PlaneIndex].bAutonomous = true;
		// Gruppe einsteigen lassen (Mitfahrerplaetze)
		UMilCrewSubsystem* CrewSubsystem = W->GetSubsystem<UMilCrewSubsystem>();
		const int32 Boarded = CrewSubsystem->MountImmediately(SquadOrg); // sofort einsteigen (das Einsteigen selbst prueft P5-M3)
		auto OnBoard = [&]()
		{
			int32 Count = 0;
			for (const FMilUnitId Unit : Squad) { Count += CrewSubsystem->GetVehicleOf(Unit) == Plane ? 1 : 0; }
			return Count;
		};
		Simulation->RunStepsImmediately(4);
		AddInfo(FString::Printf(TEXT("%d von %d Soldaten an Bord"), OnBoard(), Boarded));
		TestTrue(FString::Printf(TEXT("Gruppe an Bord (%d)"), OnBoard()), OnBoard() > 0);
		const FVector DropZone(0.f, 10000.f, 0.f);
		Store.GetMotionsMutable()[PlaneIndex].bAirborne = true;
		Store.GetMotionsMutable()[PlaneIndex].Altitude = 1000.f;
		TestEqual(TEXT("zu niedrig: kein Absprung"), AirLift->DropParatroopers(Plane, DropZone, &Reason), 0);
		Store.GetMotionsMutable()[PlaneIndex].Altitude = 20000.f;
		const int32 Jumped = AirLift->DropParatroopers(Plane, DropZone, &Reason);
		AddInfo(FString::Printf(TEXT("Absprung: %d Springer (%s)"), Jumped, *Reason));
		TestTrue(TEXT("Springer abgesetzt"), Jumped > 0);
		Simulation->RunStepsImmediately(4);
		const FMilUnitStore& UnitStore = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		int32 Landed = 0;
		float MaxScatter = 0.f;
		for (const FMilUnitId Unit : Squad)
		{
			const FVector At = UnitStore.FindTransform(Unit)->Location;
			const float Distance = static_cast<float>(FVector::Dist2D(At, DropZone));
			if (Distance < UMilAirLiftSubsystem::ParachuteScatter + 3000.f)
			{
				++Landed;
				MaxScatter = FMath::Max(MaxScatter, Distance);
			}
		}
		AddInfo(FString::Printf(TEXT("%d Springer in der Absprungzone, groesste Streuung %.0f m"), Landed, MaxScatter / 100.f));
		TestTrue(TEXT("Springer sammeln sich in der Absprungzone"), Landed >= Jumped);
		TestTrue(TEXT("mit Streuung"), MaxScatter > 500.f);

		// Versorgungsabwurf: Gut landet als Depot
		UMilLogisticsSubsystem* Logistics = W->GetSubsystem<UMilLogisticsSubsystem>();
		const int32 DepotsBefore = Logistics->GetDepots().Num();
		TArray<FMilInventoryItem> Supplies;
		FMilInventoryItem Ammo;
		Ammo.Supply = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"), false);
		Ammo.Amount = 500.f;
		Supplies.Add(Ammo);
		const FVector SupplyZone(0.f, 14000.f, 0.f);
		TestTrue(TEXT("Versorgungsabwurf"), AirLift->DropSupplies(Plane, SupplyZone, Blue, Supplies, &Reason) > 0);
		TestEqual(TEXT("Depot entstanden"), Logistics->GetDepots().Num(), DepotsBefore + 1);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// C-M8: Radar-, Fuehrungs-, Aufklaerungs- und Tankflugzeug - sie wirken ueber Fahigkeiten und Verweildauer, nicht ueber Waffen
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirSupportAircraftTest, "MilSim.Game.Integration.AirSupportAircraft",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirSupportAircraftTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	// Katalog
	const UMilVehicleDefinition* Aew = LoadVehicle(TEXT("DA_Vehicle_AEW"));
	const UMilVehicleDefinition* Command = LoadVehicle(TEXT("DA_Vehicle_AirborneCommand"));
	const UMilVehicleDefinition* Recon = LoadVehicle(TEXT("DA_Vehicle_ReconPlane"));
	const UMilVehicleDefinition* Patrol = LoadVehicle(TEXT("DA_Vehicle_MaritimePatrol"));
	const UMilVehicleDefinition* Tanker = LoadVehicle(TEXT("DA_Vehicle_Tanker"));
	if (!TestTrue(TEXT("Unterstuetzungsflugzeuge vorhanden"), Aew && Command && Recon && Patrol && Tanker))
	{
		return false;
	}
	const FGameplayTag RadarCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Sensor.Radar"));
	const FGameplayTag MastCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Comms.Mast"));
	TestTrue(TEXT("Radarflugzeug: Radar mit grosser Reichweite"), Aew->HasCapability(RadarCap) && Aew->SensorRangeOverride > 1000000.f);
	TestTrue(TEXT("Fuehrungsflugzeug: Funkrelais mit grosser Reichweite"), Command->HasCapability(MastCap) && Command->RelayRangeOverride > 1000000.f);
	TestTrue(TEXT("Aufklaerungsflugzeug sieht weit"), Recon->Perception.SightRange >= 400000.f);
	TestTrue(TEXT("Seeaufklaerer mit Radar"), Patrol->HasCapability(RadarCap));
	TestTrue(TEXT("alle ohne Bewaffnung"), Aew->WeaponStations.IsEmpty() && Command->WeaponStations.IsEmpty() && Tanker->WeaponStations.IsEmpty());

	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Land_Test"))))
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
		UMilAirSupportSubsystem* AirSupport = W->GetSubsystem<UMilAirSupportSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		UMilPerceptionSubsystem* Perception = W->GetSubsystem<UMilPerceptionSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const UMilOrgTemplate* SquadTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Squad.DA_Org_Squad"));
		if (!TestNotNull(TEXT("Gruppe"), SquadTemplate))
		{
			return true;
		}
		// Rote Gruppe weit weg, ohne eigene Aufklaerung unentdeckt
		const FVector EnemyAt(40000.f, -30000.f, 0.f);
		TArray<FMilUnitId> RedUnits;
		Orgs->GetModel().CollectUnitsRecursive(Orgs->SpawnFromTemplate(*SquadTemplate, Red, FTransform(EnemyAt), 150.f), RedUnits);
		Simulation->RunStepsImmediately(4);

		// Aufklaerungsflugzeug anfordern: es kreist ueber dem Raum und meldet den Gegner
		FMilAirSupportStock Stock;
		Stock.Faction = Blue;
		Stock.Aircraft = TSoftObjectPtr<UMilVehicleDefinition>(FSoftObjectPath(LoadVehicle(TEXT("DA_Vehicle_ReconPlane"))));
		Stock.Loadout = TSoftObjectPtr<UMilAirLoadout>(FSoftObjectPath(LoadLoadout(TEXT("DA_AirLoadout_GroundAttack")))); // Beladung ohne Bedeutung fuer die Aufklaerung
		Stock.Missions = 2;
		Stock.ApproachSeconds = 2.f;
		Stock.StationSeconds = 60.f;
		Stock.Kind = EMilAirMissionKind::Recon;
		AirSupport->SetStock(Stock);
		const int32 Before = AirSupport->NumReconContacts();
		FString Reason;
		const int32 Mission = AirSupport->RequestStrike(Blue, EnemyAt, FMilVehicleId(), &Reason);
		if (!TestTrue(FString::Printf(TEXT("Aufklaerungseinsatz angenommen (%s)"), *Reason), Mission != INDEX_NONE))
		{
			return true;
		}
		int32 Steps = 0;
		for (; Steps < 2400 && AirSupport->NumReconContacts() == Before; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Aufklaerungsflugzeug meldet nach %.1f s (%d Kontakte)"), Steps / 20.f, AirSupport->NumReconContacts() - Before));
		TestTrue(TEXT("Aufklaerungsflugzeug deckt den Gegner auf"), AirSupport->NumReconContacts() > Before);
		const FMilContactList* Known = Perception->FindContacts(Blue);
		TestTrue(TEXT("Gegner im Lagebild"), Known && Known->Find(RedUnits[0]) != nullptr);
		TestTrue(TEXT("kein Waffeneinsatz"), AirSupport->FindMission(Mission) == nullptr
			|| AirSupport->FindMission(Mission)->RoundsLeft == AirSupport->FindMission(Mission)->Loadout->TotalRounds());

		// Tankflugzeug: laengere Verweildauer der folgenden Einsaetze
		FMilAirSupportStock TankerStock;
		TankerStock.Faction = Red;
		TankerStock.Aircraft = TSoftObjectPtr<UMilVehicleDefinition>(FSoftObjectPath(LoadVehicle(TEXT("DA_Vehicle_Tanker"))));
		TankerStock.Loadout = TSoftObjectPtr<UMilAirLoadout>(FSoftObjectPath(LoadLoadout(TEXT("DA_AirLoadout_GroundAttack"))));
		TankerStock.Missions = 1;
		TankerStock.ApproachSeconds = 1.f;
		TankerStock.StationSeconds = 300.f;
		TankerStock.Kind = EMilAirMissionKind::Tanker;
		AirSupport->SetStock(TankerStock);
		const int32 TankerMission = AirSupport->RequestStrike(Red, FVector(-40000.f, -30000.f, 0.f), FMilVehicleId(), &Reason);
		TestTrue(TEXT("Tankflugzeug angefordert"), TankerMission != INDEX_NONE);
		for (Steps = 0; Steps < 400 && !AirSupport->HasTanker(Red); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestTrue(TEXT("Tankflugzeug ueber dem Gefechtsfeld"), AirSupport->HasTanker(Red));
		FMilAirSupportStock RedStrike;
		RedStrike.Faction = Red;
		RedStrike.Aircraft = TSoftObjectPtr<UMilVehicleDefinition>(FSoftObjectPath(LoadVehicle(TEXT("DA_Vehicle_CAS"))));
		RedStrike.Loadout = TSoftObjectPtr<UMilAirLoadout>(FSoftObjectPath(LoadLoadout(TEXT("DA_AirLoadout_GroundAttack"))));
		RedStrike.Missions = 1;
		RedStrike.ApproachSeconds = 1.f;
		RedStrike.StationSeconds = 100.f;
		RedStrike.Kind = EMilAirMissionKind::Strike;
		// Tanker bleibt aktiv: der neue Einsatz bekommt mehr Verweildauer
		AirSupport->SetStock(RedStrike);
		const int32 Strike = AirSupport->RequestStrike(Red, FVector(0.f, -30000.f, 0.f), FMilVehicleId(), &Reason);
		if (TestTrue(TEXT("Angriffseinsatz angenommen"), Strike != INDEX_NONE))
		{
			const FMilAirMission* Active = AirSupport->FindMission(Strike);
			AddInfo(FString::Printf(TEXT("Verweildauer mit Tanker: %.0f s (ohne %.0f s)"), Active ? Active->StationLeft : 0.f, RedStrike.StationSeconds));
			TestTrue(TEXT("Tanker verlaengert die Verweildauer"), Active && Active->StationLeft > RedStrike.StationSeconds);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

// C-M9: Luftkampf - Jagdschutz verschafft Lufthoheit und faengt gegnerische Einsaetze ab; eigener Jagdschutz schuetzt davor
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAirSuperiorityTest, "MilSim.Game.Integration.AirSuperiority",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAirSuperiorityTest::RunTest(const FString& Parameters)
{
	using namespace MilAirTest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	const UMilVehicleDefinition* Fighter = LoadVehicle(TEXT("DA_Vehicle_Fighter"));
	const UMilAirLoadout* Patrol = LoadLoadout(TEXT("DA_AirLoadout_AirPatrol"));
	if (!TestTrue(TEXT("Kampfflugzeug und Jagdschutz-Beladung"), Fighter && Patrol))
	{
		return false;
	}
	TestTrue(TEXT("Kampfflugzeug schnell und mit vielen Taeuschkoerpern"), Fighter->Movement.MaxSpeed > 40000.f && Fighter->Flight.Countermeasures >= 12);
	TestTrue(TEXT("Jagdschutz traegt Luft-Luft-Flugkoerper"), Patrol->Entries.ContainsByPredicate([](const FMilAirLoadoutEntry& E)
		{ return E.Munition && E.Munition->Kind == EMilAirMunitionKind::AirToAir; }));

	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Land_Test"))))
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
		UMilAirSupportSubsystem* AirSupport = W->GetSubsystem<UMilAirSupportSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		FString Reason;

		TestEqual(TEXT("ohne Jagdschutz keine Lufthoheit"), AirSupport->GetAirSuperiority(Blue), 0);
		// Blau stellt Jagdschutz
		FMilAirSupportStock BluePatrol;
		BluePatrol.Faction = Blue;
		BluePatrol.Aircraft = TSoftObjectPtr<UMilVehicleDefinition>(FSoftObjectPath(LoadVehicle(TEXT("DA_Vehicle_Fighter"))));
		BluePatrol.Loadout = TSoftObjectPtr<UMilAirLoadout>(FSoftObjectPath(LoadLoadout(TEXT("DA_AirLoadout_AirPatrol"))));
		BluePatrol.Missions = 2;
		BluePatrol.ApproachSeconds = 1.f;
		BluePatrol.StationSeconds = 600.f;
		BluePatrol.Kind = EMilAirMissionKind::AirPatrol;
		AirSupport->SetStock(BluePatrol);
		TestTrue(TEXT("Jagdschutz angefordert"), AirSupport->RequestStrike(Blue, FVector(0.f, 0.f, 0.f), FMilVehicleId(), &Reason) != INDEX_NONE);
		int32 Steps = 0;
		for (; Steps < 400 && !AirSupport->HasAirPatrol(Blue); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestTrue(TEXT("Jagdschutz oben"), AirSupport->HasAirPatrol(Blue));
		TestEqual(TEXT("Blau hat die Lufthoheit"), AirSupport->GetAirSuperiority(Blue), 1);
		TestEqual(TEXT("Rot hat sie nicht"), AirSupport->GetAirSuperiority(Red), -1);

		// Roter Angriffseinsatz wird abgefangen
		FMilAirSupportStock RedStrike;
		RedStrike.Faction = Red;
		RedStrike.Aircraft = TSoftObjectPtr<UMilVehicleDefinition>(FSoftObjectPath(LoadVehicle(TEXT("DA_Vehicle_CAS"))));
		RedStrike.Loadout = TSoftObjectPtr<UMilAirLoadout>(FSoftObjectPath(LoadLoadout(TEXT("DA_AirLoadout_GroundAttack"))));
		RedStrike.Missions = 1;
		RedStrike.ApproachSeconds = 1.f;
		RedStrike.StationSeconds = 300.f;
		AirSupport->SetStock(RedStrike);
		const int32 RedMission = AirSupport->RequestStrike(Red, FVector(20000.f, 20000.f, 0.f), FMilVehicleId(), &Reason);
		const int32 InterceptionsBefore = AirSupport->NumInterceptions();
		for (Steps = 0; Steps < 1200 && AirSupport->NumInterceptions() == InterceptionsBefore; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Abgefangen nach %.1f s"), Steps / 20.f));
		TestTrue(TEXT("gegnerischer Einsatz abgefangen"), AirSupport->NumInterceptions() > InterceptionsBefore);
		const FMilAirMission* Red1 = AirSupport->FindMission(RedMission);
		TestTrue(TEXT("der abgefangene Einsatz dreht ab"), Red1 == nullptr || Red1->State != EMilAirMissionState::OnStation);

		// Mit eigenem Jagdschutz ist der Luftraum umstritten: kein Abfangen mehr
		FMilAirSupportStock RedPatrol = BluePatrol;
		RedPatrol.Faction = Red;
		RedPatrol.Missions = 1;
		AirSupport->SetStock(RedPatrol);
		TestTrue(TEXT("roter Jagdschutz angefordert"), AirSupport->RequestStrike(Red, FVector(0.f, 0.f, 0.f), FMilVehicleId(), &Reason) != INDEX_NONE);
		for (Steps = 0; Steps < 400 && !AirSupport->HasAirPatrol(Red); ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		TestTrue(TEXT("beide Seiten mit Jagdschutz"), AirSupport->HasAirPatrol(Red) && AirSupport->HasAirPatrol(Blue));
		TestEqual(TEXT("Luftraum umstritten"), AirSupport->GetAirSuperiority(Blue), 0);
		AirSupport->SetStock(RedStrike);
		const int32 Protected = AirSupport->RequestStrike(Red, FVector(20000.f, 20000.f, 0.f), FMilVehicleId(), &Reason);
		const int32 Before = AirSupport->NumInterceptions();
		for (Steps = 0; Steps < 1200; ++Steps)
		{
			Simulation->RunStepsImmediately(1);
		}
		AddInfo(FString::Printf(TEXT("Abfangversuche unter eigenem Jagdschutz: %d"), AirSupport->NumInterceptions() - Before));
		TestEqual(TEXT("eigener Jagdschutz schuetzt den Einsatz"), AirSupport->NumInterceptions(), Before);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
