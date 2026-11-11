#include "MilStrategicSimulation.h"

namespace
{
	double CriticalityScore(EMilStrategicSupplyLevel Level)
	{
		switch (Level)
		{
		case EMilStrategicSupplyLevel::Depleted: return 1.0;
		case EMilStrategicSupplyLevel::Critical: return 0.8;
		case EMilStrategicSupplyLevel::Low: return 0.5;
		case EMilStrategicSupplyLevel::Sufficient: return 0.1;
		default: return 0.0;
		}
	}

	void AddFactor(FMilStrategicLogisticsAIDecision& Decision, FName Id,
		double Value, const FString& Explanation)
	{
		FMilStrategicLogisticsAIFactor& Factor = Decision.Factors.AddDefaulted_GetRef();
		Factor.Id = Id;
		Factor.Value = Value;
		Factor.Explanation = Explanation;
	}

	bool IsActiveSupplyOrderFor(const FMilWorldMapSession& Session, FName FormationId, FName ResourceId)
	{
		for (const FMilStrategicSupplyOrder& Order : Session.SupplyOrders)
		{
			if (Order.DestinationType != EMilStrategicResourceContainerType::Formation
				|| Order.DestinationId != FormationId
				|| Order.Status == EMilStrategicSupplyOrderStatus::Delivered
				|| Order.Status == EMilStrategicSupplyOrderStatus::Cancelled
				|| Order.Status == EMilStrategicSupplyOrderStatus::Lost) continue;
			if (Order.Resources.ContainsByPredicate([ResourceId](const FMilStrategicResourceAmount& Amount)
			{
				return Amount.ResourceId == ResourceId && Amount.Quantity > 0;
			})) return true;
		}
		return false;
	}

	bool IsActiveProductionFor(const FMilWorldMapSession& Session, FName ActorId, FName RecipeId)
	{
		return Session.ProductionOrders.ContainsByPredicate(
			[ActorId, RecipeId](const FMilStrategicProductionOrder& Order)
			{
				return Order.ActorId == ActorId && Order.RecipeId == RecipeId
					&& Order.Status != EMilStrategicProductionOrderStatus::Completed
					&& Order.Status != EMilStrategicProductionOrderStatus::Cancelled;
			});
	}

	struct FCandidate
	{
		FMilStrategicLogisticsAIDecision Decision;
		FString StableKey;
	};
}

