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

void FMilSpatialGrid::SetCoarseCellSize(float InCellSize)
{
	CoarseCellSize = FMath::Max(1.f, InCellSize);
	Reset();
}

FIntPoint FMilSpatialGrid::CoarseCellOf(const FVector& Position) const
{
	return FIntPoint(FMath::FloorToInt32(Position.X / CoarseCellSize), FMath::FloorToInt32(Position.Y / CoarseCellSize));
}

FIntPoint FMilSpatialGrid::CellOf(const FVector& Position) const
{
	return FIntPoint(FMath::FloorToInt32(Position.X / CellSize), FMath::FloorToInt32(Position.Y / CellSize));
}

void FMilSpatialGrid::Reset()
{
	Cells.Reset();
	CoarseCells.Reset();
	CachedPositions.Reset();
}

void FMilSpatialGrid::Rebuild(TConstArrayView<FVector> Positions, TConstArrayView<uint8> Groups)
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

	// Grobes Raster je Gruppe
	for (TMap<FIntPoint, TArray<int32>>& GroupCells : CoarseCells)
	{
		for (TPair<FIntPoint, TArray<int32>>& Pair : GroupCells)
		{
			Pair.Value.Reset();
		}
	}
	for (int32 Index = 0; Index < Positions.Num(); ++Index)
	{
		const int32 Group = Groups.IsValidIndex(Index) ? Groups[Index] : 0;
		if (CoarseCells.Num() <= Group)
		{
			CoarseCells.SetNum(Group + 1);
		}
		CoarseCells[Group].FindOrAdd(CoarseCellOf(Positions[Index])).Add(Index);
	}
	for (TMap<FIntPoint, TArray<int32>>& GroupCells : CoarseCells)
	{
		for (auto It = GroupCells.CreateIterator(); It; ++It)
		{
			if (It.Value().IsEmpty())
			{
				It.RemoveCurrent();
			}
		}
	}
}

void FMilSpatialGrid::QueryRadiusInGroups(const FVector& Center, float Radius, int32 ExcludeGroup, TArray<int32>& OutIndices) const
{
	OutIndices.Reset();
	if (Radius < 0.f)
	{
		return;
	}
	const FIntPoint Min = CoarseCellOf(Center - FVector(Radius, Radius, 0.f));
	const FIntPoint Max = CoarseCellOf(Center + FVector(Radius, Radius, 0.f));
	const double RadiusSq = FMath::Square(static_cast<double>(Radius));
	for (int32 Group = 0; Group < CoarseCells.Num(); ++Group)
	{
		if (Group == ExcludeGroup || CoarseCells[Group].IsEmpty())
		{
			continue;
		}
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
			{
				if (const TArray<int32>* Cell = CoarseCells[Group].Find(FIntPoint(X, Y)))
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
	}
	OutIndices.Sort();
}

void FMilSpatialGrid::QuerySegment(const FVector& A, const FVector& B, float Margin, TArray<int32>& OutIndices) const
{
	OutIndices.Reset();
	const FVector2D A2(A), B2(B);
	const FVector2D Delta = B2 - A2;
	const double Length = Delta.Size();
	const double MarginSq = FMath::Square(static_cast<double>(FMath::Max(0.f, Margin)));

	// Zellen entlang der Strecke: Abtastung mit halber Zellgroesse, je Abtastpunkt das Kaestchen +-(Margin + halbe
	// Zelle) -> deckt alle Zellen ab, die naeher als Margin an der Strecke liegen
	TSet<FIntPoint, DefaultKeyFuncs<FIntPoint>, TInlineSetAllocator<64>> Visited;
	const int32 Samples = FMath::Max(1, FMath::CeilToInt32(Length / (CellSize * 0.5)));
	const float Reach = Margin + CellSize * 0.5f;
	for (int32 s = 0; s <= Samples; ++s)
	{
		const FVector2D P = A2 + Delta * (static_cast<double>(s) / Samples);
		const FIntPoint Min = CellOf(FVector(P.X - Reach, P.Y - Reach, 0.f));
		const FIntPoint Max = CellOf(FVector(P.X + Reach, P.Y + Reach, 0.f));
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
			{
				const FIntPoint Key(X, Y);
				if (Visited.Contains(Key))
				{
					continue;
				}
				Visited.Add(Key);
				const TArray<int32>* Cell = Cells.Find(Key);
				if (!Cell)
				{
					continue;
				}
				for (const int32 Index : *Cell)
				{
					// Abstand Punkt-Strecke (2D)
					const FVector2D Q(CachedPositions[Index]);
					const double T = Length > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(Q - A2, Delta) / (Length * Length), 0.0, 1.0) : 0.0;
					if (FVector2D::DistSquared(Q, A2 + Delta * T) <= MarginSq)
					{
						OutIndices.Add(Index);
					}
				}
			}
		}
	}
	OutIndices.Sort();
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
