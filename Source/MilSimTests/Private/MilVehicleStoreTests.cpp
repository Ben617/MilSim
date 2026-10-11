#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilOrganizationModel.h"
#include "MilOrgInstantiation.h"
#include "MilOrgTemplate.h"
#include "MilUnitDefinition.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMath.h"
#include "MilVehicleStore.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilVehicleTest
{
	UMilVehicleDefinition* MakeJeep()
	{
		UMilVehicleDefinition* Jeep = NewObject<UMilVehicleDefinition>();
		Jeep->Dimensions = FVector(490.f, 220.f, 190.f);
		Jeep->Fuel.Capacity = 95.f;
		auto Seat = [](const FGameplayTag& Role, int32 Station = -1)
		{
			FMilVehicleSeatDef S;
			S.Role = Role;
			S.WeaponStation = Station;
			return S;
		};
		Jeep->Seats = { Seat(MilSimTags::SeatRole_Driver), Seat(MilSimTags::SeatRole_Commander), Seat(MilSimTags::SeatRole_Gunner, 0),
			Seat(MilSimTags::SeatRole_Passenger), Seat(MilSimTags::SeatRole_Passenger) };
		FMilVehicleZoneDef Hull;
		Hull.Zone = MilSimTags::VehicleZone_Hull;
		Hull.MaxHealth = 300.f;
		FMilVehicleZoneDef Mobility;
		Mobility.Zone = MilSimTags::VehicleZone_Mobility;
		Mobility.MaxHealth = 150.f;
		Jeep->Zones = { Mobility, Hull };
		FMilWeaponStationDef Station;
		FMilAmmoLoad Load;
		Load.Rounds = 800;
		Station.Ammo = { Load };
		Jeep->WeaponStations = { Station };
		return Jeep;
	}
}

// Fahrzeugspeicher, Definition, Geometrie (P5-M2)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleStoreTest, "MilSim.Core.Vehicle.StoreAndDefinition",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilVehicleStoreTest::RunTest(const FString& Parameters)
{
	UMilVehicleDefinition* Jeep = MilVehicleTest::MakeJeep();
	TestEqual(TEXT("Fahrersitz"), Jeep->FindSeat(MilSimTags::SeatRole_Driver), 0);
	TestEqual(TEXT("Zwei Mitfahrer"), Jeep->CountSeats(MilSimTags::SeatRole_Passenger), 2);
	TestEqual(TEXT("Rumpf-Bereich"), Jeep->FindZone(MilSimTags::VehicleZone_Hull), 1);
	TestEqual(TEXT("Kein Waffenbereich"), Jeep->FindZone(MilSimTags::VehicleZone_Weapons), INDEX_NONE);

	FMilVehicleStore Store;
	FMilVehicleSpawnParams Params;
	Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
	Params.Org = FMilOrgId(7);
	Params.Location = FVector(100, 200, 0);
	Params.Yaw = 90.f;
	Params.FuelFraction = 0.5f;
	const FMilVehicleId A = Store.Add(*Jeep, Params);
	Params.FuelFraction = 1.f;
	const FMilVehicleId B = Store.Add(*Jeep, Params);
	const FMilVehicleId C = Store.Add(*Jeep, Params);
	TestTrue(TEXT("IDs gueltig und verschieden"), A.IsValid() && A != B && B != C);
	TestEqual(TEXT("Drei Fahrzeuge"), Store.Num(), 3);
	TestTrue(TEXT("Halber Tank"), FMath::IsNearlyEqual(Store.FindState(A)->Fuel, 47.5f));
	TestEqual(TEXT("Fuenf freie Sitze"), Store.FindRuntime(A)->Seats.Num(), 5);
	TestEqual(TEXT("Keine Besatzung"), Store.CountOccupants(A), 0);
	TestTrue(TEXT("Bereiche voll"), Store.FindRuntime(A)->ZoneHealth.Num() == 2 && Store.FindRuntime(A)->ZoneHealth[1] == 300.f);
	TestTrue(TEXT("Munition je Station"), Store.FindRuntime(A)->Stations.Num() == 1 && Store.FindRuntime(A)->Stations[0].Rounds[0] == 800);
	TestEqual(TEXT("Gruppe"), Store.FindIdentity(A)->Org, FMilOrgId(7));
	TestTrue(TEXT("Definition"), Store.FindDefinition(B) == Jeep);

	// Besatzung (Datenebene)
	Store.FindRuntimeMutable(B)->Seats[0] = FMilUnitId(42);
	TestEqual(TEXT("Sitz des Soldaten"), Store.FindSeatOf(B, FMilUnitId(42)), 0);
	TestEqual(TEXT("Ein Insasse"), Store.CountOccupants(B), 1);

	// Entfernen per Tausch: IDs bleiben stabil
	TestTrue(TEXT("Entfernt"), Store.Remove(A));
	TestFalse(TEXT("Nicht mehr enthalten"), Store.Contains(A));
	TestEqual(TEXT("Zwei uebrig"), Store.Num(), 2);
	TestEqual(TEXT("B behaelt Besatzung"), Store.FindSeatOf(B, FMilUnitId(42)), 0);
	TestTrue(TEXT("C erreichbar"), Store.FindTransform(C) && Store.FindTransform(C)->Location.Equals(FVector(100, 200, 0)));
	const FMilVehicleId D = Store.Add(*Jeep, Params);
	TestTrue(TEXT("Keine ID-Wiederverwendung"), D != A && D.Value > C.Value);

	// Geometrie: Strahl gegen gedrehten Quader (Gier 90 Grad -> Laenge entlang Y)
	using MilSim::VehicleMath::IntersectRay;
	const FVector Base(0, 0, 0);
	TestTrue(TEXT("Treffer von oben"), FMath::IsNearlyEqual(IntersectRay(FVector(0, 0, 1000), FVector(0, 0, -1), 5000.f, Base, 90.f, Jeep->Dimensions), 810.f, 0.5f));
	TestTrue(TEXT("Laengs gedreht: bei Y=230 Treffer"), IntersectRay(FVector(0, 230, 1000), FVector(0, 0, -1), 5000.f, Base, 90.f, Jeep->Dimensions) >= 0.f);
	TestTrue(TEXT("Quer: bei X=230 kein Treffer"), IntersectRay(FVector(230, 0, 1000), FVector(0, 0, -1), 5000.f, Base, 90.f, Jeep->Dimensions) < 0.f);
	TestTrue(TEXT("Zu kurz"), IntersectRay(FVector(0, 0, 1000), FVector(0, 0, -1), 500.f, Base, 90.f, Jeep->Dimensions) < 0.f);
	TestTrue(TEXT("Seitlich von vorn"), FMath::IsNearlyEqual(IntersectRay(FVector(0, -1000, 100), FVector(0, 1, 0), 5000.f, Base, 90.f, Jeep->Dimensions), 755.f, 0.5f));
	TestTrue(TEXT("Lokal -> Welt"), MilSim::VehicleMath::LocalToWorld(Base, 90.f, FVector2D(100, 0)).Equals(FVector(0, 100, 0), 0.01));
	return true;
}

