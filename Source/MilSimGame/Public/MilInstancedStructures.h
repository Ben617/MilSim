#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilInstancedStructures.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMilStructureDefinition;

// Spieltest 2026-11-16 ("Uebergang ins Gefecht dauert ueber eine Minute"): einfache Gelaendeobjekte - vor allem die
// rund 12.000 Hecken einer grossen erzeugten Karte - als Instanzen statt je ein AMilStructureActor mit 14 Komponenten
// (knapp 1 ms je Actor). Je Bauwerksart ein sichtbarer Instanzsatz (Modell, ohne Kollision) und ein unsichtbarer
// (Quader in Bauwerksgroesse, nur Abfragen) fuer Sicht und Schuss wie beim Actor.
// Die Simulation kennt das Bauwerk wie bisher ueber UMilEngineeringSubsystem (angemeldet ohne Actor); zerstoert
// verschwindet die Instanz, instand gesetzt kommt sie zurueck.
// Welche Arten als Instanz kommen, steht in den Daten (UMilStructureDefinition::bWorldInstance).
UCLASS(NotPlaceable)
class MILSIMGAME_API AMilInstancedStructures : public AActor
{
	GENERATED_BODY()

public:
	AMilInstancedStructures();

	// Eignet sich die Art (Daten-Schalter, kein Platz, keine Grube, kein Navmesh-Einfluss, Modell vorhanden)?
	static bool CanInstance(const UMilStructureDefinition& Definition);
	// Bauwerk als Instanz setzen und bei der Simulation anmelden; false = als Actor bauen
	bool Add(const UMilStructureDefinition& Definition, const FVector& Ground, float Yaw);
	int32 NumInstances() const { return Entries.Num(); }
	// Tests: ist das Bauwerk (Index der Simulation) gerade sichtbar?
	bool IsShown(int32 StructureIndex) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FSet
	{
		UHierarchicalInstancedStaticMeshComponent* Visual = nullptr;
		UHierarchicalInstancedStaticMeshComponent* Body = nullptr;
	};
	struct FEntry
	{
		int32 Set = INDEX_NONE;
		int32 VisualInstance = INDEX_NONE;
		int32 BodyInstance = INDEX_NONE;
		FTransform VisualTransform;
		FTransform BodyTransform;
		bool bShown = true;
	};
	FSet* FindOrCreateSet(const UMilStructureDefinition& Definition);
	void SetShown(int32 StructureIndex, bool bShown);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Components;	// haelt die Komponenten fest (GC)
	TMap<const UMilStructureDefinition*, int32> SetIndex;
	TArray<FSet> Sets;
	TMap<int32, FEntry> Entries;	// Index der Simulation -> Instanzen
	FDelegateHandle DestroyedHandle;
	FDelegateHandle RestoredHandle;
};
