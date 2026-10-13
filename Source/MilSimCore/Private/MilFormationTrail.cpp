#include "MilFormationTrail.h"

namespace MilSim::Formation
{
	void FTrail::Reset(const FVector& Location, float YawDegrees)
	{
		Points.Reset();
		Distances.Reset();
		const FVector Forward = FRotator(0.f, YawDegrees, 0.f).Vector().GetSafeNormal2D();
		const int32 Seeds = FMath::CeilToInt(SeedLength / Spacing);
		for (int32 k = Seeds; k >= 0; --k)
		{
			Points.Add(Location - Forward * (k * Spacing));
			Distances.Add((Seeds - k) * Spacing);
		}
	}

	void FTrail::Record(const FVector& Location)
	{
		if (Points.IsEmpty())
		{
			Points.Add(Location);
			Distances.Add(0.f);
			return;
		}
		const float Step = static_cast<float>(FVector::Dist2D(Points.Last(), Location));
		if (Step < Spacing)
		{
			return;
		}
		Distances.Add(Distances.Last() + Step);
		Points.Add(Location);
		if (Points.Num() > MaxPoints)
		{
			const int32 Drop = Points.Num() - MaxPoints;
			Points.RemoveAt(0, Drop, EAllowShrinking::No);
			Distances.RemoveAt(0, Drop, EAllowShrinking::No);
		}
	}

	void FTrail::UpdateStraightness(const FVector& Current)
	{
		const FVector P1 = PointAt(Current, 300.f);
		const FVector P2 = PointAt(Current, StraightLength * 0.5f);
		const FVector P3 = PointAt(Current, StraightLength);
		const FVector D0 = (Current - P1).GetSafeNormal2D();
		const FVector D1 = (P1 - P2).GetSafeNormal2D();
		const FVector D2 = (P2 - P3).GetSafeNormal2D();
		const FVector Heading = D0.IsNearlyZero() ? D1 : D0;
		HeadingYaw = Heading.IsNearlyZero() ? HeadingYaw : static_cast<float>(Heading.Rotation().Yaw);
		constexpr float CosLimit = 0.98481f; // cos(10 Grad): kleine Ausweichbewegungen gelten als gerade
		bStraight = !D1.IsNearlyZero() && !D2.IsNearlyZero() && FVector::DotProduct(Heading, D1) > CosLimit && FVector::DotProduct(D1, D2) > CosLimit;
	}

	FVector FTrail::PointAt(const FVector& Current, float Back) const
	{
		if (Points.IsEmpty())
		{
			return Current;
		}
		// Kopf der Spur ist der aktuelle Ort; Strecke dorthin = letzter Punkt + Rest
		const float HeadDistance = Distances.Last() + static_cast<float>(FVector::Dist2D(Points.Last(), Current));
		const float Wanted = HeadDistance - FMath::Max(0.f, Back);
		if (Wanted >= Distances.Last())
		{
			const float Span = HeadDistance - Distances.Last();
			const float Alpha = Span > UE_KINDA_SMALL_NUMBER ? (Wanted - Distances.Last()) / Span : 1.f;
			return FMath::Lerp(Points.Last(), Current, Alpha);
		}
		if (Wanted <= Distances[0])
		{
			// hinter dem Spurende geradlinig verlaengern
			const FVector Tail = Points.Num() >= 2 ? (Points[0] - Points[1]).GetSafeNormal2D() : FVector::ZeroVector;
			return Points[0] + Tail * (Distances[0] - Wanted);
		}
		// Binaersuche: letzter Punkt mit Distanz <= Wanted
		int32 Low = 0, High = Distances.Num() - 1;
		while (High - Low > 1)
		{
			const int32 Mid = (Low + High) / 2;
			(Distances[Mid] <= Wanted ? Low : High) = Mid;
		}
		const float Span = Distances[High] - Distances[Low];
		const float Alpha = Span > UE_KINDA_SMALL_NUMBER ? (Wanted - Distances[Low]) / Span : 0.f;
		return FMath::Lerp(Points[Low], Points[High], Alpha);
	}

	void FTrail::Sample(const FVector& Current, float Back, FVector& OutLocation, FVector& OutDirection) const
	{
		OutLocation = PointAt(Current, Back);
		// Richtung geglaettet ueber +-1,5 m
		constexpr float Half = 150.f;
		const FVector Ahead = PointAt(Current, FMath::Max(0.f, Back - Half));
		const FVector Behind = PointAt(Current, Back + Half);
		OutDirection = (Ahead - Behind).GetSafeNormal2D();
	}

	FVector TrailSlot(const FTrail& Trail, const FVector& AnchorLocation, const FVector2D& Offset)
	{
		// Leistung: im Normalfall zwei Spurabfragen (Ort und Richtung), Kruemmung nur bei grossem Seitenabstand
		const float Depth = static_cast<float>(-Offset.X);
		const float Lateral = static_cast<float>(Offset.Y);
		const float AbsLateral = FMath::Abs(Lateral);
		// Querrichtung ueber eine Strecke >= doppelter Seitenabstand geglaettet: der Bogen fuer ein Seitenelement ist dann
		// weit genug, dass es nicht rueckwaerts laufen muss (Kurvenradius >= Seitenabstand)
		const float Window = FMath::Max(300.f, 2.f * AbsLateral);
		const float From = FMath::Max(0.f, Depth);
		const FVector Ahead = From > 0.f ? Trail.PointAt(AnchorLocation, From) : AnchorLocation;
		const FVector Behind = Trail.PointAt(AnchorLocation, From + Window);
		FVector Direction = (Ahead - Behind).GetSafeNormal2D();
		if (Direction.IsNearlyZero())
		{
			Direction = FVector::ForwardVector;
		}
		const FVector Right(-Direction.Y, Direction.X, 0.f);
		if (Depth <= 0.f)
		{
			return AnchorLocation + Direction * static_cast<float>(Offset.X) + Right * Lateral;
		}
		float Clamped = Lateral;
		if (AbsLateral > 300.f)
		{
			// Kruemmung ueber +-3 m: Richtungsaenderung -> Radius; Innenseite = Seite, zu der die Spur dreht
			constexpr float CurveWindow = 300.f;
			const FVector P0 = Trail.PointAt(AnchorLocation, Depth + CurveWindow);
			const FVector P1 = Trail.PointAt(AnchorLocation, FMath::Max(0.f, Depth - CurveWindow));
			const FVector D0 = (Ahead - P0).GetSafeNormal2D(), D1 = (P1 - Ahead).GetSafeNormal2D();
			const float Turn = FMath::Atan2(static_cast<float>(D0.X * D1.Y - D0.Y * D1.X), static_cast<float>(D0.X * D1.X + D0.Y * D1.Y)); // + = nach rechts
			if (FMath::Abs(Turn) > UE_KINDA_SMALL_NUMBER)
			{
				const float Radius = (2.f * CurveWindow) / FMath::Abs(Turn);
				const bool bInner = (Turn > 0.f) == (Lateral > 0.f);
				if (bInner && AbsLateral > 0.8f * Radius)
				{
					Clamped = FMath::Sign(Lateral) * 0.8f * Radius;
				}
			}
		}
		return Ahead + Right * Clamped;
	}
}
