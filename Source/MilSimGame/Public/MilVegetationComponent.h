#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GameplayTagContainer.h"
#include "MilVegetation.h"
#include "MilVegetationComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMilVisualSubsystem;
class UMilWorldDescription;

// Pflanzen einer Gelaendekachel: je Zeichengruppe eine Instanzkomponente
USTRUCT()
struct FMilVegetationTile
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Components;

	int32 Plants = 0;
	FVector2D Min = FVector2D::ZeroVector;
	FVector2D Max = FVector2D::ZeroVector;
	// Fusspunkte der Pflanzen (Tests und Fehlersuche)
	TArray<FVector> Locations;
};

// Vegetation aus der Landnutzung (GR-M5) - die Darstellung zu MilSim::Vegetation::Scatter.
//
// Haengt am Gelaende-Actor und folgt seinen **nahen** Kacheln: Wird eine Kachel voll aufgebaut, bekommt sie ihre
// Pflanzen; wird sie grob oder abgebaut, verliert sie sie. Ferne Kacheln tragen keine Vegetation - ihr Netz nimmt
// nur jede vierte Stuetzstelle, Baeume darauf stuenden in der Luft oder im Boden.
//
// Nur Darstellung: keine Kollision, kein Einfluss auf Navigation oder Sichtlinien. Die Simulation liest weiter den
// Untergrund (Wald tarnt und bremst), nicht die Baeume. So aendert die Grafikstufe nie das Gefecht.
//
// Gezeichnet wird ueber den Austauschpunkt (UMilVisualSubsystem): fuehrt der Satz eine Teileliste (Platzhalter 2.0:
// Stamm und Krone), entsteht je Zeichengruppe (Form, Farbgruppe) eine Instanzkomponente je Kachel; fuehrt er ein
// Modell, eine einzige.
UCLASS(ClassGroup = (MilSim))
class MILSIMGAME_API UMilVegetationComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UMilVegetationComponent();

	// An eine Weltbeschreibung binden; Regeln aus den Projekteinstellungen, Stufe aus den Grafikeinstellungen
	void Setup(const UMilWorldDescription& Description);

	// Strassen der Welt: darauf waechst nichts. Die Strassen entstehen erst nach dem Gelaende - darum werden die schon
	// aufgebauten Kacheln hier neu gestreut.
	void SetRoads(TConstArrayView<TWeakObjectPtr<class AMilRoadActor>> InRoads);

	// Regeln ersetzen (Tests, Messung ohne Vegetation); aufgebaute Kacheln werden neu gestreut
	void SetRules(TConstArrayView<FMilVegetationRule> InRules);

	// Pflanzen fuer eine Kachel (Weltrechteck [Min, Max)) aufbauen bzw. entfernen
	void BuildTile(int32 TileIndex, const FVector2D& Min, const FVector2D& Max);
	void ClearTile(int32 TileIndex);

	// Vegetations- und Sichtweitenstufe (FoliageQuality, ViewDistanceQuality 0..3). Bei Aenderung werden alle
	// aufgebauten Kacheln neu gestreut.
	void SetQuality(int32 FoliageQuality, int32 ViewDistanceQuality);
	int32 GetFoliageQuality() const { return FoliageQuality; }

	// Zaehler (Tests, Messung)
	int32 NumPlants() const;
	int32 NumComponents() const;
	int32 NumTiles() const { return Tiles.Num(); }
	// Kacheln, deren Budget (MaxVegetationPerTile) gegriffen hat
	int32 NumTruncatedTiles() const { return TruncatedTiles; }

	// Fusspunkte aller Pflanzen (Tests)
	void GetPlantLocations(TArray<FVector>& OutLocations) const;

private:
	// Je Regel: wie sie gezeichnet wird
	struct FDrawPart
	{
		class UStaticMesh* Mesh = nullptr;
		FTransform Local;			// Lage im Pflanzenrahmen (cm), Groessenfaktor 1
		int32 Group = 0;			// Index in RuleGroups[Rule]
	};
	struct FRuleDraw
	{
		TArray<FDrawPart> Parts;
		TArray<UMaterialInstanceDynamic*> GroupMaterials;	// je Zeichengruppe (am Leben gehalten ueber KeepAlive)
		TArray<class UStaticMesh*> GroupMeshes;
	};
	void PrepareDraw();
	void RebuildBuiltTiles();
	bool IsOnRoad(const FVector2D& At) const;
	TArray<TWeakObjectPtr<class AMilRoadActor>> Roads;
	// KG-M1: Strassen je Zelle des Teilstueck-Rasters (AMilRoadActor::SegmentCellSize). Vorher fragte jede Pflanze
	// jede Strasse - auf 8 x 8 km 70 s, auf 12 x 12 km gut 6 Minuten im Aufbau.
	TMap<FIntPoint, TArray<int32>> RoadCells;

	const UMilWorldDescription* Description = nullptr;
	uint32 Seed = 0;
	TArray<FMilVegetationRule> Rules;
	TArray<FRuleDraw> Draw;
	bool bDrawPrepared = false;
	int32 FoliageQuality = 1;
	int32 ViewDistanceQuality = 2;
	int32 MaxPerTile = 20000;
	int32 TruncatedTiles = 0;

	UPROPERTY(Transient)
	TMap<int32, FMilVegetationTile> Tiles;

	// Materialien am Leben halten (Draw ist kein UPROPERTY)
	UPROPERTY(Transient)
	TArray<TObjectPtr<UObject>> KeepAlive;
};
