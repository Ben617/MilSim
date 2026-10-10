#include "MilSpatialGrid.h"

FMilSpatialGrid::FMilSpatialGrid(float InCellSize)
{
	SetCellSize(InCellSize);
}

void FMilSpatialGrid::SetCellSize(float InCellSize)
{
	CellSize = FMath::Max(1.f, InCellSize);
	Reset();
}

FIntPoint FMilSpatialGrid::CellOf(const FVector& Position) const
{
	return FIntPoint(FMath::FloorToInt32(Position.X / CellSize), FMath::FloorToInt32(Position.Y / CellSize));
}

void FMilSpatialGrid::Reset()
{
	Cells.Reset();
	CachedPositions.Reset();
}

void FMilSpatialGrid::Rebuild(TConstArrayView<FVector> Positions)
{
	// Zellen behalten ihren Speicher; leere Zellen werden entfernt
	for (TPair<FIntPoint, TArray<int32>>& Pair : Cells)
	{
		Pair.Value.Reset();
	}
	CachedPositions = Positions;
	for (int32 Index = 0; Index < Positions.Num(); ++Index)
	{
		Cells.FindOrAdd(CellOf(Positions[Index])).Add(Index);
	}
	for (auto It = Cells.CreateIterator(); It; ++It)
	{
		if (It.Value().IsEmpty())
		{
			It.RemoveCurrent();
		}
	}
}

void FMilSpatialGrid::QueryRadius(const FVector& Center, float Radius, TArray<int32>& OutIndices) const
{
	OutIndices.Reset();
	if (Radius < 0.f)
	{
		return;
	}
	const FIntPoint Min = CellOf(Center - FVector(Radius, Radius, 0.f));
	const FIntPoint Max = CellOf(Center + FVector(Radius, Radius, 0.f));
	const double RadiusSq = FMath::Square(static_cast<double>(Radius));

	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			if (const TArray<int32>* Cell = Cells.Find(FIntPoint(X, Y)))
			{
				for (const int32 Index : *Cell)
				{
					if (FVector::DistSquared2D(CachedPositions[Index], Center) <= RadiusSq)
					{
						OutIndices.Add(Index);
					}
				}
			}
		}
	}
	OutIndices.Sort();
}
