#include "MilMovement.h"
#include "MilGameplayTags.h"
#include "MilFormationLayout.h"
#include "MilSpatialGrid.h"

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
				// Angekommen: in die befohlene Blickrichtung drehen (S4-4). Ohne das behielt jeder die Richtung
				// seines letzten Schrittes - bei einem Umweg also irgendeine.
				FMilUnitOrderState& Arrived = OrderStates[i];
				if (Arrived.bHasTargetYaw)
				{
					FMilUnitTransform& Standing = Transforms[i];
					Standing.Yaw = FMath::FixedTurn(Standing.Yaw, Arrived.TargetYaw, Params.TurnRateDegreesPerSecond * DeltaSeconds);
					if (FMath::Abs(FMath::FindDeltaAngleDegrees(Standing.Yaw, Arrived.TargetYaw)) < 0.5f)
					{
						Standing.Yaw = Arrived.TargetYaw;
						Arrived.bHasTargetYaw = false;
					}
				}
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
				const bool bWasFormationRoute = Path.bFormationRoute;
				Path.Reset();
				Movement.Velocity = FVector::ZeroVector;
				Movement.DesiredSpeed = 0.f;
				if (!bWasFormationRoute)
				{
					// Umwege eines Folgers enden nicht mit "angekommen" - danach uebernimmt wieder die Formationsfolge
					OrderStates[i].State = MilSimTags::UnitState_Idle;
					OutFinishedIndices.Add(i);
				}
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
		TConstArrayView<float> SpeedFactors,
		TConstArrayView<FVector> TargetCorrections,
		const ISlotProvider* SlotProvider,
		TArrayView<float> OutRemaining)
	{
		if (DeltaSeconds <= 0.f)
		{
			return;
		}
		for (int32 EntryIndex = 0; EntryIndex < Entries.Num(); ++EntryIndex)
		{
			const FFollowEntry& Entry = Entries[EntryIndex];
			if (!Transforms.IsValidIndex(Entry.UnitIndex) || !Transforms.IsValidIndex(Entry.AnchorIndex))
			{
				continue;
			}
			if (Paths[Entry.UnitIndex].HasRemainingWaypoints())
			{
				continue; // laeuft gerade einen Umweg (Pfadschritt bewegt die Einheit)
			}
			const FMilUnitTransform& Anchor = Transforms[Entry.AnchorIndex];
			FMilUnitTransform& Transform = Transforms[Entry.UnitIndex];
			FMilUnitMovement& Movement = Movements[Entry.UnitIndex];
			FMilUnitOrderState& Order = OrderStates[Entry.UnitIndex];

			const bool bAnchorMoving = Paths[Entry.AnchorIndex].HasRemainingWaypoints()
				|| OrderStates[Entry.AnchorIndex].State == MilSimTags::UnitState_Moving;

			FVector Desired = SlotProvider ? SlotProvider->SlotOf(Entry, Anchor, bAnchorMoving)
				: Anchor.Location + MilSim::Formation::RotateOffset(Entry.Offset, Anchor.Yaw);
			if (TargetCorrections.IsValidIndex(EntryIndex))
			{
				Desired += TargetCorrections[EntryIndex]; // z. B. Platz aus einem Hindernis auf das Navmesh verschoben
			}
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

			// Blickrichtung: in Bewegung zur Bewegungsrichtung, sonst wie der Anker (im Stand plus Platzrichtung, F-M1)
			const float TargetYaw = StepLength > 1.f ? FVector(ToDesired.X, ToDesired.Y, 0.f).Rotation().Yaw
				: Anchor.Yaw + (bAnchorMoving ? 0.f : Entry.FacingOffset);
			Transform.Yaw = FMath::FixedTurn(Transform.Yaw, TargetYaw, Params.TurnRateDegreesPerSecond * DeltaSeconds);

			const float Remaining = Distance - StepLength;
			if (OutRemaining.IsValidIndex(Entry.UnitIndex))
			{
				OutRemaining[Entry.UnitIndex] = Remaining;
			}
			const float Tolerance = Entry.SettleTolerance > 0.f ? Entry.SettleTolerance : Params.SettleTolerance;
			if (!bAnchorMoving && Remaining <= Tolerance)
			{
				Movement.Velocity = FVector::ZeroVector;
				if (Order.State == MilSimTags::UnitState_Moving)
				{
					Order.State = MilSimTags::UnitState_Idle;
					Order.TargetLocation = Location;
					OutSettledIndices.Add(Entry.UnitIndex);
				}
			}
			else if ((bAnchorMoving || Remaining > Tolerance) && Order.State != MilSimTags::UnitState_Moving)
			{
				Order.State = MilSimTags::UnitState_Moving;
			}
		}
	}
}