bool FMilWorldMapSession::PlanLogisticsAIDecision(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, FName ActorId, int32 Seed,
	FMilStrategicLogisticsAIDecision& OutDecision, FString* OutError) const
{
	OutDecision = FMilStrategicLogisticsAIDecision();
	const FMilStrategicActorState* ActorState = FindActorState(ActorId);
	if (!Forces.FindActor(ActorId) || !ActorState || ActorState->ControlMode != EMilStrategicControlMode::AI)
	{
		if (OutError) *OutError = TEXT("Logistikplanung benoetigt einen als KI gesteuerten Akteur");
		return false;
	}
	OutDecision.ActorId = ActorId;
	OutDecision.PlannedAt = CurrentTime;
	TArray<FCandidate> Candidates;
	TArray<const FMilStrategicSupplyDemandState*> ActorDemands;
	for (const FMilStrategicSupplyDemandState& Demand : SupplyDemands)
	{
		const FMilStrategicFormation* Formation = FindFormation(Demand.FormationId);
		if (Formation && Formation->ActorId == ActorId && Demand.RequiredQuantity > 0
			&& !IsActiveSupplyOrderFor(*this, Demand.FormationId, Demand.ResourceId))
			ActorDemands.Add(&Demand);
	}
	ActorDemands.Sort([](const FMilStrategicSupplyDemandState& A,
		const FMilStrategicSupplyDemandState& B)
	{
		if (A.Priority != B.Priority) return A.Priority > B.Priority;
		return A.Id.ToString() < B.Id.ToString();
	});

	for (const FMilStrategicSupplyDemandState* Demand : ActorDemands)
	{
		const FMilStrategicFormation* Formation = FindFormation(Demand->FormationId);
		if (!Formation) continue;
		bool bDemandExecutable = false;
		const double Criticality = CriticalityScore(Demand->SupplyLevel);
		const double Endurance = Demand->HoursOfSupply < 0.0 ? 0.0
			: FMath::Clamp(1.0 - Demand->HoursOfSupply / 168.0, 0.0, 1.0);
		for (const FMilStrategicStockpileState& Stockpile : StrategicStockpiles)
		{
			if (Stockpile.OwnerActorId != ActorId) continue;
			const int64 Available = GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
				Stockpile.Id, Demand->ResourceId, true);
			if (Available <= 0) continue;
			const int64 Quantity = FMath::Min(Available, Demand->RequiredQuantity);
			const FMilStrategicResourceDefinition* Definition = Logistics.FindResource(Demand->ResourceId);
			if (!Definition || Quantity <= 0) continue;
			FMilStrategicLogisticsRouteRequest Request;
			Request.RequestId = TEXT("route:ai:planning");
			Request.ActorId = ActorId;
			Request.FromNodeId = Stockpile.NodeId;
			Request.ToNodeId = Formation->CurrentNodeId;
			Request.AllowedModes = {EMilTransportMode::Road, EMilTransportMode::Rail,
				EMilTransportMode::Water, EMilTransportMode::Air};
			Request.CargoKilograms = FMath::Max<int64>(1, FMath::CeilToInt64(
				Definition->KilogramsPerUnit * static_cast<double>(Quantity)));
			Request.CargoCubicMeters = FMath::Max<int64>(1, FMath::CeilToInt64(
				Definition->CubicMetersPerUnit * static_cast<double>(Quantity)));
			Request.DepartureTime = CurrentTime;
			Request.MaximumTransfers = 2;
			Request.Priority = Demand->Priority;
			Request.RequestedAt = CurrentTime;
			FMilStrategicLogisticsRouteResult Route;
			FString RouteError;
			if (!PlanLogisticsRoute(Map, Forces, Politics, Logistics, Request, Route, &RouteError)) continue;
			double RouteSafety = 1.0;
			for (const FMilStrategicLogisticsRouteLeg& Leg : Route.Legs)
			{
				const FMilInfrastructureStatus* Status = FindInfrastructureStatus(Leg.LinkId, true);
				if (Status) RouteSafety = FMath::Min(RouteSafety, Status->RemainingCapacityFactor);
				for (const FMilStrategicLogisticsDisruption& Disruption : LogisticsDisruptions)
					if (Disruption.bActive && Disruption.LinkId == Leg.LinkId)
						RouteSafety = FMath::Min(RouteSafety, Disruption.CapacityFactor);
			}
			const double Availability = FMath::Clamp(static_cast<double>(Quantity)
				/ static_cast<double>(Demand->RequiredQuantity), 0.0, 1.0);
			const double Eta = FMath::Clamp(1.0 - (Route.EstimatedArrival - CurrentTime).GetTotalHours()
				/ 168.0, 0.0, 1.0);
			FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
			Candidate.Decision.ActorId = ActorId;
			Candidate.Decision.Type = EMilStrategicLogisticsAIDecisionType::SupplyOrder;
			Candidate.Decision.DemandId = Demand->Id;
			Candidate.Decision.SourceStockpileId = Stockpile.Id;
			Candidate.Decision.DestinationFormationId = Demand->FormationId;
			Candidate.Decision.ResourceId = Demand->ResourceId;
			Candidate.Decision.Quantity = Quantity;
			Candidate.Decision.Score = FMath::Clamp(Criticality * 0.30 + Demand->Priority * 0.20
				+ Endurance * 0.15 + Availability * 0.15 + Eta * 0.10 + RouteSafety * 0.10, 0.0, 1.0);
			Candidate.Decision.bExecutable = true;
			bDemandExecutable = true;
			Candidate.Decision.PlannedAt = CurrentTime;
			Candidate.Decision.Explanation = FString::Printf(
				TEXT("Bedarf %s kann aus %s ueber eine gepruefte Route beliefert werden."),
				*Demand->Id.ToString(), *Stockpile.Id.ToString());
			AddFactor(Candidate.Decision, TEXT("criticality"), Criticality, TEXT("Mangelstufe des Zielbestands"));
			AddFactor(Candidate.Decision, TEXT("target_priority"), Demand->Priority, TEXT("Versorgungsprioritaet des Ziels"));
			AddFactor(Candidate.Decision, TEXT("endurance"), Endurance, TEXT("Dringlichkeit aus verbleibender Reichweite"));
			AddFactor(Candidate.Decision, TEXT("availability"), Availability, TEXT("Verfuegbarer Anteil der Bedarfsmenge"));
			AddFactor(Candidate.Decision, TEXT("eta"), Eta, TEXT("Bewertung der geprueften Ankunftszeit"));
			AddFactor(Candidate.Decision, TEXT("route_safety"), RouteSafety, TEXT("Schlechtester Infrastruktur-/Stoerungsfaktor"));
			Candidate.StableKey = FString::Printf(TEXT("supply:%s:%s"),
				*Demand->Id.ToString(), *Stockpile.Id.ToString());
		}

		for (const FMilStrategicProductionRecipe& Recipe : Logistics.ProductionRecipes)
		{
			const FMilStrategicResourceAmount* Output = Recipe.Outputs.FindByPredicate(
				[Demand](const FMilStrategicResourceAmount& Amount) { return Amount.ResourceId == Demand->ResourceId; });
			if (!Output || IsActiveProductionFor(*this, ActorId, Recipe.Id)) continue;
			for (const FMilStrategicLogisticsSiteDefinition& Site : Logistics.SiteDefinitions)
			{
				if (Site.OwnerActorId != ActorId) continue;
				bool bCapabilities = true;
				for (EMilStrategicLogisticsSiteCapability Required : Recipe.RequiredCapabilities)
					bCapabilities &= Site.Capabilities.Contains(Required);
				if (!bCapabilities) continue;
				double InputAvailability = 1.0;
				for (const FMilStrategicResourceAmount& Input : Recipe.Inputs)
				{
					const int64 Available = GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
						Site.StockpileId, Input.ResourceId, true);
					InputAvailability = FMath::Min(InputAvailability,
						FMath::Clamp(static_cast<double>(Available) / static_cast<double>(Input.Quantity), 0.0, 1.0));
				}
				FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
				Candidate.Decision.ActorId = ActorId;
				Candidate.Decision.Type = EMilStrategicLogisticsAIDecisionType::ProductionOrder;
				Candidate.Decision.DemandId = Demand->Id;
				Candidate.Decision.ResourceId = Demand->ResourceId;
				Candidate.Decision.SiteId = Site.Id;
				Candidate.Decision.RecipeId = Recipe.Id;
				Candidate.Decision.Quantity = Output->Quantity;
				Candidate.Decision.Score = FMath::Clamp(Criticality * 0.40 + Demand->Priority * 0.30
					+ InputAvailability * 0.20 + 0.10, 0.0, 1.0);
				Candidate.Decision.bExecutable = InputAvailability >= 1.0;
				bDemandExecutable |= Candidate.Decision.bExecutable;
				Candidate.Decision.PlannedAt = CurrentTime;
				Candidate.Decision.Explanation = FString::Printf(TEXT("Rezept %s kann Bedarf %s lokal erzeugen."),
					*Recipe.Id.ToString(), *Demand->Id.ToString());
				if (!Candidate.Decision.bExecutable)
					Candidate.Decision.FailureReason = TEXT("Produktionsmaterial nicht vollstaendig verfuegbar");
				AddFactor(Candidate.Decision, TEXT("criticality"), Criticality, TEXT("Mangelstufe des Zielbestands"));
				AddFactor(Candidate.Decision, TEXT("target_priority"), Demand->Priority, TEXT("Versorgungsprioritaet des Ziels"));
				AddFactor(Candidate.Decision, TEXT("input_availability"), InputAvailability, TEXT("Verfuegbarkeit aller Rezepteingaenge"));
				Candidate.StableKey = FString::Printf(TEXT("production:%s:%s:%s"),
					*Demand->Id.ToString(), *Site.Id.ToString(), *Recipe.Id.ToString());
			}
		}
		// Bedarfe sind bereits stabil nach Prioritaet und ID sortiert. Sobald die hoechste
		// ausfuehrbare Bedarfsklasse gefunden ist, duerfen niedrigere Bedarfe sie nicht
		// verdraengen und benoetigen auch keine weiteren teuren Routenberechnungen.
		if (bDemandExecutable) break;
	}

	for (const FMilStrategicLogisticsSiteDefinition& Site : Logistics.SiteDefinitions)
	{
		if (Site.OwnerActorId != ActorId
			|| !Site.Capabilities.Contains(EMilStrategicLogisticsSiteCapability::Repair)) continue;
		for (const FMilTransportLink& Link : Map.TransportLinks)
		{
			if (Link.FromNodeId != Site.NodeId && Link.ToNodeId != Site.NodeId) continue;
			const FMilInfrastructureStatus* Status = FindInfrastructureStatus(Link.Id, true);
			if (!Status || Status->RemainingCapacityFactor >= 1.0 - UE_DOUBLE_SMALL_NUMBER
				|| RestorationTasks.ContainsByPredicate([&Link](const FMilStrategicRestorationTask& Task)
				{
					return Task.ObjectId == Link.Id && Task.bTransportLink
						&& Task.Status != EMilStrategicRestorationTaskStatus::Completed
						&& Task.Status != EMilStrategicRestorationTaskStatus::Cancelled;
				})) continue;
			double Materials = 1.0;
			for (const FMilStrategicResourceAmount& Material : Site.RepairMaterialsPerWorkHour)
			{
				const int64 Available = GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
					Site.StockpileId, Material.ResourceId, true);
				Materials = FMath::Min(Materials, FMath::Clamp(static_cast<double>(Available)
					/ static_cast<double>(Material.Quantity), 0.0, 1.0));
			}
			const double Damage = 1.0 - Status->RemainingCapacityFactor;
			const double Importance = FMath::Clamp(static_cast<double>(Link.CapacityClass) / 5.0, 0.0, 1.0);
			FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
			Candidate.Decision.ActorId = ActorId;
			Candidate.Decision.Type = EMilStrategicLogisticsAIDecisionType::RestorationTask;
			Candidate.Decision.SiteId = Site.Id;
			Candidate.Decision.InfrastructureObjectId = Link.Id;
			Candidate.Decision.bTransportLink = true;
			Candidate.Decision.TargetCapacityFactor = 1.0;
			Candidate.Decision.Score = FMath::Clamp(Damage * 0.50 + Importance * 0.20 + Materials * 0.30, 0.0, 1.0);
			Candidate.Decision.bExecutable = Materials >= 1.0;
			Candidate.Decision.PlannedAt = CurrentTime;
			Candidate.Decision.Explanation = FString::Printf(TEXT("Angeschlossene Infrastruktur %s ist auf %.0f %% reduziert."),
				*Link.Id.ToString(), Status->RemainingCapacityFactor * 100.0);
			if (!Candidate.Decision.bExecutable) Candidate.Decision.FailureReason = TEXT("Reparaturmaterial fehlt");
			AddFactor(Candidate.Decision, TEXT("capacity_damage"), Damage, TEXT("Verlorener Kapazitaetsanteil"));
			AddFactor(Candidate.Decision, TEXT("link_importance"), Importance, TEXT("Kapazitaetsklasse der Verbindung"));
			AddFactor(Candidate.Decision, TEXT("material_availability"), Materials, TEXT("Verfuegbarkeit einer Reparaturstunde"));
			Candidate.StableKey = FString::Printf(TEXT("restoration:%s:%s"), *Site.Id.ToString(), *Link.Id.ToString());
		}
	}

	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		if (A.Decision.bExecutable != B.Decision.bExecutable) return A.Decision.bExecutable;
		if (!FMath::IsNearlyEqual(A.Decision.Score, B.Decision.Score)) return A.Decision.Score > B.Decision.Score;
		return A.StableKey < B.StableKey;
	});
	if (!Candidates.IsEmpty() && Candidates[0].Decision.bExecutable)
	{
		OutDecision = MoveTemp(Candidates[0].Decision);
	}
	else
	{
		OutDecision.Type = EMilStrategicLogisticsAIDecisionType::NoAction;
		OutDecision.bExecutable = false;
		OutDecision.Score = Candidates.IsEmpty() ? 0.0 : Candidates[0].Decision.Score;
		OutDecision.Explanation = Candidates.IsEmpty()
			? TEXT("Kein offener Bedarf und keine reparaturbeduerftige angeschlossene Infrastruktur.")
			: TEXT("Der bestbewertete Logistikkandidat ist nicht ausfuehrbar.");
		OutDecision.FailureReason = Candidates.IsEmpty()
			? TEXT("Kein begruendeter Logistikauftrag") : Candidates[0].Decision.FailureReason;
		if (!Candidates.IsEmpty())
		{
			OutDecision.DemandId = Candidates[0].Decision.DemandId;
			OutDecision.Factors = Candidates[0].Decision.Factors;
		}
	}
	AddFactor(OutDecision, TEXT("seed"), static_cast<double>(Seed),
		TEXT("Seed ist dokumentiert; fachliche Gleichstaende bleiben stabil nach ID sortiert"));
	OutDecision.ActorId = ActorId;
	OutDecision.PlannedAt = CurrentTime;
	OutDecision.Revision = 1;
	return true;
}

