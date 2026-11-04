#include "Misc/AutomationTest.h"
#include "MilCover.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCoverTest, "MilSim.Core.Cover.ChooseAndThreat",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCoverTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Cover;
	// Mauer bei x = 0 (laeuft entlang Y); Deckungspunkte westlich (schuetzen gegen Osten) und oestlich (gegen Westen)
	TArray<FMilCoverPoint> Points;
	Points.Add({ FVector(-100.f, 0.f, 0.f), FVector(1.f, 0.f, 0.f), EMilCoverHeight::Low });     // 0: West, gegen Osten
	Points.Add({ FVector(-100.f, 400.f, 0.f), FVector(1.f, 0.f, 0.f), EMilCoverHeight::High });  // 1: West, hoch
	Points.Add({ FVector(100.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f), EMilCoverHeight::Low });     // 2: Ost, gegen Westen
	const FVector EastThreat(5000.f, 0.f, 0.f);

	TestTrue(TEXT("Westpunkt schuetzt gegen Osten"), Protects(Points[0], EastThreat));
	TestFalse(TEXT("Ostpunkt schuetzt nicht gegen Osten"), Protects(Points[2], EastThreat));
	TestTrue(TEXT("Schraeg (unter 60 Grad) noch geschuetzt"), Protects(Points[0], FVector(5000.f, 2500.f, 0.f)));
	TestFalse(TEXT("Seitlich (90 Grad) nicht geschuetzt"), Protects(Points[0], FVector(-100.f, 5000.f, 0.f)));

	const TArray<int32> All = { 0, 1, 2 };
	TArray<uint8> Reserved = { 0, 0, 0 };
	// Einheit westlich der Mauer: Punkt 0 (2 m) vs. hoher Punkt 1 (4,5 m x 0,8 = 3,6) -> 0
	TestEqual(TEXT("Naechste schuetzende Deckung"), ChooseCover(Points, All, Reserved, FVector(-300.f, 0.f, 0.f), EastThreat, 1500.f), 0);
	// Hohe Deckung bevorzugt bei aehnlichem Abstand
	TestEqual(TEXT("Hohe Deckung bevorzugt"), ChooseCover(Points, All, Reserved, FVector(-300.f, 250.f, 0.f), EastThreat, 1500.f), 1);
	Reserved[0] = 1;
	TestEqual(TEXT("Reservierte wird uebersprungen"), ChooseCover(Points, All, Reserved, FVector(-300.f, 0.f, 0.f), EastThreat, 1500.f), 1);
	TestEqual(TEXT("Zu weit -> keine"), ChooseCover(Points, All, Reserved, FVector(-5000.f, 0.f, 0.f), EastThreat, 1500.f), INDEX_NONE);
	TestEqual(TEXT("Bedrohung von Westen -> Ostpunkt"), ChooseCover(Points, All, { 0, 0, 0 }, FVector(300.f, 0.f, 0.f), FVector(-5000.f, 0.f, 0.f), 1500.f), 2);

	// Gefahrenkarte
	FMilThreatMap Map(1000.f);
	Map.Add(FVector(5500.f, 500.f, 0.f), 2.f);
	Map.Add(FVector(5500.f, 2500.f, 0.f), 1.f);
	TestEqual(TEXT("Zellwert"), Map.Sample(FVector(5100.f, 100.f, 0.f)), 2.f);
	FVector Center;
	TestTrue(TEXT("Bedrohungsschwerpunkt vorhanden"), Map.ThreatCenter(FVector::ZeroVector, 10000.f, Center));
	// KA-M4: Die Karte hat Hoehenbaender; der Schwerpunkt traegt die Mitte des Bandes als Hoehe (Band 300 cm)
	TestTrue(TEXT("Gewichteter Schwerpunkt"), Center.Equals(FVector(5500.f, (500.f * 2.f + 2500.f) / 3.f, 150.f), 1.f));
	TestFalse(TEXT("Ausserhalb des Radius keine Bedrohung"), Map.ThreatCenter(FVector(-20000.f, 0.f, 0.f), 5000.f, Center));
	Map.Decay(1.f, 1.5f);
	TestEqual(TEXT("Abklingen entfernt schwache Zelle"), Map.NumCells(), 1);
	TestEqual(TEXT("Starke Zelle abgeschwaecht"), Map.Sample(FVector(5100.f, 100.f, 0.f)), 0.5f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
