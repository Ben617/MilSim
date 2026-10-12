#pragma once

#include "CoreMinimal.h"

// Minimap (Darstellung): Abbildung Welt (XY-Rechteck) <-> Bildschirm (Rechteck unten links, Seitenverhaeltnis der Welt).
// Ausrichtung wie die Kamera in Grundstellung (Blick nach +X): Welt +X -> Bildschirm oben, Welt +Y -> Bildschirm rechts.
namespace MilSim::Minimap
{
	struct FLayout
	{
		FBox2D World = FBox2D(ForceInit);			// sichtbarer Weltausschnitt (cm)
		FVector2D Origin = FVector2D::ZeroVector;	// linke obere Ecke auf dem Bildschirm (Pixel)
		FVector2D Size = FVector2D::ZeroVector;		// Groesse auf dem Bildschirm (Pixel): Breite ~ Welt-Y, Hoehe ~ Welt-X

		bool IsValid() const { return World.bIsValid && Size.X > 1.f && Size.Y > 1.f; }

		bool Contains(const FVector2D& Screen) const
		{
			return Screen.X >= Origin.X && Screen.Y >= Origin.Y && Screen.X <= Origin.X + Size.X && Screen.Y <= Origin.Y + Size.Y;
		}

		FVector2D WorldToScreen(const FVector& Point) const
		{
			const FVector2D Extent = World.GetSize();
			const double AlphaRight = (Point.Y - World.Min.Y) / FMath::Max(1.0, Extent.Y);
			const double AlphaUp = (Point.X - World.Min.X) / FMath::Max(1.0, Extent.X);
			return FVector2D(Origin.X + AlphaRight * Size.X, Origin.Y + (1.0 - AlphaUp) * Size.Y);
		}

		// Bildschirm -> Weltpunkt (Z = 0), auf den Ausschnitt begrenzt
		FVector ScreenToWorld(const FVector2D& Screen) const
		{
			const double AlphaRight = FMath::Clamp((Screen.X - Origin.X) / FMath::Max(1.0, Size.X), 0.0, 1.0);
			const double AlphaUp = 1.0 - FMath::Clamp((Screen.Y - Origin.Y) / FMath::Max(1.0, Size.Y), 0.0, 1.0);
			const FVector2D Extent = World.GetSize();
			return FVector(World.Min.X + AlphaUp * Extent.X, World.Min.Y + AlphaRight * Extent.Y, 0.0);
		}

		// Weltlaenge (cm) in Pixel
		float WorldToPixels(float Length) const
		{
			return static_cast<float>(Length * Size.X / FMath::Max(1.0, World.GetSize().Y));
		}
	};

	// Unten links mit Rand Margin; laengste Seite MaxSize Pixel, Seitenverhaeltnis der Welt
	inline FLayout MakeLayout(const FBox2D& World, const FVector2D& Viewport, float MaxSize, float Margin)
	{
		FLayout Layout;
		Layout.World = World;
		if (!World.bIsValid)
		{
			return Layout;
		}
		const FVector2D Extent = World.GetSize();
		const double Scale = MaxSize / FMath::Max(1.0, FMath::Max(Extent.X, Extent.Y));
		Layout.Size = FVector2D(Extent.Y * Scale, Extent.X * Scale);
		Layout.Origin = FVector2D(Margin, Viewport.Y - Margin - Layout.Size.Y);
		return Layout;
	}
}
