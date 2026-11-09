#include "MilStrategicSimulation.h"

namespace
{
	FDateTime FloorToStrategicHour(const FDateTime& Time)
	{
		return FDateTime((Time.GetTicks() / ETimespan::TicksPerHour) * ETimespan::TicksPerHour);
	}

	TArray<FDateTime> GetOccupiedHours(const FDateTime& StartsAt, const FDateTime& EndsAt)
	{
		TArray<FDateTime> Result;
		FDateTime Window = FloorToStrategicHour(StartsAt);
		const FDateTime EffectiveEnd = EndsAt > StartsAt ? EndsAt : StartsAt + FTimespan::FromHours(1.0);
		while (Window < EffectiveEnd)
		{
			Result.Add(Window);
			Window += FTimespan::FromHours(1.0);
		}
		return Result;
	}

	const FMilTransportLink* FindTransportLink(const FMilWorldMapDocument& Map, FName LinkId)
	{
		return Map.TransportLinks.FindByPredicate([LinkId](const FMilTransportLink& Link)
		{
			return Link.Id == LinkId;
		});
	}

	bool SupportsTransfer(const FMilInfrastructureNode* Node)
	{
		if (!Node) return false;
		switch (Node->Type)
		{
		case EMilInfrastructureType::City:
		case EMilInfrastructureType::RoadJunction:
		case EMilInfrastructureType::RailJunction:
		case EMilInfrastructureType::Port:
		case EMilInfrastructureType::Airfield:
		case EMilInfrastructureType::Depot:
		case EMilInfrastructureType::RailwayStation:
		case EMilInfrastructureType::TransferHub:
			return true;
		default:
			return false;
		}
	}

	FString CapacityKey(FName Id, const FDateTime& WindowStart)
	{
		return FString::Printf(TEXT("%s|%lld"), *Id.ToString(), WindowStart.GetTicks());
	}
}

const FMilStrategicTransportPoolState* FMilWorldMapSession::FindTransportPool(FName Id) const
{
	return TransportPools.FindByPredicate([Id](const FMilStrategicTransportPoolState& Pool)
	{
		return Pool.Id == Id;
	});
}

