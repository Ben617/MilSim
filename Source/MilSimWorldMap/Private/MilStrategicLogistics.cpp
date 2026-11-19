#include "MilStrategicLogistics.h"

#include "MilStrategicSimulation.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
	int64 FindAmount(const TArray<FMilStrategicResourceAmount>& Amounts, FName ResourceId)
	{
		const FMilStrategicResourceAmount* Amount = Amounts.FindByPredicate(
			[ResourceId](const FMilStrategicResourceAmount& Candidate)
			{
				return Candidate.ResourceId == ResourceId;
			});
		return Amount ? Amount->Quantity : 0;
	}

	void SetAmount(TArray<FMilStrategicResourceAmount>& Amounts, FName ResourceId, int64 Quantity)
	{
		FMilStrategicResourceAmount* Amount = Amounts.FindByPredicate(
			[ResourceId](const FMilStrategicResourceAmount& Candidate)
			{
				return Candidate.ResourceId == ResourceId;
			});
		if (Amount)
		{
			Amount->Quantity = Quantity;
			return;
		}
		FMilStrategicResourceAmount& Added = Amounts.AddDefaulted_GetRef();
		Added.ResourceId = ResourceId;
		Added.Quantity = Quantity;
	}

	FString MakeContainerKey(EMilStrategicResourceContainerType Type, FName Id)
	{
		return FString::Printf(TEXT("%d:%s"), static_cast<int32>(Type), *Id.ToString());
	}

	EMilStrategicSupplyLevel DetermineSupplyLevel(int64 Available,
		const FMilStrategicLogisticsProfileEntry& Entry)
	{
		if (Available <= 0) return EMilStrategicSupplyLevel::Depleted;
		if (Available <= Entry.CriticalQuantity) return EMilStrategicSupplyLevel::Critical;
		if (Available < Entry.MinimumQuantity) return EMilStrategicSupplyLevel::Low;
		return EMilStrategicSupplyLevel::Sufficient;
	}

	struct FMutableInventoryView
	{
		FMilStrategicResourceInventoryState* Inventory = nullptr;
		FName OwnerActorId;
		FMilStrategicStockpileState* Stockpile = nullptr;
	};

	FMutableInventoryView ResolveMutableInventory(FMilWorldMapSession& Session,
		EMilStrategicResourceContainerType Type, FName Id)
	{
		FMutableInventoryView Result;
		if (Type == EMilStrategicResourceContainerType::Stockpile)
		{
			Result.Stockpile = Session.FindStrategicStockpile(Id);
			if (Result.Stockpile)
			{
				Result.Inventory = &Result.Stockpile->Inventory;
				Result.OwnerActorId = Result.Stockpile->OwnerActorId;
			}
			return Result;
		}
		if (Type == EMilStrategicResourceContainerType::Shipment)
		{
			if (FMilStrategicShipmentState* Shipment = Session.FindShipment(Id))
			{
				Result.Inventory = &Shipment->Cargo;
				Result.OwnerActorId = Shipment->ActorId;
			}
			return Result;
		}
		FMilStrategicFormationSupplyState* Supply = Session.FindFormationSupply(Id);
		FMilStrategicFormation* Formation = Session.FindFormation(Id);
		if (Supply && Formation)
		{
			Result.Inventory = &Supply->Inventory;
			Result.OwnerActorId = Formation->ActorId;
		}
		return Result;
	}

	bool IsAuthorized(const FMilWorldMapSession& Session, FName ActorId,
		EMilStrategicControlMode Mode, FName OwnerActorId)
	{
		const FMilStrategicActorState* State = Session.FindActorState(ActorId);
		return (Mode == EMilStrategicControlMode::Human || Mode == EMilStrategicControlMode::AI)
			&& State && State->ControlMode == Mode && ActorId == OwnerActorId;
	}

	bool FitsStockpileCapacity(const FMilStrategicStockpileState* Stockpile,
		const FMilStrategicLogisticsPackage& Logistics, FName ChangedResourceId, int64 NewQuantity)
	{
		if (!Stockpile) return true;
		double Kilograms = 0.0;
		double CubicMeters = 0.0;
		for (const FMilStrategicResourceAmount& Amount : Stockpile->Inventory.Amounts)
		{
			const FMilStrategicResourceDefinition* Definition = Logistics.FindResource(Amount.ResourceId);
			if (!Definition) continue;
			const int64 Quantity = Amount.ResourceId == ChangedResourceId ? NewQuantity : Amount.Quantity;
			Kilograms += Definition->KilogramsPerUnit * static_cast<double>(Quantity);
			CubicMeters += Definition->CubicMetersPerUnit * static_cast<double>(Quantity);
		}
		if (!Stockpile->Inventory.Amounts.ContainsByPredicate([ChangedResourceId](const auto& Amount)
		{
			return Amount.ResourceId == ChangedResourceId;
		}))
		{
			if (const FMilStrategicResourceDefinition* Definition = Logistics.FindResource(ChangedResourceId))
			{
				Kilograms += Definition->KilogramsPerUnit * static_cast<double>(NewQuantity);
				CubicMeters += Definition->CubicMetersPerUnit * static_cast<double>(NewQuantity);
			}
		}
		return (Stockpile->CapacityKilograms <= 0
				|| Kilograms <= static_cast<double>(Stockpile->CapacityKilograms) + UE_DOUBLE_SMALL_NUMBER)
			&& (Stockpile->CapacityCubicMeters <= 0
				|| CubicMeters <= static_cast<double>(Stockpile->CapacityCubicMeters) + UE_DOUBLE_SMALL_NUMBER);
	}

	void AppendTransaction(FMilWorldMapSession& Session, EMilStrategicResourceTransactionType Type,
		EMilStrategicResourceContainerType ContainerType, FName ContainerId, FName ResourceId,
		FMilStrategicResourceInventoryState& Inventory, int64 PreviousQuantity, int64 NewQuantity,
		int64 PreviousReserved, int64 NewReserved, FName RequestingActorId, FName RelatedTransactionId,
		const FString& Reason)
	{
		FMilStrategicResourceTransaction& Transaction = Session.ResourceTransactions.AddDefaulted_GetRef();
		Transaction.Id = FName(*FString::Printf(TEXT("resource-transaction:%08d"),
			Session.ResourceTransactions.Num()));
		Transaction.Type = Type;
		Transaction.ContainerType = ContainerType;
		Transaction.ContainerId = ContainerId;
		Transaction.ResourceId = ResourceId;
		Transaction.PreviousQuantity = PreviousQuantity;
		Transaction.NewQuantity = NewQuantity;
		Transaction.PreviousReservedQuantity = PreviousReserved;
		Transaction.NewReservedQuantity = NewReserved;
		Transaction.Revision = Inventory.Revision + 1;
		Transaction.RequestingActorId = RequestingActorId;
		Transaction.RelatedTransactionId = RelatedTransactionId;
		Transaction.ChangedAt = Session.CurrentTime;
		Transaction.Reason = Reason;
		Inventory.Revision = Transaction.Revision;
		Inventory.ChangedAt = Transaction.ChangedAt;
		Inventory.ChangeReason = Reason;
	}

	bool HasStableLogisticsId(FName Id)
	{
		return !Id.IsNone() && Id.ToString().Contains(TEXT(":"));
	}

	bool HasValidResourceAmounts(const TArray<FMilStrategicResourceAmount>& Amounts,
		const FMilStrategicLogisticsPackage& Package)
	{
		TSet<FName> ResourceIds;
		for (const FMilStrategicResourceAmount& Amount : Amounts)
		{
			if (!Package.FindResource(Amount.ResourceId) || ResourceIds.Contains(Amount.ResourceId)
				|| Amount.Quantity < 0)
			{
				return false;
			}
			ResourceIds.Add(Amount.ResourceId);
		}
		return true;
	}
}

FMilStrategicStockpileState* FMilWorldMapSession::FindStrategicStockpile(FName Id)
{
	return StrategicStockpiles.FindByPredicate([Id](const FMilStrategicStockpileState& State)
	{
		return State.Id == Id;
	});
}

const FMilStrategicStockpileState* FMilWorldMapSession::FindStrategicStockpile(FName Id) const
{
	return StrategicStockpiles.FindByPredicate([Id](const FMilStrategicStockpileState& State)
	{
		return State.Id == Id;
	});
}

