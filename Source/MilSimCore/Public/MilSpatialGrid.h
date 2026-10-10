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

	// Neuaufbau aus Positionen; gespeichert werden die Array-Indizes
	void Rebuild(TConstArrayView<FVector> Positions);
	void Reset();

	// Alle Indizes mit 2D-Abstand <= Radius, aufsteigend sortiert (deterministisch)
	void QueryRadius(const FVector& Center, float Radius, TArray<int32>& OutIndices) const;

	int32 NumCells() const { return Cells.Num(); }

private:
	FIntPoint CellOf(const FVector& Position) const;

	float CellSize = 2000.f;
	TMap<FIntPoint, TArray<int32>> Cells;
	TArray<FVector> CachedPositions;
};
