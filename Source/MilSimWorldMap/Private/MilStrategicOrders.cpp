#include "MilStrategicSimulation.h"

namespace
{
	bool IsCommandingActor(const FMilWorldMapSession& Session, FName ActorId,
		EMilStrategicControlMode Mode)
	{
		const FMilStrategicActorState* Actor = Session.FindActorState(ActorId);
		return Actor && Actor->ControlMode == Mode
			&& (Mode == EMilStrategicControlMode::Human || Mode == EMilStrategicControlMode::AI);
	}

	bool IsSectionSide(const FMilWorldMapSession& Session, FName SectionId, FName ActorId)
	{
		const FMilStrategicFrontSection* Section = Session.FrontSections.FindByPredicate(
			[SectionId](const FMilStrategicFrontSection& Candidate) { return Candidate.Id == SectionId; });
		return Section && (Section->SideAActorId == ActorId || Section->SideBActorId == ActorId);
	}

	bool IsAllowedTransition(EMilStrategicOperationOrderStatus From,
		EMilStrategicOperationOrderStatus To)
	{
		if (From == To) return false;
		switch (From)
		{
		case EMilStrategicOperationOrderStatus::Draft:
			return To == EMilStrategicOperationOrderStatus::Issued
				|| To == EMilStrategicOperationOrderStatus::Cancelled;
		case EMilStrategicOperationOrderStatus::Issued:
			return To == EMilStrategicOperationOrderStatus::Preparing
				|| To == EMilStrategicOperationOrderStatus::Active
				|| To == EMilStrategicOperationOrderStatus::Suspended
				|| To == EMilStrategicOperationOrderStatus::Cancelled;
		case EMilStrategicOperationOrderStatus::Preparing:
			return To == EMilStrategicOperationOrderStatus::Active
				|| To == EMilStrategicOperationOrderStatus::Suspended
				|| To == EMilStrategicOperationOrderStatus::Cancelled;
		case EMilStrategicOperationOrderStatus::Active:
			return To == EMilStrategicOperationOrderStatus::Suspended
				|| To == EMilStrategicOperationOrderStatus::Completed
				|| To == EMilStrategicOperationOrderStatus::Cancelled;
		case EMilStrategicOperationOrderStatus::Suspended:
			return To == EMilStrategicOperationOrderStatus::Preparing
				|| To == EMilStrategicOperationOrderStatus::Active
				|| To == EMilStrategicOperationOrderStatus::Cancelled;
		default:
			return false;
		}
	}
}

FMilStrategicFrontAssignment* FMilWorldMapSession::FindFrontAssignment(FName Id)
{
	return FrontAssignments.FindByPredicate(
		[Id](const FMilStrategicFrontAssignment& Assignment) { return Assignment.Id == Id; });
}

const FMilStrategicFrontAssignment* FMilWorldMapSession::FindFrontAssignment(FName Id) const
{
	return FrontAssignments.FindByPredicate(
		[Id](const FMilStrategicFrontAssignment& Assignment) { return Assignment.Id == Id; });
}

FMilStrategicOperationOrder* FMilWorldMapSession::FindOperationOrder(FName Id)
{
	return OperationOrders.FindByPredicate(
		[Id](const FMilStrategicOperationOrder& Order) { return Order.Id == Id; });
}

const FMilStrategicOperationOrder* FMilWorldMapSession::FindOperationOrder(FName Id) const
{
	return OperationOrders.FindByPredicate(
		[Id](const FMilStrategicOperationOrder& Order) { return Order.Id == Id; });
}