// Fahrzeuge in Organisation und Templates (P5-M2)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleOrgTest, "MilSim.Core.Vehicle.OrganizationAndTemplate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilVehicleOrgTest::RunTest(const FString& Parameters)
{
	FMilOrganizationModel Model;
	FMilOrgId Squad, Team;
	Model.AddOrg(TEXT("Gruppe"), FGameplayTag(), FMilOrgId(), Squad);
	Model.AddOrg(TEXT("Trupp"), FGameplayTag(), Squad, Team);
	const FMilVehicleId V1(1), V2(2);
	TestTrue(TEXT("Zuordnen"), Model.AssignVehicle(V1, Squad) == EMilOrgResult::Ok);
	Model.AssignVehicle(V2, Team);
	TestEqual(TEXT("Gruppe von V1"), Model.GetOrgOfVehicle(V1), Squad);
	TArray<FMilVehicleId> All;
	Model.CollectVehiclesRecursive(Squad, All);
	TestEqual(TEXT("Rekursiv beide"), All.Num(), 2);
	Model.AssignVehicle(V2, Squad);
	TestTrue(TEXT("Umgehaengt"), Model.FindOrg(Team)->Vehicles.IsEmpty() && Model.FindOrg(Squad)->Vehicles.Num() == 2);
	Model.RemoveVehicle(V1);
	TestFalse(TEXT("Entfernt"), Model.GetOrgOfVehicle(V1).IsValid());
	TestTrue(TEXT("Fahrzeuge zaehlen nicht als Soldaten"), [&]() { TArray<FMilUnitId> U; Model.CollectUnitsRecursive(Squad, U); return U.IsEmpty(); }());
	Model.RemoveOrg(Squad);
	TestFalse(TEXT("Mit Organisation geloest"), Model.GetOrgOfVehicle(V2).IsValid());

	// Template mit Fahrzeugen: je Slot Count Fahrzeuge, der jeweiligen Organisation zugeordnet
	UMilUnitDefinition* Rifleman = NewObject<UMilUnitDefinition>();
	UMilVehicleDefinition* Jeep = MilVehicleTest::MakeJeep();
	UMilOrgTemplate* Template = NewObject<UMilOrgTemplate>();
	Template->DisplayName = FText::FromString(TEXT("Gruppe (mot.)"));
	FMilOrgTemplateUnitSlot Slot;
	Slot.Unit = Rifleman;
	Slot.Count = 9;
	Slot.bIsCommander = true;
	Template->Units = { Slot };
	FMilOrgTemplateVehicleSlot VehicleSlot;
	VehicleSlot.Vehicle = Jeep;
	VehicleSlot.Count = 2;
	Template->Vehicles = { VehicleSlot };
	FMilOrganizationModel Model2;
	uint32 NextUnit = 1, NextVehicle = 1;
	const FMilOrgId Root = MilSim::InstantiateOrgTemplate(*Template, Model2, MilSim::FOrgInstantiationParams(),
		[&](const UMilUnitDefinition&, const FGameplayTag&, FMilOrgId) { return FMilUnitId(NextUnit++); },
		[&](const UMilVehicleDefinition& Definition, FMilOrgId) { return &Definition == Jeep ? FMilVehicleId(NextVehicle++) : FMilVehicleId(); });
	TestTrue(TEXT("Wurzel"), Root.IsValid());
	TestEqual(TEXT("Zwei Fahrzeuge in der Gruppe"), Model2.FindOrg(Root)->Vehicles.Num(), 2);
	TestEqual(TEXT("Neun Soldaten"), Model2.FindOrg(Root)->Units.Num(), 9);
	// Ohne Fahrzeug-Funktion: keine Fahrzeuge (bisherige Aufrufer)
	FMilOrganizationModel Model3;
	const FMilOrgId Root3 = MilSim::InstantiateOrgTemplate(*Template, Model3, MilSim::FOrgInstantiationParams(),
		[&](const UMilUnitDefinition&, const FGameplayTag&, FMilOrgId) { return FMilUnitId(NextUnit++); });
	TestTrue(TEXT("Ohne Fahrzeuge"), Model3.FindOrg(Root3)->Vehicles.IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
