#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.generated.h"

class AMilTerrainActor;
class AMilRoadActor;
class AMilStructureActor;

// Weltbauer und Weltabfrage (Kapitel W, W-M1/W-M2). Build() macht aus einer Weltbeschreibung eine spielbare Karte:
// Gelaende (AMilTerrainActor), Strassen (AMilRoadActor), Bauwerke (AMilStructureActor); die Flaechenkarte beantwortet
// Untergrundabfragen (UMilSurfaceSubsystem fragt hier zuerst), das Hoehenfeld beantwortet Hoehe und Neigung
// (Fahrzeugbewegung, Freiraum-Cache). Ohne gebaute Welt verhalten sich alle Abfragen wie bisher.
// Weltbeschreibung in einer Karte (W-M1): Dieser Actor baut die Welt beim Start der Karte auf. So kommen Hand-Karten
// (Beschreibung im Asset) und spaeter die Generierung zur Laufzeit (W-M8) ueber denselben Weg. Das Navmesh entsteht
// dabei zur Laufzeit (RuntimeGeneration=Dynamic).
UCLASS()
class MILSIMGAME_API AMilWorldActor : public AActor
{
	GENERATED_BODY()

public:
	AMilWorldActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	TObjectPtr<UMilWorldDescription> Description;

protected:
	virtual void BeginPlay() override;
};

UCLASS()
class MILSIMGAME_API UMilWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Karte aus der Beschreibung aufbauen; prueft zuerst (Validate). Bereits gebaute Teile werden vorher entfernt.
	bool Build(const UMilWorldDescription* Description, FString* OutReason = nullptr);
	// Gebaute Teile entfernen (Gelaende, Strassen, Bauwerke dieser Welt)
	void Clear();

	const UMilWorldDescription* GetDescription() const { return Description.Get(); }
	bool HasRelief() const { return Description.IsValid() && Description->HeightField.IsValid(); }
	bool HasSurfaceMap() const { return Description.IsValid() && Description->SurfaceMap.IsValid(); }

	// Hoehe des Gelaendes (cm); ohne Welt der uebergebene Rueckfallwert
	float GetHeightAt(const FVector& Location, float Fallback = 0.f) const;
	// Neigung in Grad; ohne Welt 0 (ebene Karte)
	float GetSlopeDegreesAt(const FVector& Location) const;
	// Untergrund aus der Flaechenkarte; ohne Welt ein leeres Tag
	FGameplayTag GetSurfaceAt(const FVector& Location) const;

	TConstArrayView<FMilWorldZone> GetZones() const;
	const FMilWorldZone* FindDeploymentZone(int32 Side) const;

	AMilTerrainActor* GetTerrain() const { return Terrain.Get(); }
	int32 NumBuiltRoads() const { return Roads.Num(); }
	int32 NumBuiltStructures() const { return Structures.Num(); }

private:
	TWeakObjectPtr<const UMilWorldDescription> Description;
	TWeakObjectPtr<AMilTerrainActor> Terrain;
	TArray<TWeakObjectPtr<AMilRoadActor>> Roads;
	TArray<TWeakObjectPtr<AMilStructureActor>> Structures;
};
