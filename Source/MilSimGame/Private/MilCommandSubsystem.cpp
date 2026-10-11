#include "MilCommandSubsystem.h"
#include "MilSimProfiling.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "MilFormation.h"
#include "MilFormationLayout.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMovementSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilPosture.h"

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
	FormationSubsystem = Collection.InitializeDependency<UMilFormationSubsystem>();
	MovementSubsystem->OnUnitMovementFinished.AddUObject(this, &UMilCommandSubsystem::HandleUnitMovementFinished);
	FormationSubsystem->OnUnitFormationSettled.AddUObject(this, &UMilCommandSubsystem::HandleUnitMovementFinished);
	UnitSubsystem->OnUnitRemoved.AddUObject(this, &UMilCommandSubsystem::HandleUnitRemoved);
	UnitSubsystem->OnUnitConditionChanged.AddUObject(this, &UMilCommandSubsystem::HandleUnitConditionChanged);
}

void UMilCommandSubsystem::Deinitialize()
{
	if (MovementSubsystem)
	{
		MovementSubsystem->OnUnitMovementFinished.RemoveAll(this);
	}
	if (FormationSubsystem)
	{
		FormationSubsystem->OnUnitFormationSettled.RemoveAll(this);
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
		if (Pending.Request.CommandType == MilSimTags::Command_SetFormation)
		{
			ExecuteSetFormation(Units, Pending.Request.ParameterTag);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_FormTeam)
		{
			ExecuteFormTeam(Units);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Reload)
		{
			ExecuteReload(Units);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_SetPosture)
		{
			ExecuteSetPosture(Units, Pending.Request.ParameterTag);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_Attack)
		{
			ExecuteAttack(Units, Pending.Request.TargetUnit);
			continue;
		}
		if (Pending.Request.CommandType == MilSimTags::Command_SetROE)
		{
			ExecuteSetROE(Units, Pending.Request.ParameterTag);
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
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const bool bFast = Request.CommandType == MilSimTags::Command_MoveFast;
	const auto ParamsLookup = [this](FMilOrgId Org) { return FormationSubsystem->GetParamsForOrg(Org); };
	const auto Exists = [&Store](FMilUnitId Unit) { return Store.Contains(Unit); };

	// Gemeinsame Geschwindigkeit = langsamste Einheit, damit die Gruppe zusammen ankommt
	float GroupSpeed = TNumericLimits<float>::Max();
	FVector Centroid = FVector::ZeroVector;
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitStats* Stats = Store.FindStats(Unit);
		// Haltung nach Abschluss eines laufenden Wechsels zaehlt (sonst waere die Gruppe waehrend des Wechsels "0")
		const float PostureFactor = MilSim::Posture::FindModifiers(*Stats, Store.FindPosture(Unit)->Target).SpeedFactor;
		GroupSpeed = FMath::Min(GroupSpeed, (bFast ? Stats->FastMoveSpeed : Stats->MoveSpeed) * PostureFactor);
		Centroid += Store.FindTransform(Unit)->Location;
	}
	Centroid /= Units.Num();

	// Elemente: vollstaendig befehligte Verbaende (bewegen sich in Formation) und einzelne Einheiten
	struct FMoveElement
	{
		FMilUnitId Anchor;
		FVector2D Center = FVector2D::ZeroVector;
		MilSim::Formation::FExtent Extent;
	};
	TArray<FMoveElement> Elements;
	TArray<FMilUnitId> FormationUnits;
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Units, TopOrgs);
	for (const FMilOrgId Org : TopOrgs)
	{
		// Befohlener Verband loest sich aus der Formation seines Vorgesetzten, eigene Unterverbaende gliedern sich ein
		OrganizationSubsystem->TakeCommandOf(Org);
	}
	for (const FMilOrgId Org : TopOrgs)
	{
		const MilSim::Formation::FOrgFormation Formation = MilSim::Formation::ComputeOrgFormation(Model, Org, ParamsLookup, Exists);
		if (!Formation.Anchor.IsValid())
		{
			continue;
		}
		Elements.Add({ Formation.Anchor, Formation.Center, Formation.Extent });
		for (const TPair<FMilUnitId, FVector2D>& Pair : Formation.UnitOffsets)
		{
			FormationUnits.Add(Pair.Key);
		}
	}
	TArray<FMilUnitId> FreeUnits;
	for (const FMilUnitId Unit : Units)
	{
		if (!FormationUnits.Contains(Unit))
		{
			FreeUnits.Add(Unit);
			Elements.Add({ Unit });
		}
	}
	FormationSubsystem->SetDetached(FormationUnits, false);
	FormationSubsystem->SetDetached(FreeUnits, true);

	// Blickrichtung zum Ziel; Elemente nebeneinander, Einheitenschwerpunkt auf dem Ziel
	const FVector ToTarget = (Request.TargetLocation - Centroid) * FVector(1.f, 1.f, 0.f);
	const float Facing = ToTarget.SizeSquared() > 1.f ? ToTarget.Rotation().Yaw : Store.FindTransform(Units[0])->Yaw;
	TArray<MilSim::Formation::FExtent> Extents;
	for (const FMoveElement& Element : Elements)
	{
		Extents.Add(Element.Extent);
	}
	FMilFormationParams GroupParams;
	GroupParams.Shape = EMilFormationShape::Line;
	GroupParams.Spacing = GetDefault<UMilSimSettings>()->FormationSpacing;
	TArray<FVector2D> ElementOffsets;
	MilSim::Formation::LayoutElements(GroupParams, Extents, ElementOffsets);
	FVector2D GroupCenter = FVector2D::ZeroVector;
	for (int32 i = 0; i < Elements.Num(); ++i)
	{
		GroupCenter += ElementOffsets[i] + Elements[i].Center;
	}
	GroupCenter /= FMath::Max(1, Elements.Num());

	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, TEXT("neuer Befehl"));
	}
	FActiveCommand& Command = ActiveCommands.Add(CommandId);
	Command.Type = Request.CommandType;

	// Alle Einheiten gehoeren zum Befehl; Folger erhalten keinen eigenen Pfad. Ein Bewegungsbefehl hebt Angriffsbefehle auf.
	for (const FMilUnitId Unit : Units)
	{
		Store.FindCombatMutable(Unit)->OrderedTarget = FMilUnitId();
		Store.FindPathMutable(Unit)->Reset();
		FMilUnitOrderState* Order = Store.FindOrderStateMutable(Unit);
		Order->CurrentCommand = CommandId;
		Order->CommandType = Request.CommandType;
		Order->State = MilSimTags::UnitState_Moving;
		Command.RemainingUnits.Add(Unit);
	}

	// Anker (Verbandsfuehrer bzw. Einzeleinheiten) bekommen Pfade
	for (int32 i = 0; i < Elements.Num(); ++i)
	{
		const FMilUnitId Anchor = Elements[i].Anchor;
		const FVector Goal = Request.TargetLocation + MilSim::Formation::RotateOffset(ElementOffsets[i] - GroupCenter, Facing);
		FMilUnitPath* Path = Store.FindPathMutable(Anchor);
		BuildPath(Store.FindTransform(Anchor)->Location, Goal, Path->Waypoints);
		Store.FindOrderStateMutable(Anchor)->TargetLocation = Goal;
		Store.FindMovementMutable(Anchor)->DesiredSpeed = GroupSpeed;
	}

	OrganizationSubsystem->AssignCommandToCoveredOrgs(CommandId, Command.RemainingUnits);

