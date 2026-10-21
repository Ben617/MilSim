#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilTerrainActor.generated.h"

struct FMilWorldHeightField;
class UProceduralMeshComponent;

// Gelaende aus einem Hoehenfeld (Kapitel W, W-M1, PLATZHALTER-Darstellung): ein prozedurales Netz mit Kollision
// (WorldStatic), damit Sichtlinien, Bodenabfragen und das Navmesh darauf arbeiten. Das Landscape der Engine kommt
// mit W-M3 (grosse Karte, World Partition); der Weltbauer arbeitet schon jetzt gegen dieselbe Weltbeschreibung.
UCLASS()
class MILSIMGAME_API AMilTerrainActor : public AActor
{
	GENERATED_BODY()

public:
	AMilTerrainActor();

	// Netz aus dem Hoehenfeld aufbauen; Origin ist die Suedwest-Ecke in Weltkoordinaten
	void BuildFrom(const FMilWorldHeightField& HeightField, const FVector2D& Origin);

	UPROPERTY(VisibleAnywhere, Category = "MilSim")
	TObjectPtr<UProceduralMeshComponent> Mesh;

	int32 NumVertices = 0;
	int32 NumSections = 0;

	// Hoechstzahl Stuetzstellen je Abschnitt und Achse (Leistung: ein Abschnitt je Kachel)
	static constexpr int32 SectionCells = 64;
};
