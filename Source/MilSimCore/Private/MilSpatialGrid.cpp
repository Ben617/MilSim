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
	FineDense = FDense();
	CoarseDense = FDense();
}

void FMilSpatialGrid::SortAndIndex(TArray<FEntry>& Entries, TArray<int32>& OutIndices, FCellMap& OutRanges, FDense& OutDense, bool bFullSort)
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
	// Rechteck der belegten Zellen (ueber alle Gruppen)
	FIntPoint Min(MAX_int32, MAX_int32), Max(MIN_int32, MIN_int32);
	int32 Groups = 0;
	for (int32 i = 0; i < Entries.Num(); ++i)
	{
		OutIndices[i] = Entries[i].Index;
		if (i == 0 || Entries[i].Key != Entries[i - 1].Key)
		{
			const int64 Key = Entries[i].Key;
			Min.X = FMath::Min(Min.X, UnpackX(Key)); Max.X = FMath::Max(Max.X, UnpackX(Key));
			Min.Y = FMath::Min(Min.Y, UnpackY(Key)); Max.Y = FMath::Max(Max.Y, UnpackY(Key));
			Groups = FMath::Max(Groups, UnpackGroup(Key) + 1);
		}
	}
	// Alte Belegung leeren (nur die benutzten Plaetze)
	for (const int32 Slot : OutDense.Used)
	{
		OutDense.Slots[Slot] = FRange();
	}
	OutDense.Used.Reset();
	OutRanges.Reset();
	const int64 W = Entries.Num() > 0 ? static_cast<int64>(Max.X) - Min.X + 1 : 0;
	const int64 H = Entries.Num() > 0 ? static_cast<int64>(Max.Y) - Min.Y + 1 : 0;
	OutDense.bActive = Entries.Num() > 0 && W * H * Groups <= MaxDenseSlots;
	if (OutDense.bActive)
	{
		OutDense.Min = Min;
		OutDense.W = static_cast<int32>(W);
		OutDense.H = static_cast<int32>(H);
		OutDense.Groups = Groups;
		if (OutDense.Slots.Num() < W * H * Groups)
		{
			OutDense.Slots.SetNumZeroed(static_cast<int32>(W * H * Groups));
		}
	}
	// Bereiche je Zelle: Laeufe gleicher Schluessel in der sortierten Folge
	for (int32 i = 0; i < Entries.Num();)
	{
		const int64 Key = Entries[i].Key;
		int32 End = i + 1;
		while (End < Entries.Num() && Entries[End].Key == Key)
		{
			++End;
		}
		const FRange Range{ i, End - i };
		if (OutDense.bActive)
		{
			const int32 Slot = (UnpackGroup(Key) * OutDense.W + (UnpackX(Key) - Min.X)) * OutDense.H + (UnpackY(Key) - Min.Y);
			OutDense.Slots[Slot] = Range;
			OutDense.Used.Add(Slot);
		}
		else
		{
			OutRanges.Add(Key, Range);
		}
		i = End;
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
	SortAndIndex(FineEntries, CellIndices, Cells, FineDense, bFresh);
	SortAndIndex(CoarseEntries, CoarseIndices, CoarseCells, CoarseDense, bFresh);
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
	const double LengthSq = Length * Length;
	const double MarginSq = FMath::Square(static_cast<double>(FMath::Max(0.f, Margin)));

	// Grundlast (2026-11-24): alle Zellen im Rechteck um die Strecke (+Margin); eine Zelle zaehlt, wenn ihre Mitte
	// naeher als Margin + halbe Zelldiagonale an der Strecke liegt - das schliesst jede Zelle ein, die einen Punkt
	// naeher als Margin enthalten kann. Ersetzt die Abtastung mit Besuchsmenge; die Treffer sind dieselben.
	const float Reach = FMath::Max(0.f, Margin);
	const FIntPoint Min = CellOf(FVector(FMath::Min(A2.X, B2.X) - Reach, FMath::Min(A2.Y, B2.Y) - Reach, 0.f));
	const FIntPoint Max = CellOf(FVector(FMath::Max(A2.X, B2.X) + Reach, FMath::Max(A2.Y, B2.Y) + Reach, 0.f));
	const double CellReachSq = FMath::Square(static_cast<double>(Reach) + CellSize * UE_SQRT_2 * 0.5 + 1.0);
	auto DistSqToSegment = [&](const FVector2D& Q)
	{
		const double T = LengthSq > UE_KINDA_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(Q - A2, Delta) / LengthSq, 0.0, 1.0) : 0.0;
		return FVector2D::DistSquared(Q, A2 + Delta * T);
	};
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			const FRange* Cell = FindCell(FIntPoint(X, Y));
			if (!Cell)
			{
				continue;
			}
			const FVector2D CellCenter((X + 0.5) * CellSize, (Y + 0.5) * CellSize);
			if (DistSqToSegment(CellCenter) > CellReachSq)
			{
				continue;
			}
			for (int32 k = Cell->Start; k < Cell->Start + Cell->Count; ++k)
			{
				const int32 Index = CellIndices[k];
				if (DistSqToSegment(FVector2D(CachedPositions[Index])) <= MarginSq)
				{
					OutIndices.Add(Index);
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
