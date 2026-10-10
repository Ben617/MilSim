#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilCommandTypes.h"
#include "MilCommandSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilMovementSubsystem;
class UMilOrganizationSubsystem;

// Einziger Eingang fuer Befehle: SubmitRequest -> Validierung -> Ausfuehrung.
// Spaeter Server-RPC-Punkt; lokale Eingaben veraendern den Weltzustand nie direkt.
UCLASS()
class MILSIMGAME_API UMilCommandSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	FMilCommandResult SubmitRequest(const FMilCommandRequest& Request);

	int32 NumActiveCommands() const { return ActiveCommands.Num(); }

	// Typ eines aktiven Befehls (leerer Tag, wenn nicht aktiv)
	FGameplayTag GetActiveCommandType(FMilCommandId Command) const;

private:
	struct FActiveCommand
	{
		FGameplayTag Type;
		TArray<FMilUnitId> RemainingUnits;
	};

	void ExecuteMove(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	void ExecuteStop(TConstArrayView<FMilUnitId> Units);
	void DetachUnitFromCurrentCommand(FMilUnitId Unit, const TCHAR* Reason);
	void BuildPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints);
	void HandleUnitMovementFinished(FMilUnitId Unit);
	void HandleUnitRemoved(FMilUnitId Unit);

	TMap<FMilCommandId, FActiveCommand> ActiveCommands;
	FMilIdAllocator CommandIdAllocator;
	bool bWarnedNoNavigation = false;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilMovementSubsystem> MovementSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
};
