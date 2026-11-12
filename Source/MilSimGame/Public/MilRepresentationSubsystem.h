#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilRepresentationLOD.h"
#include "GameplayTagContainer.h"
#include "MilRepresentationSubsystem.generated.h"

class AMilUnitRepresentationActor;
class UInstancedStaticMeshComponent;
class UMilUnitSubsystem;
class UStaticMesh;

// Verbindet Simulation und Darstellung, einmal pro Frame, interpoliert zwischen den letzten beiden Simulationsschritten.
// Darstellungs-LOD (P3-M3): je Einheit eine Stufe nach Abstand zur naechsten Kamera (Core: MilRepresentationLOD) -
// nah eigener Actor (aus einem Pool, Obergrenze), mittel/fern Instanz in einem Instanced Static Mesh je Fraktion und
// Zustand, sehr fern nichts. Wechsel ohne Zustandsverlust: Darstellung wird jedes Mal vollstaendig aus der Simulation
// abgeleitet. Ohne Kamera (z. B. Server) werden keine Actors erzeugt. Wird vom UMilSimulationSubsystem aufgerufen.
UCLASS()
class MILSIMGAME_API UMilRepresentationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	// Alpha = Anteil zwischen vorherigem und aktuellem Simulationsschritt (0..1)
	void UpdateRepresentations(float Alpha);

	// Actor einer Einheit, nur wenn sie gerade in der Stufe "Actor" ist
	AMilUnitRepresentationActor* FindRepresentation(FMilUnitId Id) const;
	EMilRepresentationLevel GetLevel(FMilUnitId Id) const;

	struct FStats
	{
		int32 Actors = 0;
		int32 Instances = 0;
		int32 Hidden = 0;
		int32 PooledActors = 0;
	};
	const FStats& GetStats() const { return Stats; }

	// Abstaende und Hoechstzahl der Darstellungsstufen (GR-M11: die Grafikeinstellung setzt sie zur Laufzeit).
	// Nur Darstellung - mit dem Simulations-LOD (UMilSimLODSubsystem) hat das nichts zu tun.
	const FMilRepresentationLODParams& GetLODParams() const { return LODParams; }
	void SetLODParams(const FMilRepresentationLODParams& Params) { LODParams = Params; }

	// Tests/Debug: feste Betrachterpositionen statt der Kameras (leer = wieder Kameras)
	void SetViewerOverride(TArray<FVector> Viewers) { ViewerOverride = MoveTemp(Viewers); bUseViewerOverride = true; }
	void ClearViewerOverride() { ViewerOverride.Reset(); bUseViewerOverride = false; }
	int32 GetInstanceCount() const;

private:
	struct FUnitVisual
	{
		EMilRepresentationLevel Level = EMilRepresentationLevel::Hidden;
		TWeakObjectPtr<AMilUnitRepresentationActor> Actor;
	};

	void HandleUnitRemoved(FMilUnitId Id);
	void HandleUnitConditionChanged(FMilUnitId Id, const FGameplayTag& Before, const FGameplayTag& After);

	void GatherViewers(TArray<FVector>& OutViewers) const;
	AMilUnitRepresentationActor* AcquireActor(int32 StoreIndex);
	void ReleaseActor(FUnitVisual& Visual);
	UInstancedStaticMeshComponent* GetOrCreateInstanceComponent(const FGameplayTag& Faction, uint8 ConditionClass);
	FTransform ComputeBodyTransform(int32 StoreIndex, float Alpha) const;

	TMap<FMilUnitId, FUnitVisual> Visuals;
	TArray<TWeakObjectPtr<AMilUnitRepresentationActor>> ActorPool;
	FMilRepresentationLODParams LODParams;
	FStats Stats;

	// Instanzgruppen: Schluessel = Fraktion + Zustandsklasse (0 handlungsfaehig, 1 kampfunfaehig, 2 gefallen)
	struct FInstanceGroup
	{
		TWeakObjectPtr<UInstancedStaticMeshComponent> Component;
		TArray<FTransform> Transforms;
	};
	TMap<TPair<FGameplayTag, uint8>, FInstanceGroup> InstanceGroups;

	// Wiederverwendete Puffer je Frame
	TArray<float> DistanceScratch;
	TArray<EMilRepresentationLevel> LevelScratch;
	TArray<FVector> ViewerScratch;
	TArray<FVector> ViewerOverride;
	bool bUseViewerOverride = false;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	UPROPERTY(Transient)
	TSubclassOf<AMilUnitRepresentationActor> RepresentationClass;

	UPROPERTY(Transient)
	TObjectPtr<AActor> InstanceHolder;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> InstanceMesh;

	// FM-6: Figuren je Haltung; der Gruppenschluessel traegt dann Zustandsklasse + 4 * Haltungsklasse
	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> FigureMeshes[3];
	bool bFigures = false;
};
