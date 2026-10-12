#include "Misc/AutomationTest.h"
#include "MilMinimap.h"

#if WITH_DEV_AUTOMATION_TESTS

// Minimap: Lage unten links, Seitenverhaeltnis, Ausrichtung (+X oben, +Y rechts), Hin- und Rueckabbildung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMinimapTest, "MilSim.Core.Minimap.Layout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMinimapTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Minimap;
	// Welt 1200 m (X) x 600 m (Y), Bildschirm 1920 x 1080, laengste Seite 300 px, Rand 16 px
	const FBox2D World(FVector2D(-60000.0, -30000.0), FVector2D(60000.0, 30000.0));
	const FLayout L = MakeLayout(World, FVector2D(1920.0, 1080.0), 300.f, 16.f);
	TestTrue(TEXT("Gueltig"), L.IsValid());
	TestTrue(TEXT("Breite ~ Welt-Y (150 px), Hoehe ~ Welt-X (300 px)"), FMath::IsNearlyEqual(L.Size.X, 150.0, 0.01) && FMath::IsNearlyEqual(L.Size.Y, 300.0, 0.01));
	TestTrue(TEXT("Unten links"), FMath::IsNearlyEqual(L.Origin.X, 16.0) && FMath::IsNearlyEqual(L.Origin.Y + L.Size.Y, 1080.0 - 16.0));
	const FVector2D North = L.WorldToScreen(FVector(60000.0, 0.0, 0.0));
	const FVector2D East = L.WorldToScreen(FVector(0.0, 30000.0, 0.0));
	TestTrue(TEXT("+X oben"), FMath::IsNearlyEqual(North.Y, L.Origin.Y, 0.01));
	TestTrue(TEXT("+Y rechts"), FMath::IsNearlyEqual(East.X, L.Origin.X + L.Size.X, 0.01));
	const FVector Point(12345.0, -6789.0, 0.0);
	const FVector Back = L.ScreenToWorld(L.WorldToScreen(Point));
	TestTrue(FString::Printf(TEXT("Hin und zurueck (%.0f, %.0f)"), Back.X, Back.Y), FVector::Dist2D(Back, Point) < 1.0);
	TestTrue(TEXT("Klick in der Karte"), L.Contains(L.WorldToScreen(Point)) && !L.Contains(FVector2D(500.0, 500.0)));
	TestTrue(TEXT("Ausserhalb wird begrenzt"), FMath::IsNearlyEqual(L.ScreenToWorld(FVector2D(-100.0, -100.0)).X, 60000.0, 1.0));
	TestTrue(TEXT("100 m = 25 px"), FMath::IsNearlyEqual(L.WorldToPixels(10000.f), 25.f, 0.01f));
	TestFalse(TEXT("Ohne Welt ungueltig"), MakeLayout(FBox2D(ForceInit), FVector2D(1920.0, 1080.0), 300.f, 16.f).IsValid());
	return true;
}

#endif
