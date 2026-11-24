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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSpatialGridGroupsTest, "MilSim.Core.Simulation.SpatialGridGroupsAndSegments",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSpatialGridGroupsTest::RunTest(const FString& Parameters)
{
	// 2 000 Punkte auf 600 x 600 m, zwei Gruppen; Abgleich mit Brute-Force
	FRandomStream Random(1234);
	TArray<FVector> Positions;
	TArray<uint8> Groups;
	for (int32 i = 0; i < 2000; ++i)
	{
		Positions.Add(FVector(Random.FRandRange(-30000.f, 30000.f), Random.FRandRange(-30000.f, 30000.f), 0.f));
		Groups.Add(static_cast<uint8>(i % 3 == 0 ? 1 : 0));
	}
	FMilSpatialGrid Grid(2000.f);
	Grid.SetCoarseCellSize(10000.f);
	Grid.Rebuild(Positions, Groups);

	int32 GroupMismatches = 0;
	int32 SegmentMismatches = 0;
	TArray<int32> Result;
	for (int32 q = 0; q < 50; ++q)
	{
		const FVector Center(Random.FRandRange(-30000.f, 30000.f), Random.FRandRange(-30000.f, 30000.f), 0.f);
		const float Radius = Random.FRandRange(1000.f, 30000.f);
		const int32 Exclude = q % 2;
		Grid.QueryRadiusInGroups(Center, Radius, Exclude, Result);
		TArray<int32> Expected;
		for (int32 i = 0; i < Positions.Num(); ++i)
		{
			if (Groups[i] != Exclude && FVector::DistSquared2D(Positions[i], Center) <= FMath::Square(static_cast<double>(Radius)))
			{
				Expected.Add(i);
			}
		}
		GroupMismatches += Result == Expected ? 0 : 1;

		const FVector A(Random.FRandRange(-30000.f, 30000.f), Random.FRandRange(-30000.f, 30000.f), 0.f);
		const FVector B(Random.FRandRange(-30000.f, 30000.f), Random.FRandRange(-30000.f, 30000.f), 0.f);
		const float Margin = Random.FRandRange(50.f, 3000.f);
		Grid.QuerySegment(A, B, Margin, Result);
		Expected.Reset();
		for (int32 i = 0; i < Positions.Num(); ++i)
		{
			if (FMath::PointDistToSegment(FVector(Positions[i].X, Positions[i].Y, 0.f), FVector(A.X, A.Y, 0.f), FVector(B.X, B.Y, 0.f)) <= Margin)
			{
				Expected.Add(i);
			}
		}
		SegmentMismatches += Result == Expected ? 0 : 1;
	}
	TestEqual(TEXT("Gruppenabfrage = Brute-Force (50 Abfragen)"), GroupMismatches, 0);
	TestEqual(TEXT("Segmentabfrage = Brute-Force (50 Abfragen)"), SegmentMismatches, 0);

	// Ohne Gruppen: alle Indizes in Gruppe 0
	FMilSpatialGrid Plain(2000.f);
	Plain.Rebuild(Positions);
	Plain.QueryRadiusInGroups(FVector::ZeroVector, 5000.f, 1, Result);
	TArray<int32> Expected;
	Plain.QueryRadius(FVector::ZeroVector, 5000.f, Expected);
	TestEqual(TEXT("Ohne Gruppen: gleiche Treffer wie QueryRadius"), Result, Expected);
	Plain.QueryRadiusInGroups(FVector::ZeroVector, 5000.f, 0, Result);
	TestEqual(TEXT("Ohne Gruppen, Gruppe 0 ausgeschlossen: leer"), Result.Num(), 0);
	return true;
}

