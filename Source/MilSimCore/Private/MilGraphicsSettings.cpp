#include "MilGraphicsSettings.h"

namespace MilSim::GraphicsSettings
{
	void Sanitize(FMilGraphicsLevel& Level)
	{
		auto Group = [](int32& Value) { Value = FMath::Clamp(Value, 0, 3); };
		Group(Level.ShadowQuality);
		Group(Level.TextureQuality);
		Group(Level.EffectsQuality);
		Group(Level.FoliageQuality);
		Group(Level.ViewDistanceQuality);
		Group(Level.PostProcessQuality);
		Level.ActorDistance = FMath::Clamp(Level.ActorDistance, MinActorDistance, MaxActorDistance);
		Level.MaxActors = FMath::Clamp(Level.MaxActors, 0, MaxActorsLimit);
		// Ausgeblendet wird nie naeher als die Nahdarstellung reicht
		Level.HiddenDistance = FMath::Clamp(Level.HiddenDistance, FMath::Max(MinHiddenDistance, Level.ActorDistance), MaxHiddenDistance);
		Level.FrameLimit = FMath::Clamp(Level.FrameLimit, 0, MaxFrameLimit);
	}

	namespace
	{
		bool SameLevelValues(const FMilGraphicsLevel& A, const FMilGraphicsLevel& B)
		{
			return A.ShadowQuality == B.ShadowQuality && A.TextureQuality == B.TextureQuality && A.EffectsQuality == B.EffectsQuality
				&& A.FoliageQuality == B.FoliageQuality && A.ViewDistanceQuality == B.ViewDistanceQuality
				&& A.PostProcessQuality == B.PostProcessQuality && A.bLumen == B.bLumen
				&& FMath::IsNearlyEqual(A.ActorDistance, B.ActorDistance, 1.f) && A.MaxActors == B.MaxActors
				&& FMath::IsNearlyEqual(A.HiddenDistance, B.HiddenDistance, 1.f);
		}
	}

	bool SameValues(const FMilGraphicsLevel& A, const FMilGraphicsLevel& B)
	{
		return SameLevelValues(A, B) && A.FrameLimit == B.FrameLimit && A.bVSync == B.bVSync;
	}

	int32 FindMatchingPreset(TConstArrayView<FMilGraphicsLevel> Presets, const FMilGraphicsLevel& Current)
	{
		for (int32 k = 0; k < Presets.Num(); ++k)
		{
			if (SameLevelValues(Presets[k], Current))
			{
				return k;
			}
		}
		return INDEX_NONE;
	}

	FMilGraphicsLevel WithPreset(const FMilGraphicsLevel& Preset, const FMilGraphicsLevel& Current)
	{
		FMilGraphicsLevel Result = Preset;
		Result.FrameLimit = Current.FrameLimit;
		Result.bVSync = Current.bVSync;
		Sanitize(Result);
		return Result;
	}
}
