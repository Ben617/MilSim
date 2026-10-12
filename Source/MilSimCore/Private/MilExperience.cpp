#include "MilExperience.h"

const FPrimaryAssetType UMilExperienceDefinition::PrimaryAssetType(TEXT("MilExperienceDefinition"));

FPrimaryAssetId UMilExperienceDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::Experience
{
	int32 LevelForPoints(TConstArrayView<FMilExperienceLevel> Levels, float Points)
	{
		int32 Result = Levels.IsEmpty() ? INDEX_NONE : 0;
		for (int32 k = 0; k < Levels.Num(); ++k)
		{
			if (Points >= Levels[k].Threshold - UE_KINDA_SMALL_NUMBER)
			{
				Result = k;
			}
		}
		return Result;
	}

	void SetLevel(FMilUnitExperience& Experience, TConstArrayView<FMilExperienceLevel> Levels, int32 Level)
	{
		if (Levels.IsEmpty())
		{
			Experience = FMilUnitExperience();
			return;
		}
		Experience.Level = FMath::Clamp(Level, 0, Levels.Num() - 1);
		Experience.Points = Levels[Experience.Level].Threshold;
		Experience.Factors = Levels[Experience.Level].Factors;
	}

	bool AddPoints(FMilUnitExperience& Experience, TConstArrayView<FMilExperienceLevel> Levels, float Points)
	{
		if (Levels.IsEmpty() || Points <= 0.f)
		{
			return false;
		}
		Experience.Points += Points;
		const int32 NewLevel = LevelForPoints(Levels, Experience.Points);
		if (NewLevel > Experience.Level)
		{
			Experience.Level = NewLevel;
			Experience.Factors = Levels[NewLevel].Factors;
			return true;
		}
		return false;
	}
}
