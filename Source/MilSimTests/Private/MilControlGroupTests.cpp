#include "Misc/AutomationTest.h"
#include "MilControlGroups.h"
#include "MilUnitStore.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilControlGroupsTest, "MilSim.Core.ControlGroups.AssignRecall",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilControlGroupsTest::RunTest(const FString& Parameters)
{
	const FMilUnitId A(1), B(2), C(3);
	FMilControlGroups Groups;

	TestTrue(TEXT("Alle Gruppen anfangs leer"), Groups.Get(0).IsEmpty() && Groups.Get(9).IsEmpty());
	TestFalse(TEXT("Index 10 ungueltig"), Groups.Assign(10, { A }));
	TestTrue(TEXT("Ungueltiger Index liefert leer"), Groups.Get(-1).IsEmpty());

	TestTrue(TEXT("Zuweisen"), Groups.Assign(1, { A, B, B, FMilUnitId() }));
	TestEqual(TEXT("Duplikate/ungueltige entfernt"), Groups.Get(1).Num(), 2);

	Groups.Assign(2, { B });
	TestTrue(TEXT("Einheit in mehreren Gruppen"), Groups.Get(1).Contains(B) && Groups.Get(2).Contains(B));

	Groups.AddTo(2, { C, B });
	TestEqual(TEXT("Ergaenzen ohne Duplikat"), Groups.Get(2).Num(), 2);

	Groups.Assign(1, { C });
	TestEqual(TEXT("Zuweisen ersetzt"), Groups.Get(1).Num(), 1);

	Groups.RemoveUnit(C);
	TestTrue(TEXT("Entfernt aus Gruppe 1"), Groups.Get(1).IsEmpty());
	TestEqual(TEXT("Entfernt aus Gruppe 2"), Groups.Get(2).Num(), 1);

	Groups.Assign(2, {});
	TestTrue(TEXT("Leere Auswahl leert Gruppe"), Groups.Get(2).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDoubleTapTest, "MilSim.Core.ControlGroups.DoubleTap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilDoubleTapTest::RunTest(const FString& Parameters)
{
	FMilDoubleTapDetector Detector;
	TestFalse(TEXT("Erster Druck"), Detector.Register(1, 10.0, 0.3));
	TestTrue(TEXT("Zweiter Druck im Fenster"), Detector.Register(1, 10.2, 0.3));
	TestFalse(TEXT("Dritter Druck beginnt neu"), Detector.Register(1, 10.3, 0.3));
	TestFalse(TEXT("Zu spaet"), Detector.Register(1, 11.0, 0.3));
	TestFalse(TEXT("Andere Taste"), Detector.Register(2, 11.1, 0.3));
	TestTrue(TEXT("Wieder dieselbe"), Detector.Register(2, 11.2, 0.3));
	Detector.Register(3, 12.0, 0.3);
	Detector.Reset();
	TestFalse(TEXT("Nach Reset kein Doppeldruck"), Detector.Register(3, 12.1, 0.3));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCentroidTest, "MilSim.Core.UnitStore.Centroid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCentroidTest::RunTest(const FString& Parameters)
{
	FMilUnitStore Store;
	FMilUnitSpawnParams Params;
	Params.Location = FVector(0, 0, 0);
	const FMilUnitId A = Store.Add(FPrimaryAssetId(), FMilUnitStats(), Params);
	Params.Location = FVector(200, 100, 0);
	const FMilUnitId B = Store.Add(FPrimaryAssetId(), FMilUnitStats(), Params);

	FVector Centroid;
	TestTrue(TEXT("Mittelpunkt berechnet"), Store.ComputeCentroid({ A, B, FMilUnitId(999) }, Centroid));
	TestTrue(TEXT("Unbekannte ignoriert"), Centroid.Equals(FVector(100, 50, 0)));
	TestFalse(TEXT("Keine existierende Einheit"), Store.ComputeCentroid({ FMilUnitId(999) }, Centroid));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