bool FMilWorldMapSession::SetFrontAssignment(const FMilStrategicForcePackage& Forces,
	const FMilStrategicOperationsPackage& Operations, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, FName AssignmentId, FName SectionId,
	FName FormationId, EMilStrategicFrontAssignmentRole Role, double CommittedFraction,
	const FDateTime& ReadyAt, const FDateTime& ExpectedReleaseAt, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (OperationsPackageId != Operations.PackageId
		|| (OperationsPackageRevision != Operations.PackageRevision
			&& !Operations.CompatiblePackageRevisions.Contains(OperationsPackageRevision)))
		return Fail(TEXT("Session ist nicht an das Operationspaket gebunden"));
	if (AssignmentId.IsNone() || Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Frontzuweisung benoetigt stabile ID und Begruendung"));
	if (!IsCommandingActor(*this, RequestingActorId, RequestingMode))
		return Fail(TEXT("Akteur ist nicht zur operativen Befehlsgebung autorisiert"));
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	if (!Formation || Formation->ActorId != RequestingActorId
		|| Formation->Condition.Availability != EMilStrategicAvailability::Active)
		return Fail(TEXT("Frontzuweisung ist fuer diesen Verband nicht autorisiert"));
	if (!IsSectionSide(*this, SectionId, RequestingActorId))
		return Fail(TEXT("Akteur ist keine Seite des Frontabschnitts"));
	if (!FMath::IsFinite(CommittedFraction) || CommittedFraction <= 0.0 || CommittedFraction > 1.0)
		return Fail(TEXT("Gebundener Kraefteanteil muss groesser null und hoechstens eins sein"));
	if (ReadyAt.GetTicks() <= 0 || ExpectedReleaseAt <= ReadyAt)
		return Fail(TEXT("Frontzuweisung benoetigt ein gueltiges Bereitstellungs- und Freigabezeitfenster"));

	FMilStrategicFrontAssignment* Existing = FindFrontAssignment(AssignmentId);
	if ((Existing && Existing->Revision != ExpectedRevision) || (!Existing && ExpectedRevision != 0))
		return Fail(TEXT("Frontzuweisung besitzt nicht die erwartete Revision"));
	if (Existing && !Existing->bActive)
		return Fail(TEXT("Eine aufgehobene Frontzuweisung darf nicht wiederverwendet werden"));
	if (Existing && Existing->FormationId != FormationId)
		return Fail(TEXT("Die stabile Frontzuweisungs-ID darf nicht auf einen anderen Verband wechseln"));

	double OtherCommitted = 0.0;
	for (const FMilStrategicFrontAssignment& Assignment : FrontAssignments)
	{
		if (Assignment.bActive && Assignment.FormationId == FormationId && Assignment.Id != AssignmentId)
			OtherCommitted += Assignment.CommittedFraction;
	}
	if (OtherCommitted + CommittedFraction > 1.0 + UE_DOUBLE_SMALL_NUMBER)
		return Fail(TEXT("Verband waere ueber mehrere Frontabschnitte doppelt belegt"));

	FMilStrategicFrontAssignment Next;
	Next.Id = AssignmentId;
	Next.SectionId = SectionId;
	Next.FormationId = FormationId;
	Next.Role = Role;
	Next.CommittedFraction = CommittedFraction;
	Next.ReadyAt = ReadyAt;
	Next.ExpectedReleaseAt = ExpectedReleaseAt;
	Next.SourceFormationRevision = Formation->Condition.Revision;
	Next.bActive = true;
	Next.Revision = Existing ? Existing->Revision + 1 : 1;
	Next.ChangedAt = CurrentTime;
	Next.ChangeReason = Reason.TrimStartAndEnd();

	FMilStrategicFrontAssignmentRevision Revision;
	Revision.AssignmentId = AssignmentId;
	Revision.Revision = Next.Revision;
	Revision.Type = Existing ? EMilStrategicOperationsChangeType::Updated
		: EMilStrategicOperationsChangeType::Created;
	Revision.State = Next;
	Revision.RequestingActorId = RequestingActorId;
	Revision.ChangedAt = CurrentTime;
	Revision.Reason = Next.ChangeReason;
	FrontAssignmentRevisions.Add(MoveTemp(Revision));
	if (Existing) *Existing = MoveTemp(Next);
	else FrontAssignments.Add(MoveTemp(Next));
	OperationsPackageRevision = Operations.PackageRevision;
	return true;
}

bool FMilWorldMapSession::CancelFrontAssignment(const FMilStrategicForcePackage& Forces,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode,
	FName AssignmentId, int32 ExpectedRevision, const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	FMilStrategicFrontAssignment* Existing = FindFrontAssignment(AssignmentId);
	if (!Existing || !Existing->bActive || Existing->Revision != ExpectedRevision)
		return Fail(TEXT("Aktive Frontzuweisung besitzt nicht die erwartete Revision"));
	const FMilStrategicFormation* Formation = FindFormation(Existing->FormationId);
	if (!Formation || Formation->ActorId != RequestingActorId
		|| !IsCommandingActor(*this, RequestingActorId, RequestingMode))
		return Fail(TEXT("Aufhebung der Frontzuweisung ist nicht autorisiert"));
	if (Reason.TrimStartAndEnd().IsEmpty()) return Fail(TEXT("Aufhebung benoetigt eine Begruendung"));
	Existing->bActive = false;
	++Existing->Revision;
	Existing->ChangedAt = CurrentTime;
	Existing->ChangeReason = Reason.TrimStartAndEnd();
	FMilStrategicFrontAssignmentRevision& Revision = FrontAssignmentRevisions.AddDefaulted_GetRef();
	Revision.AssignmentId = Existing->Id;
	Revision.Revision = Existing->Revision;
	Revision.Type = EMilStrategicOperationsChangeType::Cancelled;
	Revision.State = *Existing;
	Revision.RequestingActorId = RequestingActorId;
	Revision.ChangedAt = CurrentTime;
	Revision.Reason = Existing->ChangeReason;
	return true;
}

bool FMilWorldMapSession::SetOperationOrder(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicOperationsPackage& Operations,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode,
	const FMilStrategicOperationOrder& DesiredOrder, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (OperationsPackageId != Operations.PackageId
		|| (OperationsPackageRevision != Operations.PackageRevision
			&& !Operations.CompatiblePackageRevisions.Contains(OperationsPackageRevision)))
		return Fail(TEXT("Session ist nicht an das Operationspaket gebunden"));
	if (!IsCommandingActor(*this, RequestingActorId, RequestingMode))
		return Fail(TEXT("Akteur ist nicht zur operativen Befehlsgebung autorisiert"));
	if (DesiredOrder.Id.IsNone() || Reason.TrimStartAndEnd().IsEmpty()
		|| DesiredOrder.RequestingActorId != RequestingActorId)
		return Fail(TEXT("Operationsauftrag benoetigt stabile ID, Akteur und Begruendung"));
	const FMilStrategicOperationOrderDefinition* Definition =
		Operations.FindOrderDefinition(DesiredOrder.DefinitionId);
	if (!Definition) return Fail(TEXT("Unbekannter Operationsauftragstyp"));
	if (!IsSectionSide(*this, DesiredOrder.SectionId, RequestingActorId))
		return Fail(TEXT("Akteur ist keine Seite des Frontabschnitts"));
	if (DesiredOrder.FormationIds.IsEmpty()) return Fail(TEXT("Operationsauftrag benoetigt mindestens einen Verband"));
	if (Definition->bRequiresAxis && DesiredOrder.Axis.Num() < 2)
		return Fail(TEXT("Operationsauftrag benoetigt eine Achse mit mindestens zwei Punkten"));
	for (const FMilGeoCoordinate& Point : DesiredOrder.Axis)
		if (!Point.IsValid()) return Fail(TEXT("Operationsachse enthaelt eine ungueltige Koordinate"));
	if (Definition->bRequiresObjective && DesiredOrder.ObjectiveId.IsNone())
		return Fail(TEXT("Operationsauftrag benoetigt ein Ziel"));
	if (!DesiredOrder.ObjectiveId.IsNone() && !Map.FindNode(DesiredOrder.ObjectiveId)
		&& !Map.FindRegion(DesiredOrder.ObjectiveId))
		return Fail(TEXT("Operationsziel ist auf der Karte unbekannt"));
	if (!DesiredOrder.AssemblyNodeId.IsNone() && !Map.FindNode(DesiredOrder.AssemblyNodeId))
		return Fail(TEXT("Ausgangsraum des Operationsauftrags ist unbekannt"));
	if (!DesiredOrder.WithdrawalNodeId.IsNone() && !Map.FindNode(DesiredOrder.WithdrawalNodeId))
		return Fail(TEXT("Rueckzugsweg des Operationsauftrags ist unbekannt"));
	if (DesiredOrder.EarliestStart.GetTicks() <= 0 || DesiredOrder.ExpectedEnd <= DesiredOrder.EarliestStart)
		return Fail(TEXT("Operationsauftrag benoetigt ein gueltiges Zeitfenster"));
	if (!FMath::IsFinite(DesiredOrder.MainEffort) || DesiredOrder.MainEffort < 0.0
		|| DesiredOrder.MainEffort > 1.0 || DesiredOrder.RulesOfEngagementId.IsNone())
		return Fail(TEXT("Schwerpunkt und Einsatzregeln des Operationsauftrags sind ungueltig"));
	if (!FMath::IsFinite(DesiredOrder.AbortConditions.MinimumReadiness)
		|| !FMath::IsFinite(DesiredOrder.AbortConditions.MinimumSupply)
		|| DesiredOrder.AbortConditions.MinimumReadiness < 0.0
		|| DesiredOrder.AbortConditions.MinimumReadiness > 1.0
		|| DesiredOrder.AbortConditions.MinimumSupply < 0.0
		|| DesiredOrder.AbortConditions.MinimumSupply > 1.0
		|| (DesiredOrder.AbortConditions.LatestEnd.GetTicks() > 0
			&& DesiredOrder.AbortConditions.LatestEnd < DesiredOrder.EarliestStart))
		return Fail(TEXT("Abbruchbedingungen des Operationsauftrags sind ungueltig"));

	TSet<FName> UniqueFormations;
	double TotalCommitted = 0.0;
	for (FName FormationId : DesiredOrder.FormationIds)
	{
		const FMilStrategicFormation* Formation = FindFormation(FormationId);
		if (!Formation || Formation->ActorId != RequestingActorId || UniqueFormations.Contains(FormationId))
			return Fail(TEXT("Operationsauftrag enthaelt fremde, unbekannte oder doppelte Verbaende"));
		UniqueFormations.Add(FormationId);
		const FMilStrategicFrontAssignment* Assignment = FrontAssignments.FindByPredicate(
			[&DesiredOrder, FormationId](const FMilStrategicFrontAssignment& Candidate)
			{
				return Candidate.bActive && Candidate.SectionId == DesiredOrder.SectionId
					&& Candidate.FormationId == FormationId;
			});
		if (!Assignment) return Fail(TEXT("Jeder befohlene Verband muss dem Frontabschnitt aktiv zugewiesen sein"));
		if (Assignment->Role == EMilStrategicFrontAssignmentRole::Reserve && !Definition->bAllowsReserve)
			return Fail(TEXT("Dieser Auftragstyp erlaubt keinen Reserveverband"));
		TotalCommitted += Assignment->CommittedFraction;
	}
	if (TotalCommitted + UE_DOUBLE_SMALL_NUMBER < Definition->MinimumCommittedFraction
		|| TotalCommitted > Definition->MaximumCommittedFraction + UE_DOUBLE_SMALL_NUMBER)
		return Fail(TEXT("Gebundener Kraefteanteil liegt ausserhalb der Auftragsdefinition"));

	FMilStrategicOperationOrder* Existing = FindOperationOrder(DesiredOrder.Id);
	if ((Existing && Existing->Revision != ExpectedRevision) || (!Existing && ExpectedRevision != 0))
		return Fail(TEXT("Operationsauftrag besitzt nicht die erwartete Revision"));
	if (Existing && (Existing->Status == EMilStrategicOperationOrderStatus::Completed
		|| Existing->Status == EMilStrategicOperationOrderStatus::Cancelled))
		return Fail(TEXT("Abgeschlossener Operationsauftrag darf nicht geaendert werden"));
	if (Existing && Existing->RequestingActorId != RequestingActorId)
		return Fail(TEXT("Stabile Operationsauftrags-ID darf den Akteur nicht wechseln"));
	if (!Existing && DesiredOrder.Status != EMilStrategicOperationOrderStatus::Draft
		&& DesiredOrder.Status != EMilStrategicOperationOrderStatus::Issued)
		return Fail(TEXT("Neuer Operationsauftrag muss Entwurf oder ausgegeben sein"));
	if (Existing && DesiredOrder.Status != Existing->Status)
		return Fail(TEXT("Statuswechsel muessen ueber die autorisierte Uebergangsfunktion erfolgen"));

	FMilStrategicOperationOrder Next = DesiredOrder;
	Next.FormationIds.Sort(FNameLexicalLess());
	Next.Revision = Existing ? Existing->Revision + 1 : 1;
	Next.ChangedAt = CurrentTime;
	Next.ChangeReason = Reason.TrimStartAndEnd();
	FMilStrategicOperationOrderRevision Revision;
	Revision.OrderId = Next.Id;
	Revision.Revision = Next.Revision;
	Revision.Type = Existing ? EMilStrategicOperationsChangeType::Updated
		: EMilStrategicOperationsChangeType::Created;
	Revision.State = Next;
	Revision.RequestingActorId = RequestingActorId;
	Revision.ChangedAt = CurrentTime;
	Revision.Reason = Next.ChangeReason;
	OperationOrderRevisions.Add(MoveTemp(Revision));
	if (Existing) *Existing = MoveTemp(Next);
	else OperationOrders.Add(MoveTemp(Next));
	OperationsPackageRevision = Operations.PackageRevision;
	return true;
}

bool FMilWorldMapSession::TransitionOperationOrder(const FMilStrategicForcePackage& Forces,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName OrderId,
	EMilStrategicOperationOrderStatus NewStatus, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	FMilStrategicOperationOrder* Existing = FindOperationOrder(OrderId);
	if (!Existing || Existing->Revision != ExpectedRevision)
		return Fail(TEXT("Operationsauftrag besitzt nicht die erwartete Revision"));
	if (Existing->RequestingActorId != RequestingActorId
		|| !IsCommandingActor(*this, RequestingActorId, RequestingMode))
		return Fail(TEXT("Statuswechsel des Operationsauftrags ist nicht autorisiert"));
	if (!IsAllowedTransition(Existing->Status, NewStatus))
		return Fail(TEXT("Ungueltiger Statusuebergang des Operationsauftrags"));
	if (Reason.TrimStartAndEnd().IsEmpty()) return Fail(TEXT("Statuswechsel benoetigt eine Begruendung"));
	Existing->Status = NewStatus;
	++Existing->Revision;
	Existing->ChangedAt = CurrentTime;
	Existing->ChangeReason = Reason.TrimStartAndEnd();
	FMilStrategicOperationOrderRevision& Revision = OperationOrderRevisions.AddDefaulted_GetRef();
	Revision.OrderId = Existing->Id;
	Revision.Revision = Existing->Revision;
	Revision.Type = NewStatus == EMilStrategicOperationOrderStatus::Cancelled
		? EMilStrategicOperationsChangeType::Cancelled
		: EMilStrategicOperationsChangeType::StatusChanged;
	Revision.State = *Existing;
	Revision.RequestingActorId = RequestingActorId;
	Revision.ChangedAt = CurrentTime;
	Revision.Reason = Existing->ChangeReason;
	return true;
}
