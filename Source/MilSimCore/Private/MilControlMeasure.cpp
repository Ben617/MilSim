#include "MilControlMeasure.h"

namespace MilSim::ControlMeasures
{
	int32 RequiredPoints(EMilControlMeasureType Type)
	{
		switch (Type)
		{
		case EMilControlMeasureType::PhaseLine:
		case EMilControlMeasureType::Boundary:
		case EMilControlMeasureType::AttackArrow:
		case EMilControlMeasureType::MainAttack:
		case EMilControlMeasureType::DefenceLine:
			return 2;	// Linie bzw. Achse; Pfeile duerfen weitere Zwischenpunkte haben
		default:
			return 1;	// Kreise
		}
	}

	float DefaultSize(EMilControlMeasureType Type)
	{
		switch (Type)
		{
		case EMilControlMeasureType::Boundary: return 20000.f;	// 200 m breit
		case EMilControlMeasureType::Objective: return 7500.f;	// 75 m Radius
		case EMilControlMeasureType::Assembly: return 10000.f;
		case EMilControlMeasureType::Rally: return 1500.f;
		case EMilControlMeasureType::AttackArrow: return 6000.f;	// 60 m breiter Pfeil
		case EMilControlMeasureType::MainAttack: return 15000.f;	// Hauptstoss: 150 m
		case EMilControlMeasureType::DefenceLine: return 3000.f;	// Zinnen alle 30 m
		default: return 0.f;
		}
	}

