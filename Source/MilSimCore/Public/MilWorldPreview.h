#pragma once

#include "CoreMinimal.h"

class UMilWorldDescription;

// Vorschaubild einer Weltbeschreibung (Kapitel W, W-M4/W-M9): Draufsicht mit Schummerung aus dem Hoehenfeld, Farbe
// nach Untergrund, Strassen hell, Bauwerke als Punkte, Aufstellungsraeume und Ziele umrandet. Rein (keine Welt,
// keine Textur) - das Editor-Modul macht daraus ein Asset, das Menue eine Textur zur Laufzeit.
namespace MilSim::WorldPreview
{
	// Bild in Zeilen von oben (Norden) nach unten zeichnen; OutSizeY folgt dem Seitenverhaeltnis der Karte.
	MILSIMCORE_API void Render(const UMilWorldDescription& World, int32 SizeX, TArray<FColor>& OutPixels, int32& OutSizeY);

	// Ort im Bild -> Weltkoordinaten (Bildmitte eines Pixels); umgekehrt fuer den Karteneditor
	MILSIMCORE_API FVector2D ImageToWorld(const UMilWorldDescription& World, int32 SizeX, int32 SizeY, const FVector2D& Pixel);
}
