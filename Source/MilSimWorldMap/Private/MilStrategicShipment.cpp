#include "MilStrategicSimulation.h"

namespace
{
	struct FContainerInfo
	{
		FName ActorId;
		FName NodeId;
		bool bValid = false;
	};

	FContainerInfo ResolveContainer(const FMilWorldMapSession& Session,
		EMilStrategicResourceContainerType Type, FName Id)
	{
		FContainerInfo Result;
		if (Type == EMilStrategicResourceContainerType::Stockpile)
		{
			if (const FMilStrategicStockpileState* Stockpile = Session.FindStrategicStockpile(Id))
			{
				Result.ActorId = Stockpile->OwnerActorId;
				Result.NodeId = Stockpile->NodeId;
				Result.bValid = true;
			}
		}
		else if (Type == EMilStrategicResourceContainerType::Formation)
		{
			const FMilStrategicFormation* Formation = Session.FindFormation(Id);
			const FMilStrategicFormationSupplyState* Supply = Session.FindFormationSupply(Id);
			if (Formation && Supply)
			{
				Result.ActorId = Formation->ActorId;
				Result.NodeId = Formation->CurrentNodeId;
				Result.bValid = true;
			}
		}
		else if (const FMilStrategicShipmentState* Shipment = Session.FindShipment(Id))
		{
			Result.ActorId = Shipment->ActorId;
			Result.NodeId = Shipment->CurrentNodeId;
			Result.bValid = true;
		}
		return Result;
	}

	void AddLogisticsEvent(FMilWorldMapSession& Session, FName Type, FName OrderId,
		FName ShipmentId, FName DisruptionId, const FString& Reason,
		const TArray<FMilStrategicResourceAmount>& Deltas = {})
	{
		FMilStrategicLogisticsEvent& Event = Session.LogisticsEvents.AddDefaulted_GetRef();
		Event.Id = FName(*FString::Printf(TEXT("logistics-event:%08d"), Session.LogisticsEvents.Num()));
		Event.EventType = Type;
		Event.OrderId = OrderId;
		Event.ShipmentId = ShipmentId;
		Event.DisruptionId = DisruptionId;
		Event.ResourceDeltas = Deltas;
		Event.Time = Session.CurrentTime;
		Event.Revision = 1;
		Event.Reason = Reason;
	}

	bool IsDisruptionActiveAt(const FMilStrategicLogisticsDisruption& Disruption,
		FName LinkId, const FDateTime& Time)
	{
		return Disruption.bActive && Disruption.LinkId == LinkId && Disruption.StartsAt <= Time
			&& (Disruption.EndsAt.GetTicks() <= 0 || Disruption.EndsAt > Time);
	}

	void CalculateCargoSize(const FMilStrategicLogisticsPackage& Logistics,
		const TArray<FMilStrategicResourceAmount>& Resources, int64& OutKilograms, int64& OutCubicMeters)
	{
		double Kilograms = 0.0;
		double CubicMeters = 0.0;
		for (const FMilStrategicResourceAmount& Amount : Resources)
		{
			if (const FMilStrategicResourceDefinition* Definition = Logistics.FindResource(Amount.ResourceId))
			{
				Kilograms += Definition->KilogramsPerUnit * static_cast<double>(Amount.Quantity);
				CubicMeters += Definition->CubicMetersPerUnit * static_cast<double>(Amount.Quantity);
			}
		}
		OutKilograms = FMath::Max<int64>(1, FMath::CeilToInt64(Kilograms));
		OutCubicMeters = FMath::Max<int64>(1, FMath::CeilToInt64(CubicMeters));
	}
}

FMilStrategicSupplyOrder* FMilWorldMapSession::FindSupplyOrder(FName Id)
{
	return SupplyOrders.FindByPredicate([Id](const FMilStrategicSupplyOrder& Order) { return Order.Id == Id; });
}

const FMilStrategicSupplyOrder* FMilWorldMapSession::FindSupplyOrder(FName Id) const
{
	return SupplyOrders.FindByPredicate([Id](const FMilStrategicSupplyOrder& Order) { return Order.Id == Id; });
}

FMilStrategicShipmentState* FMilWorldMapSession::FindShipment(FName Id)
{
	return Shipments.FindByPredicate([Id](const FMilStrategicShipmentState& Shipment) { return Shipment.Id == Id; });
}

const FMilStrategicShipmentState* FMilWorldMapSession::FindShipment(FName Id) const
{
	return Shipments.FindByPredicate([Id](const FMilStrategicShipmentState& Shipment) { return Shipment.Id == Id; });
}

