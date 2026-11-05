#include "Misc/AutomationTest.h"
#include "MilControlMeasure.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel ST, ST-M7: die Planungsgrafik des Spielers - Angriffspfeil, verstaerkter Angriff (breiter Pfeil) und
// Stellung (Linie mit Zinnen). Technisch sind das drei weitere Arten von Fuehrungsmitteln mit Punktliste und
// Breite; Speichern, Darstellung und Zugriff der KI gelten damit von selbst mit.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPlanGraphicTest, "MilSim.Core.PlanGraphic.Shapes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilPlanGraphicTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::ControlMeasures;

	TestTrue(TEXT("Pfeil und Stellung gehoeren zur Planungsgrafik"),
		IsPlanningGraphic(EMilControlMeasureType::AttackArrow)
		&& IsPlanningGraphic(EMilControlMeasureType::MainAttack)
		&& IsPlanningGraphic(EMilControlMeasureType::DefenceLine));
	TestFalse(TEXT("Streifen, Phasenlinie und Ziel nicht"),
		IsPlanningGraphic(EMilControlMeasureType::Boundary) || IsPlanningGraphic(EMilControlMeasureType::PhaseLine)
		|| IsPlanningGraphic(EMilControlMeasureType::Objective));
	TestTrue(TEXT("Pfeile und Stellungen brauchen zwei Punkte"),
		RequiredPoints(EMilControlMeasureType::AttackArrow) == 2 && RequiredPoints(EMilControlMeasureType::MainAttack) == 2
		&& RequiredPoints(EMilControlMeasureType::DefenceLine) == 2);
	TestTrue(TEXT("Kreise brauchen einen"), RequiredPoints(EMilControlMeasureType::Assembly) == 1);
	TestTrue(TEXT("Der Hauptstoss ist breiter als der einfache Angriff"),
		DefaultSize(EMilControlMeasureType::MainAttack) > DefaultSize(EMilControlMeasureType::AttackArrow));
	TestTrue(TEXT("Jede Art hat einen Standardnamen"),
		DefaultName(EMilControlMeasureType::AttackArrow, 1) == TEXT("ANGRIFF 1")
		&& DefaultName(EMilControlMeasureType::MainAttack, 2) == TEXT("HAUPTSTOSS 2")
		&& DefaultName(EMilControlMeasureType::DefenceLine, 3) == TEXT("STELLUNG 3"));

	// --- Angriffspfeil: Achse 1000 m nach Norden, 60 m breit ---
	FMilControlMeasure Arrow;
	Arrow.Type = EMilControlMeasureType::AttackArrow;
	Arrow.Points = { FVector2D(0.f, 0.f), FVector2D(100000.f, 0.f) };
	Arrow.Size = 6000.f;
	TArray<FVector2D> Outline;
	MilSim::ControlMeasures::Outline(Arrow, Outline);
	if (!TestTrue(TEXT("Pfeil hat einen Umriss"), Outline.Num() >= 7))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Pfeil: %d Umrisspunkte, Spitze bei X=%.0f"), Outline.Num(), Arrow.Points[1].X));
	TestTrue(TEXT("Der Umriss ist geschlossen"), Outline[0].Equals(Outline.Last(), 1.f));
	TestTrue(TEXT("Die Spitze liegt am letzten Punkt der Achse"),
		Outline.ContainsByPredicate([&Arrow](const FVector2D& P) { return P.Equals(Arrow.Points[1], 1.f); }));
	// Alles bleibt in der Breite der Spitze (Size) um die Achse herum
	float MaxAcross = 0.f;
	for (const FVector2D& P : Outline)
	{
		MaxAcross = FMath::Max(MaxAcross, FMath::Abs(static_cast<float>(P.Y)));
	}
	TestTrue(FString::Printf(TEXT("Der Umriss bleibt in der Spitzenbreite (%.0f cm)"), MaxAcross),
		FMath::IsNearlyEqual(MaxAcross, Arrow.Size, 1.f));
	TestTrue(TEXT("Mitte des Pfeils ist die Mitte der Achse"), Center(Arrow).Equals(FVector2D(50000.f, 0.f), 1.f));
	TestTrue(TEXT("Punkt auf der Achse liegt im Pfeil"), Contains(Arrow, FVector2D(50000.f, 1000.f)));
	TestFalse(TEXT("Punkt neben dem Pfeil nicht"), Contains(Arrow, FVector2D(50000.f, 5000.f)));
	TestFalse(TEXT("Punkt hinter dem Anfang nicht"), Contains(Arrow, FVector2D(-5000.f, 0.f)));

	// Kurzer Pfeil: die Spitze klappt nicht nach hinten um
	FMilControlMeasure Short = Arrow;
	Short.Points = { FVector2D(0.f, 0.f), FVector2D(4000.f, 0.f) };
	MilSim::ControlMeasures::Outline(Short, Outline);
	float MinAlong = TNumericLimits<float>::Max();
	for (const FVector2D& P : Outline)
	{
		MinAlong = FMath::Min(MinAlong, static_cast<float>(P.X));
	}
	AddInfo(FString::Printf(TEXT("Kurzer Pfeil (40 m): hinterster Umrisspunkt X=%.0f"), MinAlong));
	TestTrue(TEXT("Kurzer Pfeil klappt nicht hinter seinen Anfang"), MinAlong >= -1.f);

	// --- Pfeil mit Zwischenpunkt (Umfassung): der Schaft folgt dem Zug ---
	FMilControlMeasure Bent = Arrow;
	Bent.Points = { FVector2D(0.f, 0.f), FVector2D(50000.f, 50000.f), FVector2D(100000.f, 0.f) };
	MilSim::ControlMeasures::Outline(Bent, Outline);
	TestTrue(TEXT("Pfeil mit Zwischenpunkt hat mehr Umrisspunkte"), Outline.Num() > 7);
	TestTrue(TEXT("Punkt am Zwischenstueck liegt im Pfeil"), Contains(Bent, FVector2D(25000.f, 25000.f)));
	TestTrue(TEXT("Mitte liegt auf halber Laenge des Zuges"), Center(Bent).Equals(FVector2D(50000.f, 50000.f), 2000.f));
	TestTrue(TEXT("Abstand gilt fuer alle Abschnitte"),
		Distance(Bent, FVector2D(75000.f, 25000.f)) < Distance(Bent, FVector2D(75000.f, -40000.f)));

	// --- Stellung: Linie mit Zinnen nach vorn (rechts der Zeichenrichtung) ---
	FMilControlMeasure Line;
	Line.Type = EMilControlMeasureType::DefenceLine;
	Line.Points = { FVector2D(0.f, 0.f), FVector2D(30000.f, 0.f) };	// 300 m nach Norden gezeichnet
	Line.Size = 3000.f;												// Zinnen alle 30 m
	MilSim::ControlMeasures::Outline(Line, Outline);
	int32 Teeth = 0;
	float MaxSide = 0.f;
	for (const FVector2D& P : Outline)
	{
		if (P.Y > 1.f)
		{
			++Teeth;
			MaxSide = FMath::Max(MaxSide, static_cast<float>(P.Y));
		}
		TestFalse(TEXT("Keine Zinne nach hinten"), P.Y < -1.f);
	}
	AddInfo(FString::Printf(TEXT("Stellung 300 m: %d Zinnen, Hoehe %.0f cm"), Teeth, MaxSide));
	TestTrue(TEXT("Zehn Zinnen auf 300 m bei 30 m Abstand"), Teeth == 10);
	TestTrue(TEXT("Zinnen weisen nach vorn (rechts der Zeichenrichtung, UE +Y)"), MaxSide > 0.f);
	TestFalse(TEXT("Eine Linie umschliesst keine Flaeche"), Contains(Line, FVector2D(15000.f, 0.f)));
	TestTrue(TEXT("Der Abstand zur Stellung ist der Abstand zur Linie"),
		FMath::IsNearlyEqual(Distance(Line, FVector2D(15000.f, 5000.f)), 5000.f, 1.f));

	// Zu wenige Punkte: kein Umriss statt einer falschen Form
	FMilControlMeasure Broken = Arrow;
	Broken.Points = { FVector2D(0.f, 0.f) };
	MilSim::ControlMeasures::Outline(Broken, Outline);
	TestTrue(TEXT("Pfeil mit einem Punkt hat keinen Umriss"), Outline.IsEmpty());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
