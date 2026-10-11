#include "MilMorale.h"

namespace MilSim::Morale
{
	void ApplyNearMiss(FMilUnitMorale& Morale, const FMilMoraleParams& Params, float Distance)
	{
		if (Params.NearMissRadius <= 0.f || Distance > Params.NearMissRadius)
		{
			return;
		}
		const float Scale = 1.f - FMath::Clamp(Distance / Params.NearMissRadius, 0.f, 1.f);
		Morale.Suppression = FMath::Min(1.f, Morale.Suppression + Params.NearMissSuppression * Scale);
		Morale.TimeSinceSuppressed = 0.f;
	}

	void ApplyMoraleLoss(FMilUnitMorale& Morale, float Amount)
	{
		Morale.Morale = FMath::Clamp(Morale.Morale - Amount, 0.f, 1.f);
	}

	FTickResult Tick(FMilUnitMorale& Morale, const FMilMoraleParams& Params, float DeltaSeconds)
	{
		FTickResult Result;
		Morale.TimeSinceSuppressed += DeltaSeconds;
		if (Morale.TimeSinceSuppressed >= Params.SuppressionDecayDelay)
		{
			Morale.Suppression = FMath::Max(0.f, Morale.Suppression - Params.SuppressionDecayPerSecond * DeltaSeconds);
		}
		if (Morale.Suppression < Params.RecoverBelowSuppression)
		{
			Morale.Morale = FMath::Min(1.f, Morale.Morale + Params.MoraleRecoveryPerSecond * DeltaSeconds);
		}

		if (!Morale.bSuppressedProne && Morale.Suppression >= Params.ProneSuppression)
		{
			Morale.bSuppressedProne = true;
			Result.bGoProne = true;
		}
		else if (Morale.bSuppressedProne && Morale.Suppression < Params.StandUpSuppression && !Morale.bBroken)
		{
			Morale.bSuppressedProne = false;
			Result.bStandUp = true;
		}

		if (!Morale.bBroken && Morale.Morale < Params.BrokenMorale)
		{
			Morale.bBroken = true;
			Result.bBroke = true;
		}
		else if (Morale.bBroken && Morale.Morale >= Params.RallyMorale)
		{
			Morale.bBroken = false;
			Result.bRallied = true;
		}
		return Result;
	}

	float DispersionMultiplier(const FMilUnitMorale& Morale, const FMilMoraleParams& Params)
	{
		return 1.f + FMath::Clamp(Morale.Suppression, 0.f, 1.f) * Params.SuppressionDispersionFactor;
	}

	float SpeedMultiplier(const FMilUnitMorale& Morale, const FMilMoraleParams& Params)
	{
		return FMath::Clamp(1.f - FMath::Clamp(Morale.Suppression, 0.f, 1.f) * Params.SuppressionSpeedFactor, 0.f, 1.f);
	}

	float Readiness(float StrengthFraction, float AmmoFraction, float AverageMorale)
	{
		return FMath::Clamp(StrengthFraction, 0.f, 1.f) * (0.5f + 0.5f * FMath::Clamp(AmmoFraction, 0.f, 1.f)) * FMath::Clamp(AverageMorale, 0.f, 1.f);
	}
}
