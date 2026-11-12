#include "MilStrategicSimulation.h"

namespace
{
	void RefreshLegacyEquipment(FMilStrategicFormation& Formation,
		const FMilStrategicUnitValuesPackage& UnitValues)
	{
		Formation.Condition.Equipment.Reset();
		for (const FMilStrategicEquipmentSystemState& SystemState : Formation.Condition.EquipmentSystems)
		{
			const FMilStrategicEquipmentSystemDefinition* System =
				UnitValues.FindEquipmentSystem(SystemState.SystemId);
			if (!System) continue;
			FMilStrategicEquipmentState* Category = Formation.Condition.Equipment.FindByPredicate(
				[System](const FMilStrategicEquipmentState& State)
				{
					return State.CategoryId == System->CategoryId;
				});
			if (!Category)
			{
				Category = &Formation.Condition.Equipment.AddDefaulted_GetRef();
				Category->CategoryId = System->CategoryId;
				Category->bKnown = true;
			}
			if (!SystemState.bKnown)
			{
				Category->bKnown = false;
				continue;
			}
			Category->Authorized += SystemState.Authorized;
			Category->Present += SystemState.Present;
			Category->Operational += SystemState.Operational;
			Category->InMaintenance += SystemState.Damaged + SystemState.InMaintenance
				+ SystemState.AwaitingParts;
		}
		for (FMilStrategicEquipmentState& Category : Formation.Condition.Equipment)
		{
			if (Category.bKnown) continue;
			Category.Authorized = 0;
			Category.Present = 0;
			Category.Operational = 0;
			Category.InMaintenance = 0;
		}
		Formation.Condition.Equipment.Sort(
			[](const FMilStrategicEquipmentState& A, const FMilStrategicEquipmentState& B)
			{
				return A.CategoryId.LexicalLess(B.CategoryId);
			});
	}
}

bool FMilStrategicEquipmentSystemState::Validate(FString* OutError) const
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (SystemId.IsNone() || Revision < 1 || ChangedAt.GetTicks() <= 0 || ChangeReason.IsEmpty())
		return Fail(TEXT("Ausruestungszustand benoetigt System, Revision, Zeitpunkt und Grund"));
	if (!bKnown)
	{
		if (Authorized != 0 || Present != 0 || Operational != 0 || Damaged != 0
			|| InMaintenance != 0 || AwaitingParts != 0 || ReplacementPending != 0)
			return Fail(TEXT("Unbekannter Ausruestungszustand darf keine Zahlenwerte tragen"));
		return true;
	}
	if (Authorized < 0 || Present < 0 || Present > Authorized || Operational < 0 || Damaged < 0
		|| InMaintenance < 0 || AwaitingParts < 0 || ReplacementPending < 0
		|| Operational + Damaged + InMaintenance + AwaitingParts != Present)
		return Fail(TEXT("Bekannter Ausruestungszustand besitzt inkonsistente Zaehler"));
	return true;
}

void FMilWorldMapSession::InitializeEquipmentFromPackage(const FMilStrategicUnitValuesPackage& UnitValues)
{
	UnitValuesPackageId = UnitValues.PackageId;
	UnitValuesPackageRevision = UnitValues.PackageRevision;
	for (const FMilStrategicFormationEquipmentSeed& Seed : UnitValues.FormationEquipmentSeeds)
	{
		FMilStrategicFormation* Formation = FindFormation(Seed.FormationId);
		if (!Formation) continue;
		for (const FMilStrategicEquipmentSystemSeed& SystemSeed : Seed.Systems)
		{
			if (FindEquipmentSystemState(Seed.FormationId, SystemSeed.SystemId)) continue;
			FMilStrategicEquipmentSystemState& State = Formation->Condition.EquipmentSystems.AddDefaulted_GetRef();
			State.SystemId = SystemSeed.SystemId;
			State.bKnown = SystemSeed.bKnown;
			State.Authorized = SystemSeed.Authorized;
			State.Present = SystemSeed.Present;
			State.Operational = SystemSeed.Operational;
			State.Damaged = SystemSeed.Damaged;
			State.InMaintenance = SystemSeed.InMaintenance;
			State.AwaitingParts = SystemSeed.AwaitingParts;
			State.ReplacementPending = SystemSeed.ReplacementPending;
			State.DataQuality = SystemSeed.Metadata.DataQuality;
			State.Revision = 1;
			State.ChangedAt = CurrentTime;
			State.ChangeReason = TEXT("Aus Einheitenwertepaket initialisiert");
		}
		Formation->Condition.EquipmentSystems.Sort(
			[](const FMilStrategicEquipmentSystemState& A, const FMilStrategicEquipmentSystemState& B)
			{
				return A.SystemId.LexicalLess(B.SystemId);
			});
		RefreshLegacyEquipment(*Formation, UnitValues);
	}
}

