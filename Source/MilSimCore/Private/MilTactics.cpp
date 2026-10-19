#include "MilTactics.h"
#include "MilControlMeasure.h"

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
		Decompose(Children, ParentCenter, Target, Tasks, LateralSpacing, 15000.f, FMilTacticalLane(), OutTasks);
	}

	void Decompose(TConstArrayView<FMilTacticalChild> Children, const FVector& ParentCenter, const FVector& Target,
		TConstArrayView<FMilDoctrineTask> Tasks, float LateralSpacing, float ReserveDistance, const FMilTacticalLane& Lane, TArray<FMilTacticalTask>& OutTasks)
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
			if (Task.Role == EMilTaskRole::Reserve)
			{
				// Reserve: hinter dem Ziel (bzw. bei kurzer Strecke am eigenen Schwerpunkt), seitlich nebeneinander
				const float Distance = static_cast<float>(FVector::Dist2D(ParentCenter, Target));
				const FVector Behind = ParentCenter + Forward * FMath::Max(0.f, Distance - ReserveDistance);
				for (int32 k = 0; k < Chosen.Num(); ++k)
				{
					const float Lateral = (k - (Chosen.Num() - 1) * 0.5f) * LateralSpacing * 0.5f;
					OutTasks.Add({ Children[Chosen[k]].Org, Task.Role, Task.OrderType, FVector(Behind.X, Behind.Y, Target.Z) + Right * Lateral, false });
				}
				continue;
			}
			// Vorgehen/Abschnitte: links -> rechts nach seitlicher Lage, Ziele quer zur Annaeherungsrichtung
			Chosen.StableSort([&](int32 A, int32 B)
			{
				return FVector::DotProduct(Children[A].Center - ParentCenter, Right) < FVector::DotProduct(Children[B].Center - ParentCenter, Right);
			});
			if (Lane.bValid && (Lane.End - Lane.Start).SizeSquared() > 1.0)
			{
				// Streifen (D-M2): je Unterverband ein Teilstreifen (links -> rechts), Ziel auf Hoehe des Auftragsziels
				FMilControlMeasure Measure;
				Measure.Type = EMilControlMeasureType::Boundary;
				Measure.Points = { Lane.Start, Lane.End };
				Measure.Size = Lane.Width;
				const FVector2D AB = Lane.End - Lane.Start;
				const float Along = FMath::Clamp(static_cast<float>(FVector2D::DotProduct(FVector2D(Target) - Lane.Start, AB) / AB.SizeSquared()), 0.f, 1.f);
				for (int32 k = 0; k < Chosen.Num(); ++k)
				{
					const FVector2D Point = MilSim::ControlMeasures::LanePoint(Measure, Along, k, Chosen.Num());
					FMilTacticalTask& Out = OutTasks.Add_GetRef({ Children[Chosen[k]].Org, Task.Role, Task.OrderType, FVector(Point, Target.Z), Task.bRequired });
					Out.Lane.bValid = true;
					Out.Lane.Start = MilSim::ControlMeasures::LanePoint(Measure, 0.f, k, Chosen.Num());
					Out.Lane.End = MilSim::ControlMeasures::LanePoint(Measure, 1.f, k, Chosen.Num());
					Out.Lane.Width = Lane.Width / Chosen.Num();
				}
				continue;
			}
			for (int32 k = 0; k < Chosen.Num(); ++k)
			{
				const float Lateral = (k - (Chosen.Num() - 1) * 0.5f) * LateralSpacing;
				OutTasks.Add({ Children[Chosen[k]].Org, Task.Role, Task.OrderType, Target + Right * Lateral, Task.bRequired });
			}
		}
	}
}
