#include "Misc/AutomationTest.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "GameplayTagsManager.h"
#include "MilCloseCombat.h"
#include "MilCombatValue.h"
#include "MilRealData.h"
#include "MilForceCatalog.h"
#include "MilOrgTemplate.h"
#include "MilUnitDefinition.h"
#include "MilVehicleDefinition.h"
#include "MilWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Block E Realdaten, E-M3: Umrechnung reale Groesse -> Spielwert an bekannten Stuetzpunkten. Die Stuetzpunkte sind
// die generischen Typen: ein reales Modell mit deren typischen Werten muss ungefaehr deren Spielwert treffen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRealDataConversionTest, "MilSim.Core.RealData.Conversion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRealDataConversionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::RealData;

	// Geschwindigkeit: 36 km/h = 10 m/s; generischer Kampfpanzer 1 800 cm/s = 64,8 km/h
	TestEqual(TEXT("36 km/h = 1 000 cm/s"), SpeedFromKmh(36.f), 1000.f, 0.01f);
	TestEqual(TEXT("64,8 km/h = 1 800 cm/s"), SpeedFromKmh(64.8f), 1800.f, 0.01f);
	TestEqual(TEXT("keine negative Geschwindigkeit"), SpeedFromKmh(-5.f), 0.f);
	TestEqual(TEXT("m -> cm"), CmFromMeters(500.f), 50000.f);

	// Schaden aus der Muendungsenergie: Bezug 5,56 mm genau 35, die anderen generischen Kaliber auf 10 %
	TestEqual(TEXT("5,56 mm (4,0 g, 935 m/s) = Standardschuetze 35"), KineticDamage(4.0f, 935.f), 35.f, 0.05f);
	struct FCase { const TCHAR* Name; float Grams; float Velocity; float Generic; };
	const FCase Cases[] = {
		{ TEXT("9 mm Pistole (8,0 g, 360 m/s) ~ DA_Weapon_Pistol 25"), 8.0f, 360.f, 25.f },
		{ TEXT("7,62 mm (9,5 g, 830 m/s) ~ DA_Ammo_762_Ball 40"), 9.5f, 830.f, 40.f },
		{ TEXT("12,7 mm (42 g, 900 m/s) ~ DA_Weapon_HMG127 70"), 42.f, 900.f, 70.f },
		{ TEXT("30 mm (360 g, 1 100 m/s) ~ DA_Ammo_30_AP 140"), 360.f, 1100.f, 140.f },
	};
	for (const FCase& Case : Cases)
	{
		const float Damage = KineticDamage(Case.Grams, Case.Velocity);
		TestTrue(FString::Printf(TEXT("%s: %.1f"), Case.Name, Damage), FMath::Abs(Damage - Case.Generic) <= 0.1f * Case.Generic);
	}
	TestTrue(TEXT("mehr Energie, mehr Schaden"), KineticDamage(9.5f, 830.f) > KineticDamage(4.0f, 935.f));
	TestEqual(TEXT("ohne Geschoss kein Schaden"), KineticDamage(0.f, 900.f), 0.f);
	TestEqual(TEXT("Muendungsenergie 4 g bei 935 m/s"), MuzzleEnergy(4.0f, 935.f), ReferenceEnergyJoule, 0.5f);

	// Beschleunigung: Kennlinie mit drei Stuetzpunkten, Kette 220 und Rad 300 beim mittleren wie die generischen Typen
	TestEqual(TEXT("25 PS/t Kette = 220"), AccelerationFromPowerToWeight(25.f, true), 220.f, 0.01f);
	TestEqual(TEXT("25 PS/t Rad = 300"), AccelerationFromPowerToWeight(25.f, false), 300.f, 0.01f);
	TestEqual(TEXT("10 PS/t = 120"), AccelerationFromPowerToWeight(10.f, true), 120.f, 0.01f);
	TestEqual(TEXT("40 PS/t = 320"), AccelerationFromPowerToWeight(40.f, true), 320.f, 0.01f);
	TestEqual(TEXT("17,5 PS/t linear = 170"), AccelerationFromPowerToWeight(17.5f, true), 170.f, 0.01f);
	TestEqual(TEXT("unter dem ersten Stuetzpunkt festgehalten"), AccelerationFromPowerToWeight(3.f, true), 120.f, 0.01f);
	TestEqual(TEXT("ueber dem letzten festgehalten"), AccelerationFromPowerToWeight(90.f, true), 320.f, 0.01f);

	// Steigfaehigkeit, Verbrauch, Gelaende, Marsch
	TestEqual(TEXT("100 % Steigung = 45 Grad"), SlopeDegreesFromGradient(100.f), 45.f, 0.01f);
	TestEqual(TEXT("60 % Steigung = 31 Grad"), SlopeDegreesFromGradient(60.f), 30.96f, 0.01f);
	TestEqual(TEXT("generischer Kampfpanzer: 1 200 l / 300 km = 4 l/km"), FuelPerKm(1200.f, 300.f), 4.f, 0.001f);
	TestEqual(TEXT("ohne Reichweite kein Verbrauch"), FuelPerKm(1200.f, 0.f), 0.f);
	TestEqual(TEXT("Gelaende 45 von 68 km/h"), TerrainSpeedFactor(68.f, 45.f), 45.f / 68.f, 0.001f);
	TestEqual(TEXT("Gelaende nie schneller als Strasse"), TerrainSpeedFactor(50.f, 80.f), 1.f);
	TestEqual(TEXT("Gelaende ohne Strassenwert neutral"), TerrainSpeedFactor(0.f, 30.f), 1.f);
	TestEqual(TEXT("Marsch im Verhaeltnis der Vorlage"), CruiseSpeed(2000.f, 1800.f, 900.f), 1000.f, 0.01f);
	return true;
}