bool FMilWorldMapSession::PlanLogisticsRoute(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicLogisticsRouteRequest& Request,
	FMilStrategicLogisticsRouteResult& OutRoute, FString* OutError) const
{
	OutRoute = FMilStrategicLogisticsRouteResult();
	auto Fail = [&OutRoute, OutError](const FString& Message)
	{
		OutRoute.FailureReason = Message;
		if (OutError) *OutError = Message;
		return false;
	};
	const FMilStrategicActorState* ActorState = FindActorState(Request.ActorId);
	const FDateTime Departure = Request.DepartureTime.GetTicks() > 0 ? Request.DepartureTime : CurrentTime;
	if (Request.RequestId.IsNone() || !Forces.FindActor(Request.ActorId) || !ActorState
		|| (ActorState->ControlMode != EMilStrategicControlMode::Human
			&& ActorState->ControlMode != EMilStrategicControlMode::AI)
		|| !Map.FindNode(Request.FromNodeId) || !Map.FindNode(Request.ToNodeId)
		|| Request.FromNodeId == Request.ToNodeId || Request.AllowedModes.IsEmpty()
		|| Request.CargoKilograms <= 0 || Request.CargoCubicMeters <= 0
		|| Request.MaximumTransfers < 0 || Request.Priority < 0.0 || Request.Priority > 1.0
		|| Departure < CurrentTime)
	{
		return Fail(TEXT("Ungueltige strategische Logistikroutenanforderung"));
	}
	if (CapacityReservations.ContainsByPredicate([&Request](const FMilStrategicCapacityReservation& Reservation)
		{ return Reservation.bActive && Reservation.RequestId == Request.RequestId; }))
	{
		return Fail(TEXT("Routenanforderung besitzt bereits aktive Kapazitaetsreservierungen"));
	}

	TMap<EMilTransportMode, const FMilStrategicTransportPoolState*> PoolsByMode;
	for (EMilTransportMode Mode : Request.AllowedModes)
	{
		TArray<const FMilStrategicTransportPoolState*> Candidates;
		for (const FMilStrategicTransportPoolState& Pool : TransportPools)
		{
			if (Pool.OwnerActorId == Request.ActorId && Pool.Mode == Mode && Pool.bAvailable)
				Candidates.Add(&Pool);
		}
		Candidates.Sort([](const FMilStrategicTransportPoolState& A,
			const FMilStrategicTransportPoolState& B) { return A.Id.ToString() < B.Id.ToString(); });
		if (!Candidates.IsEmpty()) PoolsByMode.Add(Mode, Candidates[0]);
	}

	FMilWorldMapDocument FilteredMap = Map;
	FilteredMap.TransportLinks.Reset();
	for (const FMilTransportLink& Link : Map.TransportLinks)
	{
		double DisruptionCapacityFactor = 1.0;
		for (const FMilStrategicLogisticsDisruption& Disruption : LogisticsDisruptions)
		{
			if (Disruption.bActive && Disruption.LinkId == Link.Id
				&& Disruption.StartsAt <= Departure
				&& (Disruption.EndsAt.GetTicks() <= 0 || Disruption.EndsAt > Departure))
				DisruptionCapacityFactor = FMath::Min(DisruptionCapacityFactor, Disruption.CapacityFactor);
		}
		if (!Request.AllowedModes.Contains(Link.Mode) || !PoolsByMode.Contains(Link.Mode)
			|| !Logistics.FindCapacityProfile(Link.Mode) || Link.bBlocked
			|| DisruptionCapacityFactor <= UE_DOUBLE_SMALL_NUMBER
			|| (Request.RequiredGaugeMm > 0 && Link.Mode == EMilTransportMode::Rail
				&& Link.GaugeMm != Request.RequiredGaugeMm)) continue;
		const FMilInfrastructureStatus* Status = FindInfrastructureStatus(Link.Id, true);
		if (!Status || Status->Condition == EMilInfrastructureCondition::Blocked
			|| Status->Condition == EMilInfrastructureCondition::Destroyed
			|| Status->RemainingCapacityFactor <= UE_DOUBLE_SMALL_NUMBER) continue;
		if (!CanActorAccessInfrastructure(Map, Forces, Politics, Request.ActorId,
			Link.Id, true, Link.Mode)) continue;
		FilteredMap.TransportLinks.Add(Link);
	}
	FMilRouteRequest BaseRequest;
	BaseRequest.FromNodeId = Request.FromNodeId;
	BaseRequest.ToNodeId = Request.ToNodeId;
	BaseRequest.AllowedModes = Request.AllowedModes;
	BaseRequest.RequiredGaugeMm = Request.RequiredGaugeMm;
	BaseRequest.bAllowModeChanges = Request.MaximumTransfers > 0;
	FMilRouteResult BaseRoute;
	if (!FilteredMap.FindRoute(BaseRequest, InfrastructureStates, BaseRoute))
		return Fail(TEXT("Keine politisch und infrastrukturell zulaessige Logistikroute"));

	OutRoute.NodeIds = BaseRoute.NodeIds;
	OutRoute.LengthKm = BaseRoute.LengthKm;
	FDateTime Cursor = Departure;
	EMilTransportMode PreviousMode = BaseRoute.Modes.IsEmpty()
		? EMilTransportMode::Road : BaseRoute.Modes[0];
	for (int32 Index = 0; Index < BaseRoute.LinkIds.Num(); ++Index)
	{
		const FMilTransportLink* Link = FindTransportLink(Map, BaseRoute.LinkIds[Index]);
		if (!Link || !BaseRoute.Modes.IsValidIndex(Index) || !BaseRoute.NodeIds.IsValidIndex(Index + 1))
			return Fail(TEXT("Logistikroute enthaelt eine unbekannte Kante"));
		const EMilTransportMode Mode = BaseRoute.Modes[Index];
		if (Index > 0 && Mode != PreviousMode)
		{
			++OutRoute.TransferCount;
			if (OutRoute.TransferCount > Request.MaximumTransfers
				|| !SupportsTransfer(Map.FindNode(BaseRoute.NodeIds[Index])))
			{
				return Fail(TEXT("Logistikroute ueberschreitet Umschlaggrenze oder besitzt keinen Umschlagknoten"));
			}
			const FMilStrategicCapacityProfile* TransferProfile = Logistics.FindCapacityProfile(Mode);
			Cursor += FTimespan::FromHours(TransferProfile ? TransferProfile->TransferHours : 0.0);
		}
		const FMilStrategicTransportPoolState* const* PoolPtr = PoolsByMode.Find(Mode);
		const FMilStrategicTransportPoolState* Pool = PoolPtr ? *PoolPtr : nullptr;
		const FMilStrategicCapacityProfile* Profile = Logistics.FindCapacityProfile(Mode);
		const FMilInfrastructureStatus* Status = FindInfrastructureStatus(Link->Id, true);
		if (!Pool || !Profile || !Status) return Fail(TEXT("Kapazitaetsprofil, Pool oder Infrastrukturzustand fehlt"));
		FMilStrategicLogisticsRouteLeg& Leg = OutRoute.Legs.AddDefaulted_GetRef();
		Leg.LinkId = Link->Id;
		Leg.FromNodeId = BaseRoute.NodeIds[Index];
		Leg.ToNodeId = BaseRoute.NodeIds[Index + 1];
		Leg.Mode = Mode;
		Leg.PoolId = Pool->Id;
		Leg.StartsAt = Cursor;
		Leg.LengthKm = Link->LengthKm;
		Leg.TravelHours = Link->LengthKm / FMath::Max(Link->SpeedKph, 1.0);
		Leg.EndsAt = Cursor + FTimespan::FromHours(Leg.TravelHours);
		FName AgreementId;
		CanActorAccessInfrastructure(Map, Forces, Politics, Request.ActorId,
			Link->Id, true, Mode, &AgreementId);
		if (!AgreementId.IsNone()) OutRoute.AgreementIds.AddUnique(AgreementId);

		double DisruptionCapacityFactor = 1.0;
		for (const FMilStrategicLogisticsDisruption& Disruption : LogisticsDisruptions)
		{
			if (Disruption.bActive && Disruption.LinkId == Link->Id
				&& Disruption.StartsAt <= Leg.StartsAt
				&& (Disruption.EndsAt.GetTicks() <= 0 || Disruption.EndsAt > Leg.StartsAt))
				DisruptionCapacityFactor = FMath::Min(DisruptionCapacityFactor, Disruption.CapacityFactor);
		}
		const int64 LinkKilograms = FMath::FloorToInt64(Link->Capacity
			* Profile->KilogramsPerCapacityUnit * Status->RemainingCapacityFactor
			* DisruptionCapacityFactor);
		const int64 LinkVolume = FMath::FloorToInt64(Link->Capacity
			* Profile->CubicMetersPerCapacityUnit * Status->RemainingCapacityFactor
			* DisruptionCapacityFactor);
		for (const FDateTime& Window : GetOccupiedHours(Leg.StartsAt, Leg.EndsAt))
		{
			int64 UsedLinkKg = 0;
			int64 UsedLinkVolume = 0;
			int64 UsedPoolKg = 0;
			int64 UsedPoolVolume = 0;
			for (const FMilStrategicCapacityReservation& Existing : CapacityReservations)
			{
				if (!Existing.bActive || Existing.WindowStart != Window) continue;
				if (Existing.LinkId == Link->Id)
				{
					UsedLinkKg += Existing.ReservedKilograms;
					UsedLinkVolume += Existing.ReservedCubicMeters;
				}
				if (Existing.PoolId == Pool->Id)
				{
					UsedPoolKg += Existing.ReservedKilograms;
					UsedPoolVolume += Existing.ReservedCubicMeters;
				}
			}
			if (UsedLinkKg + Request.CargoKilograms > LinkKilograms
				|| UsedLinkVolume + Request.CargoCubicMeters > LinkVolume
				|| UsedPoolKg + Request.CargoKilograms > Pool->CapacityKilogramsPerHour
				|| UsedPoolVolume + Request.CargoCubicMeters > Pool->CapacityCubicMetersPerHour)
			{
				return Fail(FString::Printf(TEXT("Kapazitaetsengpass auf %s im Fenster %s"),
					*Link->Id.ToString(), *Window.ToString()));
			}
		}
		Cursor = Leg.EndsAt;
		PreviousMode = Mode;
	}
	OutRoute.EstimatedArrival = Cursor;
	OutRoute.TravelHours = (Cursor - Departure).GetTotalHours();
	return true;
}

