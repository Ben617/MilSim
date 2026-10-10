#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilRepresentationSubsystem.generated.h"

class AMilUnitRepresentationActor;
class UMilUnitSubsystem;

// Verbindet Simulation und Darstellung: erzeugt/entfernt Actors zu Einheiten und uebertraegt
// Transforms gebuendelt einmal pro Frame. Phase 1: jede Einheit hat einen Actor.
// Phase 3: hier setzt Darstellungs-LOD an (Actor nah, ISM fern, nichts sehr fern).
UCLASS()
class MILSIMGAME_API UMilRepresentationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	AMilUnitRepresentationActor* FindRepresentation(FMilUnitId Id) const;

private:
	void HandleUnitCreated(FMilUnitId Id);
	void HandleUnitRemoved(FMilUnitId Id);

	TMap<FMilUnitId, TWeakObjectPtr<AMilUnitRepresentationActor>> Representations;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	UPROPERTY(Transient)
	TSubclassOf<AMilUnitRepresentationActor> RepresentationClass;
};
