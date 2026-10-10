#include "Misc/AutomationTest.h"
#include "MilSelection.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSelectionSetTest, "MilSim.Core.Selection.Set",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSelectionSetTest::RunTest(const FString& Parameters)
{
	const FMilUnitId A(1), B(2), C(3);
	FMilSelectionSet Set;

	TestTrue(TEXT("Ersetzen aendert"), Set.Apply({ A, B, A, FMilUnitId() }, EMilSelectionMode::Replace));
	TestEqual(TEXT("Duplikate/ungueltige entfernt"), Set.Num(), 2);
	TestFalse(TEXT("Gleiche Auswahl aendert nichts"), Set.Apply({ A, B }, EMilSelectionMode::Replace));

	TestTrue(TEXT("Ergaenzen"), Set.Apply({ B, C }, EMilSelectionMode::Add));
	TestEqual(TEXT("A,B,C"), Set.Num(), 3);
	TestEqual(TEXT("Reihenfolge stabil"), Set.GetUnits()[2], C);
	TestFalse(TEXT("Erneut ergaenzen aendert nichts"), Set.Apply({ C }, EMilSelectionMode::Add));

	TestTrue(TEXT("Entfernen"), Set.Apply({ A }, EMilSelectionMode::Remove));
	TestFalse(TEXT("A nicht mehr enthalten"), Set.Contains(A));
	TestFalse(TEXT("Entfernen nicht enthaltener"), Set.Apply({ A }, EMilSelectionMode::Remove));

	TestTrue(TEXT("Ersetzen durch leer"), Set.Apply({}, EMilSelectionMode::Replace));
	TestTrue(TEXT("Leer"), Set.IsEmpty());
	TestFalse(TEXT("Leeren einer leeren Auswahl"), Set.Clear());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSelectionScreenTest, "MilSim.Core.Selection.Screen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSelectionScreenTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Selection;

	const FBox2D Rect = MakeRect(FVector2D(100, 200), FVector2D(10, 20));
	TestEqual(TEXT("Rechteck normalisiert Min"), Rect.Min, FVector2D(10, 20));
	TestEqual(TEXT("Rechteck normalisiert Max"), Rect.Max, FVector2D(100, 200));

	TestFalse(TEXT("Kleine Bewegung = Klick"), IsDragSelection(FVector2D(0, 0), FVector2D(3, 3), 6.f));
	TestTrue(TEXT("Grosse Bewegung = Rahmen"), IsDragSelection(FVector2D(0, 0), FVector2D(10, 0), 6.f));

	TArray<FMilScreenCandidate> Candidates;
	Candidates.Add({ FMilUnitId(1), FVector2D(50, 50), true });
	Candidates.Add({ FMilUnitId(2), FVector2D(150, 50), true });
	Candidates.Add({ FMilUnitId(3), FVector2D(60, 60), false });  // hinter der Kamera
	Candidates.Add({ FMilUnitId(4), FVector2D(100, 200), true }); // genau auf dem Rand

	TArray<FMilUnitId> Hits;
	CollectInRect(Candidates, Rect, Hits);
	TestEqual(TEXT("Zwei Treffer (innen + Rand)"), Hits.Num(), 2);
	TestEqual(TEXT("Erster Treffer"), Hits[0], FMilUnitId(1));
	TestEqual(TEXT("Randtreffer"), Hits[1], FMilUnitId(4));

	TestEqual(TEXT("Naechster innerhalb Toleranz"), FindNearest(Candidates, FVector2D(145, 52), 10.f), FMilUnitId(2));
	TestFalse(TEXT("Nichts in Toleranz"), FindNearest(Candidates, FVector2D(500, 500), 10.f).IsValid());
	TestFalse(TEXT("Unsichtbare ignoriert"), FindNearest(Candidates, FVector2D(60, 60), 5.f).IsValid());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