bool FMilWorldMapSession::ReserveLogisticsRoute(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicLogisticsRouteRequest& Request,
	FMilStrategicLogisticsRouteResult& OutRoute, FString* OutError)
{
	if (!PlanLogisticsRoute(Map, Forces, Politics, Logistics, Request, OutRoute, OutError)) return false;
	const FDateTime RequestedAt = Request.RequestedAt.GetTicks() > 0 ? Request.RequestedAt : CurrentTime;
	for (int32 LegIndex = 0; LegIndex < OutRoute.Legs.Num(); ++LegIndex)
	{
		const FMilStrategicLogisticsRouteLeg& Leg = OutRoute.Legs[LegIndex];
		for (const FDateTime& Window : GetOccupiedHours(Leg.StartsAt, Leg.EndsAt))
		{
			FMilStrategicCapacityReservation& Reservation = CapacityReservations.AddDefaulted_GetRef();
			Reservation.Id = FName(*FString::Printf(TEXT("capacity:%s:%d:%lld"),
				*Request.RequestId.ToString(), LegIndex, Window.GetTicks()));
			Reservation.RequestId = Request.RequestId;
			Reservation.ActorId = Request.ActorId;
			Reservation.LinkId = Leg.LinkId;
			Reservation.PoolId = Leg.PoolId;
			Reservation.Mode = Leg.Mode;
			Reservation.WindowStart = Window;
			Reservation.WindowEnd = Window + FTimespan::FromHours(1.0);
			Reservation.ReservedKilograms = Request.CargoKilograms;
			Reservation.ReservedCubicMeters = Request.CargoCubicMeters;
			Reservation.Priority = Request.Priority;
			Reservation.RequestedAt = RequestedAt;
			Reservation.bActive = true;
			Reservation.Revision = 1;
			Reservation.ChangedAt = CurrentTime;
			Reservation.ChangeReason = TEXT("Logistikroute reserviert");
		}
	}
	return true;
}

