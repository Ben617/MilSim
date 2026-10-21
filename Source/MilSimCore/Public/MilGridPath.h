#pragma once

#include "CoreMinimal.h"

// Rasterbasierte Wegsuche (P5-M6, Wasser-Navigation fuer Boote): A* mit 8 Nachbarn auf einem Zellraster, Passierbarkeit
// ueber Rueckruf, Suche begrenzt (MaxNodes). Ergebnis geglaettet (Abkuerzungen, wenn die gerade Linie frei ist).
namespace MilSim::GridPath
{
	// Zellen von Start bis Goal (inkl. beider); false, wenn kein Weg innerhalb MaxNodes
	MILSIMCORE_API bool FindPath(const FIntPoint& Start, const FIntPoint& Goal, TFunctionRef<bool(const FIntPoint&)> Passable,
		int32 MaxNodes, TArray<FIntPoint>& OutCells);

	// Wie FindPath, aber mit Kosten je Zelle (W-M3, Fernwegplanung): Cost liefert die Kosten eines Schrittes in diese
	// Zelle (1 = normal, groesser = teurer); Werte <= 0 bedeuten unpassierbar. Die Schaetzung bleibt die Octile-Distanz
	// (nie teurer als der billigste Schritt), die Suche ist damit zulaessig und deterministisch.
	MILSIMCORE_API bool FindPathWeighted(const FIntPoint& Start, const FIntPoint& Goal, TFunctionRef<float(const FIntPoint&)> Cost,
		int32 MaxNodes, TArray<FIntPoint>& OutCells);

	// Gerade Linie zwischen zwei Zellen ueber passierbare Zellen (Rasterlinie, ohne Eckenschneiden)
	MILSIMCORE_API bool IsLineClear(const FIntPoint& A, const FIntPoint& B, TFunctionRef<bool(const FIntPoint&)> Passable);

	// Weg glaetten: nur Zellen behalten, zwischen denen die gerade Linie frei ist
	MILSIMCORE_API void Smooth(TArray<FIntPoint>& InOutCells, TFunctionRef<bool(const FIntPoint&)> Passable);

	// Naechste passierbare Zelle im Umkreis (Ringe bis MaxRadius); false, wenn keine
	MILSIMCORE_API bool FindNearestPassable(const FIntPoint& From, int32 MaxRadius, TFunctionRef<bool(const FIntPoint&)> Passable, FIntPoint& OutCell);
}
