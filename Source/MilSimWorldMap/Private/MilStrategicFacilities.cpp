#include "MilStrategicSimulation.h"

namespace
{
	bool HasCapability(const FMilStrategicLogisticsSiteDefinition& Site,
		EMilStrategicLogisticsSiteCapability Capability)
	{
		return Site.Capabilities.Contains(Capability);
	}

	bool IsAuthorizedActor(const FMilWorldMapSession& Session, FName ActorId,
		EMilStrategicControlMode Mode)
	{
		const FMilStrategicActorState* State = Session.FindActorState(ActorId);
		return State && State->ControlMode == Mode
			&& (Mode == EMilStrategicControlMode::Human || Mode == EMilStrategicControlMode::AI);
	}

	bool IsSiteOperational(const FMilWorldMapSession& Session, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsSiteDefinition& Site)
	{
		const FMilStrategicActorDefinition* Actor = Forces.FindActor(Site.OwnerActorId);
		const FMilInfrastructureStatus* Status = Session.FindInfrastructureStatus(Site.NodeId, false);
		return Actor && Map.FindNode(Site.NodeId) && Status
			&& (Actor->StateId.IsNone() || Status->ControllerStateId == Actor->StateId)
			&& Status->Condition != EMilInfrastructureCondition::Blocked
			&& Status->Condition != EMilInfrastructureCondition::Destroyed
			&& Status->RemainingCapacityFactor > UE_DOUBLE_SMALL_NUMBER;
	}

	void AddFacilityEvent(FMilWorldMapSession& Session, FName Type, FName RelatedObjectId,
		const FString& Reason, const TArray<FMilStrategicResourceAmount>& Deltas = {})
	{
		FMilStrategicLogisticsEvent& Event = Session.LogisticsEvents.AddDefaulted_GetRef();
		Event.Id = FName(*FString::Printf(TEXT("logistics-event:%08d"), Session.LogisticsEvents.Num()));
		Event.EventType = Type;
		Event.RelatedObjectId = RelatedObjectId;
		Event.ResourceDeltas = Deltas;
		Event.Time = Session.CurrentTime;
		Event.Revision = 1;
		Event.Reason = Reason;
	}

	bool CanStoreProductionBatch(const FMilStrategicStockpileState& Stockpile,
		const FMilStrategicProductionRecipe& Recipe, const FMilStrategicLogisticsPackage& Logistics)
	{
		TMap<FName, int64> Deltas;
		for (const FMilStrategicResourceAmount& Input : Recipe.Inputs)
			Deltas.FindOrAdd(Input.ResourceId) -= Input.Quantity;
		for (const FMilStrategicResourceAmount& Output : Recipe.Outputs)
			Deltas.FindOrAdd(Output.ResourceId) += Output.Quantity;
		double Kilograms = 0.0;
		double CubicMeters = 0.0;
		TSet<FName> Seen;
		for (const FMilStrategicResourceAmount& Amount : Stockpile.Inventory.Amounts)
		{
			const FMilStrategicResourceDefinition* Definition = Logistics.FindResource(Amount.ResourceId);
			if (!Definition) continue;
			const int64 Quantity = Amount.Quantity + Deltas.FindRef(Amount.ResourceId);
			if (Quantity < 0) return false;
			Kilograms += Definition->KilogramsPerUnit * static_cast<double>(Quantity);
			CubicMeters += Definition->CubicMetersPerUnit * static_cast<double>(Quantity);
			Seen.Add(Amount.ResourceId);
		}
		for (const TPair<FName, int64>& Delta : Deltas)
		{
			if (Seen.Contains(Delta.Key)) continue;
			if (Delta.Value < 0) return false;
			const FMilStrategicResourceDefinition* Definition = Logistics.FindResource(Delta.Key);
			if (!Definition) return false;
			Kilograms += Definition->KilogramsPerUnit * static_cast<double>(Delta.Value);
			CubicMeters += Definition->CubicMetersPerUnit * static_cast<double>(Delta.Value);
		}
		return (Stockpile.CapacityKilograms <= 0
				|| Kilograms <= static_cast<double>(Stockpile.CapacityKilograms) + UE_DOUBLE_SMALL_NUMBER)
			&& (Stockpile.CapacityCubicMeters <= 0
				|| CubicMeters <= static_cast<double>(Stockpile.CapacityCubicMeters) + UE_DOUBLE_SMALL_NUMBER);
	}

