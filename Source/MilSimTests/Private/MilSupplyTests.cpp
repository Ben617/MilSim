#include "Misc/AutomationTest.h"
#include "MilCombatData.h"
#include "MilGameplayTags.h"
#include "MilSupply.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 6, P6-M1: Inventar, Gewicht/Volumen, Zuordnung Munitionsart -> Gueterart, Umrechnung Soldat <-> Gueter
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSupplyCoreTest, "MilSim.Core.Logistics.Supply",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSupplyCoreTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.Rifle"));
	const FGameplayTag Fuel = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Fuel"));
	const FGameplayTag AntiTank = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Ammo.AntiTank"));

	// Inventar
	FMilInventory Inventory;
	TestTrue(TEXT("Leer"), Inventory.IsEmpty());
	Inventory.Add(Rifle, 900.f);
	Inventory.Add(Rifle, 100.f);
	Inventory.Add(Fuel, 200.f);
	TestEqual(TEXT("Menge addiert"), Inventory.Get(Rifle), 1000.f);
	TestEqual(TEXT("Eintraege zusammengefasst"), Inventory.Items.Num(), 2);
	TestEqual(TEXT("Entnahme begrenzt auf Bestand"), Inventory.Remove(Fuel, 500.f), 200.f);
	TestEqual(TEXT("Leerer Eintrag entfernt"), Inventory.Items.Num(), 1);
	TestEqual(TEXT("Unbekanntes Gut: nichts entnommen"), Inventory.Remove(AntiTank, 1.f), 0.f);

	// Katalog
	UMilSupplyDefinition* RifleDef = NewObject<UMilSupplyDefinition>();
	RifleDef->Supply = Rifle;
	RifleDef->WeightKg = 0.025f;
	RifleDef->VolumeM3 = 0.00001f;
	RifleDef->AmmoTypes.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ammo.Rifle")));
	UMilSupplyDefinition* FuelDef = NewObject<UMilSupplyDefinition>();
	FuelDef->Supply = Fuel;
	FuelDef->WeightKg = 0.85f;
	FuelDef->VolumeM3 = 0.001f;
	UMilSupplyDefinition* ATDef = NewObject<UMilSupplyDefinition>();
	ATDef->Supply = AntiTank;
	ATDef->WeightKg = 5.f;
	ATDef->VolumeM3 = 0.012f;
	ATDef->WeaponClasses.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.AntiTank")));
	FMilSupplyCatalog Catalog;
	Catalog.Add(RifleDef);
	Catalog.Add(FuelDef);
	Catalog.Add(ATDef);
	TestEqual(TEXT("Katalog mit drei Gueterarten"), Catalog.Num(), 3);
	TestTrue(TEXT("Munitionsart -> Gueterart"), Catalog.ForAmmo(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ammo.Rifle"))) == Rifle);
	TestTrue(TEXT("Waffenkategorie -> Gueterart"), Catalog.ForWeaponClass(FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.AntiTank"))) == AntiTank);
	TestFalse(TEXT("Ohne Zuordnung ungueltig"), Catalog.ForAmmo(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ammo.HE"))).IsValid());
	Inventory.Add(Fuel, 100.f);
	TestEqual(TEXT("Gewicht: 1000 Schuss + 100 l"), Catalog.WeightOf(Inventory), 1000.f * 0.025f + 100.f * 0.85f, 0.01f);
	TestEqual(TEXT("Volumen"), Catalog.VolumeOf(Inventory), 1000.f * 0.00001f + 100.f * 0.001f, 0.0001f);
	// Lkw 5 t / 20 m^3: Restgewicht begrenzt Kraftstoff, Volumen begrenzt nicht
	const float FuelRoom = Catalog.MaxAddable(Inventory, Fuel, 5000.f, 20.f);
	TestEqual(TEXT("Kraftstoff bis zur Gewichtsgrenze"), FuelRoom, (5000.f - Catalog.WeightOf(Inventory)) / 0.85f, 0.5f);
	// Volumen begrenzt (1 m^3): Panzerfaeuste
	const float ATRoom = Catalog.MaxAddable(Inventory, AntiTank, 5000.f, 1.f);
	TestEqual(TEXT("Panzerfaeuste bis zur Volumengrenze"), ATRoom, (1.f - Catalog.VolumeOf(Inventory)) / 0.012f, 0.5f);
	TestEqual(TEXT("Unbekannte Gueterart passt nicht"), Catalog.MaxAddable(Inventory, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.SpareParts")), 5000.f, 20.f), 0.f);

	// Umrechnung Soldat: 7 Magazine a 30, davon eingesetztes halb leer, zwei leer, eines fehlt
	FMilUnitWeaponState Weapon;
	Weapon.bHasWeapon = true;
	Weapon.Magazines = { 15, 30, 30, 0, 0, 30 };
	Weapon.LoadedMagazine = 0;
	const MilSim::Supply::FSoldierNeed Need = MilSim::Supply::SoldierNeed(Weapon, 30, 7, 0, 2, 1, 3);
	TestEqual(TEXT("Bedarf Patronen (210 - 105)"), Need.Rounds, 105);
	TestEqual(TEXT("Bedarf Handgranaten"), Need.Grenades, 2);
	TestEqual(TEXT("Bedarf Zusatzwaffe"), Need.SecondaryAmmo, 2);
	TestEqual(TEXT("Anteil Patronen"), MilSim::Supply::RoundsFraction(Weapon, 30, 7), 0.5f, 0.001f);
	// Teilweise auffuellen: 70 Patronen -> zuerst die leeren Reservemagazine (60), dann das eingesetzte (+10)
	TestEqual(TEXT("70 Patronen verbraucht"), MilSim::Supply::RefillMagazines(Weapon, 30, 7, 70), 70);
	TestEqual(TEXT("Reservemagazin 4 voll"), Weapon.Magazines[3], 30);
	TestEqual(TEXT("Reservemagazin 5 voll"), Weapon.Magazines[4], 30);
	TestEqual(TEXT("Eingesetztes Magazin +10"), Weapon.Magazines[0], 25);
	// Rest: eingesetztes voll (+5), neues siebtes Magazin (+30); mehr wird nicht verbraucht
	TestEqual(TEXT("Rest bis Sollbestand"), MilSim::Supply::RefillMagazines(Weapon, 30, 7, 1000), 35);
	TestEqual(TEXT("Sieben Magazine"), Weapon.Magazines.Num(), 7);
	TestTrue(TEXT("Kein Bedarf mehr"), MilSim::Supply::SoldierNeed(Weapon, 30, 7, 2, 2, 3, 3).IsZero());
	// Ohne Waffe: kein Bedarf, nichts verbraucht
	FMilUnitWeaponState Unarmed;
	TestEqual(TEXT("Ohne Waffe nichts aufgefuellt"), MilSim::Supply::RefillMagazines(Unarmed, 30, 7, 100), 0);
	return true;
}

#endif
