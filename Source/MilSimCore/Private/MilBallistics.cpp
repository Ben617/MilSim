#include "MilBallistics.h"

namespace MilSim::Ballistics
{
	FVector DisperseDirection(const FVector& Direction, float HalfAngleDegrees, FRandomStream& Random)
	{
		if (HalfAngleDegrees <= 0.f)
		{
			return Direction.GetSafeNormal();
		}
		return Random.VRandCone(Direction.GetSafeNormal(), FMath::DegreesToRadians(HalfAngleDegrees));
	}

	float IntersectVerticalCylinder(const FVector& Origin, const FVector& Direction, float MaxDistance,
		const FVector& Base, float Radius, float Height, float ExposedFraction)
	{
		// Teildeckung (KA-M3): Der gedeckte Teil wird unten abgeschnitten - getroffen werden kann nur noch
		// der freie Anteil oben.
		if (ExposedFraction < 1.f)
		{
			if (ExposedFraction <= 0.f || Height <= 0.f)
			{
				return -1.f; // vollstaendig gedeckt (Innenraum, Keller) oder kein Koerper
			}
			const float Hidden = Height * (1.f - ExposedFraction);
			return IntersectVerticalCylinder(Origin, Direction, MaxDistance, Base + FVector(0.f, 0.f, Hidden),
				Radius, Height - Hidden, 1.f);
		}
		// Intervall, in dem der Strahl innerhalb des Kreises (XY) liegt
		const double Ox = Origin.X - Base.X, Oy = Origin.Y - Base.Y;
		const double Dx = Direction.X, Dy = Direction.Y;
		const double A = Dx * Dx + Dy * Dy;
		const double C = Ox * Ox + Oy * Oy - static_cast<double>(Radius) * Radius;
		double CircleIn, CircleOut;
		if (A < 1e-12)
		{
			if (C > 0.0)
			{
				return -1.f; // senkrechter Strahl ausserhalb des Kreises
			}
			CircleIn = -UE_BIG_NUMBER;
			CircleOut = UE_BIG_NUMBER;
		}
		else
		{
			const double B = 2.0 * (Ox * Dx + Oy * Dy);
			const double Disc = B * B - 4.0 * A * C;
			if (Disc < 0.0)
			{
				return -1.f;
			}
			const double Sqrt = FMath::Sqrt(Disc);
			CircleIn = (-B - Sqrt) / (2.0 * A);
			CircleOut = (-B + Sqrt) / (2.0 * A);
		}

		// Intervall, in dem der Strahl in der Hoehe [0, Height] liegt
		const double Oz = Origin.Z - Base.Z;
		double HeightIn, HeightOut;
		if (FMath::Abs(Direction.Z) < 1e-9)
		{
			if (Oz < 0.0 || Oz > Height)
			{
				return -1.f;
			}
			HeightIn = -UE_BIG_NUMBER;
			HeightOut = UE_BIG_NUMBER;
		}
		else
		{
			const double T0 = (0.0 - Oz) / Direction.Z;
			const double T1 = (Height - Oz) / Direction.Z;
			HeightIn = FMath::Min(T0, T1);
			HeightOut = FMath::Max(T0, T1);
		}

		const double Enter = FMath::Max3(CircleIn, HeightIn, 0.0);
		const double Exit = FMath::Min(CircleOut, HeightOut);
		if (Enter > Exit || Enter > MaxDistance)
		{
			return -1.f;
		}
		return static_cast<float>(Enter);
	}

	FUnitHit FindFirstUnitHit(const FVector& Origin, const FVector& Direction, float MaxDistance,
		TConstArrayView<int32> Candidates, TConstArrayView<FVector> Bases, TConstArrayView<float> Radii, TConstArrayView<float> Heights,
		int32 ExcludeIndex, TConstArrayView<float> Exposures)
	{
		FUnitHit Best;
		float BestDistance = MaxDistance;
		for (const int32 Index : Candidates)
		{
			if (Index == ExcludeIndex || !Bases.IsValidIndex(Index))
			{
				continue;
			}
			const float Exposed = Exposures.IsValidIndex(Index) ? Exposures[Index] : 1.f;
			const float Distance = IntersectVerticalCylinder(Origin, Direction, BestDistance, Bases[Index], Radii[Index], Heights[Index], Exposed);
			if (Distance < 0.f)
			{
				continue;
			}
			if (!Best.IsValid() || Distance < Best.Distance || (Distance == Best.Distance && Index < Best.Index))
			{
				Best.Index = Index;
				Best.Distance = Distance;
				BestDistance = Distance;
			}
		}
		return Best;
	}

	bool IsLineOfFireBlocked(const FVector& Origin, const FVector& Aim, TConstArrayView<int32> Candidates,
		TConstArrayView<FVector> Bases, TConstArrayView<float> Radii, TConstArrayView<float> Heights, float Margin, float MinDistance,
		TFunctionRef<bool(int32)> Filter)
	{
		const FVector Delta = Aim - Origin;
		const float Length = static_cast<float>(Delta.Size());
		if (Length <= UE_KINDA_SMALL_NUMBER)
		{
			return false;
		}
		const FVector Direction = Delta / Length;
		for (const int32 Index : Candidates)
		{
			if (!Bases.IsValidIndex(Index) || !Filter(Index))
			{
				continue;
			}
			const float Distance = IntersectVerticalCylinder(Origin, Direction, Length, Bases[Index], Radii[Index] + Margin, Heights[Index]);
			if (Distance >= MinDistance && Distance < Length - Radii[Index])
			{
				return true;
			}
		}
		return false;
	}

		FVector LeadPoint(const FVector& Muzzle, const FVector& TargetLocation, const FVector& TargetVelocity,
		float ProjectileSpeed, int32 Iterations)
	{
		if (ProjectileSpeed <= 0.f || TargetVelocity.IsNearlyZero())
		{
			return TargetLocation;
		}
		FVector Aim = TargetLocation;
		for (int32 i = 0; i < FMath::Max(1, Iterations); ++i)
		{
			const float Time = static_cast<float>(FVector::Dist(Muzzle, Aim)) / ProjectileSpeed;
			Aim = TargetLocation + TargetVelocity * Time;
		}
		return Aim;
	}

	FMilUnitId SelectTarget(TConstArrayView<FTargetCandidate> VisibleEnemies, FMilUnitId OrderedTarget,
		FMilUnitId FocusTarget, FMilUnitId CurrentTarget)
	{
		auto IsVisible = [&](FMilUnitId Id)
		{
			return Id.IsValid() && VisibleEnemies.ContainsByPredicate([Id](const FTargetCandidate& C) { return C.Id == Id; });
		};
		if (IsVisible(OrderedTarget)) { return OrderedTarget; }
		if (IsVisible(FocusTarget)) { return FocusTarget; }
		if (IsVisible(CurrentTarget)) { return CurrentTarget; }

		const FTargetCandidate* Nearest = nullptr;
		for (const FTargetCandidate& Candidate : VisibleEnemies)
		{
			if (!Nearest || Candidate.DistanceSquared < Nearest->DistanceSquared
				|| (Candidate.DistanceSquared == Nearest->DistanceSquared && Candidate.Id < Nearest->Id))
			{
				Nearest = &Candidate;
			}
		}
		return Nearest ? Nearest->Id : FMilUnitId();
	}
}
