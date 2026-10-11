#include "MilCover.h"

namespace MilSim::Cover
{
	bool Protects(const FMilCoverPoint& Point, const FVector& Threat, float MinDot)
	{
		const FVector ToThreat = ((Threat - Point.Location) * FVector(1.f, 1.f, 0.f)).GetSafeNormal();
		return !ToThreat.IsNearlyZero() && FVector::DotProduct(ToThreat, Point.ProtectDirection) >= MinDot;
	}

	int32 ChooseCover(TConstArrayView<FMilCoverPoint> Points, TConstArrayView<int32> Candidates, TConstArrayView<uint8> Reserved,
		const FVector& UnitLocation, const FVector& Threat, float MaxDistance)
	{
		int32 Best = INDEX_NONE;
		float BestScore = TNumericLimits<float>::Max();
		for (const int32 Index : Candidates)
		{
			if (!Points.IsValidIndex(Index) || (Reserved.IsValidIndex(Index) && Reserved[Index]))
			{
				continue;
			}
			const FMilCoverPoint& Point = Points[Index];
			const float Distance = static_cast<float>(FVector::Dist2D(Point.Location, UnitLocation));
			if (Distance > MaxDistance || !Protects(Point, Threat))
			{
				continue;
			}
			const float Score = Distance * (Point.Height == EMilCoverHeight::High ? 0.8f : 1.f);
			if (Score < BestScore || (Score == BestScore && Index < Best))
			{
				Best = Index;
				BestScore = Score;
			}
		}
		return Best;
	}
}

FIntPoint FMilThreatMap::CellOf(const FVector& Location) const
{
	return FIntPoint(FMath::FloorToInt32(Location.X / CellSize), FMath::FloorToInt32(Location.Y / CellSize));
}

FVector FMilThreatMap::CellCenter(const FIntPoint& Cell) const
{
	return FVector((Cell.X + 0.5f) * CellSize, (Cell.Y + 0.5f) * CellSize, 0.f);
}

void FMilThreatMap::Add(const FVector& Location, float Amount)
{
	Cells.FindOrAdd(CellOf(Location)) += Amount;
}

void FMilThreatMap::Decay(float DecayPerSecond, float DeltaSeconds)
{
	const float Amount = DecayPerSecond * DeltaSeconds;
	for (auto It = Cells.CreateIterator(); It; ++It)
	{
		It.Value() -= Amount;
		if (It.Value() <= 0.f)
		{
			It.RemoveCurrent();
		}
	}
}

float FMilThreatMap::Sample(const FVector& Location) const
{
	return Cells.FindRef(CellOf(Location));
}

bool FMilThreatMap::ThreatCenter(const FVector& From, float Radius, FVector& OutCenter) const
{
	// Deterministisch: Zellen sortiert durchlaufen (TMap-Reihenfolge haengt von der Einfuegereihenfolge ab)
	TArray<FIntPoint> Keys;
	Cells.GetKeys(Keys);
	Keys.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X != B.X ? A.X < B.X : A.Y < B.Y; });
	FVector Sum = FVector::ZeroVector;
	double Weight = 0.0;
	for (const FIntPoint& Key : Keys)
	{
		const FVector Center = CellCenter(Key);
		if (FVector::DistSquared2D(Center, From) <= FMath::Square(static_cast<double>(Radius)))
		{
			const float Value = Cells.FindChecked(Key);
			Sum += Center * Value;
			Weight += Value;
		}
	}
	if (Weight <= 0.0)
	{
		return false;
	}
	OutCenter = Sum / Weight;
	return true;
}