int32 FMilWorldMapSession::RunLogisticsAI(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, int32 Seed, int32 MaximumDecisions)
{
	TArray<FName> DueActors;
	for (const FMilStrategicActorState& State : ActorStates)
		if (State.ControlMode == EMilStrategicControlMode::AI
			&& (State.NextLogisticsPlanningAt.GetTicks() <= 0 || State.NextLogisticsPlanningAt <= CurrentTime))
			DueActors.Add(State.ActorId);
	DueActors.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
	int32 Executed = 0;
	int32 Planned = 0;
	for (FName ActorId : DueActors)
	{
		if (MaximumDecisions >= 0 && Planned >= MaximumDecisions) break;
		FMilStrategicLogisticsAIDecision Decision;
		FString Error;
		if (!PlanLogisticsAIDecision(Map, Forces, Politics, Logistics, ActorId, Seed, Decision, &Error)) continue;
		Decision.Id = FName(*FString::Printf(TEXT("logistics-ai-decision:%08d"), LogisticsAIDecisions.Num() + 1));
		const FString Suffix = FString::Printf(TEXT("%s:%lld:%d"),
			*ActorId.ToString(), CurrentTime.GetTicks(), LogisticsAIDecisions.Num() + 1);
		bool bExecuted = false;
		switch (Decision.Type)
		{
		case EMilStrategicLogisticsAIDecisionType::SupplyOrder:
		{
			FMilStrategicResourceAmount Amount;
			Amount.ResourceId = Decision.ResourceId;
			Amount.Quantity = Decision.Quantity;
			bExecuted = CreateSupplyOrder(Map, Forces, Politics, Logistics, ActorId,
				EMilStrategicControlMode::AI, FName(*(FString(TEXT("supply-order:ai:")) + Suffix)),
				EMilStrategicResourceContainerType::Stockpile, Decision.SourceStockpileId,
				EMilStrategicResourceContainerType::Formation, Decision.DestinationFormationId,
				{Amount}, {EMilTransportMode::Road, EMilTransportMode::Rail,
					EMilTransportMode::Water, EMilTransportMode::Air}, Decision.Score,
				CurrentTime + FTimespan::FromHours(168.0), 0, 2,
				TEXT("Deterministische Logistik-KI: priorisierter Versorgungsbedarf"), &Error);
			break;
		}
		case EMilStrategicLogisticsAIDecisionType::ProductionOrder:
			bExecuted = CreateProductionOrder(Map, Forces, Logistics, ActorId,
				EMilStrategicControlMode::AI, FName(*(FString(TEXT("production-order:ai:")) + Suffix)),
				Decision.SiteId, Decision.RecipeId, 1,
				TEXT("Deterministische Logistik-KI: Produktion fuer priorisierten Bedarf"), &Error);
			break;
		case EMilStrategicLogisticsAIDecisionType::RestorationTask:
			bExecuted = CreateRestorationTask(Map, Forces, Logistics, ActorId,
				EMilStrategicControlMode::AI, FName(*(FString(TEXT("restoration-task:ai:")) + Suffix)),
				Decision.SiteId, Decision.InfrastructureObjectId, Decision.bTransportLink,
				Decision.TargetCapacityFactor, 4,
				TEXT("Deterministische Logistik-KI: priorisierte Infrastrukturreparatur"), &Error);
			break;
		default: break;
		}
		Decision.bExecuted = bExecuted;
		if (!bExecuted && !Error.IsEmpty()) Decision.FailureReason = Error;
		LogisticsAIDecisions.Add(Decision);
		++Planned;
		Executed += bExecuted;
		if (FMilStrategicActorState* State = FindActorState(ActorId))
			State->NextLogisticsPlanningAt = CurrentTime + FTimespan::FromHours(6.0);
	}
	return Executed;
}

