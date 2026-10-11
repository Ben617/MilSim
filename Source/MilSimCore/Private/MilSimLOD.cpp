#include "MilSimLOD.h"

namespace MilSim::SimLOD
{
	void ComputeEnemyDistances(TConstArrayView<FMilOrgRelevanceInput> Orgs, TArrayView<float> OutDistances)
	{
		check(Orgs.Num() == OutDistances.Num());
		for (int32 i = 0; i < Orgs.Num(); ++i)
		{
			float Best = TNumericLimits<float>::Max();
			if (Orgs[i].bValid)
			{
				for (int32 j = 0; j < Orgs.Num(); ++j)
				{
					if (j == i || !Orgs[j].bValid || Orgs[j].Faction == Orgs[i].Faction)
					{
						continue;
					}
					const float Distance = static_cast<float>(FVector2D::Distance(Orgs[i].Center, Orgs[j].Center)) - Orgs[i].Radius - Orgs[j].Radius;
					Best = FMath::Min(Best, FMath::Max(0.f, Distance));
				}
			}
			OutDistances[i] = Best;
		}
	}

	EMilSimLOD ComputeLevel(float EnemyDistance, bool bContact, EMilSimLOD Current, const FMilSimLODParams& Params)
	{
		if (bContact)
		{
			return EMilSimLOD::High;
		}
		const float H = FMath::Clamp(Params.Hysteresis, 0.f, 0.9f);
		// Eine Stufe haelt sich bis zur aeusseren Grenze, aufgestiegen wird erst ab der inneren Grenze
		const float HighLimit = Params.HighDistance * (Current == EMilSimLOD::High ? 1.f + H : 1.f - H);
		const float MediumLimit = Params.MediumDistance * (Current == EMilSimLOD::Low ? 1.f - H : 1.f + H);
		if (EnemyDistance <= HighLimit)
		{
			return EMilSimLOD::High;
		}
		return EnemyDistance <= MediumLimit ? EMilSimLOD::Medium : EMilSimLOD::Low;
	}

	int32 IntervalFor(EMilSimLOD Level, const FMilSimLODParams& Params)
	{
		switch (Level)
		{
		case EMilSimLOD::Medium: return FMath::Max(1, Params.MediumInterval);
		case EMilSimLOD::Low: return FMath::Max(1, Params.LowInterval);
		default: return 1;
		}
	}

	bool IsDue(EMilSimLOD Level, uint32 Key, int64 StepIndex, const FMilSimLODParams& Params)
	{
		const int64 Interval = IntervalFor(Level, Params);
		return Interval <= 1 || (StepIndex + static_cast<int64>(Key)) % Interval == 0;
	}
}
