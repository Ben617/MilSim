#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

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
	MILSIMCORE_API FVector2D WorldToImage(const UMilWorldDescription& World, int32 SizeX, int32 SizeY, const FVector2D& WorldCm);

	// Kapitel KE (KE-M2): Bildausschnitt fuer Zoomen und Verschieben. MinCm ist die Suedwestecke in Weltkoordinaten
	// (cm), SizeCm die Groesse des Ausschnitts; das Bild hat Norden oben.
	struct FView
	{
		FVector2D MinCm = FVector2D::ZeroVector;
		FVector2D SizeCm = FVector2D::ZeroVector;
	};
	// Ganze Karte
	MILSIMCORE_API FView FullView(const UMilWorldDescription& World);
	// Ausschnitt mit Vergroesserung Zoom (>= 1) um Center, so verschoben, dass er ganz auf der Karte liegt
	MILSIMCORE_API FView MakeView(const UMilWorldDescription& World, const FVector2D& CenterCm, double Zoom);
	// Ausschnitt so vergroessern, dass der Weltort Anchor an derselben Bildstelle bleibt (Mausrad um den Mauszeiger)
	MILSIMCORE_API FView ZoomViewAt(const UMilWorldDescription& World, const FView& View, const FVector2D& AnchorCm, double NewZoom);
	MILSIMCORE_API FVector2D ImageToWorldView(const FView& View, int32 SizeX, int32 SizeY, const FVector2D& Pixel);
	MILSIMCORE_API FVector2D WorldToImageView(const FView& View, int32 SizeX, int32 SizeY, const FVector2D& WorldCm);
	// Ausschnitt zeichnen (SizeX x SizeY); Render zeichnet die ganze Karte ueber diese Funktion
	MILSIMCORE_API void RenderView(const UMilWorldDescription& World, const FView& View, int32 SizeX, int32 SizeY, TArray<FColor>& OutPixels);

	// Kapitel KE (KE-M1): Bildbreite, bei der die laengere Bildseite LongSide Pixel hat (Seitenverhaeltnis der Karte)
	MILSIMCORE_API int32 SizeXForLongSide(const UMilWorldDescription& World, int32 LongSide);

	// Farbe eines Untergrunds (MilSim.Surface.*): dieselbe Tafel fuer Vorschaubild, Gelaende und Minimap
	MILSIMCORE_API FColor SurfaceColor(const FGameplayTag& Surface);
	// Wie SurfaceColor, aber ortsabhaengig: der Acker bekommt braun-graue Streifen (Ackerfurchen).
	// World ist der Ort in Weltkoordinaten (cm).
	MILSIMCORE_API FColor SurfaceColorAt(const FGameplayTag& Surface, const FVector2D& World);
}
