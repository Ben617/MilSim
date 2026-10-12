#include "MilTactic.h"

const FPrimaryAssetType UMilTacticDefinition::PrimaryAssetType(TEXT("MilTacticDefinition"));

FPrimaryAssetId UMilTacticDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::Tactics
{
	bool IsConditionMet(const FMilTacticTransition& Transition, const FMilTacticSnapshot& Snapshot)
	{
		switch (Transition.Condition)
		{
		case EMilTacticCondition::PhaseComplete:   return Snapshot.bPhaseComplete;
		case EMilTacticCondition::EnemyCloserThan: return Snapshot.NearestEnemyDistance < Transition.Value;
		case EMilTacticCondition::LossesAtLeast:   return Snapshot.LossesSincePhaseStart >= Transition.Value - UE_KINDA_SMALL_NUMBER;
		case EMilTacticCondition::TimeInPhase:     return Snapshot.SecondsInPhase >= Transition.Value - UE_KINDA_SMALL_NUMBER;
		}
		return false;
	}

	int32 FindTransition(const FMilTacticPhase& Phase, const FMilTacticSnapshot& Snapshot)
	{
		for (int32 k = 0; k < Phase.Transitions.Num(); ++k)
		{
			if (IsConditionMet(Phase.Transitions[k], Snapshot))
			{
				return k;
			}
		}
		return INDEX_NONE;
	}

	void SplitInTwo(TConstArrayView<FMilTacticElement> Elements, const FVector& Direction, TArray<int32>& OutA, TArray<int32>& OutB)
	{
		OutA.Reset();
		OutB.Reset();
		FVector Forward = Direction * FVector(1.f, 1.f, 0.f);
		Forward = Forward.IsNearlyZero() ? FVector::ForwardVector : Forward.GetSafeNormal();
		const FVector Right(-Forward.Y, Forward.X, 0.f);
		TArray<int32> Order;
		for (int32 i = 0; i < Elements.Num(); ++i)
		{
			Order.Add(i);
		}
		Order.StableSort([&](int32 A, int32 B)
		{
			const double SA = FVector::DotProduct(Elements[A].Center, Right);
			const double SB = FVector::DotProduct(Elements[B].Center, Right);
			return SA != SB ? SA < SB : Elements[A].Key < Elements[B].Key;
		});
		for (int32 k = 0; k < Order.Num(); ++k)
		{
			(k % 2 == 0 ? OutA : OutB).Add(Elements[Order[k]].Key);
		}
	}

	float ComputeBoundStep(const FVector& MovingCenter, const FVector& OverwatchCenter, const FVector& Target, const FVector& Direction, float BoundDistance)
	{
		FVector Forward = Direction * FVector(1.f, 1.f, 0.f);
		Forward = Forward.IsNearlyZero() ? FVector::ForwardVector : Forward.GetSafeNormal();
		const float Remaining = static_cast<float>(FVector::DotProduct(Target - MovingCenter, Forward));
		if (Remaining <= 0.f)
		{
			return 0.f;
		}
		// Am ueberwachenden Teil vorbei (ueberschlagend), dann um eine Sprunglaenge weiter
		const float Lead = FMath::Max(0.f, static_cast<float>(FVector::DotProduct(OverwatchCenter - MovingCenter, Forward)));
		return FMath::Min(Remaining, Lead + BoundDistance);
	}

	void ComputeDelayPositions(const FVector& Start, const FVector& Final, float Spacing, TArray<FVector>& OutPositions)
	{
		OutPositions.Reset();
		const FVector Delta = (Final - Start) * FVector(1.f, 1.f, 0.f);
		const float Length = static_cast<float>(Delta.Size());
		if (Spacing > 1.f && Length > Spacing * 0.5f)
		{
			const FVector Direction = Delta / Length;
			const int32 Steps = FMath::Max(1, FMath::RoundToInt(Length / Spacing));
			const float Step = Length / Steps;
			for (int32 k = 1; k < Steps; ++k)
			{
				OutPositions.Add(FVector(Start.X, Start.Y, Final.Z) + Direction * (Step * k));
			}
		}
		OutPositions.Add(Final);
	}

	void ComputeSectorPositions(const FVector& Center, const FVector& Front, int32 Count, float Spacing, TArray<FVector>& OutPositions)
	{
		OutPositions.Reset();
		FVector Forward = Front * FVector(1.f, 1.f, 0.f);
		Forward = Forward.IsNearlyZero() ? FVector::ForwardVector : Forward.GetSafeNormal();
		const FVector Right(-Forward.Y, Forward.X, 0.f);
		for (int32 k = 0; k < Count; ++k)
		{
			OutPositions.Add(Center + Right * ((k - (Count - 1) * 0.5f) * Spacing));
		}
	}
}
