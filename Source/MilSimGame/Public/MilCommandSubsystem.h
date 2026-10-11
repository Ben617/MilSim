#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilCommandTypes.h"
#include "MilCommandSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilMovementSubsystem;
class UMilOrganizationSubsystem;
class UMilFormationSubsystem;

// Einziger Eingang fuer Befehle: SubmitRequest -> Validierung -> Warteschlange -> Ausfuehrung im naechsten
// Simulationsschritt (ProcessPendingCommands, aufgerufen vom UMilSimulationSubsystem). Dadurch werden Befehle
// immer an einer definierten Stelle des festen Takts wirksam (reproduzierbar, spaeter Server-RPC-Punkt).
// Lokale Eingaben veraendern den Weltzustand nie direkt.
UCLASS()
class MILSIMGAME_API UMilCommandSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Prueft und reiht ein. Ergebnis (angenommen/abgelehnt, Befehls-ID) steht sofort fest.
	FMilCommandResult SubmitRequest(const FMilCommandRequest& Request);

	// Fuehrt alle eingereihten Befehle aus (erneute Pruefung gegen den aktuellen Zustand)
	void ProcessPendingCommands();

	// Aktive und noch eingereihte Befehle
	int32 NumActiveCommands() const { return ActiveCommands.Num() + PendingCommands.Num(); }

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
	void ExecuteSetFormation(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Formation);
	void ExecuteFormTeam(TConstArrayView<FMilUnitId> Units);
	void ExecuteReload(TConstArrayView<FMilUnitId> Units);
	void ExecuteSetPosture(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Posture);
	void ExecuteAttack(TConstArrayView<FMilUnitId> Units, FMilUnitId Target);
	void ExecuteSetROE(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE);
	void HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After);
	void DetachUnitFromCurrentCommand(FMilUnitId Unit, const TCHAR* Reason);
	void BuildPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints);
	void HandleUnitMovementFinished(FMilUnitId Unit);
	void HandleUnitRemoved(FMilUnitId Unit);

	struct FPendingCommand
	{
		FMilCommandId Id;
		FMilCommandRequest Request;
	};

	TMap<FMilCommandId, FActiveCommand> ActiveCommands;
	TArray<FPendingCommand> PendingCommands;
	FMilIdAllocator CommandIdAllocator;
	bool bWarnedNoNavigation = false;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilMovementSubsystem> MovementSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilFormationSubsystem> FormationSubsystem;
};
