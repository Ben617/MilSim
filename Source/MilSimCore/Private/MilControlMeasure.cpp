#include "MilControlMeasure.h"

namespace MilSim::ControlMeasures
{
	int32 RequiredPoints(EMilControlMeasureType Type)
	{
		return Type == EMilControlMeasureType::PhaseLine || Type == EMilControlMeasureType::Boundary ? 2 : 1;
	}

	float DefaultSize(EMilControlMeasureType Type)
	{
		switch (Type)
		{
		case EMilControlMeasureType::Boundary: return 20000.f;	// 200 m breit
		case EMilControlMeasureType::Objective: return 7500.f;	// 75 m Radius
		case EMilControlMeasureType::Assembly: return 10000.f;
		case EMilControlMeasureType::Rally: return 1500.f;
		default: return 0.f;
		}
	}

	FVector2D Center(const FMilControlMeasure& Measure)
	{
		if (Measure.Points.Num() >= 2)
		{
			return (Measure.Points[0] + Measure.Points[1]) * 0.5f;
		}
		return Measure.Points.IsEmpty() ? FVector2D::ZeroVector : Measure.Points[0];
	}

	void Outline(const FMilControlMeasure& Measure, TArray<FVector2D>& OutPoints)
	{
		OutPoints.Reset();
		if (Measure.Points.IsEmpty())
		{
			return;
		}
		switch (Measure.Type)
		{
		case EMilControlMeasureType::PhaseLine:
			OutPoints = Measure.Points;
			return;
		case EMilControlMeasureType::Boundary:
		{
			if (Measure.Points.Num() < 2)
			{
				return;
			}
			const FVector2D Axis = (Measure.Points[1] - Measure.Points[0]).GetSafeNormal();
			const FVector2D Side(-Axis.Y, Axis.X);
			const float Half = Measure.Size * 0.5f;
			OutPoints = { Measure.Points[0] + Side * Half, Measure.Points[1] + Side * Half, Measure.Points[1] - Side * Half, Measure.Points[0] - Side * Half,
				Measure.Points[0] + Side * Half };
			return;
		}
		default:
		{
			constexpr int32 Segments = 16;
			for (int32 k = 0; k <= Segments; ++k)
			{
				const float Angle = 2.f * UE_PI * k / Segments;
				OutPoints.Add(Measure.Points[0] + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Measure.Size);
			}
			return;
		}
		}
	}

	bool Contains(const FMilControlMeasure& Measure, const FVector2D& Point)
	{
		if (Measure.Points.IsEmpty() || Measure.Type == EMilControlMeasureType::PhaseLine)
		{
			return false;
		}
		if (Measure.Type == EMilControlMeasureType::Boundary)
		{
			if (Measure.Points.Num() < 2)
			{
				return false;
			}
			const FVector2D AB = Measure.Points[1] - Measure.Points[0];
			const double Length = AB.Size();
			if (Length < UE_SMALL_NUMBER)
			{
				return false;
			}
			const FVector2D Axis = AB / Length;
			const FVector2D Rel = Point - Measure.Points[0];
			const double Along = FVector2D::DotProduct(Rel, Axis);
			const double Across = FVector2D::CrossProduct(Axis, Rel);
			return Along >= 0.0 && Along <= Length && FMath::Abs(Across) <= Measure.Size * 0.5f;
		}
		return FVector2D::DistSquared(Point, Measure.Points[0]) <= FMath::Square(static_cast<double>(Measure.Size));
	}

	float SignedSide(const FMilControlMeasure& Measure, const FVector2D& Point)
	{
		if (Measure.Points.Num() < 2)
		{
			return 0.f;
		}
		return static_cast<float>(FVector2D::CrossProduct(Measure.Points[1] - Measure.Points[0], Point - Measure.Points[0]));
	}

	float Distance(const FMilControlMeasure& Measure, const FVector2D& Point)
	{
		if (Measure.Points.IsEmpty())
		{
			return TNumericLimits<float>::Max();
		}
		if (Measure.Points.Num() >= 2)
		{
			const FVector P = FMath::ClosestPointOnSegment(FVector(Point, 0.f), FVector(Measure.Points[0], 0.f), FVector(Measure.Points[1], 0.f));
			return static_cast<float>(FVector2D::Distance(FVector2D(P), Point));
		}
		return FMath::Max(0.f, static_cast<float>(FVector2D::Distance(Point, Measure.Points[0])) - Measure.Size);
	}

	FVector2D LanePoint(const FMilControlMeasure& Boundary, float AlongFraction, int32 Lane, int32 Lanes)
	{
		if (Boundary.Points.Num() < 2 || Lanes <= 0)
		{
			return Center(Boundary);
		}
		const FVector2D AB = Boundary.Points[1] - Boundary.Points[0];
		const FVector2D Axis = AB.GetSafeNormal();
		const FVector2D Right(-Axis.Y, Axis.X); // UE: X vorn, Y rechts
		// Teilstreifen gleich breit, Mitte des Teilstreifens (Lane 0 links, wie die Zerlegung links -> rechts)
		const float Offset = Boundary.Size * ((Lane + 0.5f) / Lanes - 0.5f);
		return Boundary.Points[0] + AB * FMath::Clamp(AlongFraction, 0.f, 1.f) + Right * Offset;
	}

	FString DefaultName(EMilControlMeasureType Type, int32 Number)
	{
		static const TCHAR* Colors[] = { TEXT("BLAU"), TEXT("ROT"), TEXT("GRUEN"), TEXT("GELB"), TEXT("WEISS"), TEXT("SCHWARZ"), TEXT("ORANGE"), TEXT("BRAUN") };
		switch (Type)
		{
		case EMilControlMeasureType::PhaseLine: return FString::Printf(TEXT("PL %s"), Colors[FMath::Max(0, Number - 1) % UE_ARRAY_COUNT(Colors)]);
		case EMilControlMeasureType::Boundary: return FString::Printf(TEXT("STREIFEN %d"), Number);
		case EMilControlMeasureType::Objective: return FString::Printf(TEXT("ZIEL %d"), Number);
		case EMilControlMeasureType::Assembly: return FString::Printf(TEXT("VR %d"), Number);
		default: return FString::Printf(TEXT("SP %d"), Number);
		}
	}
}
