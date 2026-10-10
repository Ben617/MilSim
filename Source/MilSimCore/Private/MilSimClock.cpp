#include "MilSimClock.h"

void FMilFixedStepClock::SetRate(float StepsPerSecond)
{
	StepSeconds = 1.f / FMath::Clamp(StepsPerSecond, 1.f, 240.f);
}

int32 FMilFixedStepClock::Advance(float DeltaSeconds, int32 MaxSteps)
{
	Accumulator += FMath::Max(0.f, DeltaSeconds);
	int32 Steps = 0;
	while (Accumulator >= StepSeconds && Steps < MaxSteps)
	{
		Accumulator -= StepSeconds;
		++Steps;
	}
	if (Steps >= MaxSteps && Accumulator >= StepSeconds)
	{
		Accumulator = FMath::Fmod(Accumulator, static_cast<double>(StepSeconds));
	}
	StepCount += Steps;
	return Steps;
}
