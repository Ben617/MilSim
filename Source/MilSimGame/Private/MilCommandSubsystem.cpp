#include "MilCommandSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "MilFormation.h"
#include "MilGameplayTags.h"
#include "MilMovementSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

bool UMilCommandSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilCommandSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	MovementSubsystem = Collection.InitializeDependency<UMilMovementSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	MovementSubsystem->OnUnitMovementFinished.AddUObject(this, &UMilCommandSubsystem::HandleUnitMovementFinished);
	UnitSubsystem->OnUnitRemoved.AddUObject(this, &UMilCommandSubsystem::HandleUnitRemoved);
}

void UMilCommandSubsystem::Deinitialize()
{
	if (MovementSubsystem)
	{
		MovementSubsystem->OnUnitMovementFinished.RemoveAll(this);
	}
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
	}
	ActiveCommands.Reset();
	PendingCommands.Reset();
	Super::Deinitialize();
}

FMilCommandResult UMilCommandSubsystem::SubmitRequest(const FMilCommandRequest& Request)
{
	FMilCommandResult Result;
	TArray<FMilUnitId> Units;
	Result.RejectReason = MilSim::Commands::Validate(Request, UnitSubsystem->GetStore(), Units);
	if (!Result.IsAccepted())
	{
		UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s abgelehnt: %s (%d angefragte Einheiten)"),
			*Request.CommandType.ToString(), LexToString(Result.RejectReason), Request.Units.Num());
		return Result;
	}

	Result.NumUnits = Units.Num();
	Result.CommandId = CommandIdAllocator.Allocate<FMilCommandId>();

	FPendingCommand& Pending = PendingCommands.AddDefaulted_GetRef();
	Pending.Id = Result.CommandId;
	Pending.Request = Request;
	Pending.Request.Units = MoveTemp(Units);
	return Result;
}

void UMilCommandSubsystem::ProcessPendingCommands()
{
	if (PendingCommands.IsEmpty())
	{
		return;
	}
	// Austauschen: Ausfuehrung darf (indirekt) neue Befehle einreihen; diese laufen im naechsten Schritt
	TArray<FPendingCommand> ToExecute = MoveTemp(PendingCommands);
	PendingCommands.Reset();

	for (const FPendingCommand& Pending : ToExecute)
	{
		TArray<FMilUnitId> Units;
		const EMilCommandRejectReason Reason = MilSim::Commands::Validate(Pending.Request, UnitSubsystem->GetStore(), Units);
		if (Reason != EMilCommandRejectReason::None)
		{
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s bei Ausfuehrung verworfen: %s"), *Pending.Id.ToString(), LexToString(Reason));
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Stop)
		{
			ExecuteStop(Units);
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s Stopp fuer %d Einheiten"), *Pending.Id.ToString(), Units.Num());
			continue;
		}
		ExecuteMove(Pending.Id, Pending.Request, Units);
		UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s %s: %d Einheiten nach %s"),
			*Pending.Id.ToString(), *Pending.Request.CommandType.ToString(), Units.Num(), *Pending.Request.TargetLocation.ToCompactString());
	}
}

void UMilCommandSubsystem::ExecuteMove(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const bool bFast = Request.CommandType == MilSimTags::Command_MoveFast;

	// Gemeinsame Geschwindigkeit = langsamste Einheit, damit die Gruppe zusammen ankommt
	float GroupSpeed = TNumericLimits<float>::Max();
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitStats* Stats = Store.FindStats(Unit);
		GroupSpeed = FMath::Min(GroupSpeed, bFast ? Stats->FastMoveSpeed : Stats->MoveSpeed);
	}

	const MilSim::Formation::FGroupMovePlan Plan = MilSim::Formation::PlanGroupMove(
		Store, Units, Request.TargetLocation, GetDefault<UMilSimSettings>()->FormationSpacing);

	for (const MilSim::Formation::FMoveGoal& Goal : Plan.Goals)
	{
		DetachUnitFromCurrentCommand(Goal.Unit, TEXT("neuer Befehl"));
	}

	FActiveCommand& Command = ActiveCommands.Add(CommandId);
	Command.Type = Request.CommandType;

	for (const MilSim::Formation::FMoveGoal& Goal : Plan.Goals)
	{
		FMilUnitPath* Path = Store.FindPathMutable(Goal.Unit);
		Path->Reset();
		BuildPath(Store.FindTransform(Goal.Unit)->Location, Goal.Goal, Path->Waypoints);

		FMilUnitOrderState* Order = Store.FindOrderStateMutable(Goal.Unit);
		Order->CurrentCommand = CommandId;
		Order->CommandType = Request.CommandType;
		Order->TargetLocation = Goal.Goal;
		Order->State = MilSimTags::UnitState_Moving;

		Store.FindMovementMutable(Goal.Unit)->DesiredSpeed = GroupSpeed;
		Command.RemainingUnits.Add(Goal.Unit);
	}

	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, Command.RemainingUnits);