// Block E Realdaten, E-M2: Kennung am Datenmodell, Nationen, Erben von der Typvorlage, Kampfwert fuer den Pruefbericht
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRealDataIdentityTest, "MilSim.Core.RealData.Identity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRealDataIdentityTest::RunTest(const FString& Parameters)
{
	// Nationen als Tags (Stand 2022, CONCEPT_CONTENT §10.2)
	const TCHAR* Nations[] = { TEXT("MilSim.Nation.Germany"), TEXT("MilSim.Nation.USA"), TEXT("MilSim.Nation.Russia") };
	for (const TCHAR* Name : Nations)
	{
		TestTrue(FString::Printf(TEXT("Tag %s vorhanden"), Name), FGameplayTag::RequestGameplayTag(FName(Name), false).IsValid());
	}
	const FGameplayTag Germany = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Nation.Germany"));

	// Leere Kennung = generischer Typ; alle Definitionsklassen tragen sie
	FMilRealIdentity Identity;
	TestFalse(TEXT("leere Kennung ist generisch"), Identity.IsReal());
	Identity.Nation = Germany;
	TestTrue(TEXT("mit Nation real"), Identity.IsReal());
	TestFalse(TEXT("neues Fahrzeug generisch"), NewObject<UMilVehicleDefinition>()->Real.IsReal());
	TestFalse(TEXT("neue Waffe generisch"), NewObject<UMilWeaponDefinition>()->Real.IsReal());
	TestFalse(TEXT("neue Einheit generisch"), NewObject<UMilUnitDefinition>()->Real.IsReal());
	TestFalse(TEXT("neue Munition generisch"), NewObject<UMilAmmoDefinition>()->Real.IsReal());

	UMilNationDefinition* Nation = NewObject<UMilNationDefinition>(GetTransientPackage(), TEXT("DA_Nation_Test"));
	TestEqual(TEXT("Nation ist eigener Asset-Typ"), Nation->GetPrimaryAssetId().PrimaryAssetType, UMilNationDefinition::PrimaryAssetType);

	// Erben: alles von der Vorlage, nur die Kennung bleibt
	UMilWeaponDefinition* Gun = NewObject<UMilWeaponDefinition>();
	Gun->Stats.Damage = 700.f;
	Gun->Stats.RoundsPerMinute = 6.f;
	Gun->Stats.Penetration = 650.f;
	Gun->Stats.EffectiveRange = 200000.f;
	UMilVehicleDefinition* Template = NewObject<UMilVehicleDefinition>();
	Template->WeightTons = 60.f;
	Template->Armor.Front = 500.f;
	Template->Movement.MaxSpeed = 1800.f;
	Template->WeaponStations.AddDefaulted_GetRef().Weapon = Gun;
	UMilVehicleDefinition* RealModel = NewObject<UMilVehicleDefinition>();
	RealModel->Real.Nation = Germany;
	RealModel->Real.ServiceYear = 2022;
	RealModel->Real.Designation = FText::FromString(TEXT("Testpanzer"));
	RealModel->WeightTons = 1.f;
	TestTrue(TEXT("Erben gelingt"), UMilRealDataLibrary::CopyFromTemplate(RealModel, Template));
	TestEqual(TEXT("Gewicht geerbt"), RealModel->WeightTons, 60.f);
	TestEqual(TEXT("Panzerung geerbt"), RealModel->Armor.Front, 500.f);
	TestEqual(TEXT("Hoechstgeschwindigkeit geerbt"), RealModel->Movement.MaxSpeed, 1800.f);
	TestTrue(TEXT("Waffenstation geerbt"), RealModel->WeaponStations.Num() == 1 && RealModel->WeaponStations[0].Weapon == Gun);
	TestEqual(TEXT("Kennung bleibt: Nation"), RealModel->Real.Nation, Germany);
	TestEqual(TEXT("Kennung bleibt: Stand"), RealModel->Real.ServiceYear, 2022);
	TestFalse(TEXT("Vorlage bleibt generisch"), Template->Real.IsReal());
	TestFalse(TEXT("andere Klasse wird abgelehnt"), UMilRealDataLibrary::CopyFromTemplate(Gun, Template));
	TestFalse(TEXT("ohne Vorlage abgelehnt"), UMilRealDataLibrary::CopyFromTemplate(RealModel, nullptr));

	// Kampfwert fuer den Pruefbericht: mehr Panzerung = mehr Wert; Standardgewehr = 1,0
	const float Before = UMilRealDataLibrary::VehicleCombatValue(RealModel);
	RealModel->Armor.Side = 300.f;
	TestTrue(TEXT("mehr Panzerung, hoeherer Kampfwert"), UMilRealDataLibrary::VehicleCombatValue(RealModel) > Before);
	TestEqual(TEXT("gleicher Wert wie die Fuehrungs-KI rechnet"), Before,
		MilSim::Combat::Value(MilSim::Combat::VehicleFromDefinition(*Template), FMilCombatValueWeights()), 0.001f);
	UMilWeaponDefinition* Rifle = NewObject<UMilWeaponDefinition>();
	Rifle->Stats.Damage = 35.f;
	Rifle->Stats.RoundsPerMinute = 600.f;
	Rifle->Stats.EffectiveRange = 30000.f;
	Rifle->Stats.Penetration = 5.f;
	TestEqual(TEXT("Standardgewehr = 1,0"), UMilRealDataLibrary::WeaponCombatValue(Rifle), 1.f, 0.001f);
	TestEqual(TEXT("ohne Waffe"), UMilRealDataLibrary::VehicleCombatValue(nullptr), 0.f);
	return true;
}