	FVector2D Center(const FMilControlMeasure& Measure)
	{
		if (Measure.Points.Num() > 2)
		{
			// Linienzug (Pfeil mit Zwischenpunkten): der Punkt auf halber Laenge
			double Total = 0.0;
			for (int32 k = 0; k + 1 < Measure.Points.Num(); ++k)
			{
				Total += FVector2D::Distance(Measure.Points[k], Measure.Points[k + 1]);
			}
			double Walked = 0.0;
			for (int32 k = 0; k + 1 < Measure.Points.Num(); ++k)
			{
				const double Step = FVector2D::Distance(Measure.Points[k], Measure.Points[k + 1]);
				if (Walked + Step >= Total * 0.5)
				{
					const double Alpha = Step > UE_SMALL_NUMBER ? (Total * 0.5 - Walked) / Step : 0.0;
					return FMath::Lerp(Measure.Points[k], Measure.Points[k + 1], Alpha);
				}
				Walked += Step;
			}
		}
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
		case EMilControlMeasureType::AttackArrow:
		case EMilControlMeasureType::MainAttack:
		{
			// Pfeil: Schaft entlang des Linienzugs, Spitze am letzten Punkt. Umriss als geschlossener Zug -
			// erst die eine Seite hin, dann die Spitze, dann die andere Seite zurueck.
			if (Measure.Points.Num() < 2)
			{
				return;
			}
			const float Half = FMath::Max(100.f, Measure.Size * 0.5f);
			const int32 Last = Measure.Points.Num() - 1;
			const FVector2D Tip = Measure.Points[Last];
			const FVector2D InDir = (Tip - Measure.Points[Last - 1]).GetSafeNormal();
			// Spitze nicht laenger als die Haelfte des letzten Stuecks, damit kurze Pfeile nicht umklappen
			const float HeadLength = FMath::Min(Measure.Size,
				static_cast<float>(FVector2D::Distance(Tip, Measure.Points[Last - 1])) * 0.5f);
			const FVector2D Base = Tip - InDir * HeadLength;
			auto SideAt = [&Measure](int32 Index)
			{
				const int32 A = FMath::Min(Index, Measure.Points.Num() - 2);
				const FVector2D Dir = (Measure.Points[A + 1] - Measure.Points[A]).GetSafeNormal();
				return FVector2D(-Dir.Y, Dir.X);
			};
			for (int32 k = 0; k < Last; ++k)
			{
				OutPoints.Add(Measure.Points[k] + SideAt(k) * Half);
			}
			const FVector2D HeadSide(-InDir.Y, InDir.X);
			OutPoints.Add(Base + HeadSide * Half);
			OutPoints.Add(Base + HeadSide * Measure.Size);
			OutPoints.Add(Tip);
			OutPoints.Add(Base - HeadSide * Measure.Size);
			OutPoints.Add(Base - HeadSide * Half);
			for (int32 k = Last - 1; k >= 0; --k)
			{
				OutPoints.Add(Measure.Points[k] - SideAt(k) * Half);
			}
			OutPoints.Add(Measure.Points[0] + SideAt(0) * Half);	// geschlossen
			return;
		}
		case EMilControlMeasureType::DefenceLine:
		{
			// Stellung: Linie mit Zinnen (Zacken) zur Feindseite - rechts der Zeichenrichtung (UE: +Y bei
			// Achse +X). Size ist der Abstand der Zacken und ihre Hoehe.
			if (Measure.Points.Num() < 2)
			{
				return;
			}
			const float Step = FMath::Max(500.f, Measure.Size);
			for (int32 k = 0; k + 1 < Measure.Points.Num(); ++k)
			{
				const FVector2D A = Measure.Points[k], B = Measure.Points[k + 1];
				const double Length = FVector2D::Distance(A, B);
				const FVector2D Dir = (B - A).GetSafeNormal();
				const FVector2D Side(-Dir.Y, Dir.X);
				const int32 Teeth = FMath::Max(1, FMath::FloorToInt(Length / Step));
				OutPoints.Add(A);
				for (int32 t = 0; t < Teeth; ++t)
				{
					const FVector2D From = A + Dir * (Length * t / Teeth);
					const FVector2D To = A + Dir * (Length * (t + 1) / Teeth);
					OutPoints.Add((From + To) * 0.5 + Side * Step * 0.5f);	// Zacke nach vorn
					OutPoints.Add(To);
				}
			}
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
		if (Measure.Points.IsEmpty() || Measure.Type == EMilControlMeasureType::PhaseLine
			|| Measure.Type == EMilControlMeasureType::DefenceLine)
		{
			return false;	// Linien umschliessen keine Flaeche
		}
		if (Measure.Type == EMilControlMeasureType::Boundary || Measure.Type == EMilControlMeasureType::AttackArrow
			|| Measure.Type == EMilControlMeasureType::MainAttack)
		{
			if (Measure.Points.Num() < 2)
			{
				return false;
			}
			// Je Abschnitt des Linienzugs (Streifen und Phasenlinie haben nur einen)
			for (int32 k = 0; k + 1 < Measure.Points.Num(); ++k)
			{
				const FVector2D AB = Measure.Points[k + 1] - Measure.Points[k];
				const double Length = AB.Size();
				if (Length < UE_SMALL_NUMBER)
				{
					continue;
				}
				const FVector2D Axis = AB / Length;
				const FVector2D Rel = Point - Measure.Points[k];
				const double Along = FVector2D::DotProduct(Rel, Axis);
				const double Across = FVector2D::CrossProduct(Axis, Rel);
				if (Along >= 0.0 && Along <= Length && FMath::Abs(Across) <= Measure.Size * 0.5f)
				{
					return true;
				}
			}
			return false;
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
			float Best = TNumericLimits<float>::Max();
			for (int32 k = 0; k + 1 < Measure.Points.Num(); ++k)
			{
				const FVector P = FMath::ClosestPointOnSegment(FVector(Point, 0.f), FVector(Measure.Points[k], 0.f),
					FVector(Measure.Points[k + 1], 0.f));
				Best = FMath::Min(Best, static_cast<float>(FVector2D::Distance(FVector2D(P), Point)));
			}
			return Best;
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
		case EMilControlMeasureType::AttackArrow: return FString::Printf(TEXT("ANGRIFF %d"), Number);
		case EMilControlMeasureType::MainAttack: return FString::Printf(TEXT("HAUPTSTOSS %d"), Number);
		case EMilControlMeasureType::DefenceLine: return FString::Printf(TEXT("STELLUNG %d"), Number);
		default: return FString::Printf(TEXT("SP %d"), Number);
		}
	}
}