bool FMilWorldMapSession::CreateSupplyOrder(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, FName ActorId,
	EMilStrategicControlMode RequestingMode, FName OrderId,
	EMilStrategicResourceContainerType SourceType, FName SourceId,
	EMilStrategicResourceContainerType DestinationType, FName DestinationId,
	const TArray<FMilStrategicResourceAmount>& Resources,
	const TArray<EMilTransportMode>& AllowedModes, double Priority,
	const FDateTime& DesiredArrival, int32 RequiredGaugeMm, int32 MaximumTransfers,
	const FString& Reason, FString* OutError)
{
	auto Fail = [OutError](const FString& Message) { if (OutError) *OutError = Message; return false; };
	const FMilStrategicActorState* ActorState = FindActorState(ActorId);
	const FContainerInfo Source = ResolveContainer(*this, SourceType, SourceId);
	const FContainerInfo Destination = ResolveContainer(*this, DestinationType, DestinationId);
	if (OrderId.IsNone() || FindSupplyOrder(OrderId) || FindShipment(FName(*FString::Printf(
		TEXT("shipment:%s"), *OrderId.ToString()))) || !ActorState
		|| ActorState->ControlMode != RequestingMode
		|| (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| SourceType == EMilStrategicResourceContainerType::Shipment
		|| DestinationType == EMilStrategicResourceContainerType::Shipment
		|| !Source.bValid || !Destination.bValid || Source.ActorId != ActorId
		|| Destination.ActorId != ActorId || Source.NodeId == Destination.NodeId
		|| Resources.IsEmpty() || AllowedModes.IsEmpty() || Priority < 0.0 || Priority > 1.0
		|| MaximumTransfers < 0 || (DesiredArrival.GetTicks() > 0 && DesiredArrival <= CurrentTime)
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		return Fail(TEXT("Ungueltiger oder nicht autorisierter Versorgungsauftrag"));
	}
	TSet<FName> ResourceIds;
	int64 CargoKilograms = 0;
	int64 CargoCubicMeters = 0;
	for (const FMilStrategicResourceAmount& Amount : Resources)
	{
		if (!Logistics.FindResource(Amount.ResourceId) || Amount.Quantity <= 0
			|| ResourceIds.Contains(Amount.ResourceId))
			return Fail(TEXT("Versorgungsauftrag enthaelt ungueltige Ressourcen"));
		ResourceIds.Add(Amount.ResourceId);
	}
	CalculateCargoSize(Logistics, Resources, CargoKilograms, CargoCubicMeters);

	TArray<FMilStrategicResourceAmount> Reserved;
	for (const FMilStrategicResourceAmount& Amount : Resources)
	{
		if (!ReserveResource(Forces, Logistics, ActorId, RequestingMode, SourceType, SourceId,
			Amount.ResourceId, Amount.Quantity, TEXT("Fracht fuer Versorgungsauftrag reserviert"), OutError))
		{
			for (const FMilStrategicResourceAmount& Rollback : Reserved)
				ReleaseResourceReservation(Forces, Logistics, ActorId, RequestingMode, SourceType,
					SourceId, Rollback.ResourceId, Rollback.Quantity,
					TEXT("Versorgungsauftrag konnte nicht reserviert werden"));
			return false;
		}
		Reserved.Add(Amount);
	}
	FMilStrategicLogisticsRouteRequest RouteRequest;
	RouteRequest.RequestId = FName(*FString::Printf(TEXT("route:%s"), *OrderId.ToString()));
	RouteRequest.ActorId = ActorId;
	RouteRequest.FromNodeId = Source.NodeId;
	RouteRequest.ToNodeId = Destination.NodeId;
	RouteRequest.AllowedModes = AllowedModes;
	RouteRequest.CargoKilograms = CargoKilograms;
	RouteRequest.CargoCubicMeters = CargoCubicMeters;
	RouteRequest.DepartureTime = CurrentTime;
	RouteRequest.RequiredGaugeMm = RequiredGaugeMm;
	RouteRequest.MaximumTransfers = MaximumTransfers;
	RouteRequest.Priority = Priority;
	RouteRequest.RequestedAt = CurrentTime;
	FMilStrategicLogisticsRouteResult Route;
	if (!ReserveLogisticsRoute(Map, Forces, Politics, Logistics, RouteRequest, Route, OutError))
	{
		for (const FMilStrategicResourceAmount& Rollback : Reserved)
			ReleaseResourceReservation(Forces, Logistics, ActorId, RequestingMode, SourceType,
				SourceId, Rollback.ResourceId, Rollback.Quantity,
				TEXT("Keine Kapazitaet fuer Versorgungsauftrag"));
		return false;
	}

	FMilStrategicSupplyOrder& Order = SupplyOrders.AddDefaulted_GetRef();
	Order.Id = OrderId;
	Order.ActorId = ActorId;
	Order.SourceType = SourceType;
	Order.SourceId = SourceId;
	Order.DestinationType = DestinationType;
	Order.DestinationId = DestinationId;
	Order.Resources = Resources;
	Order.AllowedModes = AllowedModes;
	Order.RequiredGaugeMm = RequiredGaugeMm;
	Order.MaximumTransfers = MaximumTransfers;
	Order.Priority = Priority;
	Order.DesiredArrival = DesiredArrival;
	Order.Status = EMilStrategicSupplyOrderStatus::Reserved;
	Order.ShipmentId = FName(*FString::Printf(TEXT("shipment:%s"), *OrderId.ToString()));
	Order.Revision = 1;
	Order.CreatedAt = CurrentTime;
	Order.ChangedAt = CurrentTime;
	Order.ChangeReason = Reason.TrimStartAndEnd();

	FMilStrategicShipmentState& Shipment = Shipments.AddDefaulted_GetRef();
	Shipment.Id = Order.ShipmentId;
	Shipment.OrderId = Order.Id;
	Shipment.ActorId = ActorId;
	Shipment.SourceType = SourceType;
	Shipment.SourceId = SourceId;
	Shipment.DestinationType = DestinationType;
	Shipment.DestinationId = DestinationId;
	Shipment.CapacityRequestId = RouteRequest.RequestId;
	Shipment.RouteLegs = Route.Legs;
	Shipment.CurrentNodeId = Source.NodeId;
	Shipment.DestinationNodeId = Destination.NodeId;
	Shipment.EstimatedArrival = Route.EstimatedArrival;
	Shipment.Status = EMilStrategicShipmentStatus::Reserved;
	Shipment.Cargo.bAmountsKnown = true;
	Shipment.Cargo.Revision = 1;
	Shipment.Cargo.ChangedAt = CurrentTime;
	Shipment.Cargo.ChangeReason = TEXT("Leerer Transport fuer reservierten Auftrag angelegt");
	Shipment.Revision = 1;
	Shipment.ChangedAt = CurrentTime;
	Shipment.ChangeReason = Order.ChangeReason;
	AddLogisticsEvent(*this, TEXT("OrderReserved"), Order.Id, Shipment.Id, NAME_None, Order.ChangeReason);
	return true;
}

bool FMilWorldMapSession::CancelSupplyOrder(const FMilStrategicForcePackage& Forces,
	const FMilStrategicLogisticsPackage& Logistics, FName ActorId,
	EMilStrategicControlMode RequestingMode, FName OrderId, const FString& Reason, FString* OutError)
{
	FMilStrategicSupplyOrder* Order = FindSupplyOrder(OrderId);
	FMilStrategicShipmentState* Shipment = Order ? FindShipment(Order->ShipmentId) : nullptr;
	const FMilStrategicActorState* ActorState = FindActorState(ActorId);
	if (!Order || !Shipment || Order->ActorId != ActorId || !ActorState
		|| ActorState->ControlMode != RequestingMode || Order->Status != EMilStrategicSupplyOrderStatus::Reserved
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Nur ein eigener reservierter Auftrag kann storniert werden");
		return false;
	}
	for (const FMilStrategicResourceAmount& Amount : Order->Resources)
	{
		ReleaseResourceReservation(Forces, Logistics, ActorId, RequestingMode,
			Order->SourceType, Order->SourceId, Amount.ResourceId, Amount.Quantity,
			TEXT("Versorgungsauftrag storniert"));
	}
	ReleaseCapacityReservations(Shipment->CapacityRequestId, TEXT("Versorgungsauftrag storniert"));
	Order->Status = EMilStrategicSupplyOrderStatus::Cancelled;
	++Order->Revision;
	Order->ChangedAt = CurrentTime;
	Order->ChangeReason = Reason.TrimStartAndEnd();
	Shipment->Status = EMilStrategicShipmentStatus::Cancelled;
	++Shipment->Revision;
	Shipment->ChangedAt = CurrentTime;
	Shipment->ChangeReason = Order->ChangeReason;
	AddLogisticsEvent(*this, TEXT("OrderCancelled"), Order->Id, Shipment->Id, NAME_None, Order->ChangeReason);
	return true;
}

bool FMilWorldMapSession::ApplyLogisticsDisruption(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FName RequestingActorId,
	EMilStrategicControlMode RequestingMode, FName DisruptionId, FName LinkId,
	const FDateTime& StartsAt, const FDateTime& EndsAt, double CapacityFactor,
	double SpeedFactor, double CargoLossFraction, const FString& Reason, FString* OutError)
{
	const FMilStrategicActorState* State = FindActorState(RequestingActorId);
	const bool bLinkExists = Map.TransportLinks.ContainsByPredicate(
		[LinkId](const FMilTransportLink& Link) { return Link.Id == LinkId; });
	if (DisruptionId.IsNone() || LogisticsDisruptions.ContainsByPredicate(
		[DisruptionId](const FMilStrategicLogisticsDisruption& Existing) { return Existing.Id == DisruptionId; })
		|| !bLinkExists || !Forces.FindActor(RequestingActorId) || !State
		|| State->ControlMode != RequestingMode
		|| (RequestingMode != EMilStrategicControlMode::Human && RequestingMode != EMilStrategicControlMode::AI)
		|| StartsAt.GetTicks() <= 0 || (EndsAt.GetTicks() > 0 && EndsAt <= StartsAt)
		|| CapacityFactor < 0.0 || CapacityFactor > 1.0 || SpeedFactor <= 0.0 || SpeedFactor > 1.0
		|| CargoLossFraction < 0.0 || CargoLossFraction > 1.0 || Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Ungueltige oder nicht autorisierte Logistikstoerung");
		return false;
	}
	FMilStrategicLogisticsDisruption& Disruption = LogisticsDisruptions.AddDefaulted_GetRef();
	Disruption.Id = DisruptionId;
	Disruption.LinkId = LinkId;
	Disruption.StartsAt = StartsAt;
	Disruption.EndsAt = EndsAt;
	Disruption.CapacityFactor = CapacityFactor;
	Disruption.SpeedFactor = SpeedFactor;
	Disruption.CargoLossFraction = CargoLossFraction;
	Disruption.bActive = true;
	Disruption.Revision = 1;
	Disruption.ChangedAt = CurrentTime;
	Disruption.Reason = Reason.TrimStartAndEnd();
	AddLogisticsEvent(*this, TEXT("DisruptionActivated"), NAME_None, NAME_None,
		Disruption.Id, Disruption.Reason);
	return true;
}

bool FMilWorldMapSession::SetLogisticsDisruptionActive(const FMilStrategicForcePackage& Forces,
	FName RequestingActorId, EMilStrategicControlMode RequestingMode,
	FName DisruptionId, bool bActive, const FString& Reason, FString* OutError)
{
	FMilStrategicLogisticsDisruption* Disruption = LogisticsDisruptions.FindByPredicate(
		[DisruptionId](const FMilStrategicLogisticsDisruption& Existing) { return Existing.Id == DisruptionId; });
	const FMilStrategicActorState* State = FindActorState(RequestingActorId);
	if (!Disruption || !Forces.FindActor(RequestingActorId) || !State
		|| State->ControlMode != RequestingMode || Disruption->bActive == bActive
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Logistikstoerung kann nicht umgeschaltet werden");
		return false;
	}
	Disruption->bActive = bActive;
	++Disruption->Revision;
	Disruption->ChangedAt = CurrentTime;
	Disruption->Reason = Reason.TrimStartAndEnd();
	AddLogisticsEvent(*this, bActive ? TEXT("DisruptionActivated") : TEXT("DisruptionCleared"),
		NAME_None, NAME_None, Disruption->Id, Disruption->Reason);
	return true;
}

bool FMilWorldMapSession::RerouteShipment(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, FName ShipmentId,
	const FString& Reason, FString* OutError)
{
	FMilStrategicShipmentState* Shipment = FindShipment(ShipmentId);
	FMilStrategicSupplyOrder* Order = Shipment ? FindSupplyOrder(Shipment->OrderId) : nullptr;
	if (!Shipment || !Order || Shipment->CurrentNodeId == Shipment->DestinationNodeId
		|| Reason.TrimStartAndEnd().IsEmpty())
	{
		if (OutError) *OutError = TEXT("Transport kann nicht umgeleitet werden");
		return false;
	}
	int64 CargoKilograms = 0;
	int64 CargoCubicMeters = 0;
	CalculateCargoSize(Logistics, Shipment->Cargo.Amounts, CargoKilograms, CargoCubicMeters);
	ReleaseCapacityReservations(Shipment->CapacityRequestId, TEXT("Alte Route fuer Umleitung freigegeben"));
	FMilStrategicLogisticsRouteRequest Request;
	Request.RequestId = FName(*FString::Printf(TEXT("route:%s:r%d"),
		*Order->Id.ToString(), Shipment->Revision + 1));
	Request.ActorId = Shipment->ActorId;
	Request.FromNodeId = Shipment->CurrentNodeId;
	Request.ToNodeId = Shipment->DestinationNodeId;
	Request.AllowedModes = Order->AllowedModes;
	Request.CargoKilograms = CargoKilograms;
	Request.CargoCubicMeters = CargoCubicMeters;
	Request.DepartureTime = CurrentTime;
	Request.RequiredGaugeMm = Order->RequiredGaugeMm;
	Request.MaximumTransfers = Order->MaximumTransfers;
	Request.Priority = Order->Priority;
	Request.RequestedAt = CurrentTime;
	FMilStrategicLogisticsRouteResult Route;
	if (!ReserveLogisticsRoute(Map, Forces, Politics, Logistics, Request, Route, OutError))
	{
		Shipment->Status = EMilStrategicShipmentStatus::Suspended;
		Order->Status = EMilStrategicSupplyOrderStatus::Suspended;
		++Shipment->Revision;
		Shipment->ChangedAt = CurrentTime;
		Shipment->ChangeReason = Reason.TrimStartAndEnd();
		++Order->Revision;
		Order->ChangedAt = CurrentTime;
		Order->ChangeReason = Shipment->ChangeReason;
		AddLogisticsEvent(*this, TEXT("ShipmentSuspended"), Order->Id, Shipment->Id,
			NAME_None, Shipment->ChangeReason);
		return false;
	}
	Shipment->CapacityRequestId = Request.RequestId;
	Shipment->RouteLegs = MoveTemp(Route.Legs);
	Shipment->CurrentLegIndex = 0;
	Shipment->LegProgressHours = 0.0;
	Shipment->EstimatedArrival = Route.EstimatedArrival;
	Shipment->Status = EMilStrategicShipmentStatus::InTransit;
	++Shipment->Revision;
	Shipment->ChangedAt = CurrentTime;
	Shipment->ChangeReason = Reason.TrimStartAndEnd();
	Order->Status = EMilStrategicSupplyOrderStatus::InTransit;
	++Order->Revision;
	Order->ChangedAt = CurrentTime;
	Order->ChangeReason = Shipment->ChangeReason;
	AddLogisticsEvent(*this, TEXT("ShipmentRerouted"), Order->Id, Shipment->Id,
		NAME_None, Shipment->ChangeReason);
	return true;
}

void FMilWorldMapSession::AdvanceShipments(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, double Hours)
{
	if (Hours <= 0.0) return;
	TArray<int32> ShipmentIndices;
	ShipmentIndices.Reserve(Shipments.Num());
	for (int32 Index = 0; Index < Shipments.Num(); ++Index) ShipmentIndices.Add(Index);
	ShipmentIndices.Sort([this](int32 A, int32 B)
	{
		return Shipments[A].Id.ToString() < Shipments[B].Id.ToString();
	});
	TMap<FName, int32> OrderIndices;
	OrderIndices.Reserve(SupplyOrders.Num());
	for (int32 Index = 0; Index < SupplyOrders.Num(); ++Index)
		OrderIndices.Add(SupplyOrders[Index].Id, Index);
	for (int32 ShipmentIndex : ShipmentIndices)
	{
		FMilStrategicShipmentState* Shipment = &Shipments[ShipmentIndex];
		const int32* OrderIndex = OrderIndices.Find(Shipment->OrderId);
		FMilStrategicSupplyOrder* Order = OrderIndex ? &SupplyOrders[*OrderIndex] : nullptr;
		if (!Shipment || !Order) continue;
		const FMilStrategicActorState* ActorState = FindActorState(Shipment->ActorId);
		const EMilStrategicControlMode Mode = ActorState ? ActorState->ControlMode : EMilStrategicControlMode::Inactive;
		if (Shipment->Status == EMilStrategicShipmentStatus::Reserved)
		{
			bool bDeparted = true;
			for (const FMilStrategicResourceAmount& Amount : Order->Resources)
			{
				bDeparted &= ReleaseResourceReservation(Forces, Logistics, Shipment->ActorId, Mode,
					Order->SourceType, Order->SourceId, Amount.ResourceId, Amount.Quantity,
					TEXT("Fracht verlaesst die Quelle"));
				bDeparted &= TransferResource(Forces, Logistics, Shipment->ActorId, Mode,
					Order->SourceType, Order->SourceId,
					EMilStrategicResourceContainerType::Shipment, Shipment->Id,
					Amount.ResourceId, Amount.Quantity, TEXT("Fracht in Transport uebernommen"));
			}
			if (!bDeparted) continue;
			Shipment->Status = EMilStrategicShipmentStatus::InTransit;
			Shipment->DepartedAt = CurrentTime;
			++Shipment->Revision;
			Shipment->ChangedAt = CurrentTime;
			Shipment->ChangeReason = TEXT("Transport abgefahren");
			Order->Status = EMilStrategicSupplyOrderStatus::InTransit;
			++Order->Revision;
			Order->ChangedAt = CurrentTime;
			Order->ChangeReason = Shipment->ChangeReason;
			AddLogisticsEvent(*this, TEXT("ShipmentDeparted"), Order->Id, Shipment->Id,
				NAME_None, Shipment->ChangeReason);
		}
		if (Shipment->Status == EMilStrategicShipmentStatus::WaitingForTransfer)
		{
			if (CurrentTime < Shipment->WaitingUntil) continue;
			Shipment->Status = EMilStrategicShipmentStatus::InTransit;
			++Shipment->Revision;
			Shipment->ChangedAt = CurrentTime;
			Shipment->ChangeReason = TEXT("Umschlag abgeschlossen");
		}
		if (Shipment->Status == EMilStrategicShipmentStatus::Suspended)
		{
			RerouteShipment(Map, Forces, Politics, Logistics, Shipment->Id,
				TEXT("Automatischer Wiederaufnahmeversuch"));
			if (!Shipment || !Order || Shipment->Status != EMilStrategicShipmentStatus::InTransit) continue;
		}
		if (Shipment->Status != EMilStrategicShipmentStatus::InTransit
			|| !Shipment->RouteLegs.IsValidIndex(Shipment->CurrentLegIndex)) continue;
		const FMilStrategicLogisticsRouteLeg& Leg = Shipment->RouteLegs[Shipment->CurrentLegIndex];
		double SpeedFactor = 1.0;
		bool bBlocked = false;
		for (FMilStrategicLogisticsDisruption& Disruption : LogisticsDisruptions)
		{
			if (!IsDisruptionActiveAt(Disruption, Leg.LinkId, CurrentTime)) continue;
			SpeedFactor = FMath::Min(SpeedFactor, Disruption.SpeedFactor);
			bBlocked |= Disruption.CapacityFactor <= UE_DOUBLE_SMALL_NUMBER;
			if (!Disruption.AffectedShipmentIds.Contains(Shipment->Id)
				&& Disruption.CargoLossFraction > 0.0)
			{
				TArray<FMilStrategicResourceAmount> Losses;
				if (LoseShipmentCargo(Logistics, Shipment->Id, Disruption.CargoLossFraction,
					Disruption.Reason, &Losses))
				{
					Disruption.AffectedShipmentIds.Add(Shipment->Id);
					AddLogisticsEvent(*this, TEXT("CargoLost"), Order->Id, Shipment->Id,
						Disruption.Id, Disruption.Reason, Losses);
				}
			}
		}
		if (bBlocked)
		{
			if (!RerouteShipment(Map, Forces, Politics, Logistics, Shipment->Id,
				TEXT("Naechstes Leg durch Stoerung blockiert"))) continue;
			if (!Shipment || !Shipment->RouteLegs.IsValidIndex(Shipment->CurrentLegIndex)) continue;
		}
		const FMilStrategicLogisticsRouteLeg& ActiveLeg = Shipment->RouteLegs[Shipment->CurrentLegIndex];
		Shipment->LegProgressHours += Hours * SpeedFactor;
		if (Shipment->LegProgressHours + UE_DOUBLE_SMALL_NUMBER < ActiveLeg.TravelHours) continue;
		Shipment->CurrentNodeId = ActiveLeg.ToNodeId;
		Shipment->LegProgressHours = 0.0;
		++Shipment->CurrentLegIndex;
		++Shipment->Revision;
		Shipment->ChangedAt = CurrentTime;
		Shipment->ChangeReason = TEXT("Routenleg abgeschlossen");
		if (Shipment->RouteLegs.IsValidIndex(Shipment->CurrentLegIndex))
		{
			const FMilStrategicLogisticsRouteLeg& Next = Shipment->RouteLegs[Shipment->CurrentLegIndex];
			if (Next.Mode != ActiveLeg.Mode)
			{
				const FMilStrategicCapacityProfile* Profile = Logistics.FindCapacityProfile(Next.Mode);
				Shipment->Status = EMilStrategicShipmentStatus::WaitingForTransfer;
				Shipment->WaitingUntil = CurrentTime + FTimespan::FromHours(Profile ? Profile->TransferHours : 0.0);
				Shipment->ChangeReason = TEXT("Transport wartet auf Umschlag");
				AddLogisticsEvent(*this, TEXT("WaitingForTransfer"), Order->Id, Shipment->Id,
					NAME_None, Shipment->ChangeReason);
			}
			continue;
		}

		const TArray<FMilStrategicResourceAmount> Cargo = Shipment->Cargo.Amounts;
		bool bDelivered = true;
		for (const FMilStrategicResourceAmount& Amount : Cargo)
		{
			if (Amount.Quantity <= 0) continue;
			bDelivered &= TransferResource(Forces, Logistics, Shipment->ActorId, Mode,
				EMilStrategicResourceContainerType::Shipment, Shipment->Id,
				Order->DestinationType, Order->DestinationId, Amount.ResourceId, Amount.Quantity,
				TEXT("Fracht am Ziel uebergeben"));
		}
		if (!bDelivered)
		{
			Shipment->Status = EMilStrategicShipmentStatus::Suspended;
			Order->Status = EMilStrategicSupplyOrderStatus::Suspended;
			Shipment->ChangeReason = TEXT("Ziel konnte Fracht nicht uebernehmen");
			Order->ChangeReason = Shipment->ChangeReason;
			continue;
		}
		Shipment->Status = EMilStrategicShipmentStatus::Delivered;
		Shipment->DeliveredAt = CurrentTime;
		++Shipment->Revision;
		Shipment->ChangedAt = CurrentTime;
		Shipment->ChangeReason = TEXT("Transport vollstaendig zugestellt");
		Order->Status = EMilStrategicSupplyOrderStatus::Delivered;
		++Order->Revision;
		Order->ChangedAt = CurrentTime;
		Order->ChangeReason = Shipment->ChangeReason;
		ReleaseCapacityReservations(Shipment->CapacityRequestId, TEXT("Transport zugestellt"));
		AddLogisticsEvent(*this, TEXT("ShipmentDelivered"), Order->Id, Shipment->Id,
			NAME_None, Shipment->ChangeReason);
	}
}

void FMilWorldMapSession::AdvanceHours(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, double Hours)
{
	if (bPaused || Hours <= 0.0) return;
	double Remaining = Hours;
	while (Remaining > UE_DOUBLE_SMALL_NUMBER)
	{
		const double Step = FMath::Min(1.0, Remaining);
		AdvanceHours(Map, Logistics, Step);
		AdvanceLogisticsFacilities(Map, Forces, Logistics, Step);
		RunLogisticsAI(Map, Forces, Politics, Logistics, 73, 12);
		AdvanceShipments(Map, Forces, Politics, Logistics, Step);
		Remaining -= Step;
	}
}

bool FMilWorldMapSession::ValidateTransportLifecycleState(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	TArray<FString>& OutErrors) const
{
	TSet<FName> OrderIds;
	TSet<FName> ShipmentIds;
	for (const FMilStrategicSupplyOrder& Order : SupplyOrders)
	{
		const FContainerInfo Source = ResolveContainer(*this, Order.SourceType, Order.SourceId);
		const FContainerInfo Destination = ResolveContainer(*this, Order.DestinationType, Order.DestinationId);
		TSet<FName> Resources;
		bool bResourcesValid = !Order.Resources.IsEmpty();
		for (const FMilStrategicResourceAmount& Amount : Order.Resources)
		{
			bResourcesValid &= Logistics.FindResource(Amount.ResourceId) && Amount.Quantity > 0
				&& !Resources.Contains(Amount.ResourceId);
			Resources.Add(Amount.ResourceId);
		}
		if (Order.Id.IsNone() || OrderIds.Contains(Order.Id) || !Forces.FindActor(Order.ActorId)
			|| !Source.bValid || !Destination.bValid || Source.ActorId != Order.ActorId
			|| Destination.ActorId != Order.ActorId || !bResourcesValid || Order.AllowedModes.IsEmpty()
			|| Order.Priority < 0.0 || Order.Priority > 1.0 || Order.MaximumTransfers < 0
			|| Order.ShipmentId.IsNone() || Order.Revision < 1 || Order.CreatedAt.GetTicks() <= 0
			|| Order.ChangedAt < Order.CreatedAt || Order.ChangeReason.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Versorgungsauftrag: %s"), *Order.Id.ToString()));
		}
		OrderIds.Add(Order.Id);
	}
	for (const FMilStrategicShipmentState& Shipment : Shipments)
	{
		const FMilStrategicSupplyOrder* Order = FindSupplyOrder(Shipment.OrderId);
		const bool bTerminal = Shipment.Status == EMilStrategicShipmentStatus::Delivered
			|| Shipment.Status == EMilStrategicShipmentStatus::Cancelled
			|| Shipment.Status == EMilStrategicShipmentStatus::Lost;
		if (Shipment.Id.IsNone() || ShipmentIds.Contains(Shipment.Id) || !Order
			|| (Order && (Order->ShipmentId != Shipment.Id || Order->ActorId != Shipment.ActorId))
			|| !Forces.FindActor(Shipment.ActorId) || !Map.FindNode(Shipment.CurrentNodeId)
			|| !Map.FindNode(Shipment.DestinationNodeId) || Shipment.CapacityRequestId.IsNone()
			|| (!bTerminal && Shipment.RouteLegs.IsEmpty()) || Shipment.CurrentLegIndex < 0
			|| Shipment.CurrentLegIndex > Shipment.RouteLegs.Num() || Shipment.LegProgressHours < 0.0
			|| !Shipment.Cargo.bAmountsKnown || Shipment.Revision < 1
			|| Shipment.ChangedAt.GetTicks() <= 0 || Shipment.ChangeReason.IsEmpty()
			|| (Shipment.Status == EMilStrategicShipmentStatus::Delivered
				&& (Shipment.DeliveredAt.GetTicks() <= 0 || Shipment.CurrentNodeId != Shipment.DestinationNodeId)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Transport: %s"), *Shipment.Id.ToString()));
		}
		ShipmentIds.Add(Shipment.Id);
	}
	for (const FMilStrategicSupplyOrder& Order : SupplyOrders)
		if (!ShipmentIds.Contains(Order.ShipmentId))
			OutErrors.Add(FString::Printf(TEXT("Auftrag ohne Transport: %s"), *Order.Id.ToString()));
	TSet<FName> DisruptionIds;
	for (const FMilStrategicLogisticsDisruption& Disruption : LogisticsDisruptions)
	{
		const bool bLinkExists = Map.TransportLinks.ContainsByPredicate(
			[&Disruption](const FMilTransportLink& Link) { return Link.Id == Disruption.LinkId; });
		bool bAffectedValid = true;
		for (FName ShipmentId : Disruption.AffectedShipmentIds) bAffectedValid &= ShipmentIds.Contains(ShipmentId);
		if (Disruption.Id.IsNone() || DisruptionIds.Contains(Disruption.Id) || !bLinkExists
			|| Disruption.StartsAt.GetTicks() <= 0
			|| (Disruption.EndsAt.GetTicks() > 0 && Disruption.EndsAt <= Disruption.StartsAt)
			|| Disruption.CapacityFactor < 0.0 || Disruption.CapacityFactor > 1.0
			|| Disruption.SpeedFactor <= 0.0 || Disruption.SpeedFactor > 1.0
			|| Disruption.CargoLossFraction < 0.0 || Disruption.CargoLossFraction > 1.0
			|| Disruption.Revision < 1 || Disruption.ChangedAt.GetTicks() <= 0
			|| Disruption.Reason.IsEmpty() || !bAffectedValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Logistikstoerung: %s"), *Disruption.Id.ToString()));
		}
		DisruptionIds.Add(Disruption.Id);
	}
	TSet<FName> EventIds;
	for (const FMilStrategicLogisticsEvent& Event : LogisticsEvents)
	{
		if (Event.Id.IsNone() || EventIds.Contains(Event.Id) || Event.EventType.IsNone()
			|| (!Event.OrderId.IsNone() && !OrderIds.Contains(Event.OrderId))
			|| (!Event.ShipmentId.IsNone() && !ShipmentIds.Contains(Event.ShipmentId))
			|| (!Event.DisruptionId.IsNone() && !DisruptionIds.Contains(Event.DisruptionId))
			|| Event.Time.GetTicks() <= 0 || Event.Revision < 1 || Event.Reason.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges Logistikereignis: %s"), *Event.Id.ToString()));
		}
		EventIds.Add(Event.Id);
	}
	return OutErrors.IsEmpty();
}