namespace MilSim::Movement
{
	void ResolveSeparation(TArrayView<FMilUnitTransform> Transforms, TConstArrayView<float> Radii, TConstArrayView<uint8> Mobile,
		const FMilSpatialGrid& Grid, float QueryMargin, TArray<int32>& OutMovedIndices, bool bImmobileAreObstacles,
		TConstArrayView<FVector> Velocities, TConstArrayView<float> Remaining)
	{
		constexpr float MovingSpeed = 10.f; // ab hier gilt eine Einheit als laufend (cm/s)
		auto IsMoving = [&](int32 Index)
		{
			return Velocities.IsValidIndex(Index) && Mobile[Index] && Velocities[Index].SizeSquared2D() > MovingSpeed * MovingSpeed;
		};
		// Seitlicher Ausweichschritt der laufenden Einheit Mover um die stehende Einheit Other (quer zur Laufrichtung)
		auto Sidestep = [&](int32 Mover, int32 Other, float Overlap) -> bool
		{
			const FVector Velocity(Velocities[Mover].X, Velocities[Mover].Y, 0.f);
			const FVector ToOther = Transforms[Other].Location - Transforms[Mover].Location;
			if (FVector::DotProduct(Velocity, ToOther) <= 0.f)
			{
				return false; // Hindernis liegt nicht voraus
			}
			const FVector Perpendicular = FVector(-Velocity.Y, Velocity.X, 0.f).GetSafeNormal();
			const float Side = FVector::DotProduct(Perpendicular, -ToOther) >= 0.f ? 1.f : -1.f; // weg von der Seite des Hindernisses; mittig: rechts
			Transforms[Mover].Location += Perpendicular * Side * Overlap;
			return true;
		};
		const int32 Num = Transforms.Num();
		check(Radii.Num() == Num && Mobile.Num() == Num);
		float MaxRadius = 0.f;
		for (const float R : Radii)
		{
			MaxRadius = FMath::Max(MaxRadius, R);
		}

		TArray<int32> Candidates;
		TArray<uint8> Moved;
		Moved.SetNumZeroed(Num);
		for (int32 i = 0; i < Num; ++i)
		{
			if (!bImmobileAreObstacles && !Mobile[i])
			{
				continue; // Grundlast 2: jedes Paar mit dieser Einheit wuerde unten ohnehin verworfen - Abfrage sparen
			}
			Grid.QueryRadius(Transforms[i].Location, Radii[i] + MaxRadius + QueryMargin, Candidates);
			for (const int32 j : Candidates)
			{
				if (j <= i || j >= Num || (!Mobile[i] && !Mobile[j]))
				{
					continue; // jedes Paar einmal; zwei feste Einheiten nie
				}
				if (!bImmobileAreObstacles && (!Mobile[i] || !Mobile[j]))
				{
					continue;
				}
				FVector Delta = Transforms[i].Location - Transforms[j].Location;
				Delta.Z = 0.f;
				const float Distance = Delta.Size();
				const float Overlap = Radii[i] + Radii[j] - Distance;
				if (Overlap <= 0.f)
				{
					continue;
				}
				// Richtung; bei identischer Position deterministisch aus den Indizes
				const FVector Direction = Distance > UE_KINDA_SMALL_NUMBER ? Delta / Distance
					: FVector(FMath::Cos(i * 2.39996f), FMath::Sin(i * 2.39996f), 0.f);
				// Laufend gegen stehend: seitlich ausweichen statt zurueckgeschoben zu werden (kein Stillstand im Pulk)
				const bool bMovingI = IsMoving(i);
				const bool bMovingJ = IsMoving(j);
				if (bMovingI && !bMovingJ && Sidestep(i, j, Overlap))
				{
					Moved[i] = 1;
					continue;
				}
				if (bMovingJ && !bMovingI && Sidestep(j, i, Overlap))
				{
					Moved[j] = 1;
					continue;
				}
				// Zwei laufende (K-M2): wer naeher am Ziel ist, hat Vorrang; der andere weicht seitlich aus (kein Gegeneinanderschieben)
				if (bMovingI && bMovingJ && Remaining.IsValidIndex(i) && Remaining.IsValidIndex(j))
				{
					const bool bIYields = Remaining[i] > Remaining[j] || (Remaining[i] == Remaining[j] && i > j);
					const int32 Yielder = bIYields ? i : j;
					if (Sidestep(Yielder, bIYields ? j : i, Overlap))
					{
						Moved[Yielder] = 1;
						continue;
					}
				}

				const float ShareI = Mobile[i] ? (Mobile[j] ? 0.5f : 1.f) : 0.f;
				const float ShareJ = Mobile[j] ? (Mobile[i] ? 0.5f : 1.f) : 0.f;
				if (ShareI > 0.f)
				{
					Transforms[i].Location += Direction * Overlap * ShareI;
					Moved[i] = 1;
				}
				if (ShareJ > 0.f)
				{
					Transforms[j].Location -= Direction * Overlap * ShareJ;
					Moved[j] = 1;
				}
			}
		}
		for (int32 i = 0; i < Num; ++i)
		{
			if (Moved[i])
			{
				OutMovedIndices.Add(i);
			}
		}
	}
}
