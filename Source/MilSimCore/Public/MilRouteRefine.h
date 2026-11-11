#pragma once

#include "CoreMinimal.h"

// Fernweg unterwegs verfeinern (2026-11-10).
//
// Ueber lange Strecken plant das Spiel grob ueber ein 200-m-Raster (Wasser, Steigung, Strassen). Das Raster kennt
// keine Gebaeude, Hecken oder schmalen Baeche, und seine Wegpunkte wurden bisher in gerader Linie abgelaufen. Das
// Navmesh kennt alles das, liegt aber nur um die Einheiten (Rufer). Darum wird der Grobweg **unterwegs** Stueck
// fuer Stueck gegen das Navmesh geprueft: frei -> bleibt; versperrt -> der Navmesh-Weg wird eingesetzt; noch kein
// Navmesh -> spaeter noch einmal.
//
// Hier steht nur die Buchfuehrung auf der Wegpunktliste (rein, ohne Engine-Navigation, damit sie testbar ist).
// Die Abfrage selbst kommt als Funktion von aussen.
namespace MilSim::Route
{
	enum class ELeg : uint8
	{
		Clear,		// die Gerade ist auf dem Navmesh frei
		Detour,		// versperrt, aber es gibt einen Weg: OutPoints (ohne den Startpunkt, endet am Ziel des Abschnitts)
		Unknown		// kein Navmesh an einem Ende, kein vollstaendiger Weg - spaeter erneut pruefen
	};

	struct FRefineParams
	{
		float Lookahead = 25000.f;		// so weit voraus soll der Weg geprueft sein
		float MaxLeg = 15000.f;			// laengere Abschnitte werden geteilt (das Navmesh reicht nicht beliebig weit)
		int32 MaxQueries = 3;			// Abfragen je Aufruf
	};

	using FLegQuery = TFunctionRef<ELeg(const FVector& From, const FVector& To, TArray<FVector>& OutPoints)>;

	// Ein Aufruf prueft die naechsten ungeprueften Abschnitte. RefinedUpTo ist der Index des ersten noch nicht
	// geprueften Wegpunkts (INDEX_NONE = kein Grobweg, nichts zu tun) und wird fortgeschrieben; ist alles geprueft,
	// wird er INDEX_NONE. Liefert die Zahl der Abschnitte, an denen die Wegpunktliste geaendert wurde.
	MILSIMCORE_API int32 Refine(const FVector& Location, TArray<FVector>& Waypoints, int32 NextWaypoint, int32& RefinedUpTo,
		const FRefineParams& Params, FLegQuery Query);
}
