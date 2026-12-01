#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

// Spieltest 2026-11-14 (K7-4): Grabennetz. Ein gezeichneter Graben wird nicht mehr aus festen 3-m-Modellen mit
// Ueberstand und festen Eckstuecken zusammengesetzt (an Knicken ueberlappten Bretter, Waelle und Sandsaecke), sondern
// als durchgehendes Netz entlang der Zeichnung erzeugt: Querschnitt (Sohle, verschalte Waende, Brust- und Rueckenwehr,
// beim tiefen Graben Schuetzenauftritt) wird ueber die Linie gezogen, an jedem Knick mit Gehrung. Jeder Abschnitt
// (Bauwerk der Simulation) erzeugt sein Stueck [S0, S1] der Linie - aneinandergesetzt ergibt das ein lueckenloses Netz,
// und Bau, Schaden, Abzweige und Ueberbauen bleiben je Abschnitt. Reine Geometrie ohne Engine-Abhaengigkeiten (Test).
namespace MilSim::TrenchMesh
{
	// Querschnitt (cm, Hoehen relativ zum Gelaende)
	struct FProfile
	{
		float Depth = 180.f;		// Sohle unter Gelaende
		float PitHalf = 60.f;		// halbe lichte Breite (Grube)
		float FrontOuter = 180.f;	// Brustwehr reicht bis (Abstand von der Achse)
		float FrontHeight = 50.f;
		float RearOuter = 150.f;	// Rueckenwehr
		float RearHeight = 30.f;
		bool bDeep = false;			// Schuetzenauftritt und Sandsaecke auf der Brustwehr
	};

	struct FOpening
	{
		float S = 0.f;		// Mitte der Oeffnung (Bogenlaenge)
		int32 Side = 1;		// +1 Front (Brustwehr), -1 hinten
		float Half = 68.f;	// halbe Breite
	};

	// Linie der Grabenmitte (Weltpunkte, Z beliebig) mit Bogenlaenge
	struct MILSIMCORE_API FLine
	{
		TArray<FVector> Points;
		float FrontSign = 1.f;		// +1: Front links der Laufrichtung, -1 rechts
		TArray<float> Arc;
		// Benutzer 2026-12-01: Abzweige anderer Grabenlinien (Oeffnung in der Wand an der Bogenlaenge, je Stueck
		// beim Zeichnen beruecksichtigt)
		TArray<FOpening> Branches;
		void Finish();				// Bogenlaengen aus Points
		float Length() const { return Arc.IsEmpty() ? 0.f : Arc.Last(); }
		// Bogenlaenge des naechsten Linienpunkts (2D)
		float Project(const FVector& P) const;
		// Ort (2D, Z = 0) und Richtung zur Front an der Bogenlaenge; Scale > 1 an Knicken (Gehrung)
		void Frame(float S, FVector2D& OutPosition, FVector2D& OutTangent, FVector2D& OutFront, float& OutScale) const;
	};

	struct FMesh
	{
		TArray<FVector> Positions;
		TArray<FVector> Normals;
		TArray<FLinearColor> Colors;
		TArray<int32> Triangles;
		int32 NumTriangles() const { return Triangles.Num() / 3; }
	};

	struct FRect
	{
		FVector2D Center = FVector2D::ZeroVector;
		float Yaw = 0.f;
		FVector2D Half = FVector2D::ZeroVector;
	};

	// Stueck [S0, S1] des Grabens; bEndAtS0/S1: dort eine Stirnwand (offenes Linienende). Ground liefert die
	// Gelaendehoehe an einem Punkt (Z der Stuetzstellen).
	MILSIMCORE_API void BuildSlice(const FLine& Line, float S0, float S1, const FProfile& Profile, TConstArrayView<FOpening> Openings,
		bool bEndAtS0, bool bEndAtS1, TFunctionRef<float(const FVector2D&)> Ground, FMesh& Out);

	// Grube des Stuecks fuer die Grabmaske: kurze gedrehte Rechtecke entlang der Linie (bedecken auch die Knicke)
	MILSIMCORE_API void PitRects(const FLine& Line, float S0, float S1, float PitHalf, TArray<FRect>& Out);

	// Farben (wie die Bauwerksmodelle, linear)
	inline const FLinearColor EarthCut(0.24f, 0.19f, 0.13f);
	inline const FLinearColor Earth(0.13f, 0.10f, 0.07f);
	inline const FLinearColor Earth2(0.16f, 0.13f, 0.09f);
	inline const FLinearColor Plank(0.34f, 0.25f, 0.16f);
	inline const FLinearColor Wood(0.22f, 0.15f, 0.09f);
	inline const FLinearColor Wood2(0.17f, 0.11f, 0.07f);
	inline const FLinearColor Sand(0.33f, 0.28f, 0.18f);
}