FMilStrategicFormationSupplyState* FMilWorldMapSession::FindFormationSupply(FName FormationId)
{
	return FormationSupplyStates.FindByPredicate([FormationId](const FMilStrategicFormationSupplyState& State)
	{
		return State.FormationId == FormationId;
	});
}

const FMilStrategicFormationSupplyState* FMilWorldMapSession::FindFormationSupply(FName FormationId) const
{
	return FormationSupplyStates.FindByPredicate([FormationId](const FMilStrategicFormationSupplyState& State)
	{
		return State.FormationId == FormationId;
	});
}

int64 FMilWorldMapSession::GetResourceQuantity(EMilStrategicResourceContainerType ContainerType,
	FName ContainerId, FName ResourceId, bool bAvailableOnly) const
{
	const FMilStrategicResourceInventoryState* Inventory = nullptr;
	if (ContainerType == EMilStrategicResourceContainerType::Stockpile)
	{
		if (const FMilStrategicStockpileState* State = FindStrategicStockpile(ContainerId))
			Inventory = &State->Inventory;
	}
	else if (ContainerType == EMilStrategicResourceContainerType::Formation)
	{
		if (const FMilStrategicFormationSupplyState* State = FindFormationSupply(ContainerId))
			Inventory = &State->Inventory;
	}
	else if (const FMilStrategicShipmentState* Shipment = FindShipment(ContainerId))
	{
		Inventory = &Shipment->Cargo;
	}
	if (!Inventory || !Inventory->bAmountsKnown) return 0;
	const int64 Total = FindAmount(Inventory->Amounts, ResourceId);
	return bAvailableOnly ? Total - FindAmount(Inventory->ReservedAmounts, ResourceId) : Total;
}