int32 FMilWorldMapSession::ReserveLogisticsRoutes(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics,
	const TArray<FMilStrategicLogisticsRouteRequest>& Requests,
	TArray<FMilStrategicLogisticsRouteResult>& OutRoutes, TArray<FString>& OutErrors)
{
	TArray<FMilStrategicLogisticsRouteRequest> Sorted = Requests;
	Sorted.Sort([](const FMilStrategicLogisticsRouteRequest& A,
		const FMilStrategicLogisticsRouteRequest& B)
	{
		if (A.Priority != B.Priority) return A.Priority > B.Priority;
		if (A.RequestedAt != B.RequestedAt) return A.RequestedAt < B.RequestedAt;
		return A.RequestId.ToString() < B.RequestId.ToString();
	});
	OutRoutes.Reset();
	OutErrors.Reset();
	int32 Reserved = 0;
	for (const FMilStrategicLogisticsRouteRequest& Request : Sorted)
	{
		FMilStrategicLogisticsRouteResult Route;
		FString Error;
		if (ReserveLogisticsRoute(Map, Forces, Politics, Logistics, Request, Route, &Error)) ++Reserved;
		OutRoutes.Add(MoveTemp(Route));
		OutErrors.Add(MoveTemp(Error));
	}
	return Reserved;
}

bool FMilWorldMapSession::ReleaseCapacityReservations(FName RequestId, const FString& Reason)
{
	if (RequestId.IsNone() || Reason.TrimStartAndEnd().IsEmpty()) return false;
	bool bReleased = false;
	for (FMilStrategicCapacityReservation& Reservation : CapacityReservations)
	{
		if (!Reservation.bActive || Reservation.RequestId != RequestId) continue;
		Reservation.bActive = false;
		++Reservation.Revision;
		Reservation.ChangedAt = CurrentTime;
		Reservation.ChangeReason = Reason.TrimStartAndEnd();
		bReleased = true;
	}
	return bReleased;
}

