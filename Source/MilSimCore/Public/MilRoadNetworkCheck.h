#pragma once

#include "CoreMinimal.h"

class UMilWorldDescription;
struct FMilWorldRoad;

// N-4 / FK-5 (docs/CONCEPT_FIX_CROSSINGS.md §3, S5/S6): Prüfung eines Straßennetzes in einer Weltbeschreibung - reine
// Daten, ohne Spielwelt. Liefert Kennzahlen, an denen sich "sinnlose Führung" und "Fehler" messen lassen.
namespace MilSim::RoadNetwork
{
	struct FFinding
	{
		FString Kind;		// Sackgasse, Wasser ohne Brücke, Gebäude, Zacke, Umweg
		FVector2D Location = FVector2D::ZeroVector;
		float Value = 0.f;	// je Art: Länge (m), Winkel (Grad), Faktor
	};

	struct FReport
	{
		int32 Roads = 0;
		float LengthKm = 0.f;
		// S5 Sackgassen: Enden, die an keine Straße, keinen Ort (Gebäude in der Nähe) und keinen Kartenrand stoßen
		int32 DeadEnds = 0;
		int32 DeadEndsAtWater = 0;		// davon kurz vor Wasser (Ufer ohne Brücke)
		// S5 Querung ohne Brücke/Furt: Länge über Wasser (m)
		float UnbridgedWaterMeters = 0.f;
		int32 UnbridgedCrossings = 0;
		// S6 Straße durch Gebäude: Zahl der Gebäude, deren Grundriss eine Straße schneidet
		int32 BuildingsOnRoad = 0;
		int32 ObstaclesOnRoad = 0;		// Hecken, Mauern (ohne Geschosse, mindestens 2 m hoch)
		// S5 Doppelführung: Länge (m), auf der eine Straße nah und parallel neben einer anderen läuft
		float ParallelMeters = 0.f;
		// S6 Zacken: kurze Abschnitte mit scharfem Knick
		int32 Zigzags = 0;
		// Zahl der getrennten Teilnetze (mindestens 200 m Strasse); 1 = alles verbunden
		int32 Networks = 0;
		// S5 Umweg zwischen Orten über das Netz: Mittel und Größtwert (Straßenweg / Luftlinie), unerreichbare Paare
		int32 Towns = 0;
		int32 TownPairs = 0;
		float MeanDetour = 0.f;
		float MaxDetour = 0.f;
		int32 LongDetours = 0;			// Faktor über LongDetourFactor
		int32 UnconnectedPairs = 0;
		TArray<FFinding> Findings;		// je Befund eine Zeile (Ort in Weltkoordinaten)
	};

	// Schwellen (PLATZHALTER, nach den ersten Messungen festzulegen)
	inline constexpr float JoinCm = 1500.f;				// Ende gilt als angeschlossen, wenn eine andere Straße so nah ist
	inline constexpr float EdgeCm = 10000.f;			// Ende am Kartenrand
	inline constexpr float TownReachCm = 15000.f;		// Ende in einem Ort (Gebäude so nah)
	inline constexpr float CrossingReachCm = 4000.f;	// Brücke/Furt deckt Wasser so weit ab
	inline constexpr float ParallelCm = 5000.f;			// nah parallel
	inline constexpr float ParallelDegrees = 20.f;
	inline constexpr float ZigzagDegrees = 70.f;
	inline constexpr float ZigzagSegmentCm = 4000.f;
	inline constexpr float TownCellCm = 25000.f;		// Gebäude-Cluster
	inline constexpr int32 TownMinBuildings = 6;
	inline constexpr float TownPairMaxCm = 500000.f;	// nur Orte bis 5 km Luftlinie vergleichen
	inline constexpr float LongDetourFactor = 2.5f;

	MILSIMCORE_API FReport Analyze(const UMilWorldDescription& World);
	// Halbe Breite einer Strasse (eigene Breite oder Vorgabe der Klasse); der Weltbauer haelt damit Haeuser frei
	MILSIMCORE_API float HalfWidthOf(const FMilWorldRoad& Road);
	MILSIMCORE_API FString Summary(const FReport& Report);
}
