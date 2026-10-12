#include "MilTactics.h"

const FPrimaryAssetType UMilDoctrineDefinition::PrimaryAssetType(TEXT("MilDoctrineDefinition"));

FPrimaryAssetId UMilDoctrineDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::Tactics
{
	void Decompose(TConstArrayView<FMilTacticalChild> Children, const FVector& ParentCenter, const FVector& Target,
		TConstArrayView<FMilDoctrineTask> Tasks, float LateralSpacing, TArray<FMilTacticalTask>& OutTasks)
	{
		OutTasks.Reset();
		FVector Forward = (Target - ParentCenter) * FVector(1.f, 1.f, 0.f);
		Forward = Forward.IsNearlyZero() ? FVector::ForwardVector : Forward.GetSafeNormal();
		const FVector Right(-Forward.Y, Forward.X, 0.f);

		TArray<int32> Unassigned;
		for (int32 i = 0; i < Children.Num(); ++i)
		{
			Unassigned.Add(i);
		}

		for (const FMilDoctrineTask& Task : Tasks)
		{
			if (Unassigned.IsEmpty())
			{
				break;
			}
			// Verbandsrollen (E-M9): ausgeschlossene nie, bevorzugte zuerst
			TArray<int32> Eligible = Unassigned;
			Eligible.RemoveAll([&](int32 I) { return Children[I].Role.IsValid() && Task.ExcludedRoles.HasTagExact(Children[I].Role); });
			auto IsPreferred = [&](int32 I) { return Children[I].Role.IsValid() && Task.PreferredRoles.HasTagExact(Children[I].Role); };
			const int32 Count = Task.Count < 0 ? Eligible.Num() : FMath::Min(Task.Count, Eligible.Num());
			TArray<int32> Chosen;
			if (Task.Role == EMilTaskRole::SupportByFire)
			{
				// Bevorzugte, dann entfernteste vom Ziel zuerst (Gleichstand: Reihenfolge)
				TArray<int32> Sorted = Eligible;
				Sorted.StableSort([&](int32 A, int32 B)
				{
					if (IsPreferred(A) != IsPreferred(B))
					{
						return IsPreferred(A);
					}
					return FVector::DistSquared2D(Children[A].Center, Target) > FVector::DistSquared2D(Children[B].Center, Target);
				});
				for (int32 k = 0; k < Count; ++k)
				{
					Chosen.Add(Sorted[k]);
				}
			}
			else
			{
				TArray<int32> Sorted = Eligible;
				Sorted.StableSort([&](int32 A, int32 B) { return IsPreferred(A) && !IsPreferred(B); });
				for (int32 k = 0; k < Count; ++k)
				{
					Chosen.Add(Sorted[k]);
				}
			}
			for (const int32 Index : Chosen)
			{
				Unassigned.Remove(Index);
			}

			if (Task.Role == EMilTaskRole::SupportByFire)
			{
				for (const int32 Index : Chosen)
				{
					OutTasks.Add({ Children[Index].Org, Task.Role, Task.OrderType, Children[Index].Center, Task.bRequired });
				}
				continue;
			}
			// Vorgehen/Abschnitte: links -> rechts nach seitlicher Lage, Ziele quer zur Annaeherungsrichtung
			Chosen.StableSort([&](int32 A, int32 B)
			{
				return FVector::DotProduct(Children[A].Center - ParentCenter, Right) < FVector::DotProduct(Children[B].Center - ParentCenter, Right);
			});
			for (int32 k = 0; k < Chosen.Num(); ++k)
			{
				const float Lateral = (k - (Chosen.Num() - 1) * 0.5f) * LateralSpacing;
				OutTasks.Add({ Children[Chosen[k]].Org, Task.Role, Task.OrderType, Target + Right * Lateral, Task.bRequired });
			}
		}
	}
}
