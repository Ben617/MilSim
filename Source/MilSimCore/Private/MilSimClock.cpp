#include "MilSimClock.h"

void FMilFixedStepClock::SetRate(float StepsPerSecond)
{
	StepSeconds = 1.f / FMath::Clamp(StepsPerSecond, 1.f, 240.f);
}

int32 FMilFixedStepClock::Advance(float DeltaSeconds, int32 MaxSteps)
{
	Accumulator += FMath::Max(0.f, DeltaSeconds) * TimeScale;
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

namespace MilSim::Clock
{
	float StepTimeScale(TConstArrayView<float> Presets, float Current, int32 Direction)
	{
		if (Presets.IsEmpty() || Direction == 0)
		{
			return Current;
		}
		if (Direction > 0)
		{
			for (const float Preset : Presets)
			{
				if (Preset > Current + KINDA_SMALL_NUMBER)
				{
					return Preset;
				}
			}
			return Presets.Last();
		}
		for (int32 i = Presets.Num() - 1; i >= 0; --i)
		{
			if (Presets[i] < Current - KINDA_SMALL_NUMBER)
			{
				return Presets[i];
			}
		}
		return Presets[0];
	}
}