FMilStrategicEquipmentSystemState* FMilWorldMapSession::FindEquipmentSystemState(
	FName FormationId, FName SystemId)
{
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	return Formation ? Formation->Condition.EquipmentSystems.FindByPredicate(
		[SystemId](const FMilStrategicEquipmentSystemState& State)
		{
			return State.SystemId == SystemId;
		}) : nullptr;
}

const FMilStrategicEquipmentSystemState* FMilWorldMapSession::FindEquipmentSystemState(
	FName FormationId, FName SystemId) const
{
	const FMilStrategicFormation* Formation = FindFormation(FormationId);
	return Formation ? Formation->Condition.EquipmentSystems.FindByPredicate(
		[SystemId](const FMilStrategicEquipmentSystemState& State)
		{
			return State.SystemId == SystemId;
		}) : nullptr;
}

bool FMilWorldMapSession::UpdateEquipmentSystem(const FMilStrategicForcePackage& Forces,
	const FMilStrategicUnitValuesPackage& UnitValues, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, FName FormationId,
	const FMilStrategicEquipmentSystemState& DesiredState, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (Reason.TrimStartAndEnd().IsEmpty()) return Fail(TEXT("Ausruestungsaenderung benoetigt eine Begruendung"));
	if (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		return Fail(TEXT("Nur Human- oder KI-Akteure duerfen Ausruestung aendern"));
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	const FMilStrategicActorState* ActorState = FindActorState(RequestingActorId);
	if (!Formation || Formation->ActorId != RequestingActorId || !ActorState
		|| ActorState->ControlMode != RequestingMode)
		return Fail(TEXT("Ausruestungsaenderung ist fuer diesen Verband nicht autorisiert"));
	if (!UnitValues.FindEquipmentSystem(DesiredState.SystemId))
		return Fail(TEXT("Ausruestungsaenderung verweist auf unbekannte Systemvariante"));

	FMilStrategicEquipmentSystemState* Existing = FindEquipmentSystemState(FormationId, DesiredState.SystemId);
	FMilStrategicEquipmentSystemState Previous;
	if (Existing) Previous = *Existing;
	else
	{
		Previous.SystemId = DesiredState.SystemId;
		Previous.Revision = 0;
	}
	if (Previous.Revision != ExpectedRevision) return Fail(TEXT("Ausruestungsrevision ist veraltet"));

	FMilStrategicEquipmentSystemState Next = DesiredState;
	Next.Revision = ExpectedRevision + 1;
	Next.ChangedAt = CurrentTime;
	Next.ChangeReason = Reason;
	FString ValidationError;
	if (!Next.Validate(&ValidationError))
	{
		if (OutError) *OutError = ValidationError;
		return false;
	}

	FMilStrategicEquipmentChange Change;
	Change.Id = FName(*FString::Printf(TEXT("equipment-change:%s:%s:%d"),
		*FormationId.ToString(), *Next.SystemId.ToString(), Next.Revision));
	if (EquipmentChanges.ContainsByPredicate([&Change](const FMilStrategicEquipmentChange& Candidate)
	{
		return Candidate.Id == Change.Id;
	})) return Fail(TEXT("Ausruestungsaenderung wurde bereits angewendet"));
	Change.FormationId = FormationId;
	Change.SystemId = Next.SystemId;
	Change.Revision = Next.Revision;
	Change.PreviousState = Previous;
	Change.NewState = Next;
	Change.RequestingActorId = RequestingActorId;
	Change.ChangedAt = CurrentTime;
	Change.Reason = Reason;

	EquipmentChanges.Add(MoveTemp(Change));
	if (Existing) *Existing = Next;
	else Formation->Condition.EquipmentSystems.Add(Next);
	Formation->Condition.EquipmentSystems.Sort(
		[](const FMilStrategicEquipmentSystemState& A, const FMilStrategicEquipmentSystemState& B)
		{
			return A.SystemId.LexicalLess(B.SystemId);
		});
	RefreshLegacyEquipment(*Formation, UnitValues);
	return true;
}
