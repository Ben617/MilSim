#include "Misc/AutomationTest.h"
#include "MilAggregate.h"
#include "MilUnitStore.h"
#include "MilWeaponCycle.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAggregateTest, "MilSim.Core.Aggregate.RecordAndFollow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilAggregateTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Aggregate;
	FMilUnitStore Store;
	FMilWeaponStats Weapon;
	Weapon.MagazineCapacity = 30;
	FMilUnitStats Stats;
	Stats.MaxHealth = 100.f;

	auto Add = [&](const FVector& Location, float Yaw)
	{
		FMilUnitSpawnParams Params;
		Params.Location = Location;
		Params.Yaw = Yaw;
		Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		return Store.Add(FPrimaryAssetId(), Stats, Params, &Weapon, 2);
	};
	const FMilUnitId Anchor = Add(FVector(1000.f, 0.f, 50.f), 0.f);
	const FMilUnitId Right = Add(FVector(1000.f, 300.f, 60.f), 0.f);   // 3 m rechts
	const FMilUnitId Behind = Add(FVector(600.f, 0.f, 40.f), 90.f);   // 4 m hinten, blickt nach rechts
	const FMilUnitId Fallen = Add(FVector(800.f, -200.f, 40.f), 0.f);
	MilSim::Health::ApplyDamage(*Store.FindHealthMutable(Fallen), 1000.f, Stats);
	const TArray<FMilUnitId> Units = { Anchor, Right, Behind, Fallen };

	FMilAggregateRecord Record;
	TestFalse(TEXT("Ohne gueltigen Anker kein Datensatz"), Build(Store, FMilOrgId(), FMilUnitId(), Units, Record));
	if (!TestTrue(TEXT("Datensatz gebaut"), Build(Store, FMilOrgId(), Anchor, Units, Record)))
	{
		return false;
	}
	TestEqual(TEXT("Mitglieder ohne Anker und ohne Ausgefallene"), Record.Members.Num(), 2);
	TestEqual(TEXT("Staerke = handlungsfaehige inkl. Anker"), Record.Strength, 3);
	TestEqual(TEXT("Munition 3 x 2 x 30"), Record.Rounds, 180);
	TestTrue(TEXT("Gesundheit voll"), FMath::IsNearlyEqual(Record.HealthFraction, 1.f));
	TestTrue(TEXT("Kampfwert = Staerke bei voller Munition"), FMath::IsNearlyEqual(Record.CombatValue, 3.f));
	TestTrue(TEXT("Kampfwert halbiert sich mit halber Munition"), FMath::IsNearlyEqual(ComputeCombatValue(3, 90, 1.f), 1.5f));
	TestEqual(TEXT("Kampfwert ohne Staerke 0"), ComputeCombatValue(0, 100, 1.f), 0.f);

	// Anker bewegt und dreht sich um 90 Grad -> Mitglieder starr mitgefuehrt
	FMilUnitTransform* AnchorTransform = Store.FindTransformMutable(Anchor);
	AnchorTransform->Location = FVector(5000.f, 5000.f, 50.f);
	AnchorTransform->Yaw = 90.f;
	Store.FindMovementMutable(Anchor)->Velocity = FVector(0.f, 150.f, 0.f);
	FollowAnchor(Record, Store);
	const FVector RightLocation = Store.FindTransform(Right)->Location;
	const FVector BehindLocation = Store.FindTransform(Behind)->Location;
	// Rahmen 90 Grad gedreht: "rechts" (+Y lokal) zeigt jetzt nach -X, "hinten" (-X lokal) nach -Y
	TestTrue(FString::Printf(TEXT("Rechter Soldat rechts vom Anker (%s)"), *RightLocation.ToString()), RightLocation.Equals(FVector(4700.f, 5000.f, 60.f), 0.1f));
	TestTrue(FString::Printf(TEXT("Hinterer Soldat hinter dem Anker (%s)"), *BehindLocation.ToString()), BehindLocation.Equals(FVector(5000.f, 4600.f, 40.f), 0.1f));
	TestTrue(TEXT("Blickrichtung relativ erhalten"), FMath::IsNearlyEqual(Store.FindTransform(Behind)->Yaw, 180.f, 0.01f) || FMath::IsNearlyEqual(Store.FindTransform(Behind)->Yaw, -180.f, 0.01f));
	TestTrue(TEXT("Mitglieder uebernehmen Ankergeschwindigkeit"), Store.GetMovements()[Store.IndexOf(Right)].Velocity.Equals(FVector(0.f, 150.f, 0.f)));
	TestTrue(TEXT("Ausgefallener bleibt liegen"), Store.FindTransform(Fallen)->Location.Equals(FVector(800.f, -200.f, 40.f)));

	// Navmesh-Korrektur wirkt additiv
	Record.Members[0].Correction = FVector(0.f, 50.f, 0.f);
	FollowAnchor(Record, Store);
	TestTrue(TEXT("Korrektur angewendet"), Store.FindTransform(Record.Members[0].Unit)->Location.Equals(FVector(4700.f, 5050.f, 60.f), 0.1f));

	// Verlustfrei: Einzeldaten unveraendert, Zusammenfassung folgt Aenderungen
	TestEqual(TEXT("Munition des Soldaten unveraendert"), MilSim::Weapons::TotalRounds(*Store.FindWeaponState(Right)), 60);
	MilSim::Health::ApplyDamage(*Store.FindHealthMutable(Right), 50.f, Stats);
	RefreshSummary(Record, Store);
	TestEqual(TEXT("Staerke nach Treffer (verwundet zaehlt)"), Record.Strength, 3);
	TestTrue(TEXT("Gesundheitsanteil sinkt"), Record.HealthFraction < 1.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