// Block E Realdaten, E-M1: die eingefuehrten Assets (Scripts/Python/import_real_data.py aus Data/Real/*.csv).
// Jedes reale Modell traegt eine vollstaendige Kennung und erbt von einer generischen Vorlage derselben Klasse;
// kein Asset ausserhalb von Data/Real ist real (die generischen Typen bleiben unberuehrt).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRealDataAssetsTest, "MilSim.Core.RealData.Assets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRealDataAssetsTest::RunTest(const FString& Parameters)
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	Registry.ScanPathsSynchronous({ TEXT("/Game/MilSim/Data") }, true);
	const FString RealRoot = TEXT("/Game/MilSim/Data/Real/");

	int32 RealCount = 0;
	int32 GenericCount = 0;
	auto CheckClass = [&](UClass* Class, TFunctionRef<const FMilRealIdentity*(UObject*)> GetIdentity)
	{
		TArray<FAssetData> Assets;
		Registry.GetAssetsByClass(Class->GetClassPathName(), Assets);
		for (const FAssetData& Data : Assets)
		{
			UObject* Asset = Data.GetAsset();
			const FMilRealIdentity* Identity = Asset ? GetIdentity(Asset) : nullptr;
			if (!TestNotNull(*FString::Printf(TEXT("%s laedt"), *Data.AssetName.ToString()), Identity))
			{
				continue;
			}
			const bool bInReal = Data.PackageName.ToString().StartsWith(RealRoot);
			const FString Name = Data.AssetName.ToString();
			if (!bInReal)
			{
				++GenericCount;
				TestFalse(*FString::Printf(TEXT("%s ist generisch"), *Name), Identity->IsReal());
				continue;
			}
			++RealCount;
			TestTrue(*FString::Printf(TEXT("%s: Nation"), *Name), Identity->IsReal());
			TestFalse(*FString::Printf(TEXT("%s: Bezeichnung"), *Name), Identity->Designation.IsEmpty());
			TestTrue(*FString::Printf(TEXT("%s: Stand"), *Name), Identity->ServiceYear > 0);
			TestFalse(*FString::Printf(TEXT("%s: Herkunft"), *Name), Identity->SourceNote.IsEmpty());
			TArray<FAssetData> Templates;
			Registry.GetAssetsByClass(Class->GetClassPathName(), Templates);
			const FAssetData* Template = Templates.FindByPredicate([&](const FAssetData& T) { return T.AssetName == Identity->Template; });
			if (TestNotNull(*FString::Printf(TEXT("%s: Vorlage %s vorhanden"), *Name, *Identity->Template.ToString()), Template))
			{
				TestFalse(*FString::Printf(TEXT("%s: Vorlage ist generisch"), *Name), Template->PackageName.ToString().StartsWith(RealRoot));
			}
		}
	};
	CheckClass(UMilVehicleDefinition::StaticClass(), [](UObject* A) { return &CastChecked<UMilVehicleDefinition>(A)->Real; });
	CheckClass(UMilWeaponDefinition::StaticClass(), [](UObject* A) { return &CastChecked<UMilWeaponDefinition>(A)->Real; });
	CheckClass(UMilAmmoDefinition::StaticClass(), [](UObject* A) { return &CastChecked<UMilAmmoDefinition>(A)->Real; });
	CheckClass(UMilUnitDefinition::StaticClass(), [](UObject* A) { return &CastChecked<UMilUnitDefinition>(A)->Real; });
	CheckClass(UMilOrgTemplate::StaticClass(), [](UObject* A) { return &CastChecked<UMilOrgTemplate>(A)->Real; });
	TestTrue(TEXT("generische Typen vorhanden"), GenericCount > 0);
	TestTrue(TEXT("je Gattung mindestens eine Beispielzeile (Fahrzeug, Luft, See, Waffe, Munition, Soldat)"), RealCount >= 6);

	// Nationen: je Tag genau eine Definition
	TArray<FAssetData> NationAssets;
	Registry.GetAssetsByClass(UMilNationDefinition::StaticClass()->GetClassPathName(), NationAssets);
	const TCHAR* Nations[] = { TEXT("MilSim.Nation.Germany"), TEXT("MilSim.Nation.USA"), TEXT("MilSim.Nation.Russia"),
		TEXT("MilSim.Nation.Ukraine"), TEXT("MilSim.Nation.Poland") };
	for (const TCHAR* Tag : Nations)
	{
		int32 Found = 0;
		for (const FAssetData& Data : NationAssets)
		{
			const UMilNationDefinition* Nation = Cast<UMilNationDefinition>(Data.GetAsset());
			Found += Nation && Nation->Nation == FGameplayTag::RequestGameplayTag(Tag) && !Nation->ShortCode.IsEmpty() ? 1 : 0;
		}
		TestEqual(*FString::Printf(TEXT("Nation %s genau einmal"), Tag), Found, 1);
	}

	// Kraeftekatalog mit Nation (E-M6): ohne Nation unveraendert, mit Nation die eigenen realen Gliederungen zuerst
	const UMilForceCatalog* Catalog = LoadObject<UMilForceCatalog>(nullptr, TEXT("/Game/MilSim/Data/DA_ForceCatalog.DA_ForceCatalog"));
	TArray<const UMilNationDefinition*> NationDefs;
	UMilForceCatalog::FindNations(NationDefs);
	TestEqual(TEXT("acht Nationen auffindbar (Kapitel NE: GB, China, Frankreich; Kapitel NP: Ukraine, Polen)"), NationDefs.Num(), 8);
	if (TestNotNull(TEXT("Kraeftekatalog"), Catalog))
	{
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		TArray<const UMilOrgTemplate*> Plain, WithNone;
		Catalog->GetEntriesFor(Blue, Plain);
		Catalog->GetEntriesFor(Blue, FGameplayTag(), WithNone);
		TestEqual(TEXT("ohne Nation wie bisher"), WithNone, Plain);
		TestFalse(TEXT("ohne Nation keine realen Gliederungen"), Plain.ContainsByPredicate([](const UMilOrgTemplate* T) { return T->Real.IsReal(); }));
		for (const TCHAR* Tag : Nations)
		{
			const FGameplayTag Nation = FGameplayTag::RequestGameplayTag(Tag);
			TArray<const UMilOrgTemplate*> Entries;
			Catalog->GetEntriesFor(Blue, Nation, Entries);
			int32 Own = 0;
			while (Own < Entries.Num() && Entries[Own]->Real.IsReal())
			{
				TestEqual(*FString::Printf(TEXT("%s: nur eigene Gliederungen vorn"), Tag), Entries[Own]->Real.Nation, Nation);
				TestTrue(*FString::Printf(TEXT("%s: Katalogeintrag vollstaendig"), *Entries[Own]->GetName()), Entries[Own]->bCatalog
					&& !Entries[Own]->ShortName.IsEmpty() && Entries[Own]->Branch.IsValid());
				++Own;
			}
			TestTrue(*FString::Printf(TEXT("%s: Panzer- und Grenadierzug (%d)"), Tag, Own), Own >= 2);
			TestEqual(*FString::Printf(TEXT("%s: danach alle generischen"), Tag), Entries.Num() - Own, Plain.Num());
		}
	}

	// Stichprobe Erben: das Beispiel Leopard 2A7 hat die Panzerung und die Waffen der Vorlage, aber eigene Werte
	const UMilVehicleDefinition* Real = LoadObject<UMilVehicleDefinition>(nullptr,
		TEXT("/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_DEU_Leopard2A7.DA_Vehicle_DEU_Leopard2A7"));
	const UMilVehicleDefinition* Generic = LoadObject<UMilVehicleDefinition>(nullptr,
		TEXT("/Game/MilSim/Data/Vehicles/DA_Vehicle_Tank.DA_Vehicle_Tank"));
	if (TestNotNull(TEXT("Beispiel Leopard 2A7"), Real) && TestNotNull(TEXT("Vorlage Kampfpanzer"), Generic))
	{
		TestEqual(TEXT("Tankinhalt geerbt (Zeile nennt keinen)"), Real->Fuel.Capacity, Generic->Fuel.Capacity);
		TestEqual(TEXT("Sitze geerbt"), Real->Seats.Num(), Generic->Seats.Num());
		TestEqual(TEXT("Waffenstationen geerbt"), Real->WeaponStations.Num(), Generic->WeaponStations.Num());
		TestTrue(TEXT("eigene Frontpanzerung"), Real->Armor.Front > Generic->Armor.Front);
		TestEqual(TEXT("eigenes Gewicht"), Real->WeightTons, 63.9f, 0.01f);
		TestTrue(TEXT("eigene Hauptwaffe und Munition"), Real->WeaponStations[0].Weapon && Real->WeaponStations[0].Weapon->Real.IsReal()
			&& Real->WeaponStations[0].Ammo.ContainsByPredicate([](const FMilAmmoLoad& L) { return L.Ammo && L.Ammo->Real.IsReal(); }));
		TestEqual(TEXT("Strassengeschwindigkeit 68 km/h"), Real->Movement.MaxSpeed, MilSim::RealData::SpeedFromKmh(68.f), 0.5f);
		TestFalse(TEXT("Vorlage unveraendert generisch"), Generic->Real.IsReal());
	}
	return true;
}