bool FMilWorldMapSession::ReserveResource(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, EMilStrategicResourceContainerType ContainerType,
	FName ContainerId, FName ResourceId, int64 Quantity, const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	ResourceId = Logistics.ResolveAlias(ResourceId);
	FMutableInventoryView View = ResolveMutableInventory(*this, ContainerType, ContainerId);
	if (!View.Inventory || !Logistics.FindResource(ResourceId)) return Fail(TEXT("Unbekannter Ressourcenbehaelter oder Ressourcentyp"));
	if (!IsAuthorized(*this, RequestingActorId, RequestingMode, View.OwnerActorId))
		return Fail(TEXT("Akteur darf diesen Bestand nicht reservieren"));
	if (!View.Inventory->bAmountsKnown || Quantity <= 0 || Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Reservierung benoetigt bekannten Bestand, positive Menge und Begruendung"));
	const int64 Total = FindAmount(View.Inventory->Amounts, ResourceId);
	const int64 Reserved = FindAmount(View.Inventory->ReservedAmounts, ResourceId);
	if (Quantity > Total - Reserved) return Fail(TEXT("Nicht genuegend verfuegbarer Bestand"));
	SetAmount(View.Inventory->ReservedAmounts, ResourceId, Reserved + Quantity);
	AppendTransaction(*this, EMilStrategicResourceTransactionType::Reserve, ContainerType, ContainerId,
		ResourceId, *View.Inventory, Total, Total, Reserved, Reserved + Quantity, RequestingActorId,
		NAME_None, Reason.TrimStartAndEnd());
	RefreshSupplyDemands(Logistics);
	return true;
}

bool FMilWorldMapSession::ReleaseResourceReservation(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, EMilStrategicResourceContainerType ContainerType,
	FName ContainerId, FName ResourceId, int64 Quantity, const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	ResourceId = Logistics.ResolveAlias(ResourceId);
	FMutableInventoryView View = ResolveMutableInventory(*this, ContainerType, ContainerId);
	if (!View.Inventory || !Logistics.FindResource(ResourceId)) return Fail(TEXT("Unbekannter Ressourcenbehaelter oder Ressourcentyp"));
	if (!IsAuthorized(*this, RequestingActorId, RequestingMode, View.OwnerActorId))
		return Fail(TEXT("Akteur darf diese Reservierung nicht freigeben"));
	const int64 Total = FindAmount(View.Inventory->Amounts, ResourceId);
	const int64 Reserved = FindAmount(View.Inventory->ReservedAmounts, ResourceId);
	if (!View.Inventory->bAmountsKnown || Quantity <= 0 || Quantity > Reserved
		|| Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Freigabe benoetigt bekannte ausreichende Reservierung und Begruendung"));
	SetAmount(View.Inventory->ReservedAmounts, ResourceId, Reserved - Quantity);
	AppendTransaction(*this, EMilStrategicResourceTransactionType::Release, ContainerType, ContainerId,
		ResourceId, *View.Inventory, Total, Total, Reserved, Reserved - Quantity, RequestingActorId,
		NAME_None, Reason.TrimStartAndEnd());
	RefreshSupplyDemands(Logistics);
	return true;
}

bool FMilWorldMapSession::TransferResource(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, EMilStrategicResourceContainerType SourceType,
	FName SourceId, EMilStrategicResourceContainerType DestinationType, FName DestinationId,
	FName ResourceId, int64 Quantity, const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	ResourceId = Logistics.ResolveAlias(ResourceId);
	FMutableInventoryView Source = ResolveMutableInventory(*this, SourceType, SourceId);
	FMutableInventoryView Destination = ResolveMutableInventory(*this, DestinationType, DestinationId);
	if (!Source.Inventory || !Destination.Inventory || (SourceType == DestinationType && SourceId == DestinationId)
		|| !Logistics.FindResource(ResourceId))
		return Fail(TEXT("Transfer benoetigt zwei verschiedene bekannte Behaelter und eine Ressource"));
	if (!IsAuthorized(*this, RequestingActorId, RequestingMode, Source.OwnerActorId)
		|| Destination.OwnerActorId != RequestingActorId)
		return Fail(TEXT("Akteur muss Quelle und Ziel des Transfers kontrollieren"));
	if (!Source.Inventory->bAmountsKnown || !Destination.Inventory->bAmountsKnown || Quantity <= 0
		|| Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Transfer benoetigt bekannte Bestaende, positive Menge und Begruendung"));
	const int64 SourceTotal = FindAmount(Source.Inventory->Amounts, ResourceId);
	const int64 SourceReserved = FindAmount(Source.Inventory->ReservedAmounts, ResourceId);
	const int64 DestinationTotal = FindAmount(Destination.Inventory->Amounts, ResourceId);
	const int64 DestinationReserved = FindAmount(Destination.Inventory->ReservedAmounts, ResourceId);
	if (Quantity > SourceTotal - SourceReserved) return Fail(TEXT("Transferquelle besitzt nicht genuegend freien Bestand"));
	if (!FitsStockpileCapacity(Destination.Stockpile, Logistics, ResourceId, DestinationTotal + Quantity))
		return Fail(TEXT("Transferziel besitzt nicht genuegend Lagerkapazitaet"));
	const FName TransferId(*FString::Printf(TEXT("resource-transfer:%08d"), ResourceTransactions.Num() + 1));
	SetAmount(Source.Inventory->Amounts, ResourceId, SourceTotal - Quantity);
	SetAmount(Destination.Inventory->Amounts, ResourceId, DestinationTotal + Quantity);
	AppendTransaction(*this, EMilStrategicResourceTransactionType::TransferOut, SourceType, SourceId,
		ResourceId, *Source.Inventory, SourceTotal, SourceTotal - Quantity, SourceReserved, SourceReserved,
		RequestingActorId, TransferId, Reason.TrimStartAndEnd());
	AppendTransaction(*this, EMilStrategicResourceTransactionType::TransferIn, DestinationType, DestinationId,
		ResourceId, *Destination.Inventory, DestinationTotal, DestinationTotal + Quantity,
		DestinationReserved, DestinationReserved, RequestingActorId, TransferId, Reason.TrimStartAndEnd());
	RefreshSupplyDemands(Logistics);
	return true;
}

bool FMilWorldMapSession::CorrectResourceAmount(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, EMilStrategicResourceContainerType ContainerType,
	FName ContainerId, FName ResourceId, int64 NewQuantity, const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	ResourceId = Logistics.ResolveAlias(ResourceId);
	FMutableInventoryView View = ResolveMutableInventory(*this, ContainerType, ContainerId);
	if (!View.Inventory || !Logistics.FindResource(ResourceId)) return Fail(TEXT("Unbekannter Ressourcenbehaelter oder Ressourcentyp"));
	if (!IsAuthorized(*this, RequestingActorId, RequestingMode, View.OwnerActorId))
		return Fail(TEXT("Akteur darf diesen Bestand nicht korrigieren"));
	const int64 Previous = FindAmount(View.Inventory->Amounts, ResourceId);
	const int64 Reserved = FindAmount(View.Inventory->ReservedAmounts, ResourceId);
	if (!View.Inventory->bAmountsKnown || NewQuantity < Reserved || NewQuantity < 0
		|| NewQuantity == Previous || Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Korrektur benoetigt bekannten geaenderten Bestand oberhalb der Reservierung und Begruendung"));
	if (!FitsStockpileCapacity(View.Stockpile, Logistics, ResourceId, NewQuantity))
		return Fail(TEXT("Korrigierter Bestand ueberschreitet die Lagerkapazitaet"));
	SetAmount(View.Inventory->Amounts, ResourceId, NewQuantity);
	AppendTransaction(*this, EMilStrategicResourceTransactionType::Correction, ContainerType, ContainerId,
		ResourceId, *View.Inventory, Previous, NewQuantity, Reserved, Reserved, RequestingActorId,
		NAME_None, Reason.TrimStartAndEnd());
	RefreshSupplyDemands(Logistics);
	return true;
}

void FMilWorldMapSession::RefreshSupplyDemands(const FMilStrategicLogisticsPackage& Logistics)
{
	SupplyDemands.Reset();
	for (FMilStrategicFormationSupplyState& Supply : FormationSupplyStates)
	{
		const FMilStrategicFormation* Formation = FindFormation(Supply.FormationId);
		const FMilStrategicLogisticsProfileDefinition* Profile = Logistics.FindProfile(Supply.ProfileId);
		Supply.SupplyStatusUpdatedAt = CurrentTime;
		if (!Formation || !Profile || !Supply.Inventory.bAmountsKnown)
		{
			Supply.SupplyLevel = EMilStrategicSupplyLevel::Unknown;
			Supply.LogisticalReadiness = 0.0;
			Supply.EnduranceHours = -1.0;
			continue;
		}
		Supply.SupplyLevel = EMilStrategicSupplyLevel::Sufficient;
		Supply.LogisticalReadiness = 1.0;
		Supply.EnduranceHours = -1.0;
		for (const FMilStrategicLogisticsProfileEntry& Entry : Profile->Resources)
		{
			const int64 Available = FMath::Max<int64>(0,
				FindAmount(Supply.Inventory.Amounts, Entry.ResourceId)
				- FindAmount(Supply.Inventory.ReservedAmounts, Entry.ResourceId));
			const EMilStrategicSupplyLevel Level = DetermineSupplyLevel(Available, Entry);
			if (static_cast<int32>(Level) > static_cast<int32>(Supply.SupplyLevel))
				Supply.SupplyLevel = Level;
			if (Entry.TargetQuantity > 0)
			{
				Supply.LogisticalReadiness = FMath::Min(Supply.LogisticalReadiness,
					FMath::Clamp(static_cast<double>(Available) / static_cast<double>(Entry.TargetQuantity), 0.0, 1.0));
			}
			int64 HourlyConsumption = Entry.StationaryConsumptionPerHour;
			if (Formation->Condition.Availability == EMilStrategicAvailability::Reserve)
				HourlyConsumption = Entry.ReserveConsumptionPerHour;
			else if (Formation->MovementState == EMilStrategicMovementState::Moving)
				HourlyConsumption = Entry.MovingConsumptionPerHour;
			const double Hours = HourlyConsumption > 0
				? static_cast<double>(Available) / static_cast<double>(HourlyConsumption)
				: -1.0;
			if (Hours >= 0.0 && (Supply.EnduranceHours < 0.0 || Hours < Supply.EnduranceHours))
				Supply.EnduranceHours = Hours;
			if (Available >= Entry.TargetQuantity) continue;
			FMilStrategicSupplyDemandState& Demand = SupplyDemands.AddDefaulted_GetRef();
			Demand.Id = FName(*FString::Printf(TEXT("demand:%s:%s"),
				*Supply.FormationId.ToString(), *Entry.ResourceId.ToString()));
			Demand.FormationId = Supply.FormationId;
			Demand.ResourceId = Entry.ResourceId;
			Demand.RequiredQuantity = Entry.TargetQuantity - Available;
			const double Severity = Level == EMilStrategicSupplyLevel::Depleted ? 0.4
				: Level == EMilStrategicSupplyLevel::Critical ? 0.3
				: Level == EMilStrategicSupplyLevel::Low ? 0.15 : 0.0;
			Demand.Priority = FMath::Clamp(Supply.Priority + Severity, 0.0, 1.0);
			Demand.SupplyLevel = Level;
			Demand.HoursOfSupply = Hours;
			Demand.UpdatedAt = CurrentTime;
		}
	}
	SupplyDemands.Sort([](const FMilStrategicSupplyDemandState& A,
		const FMilStrategicSupplyDemandState& B)
	{
		return A.Id.ToString() < B.Id.ToString();
	});
}

bool FMilWorldMapSession::ConsumeFormationResource(const FMilStrategicLogisticsPackage& Logistics,
	FName FormationId, FName ResourceId, int64 RequestedQuantity, bool bConsumeReserved,
	const FString& Reason)
{
	FMilStrategicFormationSupplyState* Supply = FindFormationSupply(FormationId);
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	ResourceId = Logistics.ResolveAlias(ResourceId);
	if (!Supply || !Formation || !Supply->Inventory.bAmountsKnown || !Logistics.FindResource(ResourceId)
		|| RequestedQuantity <= 0 || Reason.TrimStartAndEnd().IsEmpty()) return false;
	const int64 Total = FindAmount(Supply->Inventory.Amounts, ResourceId);
	const int64 Reserved = FindAmount(Supply->Inventory.ReservedAmounts, ResourceId);
	int64 Maximum = bConsumeReserved ? Reserved : Total - Reserved;
	if (bConsumeReserved && Formation->Order.ReservedFuelResourceId == ResourceId)
		Maximum = FMath::Min(Maximum, Formation->Order.ReservedFuelQuantity);
	const int64 Consumed = FMath::Min(RequestedQuantity, FMath::Max<int64>(0, Maximum));
	if (Consumed <= 0) return false;
	const int64 NewReserved = bConsumeReserved ? Reserved - Consumed : Reserved;
	SetAmount(Supply->Inventory.Amounts, ResourceId, Total - Consumed);
	SetAmount(Supply->Inventory.ReservedAmounts, ResourceId, NewReserved);
	AppendTransaction(*this, EMilStrategicResourceTransactionType::Consumption,
		EMilStrategicResourceContainerType::Formation, FormationId, ResourceId, Supply->Inventory,
		Total, Total - Consumed, Reserved, NewReserved, Formation->ActorId, NAME_None,
		Reason.TrimStartAndEnd());
	if (bConsumeReserved && Formation->Order.ReservedFuelResourceId == ResourceId)
		Formation->Order.ReservedFuelQuantity = FMath::Max<int64>(0,
			Formation->Order.ReservedFuelQuantity - Consumed);
	return true;
}

bool FMilWorldMapSession::ConsumeStockpileResource(const FMilStrategicLogisticsPackage& Logistics,
	FName StockpileId, FName ResourceId, int64 RequestedQuantity, bool bConsumeReserved,
	const FString& Reason)
{
	FMilStrategicStockpileState* Stockpile = FindStrategicStockpile(StockpileId);
	ResourceId = Logistics.ResolveAlias(ResourceId);
	if (!Stockpile || !Stockpile->Inventory.bAmountsKnown || !Logistics.FindResource(ResourceId)
		|| RequestedQuantity <= 0 || Reason.TrimStartAndEnd().IsEmpty()) return false;
	const int64 Total = FindAmount(Stockpile->Inventory.Amounts, ResourceId);
	const int64 Reserved = FindAmount(Stockpile->Inventory.ReservedAmounts, ResourceId);
	const int64 Maximum = bConsumeReserved ? Reserved : Total - Reserved;
	if (RequestedQuantity > FMath::Max<int64>(0, Maximum)) return false;
	const int64 NewReserved = bConsumeReserved ? Reserved - RequestedQuantity : Reserved;
	SetAmount(Stockpile->Inventory.Amounts, ResourceId, Total - RequestedQuantity);
	SetAmount(Stockpile->Inventory.ReservedAmounts, ResourceId, NewReserved);
	AppendTransaction(*this, EMilStrategicResourceTransactionType::Consumption,
		EMilStrategicResourceContainerType::Stockpile, StockpileId, ResourceId, Stockpile->Inventory,
		Total, Total - RequestedQuantity, Reserved, NewReserved, Stockpile->OwnerActorId, NAME_None,
		Reason.TrimStartAndEnd());
	return true;
}

bool FMilWorldMapSession::ProduceStockpileResource(const FMilStrategicLogisticsPackage& Logistics,
	FName StockpileId, FName ResourceId, int64 Quantity, const FString& Reason)
{
	FMilStrategicStockpileState* Stockpile = FindStrategicStockpile(StockpileId);
	ResourceId = Logistics.ResolveAlias(ResourceId);
	if (!Stockpile || !Stockpile->Inventory.bAmountsKnown || !Logistics.FindResource(ResourceId)
		|| Quantity <= 0 || Reason.TrimStartAndEnd().IsEmpty()) return false;
	const int64 Total = FindAmount(Stockpile->Inventory.Amounts, ResourceId);
	const int64 Reserved = FindAmount(Stockpile->Inventory.ReservedAmounts, ResourceId);
	if (Quantity > MAX_int64 - Total
		|| !FitsStockpileCapacity(Stockpile, Logistics, ResourceId, Total + Quantity)) return false;
	SetAmount(Stockpile->Inventory.Amounts, ResourceId, Total + Quantity);
	AppendTransaction(*this, EMilStrategicResourceTransactionType::Production,
		EMilStrategicResourceContainerType::Stockpile, StockpileId, ResourceId, Stockpile->Inventory,
		Total, Total + Quantity, Reserved, Reserved, Stockpile->OwnerActorId, NAME_None,
		Reason.TrimStartAndEnd());
	return true;
}

void FMilWorldMapSession::ReleaseUnusedFormationFuel(const FMilStrategicLogisticsPackage& Logistics,
	FName FormationId, const FString& Reason)
{
	FMilStrategicFormationSupplyState* Supply = FindFormationSupply(FormationId);
	FMilStrategicFormation* Formation = FindFormation(FormationId);
	if (!Supply || !Formation || Formation->Order.ReservedFuelResourceId.IsNone()
		|| Formation->Order.ReservedFuelQuantity <= 0) return;
	const FName ResourceId = Logistics.ResolveAlias(Formation->Order.ReservedFuelResourceId);
	const int64 Total = FindAmount(Supply->Inventory.Amounts, ResourceId);
	const int64 Reserved = FindAmount(Supply->Inventory.ReservedAmounts, ResourceId);
	const int64 Released = FMath::Min(Reserved, Formation->Order.ReservedFuelQuantity);
	if (Released > 0)
	{
		SetAmount(Supply->Inventory.ReservedAmounts, ResourceId, Reserved - Released);
		AppendTransaction(*this, EMilStrategicResourceTransactionType::Release,
			EMilStrategicResourceContainerType::Formation, FormationId, ResourceId, Supply->Inventory,
			Total, Total, Reserved, Reserved - Released, Formation->ActorId, NAME_None, Reason);
	}
	Formation->Order.ReservedFuelResourceId = NAME_None;
	Formation->Order.ReservedFuelQuantity = 0;
}

bool FMilWorldMapSession::LoseShipmentCargo(const FMilStrategicLogisticsPackage& Logistics,
	FName ShipmentId, double LossFraction, const FString& Reason,
	TArray<FMilStrategicResourceAmount>* OutLosses)
{
	FMilStrategicShipmentState* Shipment = FindShipment(ShipmentId);
	if (OutLosses) OutLosses->Reset();
	if (!Shipment || Shipment->Status == EMilStrategicShipmentStatus::Delivered
		|| Shipment->Status == EMilStrategicShipmentStatus::Cancelled
		|| LossFraction <= 0.0 || LossFraction > 1.0 || Reason.TrimStartAndEnd().IsEmpty()) return false;
	bool bChanged = false;
	for (FMilStrategicResourceAmount& Amount : Shipment->Cargo.Amounts)
	{
		if (!Logistics.FindResource(Amount.ResourceId) || Amount.Quantity <= 0) continue;
		const int64 Previous = Amount.Quantity;
		const int64 Lost = FMath::Clamp<int64>(FMath::FloorToInt64(
			static_cast<double>(Previous) * LossFraction), 0, Previous);
		if (Lost <= 0) continue;
		const int64 Reserved = FindAmount(Shipment->Cargo.ReservedAmounts, Amount.ResourceId);
		Amount.Quantity -= Lost;
		AppendTransaction(*this, EMilStrategicResourceTransactionType::Loss,
			EMilStrategicResourceContainerType::Shipment, ShipmentId, Amount.ResourceId, Shipment->Cargo,
			Previous, Amount.Quantity, Reserved, Reserved, Shipment->ActorId, NAME_None,
			Reason.TrimStartAndEnd());
		if (OutLosses)
		{
			FMilStrategicResourceAmount& Loss = OutLosses->AddDefaulted_GetRef();
			Loss.ResourceId = Amount.ResourceId;
			Loss.Quantity = Lost;
		}
		bChanged = true;
	}
	return bChanged;
}

bool FMilWorldMapSession::ValidateLogisticsState(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	TArray<FString>& OutErrors) const
{
	struct FReplayInventory
	{
		TMap<FName, int64> Amounts;
		TMap<FName, int64> Reserved;
		int32 Revision = 1;
		const FMilStrategicResourceInventoryState* Final = nullptr;
		FName OwnerActorId;
	};
	TMap<FString, FReplayInventory> Replay;
	auto AddAmounts = [&OutErrors, &Logistics](const TArray<FMilStrategicResourceAmount>& Values,
		TMap<FName, int64>& Target, const FString& Label)
	{
		TSet<FName> Seen;
		for (const FMilStrategicResourceAmount& Value : Values)
		{
			if (!Logistics.FindResource(Value.ResourceId) || Seen.Contains(Value.ResourceId)
				|| Value.Quantity < 0)
			{
				OutErrors.Add(FString::Printf(TEXT("Ungueltige Ressourcenmenge in %s: %s"),
					*Label, *Value.ResourceId.ToString()));
			}
			Seen.Add(Value.ResourceId);
			Target.Add(Value.ResourceId, Value.Quantity);
		}
	};
	auto ValidateInventory = [&OutErrors, &AddAmounts](const FMilStrategicResourceInventoryState& Inventory,
		FReplayInventory& State, const FString& Label)
	{
		TMap<FName, int64> CurrentAmounts;
		TMap<FName, int64> CurrentReserved;
		AddAmounts(Inventory.Amounts, CurrentAmounts, Label);
		AddAmounts(Inventory.ReservedAmounts, CurrentReserved, Label + TEXT(" Reservierung"));
		for (const TPair<FName, int64>& Pair : CurrentReserved)
		{
			if (Pair.Value > CurrentAmounts.FindRef(Pair.Key))
				OutErrors.Add(FString::Printf(TEXT("Reservierung uebersteigt Bestand in %s: %s"),
					*Label, *Pair.Key.ToString()));
		}
		if (!Inventory.bAmountsKnown && (!Inventory.Amounts.IsEmpty() || !Inventory.ReservedAmounts.IsEmpty()))
			OutErrors.Add(FString::Printf(TEXT("Unbekannter Bestand enthaelt Mengen: %s"), *Label));
		if (Inventory.Revision < 1 || Inventory.ChangedAt.GetTicks() <= 0 || Inventory.ChangeReason.IsEmpty())
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Revisionszustand: %s"), *Label));
		State.Final = &Inventory;
	};

	TSet<FName> StockpileIds;
	for (const FMilStrategicStockpileState& Stockpile : StrategicStockpiles)
	{
		const FMilStrategicStockpileSeed* Seed = Logistics.StockpileSeeds.FindByPredicate(
			[&Stockpile](const FMilStrategicStockpileSeed& Candidate) { return Candidate.Id == Stockpile.Id; });
		if (!Seed || StockpileIds.Contains(Stockpile.Id) || !Map.FindNode(Stockpile.NodeId)
			|| !Forces.FindActor(Stockpile.OwnerActorId) || Stockpile.CapacityKilograms < 0
			|| Stockpile.CapacityCubicMeters < 0
			|| (Seed && (Stockpile.NodeId != Seed->NodeId || Stockpile.OwnerActorId != Seed->OwnerActorId
				|| Stockpile.CapacityKilograms != Seed->CapacityKilograms
				|| Stockpile.CapacityCubicMeters != Seed->CapacityCubicMeters
				|| Stockpile.Inventory.bAmountsKnown != Seed->bAmountsKnown)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Lagerzustand: %s"),
				*Stockpile.Id.ToString()));
		}
		StockpileIds.Add(Stockpile.Id);
		FReplayInventory& State = Replay.Add(MakeContainerKey(
			EMilStrategicResourceContainerType::Stockpile, Stockpile.Id));
		if (Seed) AddAmounts(Seed->Amounts, State.Amounts, Stockpile.Id.ToString() + TEXT(" Seed"));
		State.OwnerActorId = Stockpile.OwnerActorId;
		ValidateInventory(Stockpile.Inventory, State, Stockpile.Id.ToString());
		if (!FitsStockpileCapacity(&Stockpile, Logistics, NAME_None, 0))
			OutErrors.Add(FString::Printf(TEXT("Lagerkapazitaet ueberschritten: %s"), *Stockpile.Id.ToString()));
	}
	for (const FMilStrategicStockpileSeed& Seed : Logistics.StockpileSeeds)
	{
		if (!StockpileIds.Contains(Seed.Id))
			OutErrors.Add(FString::Printf(TEXT("Session besitzt keinen Zustand fuer Lager %s"), *Seed.Id.ToString()));
	}

	TSet<FName> FormationSupplyIds;
	for (const FMilStrategicFormationSupplyState& Supply : FormationSupplyStates)
	{
		const FMilStrategicFormationSupplySeed* Seed = Logistics.FormationSupplySeeds.FindByPredicate(
			[&Supply](const FMilStrategicFormationSupplySeed& Candidate)
			{
				return Candidate.FormationId == Supply.FormationId;
			});
		const FMilStrategicFormation* Formation = FindFormation(Supply.FormationId);
		EMilStrategicSupplyLevel ExpectedLevel = EMilStrategicSupplyLevel::Unknown;
		double ExpectedReadiness = 0.0;
		double ExpectedEndurance = -1.0;
		const FMilStrategicLogisticsProfileDefinition* Profile = Logistics.FindProfile(Supply.ProfileId);
		if (Formation && Profile && Supply.Inventory.bAmountsKnown)
		{
			ExpectedLevel = EMilStrategicSupplyLevel::Sufficient;
			ExpectedReadiness = 1.0;
			for (const FMilStrategicLogisticsProfileEntry& Entry : Profile->Resources)
			{
				const int64 Available = FMath::Max<int64>(0,
					FindAmount(Supply.Inventory.Amounts, Entry.ResourceId)
						- FindAmount(Supply.Inventory.ReservedAmounts, Entry.ResourceId));
				const EMilStrategicSupplyLevel Level = DetermineSupplyLevel(Available, Entry);
				if (static_cast<int32>(Level) > static_cast<int32>(ExpectedLevel)) ExpectedLevel = Level;
				if (Entry.TargetQuantity > 0)
				{
					ExpectedReadiness = FMath::Min(ExpectedReadiness, FMath::Clamp(
						static_cast<double>(Available) / static_cast<double>(Entry.TargetQuantity), 0.0, 1.0));
				}
				int64 HourlyConsumption = Entry.StationaryConsumptionPerHour;
				if (Formation->Condition.Availability == EMilStrategicAvailability::Reserve)
					HourlyConsumption = Entry.ReserveConsumptionPerHour;
				else if (Formation->MovementState == EMilStrategicMovementState::Moving)
					HourlyConsumption = Entry.MovingConsumptionPerHour;
				const double Hours = HourlyConsumption > 0
					? static_cast<double>(Available) / static_cast<double>(HourlyConsumption) : -1.0;
				if (Hours >= 0.0 && (ExpectedEndurance < 0.0 || Hours < ExpectedEndurance))
					ExpectedEndurance = Hours;
			}
		}
		if (!Seed || FormationSupplyIds.Contains(Supply.FormationId) || !Formation
			|| !Logistics.FindProfile(Supply.ProfileId) || Supply.Priority < 0.0 || Supply.Priority > 1.0
			|| Supply.LogisticalReadiness < 0.0 || Supply.LogisticalReadiness > 1.0
			|| Supply.EnduranceHours < -1.0 || Supply.SupplyStatusUpdatedAt.GetTicks() <= 0
			|| Supply.SupplyStatusUpdatedAt != CurrentTime || Supply.SupplyLevel != ExpectedLevel
			|| !FMath::IsNearlyEqual(Supply.LogisticalReadiness, ExpectedReadiness)
			|| !FMath::IsNearlyEqual(Supply.EnduranceHours, ExpectedEndurance)
			|| (Seed && (Supply.ProfileId != Seed->ProfileId
				|| Supply.Inventory.bAmountsKnown != Seed->bAmountsKnown)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Formationsversorgungszustand: %s"),
				*Supply.FormationId.ToString()));
		}
		FormationSupplyIds.Add(Supply.FormationId);
		FReplayInventory& State = Replay.Add(MakeContainerKey(
			EMilStrategicResourceContainerType::Formation, Supply.FormationId));
		if (Seed) AddAmounts(Seed->Amounts, State.Amounts, Supply.FormationId.ToString() + TEXT(" Seed"));
		State.OwnerActorId = Formation ? Formation->ActorId : NAME_None;
		ValidateInventory(Supply.Inventory, State, Supply.FormationId.ToString());
	}
	for (const FMilStrategicFormationSupplySeed& Seed : Logistics.FormationSupplySeeds)
	{
		if (!FormationSupplyIds.Contains(Seed.FormationId))
			OutErrors.Add(FString::Printf(TEXT("Session besitzt keinen Versorgungszustand fuer Formation %s"),
				*Seed.FormationId.ToString()));
	}
	for (const FMilStrategicFormation& Formation : Formations)
	{
		const bool bHasFuelId = !Formation.Order.ReservedFuelResourceId.IsNone();
		const bool bHasFuelQuantity = Formation.Order.ReservedFuelQuantity > 0;
		const FMilStrategicResourceDefinition* ReservedResource = bHasFuelId
			? Logistics.FindResource(Formation.Order.ReservedFuelResourceId) : nullptr;
		const FMilStrategicFormationSupplyState* Supply = FindFormationSupply(Formation.Id);
		const int64 ReservedQuantity = Supply && bHasFuelId
			? FindAmount(Supply->Inventory.ReservedAmounts, Formation.Order.ReservedFuelResourceId) : 0;
		if (Formation.Order.ReservedFuelQuantity < 0 || bHasFuelId != bHasFuelQuantity
			|| (bHasFuelQuantity && (!ReservedResource
				|| ReservedResource->Category != EMilStrategicResourceCategory::Fuel
				|| ReservedQuantity < Formation.Order.ReservedFuelQuantity)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Marschtreibstoffreservierung: %s"),
				*Formation.Id.ToString()));
		}
	}

	TSet<FName> DemandIds;
	TSet<FName> ExpectedDemandIds;
	for (const FMilStrategicFormationSupplyState& Supply : FormationSupplyStates)
	{
		const FMilStrategicLogisticsProfileDefinition* Profile = Logistics.FindProfile(Supply.ProfileId);
		if (!Profile || !Supply.Inventory.bAmountsKnown) continue;
		for (const FMilStrategicLogisticsProfileEntry& Entry : Profile->Resources)
		{
			const int64 Available = FMath::Max<int64>(0,
				FindAmount(Supply.Inventory.Amounts, Entry.ResourceId)
				- FindAmount(Supply.Inventory.ReservedAmounts, Entry.ResourceId));
			if (Available >= Entry.TargetQuantity) continue;
			ExpectedDemandIds.Add(FName(*FString::Printf(TEXT("demand:%s:%s"),
				*Supply.FormationId.ToString(), *Entry.ResourceId.ToString())));
		}
	}
	for (const FMilStrategicSupplyDemandState& Demand : SupplyDemands)
	{
		const FMilStrategicFormationSupplyState* Supply = FindFormationSupply(Demand.FormationId);
		const FMilStrategicLogisticsProfileDefinition* Profile = Supply
			? Logistics.FindProfile(Supply->ProfileId) : nullptr;
		const FMilStrategicLogisticsProfileEntry* Entry = Profile
			? Profile->Resources.FindByPredicate([&Demand](const FMilStrategicLogisticsProfileEntry& Candidate)
			{
				return Candidate.ResourceId == Demand.ResourceId;
			}) : nullptr;
		const int64 Available = Supply ? FMath::Max<int64>(0,
			FindAmount(Supply->Inventory.Amounts, Demand.ResourceId)
			- FindAmount(Supply->Inventory.ReservedAmounts, Demand.ResourceId)) : 0;
		const EMilStrategicSupplyLevel ExpectedLevel = Entry
			? DetermineSupplyLevel(Available, *Entry) : EMilStrategicSupplyLevel::Unknown;
		const double Severity = ExpectedLevel == EMilStrategicSupplyLevel::Depleted ? 0.4
			: ExpectedLevel == EMilStrategicSupplyLevel::Critical ? 0.3
			: ExpectedLevel == EMilStrategicSupplyLevel::Low ? 0.15 : 0.0;
		const double ExpectedPriority = Supply ? FMath::Clamp(Supply->Priority + Severity, 0.0, 1.0) : 0.0;
		int64 HourlyConsumption = Entry ? Entry->StationaryConsumptionPerHour : 0;
		const FMilStrategicFormation* Formation = Supply ? FindFormation(Supply->FormationId) : nullptr;
		if (Entry && Formation && Formation->Condition.Availability == EMilStrategicAvailability::Reserve)
			HourlyConsumption = Entry->ReserveConsumptionPerHour;
		else if (Entry && Formation && Formation->MovementState == EMilStrategicMovementState::Moving)
			HourlyConsumption = Entry->MovingConsumptionPerHour;
		const double ExpectedHours = HourlyConsumption > 0
			? static_cast<double>(Available) / static_cast<double>(HourlyConsumption) : -1.0;
		if (Demand.Id.IsNone() || DemandIds.Contains(Demand.Id) || !ExpectedDemandIds.Contains(Demand.Id)
			|| !Supply || !Entry || Demand.RequiredQuantity != Entry->TargetQuantity - Available
			|| Demand.RequiredQuantity <= 0 || Demand.Priority < 0.0 || Demand.Priority > 1.0
			|| Demand.HoursOfSupply < -1.0 || Demand.UpdatedAt.GetTicks() <= 0
			|| Demand.UpdatedAt != CurrentTime || Demand.SupplyLevel != ExpectedLevel
			|| !FMath::IsNearlyEqual(Demand.Priority, ExpectedPriority)
			|| !FMath::IsNearlyEqual(Demand.HoursOfSupply, ExpectedHours))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Versorgungsbedarf: %s"),
				*Demand.Id.ToString()));
		}
		DemandIds.Add(Demand.Id);
	}
	for (FName ExpectedId : ExpectedDemandIds)
	{
		if (!DemandIds.Contains(ExpectedId))
			OutErrors.Add(FString::Printf(TEXT("Fehlender strategischer Versorgungsbedarf: %s"),
				*ExpectedId.ToString()));
	}
	for (const FMilStrategicShipmentState& Shipment : Shipments)
	{
		FReplayInventory& State = Replay.Add(MakeContainerKey(
			EMilStrategicResourceContainerType::Shipment, Shipment.Id));
		State.OwnerActorId = Shipment.ActorId;
		ValidateInventory(Shipment.Cargo, State, Shipment.Id.ToString());
	}

	TSet<FName> TransactionIds;
	for (const FMilStrategicResourceTransaction& Transaction : ResourceTransactions)
	{
		const FString Key = MakeContainerKey(Transaction.ContainerType, Transaction.ContainerId);
		FReplayInventory* State = Replay.Find(Key);
		const int64 Current = State ? State->Amounts.FindRef(Transaction.ResourceId) : 0;
		const int64 Reserved = State ? State->Reserved.FindRef(Transaction.ResourceId) : 0;
		bool bTransitionValid = false;
		switch (Transaction.Type)
		{
		case EMilStrategicResourceTransactionType::Reserve:
			bTransitionValid = Transaction.NewQuantity == Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity > Transaction.PreviousReservedQuantity;
			break;
		case EMilStrategicResourceTransactionType::Release:
			bTransitionValid = Transaction.NewQuantity == Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity < Transaction.PreviousReservedQuantity;
			break;
		case EMilStrategicResourceTransactionType::TransferOut:
			bTransitionValid = Transaction.NewQuantity < Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity == Transaction.PreviousReservedQuantity
				&& !Transaction.RelatedTransactionId.IsNone();
			break;
		case EMilStrategicResourceTransactionType::TransferIn:
			bTransitionValid = Transaction.NewQuantity > Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity == Transaction.PreviousReservedQuantity
				&& !Transaction.RelatedTransactionId.IsNone();
			break;
		case EMilStrategicResourceTransactionType::Correction:
			bTransitionValid = Transaction.NewQuantity != Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity == Transaction.PreviousReservedQuantity;
			break;
		case EMilStrategicResourceTransactionType::Consumption:
			bTransitionValid = Transaction.NewQuantity < Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity <= Transaction.PreviousReservedQuantity
				&& Transaction.PreviousReservedQuantity - Transaction.NewReservedQuantity
					<= Transaction.PreviousQuantity - Transaction.NewQuantity;
			break;
		case EMilStrategicResourceTransactionType::Loss:
			bTransitionValid = Transaction.NewQuantity < Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity == Transaction.PreviousReservedQuantity;
			break;
		case EMilStrategicResourceTransactionType::Production:
			bTransitionValid = Transaction.ContainerType == EMilStrategicResourceContainerType::Stockpile
				&& Transaction.NewQuantity > Transaction.PreviousQuantity
				&& Transaction.NewReservedQuantity == Transaction.PreviousReservedQuantity;
			break;
		default: break;
		}
		if (Transaction.Id.IsNone() || TransactionIds.Contains(Transaction.Id) || !State
			|| !Logistics.FindResource(Transaction.ResourceId) || !Forces.FindActor(Transaction.RequestingActorId)
			|| Transaction.RequestingActorId != (State ? State->OwnerActorId : NAME_None)
			|| Transaction.ChangedAt.GetTicks() <= 0 || Transaction.Reason.IsEmpty()
			|| Transaction.Revision != (State ? State->Revision + 1 : 0)
			|| Transaction.PreviousQuantity != Current || Transaction.PreviousReservedQuantity != Reserved
			|| Transaction.NewQuantity < 0 || Transaction.NewReservedQuantity < 0
			|| Transaction.NewReservedQuantity > Transaction.NewQuantity || !bTransitionValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder nicht anschliessende Ressourcenbuchung: %s"),
				*Transaction.Id.ToString()));
		}
		TransactionIds.Add(Transaction.Id);
		if (State)
		{
			State->Amounts.Add(Transaction.ResourceId, Transaction.NewQuantity);
			State->Reserved.Add(Transaction.ResourceId, Transaction.NewReservedQuantity);
			State->Revision = Transaction.Revision;
		}
	}

	for (const FMilStrategicResourceTransaction& Transaction : ResourceTransactions)
	{
		if (Transaction.Type != EMilStrategicResourceTransactionType::TransferOut
			&& Transaction.Type != EMilStrategicResourceTransactionType::TransferIn) continue;
		const int64 Delta = Transaction.NewQuantity - Transaction.PreviousQuantity;
		int32 Matches = 0;
		for (const FMilStrategicResourceTransaction& Candidate : ResourceTransactions)
		{
			if (Candidate.Id != Transaction.Id
				&& Candidate.RelatedTransactionId == Transaction.RelatedTransactionId
				&& Candidate.ResourceId == Transaction.ResourceId
				&& Candidate.NewQuantity - Candidate.PreviousQuantity == -Delta)
			{
				++Matches;
			}
		}
		if (Matches != 1)
			OutErrors.Add(FString::Printf(TEXT("Transferbuchung besitzt kein eindeutiges Gegenkonto: %s"),
				*Transaction.Id.ToString()));
	}

	for (const TPair<FString, FReplayInventory>& Pair : Replay)
	{
		const FReplayInventory& State = Pair.Value;
		if (!State.Final) continue;
		bool bMatches = State.Final->Revision == State.Revision;
		for (const FMilStrategicResourceDefinition& Resource : Logistics.ResourceDefinitions)
		{
			bMatches &= FindAmount(State.Final->Amounts, Resource.Id) == State.Amounts.FindRef(Resource.Id)
				&& FindAmount(State.Final->ReservedAmounts, Resource.Id) == State.Reserved.FindRef(Resource.Id);
		}
		if (!bMatches)
			OutErrors.Add(FString::Printf(TEXT("Ressourcenbestand und Buchungshistorie weichen ab: %s"),
				*Pair.Key));
	}
	ValidateTransportCapacityState(Map, Forces, Logistics, OutErrors);
	ValidateTransportLifecycleState(Map, Forces, Logistics, OutErrors);
	ValidateLogisticsFacilityState(Map, Forces, Logistics, OutErrors);
	ValidateLogisticsAIState(Map, Forces, Logistics, OutErrors);
	return OutErrors.IsEmpty();
}

