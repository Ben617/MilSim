#include "Misc/AutomationTest.h"
#include "MilBallisticShell.h"
#include "MilCloseCombat.h"
#include "MilCombatSubsystem.h"
#include "MilGameplayTags.h"
#include "MilVehicleDamage.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleStore.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Ausruestung und Spezialisierung (E-M2, E-M3, E-M5): Trefferzonen/Schutz, berechnete Flugbahnen, Fahrzeugschaden je Waffenart
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEquipmentCoreTest, "MilSim.Core.Equipment.Basics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilEquipmentCoreTest::RunTest(const FString& Parameters)
{
	// E-M2: Trefferzonen nach Haltung (stehend Kopf ~12 %, liegend ~30 %), Splitter bevorzugt Rumpf
	auto Distribution = [](int32 Posture, bool bFragment, int32& OutHead, int32& OutTorso)
	{
		FRandomStream Random(99);
		OutHead = OutTorso = 0;
		for (int32 k = 0; k < 10000; ++k)
		{
			const EMilHitZone Zone = MilSim::CloseCombat::RollHitZone(Posture, bFragment, Random);
			OutHead += Zone == EMilHitZone::Head ? 1 : 0;
			OutTorso += Zone == EMilHitZone::Torso ? 1 : 0;
		}
	};
	int32 Head = 0, Torso = 0;
	Distribution(0, false, Head, Torso);
	TestTrue(FString::Printf(TEXT("Stehend: Kopf ~12 %%, Rumpf ~48 %% (%d / %d)"), Head, Torso), FMath::Abs(Head - 1200) < 200 && FMath::Abs(Torso - 4800) < 300);
	Distribution(2, false, Head, Torso);
	TestTrue(FString::Printf(TEXT("Liegend: Kopf ~30 %% (%d)"), Head), FMath::Abs(Head - 3000) < 250);
	Distribution(0, true, Head, Torso);
	TestTrue(FString::Printf(TEXT("Splitter: Rumpf ~60 %% (%d)"), Torso), FMath::Abs(Torso - 6000) < 300);

	// Schutz: Helm 3, Weste 4; Gewehr durchschlaegt (5), Splitter nicht (2)
	const FMilHitZoneParams Zones;
	using MilSim::CloseCombat::ProtectedDamage;
	TestTrue(TEXT("Kopf ungeschuetzt: x2,5"), FMath::IsNearlyEqual(ProtectedDamage(Zones, EMilHitZone::Head, 40.f, 5.f, 0.f, 0.f), 100.f));
	TestTrue(TEXT("Kopf, Helm durchschlagen: x2,5 x0,8"), FMath::IsNearlyEqual(ProtectedDamage(Zones, EMilHitZone::Head, 40.f, 5.f, 3.f, 4.f), 80.f));
	TestTrue(TEXT("Rumpf, Weste haelt Splitter: 20 % Restschaden"), FMath::IsNearlyEqual(ProtectedDamage(Zones, EMilHitZone::Torso, 40.f, 2.f, 3.f, 4.f), 8.f));
	TestTrue(TEXT("Gliedmassen: x0,6 ohne Schutz"), FMath::IsNearlyEqual(ProtectedDamage(Zones, EMilHitZone::Limbs, 40.f, 2.f, 3.f, 4.f), 24.f));
	FMilHitZoneParams Off;
	Off.bEnabled = false;
	TestEqual(TEXT("Abgeschaltet: unveraendert"), ProtectedDamage(Off, EMilHitZone::Head, 40.f, 0.f, 3.f, 4.f), 40.f);

	// E-M3: Wurf im Bogen trifft den Zielpunkt (Abwurf 1,5 m hoch, 20 m, 40 Grad)
	using namespace MilSim::Shell;
	const FVector Hand(0.f, 0.f, 150.f), Aim(2000.f, 0.f, 0.f);
	FVector Velocity;
	TestTrue(TEXT("Wurfgeschwindigkeit fuer 40 Grad"), VelocityForAngle(Hand, Aim, 40.f, Velocity));
	TestTrue(TEXT("Abwurfwinkel 40 Grad"), FMath::IsNearlyEqual(FMath::RadiansToDegrees(FMath::Atan2(Velocity.Z, Velocity.X)), 40.f, 0.1f));
	FState Shell;
	Shell.Position = Hand;
	Shell.Velocity = Velocity;
	float Apex = Hand.Z;
	while (Shell.Position.Z > 0.f && Shell.Time < 10.f)
	{
		Step(Shell, 0.0125f);
		Apex = FMath::Max(Apex, Shell.Position.Z);
	}
	TestTrue(FString::Printf(TEXT("Aufschlag am Zielpunkt (%.0f cm statt 2000)"), Shell.Position.X), FMath::Abs(Shell.Position.X - 2000.f) < 40.f);
	TestTrue(FString::Printf(TEXT("Bogen (Scheitel %.0f cm)"), Apex), Apex > 500.f);
	const float Time = FlightTime(Hand, Velocity, 0.f);
	TestTrue(FString::Printf(TEXT("Flugzeit %.2f s passt zur Simulation (%.2f s)"), Time, Shell.Time), FMath::Abs(Time - Shell.Time) < 0.05f);
	TestFalse(TEXT("Senkrecht nach oben unerreichbar"), VelocityForAngle(Hand, Aim, 90.f, Velocity));

	// Feste Muendungsgeschwindigkeit: flach und steil treffen beide, steil fliegt laenger; ausser Reichweite -> false
	const FVector Gun(0.f, 0.f, 0.f), Far(50000.f, 0.f, 0.f);
	FVector Flat, High;
	TestTrue(TEXT("Flache Flugbahn"), VelocityForSpeed(Gun, Far, 20000.f, false, Flat));
	TestTrue(TEXT("Steile Flugbahn"), VelocityForSpeed(Gun, Far, 20000.f, true, High));
	TestTrue(TEXT("Beide mit Muendungsgeschwindigkeit"), FMath::IsNearlyEqual(Flat.Size(), 20000.f, 1.f) && FMath::IsNearlyEqual(High.Size(), 20000.f, 1.f));
	TestTrue(TEXT("Steil fliegt laenger"), FlightTime(Gun, High, 0.f) > 2.f * FlightTime(Gun, Flat, 0.f));
	FVector Unused;
	TestFalse(TEXT("Ausser Reichweite (v^2/g ~ 4,1 km)"), VelocityForSpeed(Gun, FVector(500000.f, 0.f, 0.f), 20000.f, false, Unused));
	// Luftwiderstand verkuerzt die Flugweite
	FState Dragged, Free;
	Dragged.Velocity = Free.Velocity = Flat;
	while (Free.Position.Z >= 0.f && Free.Time < 100.f) { Step(Free, 0.05f); }
	while (Dragged.Position.Z >= 0.f && Dragged.Time < 100.f) { Step(Dragged, 0.05f, 1e-6f); }
	TestTrue(FString::Printf(TEXT("Widerstand verkuerzt (%.0f < %.0f cm)"), Dragged.Position.X, Free.Position.X), Dragged.Position.X < Free.Position.X - 100.f);

	// E-M5: Fahrzeugschaden je Waffenkategorie
	using namespace MilSim::VehicleDamage;
	UMilVehicleDefinition* Def = NewObject<UMilVehicleDefinition>();
	FMilVehicleZoneDef Hull;
	Hull.Zone = MilSimTags::VehicleZone_Hull;
	Hull.MaxHealth = 1000.f;
	Def->Zones = { Hull };
	const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Rifle"));
	const FGameplayTag MG = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.MachineGun"));
	const FGameplayTag AntiTank = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.AntiTank"));
	Def->WeaponClassDamageFactors = { { Rifle, 0.25f }, { MG, 1.f }, { AntiTank, 4.f } };
	FMilVehicleStore Store;
	const FMilVehicleId Id = Store.Add(*Def, FMilVehicleSpawnParams());
	FMilVehicleRuntime& Runtime = *Store.FindRuntimeMutable(Id);
	FMilVehicleState& State = *Store.FindStateMutable(Id);
	FRandomStream Random(5);
	auto HullLoss = [&](const FGameplayTag& WeaponClass, float Damage, float Penetration, float SideArmor)
	{
		const float Before = Runtime.ZoneHealth[0];
		ApplyHit(*Def, Runtime, State, Damage, Penetration, Random, WeaponClass, SideArmor);
		const float Loss = Before - Runtime.ZoneHealth[0];
		Runtime.ZoneHealth[0] = Hull.MaxHealth;
		return Loss;
	};
	TestTrue(TEXT("Ungeschuetzt: Gewehr x0,25"), FMath::IsNearlyEqual(HullLoss(Rifle, 40.f, 5.f, 0.f), 10.f));
	TestTrue(TEXT("MG x1"), FMath::IsNearlyEqual(HullLoss(MG, 40.f, 5.f, 0.f), 40.f));
	TestTrue(TEXT("Panzerabwehr x4"), FMath::IsNearlyEqual(HullLoss(AntiTank, 40.f, 5.f, 0.f), 160.f));
	TestTrue(TEXT("Unbekannte Kategorie x1"), FMath::IsNearlyEqual(HullLoss(FGameplayTag(), 40.f, 5.f, 0.f), 40.f));
	TestTrue(TEXT("Ungeschuetzt: Panzerung der Seite ohne Bedeutung"), FMath::IsNearlyEqual(HullLoss(MG, 40.f, 1.f, 30.f), 40.f));
	// Geschuetzt: Gewehr immun (Faktor 0), MG nur mit Durchschlag der getroffenen Seite
	Def->WeaponClassDamageFactors.Add(Rifle, 0.f);
	Def->bArmorRequiresPenetration = true;
	TestEqual(TEXT("Geschuetzt: Gewehr immun"), HullLoss(Rifle, 40.f, 50.f, 0.f), 0.f);
	TestEqual(TEXT("MG unter Seitenpanzerung: keine Wirkung"), HullLoss(MG, 40.f, 8.f, 10.f), 0.f);
	TestTrue(TEXT("MG ueber Seitenpanzerung: Wirkung"), FMath::IsNearlyEqual(HullLoss(MG, 40.f, 12.f, 10.f), 40.f));

	// E-M6: Totalverlust ab Schaden je Treffer (nach Faktor): Panzerfaust 200 x 4 >= 600 zerstoert, MG nicht
	Def->bArmorRequiresPenetration = false;
	Def->CatastrophicDamage = 600.f;
	ApplyHit(*Def, Runtime, State, 140.f, 5.f, Random, AntiTank, 0.f);
	TestFalse(TEXT("560 Schaden: kein Totalverlust"), State.bDestroyed);
	Runtime.ZoneHealth[0] = Hull.MaxHealth;
	const FHitOutcome Catastrophic = ApplyHit(*Def, Runtime, State, 200.f, 300.f, Random, AntiTank, 0.f);
	TestTrue(TEXT("800 Schaden: Totalverlust"), Catastrophic.bDestroyed && State.bDestroyed && Runtime.ZoneHealth[0] == 0.f);

	// E-M6: Zusatzwaffe passend zum Ziel
	UMilWeaponDefinition* Panzerfaust = NewObject<UMilWeaponDefinition>();
	Panzerfaust->Secondary.Effect = EMilSecondaryEffect::ShapedCharge;
	Panzerfaust->Stats.WeaponClass = AntiTank;
	UMilWeaponDefinition* Launcher = NewObject<UMilWeaponDefinition>();
	Launcher->Secondary.Effect = EMilSecondaryEffect::Fragmentation;
	Launcher->Stats.WeaponClass = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.GrenadeLauncher"));
	TestTrue(TEXT("Panzerfaust gegen Fahrzeug"), UMilCombatSubsystem::SecondaryFits(*Panzerfaust, true, FGameplayTag()));
	TestFalse(TEXT("Granatpistole nicht automatisch gegen Fahrzeug"), UMilCombatSubsystem::SecondaryFits(*Launcher, true, FGameplayTag()));
	TestTrue(TEXT("Granatpistole ausdruecklich gegen Fahrzeug"), UMilCombatSubsystem::SecondaryFits(*Launcher, true, Launcher->Stats.WeaponClass));
	TestFalse(TEXT("Kategorie passt nicht"), UMilCombatSubsystem::SecondaryFits(*Panzerfaust, false, Launcher->Stats.WeaponClass));
	TestFalse(TEXT("Keine Wirkung: keine Zusatzwaffe"), UMilCombatSubsystem::SecondaryFits(*NewObject<UMilWeaponDefinition>(), false, FGameplayTag()));

	// Getroffene Seite aus der Schussrichtung (Fahrzeugrahmen, X vorn)
	FMilVehicleArmor Armor;
	Armor.Front = 30.f; Armor.Side = 15.f; Armor.Rear = 10.f; Armor.Top = 5.f;
	TestEqual(TEXT("Schuss von vorn (fliegt nach hinten): Front"), Armor.ForShotDirection(FVector(-1.f, 0.1f, 0.f)), 30.f);
	TestEqual(TEXT("Schuss von hinten: Heck"), Armor.ForShotDirection(FVector(1.f, -0.2f, 0.f)), 10.f);
	TestEqual(TEXT("Schuss von der Seite"), Armor.ForShotDirection(FVector(0.2f, 1.f, -0.1f)), 15.f);
	TestEqual(TEXT("Steil von oben: Dach"), Armor.ForShotDirection(FVector(0.3f, 0.f, -1.f)), 5.f);
	return true;
}

#endif