bool FMilWorldMapSession::ValidateTransportCapacityState(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	TArray<FString>& OutErrors) const
{
	TSet<FName> PoolIds;
	for (const FMilStrategicTransportPoolState& Pool : TransportPools)
	{
		const FMilStrategicTransportPoolSeed* Seed = Logistics.TransportPoolSeeds.FindByPredicate(
			[&Pool](const FMilStrategicTransportPoolSeed& Candidate) { return Candidate.Id == Pool.Id; });
		if (!Seed || PoolIds.Contains(Pool.Id) || !Forces.FindActor(Pool.OwnerActorId)
			|| !Map.FindNode(Pool.HomeNodeId) || !Logistics.FindCapacityProfile(Pool.Mode)
			|| Pool.CapacityKilogramsPerHour <= 0 || Pool.CapacityCubicMetersPerHour <= 0
			|| Pool.Revision < 1 || Pool.ChangedAt.GetTicks() <= 0 || Pool.ChangeReason.IsEmpty()
			|| (Seed && (Pool.OwnerActorId != Seed->OwnerActorId || Pool.HomeNodeId != Seed->HomeNodeId
				|| Pool.Mode != Seed->Mode
				|| Pool.CapacityKilogramsPerHour != Seed->CapacityKilogramsPerHour
				|| Pool.CapacityCubicMetersPerHour != Seed->CapacityCubicMetersPerHour)))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger strategischer Transportpool: %s"), *Pool.Id.ToString()));
		}
		PoolIds.Add(Pool.Id);
	}
	for (const FMilStrategicTransportPoolSeed& Seed : Logistics.TransportPoolSeeds)
	{
		if (!PoolIds.Contains(Seed.Id))
			OutErrors.Add(FString::Printf(TEXT("Session besitzt keinen Transportpool fuer Seed %s"), *Seed.Id.ToString()));
	}

	TSet<FName> ReservationIds;
	TMap<FString, int64> LinkKilograms;
	TMap<FString, int64> LinkVolumes;
	TMap<FString, int64> PoolKilograms;
	TMap<FString, int64> PoolVolumes;
	for (const FMilStrategicCapacityReservation& Reservation : CapacityReservations)
	{
		const FMilTransportLink* Link = FindTransportLink(Map, Reservation.LinkId);
		const FMilStrategicTransportPoolState* Pool = FindTransportPool(Reservation.PoolId);
		const bool bHourWindow = Reservation.WindowEnd - Reservation.WindowStart == FTimespan::FromHours(1.0)
			&& FloorToStrategicHour(Reservation.WindowStart) == Reservation.WindowStart;
		if (Reservation.Id.IsNone() || ReservationIds.Contains(Reservation.Id)
			|| Reservation.RequestId.IsNone() || !Forces.FindActor(Reservation.ActorId)
			|| !Link || !Pool || Link->Mode != Reservation.Mode || Pool->Mode != Reservation.Mode
			|| Pool->OwnerActorId != Reservation.ActorId || !bHourWindow
			|| Reservation.ReservedKilograms <= 0 || Reservation.ReservedCubicMeters <= 0
			|| Reservation.Priority < 0.0 || Reservation.Priority > 1.0
			|| Reservation.RequestedAt.GetTicks() <= 0 || Reservation.Revision < 1
			|| Reservation.ChangedAt.GetTicks() <= 0 || Reservation.ChangeReason.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Kapazitaetsreservierung: %s"),
				*Reservation.Id.ToString()));
		}
		ReservationIds.Add(Reservation.Id);
		if (!Reservation.bActive || !Link || !Pool) continue;
		const FString LinkKey = CapacityKey(Reservation.LinkId, Reservation.WindowStart);
		const FString PoolKey = CapacityKey(Reservation.PoolId, Reservation.WindowStart);
		LinkKilograms.FindOrAdd(LinkKey) += Reservation.ReservedKilograms;
		LinkVolumes.FindOrAdd(LinkKey) += Reservation.ReservedCubicMeters;
		PoolKilograms.FindOrAdd(PoolKey) += Reservation.ReservedKilograms;
		PoolVolumes.FindOrAdd(PoolKey) += Reservation.ReservedCubicMeters;
	}
	for (const FMilStrategicCapacityReservation& Reservation : CapacityReservations)
	{
		if (!Reservation.bActive) continue;
		const FMilTransportLink* Link = FindTransportLink(Map, Reservation.LinkId);
		const FMilStrategicTransportPoolState* Pool = FindTransportPool(Reservation.PoolId);
		const FMilStrategicCapacityProfile* Profile = Logistics.FindCapacityProfile(Reservation.Mode);
		const FMilInfrastructureStatus* Status = FindInfrastructureStatus(Reservation.LinkId, true);
		if (!Link || !Pool || !Profile || !Status) continue;
		const FString LinkKey = CapacityKey(Reservation.LinkId, Reservation.WindowStart);
		const FString PoolKey = CapacityKey(Reservation.PoolId, Reservation.WindowStart);
		const int64 MaximumLinkKg = FMath::FloorToInt64(Link->Capacity
			* Profile->KilogramsPerCapacityUnit * Status->RemainingCapacityFactor);
		const int64 MaximumLinkVolume = FMath::FloorToInt64(Link->Capacity
			* Profile->CubicMetersPerCapacityUnit * Status->RemainingCapacityFactor);
		if (LinkKilograms.FindRef(LinkKey) > MaximumLinkKg
			|| LinkVolumes.FindRef(LinkKey) > MaximumLinkVolume
			|| PoolKilograms.FindRef(PoolKey) > Pool->CapacityKilogramsPerHour
			|| PoolVolumes.FindRef(PoolKey) > Pool->CapacityCubicMetersPerHour)
		{
			OutErrors.Add(FString::Printf(TEXT("Kapazitaet im Zeitfenster ueberbucht: %s"),
				*Reservation.Id.ToString()));
		}
	}
	return OutErrors.IsEmpty();
}
