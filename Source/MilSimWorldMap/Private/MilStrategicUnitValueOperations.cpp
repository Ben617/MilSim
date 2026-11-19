#include "MilStrategicSimulation.h"

namespace
{
	bool HasOperation(const FMilWorldMapSession& Session, FName OperationId)
	{
		return Session.UnitValueOperations.ContainsByPredicate(
			[OperationId](const FMilStrategicUnitValueOperation& Operation)
			{
				return Operation.Id == OperationId;
			});
	}

	void AddOperation(FMilWorldMapSession& Session, FName OperationId,
		EMilStrategicUnitValueOperationType Type, FName FormationId, FName DefinitionId,
		FName ResourceId, int32 Quantity, FName RequestingActorId, const FString& Reason)
	{
		FMilStrategicUnitValueOperation& Operation = Session.UnitValueOperations.AddDefaulted_GetRef();
		Operation.Id = OperationId;
		Operation.Type = Type;
		Operation.FormationId = FormationId;
		Operation.DefinitionId = DefinitionId;
		Operation.ResourceId = ResourceId;
		Operation.Quantity = Quantity;
		Operation.RequestingActorId = RequestingActorId;
		Operation.ChangedAt = Session.CurrentTime;
		Operation.Reason = Reason.TrimStartAndEnd();
	}
}