#if ENABLE_DRAW_DEBUG
	DrawDebugCircle(GetWorld(), Request.TargetLocation + FVector(0, 0, 10), 150.f, 24, bFast ? FColor::Orange : FColor::Green,
		false, 1.5f, 0, 6.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
#endif
}

void UMilCommandSubsystem::ExecuteSetFormation(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Formation)
{
	if (!FormationSubsystem->FindDefinition(Formation))
	{
		UE_LOG(LogMilSimCommand, Warning, TEXT("Unbekannte Formation %s"), *Formation.ToString());
		return;
	}
	TArray<FMilOrgId> TopOrgs;
	OrganizationSubsystem->GetModel().FindTopOrgsFullyCovered(Units, TopOrgs);
	for (const FMilOrgId Org : TopOrgs)
	{
		OrganizationSubsystem->SetOrgFormation(Org, Formation);
		TArray<FMilUnitId> OrgUnits;
		OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, OrgUnits);
		FormationSubsystem->SetDetached(OrgUnits, false);
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Formation %s fuer %d Verbaende"), *Formation.ToString(), TopOrgs.Num());
}

void UMilCommandSubsystem::ExecuteFormTeam(TConstArrayView<FMilUnitId> Units)
{
	for (const FMilUnitId Unit : Units)
	{
		DetachUnitFromCurrentCommand(Unit, TEXT("Truppbildung"));
	}
	const FMilOrgId NewOrg = OrganizationSubsystem->FormTeam(Units, GetDefault<UMilSimSettings>()->TeamEchelon);
	if (NewOrg.IsValid())
	{
		FormationSubsystem->SetDetached(Units, false);
	}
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
	MILSIM_PROFILE_COUNT(MilSim::Profiling::Get(GetWorld()), PathQueries, 1);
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

void UMilCommandSubsystem::ExecuteReload(TConstArrayView<FMilUnitId> Units)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	int32 Started = 0;
	for (const FMilUnitId Unit : Units)
	{
		Started += MilSim::Weapons::StartReload(*Store.FindWeaponStateMutable(Unit), *Store.FindWeaponStats(Unit)) ? 1 : 0;
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Nachladen: %d von %d Einheiten"), Started, Units.Num());
}

void UMilCommandSubsystem::HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After)
{
	if (UnitSubsystem->GetStore().CanAct(Unit))
	{
		return;
	}
	DetachUnitFromCurrentCommand(Unit, TEXT("Einheit ausgefallen"));
	if (FMilUnitOrderState* Order = UnitSubsystem->GetStoreMutable().FindOrderStateMutable(Unit))
	{
		Order->CurrentCommand = FMilCommandId();
		Order->CommandType = FGameplayTag();
	}
}

