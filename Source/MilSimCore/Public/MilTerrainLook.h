#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class UMilWorldDescription;

// Kapitel LA (Landschaftsgrafik, docs/CONCEPT_LANDSCAPE.md): Aussehen des Gelaendes als reine Rechnung.
//
// Nur Darstellung: Die Simulation liest weiter den Untergrund der Flaechenkarte. Alles haengt nur vom Weltort ab
// (nicht von der Kachel), damit Kachelgrenzen unsichtbar bleiben.
namespace MilSim::TerrainLook
{
	// Glattes Wertrauschen in [0, 1] (Gitter Scale cm, Hermite-Interpolation), reproduzierbar ueber Seed
	MILSIMCORE_API float Noise(const FVector2D& World, float Scale, uint32 Seed);

	// Feldschlag am Ort (LA-M1): Schlaege ~150 x 90 m in einem um 17 Grad gedrehten Raster; je Schlag eine Frucht
	// (0 gepfluegt, 1 Getreide, 2 gruene Saat, 3 Raps, 4 Stoppel) und eine Reihenrichtung. RandCm: Abstand zum
	// naechsten Schlagrand (dort steht ein Grasstreifen).
	struct FFieldParcel
	{
		int32 Crop = 0;
		bool bRowsAcross = false;
		float RandCm = 0.f;
		float Along = 0.f;		// Lage entlang der Reihen (cm), fuer Fahrspuren
	};
	MILSIMCORE_API FFieldParcel FieldParcelAt(const FVector2D& World);

	// Farbe eines Geländepunkts aus Untergrund und Nachbarschaft:
	//   Surface: Untergrund am Punkt; WaterDistanceCm: Abstand zum naechsten Wasser (gross = keins in der Naehe);
	//   ForestDistanceCm: Abstand zum naechsten Wald.
	// Alpha = Naesse (0 trocken .. 255 nass, fuer die Rauheit im Material).
	MILSIMCORE_API FColor ColorAt(const FGameplayTag& Surface, const FVector2D& World, float WaterDistanceCm, float ForestDistanceCm);

	// Wie oben, die Abstaende werden aus der Weltbeschreibung bestimmt (Ringe zu 4, 8, 12 m in acht Richtungen)
	MILSIMCORE_API FColor ColorAt(const UMilWorldDescription& World, const FVector2D& At);

	// Breite des Uferbands (cm): bis hierher ist der Boden am Wasser feucht und dunkel
	constexpr float ShoreBandCm = 1000.f;

	// Wasserflaeche (LA-M3): Farbe nach Tiefe (cm) - flach braeunlich-gruen, tief dunkelblau; Alpha = Fliessen (0
	// stehend, 255 Fluss)
	MILSIMCORE_API FColor WaterColor(float DepthCm, bool bFlowing);
}