	void PauseProduction(FMilWorldMapSession& Session, FMilStrategicProductionOrder& Order,
		const FString& Reason)
	{
		if (Order.Status == EMilStrategicProductionOrderStatus::Paused && Order.ChangeReason == Reason) return;
		Order.Status = EMilStrategicProductionOrderStatus::Paused;
		++Order.Revision;
		Order.ChangedAt = Session.CurrentTime;
		Order.ChangeReason = Reason;
		AddFacilityEvent(Session, TEXT("ProductionPaused"), Order.Id, Reason);
	}

	void PauseRestoration(FMilWorldMapSession& Session, FMilStrategicRestorationTask& Task,
		const FString& Reason)
	{
		if (Task.Status == EMilStrategicRestorationTaskStatus::Paused && Task.ChangeReason == Reason) return;
		Task.Status = EMilStrategicRestorationTaskStatus::Paused;
		++Task.Revision;
		Task.ChangedAt = Session.CurrentTime;
		Task.ChangeReason = Reason;
		AddFacilityEvent(Session, TEXT("RestorationPaused"), Task.Id, Reason);
	}
}

FMilStrategicProductionOrder* FMilWorldMapSession::FindProductionOrder(FName Id)
{
	return ProductionOrders.FindByPredicate(
		[Id](const FMilStrategicProductionOrder& Order) { return Order.Id == Id; });
}

const FMilStrategicProductionOrder* FMilWorldMapSession::FindProductionOrder(FName Id) const
{
	return ProductionOrders.FindByPredicate(
		[Id](const FMilStrategicProductionOrder& Order) { return Order.Id == Id; });
}

FMilStrategicRestorationTask* FMilWorldMapSession::FindRestorationTask(FName Id)
{
	return RestorationTasks.FindByPredicate(
		[Id](const FMilStrategicRestorationTask& Task) { return Task.Id == Id; });
}

const FMilStrategicRestorationTask* FMilWorldMapSession::FindRestorationTask(FName Id) const
{
	return RestorationTasks.FindByPredicate(
		[Id](const FMilStrategicRestorationTask& Task) { return Task.Id == Id; });
}

bool FMilWorldMapSession::CreateProductionOrder(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	FName ActorId, EMilStrategicControlMode RequestingMode, FName OrderId,
	FName SiteId, FName RecipeId, int32 RequestedBatches, const FString& Reason,
	FString* OutError)
{
	auto Fail = [OutError](const FString& Message) { if (OutError) *OutError = Message; return false; };
	const FMilStrategicLogisticsSiteDefinition* Site = Logistics.FindSite(SiteId);
	const FMilStrategicProductionRecipe* Recipe = Logistics.FindProductionRecipe(RecipeId);
	const FMilStrategicStockpileState* Stockpile = Site ? FindStrategicStockpile(Site->StockpileId) : nullptr;
	bool bRequirementsMet = Site && Recipe;
	if (Site && Recipe)
		for (EMilStrategicLogisticsSiteCapability Required : Recipe->RequiredCapabilities)
			bRequirementsMet &= Site->Capabilities.Contains(Required);
	if (OrderId.IsNone() || FindProductionOrder(OrderId) || !IsAuthorizedActor(*this, ActorId, RequestingMode)
		|| !Site || Site->OwnerActorId != ActorId || !Recipe || !Stockpile || !bRequirementsMet
		|| RequestedBatches <= 0 || RequestedBatches > Recipe->MaximumBatchesPerOrder
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		return Fail(TEXT("Ungueltiger oder nicht autorisierter Produktionsauftrag"));
	}
	FMilStrategicProductionOrder& Order = ProductionOrders.AddDefaulted_GetRef();
	Order.Id = OrderId;
	Order.ActorId = ActorId;
	Order.SiteId = Site->Id;
	Order.RecipeId = Recipe->Id;
	Order.StockpileId = Site->StockpileId;
	Order.RequestedBatches = RequestedBatches;
	Order.Status = IsSiteOperational(*this, Map, Forces, *Site)
		? EMilStrategicProductionOrderStatus::Active : EMilStrategicProductionOrderStatus::Paused;
	Order.Revision = 1;
	Order.CreatedAt = CurrentTime;
	Order.ChangedAt = CurrentTime;
	Order.ChangeReason = Reason.TrimStartAndEnd();
	AddFacilityEvent(*this, TEXT("ProductionOrderCreated"), Order.Id, Order.ChangeReason);
	return true;
}

