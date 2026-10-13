#include "MilSimProfiler.h"
#include "HAL/PlatformTime.h"

void FMilSampleSeries::SetCapacity(int32 InCapacity)
{
	Capacity = FMath::Max(1, InCapacity);
	Reset();
}

void FMilSampleSeries::Add(double Value)
{
	if (Samples.Num() < Capacity)
	{
		Samples.Add(Value);
		Next = Samples.Num() % Capacity;
		return;
	}
	Samples[Next] = Value;
	Next = (Next + 1) % Capacity;
}

void FMilSampleSeries::Reset()
{
	Samples.Reset();
	Samples.Reserve(Capacity);
	Next = 0;
}

double FMilSampleSeries::Mean() const
{
	if (Samples.IsEmpty())
	{
		return 0.0;
	}
	double Sum = 0.0;
	for (const double Value : Samples)
	{
		Sum += Value;
	}
	return Sum / Samples.Num();
}

double FMilSampleSeries::Max() const
{
	double Result = 0.0;
	for (int32 i = 0; i < Samples.Num(); ++i)
	{
		Result = i == 0 ? Samples[i] : FMath::Max(Result, Samples[i]);
	}
	return Result;
}

double FMilSampleSeries::Percentile(double P) const
{
	if (Samples.IsEmpty())
	{
		return 0.0;
	}
	TArray<double> Sorted = Samples;
	Sorted.Sort();
	// Naechster Rang: kleinster Wert, unter dem mindestens P % der Proben liegen
	const int32 Rank = FMath::CeilToInt(FMath::Clamp(P, 0.0, 100.0) / 100.0 * Sorted.Num());
	return Sorted[FMath::Clamp(Rank - 1, 0, Sorted.Num() - 1)];
}

FMilSimProfiler::FMilSimProfiler(int32 Capacity)
{
	SetCapacity(Capacity);
}

void FMilSimProfiler::SetCapacity(int32 Capacity)
{
	for (FMilSampleSeries& S : Series) { S.SetCapacity(Capacity); }
	for (FMilSampleSeries& S : CounterSeries) { S.SetCapacity(Capacity); }
	Reset();
}

void FMilSimProfiler::Reset()
{
	for (FMilSampleSeries& S : Series) { S.Reset(); }
	for (FMilSampleSeries& S : CounterSeries) { S.Reset(); }
	FMemory::Memzero(StepAccum, sizeof(StepAccum));
	FMemory::Memzero(CounterAccum, sizeof(CounterAccum));
	StepCount = 0;
	bInStep = false;
}

void FMilSimProfiler::BeginStep()
{
	FMemory::Memzero(StepAccum, sizeof(StepAccum));
	FMemory::Memzero(CounterAccum, sizeof(CounterAccum));
	bInStep = true;
}

void FMilSimProfiler::EndStep()
{
	if (!bInStep)
	{
		return;
	}
	for (int32 i = 0; i < static_cast<int32>(EMilSimSegment::Frame); ++i)
	{
		Series[i].Add(StepAccum[i]);
	}
	for (int32 i = 0; i < static_cast<int32>(EMilSimCounter::Count); ++i)
	{
		CounterSeries[i].Add(static_cast<double>(CounterAccum[i]));
	}
	++StepCount;
	bInStep = false;
}

void FMilSimProfiler::AddMilliseconds(EMilSimSegment Segment, double Milliseconds)
{
	if (IsStepSegment(Segment))
	{
		// Ausserhalb eines Schritts (z. B. Befehle aus der Eingabe) wird nicht gezaehlt
		if (bInStep)
		{
			StepAccum[static_cast<int32>(Segment)] += Milliseconds;
		}
		return;
	}
	RecordFrameSample(Segment, Milliseconds);
}

void FMilSimProfiler::AddCount(EMilSimCounter Counter, int64 Amount)
{
	if (bInStep)
	{
		CounterAccum[static_cast<int32>(Counter)] += Amount;
	}
}

void FMilSimProfiler::SetCount(EMilSimCounter Counter, int64 Value)
{
	if (bInStep)
	{
		CounterAccum[static_cast<int32>(Counter)] = Value;
	}
}

