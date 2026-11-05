#pragma once

#include "CoreMinimal.h"
#include "MilMinimap.h"

// Lagekarte (Kapitel ST, ST-M6): die Abbildung der Vollbildkarte, rein und testbar.
//
// Sie benutzt dieselbe Abbildung wie die Minimap (`MilSim::Minimap::FLayout`, Welt +X nach oben, Welt +Y nach
// rechts) - nur mit einem **Ausschnitt**: Zoom und Mittelpunkt. Zoom 1 zeigt die ganze Karte, hoehere Werte
// einen Teil davon. Der Ausschnitt bleibt immer innerhalb der Karte, damit nicht ins Leere geschoben wird.
namespace MilSim::SituationMap
{
	// Ebene der Zeichen: nicht an die Kamerahoehe gebunden, sondern waehlbar (Konzept Paragraph 7)
	enum class ELevel : uint8 { Squad = 0, Platoon, Company, Battalion, Count };

	MILSIMCORE_API const TCHAR* EchelonTagName(ELevel Level);
	MILSIMCORE_API const TCHAR* LevelName(ELevel Level);
	// Ebene um Delta verschieben, an den Enden anschlagend (kein Umlauf)
	MILSIMCORE_API ELevel StepLevel(ELevel Level, int32 Delta);

	// Ansicht: Mittelpunkt in der Welt (cm) und Zoomstufe
	struct MILSIMCORE_API FView
	{
		FVector2D Center = FVector2D::ZeroVector;
		float Zoom = 1.f;

		static constexpr float MinZoom = 1.f;	// ganze Karte
		static constexpr float MaxZoom = 16.f;
		static constexpr float ZoomStep = 1.25f;	// je Mausradstufe

		// Sichtbarer Ausschnitt; immer innerhalb von World (bei Zoom 1 genau World)
		FBox2D Visible(const FBox2D& World) const;
		// Zoom begrenzen und den Mittelpunkt so ruecken, dass der Ausschnitt in der Karte liegt
		void Clamp(const FBox2D& World);
		// Verschieben um einen Bruchteil des sichtbaren Ausschnitts (Tastatur: -1 .. 1 je Achse,
		// X = nach rechts auf dem Bildschirm = Welt +Y, Y = nach oben = Welt +X)
		void Pan(const FBox2D& World, const FVector2D& Fraction);
	};

	// Vollbild-Abbildung: der sichtbare Ausschnitt mittig im Bild, Seitenverhaeltnis der Welt gewahrt
	MILSIMCORE_API MilSim::Minimap::FLayout MakeLayout(const FBox2D& World, const FView& View,
		const FVector2D& Viewport, float Margin);

	// Zoomen auf einen Bildpunkt (Mausrad): der Weltpunkt unter dem Zeiger bleibt an seiner Stelle.
	// `Steps` ist die Mausradstufe (positiv = naeher heran).
	MILSIMCORE_API void ZoomAt(FView& View, const FBox2D& World, const MilSim::Minimap::FLayout& Layout,
		const FVector2D& Screen, float Steps);

	// Das Zeichen, das einem Bildpunkt am naechsten liegt (Pixelradius), INDEX_NONE wenn keines in Reichweite.
	// `Locations` sind die Weltorte der Zeichen in der Reihenfolge der Liste.
	MILSIMCORE_API int32 FindSymbolAt(const MilSim::Minimap::FLayout& Layout, TConstArrayView<FVector> Locations,
		const FVector2D& Screen, float RadiusPixels);
}