// Block E Realdaten, E-M5: Waffenwirkung der realen Infanterie - Gewehrschaden aus der Muendungsenergie nahe am
// Standardschuetzen, Schutzweste der realen Soldaten (Klasse 5) schwaecht Gewehrtreffer ab statt sie zu halten,
// 7,62 mm schlaegt sie voll durch; Panzerabwehr gegen die realen Panzer nach Seite.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRealDataInfantryTest, "MilSim.Core.RealData.Infantry",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRealDataInfantryTest::RunTest(const FString& Parameters)
{
	auto Weapon = [](const TCHAR* Name) { return LoadObject<UMilWeaponDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Real/Weapons/%s.%s"), Name, Name)); };
	auto Unit = [](const TCHAR* Name) { return LoadObject<UMilUnitDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Real/Soldiers/%s.%s"), Name, Name)); };
	auto Vehicle = [](const TCHAR* Name) { return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Real/Vehicles/%s.%s"), Name, Name)); };
	const UMilWeaponDefinition* G36 = Weapon(TEXT("DA_Weapon_DEU_G36"));
	const UMilWeaponDefinition* M4 = Weapon(TEXT("DA_Weapon_USA_M4A1"));
	const UMilWeaponDefinition* AK = Weapon(TEXT("DA_Weapon_RUS_AK74M"));
	const UMilWeaponDefinition* PKM = Weapon(TEXT("DA_Weapon_RUS_PKM"));
	const UMilWeaponDefinition* PzF = Weapon(TEXT("DA_Weapon_DEU_PzF3"));
	const UMilWeaponDefinition* RPG = Weapon(TEXT("DA_Weapon_RUS_RPG7V2"));
	const UMilUnitDefinition* Schuetze = Unit(TEXT("DA_Unit_DEU_Schuetze"));
	const UMilVehicleDefinition* Leopard = Vehicle(TEXT("DA_Vehicle_DEU_Leopard2A7"));
	const UMilVehicleDefinition* T72 = Vehicle(TEXT("DA_Vehicle_RUS_T72B3M"));
	if (!TestTrue(TEXT("reale Infanteriewaffen, Soldat und Panzer eingefuehrt"), G36 && M4 && AK && PKM && PzF && RPG && Schuetze && Leopard && T72))
	{
		return false;
	}
	// Gewehre: alle nahe am Standardschuetzen (35), Reihenfolge nach Energie (5,45 < kurzer 5,56 < 5,56)
	for (const UMilWeaponDefinition* Rifle : { G36, M4, AK })
	{
		TestTrue(FString::Printf(TEXT("%s: Schaden %.1f nahe 35"), *Rifle->GetName(), Rifle->Stats.Damage), FMath::Abs(Rifle->Stats.Damage - 35.f) <= 3.5f);
	}
	TestTrue(TEXT("AK-74M < M4A1 < G36 (Muendungsenergie)"), AK->Stats.Damage < M4->Stats.Damage && M4->Stats.Damage < G36->Stats.Damage);
	TestTrue(TEXT("PKM (7,62) staerker als die Gewehre"), PKM->Stats.Damage > G36->Stats.Damage);

	// Schutzweste der realen Soldaten (Klasse 5): Gewehr (Durchschlag 5) abgeschwaecht, nicht gehalten; 7,62 voll durch
	FMilHitZoneParams Params;
	const float Vest = Schuetze->Stats.Protection.Vest;
	TestEqual(TEXT("Weste Klasse 5"), Vest, 5.f);
	const float RifleTorso = MilSim::CloseCombat::ProtectedDamage(Params, EMilHitZone::Torso, AK->Stats.Damage, AK->Stats.Penetration, 0.f, Vest);
	TestEqual(TEXT("Gewehrtreffer im Rumpf abgeschwaecht"), RifleTorso, AK->Stats.Damage * Params.TorsoFactor * (1.f - Params.PenetratedReduction), 0.01f);
	TestTrue(TEXT("Gewehrtreffer nicht gehalten"), RifleTorso > AK->Stats.Damage * Params.TorsoFactor * Params.BlockedFactor);
	TestTrue(TEXT("7,62 schlaegt die Weste durch"), PKM->Stats.Penetration >= Vest);

	// Panzerabwehr gegen die realen Panzer: Panzerfaust 3 und RPG-7V2 frontal wirkungslos, von der Seite wirksam
	TestTrue(TEXT("Panzerfaust 3 frontal gegen Leopard wirkungslos"), PzF->Stats.Penetration < Leopard->Armor.Front);
	TestTrue(TEXT("Panzerfaust 3 von der Seite gegen T-72 wirksam"), PzF->Stats.Penetration > T72->Armor.Side);
	TestTrue(TEXT("RPG-7V2 frontal gegen Leopard wirkungslos"), RPG->Stats.Penetration < Leopard->Armor.Front);
	TestTrue(TEXT("RPG-7V2 von der Seite gegen Leopard wirksam"), RPG->Stats.Penetration > Leopard->Armor.Side);
	return true;
}

#endif