bool FMilWorldMapSession::ValidateLogisticsAIState(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	TArray<FString>& OutErrors) const
{
	TSet<FName> DecisionIds;
	for (const FMilStrategicLogisticsAIDecision& Decision : LogisticsAIDecisions)
	{
		TSet<FName> FactorIds;
		bool bFactorsValid = !Decision.Factors.IsEmpty();
		for (const FMilStrategicLogisticsAIFactor& Factor : Decision.Factors)
		{
			bFactorsValid &= !Factor.Id.IsNone() && !FactorIds.Contains(Factor.Id)
				&& FMath::IsFinite(Factor.Value) && !Factor.Explanation.IsEmpty();
			FactorIds.Add(Factor.Id);
		}
		bool bReferencesValid = true;
		if (Decision.Type == EMilStrategicLogisticsAIDecisionType::SupplyOrder)
			bReferencesValid = FindStrategicStockpile(Decision.SourceStockpileId)
				&& FindFormation(Decision.DestinationFormationId)
				&& Logistics.FindResource(Decision.ResourceId) && Decision.Quantity > 0;
		else if (Decision.Type == EMilStrategicLogisticsAIDecisionType::ProductionOrder)
			bReferencesValid = Logistics.FindSite(Decision.SiteId)
				&& Logistics.FindProductionRecipe(Decision.RecipeId);
		else if (Decision.Type == EMilStrategicLogisticsAIDecisionType::RestorationTask)
			bReferencesValid = Logistics.FindSite(Decision.SiteId)
				&& Map.TransportLinks.ContainsByPredicate([&Decision](const FMilTransportLink& Link)
				{ return Link.Id == Decision.InfrastructureObjectId; });
		if (Decision.Id.IsNone() || DecisionIds.Contains(Decision.Id) || !Forces.FindActor(Decision.ActorId)
			|| !bFactorsValid || !bReferencesValid || !FMath::IsFinite(Decision.Score)
			|| Decision.Score < 0.0 || Decision.Score > 1.0 || Decision.PlannedAt.GetTicks() <= 0
			|| Decision.Revision < 1 || Decision.Explanation.IsEmpty()
			|| (Decision.bExecuted && !Decision.bExecutable)
			|| (Decision.Type == EMilStrategicLogisticsAIDecisionType::NoAction && Decision.bExecuted))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Logistik-KI-Entscheidung: %s"),
				*Decision.Id.ToString()));
		}
		DecisionIds.Add(Decision.Id);
	}
	return OutErrors.IsEmpty();
}
