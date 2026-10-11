#include "Misc/AutomationTest.h"
#include "MilSimProfiler.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSampleSeriesTest, "MilSim.Core.Profiling.SampleSeries",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSampleSeriesTest::RunTest(const FString& Parameters)
{
	FMilSampleSeries Series(100);
	TestEqual(TEXT("Leer: Mittel 0"), Series.Mean(), 0.0);
	TestEqual(TEXT("Leer: p99 0"), Series.Percentile(99.0), 0.0);

	for (int32 i = 1; i <= 100; ++i)
	{
		Series.Add(static_cast<double>(i));
	}
	TestEqual(TEXT("100 Werte"), Series.Num(), 100);
	TestEqual(TEXT("Mittel 50,5"), Series.Mean(), 50.5);
	TestEqual(TEXT("Max 100"), Series.Max(), 100.0);
	TestEqual(TEXT("p50 = 50"), Series.Percentile(50.0), 50.0);
	TestEqual(TEXT("p95 = 95"), Series.Percentile(95.0), 95.0);
	TestEqual(TEXT("p99 = 99"), Series.Percentile(99.0), 99.0);
	TestEqual(TEXT("p100 = Max"), Series.Percentile(100.0), 100.0);
	TestEqual(TEXT("Letzter Wert"), Series.Last(), 100.0);

	// Ringpuffer: aelteste Werte werden ersetzt
	for (int32 i = 0; i < 50; ++i)
	{
		Series.Add(1000.0);
	}
	TestEqual(TEXT("Kapazitaet bleibt"), Series.Num(), 100);
	TestEqual(TEXT("Mittel nach Ueberschreiben: (51..100 + 50 x 1000) / 100"), Series.Mean(), (3775.0 + 50000.0) / 100.0);
	TestEqual(TEXT("Letzter Wert nach Ueberschreiben"), Series.Last(), 1000.0);
	TestEqual(TEXT("p50 = 100 (Haelfte alte Werte)"), Series.Percentile(50.0), 100.0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSimProfilerTest, "MilSim.Core.Profiling.Profiler",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSimProfilerTest::RunTest(const FString& Parameters)
{
	FMilSimProfiler Profiler(16);

	// Ausserhalb eines Schritts zaehlen Schritt-Abschnitte und Zaehler nicht
	Profiler.AddMilliseconds(EMilSimSegment::Commands, 5.0);
	Profiler.AddCount(EMilSimCounter::PathQueries, 3);
	TestEqual(TEXT("Keine Probe ohne Schritt"), Profiler.GetSeries(EMilSimSegment::Commands).Num(), 0);

	// Ein Schritt: Summen je Abschnitt, Zaehler aufsummiert bzw. gesetzt
	Profiler.BeginStep();
	Profiler.AddMilliseconds(EMilSimSegment::Commands, 1.5);
	Profiler.AddMilliseconds(EMilSimSegment::Commands, 0.5);
	Profiler.AddCount(EMilSimCounter::PathQueries, 2);
	Profiler.AddCount(EMilSimCounter::PathQueries);
	Profiler.SetCount(EMilSimCounter::ActiveUnits, 42);
	Profiler.EndStep();

	TestEqual(TEXT("Ein Schritt"), Profiler.GetStepCount(), int64(1));
	TestEqual(TEXT("Befehle 2 ms"), Profiler.GetSeries(EMilSimSegment::Commands).Last(), 2.0);
	TestEqual(TEXT("Nicht gemessener Abschnitt: Probe 0"), Profiler.GetSeries(EMilSimSegment::AI).Last(), 0.0);
	TestEqual(TEXT("Abschnitt hat eine Probe je Schritt"), Profiler.GetSeries(EMilSimSegment::AI).Num(), 1);
	TestEqual(TEXT("Pfadabfragen 3"), Profiler.GetCounterSeries(EMilSimCounter::PathQueries).Last(), 3.0);
	TestEqual(TEXT("Aktive Einheiten 42"), Profiler.GetCounterSeries(EMilSimCounter::ActiveUnits).Last(), 42.0);

	// Naechster Schritt beginnt bei 0
	Profiler.BeginStep();
	Profiler.EndStep();
	TestEqual(TEXT("Neuer Schritt: Befehle 0"), Profiler.GetSeries(EMilSimSegment::Commands).Last(), 0.0);
	TestEqual(TEXT("Mittel Befehle 1 ms"), Profiler.GetSeries(EMilSimSegment::Commands).Mean(), 1.0);

	// Frame-Abschnitte: je Aufruf eine Probe, unabhaengig vom Schritt
	Profiler.RecordFrameSample(EMilSimSegment::Frame, 16.0);
	Profiler.AddMilliseconds(EMilSimSegment::Representation, 0.7);
	TestEqual(TEXT("Frame-Probe"), Profiler.GetSeries(EMilSimSegment::Frame).Num(), 1);
	TestEqual(TEXT("Darstellung als Frame-Probe"), Profiler.GetSeries(EMilSimSegment::Representation).Last(), 0.7);
	TestEqual(TEXT("Frame-Abschnitte erzeugen keine Schritte"), Profiler.GetStepCount(), int64(2));

	// Zeitmessung per Scope (Profiler darf nullptr sein)
	{
		FMilSimProfiler::FScope NoProfiler(nullptr, EMilSimSegment::Step);
	}
	Profiler.BeginStep();
	{
		FMilSimProfiler::FScope Scope(&Profiler, EMilSimSegment::Step);
		FPlatformProcess::Sleep(0.002f);
	}
	Profiler.EndStep();
	TestTrue(TEXT("Scope misst die Zeit (>= 1 ms)"), Profiler.GetSeries(EMilSimSegment::Step).Last() >= 1.0);

	Profiler.Reset();
	TestEqual(TEXT("Reset leert"), Profiler.GetSeries(EMilSimSegment::Step).Num(), 0);
	TestEqual(TEXT("Reset Schrittzaehler"), Profiler.GetStepCount(), int64(0));

	for (int32 i = 0; i < static_cast<int32>(EMilSimSegment::Count); ++i)
	{
		TestNotEqual(TEXT("Abschnitt hat Namen"), FString(FMilSimProfiler::GetSegmentName(static_cast<EMilSimSegment>(i))), FString(TEXT("?")));
	}
	for (int32 i = 0; i < static_cast<int32>(EMilSimCounter::Count); ++i)
	{
		TestNotEqual(TEXT("Zaehler hat Namen"), FString(FMilSimProfiler::GetCounterName(static_cast<EMilSimCounter>(i))), FString(TEXT("?")));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