FName FMilStrategicLogisticsPackage::ResolveAlias(FName Id) const
{
	TSet<FName> Visited;
	FName Current = Id;
	while (!Current.IsNone() && !Visited.Contains(Current))
	{
		Visited.Add(Current);
		const FMilWorldMapIdAlias* Alias = IdAliases.FindByPredicate([Current](const FMilWorldMapIdAlias& Candidate)
		{
			return Candidate.LegacyId == Current;
		});
		if (!Alias) break;
		Current = Alias->CurrentId;
	}
	return Current;
}

const FMilStrategicResourceDefinition* FMilStrategicLogisticsPackage::FindResource(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return ResourceDefinitions.FindByPredicate([Resolved](const FMilStrategicResourceDefinition& Resource)
	{
		return Resource.Id == Resolved;
	});
}

const FMilStrategicLogisticsProfileDefinition* FMilStrategicLogisticsPackage::FindProfile(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return LogisticsProfiles.FindByPredicate([Resolved](const FMilStrategicLogisticsProfileDefinition& Profile)
	{
		return Profile.Id == Resolved;
	});
}

const FMilStrategicCapacityProfile* FMilStrategicLogisticsPackage::FindCapacityProfile(
	EMilTransportMode Mode) const
{
	return CapacityProfiles.FindByPredicate([Mode](const FMilStrategicCapacityProfile& Profile)
	{
		return Profile.Mode == Mode;
	});
}

