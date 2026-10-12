#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilVehicleDamage.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleStore.h"

#if WITH_DEV_AUTOMATION_TESTS

// Vereinfachtes Schadensmodell (P5-M5): Durchschlag, Bereichswahl nach Anteil, Wirkungen je Bereich
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleDamageTest, "MilSim.Core.Vehicle.Damage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilVehicleDamageTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::VehicleDamage;
	UMilVehicleDefinition* Def = NewObject<UMilVehicleDefinition>();
	auto Zone = [](const FGameplayTag& Tag, float Health, float Weight) { FMilVehicleZoneDef Z; Z.Zone = Tag; Z.MaxHealth = Health; Z.HitWeight = Weight; return Z; };
	Def->Zones = { Zone(MilSimTags::VehicleZone_Mobility, 150.f, 3.f), Zone(MilSimTags::VehicleZone_Weapons, 80.f, 1.f), Zone(MilSimTags::VehicleZone_Hull, 300.f, 4.f),
		Zone(MilSimTags::VehicleZone_Crew, 100.f, 2.f), Zone(MilSimTags::VehicleZone_Fuel, 60.f, 1.f) };
	Def->Fuel.Capacity = 95.f;
	FMilVehicleStore Store;
	FMilVehicleSpawnParams Params;
	const FMilVehicleId Id = Store.Add(*Def, Params);
	FMilVehicleRuntime& Runtime = *Store.FindRuntimeMutable(Id);
	FMilVehicleState& State = *Store.FindStateMutable(Id);

	// Bereichswahl nach Anteil (3:1:4:2:1)
	FRandomStream Random(12345);
	TArray<int32> Counts;
	Counts.Init(0, 5);
	for (int32 i = 0; i < 11000; ++i) { ++Counts[PickZone(*Def, Random)]; }
	const float Expected[] = { 3000.f, 1000.f, 4000.f, 2000.f, 1000.f };
	bool bDistribution = true;
	for (int32 z = 0; z < 5; ++z) { bDistribution &= FMath::Abs(Counts[z] - Expected[z]) < 250.f; }
	TestTrue(FString::Printf(TEXT("Verteilung nach Anteil (%d/%d/%d/%d/%d)"), Counts[0], Counts[1], Counts[2], Counts[3], Counts[4]), bDistribution);
	FRandomStream A(7), B(7);
	TestEqual(TEXT("Reproduzierbar"), PickZone(*Def, A), PickZone(*Def, B));

	// Panzerung: Durchschlag unter der schwaechsten Stelle -> keine Wirkung
	Def->Armor.Front = 30.f; Def->Armor.Side = 15.f; Def->Armor.Rear = 10.f; Def->Armor.Top = 12.f;
	TestEqual(TEXT("Schwaechste Stelle"), Def->Armor.Minimum(), 10.f);
	const TArray<float> Before(Runtime.ZoneHealth.GetData(), Runtime.ZoneHealth.Num());
	FHitOutcome Out = ApplyHit(*Def, Runtime, State, 50.f, 8.f, Random);
	TestFalse(TEXT("8 mm gegen 10 mm: kein Durchschlag"), Out.bPenetrated);
	TestTrue(TEXT("Bereiche unveraendert"), TArray<float>(Runtime.ZoneHealth.GetData(), Runtime.ZoneHealth.Num()) == Before);
	Out = ApplyHit(*Def, Runtime, State, 50.f, 10.f, Random);
	TestTrue(TEXT("10 mm: Durchschlag, ein Bereich getroffen"), Out.bPenetrated && Out.Zone != INDEX_NONE && Runtime.ZoneHealth[Out.Zone] < Before[Out.Zone]);
	Def->Armor = FMilVehicleArmor();

	// Wirkungen je Bereich: gezielt ueber Anteile (nur ein Bereich mit Gewicht)
	auto OnlyZone = [&](int32 Index) { for (int32 z = 0; z < Def->Zones.Num(); ++z) { Def->Zones[z].HitWeight = z == Index ? 1.f : 0.f; } };
	OnlyZone(3);
	Out = ApplyHit(*Def, Runtime, State, 40.f, 5.f, Random);
	TestTrue(TEXT("Besatzungsraum: halber Schaden fuer einen Insassen"), Out.Zone == 3 && FMath::IsNearlyEqual(Out.CrewDamage, 20.f));
	OnlyZone(4);
	State.Fuel = 50.f;
	ApplyHit(*Def, Runtime, State, 100.f, 5.f, Random);
	TestEqual(TEXT("Kraftstoffanlage zerstoert: Tank leer"), State.Fuel, 0.f);
	OnlyZone(1);
	TestTrue(TEXT("Bewaffnung intakt"), AreWeaponsOperational(*Def, Runtime, State));
	ApplyHit(*Def, Runtime, State, 100.f, 5.f, Random);
	TestFalse(TEXT("Bewaffnung zerstoert: Stationen aus"), AreWeaponsOperational(*Def, Runtime, State));
	OnlyZone(2);
	State.bEngineOn = true;
	Out = ApplyHit(*Def, Runtime, State, 250.f, 5.f, Random);
	TestFalse(TEXT("Rumpf 50: noch nicht zerstoert"), Out.bDestroyed || State.bDestroyed);
	Out = ApplyHit(*Def, Runtime, State, 60.f, 5.f, Random);
	TestTrue(TEXT("Rumpf 0: zerstoert, Motor aus"), Out.bDestroyed && State.bDestroyed && !State.bEngineOn);
	const float HullAfter = Runtime.ZoneHealth[2];
	Out = ApplyHit(*Def, Runtime, State, 60.f, 5.f, Random);
	TestTrue(TEXT("Wrack nimmt keinen Schaden mehr"), !Out.bPenetrated && Runtime.ZoneHealth[2] == HullAfter);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
