#pragma once

#include "CoreMinimal.h"
#include "MilBuildingLayout.h"

class UMilStructureDefinition;

// Bauteilsatz (Kapitel S, S-M1, PLATZHALTER-Geometrie): Ein Gebaeude entsteht nicht mehr als ein Quader, sondern aus
// einfachen Bauteilen - Wandstuecke, Bruestung und Sturz an den Oeffnungen, Geschossdecken, Innenwaende aus dem
// Grundriss (H2-M3), Treppe und Dach. Jedes Bauteil ist ein Quader mit Mitte, Groesse, Drehung und Werkstoff; die
// Darstellung setzt sie als Instanzen (ein Instanzsatz je Werkstoff). Keine fremden Modelle, keine Texturen.
//
// Die Zerlegung ist reine Rechnung ohne Actor und Welt - dadurch ist sie headless pruefbar
// (MilSim.Core.Structures3.Parts).
namespace MilSim::Parts
{
	// Werkstoff eines Bauteils; die Darstellung macht daraus Farbe und Rauheit (PLATZHALTER)
	enum class EMaterial : uint8
	{
		Plaster,	// Putz: Aussen- und Innenwaende
		Concrete,	// Beton: Geschossdecken, Flachdach, Treppe
		Brick,		// Ziegel: Satteldach
		Wood,		// Holz: Tuerblatt, Scheunenwand
		Earth,		// Erde: Erdwall (S-M6/S-M7)
		Sandbag,	// Sandsack (S-M6)
		Glass,		// dunkle Flaeche in der Oeffnung
		Count
	};

	// Wofuer das Bauteil steht (fuer Schnittansicht, Schaden und Tests)
	enum class EKind : uint8
	{
		Wall,			// Aussenwand
		InnerWall,		// Innenwand aus dem Grundriss
		Sill,			// Bruestung unter einem Fenster
		Lintel,			// Sturz ueber Fenster oder Tuer
		FloorSlab,		// Geschossdecke
		Roof,			// Dach
		Stair,			// Treppe
		Opening,		// Fuellung der Oeffnung (dunkle Scheibe, Tuerblatt)
		Rampart,		// Erdwall bzw. Sandsackreihe einer Stellung (S-M6)
		Embrasure,		// Schiessscharte eines Bunkers (S-M6)
		Count
	};

	struct FPart
	{
		FVector Center = FVector::ZeroVector;	// Mitte, relativ zur Mitte der Grundflaeche auf Hoehe 0 (cm)
		FVector Size = FVector::ZeroVector;		// Kantenlaengen (cm)
		float Yaw = 0.f;						// Drehung um die Hochachse (Grad)
		float Pitch = 0.f;						// Neigung um die Y-Achse (kippt die X-Kante; Treppe)
		EMaterial Material = EMaterial::Plaster;
		EKind Kind = EKind::Wall;
		int32 Floor = 0;						// Geschoss, zu dem das Bauteil gehoert (Dach: Floors)
		float Roll = 0.f;						// Neigung um die X-Achse (kippt die Y-Kante; Satteldach)
	};

	// Masse des Platzhaltersatzes (cm)
	constexpr float WallThickness = 25.f;
	constexpr float InnerWallThickness = 15.f;
	constexpr float SlabThickness = 20.f;
	constexpr float WindowWidth = 120.f;
	constexpr float WindowSill = 90.f;		// Unterkante ueber dem Geschossboden
	constexpr float WindowHeight = 130.f;
	constexpr float DoorWidth = 100.f;
	constexpr float DoorHeight = 210.f;
	constexpr float BreachWidth = 180.f;	// Mauerbruch (S-M3): breiter als eine Tuer, bis zum Boden
	constexpr float BreachHeight = 200.f;

	// Gebaeude in Bauteile zerlegen. Liefert nichts fuer Bauwerke ohne Geschosse (Mauer, Hecke, Bruecke - die bleiben
	// vorerst der einfache Quader). StandingFloors < 0 = alle Geschosse (sonst nur die unteren, nach einem Einsturz).
	MILSIMCORE_API void BuildBuilding(const UMilStructureDefinition& Definition, TArray<FPart>& OutParts, int32 StandingFloors = -1);

	// Wie oben, aber mit dem Zustand der Oeffnungen (S-M3): verbarrikadierte werden zugesetzt, Mauerbrueche sind
	// zusaetzliche, bodentiefe Luecken. Openings sind die Oeffnungen des Grundrisses und danach die Mauerbrueche,
	// States ist genauso lang (kuerzer = die fehlenden gelten als offen).
	MILSIMCORE_API void BuildBuildingWithStates(const UMilStructureDefinition& Definition, TConstArrayView<FMilBuildingOpening> Openings,
		TConstArrayView<EMilOpeningState> States, TArray<FPart>& OutParts, int32 StandingFloors = -1);

	// Stellung in Bauteile zerlegen (S-M6): Schuetzenloch, Graben, Sandsackstellung, MG-Stellung, Bunker und
	// Fahrzeugstellung bekommen Erdwall, Sandsaecke bzw. Betonkoerper mit Schiessscharte - nach der Frontrichtung
	// des Bauwerks ausgerichtet (lokal: +X ist vorn). Liefert nichts fuer Bauwerke, die keine Stellung sind.
	MILSIMCORE_API void BuildPosition(const UMilStructureDefinition& Definition, TArray<FPart>& OutParts);

	// Platzhalterfarbe je Werkstoff
	MILSIMCORE_API FLinearColor MaterialColor(EMaterial Material);
}
