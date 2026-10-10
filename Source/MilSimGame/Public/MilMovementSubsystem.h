#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilMovementSubsystem.generated.h"

class UMilUnitSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilUnitMovementEvent, FMilUnitId);

// Bewegt alle Einheiten gebuendelt einmal pro Frame entlang ihrer Pfade (MilSim::Movement::Step).
// Phase 3: wird zum Mass-Prozessor; Aktualisierungsrate dann abhaengig von Simulations-LOD.
UCLASS()
class MILSIMGAME_API UMilMovementSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	FMilUnitMovementEvent OnUnitMovementFinished;

private:
	void DrawDebugPaths() const;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	TArray<int32> FinishedScratch;
};