#if ENABLE_DRAW_DEBUG
	DrawDebugCircle(GetWorld(), Request.TargetLocation + FVector(0, 0, 10), 150.f, 24, bFast ? FColor::Orange : FColor::Green,
		false, 1.5f, 0, 6.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
#endif
}

void UMilCommandSubsystem::ExecuteStop(TConstArrayView<FMilUnitId> Units)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, TEXT("Stopp"));
		Store.FindPathMutable(Unit)->Reset();
		FMilUnitMovement* Movement = Store.FindMovementMutable(Unit);
		Movement->DesiredSpeed = 0.f;
		Movement->Velocity = FVector::ZeroVector;
		FMilUnitOrderState* Order = Store.FindOrderStateMutable(Unit);
		Order->CurrentCommand = FMilCommandId();
		Order->CommandType = FGameplayTag();
		Order->State = MilSimTags::UnitState_Idle;
		Order->TargetLocation = Store.FindTransform(Unit)->Location;
	}
}

void UMilCommandSubsystem::DetachUnitFromCurrentCommand(FMilUnitId Unit, const TCHAR* Reason)
{
	const FMilUnitOrderState* Order = UnitSubsystem->GetStore().FindOrderState(Unit);
	if (!Order || !Order->CurrentCommand.IsValid())
	{
		return;
	}
	const FMilCommandId CommandId = Order->CurrentCommand;
	if (FActiveCommand* Command = ActiveCommands.Find(CommandId))
	{
		Command->RemainingUnits.Remove(Unit);
		if (Command->RemainingUnits.IsEmpty())
		{
			UE_LOG(LogMilSimCommand, Log, TEXT("Befehl %s beendet (%s)"), *CommandId.ToString(), Reason);
			ActiveCommands.Remove(CommandId);
			OrganizationSubsystem->ClearCommand(CommandId);
		}
	}
}

void UMilCommandSubsystem::BuildPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints)
{
	if (const UNavigationPath* NavPath = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), Start, Goal))
	{
		if (NavPath->IsValid() && NavPath->PathPoints.Num() >= 2)
		{
			// Erster Punkt ist der Start
			OutWaypoints.Append(&NavPath->PathPoints[1], NavPath->PathPoints.Num() - 1);
			return;
		}
	}
	if (!bWarnedNoNavigation)
	{
		UE_LOG(LogMilSimMovement, Warning, TEXT("Kein Navigationspfad gefunden (Navmesh fehlt oder wird noch erzeugt) - direkte Linie als Rueckfall."));
		bWarnedNoNavigation = true;
	}
	OutWaypoints.Add(Goal);
}

void UMilCommandSubsystem::HandleUnitMovementFinished(FMilUnitId Unit)
{
	DetachUnitFromCurrentCommand(Unit, TEXT("alle Einheiten am Ziel"));
	if (FMilUnitOrderState* Order = UnitSubsystem->GetStoreMutable().FindOrderStateMutable(Unit))
	{
		Order->CurrentCommand = FMilCommandId();
		Order->CommandType = FGameplayTag();
	}
}

void UMilCommandSubsystem::HandleUnitRemoved(FMilUnitId Unit)
{
	DetachUnitFromCurrentCommand(Unit, TEXT("Einheit entfernt"));
}

FGameplayTag UMilCommandSubsystem::GetActiveCommandType(FMilCommandId Command) const
{
	const FActiveCommand* Found = ActiveCommands.Find(Command);
	return Found ? Found->Type : FGameplayTag();
}
