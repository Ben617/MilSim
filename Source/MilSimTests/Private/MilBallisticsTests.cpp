#include "Misc/AutomationTest.h"
#include "MilBallistics.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCylinderTest, "MilSim.Core.Ballistics.CylinderHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCylinderTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Ballistics;
	const FVector Base(1000, 0, 0);

	TestTrue(TEXT("Waagerecht durch die Mitte"), FMath::IsNearlyEqual(IntersectVerticalCylinder(FVector(0, 0, 100), FVector(1, 0, 0), 5000, Base, 40, 180), 960.f, 0.01f));
	TestEqual(TEXT("Seitlich vorbei"), IntersectVerticalCylinder(FVector(0, 100, 100), FVector(1, 0, 0), 5000, Base, 40, 180), -1.f);
	TestEqual(TEXT("Ueber den Kopf"), IntersectVerticalCylinder(FVector(0, 0, 200), FVector(1, 0, 0), 5000, Base, 40, 180), -1.f);
	TestEqual(TEXT("Liegend (45 cm) ueberschossen"), IntersectVerticalCylinder(FVector(0, 0, 100), FVector(1, 0, 0), 5000, Base, 40, 45), -1.f);
	TestEqual(TEXT("Zu kurz"), IntersectVerticalCylinder(FVector(0, 0, 100), FVector(1, 0, 0), 900, Base, 40, 180), -1.f);
	TestEqual(TEXT("Hinter dem Ursprung"), IntersectVerticalCylinder(FVector(2000, 0, 100), FVector(1, 0, 0), 5000, Base, 40, 180), -1.f);

	// Schraeg von oben auf die Oberseite
	const FVector Dir = FVector(1, 0, -1).GetSafeNormal();
	const float T = IntersectVerticalCylinder(FVector(0, 0, 1180), Dir, 5000, Base, 40, 180);
	TestTrue(TEXT("Schraeg von oben getroffen"), T > 0.f);
	const FVector P = FVector(0, 0, 1180) + Dir * T;
	TestTrue(TEXT("Eintritt auf Zylinderoberflaeche/-deckel"), FVector::Dist2D(P, Base) <= 40.5f && P.Z <= 180.5f);

	// Erste Einheit entlang des Strahls
	const TArray<FVector> Bases = { FVector(0, 0, 0), FVector(2000, 0, 0), FVector(1000, 0, 0), FVector(1000, 500, 0) };
	const TArray<float> Radii = { 40, 40, 40, 40 };
	const TArray<float> Heights = { 180, 180, 180, 180 };
	const FUnitHit Hit = FindFirstUnitHit(FVector(0, 0, 100), FVector(1, 0, 0), 10000, { 0, 1, 2, 3 }, Bases, Radii, Heights, 0);
	TestEqual(TEXT("Naechste Einheit im Weg (nicht der Schuetze)"), Hit.Index, 2);
	const FUnitHit Blocked = FindFirstUnitHit(FVector(0, 0, 100), FVector(1, 0, 0), 900, { 1, 2 }, Bases, Radii, Heights, 0);
	TestFalse(TEXT("Verdeckung vor der Einheit"), Blocked.IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilDispersionTest, "MilSim.Core.Ballistics.Dispersion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilDispersionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Ballistics;
	FRandomStream A(1234), B(1234);
	const FVector Forward(1, 0, 0);
	float MaxAngle = 0.f;
	bool bIdentical = true;
	for (int32 i = 0; i < 1000; ++i)
	{
		const FVector DA = DisperseDirection(Forward, 2.f, A);
		const FVector DB = DisperseDirection(Forward, 2.f, B);
		bIdentical &= DA.Equals(DB, 0.f);
		MaxAngle = FMath::Max(MaxAngle, FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(DA, Forward), -1.0, 1.0))));
	}
	TestTrue(FString::Printf(TEXT("Alle Richtungen im Kegel (max. %.3f Grad)"), MaxAngle), MaxAngle <= 2.001f);
	TestTrue(TEXT("Streuung tatsaechlich vorhanden"), MaxAngle > 1.f);
	TestTrue(TEXT("Gleicher Startwert -> identische Folge (reproduzierbar)"), bIdentical);
	FRandomStream C(1);
	TestTrue(TEXT("Ohne Streuung exakt"), DisperseDirection(FVector(0, 5, 0), 0.f, C).Equals(FVector(0, 1, 0)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTargetSelectionTest, "MilSim.Core.Ballistics.TargetSelection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilTargetSelectionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Ballistics;
	const TArray<FTargetCandidate> Visible = { { FMilUnitId(5), 400.f }, { FMilUnitId(7), 100.f }, { FMilUnitId(3), 100.f } };
	TestEqual(TEXT("Naechstes Ziel, Gleichstand -> kleinere ID"), SelectTarget(Visible, {}, {}, {}), FMilUnitId(3));
	TestEqual(TEXT("Bisheriges Ziel bleibt"), SelectTarget(Visible, {}, {}, FMilUnitId(5)), FMilUnitId(5));
	TestEqual(TEXT("Gemeinsames Ziel vor bisherigem"), SelectTarget(Visible, {}, FMilUnitId(7), FMilUnitId(5)), FMilUnitId(7));
	TestEqual(TEXT("Befohlenes Ziel vor allem"), SelectTarget(Visible, FMilUnitId(5), FMilUnitId(7), FMilUnitId(3)), FMilUnitId(5));
	TestEqual(TEXT("Unsichtbares befohlenes Ziel -> naechstes"), SelectTarget(Visible, FMilUnitId(99), {}, {}), FMilUnitId(3));
	TestFalse(TEXT("Keine Sicht -> kein Ziel"), SelectTarget({}, FMilUnitId(5), {}, {}).IsValid());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