const FMilStrategicLogisticsSiteDefinition* FMilStrategicLogisticsPackage::FindSite(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return SiteDefinitions.FindByPredicate([Resolved](const FMilStrategicLogisticsSiteDefinition& Site)
	{
		return Site.Id == Resolved;
	});
}

const FMilStrategicProductionRecipe* FMilStrategicLogisticsPackage::FindProductionRecipe(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return ProductionRecipes.FindByPredicate([Resolved](const FMilStrategicProductionRecipe& Recipe)
	{
		return Recipe.Id == Resolved;
	});
}

bool FMilStrategicLogisticsPackage::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion) OutErrors.Add(TEXT("Ungueltige Logistik-Paketversion"));
	if (!HasStableLogisticsId(PackageId) || PackageRevision.IsEmpty() || ReferenceDate.IsEmpty())
		OutErrors.Add(TEXT("Logistikpaket ohne stabile Identitaet, Revision oder Referenzdatum"));
	if (MapPackageId != Map.PackageId || !CompatibleMapRevisions.Contains(Map.PackageRevision))
		OutErrors.Add(TEXT("Logistikpaket ist nicht mit dem Weltkartenpaket kompatibel"));
	if (ForcePackageId != Forces.PackageId || !CompatibleForceRevisions.Contains(Forces.PackageRevision))
		OutErrors.Add(TEXT("Logistikpaket ist nicht mit dem Streitkraeftepaket kompatibel"));

	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (!HasStableLogisticsId(Source.Id) || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty()
			|| Source.License.IsEmpty() || Source.SourceUrl.IsEmpty() || Source.DataDate.IsEmpty()
			|| Source.Sha256.Len() != 64)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Logistikquelle: %s"),
				*Source.Id.ToString()));
		}
		SourceIds.Add(Source.Id);
	}

	TSet<FName> ObjectIds;
	for (const FMilStrategicResourceDefinition& Resource : ResourceDefinitions)
	{
		const FString TacticalTag = Resource.TacticalSupplyTag.ToString();
		if (!HasStableLogisticsId(Resource.Id) || ObjectIds.Contains(Resource.Id)
			|| Resource.DisplayName.IsEmpty() || Resource.SmallestUnitName.IsEmpty()
			|| !FMath::IsFinite(Resource.KilogramsPerUnit) || Resource.KilogramsPerUnit < 0.0
			|| !FMath::IsFinite(Resource.CubicMetersPerUnit) || Resource.CubicMetersPerUnit < 0.0
			|| (!Resource.TacticalSupplyTag.IsNone() && !TacticalTag.StartsWith(TEXT("MilSim.Supply.")))
			|| !SourceIds.Contains(Resource.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Ressourcendefinition: %s"),
				*Resource.Id.ToString()));
		}
		ObjectIds.Add(Resource.Id);
	}
	if (ResourceDefinitions.IsEmpty()) OutErrors.Add(TEXT("Logistikpaket besitzt keine Ressourcendefinitionen"));

	for (const FMilStrategicLogisticsProfileDefinition& Profile : LogisticsProfiles)
	{
		TSet<FName> ProfileResourceIds;
		bool bEntriesValid = !Profile.Resources.IsEmpty();
		for (const FMilStrategicLogisticsProfileEntry& Entry : Profile.Resources)
		{
			bEntriesValid &= FindResource(Entry.ResourceId) && !ProfileResourceIds.Contains(Entry.ResourceId)
				&& Entry.TargetQuantity >= Entry.MinimumQuantity
				&& Entry.MinimumQuantity >= Entry.CriticalQuantity && Entry.CriticalQuantity >= 0
				&& Entry.ReserveConsumptionPerHour >= 0 && Entry.StationaryConsumptionPerHour >= 0
				&& Entry.MovingConsumptionPerHour >= 0 && Entry.ConsumptionPerKilometer >= 0;
			ProfileResourceIds.Add(Entry.ResourceId);
		}
		if (!HasStableLogisticsId(Profile.Id) || ObjectIds.Contains(Profile.Id)
			|| Profile.DisplayName.IsEmpty() || !bEntriesValid || !SourceIds.Contains(Profile.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges oder doppeltes Logistikprofil: %s"),
				*Profile.Id.ToString()));
		}
		ObjectIds.Add(Profile.Id);
	}

	TSet<EMilTransportMode> CapacityModes;
	for (const FMilStrategicCapacityProfile& Profile : CapacityProfiles)
	{
		if (!HasStableLogisticsId(Profile.Id) || ObjectIds.Contains(Profile.Id)
			|| Profile.DisplayName.IsEmpty() || CapacityModes.Contains(Profile.Mode)
			|| !FMath::IsFinite(Profile.KilogramsPerCapacityUnit)
			|| !FMath::IsFinite(Profile.CubicMetersPerCapacityUnit)
			|| !FMath::IsFinite(Profile.TransferHours)
			|| Profile.KilogramsPerCapacityUnit <= 0.0
			|| Profile.CubicMetersPerCapacityUnit <= 0.0 || Profile.TransferHours < 0.0
			|| !SourceIds.Contains(Profile.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges oder doppeltes Kapazitaetsprofil: %s"),
				*Profile.Id.ToString()));
		}
		CapacityModes.Add(Profile.Mode);
		ObjectIds.Add(Profile.Id);
	}
	if (CapacityProfiles.Num() != 4)
		OutErrors.Add(TEXT("Logistikpaket benoetigt genau ein Kapazitaetsprofil je Verkehrsart"));

	for (const FMilStrategicLogisticsSiteDefinition& Site : SiteDefinitions)
	{
		const FMilStrategicStockpileSeed* Stockpile = StockpileSeeds.FindByPredicate(
			[&Site](const FMilStrategicStockpileSeed& Seed) { return Seed.Id == Site.StockpileId; });
		TSet<EMilStrategicLogisticsSiteCapability> Capabilities;
		bool bCapabilitiesValid = !Site.Capabilities.IsEmpty();
		for (EMilStrategicLogisticsSiteCapability Capability : Site.Capabilities)
		{
			bCapabilitiesValid &= !Capabilities.Contains(Capability);
			Capabilities.Add(Capability);
		}
		TSet<FName> RepairResourceIds;
		bool bRepairMaterialsValid = !Site.RepairMaterialsPerWorkHour.IsEmpty();
		for (const FMilStrategicResourceAmount& Amount : Site.RepairMaterialsPerWorkHour)
		{
			bRepairMaterialsValid &= Amount.Quantity > 0 && FindResource(Amount.ResourceId) != nullptr
				&& !RepairResourceIds.Contains(Amount.ResourceId);
			RepairResourceIds.Add(Amount.ResourceId);
		}
		if (!HasStableLogisticsId(Site.Id) || ObjectIds.Contains(Site.Id) || Site.DisplayName.IsEmpty()
			|| !Map.FindNode(Site.NodeId) || !Forces.FindActor(Site.OwnerActorId) || !Stockpile
			|| (Stockpile && (Stockpile->NodeId != Site.NodeId || Stockpile->OwnerActorId != Site.OwnerActorId))
			|| !bCapabilitiesValid || Site.ProductionSlots < 0 || Site.RepairWorkHoursPerHour < 0
			|| (Capabilities.Contains(EMilStrategicLogisticsSiteCapability::Production)
				&& Site.ProductionSlots <= 0)
			|| (Capabilities.Contains(EMilStrategicLogisticsSiteCapability::Repair)
				&& (Site.RepairWorkHoursPerHour <= 0 || !bRepairMaterialsValid))
			|| !SourceIds.Contains(Site.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Logistikstandort: %s"),
				*Site.Id.ToString()));
		}
		ObjectIds.Add(Site.Id);
	}
	if (SiteDefinitions.IsEmpty()) OutErrors.Add(TEXT("Logistikpaket besitzt keine Standortdefinitionen"));

	for (const FMilStrategicProductionRecipe& Recipe : ProductionRecipes)
	{
		TSet<FName> RecipeResources;
		TSet<EMilStrategicLogisticsSiteCapability> RequiredCapabilities;
		bool bAmountsValid = !Recipe.Inputs.IsEmpty() && !Recipe.Outputs.IsEmpty();
		for (const FMilStrategicResourceAmount& Amount : Recipe.Inputs)
		{
			bAmountsValid &= Amount.Quantity > 0 && FindResource(Amount.ResourceId)
				&& !RecipeResources.Contains(Amount.ResourceId);
			RecipeResources.Add(Amount.ResourceId);
		}
		for (const FMilStrategicResourceAmount& Amount : Recipe.Outputs)
		{
			bAmountsValid &= Amount.Quantity > 0 && FindResource(Amount.ResourceId)
				&& !RecipeResources.Contains(Amount.ResourceId);
			RecipeResources.Add(Amount.ResourceId);
		}
		bool bRequirementsValid = Recipe.RequiredCapabilities.Contains(
			EMilStrategicLogisticsSiteCapability::Production);
		for (EMilStrategicLogisticsSiteCapability Capability : Recipe.RequiredCapabilities)
		{
			bRequirementsValid &= !RequiredCapabilities.Contains(Capability);
			RequiredCapabilities.Add(Capability);
		}
		if (!HasStableLogisticsId(Recipe.Id) || ObjectIds.Contains(Recipe.Id)
			|| Recipe.DisplayName.IsEmpty() || !bAmountsValid || !bRequirementsValid
			|| !FMath::IsFinite(Recipe.CycleHours) || Recipe.CycleHours < 1.0
			|| Recipe.MaximumBatchesPerOrder <= 0 || !SourceIds.Contains(Recipe.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges oder doppeltes Produktionsrezept: %s"),
				*Recipe.Id.ToString()));
		}
		ObjectIds.Add(Recipe.Id);
	}
	if (ProductionRecipes.IsEmpty()) OutErrors.Add(TEXT("Logistikpaket besitzt keine Produktionsrezepte"));

	for (const FMilStrategicTransportPoolSeed& Seed : TransportPoolSeeds)
	{
		if (!HasStableLogisticsId(Seed.Id) || ObjectIds.Contains(Seed.Id)
			|| !Forces.FindActor(Seed.OwnerActorId) || !Map.FindNode(Seed.HomeNodeId)
			|| !FindCapacityProfile(Seed.Mode) || Seed.CapacityKilogramsPerHour <= 0
			|| Seed.CapacityCubicMetersPerHour <= 0 || !SourceIds.Contains(Seed.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Transportpool-Seed: %s"),
				*Seed.Id.ToString()));
		}
		ObjectIds.Add(Seed.Id);
	}

	for (const FMilStrategicStockpileSeed& Seed : StockpileSeeds)
	{
		if (!HasStableLogisticsId(Seed.Id) || ObjectIds.Contains(Seed.Id) || !Map.FindNode(Seed.NodeId)
			|| !Forces.FindActor(Seed.OwnerActorId) || Seed.CapacityKilograms < 0
			|| Seed.CapacityCubicMeters < 0 || !HasValidResourceAmounts(Seed.Amounts, *this)
			|| (!Seed.bAmountsKnown && !Seed.Amounts.IsEmpty()) || !SourceIds.Contains(Seed.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Lager-Seed: %s"), *Seed.Id.ToString()));
		}
		ObjectIds.Add(Seed.Id);
	}

	TSet<FName> FormationSeedIds;
	for (const FMilStrategicFormationSupplySeed& Seed : FormationSupplySeeds)
	{
		if (!Forces.FindFormation(Seed.FormationId) || FormationSeedIds.Contains(Seed.FormationId)
			|| !FindProfile(Seed.ProfileId) || !HasValidResourceAmounts(Seed.Amounts, *this)
			|| (!Seed.bAmountsKnown && !Seed.Amounts.IsEmpty()) || !SourceIds.Contains(Seed.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Formationsversorgungs-Seed: %s"),
				*Seed.FormationId.ToString()));
		}
		FormationSeedIds.Add(Seed.FormationId);
	}

	TSet<FName> LegacyIds;
	for (const FMilWorldMapIdAlias& Alias : IdAliases)
	{
		if (!HasStableLogisticsId(Alias.LegacyId) || LegacyIds.Contains(Alias.LegacyId)
			|| Alias.LegacyId == Alias.CurrentId || !ObjectIds.Contains(Alias.CurrentId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Logistik-ID-Aliasregel: %s"),
				*Alias.LegacyId.ToString()));
		}
		LegacyIds.Add(Alias.LegacyId);
	}
	return OutErrors.IsEmpty();
}

bool FMilStrategicLogisticsPackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Logistikpaket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicLogisticsPackage::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FMilStrategicLogisticsPackage& OutPackage,
	TArray<FString>& OutErrors)
{
	FMilStrategicLogisticsPackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		OutErrors = {TEXT("Logistikdatei ist kein gueltiges Paket-JSON")};
		return false;
	}
	if (!Candidate.Validate(Map, Forces, OutErrors)) return false;
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilStrategicLogisticsPackage::SaveJsonFile(const FString& Filename, FString* OutError) const
{
	FString Json;
	if (!ToJsonString(Json, OutError)) return false;
	if (!FFileHelper::SaveStringToFile(Json, *Filename, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Logistikpaket konnte nicht geschrieben werden: %s"), *Filename);
		return false;
	}
	return true;
}

bool FMilStrategicLogisticsPackage::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FMilStrategicLogisticsPackage& OutPackage,
	TArray<FString>& OutErrors)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		OutErrors = {FString::Printf(TEXT("Logistikdatei nicht gelesen: %s"), *Filename)};
		return false;
	}
	return FromJsonString(Json, Map, Forces, OutPackage, OutErrors);
}

FString LexToString(EMilStrategicResourceCategory Category)
{
	switch (Category)
	{
	case EMilStrategicResourceCategory::Personnel: return TEXT("Personal");
	case EMilStrategicResourceCategory::Ammunition: return TEXT("Munition");
	case EMilStrategicResourceCategory::Fuel: return TEXT("Treibstoff");
	case EMilStrategicResourceCategory::SpareParts: return TEXT("Ersatzteile");
	case EMilStrategicResourceCategory::Medical: return TEXT("Sanitaet");
	case EMilStrategicResourceCategory::Equipment: return TEXT("Ausruestung");
	case EMilStrategicResourceCategory::Construction: return TEXT("Baumaterial");
	case EMilStrategicResourceCategory::GeneralSupply: return TEXT("Versorgung");
	default: return TEXT("Unbekannt");
	}
}

FString LexToString(EMilStrategicSupplyLevel Level)
{
	switch (Level)
	{
	case EMilStrategicSupplyLevel::Sufficient: return TEXT("Ausreichend");
	case EMilStrategicSupplyLevel::Low: return TEXT("Niedrig");
	case EMilStrategicSupplyLevel::Critical: return TEXT("Kritisch");
	case EMilStrategicSupplyLevel::Depleted: return TEXT("Erschoepft");
	default: return TEXT("Unbekannt");
	}
}