bool FMilWorldMapSession::SetProductionOrderActive(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, FName ActorId,
	EMilStrategicControlMode RequestingMode, FName OrderId, bool bActive,
	const FString& Reason, FString* OutError)
{
	FMilStrategicProductionOrder* Order = FindProductionOrder(OrderId);
	const FMilStrategicLogisticsSiteDefinition* Site = Order ? Logistics.FindSite(Order->SiteId) : nullptr;
	if (!Order || !Site || Order->ActorId != ActorId || Site->OwnerActorId != ActorId
		|| !Forces.FindActor(ActorId) || !IsAuthorizedActor(*this, ActorId, RequestingMode)
		|| Order->Status == EMilStrategicProductionOrderStatus::Completed
		|| Order->Status == EMilStrategicProductionOrderStatus::Cancelled
		|| Order->bManuallyPaused == !bActive || Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Produktionsauftrag kann nicht umgeschaltet werden");
		return false;
	}
	Order->bManuallyPaused = !bActive;
	Order->Status = bActive ? EMilStrategicProductionOrderStatus::Active
		: EMilStrategicProductionOrderStatus::Paused;
	++Order->Revision;
	Order->ChangedAt = CurrentTime;
	Order->ChangeReason = Reason.TrimStartAndEnd();
	AddFacilityEvent(*this, bActive ? TEXT("ProductionResumed") : TEXT("ProductionPaused"),
		Order->Id, Order->ChangeReason);
	return true;
}

bool FMilWorldMapSession::CreateRestorationTask(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	FName ActorId, EMilStrategicControlMode RequestingMode, FName TaskId,
	FName SiteId, FName ObjectId, bool bTransportLink, double TargetCapacityFactor,
	int32 RequiredWorkHours, const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const FString& Message) { if (OutError) *OutError = Message; return false; };
	const FMilStrategicLogisticsSiteDefinition* Site = Logistics.FindSite(SiteId);
	const FMilStrategicStockpileState* Stockpile = Site ? FindStrategicStockpile(Site->StockpileId) : nullptr;
	const FMilInfrastructureStatus* Status = FindInfrastructureStatus(ObjectId, bTransportLink);
	const FMilStrategicActorDefinition* Actor = Forces.FindActor(ActorId);
	const bool bObjectExists = bTransportLink
		? Map.TransportLinks.ContainsByPredicate([ObjectId](const FMilTransportLink& Link) { return Link.Id == ObjectId; })
		: Map.FindNode(ObjectId) != nullptr;
	const bool bExistingTask = RestorationTasks.ContainsByPredicate(
		[ObjectId, bTransportLink](const FMilStrategicRestorationTask& Task)
		{
			return Task.ObjectId == ObjectId && Task.bTransportLink == bTransportLink
				&& Task.Status != EMilStrategicRestorationTaskStatus::Completed
				&& Task.Status != EMilStrategicRestorationTaskStatus::Cancelled;
		});
	if (TaskId.IsNone() || FindRestorationTask(TaskId) || !IsAuthorizedActor(*this, ActorId, RequestingMode)
		|| !Site || Site->OwnerActorId != ActorId || !HasCapability(*Site, EMilStrategicLogisticsSiteCapability::Repair)
		|| !Stockpile || !Status || !Actor || !bObjectExists || bExistingTask
		|| (!Actor->StateId.IsNone() && Status->ControllerStateId != Actor->StateId)
		|| TargetCapacityFactor <= Status->RemainingCapacityFactor
		|| TargetCapacityFactor > 1.0 || RequiredWorkHours <= 0 || Reason.TrimStartAndEnd().IsEmpty())
	{
		return Fail(TEXT("Ungueltige oder nicht autorisierte Infrastrukturreparatur"));
	}
	FMilStrategicRestorationTask& Task = RestorationTasks.AddDefaulted_GetRef();
	Task.Id = TaskId;
	Task.ActorId = ActorId;
	Task.SiteId = Site->Id;
	Task.StockpileId = Site->StockpileId;
	Task.ObjectId = ObjectId;
	Task.bTransportLink = bTransportLink;
	Task.StartingCapacityFactor = Status->RemainingCapacityFactor;
	Task.TargetCapacityFactor = TargetCapacityFactor;
	Task.RequiredWorkHours = RequiredWorkHours;
	Task.Status = IsSiteOperational(*this, Map, Forces, *Site)
		? EMilStrategicRestorationTaskStatus::Active : EMilStrategicRestorationTaskStatus::Paused;
	Task.Revision = 1;
	Task.CreatedAt = CurrentTime;
	Task.ChangedAt = CurrentTime;
	Task.ChangeReason = Reason.TrimStartAndEnd();
	AddFacilityEvent(*this, TEXT("RestorationTaskCreated"), Task.Id, Task.ChangeReason);
	return true;
}

