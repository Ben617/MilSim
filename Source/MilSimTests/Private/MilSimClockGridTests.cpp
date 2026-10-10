#include "Misc/AutomationTest.h"
#include "MilSimClock.h"
#include "MilSpatialGrid.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSimClockTest, "MilSim.Core.Simulation.FixedStepClock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSimClockTest::RunTest(const FString& Parameters)
{
	FMilFixedStepClock Clock(20.f);
	TestTrue(TEXT("Schrittweite 0,05 s"), FMath::IsNearlyEqual(Clock.GetStepSeconds(), 0.05f));

	TestEqual(TEXT("Zu wenig Zeit: kein Schritt"), Clock.Advance(0.03f, 5), 0);
	TestEqual(TEXT("Zeit wird gesammelt"), Clock.Advance(0.03f, 5), 1);
	TestTrue(TEXT("Rest 0,01 s -> Alpha 0,2"), FMath::IsNearlyEqual(Clock.GetAlpha(), 0.2f, 0.001f));

	// Unabhaengig von der Framerate: 1 s in kleinen oder grossen Stuecken ergibt gleich viele Schritte
	// (binaer exakte Werte: 16 Hz = 1/16 s, Frames 1/64 s bzw. 1/4 s)
	FMilFixedStepClock A(16.f), B(16.f);
	int32 StepsA = 0, StepsB = 0;
	for (int32 i = 0; i < 64; ++i) { StepsA += A.Advance(1.f / 64.f, 5); }
	for (int32 i = 0; i < 4; ++i) { StepsB += B.Advance(0.25f, 10); }
	TestEqual(TEXT("64 x 1/64 s = 16 Schritte"), StepsA, 16);
	TestEqual(TEXT("4 x 1/4 s = 16 Schritte"), StepsB, 16);
	TestEqual(TEXT("Schrittzaehler"), A.GetStepCount(), int64(16));

	// Lastspitze: Begrenzung, restliche Zeit verfaellt
	FMilFixedStepClock C(20.f);
	TestEqual(TEXT("Begrenzt auf 5 Schritte"), C.Advance(2.f, 5), 5);
	TestTrue(TEXT("Keine aufgestaute Zeit"), C.GetAlpha() < 1.f);
	TestEqual(TEXT("Danach normal weiter"), C.Advance(0.05f, 5), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSpatialGridTest, "MilSim.Core.Simulation.SpatialGrid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSpatialGridTest::RunTest(const FString& Parameters)
{
	FMilSpatialGrid Grid(1000.f);
	const TArray<FVector> Positions = {
		FVector(0, 0, 0),         // 0
		FVector(500, 0, 0),       // 1
		FVector(-999, 0, 0),      // 2 (Nachbarzelle)
		FVector(3000, 3000, 0),   // 3 weit weg
		FVector(0, 700, 5000),    // 4 Hoehe wird ignoriert (2D)
	};
	Grid.Rebuild(Positions);

	TArray<int32> Result;
	Grid.QueryRadius(FVector::ZeroVector, 1000.f, Result);
	TestEqual(TEXT("Vier Treffer im Radius 10 m"), Result.Num(), 4);
	TestEqual(TEXT("Sortiert"), Result, TArray<int32>({ 0, 1, 2, 4 }));

	Grid.QueryRadius(FVector(250, 0, 0), 300.f, Result);
	TestEqual(TEXT("Exakter Abstand, nicht nur Zelle"), Result, TArray<int32>({ 0, 1 }));

	Grid.QueryRadius(FVector(3000, 3000, 0), 10.f, Result);
	TestEqual(TEXT("Ferner Punkt"), Result, TArray<int32>({ 3 }));

	Grid.QueryRadius(FVector(-50000, 0, 0), 100.f, Result);
	TestTrue(TEXT("Leerer Bereich"), Result.IsEmpty());

	// Neuaufbau ersetzt alte Daten
	Grid.Rebuild({ FVector(10000, 0, 0) });
	Grid.QueryRadius(FVector::ZeroVector, 1000.f, Result);
	TestTrue(TEXT("Alte Eintraege entfernt"), Result.IsEmpty());
	TestEqual(TEXT("Nur eine Zelle belegt"), Grid.NumCells(), 1);

	// Abgleich mit Brute-Force bei vielen Punkten
	TArray<FVector> Many;
	FRandomStream Random(42);
	for (int32 i = 0; i < 500; ++i)
	{
		Many.Add(FVector(Random.FRandRange(-20000, 20000), Random.FRandRange(-20000, 20000), 0));
	}
	Grid.Rebuild(Many);
	Grid.QueryRadius(FVector(1234, -567, 0), 4321.f, Result);
	TArray<int32> Expected;
	for (int32 i = 0; i < Many.Num(); ++i)
	{
		if (FVector::Dist2D(Many[i], FVector(1234, -567, 0)) <= 4321.f) { Expected.Add(i); }
	}
	TestEqual(TEXT("Identisch mit Brute-Force"), Result, Expected);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
