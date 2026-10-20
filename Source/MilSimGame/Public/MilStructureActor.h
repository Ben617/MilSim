#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MilStructureActor.generated.h"

class UMilStructureDefinition;
class UStaticMeshComponent;
class UBoxComponent;
class UInstancedStaticMeshComponent;

// Bauwerk im Szenario (ENG-M1, PLATZHALTER-Darstellung): flacher Wuerfel in der Groesse des Grundrisses. Meldet sich beim
// Pioniersystem an; Schutz, Plaetze und Zustand leben dort. Kein Takt.
UCLASS()
class MILSIMGAME_API AMilStructureActor : public AActor
{
	GENERATED_BODY()

public:
	AMilStructureActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	TObjectPtr<const UMilStructureDefinition> Definition;

	// leer = neutral (jede Seite kann es nutzen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "1"))
	float BuildProgress = 1.f;

	int32 GetStructureIndex() const { return StructureIndex; }
	// Baustelle (ENG-M2): Hoehe der Darstellung nach Fortschritt (mindestens 10 %)
	void SetVisualProgress(float Progress);
	// Zerstoert (ENG-M3): flach, dunkel (Truemmer-Platzhalter)
	void SetDestroyedVisual();
	// Gebaeude (H-M4): Truemmerhaufen - keine Waende mehr (Sicht frei), Navmesh fuer Fahrzeuge gesperrt, Infanterie passiert
	void SetRubble();
	// Gebaeude (H-M4): teilweise eingestuerzt - nur noch Floors Geschosse
	void SetStandingFloors(int32 Floors);
	// Begehbare Gebaeude (H2-M4): Schnittansicht beim Hineinzoomen - Wuerfel ausgeblendet, Grundriss des Erdgeschosses als niedrige Waende
	void SetCutaway(bool bCut);
	// Brand (H2-M6, PLATZHALTER): orangefarbener Flammenquader auf dem Dach, Groesse nach Intensitaet (0 = aus)
	void SetFireVisual(float Intensity);
	bool IsCutaway() const { return bCutaway; }

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void UpdateMesh();
	// Sperre (ENG-M4): Navmesh-Flaeche ein/aus; liefert true, wenn sich etwas geaendert hat
	bool ApplyNavigation(bool bActive);
public:
	// vom Pioniersystem: Sperre fertig bzw. zerstoert -> Navmesh neu
	void SetObstacleActive(bool bActive);
private:
	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UBoxComponent> NavBox;

	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UStaticMeshComponent> Mesh;

	// Gebaeude (H-M1, PLATZHALTER): dunkle Marken an Fenstern und Tueren, Geschossbaender
	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UInstancedStaticMeshComponent> Openings;

	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UInstancedStaticMeshComponent> FloorPlan;

	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UStaticMeshComponent> Flames;
	bool bCutaway = false;

	int32 StructureIndex = INDEX_NONE;
};
