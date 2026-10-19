#include "Misc/AutomationTest.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleDamage.h"
#include "MilVehicleMovement.h"
#include "MilVehicleStore.h"
#include "MilGameplayTags.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel A Landstreitkraefte (docs/CONCEPT_LAND.md)

namespace MilLandTest
{
	const UMilVehicleDefinition* LoadVehicle(const TCHAR* Name)
	{
		return LoadObject<UMilVehicleDefinition>(nullptr, *FString::Printf(TEXT("/Game/MilSim/Data/Vehicles/%s.%s"), Name, Name));
	}
}

// A-M1: alle Fahrzeugtypen vorhanden (Rolle, Schutzklasse, Fahrer ausser Anhaenger), Schutzklasse wirkt, Schnee bremst
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLandCatalogTest, "MilSim.Core.Land.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLandCatalogTest::RunTest(const FString& Parameters)
{
	using namespace MilLandTest;
	const TCHAR* Names[] = { TEXT("DA_Vehicle_Jeep"), TEXT("DA_Vehicle_Tank"), TEXT("DA_Vehicle_SupplyTruck"), TEXT("DA_Vehicle_FuelTruck"),
		TEXT("DA_Vehicle_Workshop"), TEXT("DA_Vehicle_FieldGun"), TEXT("DA_Vehicle_Humvee"), TEXT("DA_Vehicle_Motorcycle"), TEXT("DA_Vehicle_Quad"),
		TEXT("DA_Vehicle_SpecialForces"), TEXT("DA_Vehicle_OverSnow"), TEXT("DA_Vehicle_IFV"), TEXT("DA_Vehicle_APC"), TEXT("DA_Vehicle_Recon"),
		TEXT("DA_Vehicle_ATGMCarrier"), TEXT("DA_Vehicle_MortarCarrier"), TEXT("DA_Vehicle_SPG"), TEXT("DA_Vehicle_MLRS"), TEXT("DA_Vehicle_AAGun"),
		TEXT("DA_Vehicle_SAMCommand"), TEXT("DA_Vehicle_SAMLauncher"), TEXT("DA_Vehicle_RadarTruck"), TEXT("DA_Vehicle_RadarTrailer"),
		TEXT("DA_Vehicle_EngineerTank"), TEXT("DA_Vehicle_MineClearer"), TEXT("DA_Vehicle_BridgeLayer"), TEXT("DA_Vehicle_Recovery"),
		TEXT("DA_Vehicle_Ambulance"), TEXT("DA_Vehicle_Truck"), TEXT("DA_Vehicle_CommandTruck"), TEXT("DA_Vehicle_CommsMast"),
		TEXT("DA_Vehicle_Satcom"), TEXT("DA_Vehicle_EW") };
	const FGameplayTag Trailer = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Trailer"));
	for (const TCHAR* Name : Names)
	{
		const UMilVehicleDefinition* Def = LoadVehicle(Name);
		if (!TestNotNull(FString::Printf(TEXT("%s vorhanden"), Name), Def))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("%s: Rolle"), Name), Def->VehicleRole.IsValid());
		TestTrue(FString::Printf(TEXT("%s: Fahrer oder Anhaenger"), Name),
			Def->FindSeat(MilSimTags::SeatRole_Driver) != INDEX_NONE || Def->HasCapability(Trailer));
		for (const FMilWeaponStationDef& Station : Def->WeaponStations)
		{
			TestNotNull(FString::Printf(TEXT("%s: Waffe der Station"), Name), Station.Weapon.Get());
		}
	}

	// Schutzklasse: Gewehr wirkungslos gegen Schuetzenpanzer/Humvee, Maschinenkanone (Panzerbrand) durchschlaegt Humvee und SPz-Seite,
	// nicht die Front des Kampfpanzers
	const UMilVehicleDefinition* IFV = LoadVehicle(TEXT("DA_Vehicle_IFV"));
	const UMilVehicleDefinition* Humvee = LoadVehicle(TEXT("DA_Vehicle_Humvee"));
	const UMilVehicleDefinition* Tank = LoadVehicle(TEXT("DA_Vehicle_Tank"));
	if (IFV && Humvee && Tank)
	{
		FMilVehicleStore Store;
		const FMilVehicleSpawnParams Params;
		const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Rifle"));
		const FGameplayTag Autocannon = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Autocannon"));
		const FVector FromFront(-1.f, 0.f, 0.f), FromSide(0.f, 1.f, 0.f);
		auto Hit = [&](const UMilVehicleDefinition* Def, float Damage, float Pen, const FGameplayTag& Class, const FVector& Dir)
		{
			const FMilVehicleId Id = Store.Add(*Def, Params);
			FMilVehicleRuntime Runtime = *Store.FindRuntime(Id);
			FMilVehicleState State = *Store.FindState(Id);
			FRandomStream Random(3);
			return MilSim::VehicleDamage::ApplyHit(*Def, Runtime, State, Damage, Pen, Random, Class, Def->Armor.ForShotDirection(Dir)).bPenetrated;
		};
		TestFalse(TEXT("Gewehr gegen SPz wirkungslos"), Hit(IFV, 35.f, 5.f, Rifle, FromSide));
		TestFalse(TEXT("Gewehr gegen Humvee wirkungslos"), Hit(Humvee, 35.f, 5.f, Rifle, FromSide));
		TestTrue(TEXT("MK gegen Humvee"), Hit(Humvee, 140.f, 90.f, Autocannon, FromFront));
		TestTrue(TEXT("MK gegen SPz-Seite"), Hit(IFV, 140.f, 90.f, Autocannon, FromSide));
		TestFalse(TEXT("MK gegen SPz-Front wirkungslos"), Hit(IFV, 140.f, 90.f, Autocannon, FromFront));
		TestFalse(TEXT("MK gegen Kampfpanzer-Front wirkungslos"), Hit(Tank, 140.f, 90.f, Autocannon, FromFront));
	}

	// Schnee: Rad 0,4, Kette 0,7, Ueberschnee 1,0
	const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"));
	const UMilVehicleDefinition* Jeep = LoadVehicle(TEXT("DA_Vehicle_Jeep"));
	const UMilVehicleDefinition* OverSnow = LoadVehicle(TEXT("DA_Vehicle_OverSnow"));
	if (Jeep && Tank && OverSnow)
	{
		TestEqual(TEXT("Schnee Rad"), MilSim::VehicleMovement::FindSurfaceFactors(*Jeep, Snow).SpeedFactor, 0.4f);
		TestEqual(TEXT("Schnee Kette"), MilSim::VehicleMovement::FindSurfaceFactors(*Tank, Snow).SpeedFactor, 0.7f);
		TestEqual(TEXT("Schnee Ueberschnee"), MilSim::VehicleMovement::FindSurfaceFactors(*OverSnow, Snow).SpeedFactor, 1.f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