void FMilSimProfiler::RecordFrameSample(EMilSimSegment Segment, double Milliseconds)
{
	if (!IsStepSegment(Segment))
	{
		Series[static_cast<int32>(Segment)].Add(Milliseconds);
	}
}

const TCHAR* FMilSimProfiler::GetSegmentName(EMilSimSegment Segment)
{
	switch (Segment)
	{
	case EMilSimSegment::Step: return TEXT("Step");
	case EMilSimSegment::Commands: return TEXT("Commands");
	case EMilSimSegment::FormationAssign: return TEXT("FormationAssign");
	case EMilSimSegment::SimLOD: return TEXT("SimLOD");
	case EMilSimSegment::Aggregation: return TEXT("Aggregation");
	case EMilSimSegment::Movement: return TEXT("Movement");
	case EMilSimSegment::Follow: return TEXT("Follow");
	case EMilSimSegment::Separation: return TEXT("Separation");
	case EMilSimSegment::Combat: return TEXT("Combat");
	case EMilSimSegment::CombatTargets: return TEXT("CombatTargets");
	case EMilSimSegment::CombatFire: return TEXT("CombatFire");
	case EMilSimSegment::CombatProjectiles: return TEXT("CombatProjectiles");
	case EMilSimSegment::AI: return TEXT("AI");
	case EMilSimSegment::Grid: return TEXT("Grid");
	case EMilSimSegment::Perception: return TEXT("Perception");
	case EMilSimSegment::Morale: return TEXT("Morale");
	case EMilSimSegment::Cover: return TEXT("Cover");
	case EMilSimSegment::Logistics: return TEXT("Logistics");
	case EMilSimSegment::Engineering: return TEXT("Engineering");
	case EMilSimSegment::CombatStations: return TEXT("CombatStations");
	case EMilSimSegment::CombatSecondary: return TEXT("CombatSecondary");
	case EMilSimSegment::FollowTrails: return TEXT("FollowTrails");
	case EMilSimSegment::FollowRouting: return TEXT("FollowRouting");
	case EMilSimSegment::FollowValidate: return TEXT("FollowValidate");
	case EMilSimSegment::Frame: return TEXT("Frame");
	case EMilSimSegment::Representation: return TEXT("Representation");
	case EMilSimSegment::Hud: return TEXT("Hud");
	default: return TEXT("?");
	}
}

const TCHAR* FMilSimProfiler::GetCounterName(EMilSimCounter Counter)
{
	switch (Counter)
	{
	case EMilSimCounter::NavRaycasts: return TEXT("NavRaycasts");
	case EMilSimCounter::NavProjections: return TEXT("NavProjections");
	case EMilSimCounter::PathQueries: return TEXT("PathQueries");
	case EMilSimCounter::LineOfSightTraces: return TEXT("LineOfSightTraces");
	case EMilSimCounter::ShotTraces: return TEXT("ShotTraces");
	case EMilSimCounter::TargetSearches: return TEXT("TargetSearches");
	case EMilSimCounter::TargetSearchesDeferred: return TEXT("TargetSearchesDeferred");
	case EMilSimCounter::ActiveUnits: return TEXT("ActiveUnits");
	case EMilSimCounter::Projectiles: return TEXT("Projectiles");
	case EMilSimCounter::SimLODHigh: return TEXT("SimLODHigh");
	case EMilSimCounter::SimLODMedium: return TEXT("SimLODMedium");
	case EMilSimCounter::SimLODLow: return TEXT("SimLODLow");
	case EMilSimCounter::AggregatedUnits: return TEXT("AggregatedUnits");
	default: return TEXT("?");
	}
}

FMilSimProfiler::FScope::FScope(FMilSimProfiler* InProfiler, EMilSimSegment InSegment)
	: Profiler(InProfiler), Segment(InSegment), StartCycles(InProfiler ? FPlatformTime::Cycles64() : 0)
{
}

FMilSimProfiler::FScope::~FScope()
{
	if (Profiler)
	{
		Profiler->AddMilliseconds(Segment, FPlatformTime::ToMilliseconds64(FPlatformTime::Cycles64() - StartCycles));
	}
}
