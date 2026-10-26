#include "MilFatigue.h"

namespace MilSim::Fatigue
{
	float Delta(const FMilFatigueParams& Params, float SpeedFraction, float SlopeDegrees, float PostureFactor, float StepSeconds)
	{
		const float Speed = FMath::Clamp(SpeedFraction, 0.f, 1.5f);
		if (Speed <= 0.01f)
		{
			// Steht: erholt sich. Auch liegend oder kniend - wer sich nicht bewegt, kommt zu Atem.
			return -Params.RecoveryPerSecond * StepSeconds;
		}
		// Zwischen Gehen und Laufen linear; die Steigung kommt oben drauf, aber nur bergauf.
		const float Base = FMath::Lerp(Params.PerSecondWalking, Params.PerSecondRunning, Speed);
		const float Slope = FMath::Max(SlopeDegrees, 0.f) * Params.PerDegreeSlope;
		return (Base + Slope) * FMath::Max(PostureFactor, 1.f) * StepSeconds;
	}

	float SpeedFactor(const FMilUnitFatigue& Fatigue, const FMilFatigueParams& Params)
	{
		return 1.f - FMath::Clamp(Fatigue.Value, 0.f, 1.f) * Params.MaxSpeedPenalty;
	}

	float DispersionFactor(const FMilUnitFatigue& Fatigue, const FMilFatigueParams& Params)
	{
		return 1.f + FMath::Clamp(Fatigue.Value, 0.f, 1.f) * Params.MaxDispersionPenalty;
	}
}
