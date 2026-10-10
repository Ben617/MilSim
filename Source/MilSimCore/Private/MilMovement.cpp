#include "MilMovement.h"
#include "MilGameplayTags.h"

namespace MilSim::Movement
{
	void Step(
		TArrayView<FMilUnitTransform> Transforms,
		TArrayView<FMilUnitMovement> Movements,
		TArrayView<FMilUnitOrderState> OrderStates,
		TArrayView<FMilUnitPath> Paths,
		float DeltaSeconds,
		const FStepParams& Params,
		TArray<int32>& OutFinishedIndices)
	{
		const int32 Num = Transforms.Num();
		check(Movements.Num() == Num && OrderStates.Num() == Num && Paths.Num() == Num);
		if (DeltaSeconds <= 0.f)
		{
			return;
		}

		for (int32 i = 0; i < Num; ++i)
		{
			FMilUnitPath& Path = Paths[i];
			if (!Path.HasRemainingWaypoints())
			{
				continue;
			}
			FMilUnitTransform& Transform = Transforms[i];
			FMilUnitMovement& Movement = Movements[i];

			const FVector Start = Transform.Location;
			float Remaining = FMath::Max(0.f, Movement.DesiredSpeed) * DeltaSeconds;
			FVector Location = Start;
			while (Remaining > 0.f && Path.HasRemainingWaypoints())
			{
				const FVector Waypoint = Path.Waypoints[Path.NextWaypoint];
				const FVector ToWaypoint = Waypoint - Location;
				const float Distance = ToWaypoint.Size();
				if (Distance <= Remaining)
				{
					Location = Waypoint;
					Remaining -= Distance;
					++Path.NextWaypoint;
				}
				else
				{
					Location += ToWaypoint / Distance * Remaining;
					Remaining = 0.f;
				}
			}

			const FVector Delta = Location - Start;
			Transform.Location = Location;
			Movement.Velocity = Delta / DeltaSeconds;

			const FVector Flat(Delta.X, Delta.Y, 0.f);
			if (Flat.SizeSquared() > UE_KINDA_SMALL_NUMBER)
			{
				const float TargetYaw = Flat.Rotation().Yaw;
				Transform.Yaw = FMath::FixedTurn(Transform.Yaw, TargetYaw, Params.TurnRateDegreesPerSecond * DeltaSeconds);
			}

			if (!Path.HasRemainingWaypoints())
			{
				Path.Reset();
				Movement.Velocity = FVector::ZeroVector;
				Movement.DesiredSpeed = 0.f;
				OrderStates[i].State = MilSimTags::UnitState_Idle;
				OutFinishedIndices.Add(i);
			}
		}
	}
}
