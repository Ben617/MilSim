#pragma once

#include "CoreMinimal.h"

// Einfaches 2D-Hash-Raster ueber Einheitenindizes (XY-Ebene). Wird pro Simulationsschritt neu aufgebaut
// und beantwortet Nachbarschaftsabfragen (Zielsuche, Treffertests, spaeter Ausweichen/Wahrnehmung).
// Phase 3: Ersatz/Ergaenzung durch Mass-eigene Raumstrukturen moeglich; die Abfrage-Schnittstelle bleibt.
class MILSIMCORE_API FMilSpatialGrid
{
public:
	explicit FMilSpatialGrid(float InCellSize = 2000.f);

	void SetCellSize(float InCellSize);
	float GetCellSize() const { return CellSize; }

	// Grobe Zellgroesse fuer Fernabfragen je Gruppe (QueryRadiusInGroups), Standard 100 m
	void SetCoarseCellSize(float InCellSize);
	float GetCoarseCellSize() const { return CoarseCellSize; }

	// Neuaufbau aus Positionen; gespeichert werden die Array-Indizes. Groups (optional, je Index, z. B. Fraktion):
	// zusaetzlich grobes Raster je Gruppe fuer Fernabfragen.
	void Rebuild(TConstArrayView<FVector> Positions, TConstArrayView<uint8> Groups = {});
	void Reset();

	// Alle Indizes mit 2D-Abstand <= Radius, aufsteigend sortiert (deterministisch)
	void QueryRadius(const FVector& Center, float Radius, TArray<int32>& OutIndices) const;

	// Wie QueryRadius, aber ueber das grobe Raster und nur Gruppen != ExcludeGroup (z. B. nur Gegner): wenige
	// Zellabfragen auch bei grossem Radius (P3-M6). Ohne Gruppen beim Rebuild: alle Indizes gelten als Gruppe 0.
	void QueryRadiusInGroups(const FVector& Center, float Radius, int32 ExcludeGroup, TArray<int32>& OutIndices) const;

	// Alle Indizes mit 2D-Abstand zur Strecke A-B <= Margin, aufsteigend sortiert (Zellen entlang der Strecke statt
	// Kreis um die Mitte, P3-M6)
	void QuerySegment(const FVector& A, const FVector& B, float Margin, TArray<int32>& OutIndices) const;

	int32 NumCells() const { return FineDense.bActive ? FineDense.Used.Num() : Cells.Num(); }
	int32 Num() const { return CachedPositions.Num(); }
	// Positionen des letzten Aufbaus (z. B. fuer ein feineres Raster aus denselben Punkten)
	TConstArrayView<FVector> GetPositions() const { return CachedPositions; }	// Zahl der eingetragenen Punkte (P6-M7)

private:
	FIntPoint CellOf(const FVector& Position) const;
	FIntPoint CoarseCellOf(const FVector& Position) const;

	// Flache Speicherung (Kapitel Leistung, L-M3): Indizes nach (Zelle, Index) sortiert, je Zelle ein Bereich.
	// Die Sortierung vom letzten Neuaufbau wird uebernommen und nur nachsortiert (Einheiten bewegen sich je Schritt wenig).
	struct FRange
	{
		int32 Start = 0;
		int32 Count = 0;
	};
	struct FEntry
	{
		int64 Key = 0;		// (Gruppe,) Zelle
		int32 Index = 0;
		bool operator<(const FEntry& Other) const { return Key != Other.Key ? Key < Other.Key : Index < Other.Index; }
	};
	static int64 PackCell(const FIntPoint& Cell, int32 Group = 0)
	{
		return (static_cast<int64>(Group) << 52) | ((static_cast<int64>(Cell.X) & 0x3FFFFFF) << 26) | (static_cast<int64>(Cell.Y) & 0x3FFFFFF);
	}
	static int32 UnpackX(int64 Key) { return static_cast<int32>(((Key >> 26) & 0x3FFFFFF) ^ 0x2000000) - 0x2000000; }
	static int32 UnpackY(int64 Key) { return static_cast<int32>((Key & 0x3FFFFFF) ^ 0x2000000) - 0x2000000; }
	static int32 UnpackGroup(int64 Key) { return static_cast<int32>(Key >> 52); }

	// Grundlast (2026-11-24): dichte Zelltabelle ueber das Rechteck der belegten Zellen (je Gruppe), statt je Abfrage
	// und Zelle eine Hash-Suche. Nur, solange das Rechteck hoechstens MaxDenseSlots Zellen hat (weit verstreute
	// Einheiten auf grossen Karten) - sonst bleibt die Hash-Tabelle. Leere Zellen haben Count 0.
	struct FDense
	{
		FIntPoint Min = FIntPoint::ZeroValue;
		int32 W = 0;
		int32 H = 0;
		int32 Groups = 0;
		bool bActive = false;
		TArray<FRange> Slots;
		TArray<int32> Used;		// belegte Plaetze, damit der naechste Aufbau nur diese leert
		const FRange* Find(const FIntPoint& Cell, int32 Group) const
		{
			const int32 X = Cell.X - Min.X, Y = Cell.Y - Min.Y;
			if (X < 0 || Y < 0 || X >= W || Y >= H || Group < 0 || Group >= Groups)
			{
				return nullptr;
			}
			const FRange& Range = Slots[(Group * W + X) * H + Y];
			return Range.Count > 0 ? &Range : nullptr;
		}
	};
	static constexpr int64 MaxDenseSlots = 1 << 18;

	// Eintraege mit neuen Schluesseln versehen und (fast sortiert) nachsortieren; Bereiche je Zelle in die dichte
	// Tabelle oder die Map
	struct FCellKeyFuncs;
	using FCellMap = TMap<int64, FRange, FDefaultSetAllocator, FCellKeyFuncs>;
	static void SortAndIndex(TArray<FEntry>& Entries, TArray<int32>& OutIndices, FCellMap& OutRanges, FDense& OutDense, bool bFullSort);
	const FRange* FindCell(const FIntPoint& Cell) const { return FineDense.bActive ? FineDense.Find(Cell, 0) : Cells.Find(PackCell(Cell)); }
	const FRange* FindCoarse(const FIntPoint& Cell, int32 Group) const
	{
		return CoarseDense.bActive ? CoarseDense.Find(Cell, Group) : CoarseCells.Find(PackCell(Cell, Group));
	}

	// Gut gemischter Hash fuer die gepackten Zellschluessel (der Standard-Hash fuer int64 verteilt benachbarte Zellen schlecht)
	struct FCellKeyFuncs : TDefaultMapHashableKeyFuncs<int64, FRange, false>
	{
		static uint32 GetKeyHash(int64 Key)
		{
			uint64 X = static_cast<uint64>(Key);
			X ^= X >> 33; X *= 0xff51afd7ed558ccdULL; X ^= X >> 33; X *= 0xc4ceb9fe1a85ec53ULL; X ^= X >> 33;
			return static_cast<uint32>(X);
		}
	};
	using FCellMap = TMap<int64, FRange, FDefaultSetAllocator, FCellKeyFuncs>;
	float CellSize = 2000.f;
	float CoarseCellSize = 10000.f;
	FCellMap Cells;
	TArray<int32> CellIndices;
	TArray<FEntry> FineEntries;
	// Grob je Gruppe: Schluessel enthaelt die Gruppe
	FCellMap CoarseCells;
	TArray<int32> CoarseIndices;
	TArray<FEntry> CoarseEntries;
	int32 NumGroups = 0;
	TArray<FVector> CachedPositions;
	FDense FineDense;
	FDense CoarseDense;
};
