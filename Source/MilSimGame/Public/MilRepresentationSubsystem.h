#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "GameplayTagContainer.h"
#include "MilRepresentationSubsystem.generated.h"

class AMilUnitRepresentationActor;
class UMilUnitSubsystem;

// Verbindet Simulation und Darstellung: erzeugt/entfernt Actors zu Einheiten und uebertraegt
// Transforms gebuendelt einmal pro Frame, interpoliert zwischen den letzten beiden Simulationsschritten.
// Wird vom UMilSimulationSubsystem aufgerufen. Phase 1/2: jede Einheit hat einen Actor.
// Phase 3: hier setzt Darstellungs-LOD an (Actor nah, ISM fern, nichts sehr fern).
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

	AMilUnitRepresentationActor* FindRepresentation(FMilUnitId Id) const;

private:
	void HandleUnitCreated(FMilUnitId Id);
	void HandleUnitRemoved(FMilUnitId Id);
	void HandleUnitConditionChanged(FMilUnitId Id, const FGameplayTag& Before, const FGameplayTag& After);

	TMap<FMilUnitId, TWeakObjectPtr<AMilUnitRepresentationActor>> Representations;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	UPROPERTY(Transient)
	TSubclassOf<AMilUnitRepresentationActor> RepresentationClass;
};
