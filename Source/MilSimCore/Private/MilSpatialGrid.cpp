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
	CellIndices.Reset();
	FineEntries.Reset();
	CoarseCells.Reset();
	CoarseIndices.Reset();
	CoarseEntries.Reset();
	NumGroups = 0;
	CachedPositions.Reset();
}

template <typename MapType>
void FMilSpatialGrid::SortAndIndex(TArray<FEntry>& Entries, TArray<int32>& OutIndices, MapType& OutRanges, bool bFullSort)
{
	// Erster Aufbau: vollstaendig sortieren; danach Einfuegesortierung (nach dem letzten Schritt fast sortiert -> nahezu linear)
	if (bFullSort)
	{
		Entries.Sort();
	}
	for (int32 i = 1; i < Entries.Num() && !bFullSort; ++i)
	{
		const FEntry Value = Entries[i];
		int32 j = i - 1;
		while (j >= 0 && Value < Entries[j])
		{
			Entries[j + 1] = Entries[j];
			--j;
		}
		Entries[j + 1] = Value;
	}
	OutIndices.SetNumUninitialized(Entries.Num());
	OutRanges.Reset();
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		OutIndices[i] = Entries[i].Index;
		if (i == 0 || Entries[i].Key != Entries[i - 1].Key)
		{
			OutRanges.Add(Entries[i].Key, FRange{ i, 1 });
		}
		else
		{
			++OutRanges.FindChecked(Entries[i].Key).Count;
		}
	}
}

void FMilSpatialGrid::Rebuild(TConstArrayView<FVector> Positions, TConstArrayView<uint8> Groups)
{
	CachedPositions = Positions;
	const int32 Num = Positions.Num();
	// Neue Anzahl: Reihenfolge neu (Indizes aufsteigend); sonst Reihenfolge des letzten Aufbaus behalten
	const bool bFresh = FineEntries.Num() != Num;
	if (bFresh)
	{
		FineEntries.SetNumUninitialized(Num);
		CoarseEntries.SetNumUninitialized(Num);
		for (int32 i = 0; i < Num; ++i)
		{
			FineEntries[i].Index = i;
			CoarseEntries[i].Index = i;
		}
	}
	NumGroups = 0;
	for (FEntry& Entry : FineEntries)
	{
		Entry.Key = PackCell(CellOf(Positions[Entry.Index]));
	}
	for (FEntry& Entry : CoarseEntries)
	{
		const int32 Group = Groups.IsValidIndex(Entry.Index) ? Groups[Entry.Index] : 0;
		NumGroups = FMath::Max(NumGroups, Group + 1);
		Entry.Key = PackCell(CoarseCellOf(Positions[Entry.Index]), Group);
	}
	SortAndIndex(FineEntries, CellIndices, Cells, bFresh);
	SortAndIndex(CoarseEntries, CoarseIndices, CoarseCells, bFresh);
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
	for (int32 Group = 0; Group < NumGroups; ++Group)
	{
		if (Group == ExcludeGroup)
		{
			continue;
		}
		for (int32 X = Min.X; X <= Max.X; ++X)
		{
			for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
			{
				if (const FRange* Cell = FindCoarse(FIntPoint(X, Y), Group))
				{
					for (int32 k = Cell->Start; k < Cell->Start + Cell->Count; ++k)
					{
						const int32 Index = CoarseIndices[k];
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
				const FRange* Cell = FindCell(Key);
				if (!Cell)
				{
					continue;
				}
				for (int32 k = Cell->Start; k < Cell->Start + Cell->Count; ++k)
				{
					const int32 Index = CellIndices[k];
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
			if (const FRange* Cell = FindCell(FIntPoint(X, Y)))
			{
				for (int32 k = Cell->Start; k < Cell->Start + Cell->Count; ++k)
				{
					const int32 Index = CellIndices[k];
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