void UMilCommandSubsystem::ExecuteSetPosture(TConstArrayView<FMilUnitId> Units, const FGameplayTag& Posture)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	int32 Changed = 0;
	for (const FMilUnitId Unit : Units)
	{
		Changed += MilSim::Posture::Request(*Store.FindPostureMutable(Unit), Posture, *Store.FindStats(Unit)) ? 1 : 0;
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Haltung %s: %d von %d Einheiten wechseln"), *Posture.ToString(), Changed, Units.Num());
}

void UMilCommandSubsystem::ExecuteAttack(TConstArrayView<FMilUnitId> Units, FMilUnitId Target)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const FMilUnitId Unit : Units)
	{
		FMilUnitCombat* Combat = Store.FindCombatMutable(Unit);
		Combat->OrderedTarget = Target;
		Combat->SearchCooldown = 0.f; // sofort neu bewerten (Sichtlinie)
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Angriff auf %s durch %d Einheiten"), *Target.ToString(), Units.Num());
}

void UMilCommandSubsystem::ExecuteSetROE(TConstArrayView<FMilUnitId> Units, const FGameplayTag& ROE)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const bool bHold = ROE == MilSimTags::ROE_HoldFire;
	for (const FMilUnitId Unit : Units)
	{
		FMilUnitCombat* Combat = Store.FindCombatMutable(Unit);
		Combat->ROE = ROE;
		if (bHold)
		{
			// Feuer einstellen hebt auch Angriffsbefehle auf
			Combat->OrderedTarget = FMilUnitId();
			Combat->Target = FMilUnitId();
		}
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("Einsatzregel %s fuer %d Einheiten"), *ROE.ToString(), Units.Num());
}
