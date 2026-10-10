#include "Misc/AutomationTest.h"
#include "MilRtsCameraMath.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCameraMathTest, "MilSim.Game.Camera.Math",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCameraMathTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Camera;

	// Schwenkgeschwindigkeit
	TestEqual(TEXT("Speed bei Min-Zoom"), PanSpeedForArmLength(1000.f, 1000.f, 3000.f, 100.f, 500.f), 100.f);
	TestEqual(TEXT("Speed bei Max-Zoom"), PanSpeedForArmLength(3000.f, 1000.f, 3000.f, 100.f, 500.f), 500.f);
	TestEqual(TEXT("Speed geklemmt"), PanSpeedForArmLength(9000.f, 1000.f, 3000.f, 100.f, 500.f), 500.f);
	TestEqual(TEXT("Speed Mitte"), PanSpeedForArmLength(2000.f, 1000.f, 3000.f, 100.f, 500.f), 300.f);

	// Zoom
	TestTrue(TEXT("Rad hoch zoomt hinein"), ZoomTarget(5000.f, 1.f, 0.1f, 1000.f, 10000.f) < 5000.f);
	TestTrue(TEXT("Rad runter zoomt heraus"), ZoomTarget(5000.f, -1.f, 0.1f, 1000.f, 10000.f) > 5000.f);
	TestEqual(TEXT("Min-Grenze"), ZoomTarget(1100.f, 10.f, 0.5f, 1000.f, 10000.f), 1000.f);
	TestEqual(TEXT("Max-Grenze"), ZoomTarget(9000.f, -10.f, 0.5f, 1000.f, 10000.f), 10000.f);
	TestTrue(TEXT("Hinein und heraus symmetrisch"),
		FMath::IsNearlyEqual(ZoomTarget(ZoomTarget(5000.f, 2.f, 0.15f, 100.f, 1e6f), -2.f, 0.15f, 100.f, 1e6f), 5000.f, 0.1f));

	// Schwenkrichtung relativ zur Kamera
	TestTrue(TEXT("Vorwaerts bei Yaw 0 = +X"), PanDelta(FVector2D(0, 1), 0.f, 100.f, 1.f).Equals(FVector(100, 0, 0), 0.01f));
	TestTrue(TEXT("Rechts bei Yaw 0 = +Y"), PanDelta(FVector2D(1, 0), 0.f, 100.f, 1.f).Equals(FVector(0, 100, 0), 0.01f));
	TestTrue(TEXT("Vorwaerts bei Yaw 90 = +Y"), PanDelta(FVector2D(0, 1), 90.f, 100.f, 1.f).Equals(FVector(0, 100, 0), 0.01f));
	TestTrue(TEXT("Diagonale normalisiert"), FMath::IsNearlyEqual(PanDelta(FVector2D(1, 1), 0.f, 100.f, 1.f).Size(), 100.0, 0.01));

	// Kartenrand
	const FVector2D Viewport(1000, 800);
	TestEqual(TEXT("Mitte: kein Scrollen"), EdgeScrollInput(FVector2D(500, 400), Viewport, 10.f), FVector2D::ZeroVector);
	TestEqual(TEXT("Oben links"), EdgeScrollInput(FVector2D(0, 0), Viewport, 10.f), FVector2D(-1, 1));
	TestEqual(TEXT("Unten rechts"), EdgeScrollInput(FVector2D(999, 799), Viewport, 10.f), FVector2D(1, -1));
	TestEqual(TEXT("Ungueltiger Viewport"), EdgeScrollInput(FVector2D(0, 0), FVector2D::ZeroVector, 10.f), FVector2D::ZeroVector);

	// Grenzen
	const FBox2D Bounds(FVector2D(-100, -100), FVector2D(100, 100));
	TestTrue(TEXT("Geklemmt"), ClampToBounds(FVector(500, -500, 7), Bounds).Equals(FVector(100, -100, 7)));
	TestTrue(TEXT("Ungueltige Grenzen = frei"), ClampToBounds(FVector(500, 0, 0), FBox2D()).Equals(FVector(500, 0, 0)));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
