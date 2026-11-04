#pragma once

#include "CoreMinimal.h"
#include "MilCover.h"
#include "MilStructureSlot.h"

class UMilStructureDefinition;

// Deckungspunkte eines Bauwerks (KA-M2). Vorher entstanden Deckungspunkte nur an statischen Meshes im Freien:
// Gebaeude mit Geschossen lieferten keinen einzigen (UMilEngineeringSubsystem::RegisterStructure legte Punkte
// nur fuer Feldbefestigungen an, weil FMilCoverPoint kein Geschoss kannte). Hier entstehen sie aus den Plaetzen
// aller Geschosse und aus den Aussenwaenden. Rein, deterministisch, ohne Welt - die Projektion der Gelaendepunkte
// auf das Navmesh bleibt Sache des Spielmoduls.
namespace MilSim::Cover
{
	// Deckungswerte der Platzarten (Platzhalter in Zahlen, einheitlich an einer Stelle; Gewichte der Bewertung
	// kommen in KA-M6 in ein Data Asset):
	// - Fenster: Bruestung deckt den Koerper bis zur Brust, im Schussfeld bleibt ein Drittel frei;
	// - Tuer: deckt schlechter, breiteres Schussfeld;
	// - innen und Keller: aus Richtung der Wand nicht beschiessbar;
	// - Dach: Erhoehung ohne Deckung, nur liegend deckt die Attika;
	// - offene Stellung (Graben, Schuetzenloch): deckt kniend gut.
	constexpr float WindowExposure = 0.35f;
	constexpr float DoorExposure = 0.55f;
	constexpr float InteriorExposure = 0.f;
	constexpr float RoofExposure = 0.9f;
	constexpr float OpenExposure = 0.3f;
	// Aussenwand: wer dort kniet, ist gegen Feuer von jenseits der Wand praktisch gedeckt (nur die Kante bleibt)
	constexpr float WallExposure = 0.1f;
	constexpr float WallSpacing = 200.f;	// Abstand der Punkte entlang der Wand
	constexpr float WallOffset = 100.f;		// Abstand der Punkte vor der Wand
	// Ab dieser Bauwerkshoehe deckt die Wand auch stehend
	constexpr float HighCoverHeight = 160.f;

	// Deckungspunkt eines Platzes (Floor und Art bestimmen Hoehe, Exposure und Schussfeld)
	MILSIMCORE_API FMilCoverPoint PointForSlot(const FMilStructureSlot& Slot, const FVector& Center, float YawDegrees,
		float FloorHeight, int32 StructureIndex);

	// Punkte entlang der vier Aussenwaende des (gedrehten) Grundrisses, WallOffset vor der Wand,
	// Schutzrichtung zur Wand hin. Geschoss 0, Hoehe nach TotalHeight.
	MILSIMCORE_API void AppendWallPoints(const FVector& Center, float YawDegrees, const FVector2D& HalfExtent,
		float TotalHeight, int32 StructureIndex, TArray<FMilCoverPoint>& Out);

	// Alle Deckungspunkte eines Bauwerks: Plaetze (alle Geschosse) und Aussenwaende.
	// bWalls = false fuer Bauwerke, die keine Wand haben (Graben, Minenfeld, Bruecke).
	MILSIMCORE_API void AppendStructurePoints(const UMilStructureDefinition& Definition, const FVector& Center, float YawDegrees,
		int32 StructureIndex, TArray<FMilCoverPoint>& Out);
}
