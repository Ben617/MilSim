#include "MilTraining.h"

const FPrimaryAssetType UMilTrainingDefinition::PrimaryAssetType(TEXT("MilTrainingDefinition"));

FPrimaryAssetId UMilTrainingDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::Training
{
	int32 CraftLevelForPoints(TConstArrayView<FMilCraftLevel> Levels, float Points)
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

	void SetCraftLevel(FMilUnitTraining& Training, TConstArrayView<FMilCraftLevel> Levels, int32 Level)
	{
		if (Levels.IsEmpty())
		{
			Training.CraftLevel = INDEX_NONE;
			Training.CraftPoints = 0.f;
			Training.Craft = FMilCraftFactors();
			return;
		}
		Training.CraftLevel = FMath::Clamp(Level, 0, Levels.Num() - 1);
		Training.CraftPoints = Levels[Training.CraftLevel].Threshold;
		Training.Craft = Levels[Training.CraftLevel].Factors;
	}

	void SetPhysicalLevel(FMilUnitTraining& Training, TConstArrayView<FMilPhysicalLevel> Levels, int32 Level)
	{
		if (Levels.IsEmpty())
		{
			Training.PhysicalLevel = INDEX_NONE;
			Training.Physical = FMilPhysicalFactors();
			return;
		}
		Training.PhysicalLevel = FMath::Clamp(Level, 0, Levels.Num() - 1);
		Training.PhysicalPoints = Levels[Training.PhysicalLevel].Threshold;
		Training.Physical = Levels[Training.PhysicalLevel].Factors;
	}

	int32 PhysicalLevelForPoints(TConstArrayView<FMilPhysicalLevel> Levels, float Points)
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

	float MarchPoints(const FMilPhysicalGain& Gain, float Km, float Fatigue)
	{
		return FMath::Max(Km, 0.f) * Gain.PerFootKm * (1.f + Gain.FatigueBonus * FMath::Clamp(Fatigue, 0.f, 1.f));
	}

	bool AddCraftPoints(FMilUnitTraining& Training, TConstArrayView<FMilCraftLevel> Levels, float Points)
	{
		if (Levels.IsEmpty() || Points <= 0.f)
		{
			return false;
		}
		Training.CraftPoints += Points;
		const int32 NewLevel = CraftLevelForPoints(Levels, Training.CraftPoints);
		if (NewLevel > Training.CraftLevel)
		{
			Training.CraftLevel = NewLevel;
			Training.Craft = Levels[NewLevel].Factors;
			return true;
		}
		return false;
	}
}