// Spieltempo: Zeitskalierung des Takts und Stufenwechsel (0 / 0,5 / 1 / 2 / 6)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSimClockTimeScaleTest, "MilSim.Core.Simulation.TimeScale",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSimClockTimeScaleTest::RunTest(const FString& Parameters)
{
	FMilFixedStepClock Clock(20.f);
	const float Frame = 1.f / 64.f; // binaer exakt
	auto StepsFor = [&](float Scale, int32 Frames)
	{
		Clock.SetTimeScale(Scale);
		int32 Steps = 0;
		for (int32 i = 0; i < Frames; ++i) { Steps += Clock.Advance(Frame, 100); }
		return Steps;
	};
	TestTrue(TEXT("x1: 64 Frames = 1 s = 20 Schritte (+-1, 0,05 s nicht binaer exakt)"), FMath::Abs(StepsFor(1.f, 64) - 20) <= 1);
	TestEqual(TEXT("Pause: keine Schritte"), StepsFor(0.f, 64), 0);
	TestTrue(TEXT("x2: 40 Schritte (+-1, 0,05 s nicht binaer exakt)"), FMath::Abs(StepsFor(2.f, 64) - 40) <= 1);
	TestTrue(TEXT("x6: 120 Schritte (+-1, 0,05 s nicht binaer exakt)"), FMath::Abs(StepsFor(6.f, 64) - 120) <= 1);
	TestTrue(TEXT("x0,5: 10 Schritte (+-1, 0,05 s nicht binaer exakt)"), FMath::Abs(StepsFor(0.5f, 64) - 10) <= 1);
	TestTrue(TEXT("Schrittweite unveraendert"), FMath::IsNearlyEqual(Clock.GetStepSeconds(), 0.05f));
	Clock.SetTimeScale(-1.f);
	TestEqual(TEXT("Negativ -> 0"), Clock.GetTimeScale(), 0.f);
	Clock.SetTimeScale(100.f);
	TestEqual(TEXT("Grenze 16"), Clock.GetTimeScale(), 16.f);

	const TArray<float> Presets = { 0.f, 0.5f, 1.f, 2.f, 6.f };
	using MilSim::Clock::StepTimeScale;
	TestEqual(TEXT("1 -> schneller 2"), StepTimeScale(Presets, 1.f, 1), 2.f);
	TestEqual(TEXT("2 -> schneller 6"), StepTimeScale(Presets, 2.f, 1), 6.f);
	TestEqual(TEXT("6 bleibt 6"), StepTimeScale(Presets, 6.f, 1), 6.f);
	TestEqual(TEXT("1 -> langsamer 0,5"), StepTimeScale(Presets, 1.f, -1), 0.5f);
	TestEqual(TEXT("0,5 -> langsamer Pause"), StepTimeScale(Presets, 0.5f, -1), 0.f);
	TestEqual(TEXT("Pause bleibt Pause"), StepTimeScale(Presets, 0.f, -1), 0.f);
	TestEqual(TEXT("Zwischenwert 3 -> schneller 6"), StepTimeScale(Presets, 3.f, 1), 6.f);
	TestEqual(TEXT("Zwischenwert 3 -> langsamer 2"), StepTimeScale(Presets, 3.f, -1), 2.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSpatialGridBruteForceTest, "MilSim.Core.Simulation.SpatialGridBruteForce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// Grundlast (2026-11-24): dichte Zelltabelle und Hash-Rueckfall liefern dasselbe wie eine Suche ueber alle Punkte
bool FMilSpatialGridBruteForceTest::RunTest(const FString& Parameters)
{
	for (const float Spread : { 300000.f, 50000000.f })	// 3 km (dicht) und 500 km (Hash-Rueckfall)
	{
		FRandomStream Random(17);
		TArray<FVector> Positions;
		TArray<uint8> Groups;
		for (int32 i = 0; i < 3000; ++i)
		{
			// Haelfte gehaeuft, Rest verstreut; auch negative Koordinaten
			const float R = i % 2 ? Spread : 20000.f;
			Positions.Add(FVector(Random.FRandRange(-R, R), Random.FRandRange(-R, R), 0.f));
			Groups.Add(static_cast<uint8>(i % 3));
		}
		FMilSpatialGrid Grid(2000.f);
		Grid.SetCoarseCellSize(10000.f);
		// Zweimal aufbauen (zweiter Aufbau mit Nachsortieren und Wiederverwendung der Tabelle)
		Grid.Rebuild(Positions, Groups);
		for (FVector& P : Positions)
		{
			P += FVector(Random.FRandRange(-500.f, 500.f), Random.FRandRange(-500.f, 500.f), 0.f);
		}
		Grid.Rebuild(Positions, Groups);
		int32 Mismatches = 0;
		TArray<int32> Got, Want;
		for (int32 q = 0; q < 200; ++q)
		{
			const FVector C = Positions[Random.RandRange(0, Positions.Num() - 1)] + FVector(Random.FRandRange(-3000.f, 3000.f), Random.FRandRange(-3000.f, 3000.f), 0.f);
			const float Radius = Random.FRandRange(0.f, 30000.f);
			Grid.QueryRadius(C, Radius, Got);
			Want.Reset();
			for (int32 i = 0; i < Positions.Num(); ++i)
			{
				if (FVector::DistSquared2D(Positions[i], C) <= FMath::Square(static_cast<double>(Radius))) { Want.Add(i); }
			}
			Mismatches += Got == Want ? 0 : 1;
			const int32 Exclude = q % 3;
			Grid.QueryRadiusInGroups(C, Radius, Exclude, Got);
			Want.Reset();
			for (int32 i = 0; i < Positions.Num(); ++i)
			{
				if (Groups[i] != Exclude && FVector::DistSquared2D(Positions[i], C) <= FMath::Square(static_cast<double>(Radius))) { Want.Add(i); }
			}
			Mismatches += Got == Want ? 0 : 1;
			const FVector B = C + FVector(Random.FRandRange(-40000.f, 40000.f), Random.FRandRange(-40000.f, 40000.f), 0.f);
			const float Margin = Random.FRandRange(0.f, 3000.f);
			Grid.QuerySegment(C, B, Margin, Got);
			Want.Reset();
			const FVector2D A2(C), B2(B), D = B2 - A2;
			const double Length = D.Size();
			for (int32 i = 0; i < Positions.Num(); ++i)
			{
				const FVector2D Q(Positions[i]);
				const double T = Length > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(Q - A2, D) / (Length * Length), 0.0, 1.0) : 0.0;
				if (FVector2D::DistSquared(Q, A2 + D * T) <= FMath::Square(static_cast<double>(Margin))) { Want.Add(i); }
			}
			Mismatches += Got == Want ? 0 : 1;
		}
		TestEqual(FString::Printf(TEXT("Abfragen wie Brute Force (Streuung %.0f m)"), Spread / 100.f), Mismatches, 0);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
