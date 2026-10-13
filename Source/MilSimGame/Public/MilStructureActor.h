#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MilStructureActor.generated.h"

class UMilStructureDefinition;
class UStaticMeshComponent;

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

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	void UpdateMesh();

	UPROPERTY(VisibleAnywhere, Category = "Structure")
	TObjectPtr<UStaticMeshComponent> Mesh;

	int32 StructureIndex = INDEX_NONE;
};