bool FMilWorldMapSession::SetRestorationTaskActive(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, FName ActorId,
	EMilStrategicControlMode RequestingMode, FName TaskId, bool bActive,
	const FString& Reason, FString* OutError)
{
	FMilStrategicRestorationTask* Task = FindRestorationTask(TaskId);
	const FMilStrategicLogisticsSiteDefinition* Site = Task ? Logistics.FindSite(Task->SiteId) : nullptr;
	if (!Task || !Site || Task->ActorId != ActorId || Site->OwnerActorId != ActorId
		|| !Forces.FindActor(ActorId) || !IsAuthorizedActor(*this, ActorId, RequestingMode)
		|| Task->Status == EMilStrategicRestorationTaskStatus::Completed
		|| Task->Status == EMilStrategicRestorationTaskStatus::Cancelled
		|| Task->bManuallyPaused == !bActive || Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Reparaturauftrag kann nicht umgeschaltet werden");
		return false;
	}
	Task->bManuallyPaused = !bActive;
	Task->Status = bActive ? EMilStrategicRestorationTaskStatus::Active
		: EMilStrategicRestorationTaskStatus::Paused;
	++Task->Revision;
	Task->ChangedAt = CurrentTime;
	Task->ChangeReason = Reason.TrimStartAndEnd();
	AddFacilityEvent(*this, bActive ? TEXT("RestorationResumed") : TEXT("RestorationPaused"),
		Task->Id, Task->ChangeReason);
	return true;
}

