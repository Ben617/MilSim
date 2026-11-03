#pragma once

#include "CoreMinimal.h"
#include "MilStructureSlot.h"
#include "MilBuildingLayout.generated.h"

// Gebaeudegenerator (Kapitel H2, H2-M3): aus wenigen Parametern (Grundriss, Geschosse, Eingaenge, Raumgroesse, Fensterabstand) entstehen
// Raeume je Geschoss, Tueren zwischen Raeumen und nach aussen, ein Treppenhaus, Fenster- und Tueroeffnungen und die Plaetze. Der Grundriss
// ist die Grundlage fuer begehbare Gebaeude (Raumgraph, H2-M4), Raeumen Raum fuer Raum (H2-M5) und Brand (H2-M6). Rein, testbar.

// Parameter des Generators (je Gebaeudetyp im UMilStructureDefinition)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBuildingParams
{
	GENERATED_BODY()

	// Zielgroesse eines Raums (Raster je Geschoss); Halle = ein Raum je Geschoss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "200", Units = "Centimeters"))
	float RoomSize = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	bool bOpenPlan = false;

	// Fenster etwa alle WindowSpacing je Wand, hoechstens MaxWindowsPerFloor je Geschoss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "100", Units = "Centimeters"))
	float WindowSpacing = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0"))
	int32 MaxWindowsPerFloor = 12;

	// Innenplaetze je Geschoss (verteilt auf die Raeume), Dachplaetze (Flachdach; > 0 = Treppe aufs Dach)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0"))
	int32 InteriorPerFloor = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "0"))
	int32 RoofSlots = 0;
};

// Raum (Rechteck relativ zum Mittelpunkt des Gebaeudes, X vorn)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBuildingRoom
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 Floor = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FVector2D Min = FVector2D::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FVector2D Max = FVector2D::ZeroVector;

	// Treppenhaus: verbunden mit dem Treppenhaus der Geschosse darueber und darunter
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	bool bStairwell = false;

	FVector2D Center() const { return (Min + Max) * 0.5f; }
	bool Contains(const FVector2D& P) const { return P.X >= Min.X && P.X <= Max.X && P.Y >= Min.Y && P.Y <= Max.Y; }
	double Area() const { return (Max.X - Min.X) * (Max.Y - Min.Y); }
};

// Tuer zwischen zwei Raeumen desselben Geschosses (RoomB = INDEX_NONE: nach aussen, Eingang)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBuildingDoor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 RoomA = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 RoomB = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FVector2D Position = FVector2D::ZeroVector;
};

// Treppe zwischen zwei uebereinanderliegenden Treppenhaus-Raeumen (UpperRoom = INDEX_NONE: aufs Dach)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBuildingStair
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 LowerRoom = INDEX_NONE;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 UpperRoom = INDEX_NONE;
};

// Zustand einer Oeffnung (S-M3)
UENUM(BlueprintType)
enum class EMilOpeningState : uint8
{
	Open,			// offen: Sicht, Schuss und Durchstieg
	Closed,			// Tuer zu: sperrt Sicht und Schuss, Durchgang kostet Zeit
	Barricaded,		// verbarrikadiert (Pionierarbeit): sperrt alles, Schutz wie Wand
	Breached		// Mauerbruch: dauerhaft offen, breiter als ein Fenster
};

// Oeffnung in einer Aussenwand (Fenster bzw. Tuer) - Darstellung und spaeter Sicht/Schuss durch Oeffnungen
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBuildingOpening
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	int32 Floor = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	FVector2D Position = FVector2D::ZeroVector;

	// Blickrichtung nach aussen (Grad)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	float Yaw = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	EMilSlotKind Kind = EMilSlotKind::Window;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBuildingLayout
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FMilBuildingRoom> Rooms;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FMilBuildingDoor> Doors;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FMilBuildingStair> Stairs;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FMilBuildingOpening> Openings;

	// Plaetze (Fenster, Tueren, innen, Dach) wie bisher von Hand bzw. vom Inhaltsskript erzeugt
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FMilStructureSlot> Slots;

	int32 Floors = 0;

	// Raum des Geschosses am Ort (relativ), INDEX_NONE = keiner
	int32 RoomAt(int32 Floor, const FVector2D& Point) const;
	// Nachbarraeume (ueber Tueren und Treppen); Eingangsraeume haben eine Tuer mit RoomB = INDEX_NONE
	void GetNeighbors(int32 Room, TArray<int32>& Out) const;
	bool IsEntranceRoom(int32 Room) const;
};

namespace MilSim::Building
{
	// Abstand des Platzes von der Oeffnung, nach **innen** gemessen (Spieltest-Befund S4-3, 2026-11-03:
	// "die Soldaten gehen durch Waende und stehen dann ausserhalb"). Vorher lagen Fenster- und Tuerplaetze
	// 40 bzw. 60 cm vor der Aussenwand - der Besetzer stand also im Freien, und die Richtung war obendrein
	// falsch: Verschoben wurde entlang der Verbindung Mitte-Oeffnung, nicht entlang der Wandnormalen.
	constexpr float WindowInset = 40.f;
	constexpr float DoorInset = 60.f;

	MILSIMCORE_API void Generate(const FVector2D& HalfExtent, int32 Floors, TConstArrayView<FVector2D> Entrances, const FMilBuildingParams& Params,
		FMilBuildingLayout& Out);
	// Gueltig: Raeume decken je Geschoss den Grundriss ohne Ueberlappung, jeder Raum vom Eingang erreichbar, Treppenhaus je Geschoss,
	// Oeffnungen auf den Aussenwaenden, Plaetze im bzw. am Grundriss
	MILSIMCORE_API bool Validate(const FMilBuildingLayout& Layout, const FVector2D& HalfExtent, FString* OutError = nullptr);
	// Raumfolge von From nach To ueber Tueren und Treppen (Breitensuche, wenigste Raeume); From und To enthalten
	MILSIMCORE_API bool FindRoomPath(const FMilBuildingLayout& Layout, int32 From, int32 To, TArray<int32>& OutRooms);
}
