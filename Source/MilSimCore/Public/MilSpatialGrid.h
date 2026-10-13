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

	int32 NumCells() const { return Cells.Num(); }
	int32 Num() const { return CachedPositions.Num(); }	// Zahl der eingetragenen Punkte (P6-M7)

private:
	FIntPoint CellOf(const FVector& Position) const;
	FIntPoint CoarseCellOf(const FVector& Position) const;

	float CellSize = 2000.f;
	float CoarseCellSize = 10000.f;
	TMap<FIntPoint, TArray<int32>> Cells;
	// Je Gruppe: grobe Zelle -> Indizes
	TArray<TMap<FIntPoint, TArray<int32>>> CoarseCells;
	TArray<FVector> CachedPositions;
};