void FMilWorldMapSession::AdvanceLogisticsFacilities(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	double Hours)
{
	if (Hours <= 0.0) return;
	TArray<FName> ProductionIds;
	for (const FMilStrategicProductionOrder& Order : ProductionOrders) ProductionIds.Add(Order.Id);
	ProductionIds.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	TMap<FName, int32> UsedProductionSlots;
	for (FName OrderId : ProductionIds)
	{
		FMilStrategicProductionOrder* Order = FindProductionOrder(OrderId);
		const FMilStrategicLogisticsSiteDefinition* Site = Order ? Logistics.FindSite(Order->SiteId) : nullptr;
		const FMilStrategicProductionRecipe* Recipe = Order ? Logistics.FindProductionRecipe(Order->RecipeId) : nullptr;
		FMilStrategicStockpileState* Stockpile = Order ? FindStrategicStockpile(Order->StockpileId) : nullptr;
		if (!Order || !Site || !Recipe || !Stockpile
			|| Order->Status == EMilStrategicProductionOrderStatus::Completed
			|| Order->Status == EMilStrategicProductionOrderStatus::Cancelled || Order->bManuallyPaused) continue;
		if (!IsSiteOperational(*this, Map, Forces, *Site))
		{
			PauseProduction(*this, *Order, TEXT("Produktionsstandort nicht funktionsfaehig oder nicht kontrolliert"));
			continue;
		}
		int32& UsedSlots = UsedProductionSlots.FindOrAdd(Site->Id);
		if (UsedSlots >= Site->ProductionSlots)
		{
			PauseProduction(*this, *Order, TEXT("Produktionskapazitaet belegt"));
			continue;
		}
		if (!Order->bInputsReservedForCurrentBatch)
		{
			bool bAvailable = true;
			for (const FMilStrategicResourceAmount& Input : Recipe->Inputs)
				bAvailable &= GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
					Order->StockpileId, Input.ResourceId, true) >= Input.Quantity;
			if (!bAvailable)
			{
				PauseProduction(*this, *Order, TEXT("Produktion wartet auf Eingangsmaterial"));
				continue;
			}
			const FMilStrategicActorState* ActorState = FindActorState(Order->ActorId);
			TArray<FMilStrategicResourceAmount> Reserved;
			for (const FMilStrategicResourceAmount& Input : Recipe->Inputs)
			{
				if (!ReserveResource(Forces, Logistics, Order->ActorId,
					ActorState ? ActorState->ControlMode : EMilStrategicControlMode::Inactive,
					EMilStrategicResourceContainerType::Stockpile, Order->StockpileId,
					Input.ResourceId, Input.Quantity, TEXT("Produktionsmaterial fuer aktuellen Zyklus")))
				{
					for (const FMilStrategicResourceAmount& Rollback : Reserved)
						ReleaseResourceReservation(Forces, Logistics, Order->ActorId,
							ActorState ? ActorState->ControlMode : EMilStrategicControlMode::Inactive,
							EMilStrategicResourceContainerType::Stockpile, Order->StockpileId,
							Rollback.ResourceId, Rollback.Quantity, TEXT("Produktionsreservierung zurueckgerollt"));
					PauseProduction(*this, *Order, TEXT("Produktionsmaterial konnte nicht reserviert werden"));
					bAvailable = false;
					break;
				}
				Reserved.Add(Input);
			}
			if (!bAvailable) continue;
			Order->bInputsReservedForCurrentBatch = true;
		}
		if (!CanStoreProductionBatch(*Stockpile, *Recipe, Logistics))
		{
			PauseProduction(*this, *Order, TEXT("Produktion wartet auf freie Lagerkapazitaet"));
			continue;
		}
		++UsedSlots;
		Order->Status = EMilStrategicProductionOrderStatus::Active;
		Order->ProgressHours += Hours;
		++Order->Revision;
		Order->ChangedAt = CurrentTime;
		Order->ChangeReason = TEXT("Produktionszyklus laeuft");
		if (Order->ProgressHours + UE_DOUBLE_SMALL_NUMBER < Recipe->CycleHours) continue;
		bool bBooked = true;
		for (const FMilStrategicResourceAmount& Input : Recipe->Inputs)
			bBooked &= ConsumeStockpileResource(Logistics, Order->StockpileId, Input.ResourceId,
				Input.Quantity, true, TEXT("Produktionszyklus verbraucht Eingangsmaterial"));
		for (const FMilStrategicResourceAmount& Output : Recipe->Outputs)
			bBooked &= ProduceStockpileResource(Logistics, Order->StockpileId, Output.ResourceId,
				Output.Quantity, TEXT("Produktionszyklus erzeugt Ausgangsressource"));
		if (!bBooked)
		{
			PauseProduction(*this, *Order, TEXT("Produktionsbuchung konnte nicht abgeschlossen werden"));
			continue;
		}
		Order->bInputsReservedForCurrentBatch = false;
		Order->ProgressHours = FMath::Max(0.0, Order->ProgressHours - Recipe->CycleHours);
		++Order->CompletedBatches;
		Order->Status = Order->CompletedBatches >= Order->RequestedBatches
			? EMilStrategicProductionOrderStatus::Completed : EMilStrategicProductionOrderStatus::Active;
		++Order->Revision;
		Order->ChangedAt = CurrentTime;
		Order->ChangeReason = Order->Status == EMilStrategicProductionOrderStatus::Completed
			? TEXT("Produktionsauftrag abgeschlossen") : TEXT("Produktionscharge abgeschlossen");
		AddFacilityEvent(*this, TEXT("ProductionBatchCompleted"), Order->Id,
			Order->ChangeReason, Recipe->Outputs);
	}

	TArray<FName> RestorationIds;
	for (const FMilStrategicRestorationTask& Task : RestorationTasks) RestorationIds.Add(Task.Id);
	RestorationIds.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	TMap<FName, int32> UsedRepairWork;
	const int32 TimeQuanta = FMath::Max(0, FMath::FloorToInt(Hours + UE_DOUBLE_SMALL_NUMBER));
	for (FName TaskId : RestorationIds)
	{
		FMilStrategicRestorationTask* Task = FindRestorationTask(TaskId);
		const FMilStrategicLogisticsSiteDefinition* Site = Task ? Logistics.FindSite(Task->SiteId) : nullptr;
		const FMilStrategicActorDefinition* Actor = Task ? Forces.FindActor(Task->ActorId) : nullptr;
		FMilInfrastructureStatus* Status = Task ? FindInfrastructureStatus(Task->ObjectId, Task->bTransportLink) : nullptr;
		if (!Task || !Site || !Actor || !Status
			|| Task->Status == EMilStrategicRestorationTaskStatus::Completed
			|| Task->Status == EMilStrategicRestorationTaskStatus::Cancelled || Task->bManuallyPaused) continue;
		if (!IsSiteOperational(*this, Map, Forces, *Site)
			|| (!Actor->StateId.IsNone() && Status->ControllerStateId != Actor->StateId))
		{
			PauseRestoration(*this, *Task, TEXT("Reparaturstandort oder Ziel nicht kontrolliert"));
			continue;
		}
		int32& UsedWork = UsedRepairWork.FindOrAdd(Site->Id);
		const int32 AvailableWork = FMath::Max(0, Site->RepairWorkHoursPerHour * TimeQuanta - UsedWork);
		const int32 Work = FMath::Min(AvailableWork, Task->RequiredWorkHours - Task->CompletedWorkHours);
		if (Work <= 0)
		{
			PauseRestoration(*this, *Task, TEXT("Reparaturkapazitaet belegt"));
			continue;
		}
		bool bMaterialsAvailable = true;
		for (const FMilStrategicResourceAmount& Material : Site->RepairMaterialsPerWorkHour)
			bMaterialsAvailable &= GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
				Task->StockpileId, Material.ResourceId, true) >= Material.Quantity * Work;
		if (!bMaterialsAvailable)
		{
			PauseRestoration(*this, *Task, TEXT("Reparatur wartet auf Material"));
			continue;
		}
		const FMilStrategicActorState* ActorState = FindActorState(Task->ActorId);
		bool bBooked = true;
		for (const FMilStrategicResourceAmount& Material : Site->RepairMaterialsPerWorkHour)
		{
			const int64 Quantity = Material.Quantity * Work;
			bBooked &= ReserveResource(Forces, Logistics, Task->ActorId,
				ActorState ? ActorState->ControlMode : EMilStrategicControlMode::Inactive,
				EMilStrategicResourceContainerType::Stockpile, Task->StockpileId,
				Material.ResourceId, Quantity, TEXT("Material fuer Infrastrukturreparatur"));
		}
		if (!bBooked)
		{
			PauseRestoration(*this, *Task, TEXT("Reparaturmaterial konnte nicht reserviert werden"));
			continue;
		}
		for (const FMilStrategicResourceAmount& Material : Site->RepairMaterialsPerWorkHour)
			bBooked &= ConsumeStockpileResource(Logistics, Task->StockpileId, Material.ResourceId,
				Material.Quantity * Work, true, TEXT("Infrastrukturreparatur verbraucht Material"));
		if (!bBooked)
		{
			PauseRestoration(*this, *Task, TEXT("Reparaturmaterial konnte nicht gebucht werden"));
			continue;
		}
		UsedWork += Work;
		Task->CompletedWorkHours += Work;
		const double Alpha = FMath::Clamp(static_cast<double>(Task->CompletedWorkHours)
			/ static_cast<double>(Task->RequiredWorkHours), 0.0, 1.0);
		const double Capacity = FMath::Lerp(Task->StartingCapacityFactor, Task->TargetCapacityFactor, Alpha);
		const bool bCompleted = Task->CompletedWorkHours >= Task->RequiredWorkHours;
		const EMilInfrastructureCondition Condition = bCompleted
			? (Capacity >= 1.0 - UE_DOUBLE_SMALL_NUMBER ? EMilInfrastructureCondition::Intact
				: EMilInfrastructureCondition::Restricted)
			: EMilInfrastructureCondition::Repairing;
		SetInfrastructureCondition(Map, Task->ObjectId, Task->bTransportLink, Condition, Capacity,
			static_cast<double>(Task->RequiredWorkHours - Task->CompletedWorkHours),
			bCompleted ? TEXT("Materialgestuetzte Reparatur abgeschlossen")
				: TEXT("Materialgestuetzte Reparatur fortgeschritten"), Status->ControllerStateId);
		Task->Status = bCompleted ? EMilStrategicRestorationTaskStatus::Completed
			: EMilStrategicRestorationTaskStatus::Active;
		++Task->Revision;
		Task->ChangedAt = CurrentTime;
		Task->ChangeReason = bCompleted ? TEXT("Reparaturauftrag abgeschlossen")
			: TEXT("Reparaturarbeit gebucht");
		AddFacilityEvent(*this, bCompleted ? TEXT("RestorationCompleted") : TEXT("RestorationProgressed"),
			Task->Id, Task->ChangeReason);
	}
}

