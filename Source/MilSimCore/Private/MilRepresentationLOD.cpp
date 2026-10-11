#include "MilRepresentationLOD.h"

namespace MilSim::RepresentationLOD
{
	float DistanceToNearestViewer(const FVector& Location, TConstArrayView<FVector> Viewers)
	{
		float Best = TNumericLimits<float>::Max();
		for (const FVector& Viewer : Viewers)
		{
			Best = FMath::Min(Best, static_cast<float>(FVector::Dist(Location, Viewer)));
		}
		return Best;
	}

	void ComputeLevels(TConstArrayView<float> Distances, const FMilRepresentationLODParams& Params,
		TArrayView<EMilRepresentationLevel> InOutLevels)
	{
		check(Distances.Num() == InOutLevels.Num());
		const float H = FMath::Clamp(Params.Hysteresis, 0.f, 0.9f);

		TArray<TPair<float, int32>> ActorCandidates;
		for (int32 i = 0; i < Distances.Num(); ++i)
		{
			const EMilRepresentationLevel Current = InOutLevels[i];
			const float D = Distances[i];
			// Bestehende Stufe haelt sich bis zur aeusseren Grenze, Wechsel erst ab der inneren Grenze
			const float ActorLimit = Params.ActorDistance * (Current == EMilRepresentationLevel::Actor ? 1.f + H : 1.f - H);
			const float HiddenLimit = Params.HiddenDistance * (Current == EMilRepresentationLevel::Hidden ? 1.f - H : 1.f + H);

			EMilRepresentationLevel Level = EMilRepresentationLevel::Hidden;
			if (D <= ActorLimit && Params.MaxActors > 0)
			{
				Level = EMilRepresentationLevel::Actor;
				// Bisherige Actors leicht bevorzugt, damit die Obergrenze nicht flackert
				ActorCandidates.Add({ Current == EMilRepresentationLevel::Actor ? D * (1.f - H) : D, i });
			}
			else if (D <= HiddenLimit)
			{
				Level = EMilRepresentationLevel::Instanced;
			}
			InOutLevels[i] = Level;
		}

		if (ActorCandidates.Num() > Params.MaxActors)
		{
			ActorCandidates.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B)
			{
				return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value;
			});
			for (int32 k = FMath::Max(0, Params.MaxActors); k < ActorCandidates.Num(); ++k)
			{
				InOutLevels[ActorCandidates[k].Value] = EMilRepresentationLevel::Instanced;
			}
		}
	}
}