bool FMilWorldMapSession::IntegratePersonnelReplacement(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FName OperationId, FName RequestingActorId, EMilStrategicControlMode RequestingMode,
	FName FormationId, FName CategoryId, int32 Quantity, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (OperationId.IsNone() || Quantity <= 0 || Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Personaleingliederung benoetigt Vorgangs-ID, positive Menge und Grund"));
	if (HasOperation(*this, OperationId)) return Fail(TEXT("Einheitenwertevorgang wurde bereits angewendet"));
	const FMilStrategicPersonnelCategoryDefinition* Definition = UnitValues.FindPersonnelCategory(CategoryId);
	const FMilStrategicPersonnelCategoryState* Existing = FindPersonnelCategoryState(FormationId, CategoryId);
	if (!Definition || !Existing || !Existing->bKnown || Existing->Revision != ExpectedRevision
		|| Existing->Assigned + Quantity > Existing->Authorized)
		return Fail(TEXT("Personaleingliederung verletzt Kategorie, Revision oder Sollstaerke"));
	if (GetResourceQuantity(EMilStrategicResourceContainerType::Formation, FormationId,
		Definition->ReplacementResourceId, true) < Quantity)
		return Fail(TEXT("Gelieferte Personalressource reicht nicht aus"));

	FMilWorldMapSession Working = *this;
	if (!Working.ConsumeFormationResource(Logistics, FormationId, Definition->ReplacementResourceId,
		Quantity, false, Reason)) return Fail(TEXT("Personalressource konnte nicht atomar verbraucht werden"));
	FMilStrategicPersonnelCategoryState Desired = *Existing;
	Desired.Assigned += Quantity;
	Desired.Deployable += Quantity;
	Desired.ReplacementPending = FMath::Max(0, Desired.ReplacementPending - Quantity);
	if (!Working.UpdatePersonnelCategory(Forces, UnitValues, RequestingActorId, RequestingMode,
		FormationId, Desired, ExpectedRevision, Reason, OutError)) return false;
	AddOperation(Working, OperationId, EMilStrategicUnitValueOperationType::PersonnelIntegration,
		FormationId, CategoryId, Definition->ReplacementResourceId, Quantity, RequestingActorId, Reason);
	Working.RefreshSupplyDemands(Logistics);
	*this = MoveTemp(Working);
	return true;
}

bool FMilWorldMapSession::IntegrateEquipmentReplacement(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FName OperationId, FName RequestingActorId, EMilStrategicControlMode RequestingMode,
	FName FormationId, FName SystemId, int32 Quantity, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (OperationId.IsNone() || Quantity <= 0 || Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Systemeingliederung benoetigt Vorgangs-ID, positive Menge und Grund"));
	if (HasOperation(*this, OperationId)) return Fail(TEXT("Einheitenwertevorgang wurde bereits angewendet"));
	const FMilStrategicEquipmentSystemDefinition* Definition = UnitValues.FindEquipmentSystem(SystemId);
	const FMilStrategicEquipmentSystemState* Existing = FindEquipmentSystemState(FormationId, SystemId);
	if (!Definition || !Existing || !Existing->bKnown || Existing->Revision != ExpectedRevision
		|| Existing->Present + Quantity > Existing->Authorized)
		return Fail(TEXT("Systemeingliederung verletzt Variante, Revision oder Sollbestand"));
	if (GetResourceQuantity(EMilStrategicResourceContainerType::Formation, FormationId,
		Definition->ReplacementResourceId, true) < Quantity)
		return Fail(TEXT("Gelieferte Ausruestungsressource reicht nicht aus"));

	FMilWorldMapSession Working = *this;
	if (!Working.ConsumeFormationResource(Logistics, FormationId, Definition->ReplacementResourceId,
		Quantity, false, Reason)) return Fail(TEXT("Ausruestungsressource konnte nicht atomar verbraucht werden"));
	FMilStrategicEquipmentSystemState Desired = *Existing;
	Desired.Present += Quantity;
	Desired.Operational += Quantity;
	Desired.ReplacementPending = FMath::Max(0, Desired.ReplacementPending - Quantity);
	if (!Working.UpdateEquipmentSystem(Forces, UnitValues, RequestingActorId, RequestingMode,
		FormationId, Desired, ExpectedRevision, Reason, OutError)) return false;
	AddOperation(Working, OperationId, EMilStrategicUnitValueOperationType::EquipmentIntegration,
		FormationId, SystemId, Definition->ReplacementResourceId, Quantity, RequestingActorId, Reason);
	Working.RefreshSupplyDemands(Logistics);
	*this = MoveTemp(Working);
	return true;
}

bool FMilWorldMapSession::RepairEquipmentSystems(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FName OperationId, FName RequestingActorId, EMilStrategicControlMode RequestingMode,
	FName FormationId, FName SystemId, int32 Quantity, int32 ExpectedRevision,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (OperationId.IsNone() || Quantity <= 0 || Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Reparatur benoetigt Vorgangs-ID, positive Menge und Grund"));
	if (HasOperation(*this, OperationId)) return Fail(TEXT("Einheitenwertevorgang wurde bereits angewendet"));
	const FMilStrategicEquipmentSystemDefinition* Definition = UnitValues.FindEquipmentSystem(SystemId);
	const FMilStrategicEquipmentSystemState* Existing = FindEquipmentSystemState(FormationId, SystemId);
	const int32 Repairable = Existing
		? Existing->Damaged + Existing->InMaintenance + Existing->AwaitingParts : 0;
	if (!Definition || !Existing || !Existing->bKnown || Existing->Revision != ExpectedRevision
		|| Quantity > Repairable)
		return Fail(TEXT("Reparatur verletzt Variante, Revision oder reparierbaren Bestand"));
	const int64 Parts = static_cast<int64>(Quantity) * Definition->RepairPartsPerSystem;
	const FName PartsResource = Definition->RepairResourceId;
	if (GetResourceQuantity(EMilStrategicResourceContainerType::Formation, FormationId,
		PartsResource, true) < Parts) return Fail(TEXT("Ersatzteile reichen nicht aus"));

	FMilWorldMapSession Working = *this;
	if (!Working.ConsumeFormationResource(Logistics, FormationId, PartsResource, Parts, false, Reason))
		return Fail(TEXT("Ersatzteile konnten nicht atomar verbraucht werden"));
	FMilStrategicEquipmentSystemState Desired = *Existing;
	int32 Remaining = Quantity;
	const int32 FromDamaged = FMath::Min(Remaining, Desired.Damaged);
	Desired.Damaged -= FromDamaged;
	Remaining -= FromDamaged;
	const int32 FromMaintenance = FMath::Min(Remaining, Desired.InMaintenance);
	Desired.InMaintenance -= FromMaintenance;
	Remaining -= FromMaintenance;
	const int32 FromAwaiting = FMath::Min(Remaining, Desired.AwaitingParts);
	Desired.AwaitingParts -= FromAwaiting;
	Desired.Operational += Quantity;
	if (!Working.UpdateEquipmentSystem(Forces, UnitValues, RequestingActorId, RequestingMode,
		FormationId, Desired, ExpectedRevision, Reason, OutError)) return false;
	AddOperation(Working, OperationId, EMilStrategicUnitValueOperationType::EquipmentRepair,
		FormationId, SystemId, PartsResource, static_cast<int32>(Parts), RequestingActorId, Reason);
	Working.RefreshSupplyDemands(Logistics);
	*this = MoveTemp(Working);
	return true;
}
