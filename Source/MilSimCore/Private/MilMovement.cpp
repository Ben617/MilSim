#include "MilMovement.h"
#include "MilGameplayTags.h"
#include "MilFormationLayout.h"

namespace MilSim::Movement
{
	void Step(
		TArrayView<FMilUnitTransform> Transforms,
		TArrayView<FMilUnitMovement> Movements,
		TArrayView<FMilUnitOrderState> OrderStates,
		TArrayView<FMilUnitPath> Paths,
		float DeltaSeconds,
		const FStepParams& Params,
		TArray<int32>& OutFinishedIndices,
		TConstArrayView<float> SpeedCaps)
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
			const float Speed = SpeedCaps.IsValidIndex(i) ? FMath::Min(Movement.DesiredSpeed, SpeedCaps[i]) : Movement.DesiredSpeed;
			float Remaining = FMath::Max(0.f, Speed) * DeltaSeconds;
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

namespace MilSim::Movement
{
	void FollowStep(
		TArrayView<FMilUnitTransform> Transforms,
		TArrayView<FMilUnitMovement> Movements,
		TArrayView<FMilUnitOrderState> OrderStates,
		TConstArrayView<FMilUnitPath> Paths,
		TConstArrayView<FMilUnitStats> Stats,
		TConstArrayView<FFollowEntry> Entries,
		float DeltaSeconds,
		const FFollowParams& Params,
		TArray<int32>& OutSettledIndices,
		TConstArrayView<float> SpeedFactors)
	{
		if (DeltaSeconds <= 0.f)
		{
			return;
		}
		for (const FFollowEntry& Entry : Entries)
		{
			if (!Transforms.IsValidIndex(Entry.UnitIndex) || !Transforms.IsValidIndex(Entry.AnchorIndex))
			{
				continue;
			}
			const FMilUnitTransform& Anchor = Transforms[Entry.AnchorIndex];
			FMilUnitTransform& Transform = Transforms[Entry.UnitIndex];
			FMilUnitMovement& Movement = Movements[Entry.UnitIndex];
			FMilUnitOrderState& Order = OrderStates[Entry.UnitIndex];

			const bool bAnchorMoving = Paths[Entry.AnchorIndex].HasRemainingWaypoints()
				|| OrderStates[Entry.AnchorIndex].State == MilSimTags::UnitState_Moving;

			FVector Desired = Anchor.Location + MilSim::Formation::RotateOffset(Entry.Offset, Anchor.Yaw);
			Desired.Z = Anchor.Location.Z;

			const FVector Start = Transform.Location;
			const FVector ToDesired = Desired - Start;
			const float Distance = ToDesired.Size2D();

			const float AnchorSpeed = Movements[Entry.AnchorIndex].Velocity.Size2D();
			const float PostureFactor = SpeedFactors.IsValidIndex(Entry.UnitIndex) ? SpeedFactors[Entry.UnitIndex] : 1.f;
			const float MaxSpeed = Stats[Entry.UnitIndex].FastMoveSpeed * Params.MaxSpeedFactor * PostureFactor;
			const float Speed = FMath::Min(MaxSpeed, AnchorSpeed + Distance * Params.CatchUpGain);
			const float StepLength = FMath::Min(Distance, Speed * DeltaSeconds);

			FVector Location = Start;
			if (Distance > UE_KINDA_SMALL_NUMBER)
			{
				Location += FVector(ToDesired.X, ToDesired.Y, 0.f) / Distance * StepLength;
			}
			Location.Z = Desired.Z;
			Transform.Location = Location;
			Movement.Velocity = (Location - Start) / DeltaSeconds;

			// Blickrichtung: in Bewegung zur Bewegungsrichtung, sonst wie der Anker
			const float TargetYaw = StepLength > 1.f ? FVector(ToDesired.X, ToDesired.Y, 0.f).Rotation().Yaw : Anchor.Yaw;
			Transform.Yaw = FMath::FixedTurn(Transform.Yaw, TargetYaw, Params.TurnRateDegreesPerSecond * DeltaSeconds);

			const float Remaining = Distance - StepLength;
			if (!bAnchorMoving && Remaining <= Params.SettleTolerance)
			{
				Movement.Velocity = FVector::ZeroVector;
				if (Order.State == MilSimTags::UnitState_Moving)
				{
					Order.State = MilSimTags::UnitState_Idle;
					Order.TargetLocation = Location;
					OutSettledIndices.Add(Entry.UnitIndex);
				}
			}
			else if ((bAnchorMoving || Remaining > Params.SettleTolerance) && Order.State != MilSimTags::UnitState_Moving)
			{
				Order.State = MilSimTags::UnitState_Moving;
			}
		}
	}
}