bool FMilWorldMapSession::ValidateLogisticsFacilityState(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	TArray<FString>& OutErrors) const
{
	TSet<FName> ProductionIds;
	for (const FMilStrategicProductionOrder& Order : ProductionOrders)
	{
		const FMilStrategicLogisticsSiteDefinition* Site = Logistics.FindSite(Order.SiteId);
		const FMilStrategicProductionRecipe* Recipe = Logistics.FindProductionRecipe(Order.RecipeId);
		const FMilStrategicStockpileState* Stockpile = FindStrategicStockpile(Order.StockpileId);
		const bool bTerminal = Order.Status == EMilStrategicProductionOrderStatus::Completed
			|| Order.Status == EMilStrategicProductionOrderStatus::Cancelled;
		if (Order.Id.IsNone() || ProductionIds.Contains(Order.Id) || !Forces.FindActor(Order.ActorId)
			|| !Site || !Recipe || !Stockpile || (Site && Site->OwnerActorId != Order.ActorId)
			|| (Site && Site->StockpileId != Order.StockpileId) || Order.RequestedBatches <= 0
			|| (Recipe && Order.RequestedBatches > Recipe->MaximumBatchesPerOrder)
			|| Order.CompletedBatches < 0 || Order.CompletedBatches > Order.RequestedBatches
			|| Order.ProgressHours < 0.0 || (Recipe && Order.ProgressHours >= Recipe->CycleHours)
			|| (bTerminal && Order.bInputsReservedForCurrentBatch)
			|| (Order.Status == EMilStrategicProductionOrderStatus::Completed
				&& Order.CompletedBatches != Order.RequestedBatches)
			|| Order.Revision < 1 || Order.CreatedAt.GetTicks() <= 0
			|| Order.ChangedAt < Order.CreatedAt || Order.ChangeReason.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Produktionsauftrag: %s"), *Order.Id.ToString()));
		}
		ProductionIds.Add(Order.Id);
	}

	TSet<FName> RestorationIds;
	TSet<FString> ActiveObjects;
	for (const FMilStrategicRestorationTask& Task : RestorationTasks)
	{
		const FMilStrategicLogisticsSiteDefinition* Site = Logistics.FindSite(Task.SiteId);
		const FMilStrategicStockpileState* Stockpile = FindStrategicStockpile(Task.StockpileId);
		const bool bExists = Task.bTransportLink
			? Map.TransportLinks.ContainsByPredicate([&Task](const FMilTransportLink& Link) { return Link.Id == Task.ObjectId; })
			: Map.FindNode(Task.ObjectId) != nullptr;
		const bool bTerminal = Task.Status == EMilStrategicRestorationTaskStatus::Completed
			|| Task.Status == EMilStrategicRestorationTaskStatus::Cancelled;
		const FString ObjectKey = FString::Printf(TEXT("%d:%s"), Task.bTransportLink ? 1 : 0,
			*Task.ObjectId.ToString());
		if (Task.Id.IsNone() || RestorationIds.Contains(Task.Id) || !Forces.FindActor(Task.ActorId)
			|| !Site || !Stockpile || !bExists || (Site && Site->OwnerActorId != Task.ActorId)
			|| (Site && (Site->StockpileId != Task.StockpileId
				|| !HasCapability(*Site, EMilStrategicLogisticsSiteCapability::Repair)))
			|| Task.StartingCapacityFactor < 0.0 || Task.StartingCapacityFactor >= Task.TargetCapacityFactor
			|| Task.TargetCapacityFactor > 1.0 || Task.RequiredWorkHours <= 0
			|| Task.CompletedWorkHours < 0 || Task.CompletedWorkHours > Task.RequiredWorkHours
			|| (!bTerminal && ActiveObjects.Contains(ObjectKey))
			|| (Task.Status == EMilStrategicRestorationTaskStatus::Completed
				&& Task.CompletedWorkHours != Task.RequiredWorkHours)
			|| Task.Revision < 1 || Task.CreatedAt.GetTicks() <= 0
			|| Task.ChangedAt < Task.CreatedAt || Task.ChangeReason.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Reparaturauftrag: %s"), *Task.Id.ToString()));
		}
		if (!bTerminal) ActiveObjects.Add(ObjectKey);
		RestorationIds.Add(Task.Id);
	}
	return OutErrors.IsEmpty();
}
