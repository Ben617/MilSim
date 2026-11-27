#include "MilStrategicFreePlay.h"

#include "Dom/JsonObject.h"
#include "JsonObjectConverter.h"
#include "MilStrategicForces.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicSimulation.h"
#include "MilStrategicUnitValues.h"
#include "MilWorldMapData.h"
#include "Misc/FileHelper.h"
#include "Misc/Crc.h"

namespace
{
	bool RevisionMatches(const FString& Actual, const FString& Expected, const TArray<FString>& Compatible)
	{
		return Actual == Expected || Compatible.Contains(Actual);
	}

	bool HasTransportLink(const FMilWorldMapDocument& Map, FName Id)
	{
		return Map.TransportLinks.ContainsByPredicate([Id](const FMilTransportLink& Link) { return Link.Id == Id; });
	}

	FName ResolveControllerActor(FName StateId, const FMilStrategicForcePackage& Forces,
		const FMilStrategicOperationsPackage& Operations, const FMilWorldMapSession& Session)
	{
		if (StateId.IsNone()) return NAME_None;
		for (const FMilStrategicFrontSideBinding& Binding : Operations.FrontSideBindings)
		{
			const FMilFrontLine* Front = Session.FrontLines.FindByPredicate(
				[&Binding](const auto& Candidate) { return Candidate.Id == Binding.FrontId; });
			if (!Front) continue;
			if (Front->SideAStateId == StateId) return Binding.SideAActorId;
			if (Front->SideBStateId == StateId) return Binding.SideBActorId;
		}
		if (const FMilStrategicActorDefinition* Actor = Forces.Actors.FindByPredicate(
			[StateId](const auto& Candidate) { return Candidate.StateId == StateId; })) return Actor->Id;
		return NAME_None;
	}

	double ActorReadiness(const FMilWorldMapSession& Session, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, FName ActorId, const TArray<FName>& FormationIds,
		int32& OutKnown)
	{
		double Sum = 0.0;
		OutKnown = 0;
		for (const FMilStrategicFormation& Formation : Session.Formations)
		{
			if (Formation.ActorId != ActorId || (!FormationIds.IsEmpty() && !FormationIds.Contains(Formation.Id))) continue;
			FMilStrategicReadinessResult Result;
			if (Session.DeriveReadiness(Logistics, UnitValues, Formation.Id, Result) && Result.bValueKnown)
			{
				Sum += Result.Value;
				++OutKnown;
			}
		}
		return OutKnown > 0 ? Sum / static_cast<double>(OutKnown) : 0.0;
	}

	FString ResourceContainerKey(EMilStrategicResourceContainerType Type, FName Id)
	{
		return FString::Printf(TEXT("%d:%s"), static_cast<int32>(Type), *Id.ToString());
	}

	void CompactPeriodicResourceTransactions(FMilWorldMapSession& Session, int32 FirstNewIndex)
	{
		if (FirstNewIndex < 0 || FirstNewIndex >= Session.ResourceTransactions.Num()) return;
		TArray<FMilStrategicResourceTransaction> Compacted;
		Compacted.Reserve(Session.ResourceTransactions.Num());
		for (int32 Index = 0; Index < FirstNewIndex; ++Index)
			Compacted.Add(Session.ResourceTransactions[Index]);
		TMap<FString, int32> LastForResource;
		for (int32 Index = FirstNewIndex; Index < Session.ResourceTransactions.Num(); ++Index)
		{
			const FMilStrategicResourceTransaction& Transaction = Session.ResourceTransactions[Index];
			const FString ResourceKey = FString::Printf(TEXT("%s:%s"),
				*ResourceContainerKey(Transaction.ContainerType, Transaction.ContainerId),
				*Transaction.ResourceId.ToString());
			const int32* PreviousIndex = LastForResource.Find(ResourceKey);
			if (Transaction.Type == EMilStrategicResourceTransactionType::Consumption
				&& Transaction.PreviousReservedQuantity == Transaction.NewReservedQuantity
				&& PreviousIndex && Compacted.IsValidIndex(*PreviousIndex))
			{
				FMilStrategicResourceTransaction& Previous = Compacted[*PreviousIndex];
				if (Previous.Type == Transaction.Type
					&& Previous.NewQuantity == Transaction.PreviousQuantity
					&& Previous.NewReservedQuantity == Transaction.PreviousReservedQuantity
					&& Previous.RequestingActorId == Transaction.RequestingActorId
					&& Previous.Reason == Transaction.Reason)
				{
					Previous.NewQuantity = Transaction.NewQuantity;
					Previous.NewReservedQuantity = Transaction.NewReservedQuantity;
					Previous.ChangedAt = Transaction.ChangedAt;
					continue;
				}
			}
			LastForResource.Add(ResourceKey, Compacted.Add(Transaction));
		}
		Session.ResourceTransactions = MoveTemp(Compacted);

		TMap<FString, int32> Revisions;
		for (int32 Index = 0; Index < Session.ResourceTransactions.Num(); ++Index)
		{
			FMilStrategicResourceTransaction& Transaction = Session.ResourceTransactions[Index];
			int32& Revision = Revisions.FindOrAdd(ResourceContainerKey(
				Transaction.ContainerType, Transaction.ContainerId), 1);
			Transaction.Revision = ++Revision;
			Transaction.Id = FName(*FString::Printf(TEXT("resource-transaction:%08d"), Index + 1));
		}
		for (FMilStrategicStockpileState& Stockpile : Session.StrategicStockpiles)
			Stockpile.Inventory.Revision = Revisions.FindRef(ResourceContainerKey(
				EMilStrategicResourceContainerType::Stockpile, Stockpile.Id));
		for (FMilStrategicFormationSupplyState& Supply : Session.FormationSupplyStates)
			Supply.Inventory.Revision = Revisions.FindRef(ResourceContainerKey(
				EMilStrategicResourceContainerType::Formation, Supply.FormationId));
		for (FMilStrategicShipmentState& Shipment : Session.Shipments)
			Shipment.Cargo.Revision = Revisions.FindRef(ResourceContainerKey(
				EMilStrategicResourceContainerType::Shipment, Shipment.Id));
		for (FMilStrategicStockpileState& Stockpile : Session.StrategicStockpiles)
			if (Stockpile.Inventory.Revision == 0) Stockpile.Inventory.Revision = 1;
		for (FMilStrategicFormationSupplyState& Supply : Session.FormationSupplyStates)
			if (Supply.Inventory.Revision == 0) Supply.Inventory.Revision = 1;
		for (FMilStrategicShipmentState& Shipment : Session.Shipments)
			if (Shipment.Cargo.Revision == 0) Shipment.Cargo.Revision = 1;
	}
}

bool FMilStrategicStepRecord::Validate(FString* OutError) const
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (Id.IsNone() || Revision < 1 || StartedAt.GetTicks() <= 0 || EndedAt <= StartedAt
		|| !FMath::IsFinite(Hours) || Hours <= 0.0
		|| !FMath::IsNearlyEqual((EndedAt - StartedAt).GetTotalHours(), Hours, 0.000001)
		|| Phases.Num() != 7)
		return Fail(TEXT("Strategischer Schritt besitzt einen ungueltigen Kopf"));
	for (int32 Index = 0; Index < Phases.Num(); ++Index)
	{
		if (static_cast<int32>(Phases[Index].Phase) != Index || Phases[Index].ChangeCount < 0
			|| Phases[Index].Explanation.TrimStartAndEnd().IsEmpty())
			return Fail(TEXT("Strategischer Schritt besitzt eine ungueltige Phasenfolge"));
	}
	return true;
}

bool FMilFreePlayStrategicAIDecision::Validate(FString* OutError) const
{
	auto Fail = [OutError](const TCHAR* Message) { if (OutError) *OutError = Message; return false; };
	if (Id.IsNone() || ActorId.IsNone() || !FMath::IsFinite(Score) || Score < 0.0 || Score > 1.0
		|| PlannedAt.GetTicks() <= 0 || Factors.Num() != 5 || Explanation.TrimStartAndEnd().IsEmpty()
		|| (bExecuted && (Type != EMilFreePlayStrategicAIDecisionType::ReinforceFront
			|| SectionId.IsNone() || FormationId.IsNone())))
		return Fail(TEXT("Strategische KI-Entscheidung besitzt einen ungueltigen Kopf"));
	TSet<FName> FactorIds;
	for (const FMilFreePlayStrategicAIFactor& Factor : Factors)
	{
		if (Factor.Id.IsNone() || FactorIds.Contains(Factor.Id) || !FMath::IsFinite(Factor.Value)
			|| Factor.Value < 0.0 || Factor.Value > 1.5 || Factor.Explanation.TrimStartAndEnd().IsEmpty())
			return Fail(TEXT("Strategische KI-Entscheidung besitzt ungueltige Faktoren"));
		FactorIds.Add(Factor.Id);
	}
	return true;
}

const FMilFreePlayScenarioDefinition* FMilFreePlayScenarioPackage::FindScenario(FName Id) const
{
	return Scenarios.FindByPredicate([Id](const auto& Scenario) { return Scenario.Id == Id; });
}

const FMilFreePlayDifficultyDefinition* FMilFreePlayScenarioPackage::FindDifficulty(FName Id) const
{
	return Difficulties.FindByPredicate([Id](const auto& Difficulty) { return Difficulty.Id == Id; });
}

bool FMilFreePlayScenarioPackage::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion || PackageId.IsNone() || PackageRevision.IsEmpty())
		OutErrors.Add(TEXT("Freies-Spiel-Paket besitzt ungueltigen Kopf oder Formatversion"));
	if (MapPackageId != Map.PackageId || MapPackageRevision != Map.PackageRevision)
		OutErrors.Add(TEXT("Freies-Spiel-Paket verweist auf ein anderes Weltkartenpaket"));
	if (ForcePackageId != Forces.PackageId || ForcePackageRevision != Forces.PackageRevision)
		OutErrors.Add(TEXT("Freies-Spiel-Paket verweist auf ein anderes Streitkraeftepaket"));
	if (PoliticsPackageId != Politics.PackageId || PoliticsPackageRevision != Politics.PackageRevision)
		OutErrors.Add(TEXT("Freies-Spiel-Paket verweist auf ein anderes Politikpaket"));
	if (LogisticsPackageId != Logistics.PackageId || LogisticsPackageRevision != Logistics.PackageRevision)
		OutErrors.Add(TEXT("Freies-Spiel-Paket verweist auf ein anderes Logistikpaket"));
	if (UnitValuesPackageId != UnitValues.PackageId
		|| !RevisionMatches(UnitValuesPackageRevision, UnitValues.PackageRevision, UnitValues.CompatiblePackageRevisions))
		OutErrors.Add(TEXT("Freies-Spiel-Paket verweist auf ein anderes Einheitenwertepaket"));
	if (OperationsPackageId != Operations.PackageId
		|| !RevisionMatches(OperationsPackageRevision, Operations.PackageRevision, Operations.CompatiblePackageRevisions))
		OutErrors.Add(TEXT("Freies-Spiel-Paket verweist auf ein anderes Operationspaket"));

	TSet<FName> DifficultyIds;
	for (const FMilFreePlayDifficultyDefinition& Difficulty : Difficulties)
	{
		if (Difficulty.Id.IsNone() || Difficulty.DisplayName.TrimStartAndEnd().IsEmpty()
			|| DifficultyIds.Contains(Difficulty.Id) || Difficulty.AIPlanningMultiplier < 0.25
			|| Difficulty.AIPlanningMultiplier > 4.0 || Difficulty.PlayerSupplyMultiplier < 0.25
			|| Difficulty.PlayerSupplyMultiplier > 4.0)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Freies-Spiel-Schwierigkeit: %s"), *Difficulty.Id.ToString()));
		}
		DifficultyIds.Add(Difficulty.Id);
	}
	TSet<FName> ScenarioIds;
	for (const FMilFreePlayScenarioDefinition& Scenario : Scenarios)
	{
		bool bValid = !Scenario.Id.IsNone() && !Scenario.DisplayName.TrimStartAndEnd().IsEmpty()
			&& !ScenarioIds.Contains(Scenario.Id) && Scenario.StartsAt.GetTicks() > 0
			&& Scenario.EndsAt > Scenario.StartsAt && !Scenario.PlayableActorIds.IsEmpty()
			&& Scenario.PlayableActorIds.Contains(Scenario.DefaultPlayerActorId)
			&& Scenario.DifficultyIds.Contains(Scenario.DefaultDifficultyId);
		TSet<FName> ActorIds;
		for (FName ActorId : Scenario.PlayableActorIds)
		{
			const FMilStrategicActorDefinition* Actor = Forces.FindActor(ActorId);
			bValid &= Actor && Actor->bPlayable && !ActorIds.Contains(ActorId);
			ActorIds.Add(ActorId);
		}
		for (FName DifficultyId : Scenario.DifficultyIds)
			bValid &= DifficultyIds.Contains(DifficultyId);
		TSet<FName> ConditionIds;
		for (const FMilFreePlayVictoryConditionDefinition& Condition : Scenario.VictoryConditions)
		{
			bool bConditionValid = !Condition.Id.IsNone() && !ConditionIds.Contains(Condition.Id)
				&& !Condition.BeneficiaryActorId.IsNone() && Forces.FindActor(Condition.BeneficiaryActorId)
				&& Scenario.PlayableActorIds.Contains(Condition.BeneficiaryActorId)
				&& Condition.Threshold >= 0.0 && Condition.Threshold <= 1.0
				&& !Condition.Description.TrimStartAndEnd().IsEmpty();
			if (!Condition.TargetActorId.IsNone()) bConditionValid &= Forces.FindActor(Condition.TargetActorId) != nullptr
				&& Scenario.PlayableActorIds.Contains(Condition.TargetActorId);
			if (Condition.Type == EMilFreePlayVictoryConditionType::ControlRegions
				|| Condition.Type == EMilFreePlayVictoryConditionType::ControlInfrastructure)
				bConditionValid &= !Condition.TargetIds.IsEmpty();
			if (Condition.Type == EMilFreePlayVictoryConditionType::ReduceEnemyReadiness)
				bConditionValid &= !Condition.TargetActorId.IsNone();
			for (FName TargetId : Condition.TargetIds)
			{
				if (Condition.Type == EMilFreePlayVictoryConditionType::ControlRegions)
					bConditionValid &= Map.FindRegion(TargetId) != nullptr;
				else if (Condition.Type == EMilFreePlayVictoryConditionType::ControlInfrastructure)
					bConditionValid &= Map.FindNode(TargetId) != nullptr || HasTransportLink(Map, TargetId);
				else if (Condition.Type == EMilFreePlayVictoryConditionType::ReduceEnemyReadiness
					|| Condition.Type == EMilFreePlayVictoryConditionType::PreserveOwnReadiness)
					bConditionValid &= Forces.FindFormation(TargetId) != nullptr;
			}
			if (!bConditionValid)
				OutErrors.Add(FString::Printf(TEXT("Ungueltige Siegbedingung %s in Szenario %s"),
					*Condition.Id.ToString(), *Scenario.Id.ToString()));
			ConditionIds.Add(Condition.Id);
		}
		TSet<FName> EventIds;
		for (const FMilFreePlayEventDefinition& Event : Scenario.Events)
		{
			const FMilStrategicFormationDefinition* Formation = Forces.FindFormation(Event.FormationId);
			const FMilStrategicLogisticsSiteDefinition* Site = Logistics.FindSite(Event.SiteId);
			const FMilStrategicProductionRecipe* Recipe = Logistics.FindProductionRecipe(Event.RecipeId);
			bool bEventValid = !Event.Id.IsNone() && !EventIds.Contains(Event.Id)
				&& Scenario.PlayableActorIds.Contains(Event.ActorId)
				&& Event.TriggerAt >= Scenario.StartsAt && Event.TriggerAt <= Scenario.EndsAt
				&& !Event.DisplayName.TrimStartAndEnd().IsEmpty()
				&& !Event.Description.TrimStartAndEnd().IsEmpty();
			if (Event.Type == EMilFreePlayEventType::Mobilization
				|| Event.Type == EMilFreePlayEventType::Reinforcement)
			{
				bEventValid &= Formation && Formation->ActorId == Event.ActorId;
			}
			else
			{
				bEventValid &= Site && Site->OwnerActorId == Event.ActorId && Recipe
					&& Event.RequestedBatches > 0
					&& Event.RequestedBatches <= Recipe->MaximumBatchesPerOrder;
			}
			if (!bEventValid)
				OutErrors.Add(FString::Printf(TEXT("Ungueltiges Szenarioereignis %s in Szenario %s"),
					*Event.Id.ToString(), *Scenario.Id.ToString()));
			EventIds.Add(Event.Id);
		}
		bValid &= !Scenario.VictoryConditions.IsEmpty();
		if (!bValid)
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges Freies-Spiel-Szenario: %s"), *Scenario.Id.ToString()));
		ScenarioIds.Add(Scenario.Id);
	}
	if (Difficulties.IsEmpty() || Scenarios.IsEmpty())
		OutErrors.Add(TEXT("Freies-Spiel-Paket benoetigt mindestens eine Schwierigkeit und ein Szenario"));
	return OutErrors.IsEmpty();
}

bool FMilFreePlayScenarioPackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson))
	{
		if (OutError) *OutError = TEXT("Freies-Spiel-Paket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilFreePlayScenarioPackage::FromJsonString(const FString& Json,
	FMilFreePlayScenarioPackage& OutPackage, FString* OutError)
{
	FMilFreePlayScenarioPackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0)
		|| Candidate.FormatVersion != LatestFormatVersion)
	{
		if (OutError) *OutError = TEXT("Freies-Spiel-Paket ist kein gueltiges Format-1-JSON");
		return false;
	}
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilFreePlayScenarioPackage::LoadJsonFile(const FString& Filename,
	FMilFreePlayScenarioPackage& OutPackage, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Freies-Spiel-Paket konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, OutPackage, OutError);
}

bool FMilFreePlaySessionContract::ValidateBasic(TArray<FString>& OutErrors) const
{
	TSet<FName> ApplicationIds;
	FDateTime PreviousApplicationTime;
	for (const FMilFreePlayEventApplication& Application : EventApplications)
	{
		if (Application.EventId.IsNone() || Application.ActorId.IsNone()
			|| Application.RelatedObjectId.IsNone() || ApplicationIds.Contains(Application.EventId)
			|| Application.AppliedAt.GetTicks() <= 0
			|| (PreviousApplicationTime.GetTicks() > 0 && Application.AppliedAt < PreviousApplicationTime)
			|| Application.Explanation.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Freies-Spiel-Ereignisanwendung: %s"),
				*Application.EventId.ToString()));
		}
		ApplicationIds.Add(Application.EventId);
		PreviousApplicationTime = Application.AppliedAt;
	}
	TSet<FName> ConditionIds;
	for (const FMilFreePlayVictoryConditionState& State : VictoryConditionStates)
	{
		if (State.ConditionId.IsNone() || State.BeneficiaryActorId.IsNone()
			|| ConditionIds.Contains(State.ConditionId) || !FMath::IsFinite(State.Progress)
			|| State.Progress < 0.0 || State.Progress > 1.0 || State.EvaluatedAt.GetTicks() <= 0
			|| State.Explanation.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Freies-Spiel-Zielzustand: %s"),
				*State.ConditionId.ToString()));
		}
		ConditionIds.Add(State.ConditionId);
	}
	TSet<FName> WinnerIds;
	for (FName WinnerId : WinnerActorIds)
	{
		if (WinnerId.IsNone() || WinnerIds.Contains(WinnerId))
			OutErrors.Add(TEXT("Freies-Spiel-Abschluss besitzt ungueltige oder doppelte Gewinner"));
		WinnerIds.Add(WinnerId);
	}
	if (!bEnabled)
	{
		if (Lifecycle != EMilFreePlayLifecycle::LegacySandbox || !SessionId.IsNone()
			|| !ScenarioPackageId.IsNone() || !ScenarioPackageRevision.IsEmpty() || !ScenarioId.IsNone()
			|| !PlayerActorId.IsNone() || !DifficultyId.IsNone() || RandomSeed != 0
			|| StartedAt.GetTicks() > 0 || EndsAt.GetTicks() > 0 || EvaluationRevision != 0
			|| !VictoryConditionStates.IsEmpty() || !WinnerActorIds.IsEmpty()
			|| PlayerOutcome != EMilFreePlayOutcome::None || CompletedAt.GetTicks() > 0
			|| !CompletionReason.IsEmpty() || !EventApplications.IsEmpty())
		{
			OutErrors.Add(TEXT("Deaktivierter Freies-Spiel-Vertrag enthaelt aktive Sitzungsdaten"));
		}
		return OutErrors.IsEmpty();
	}
	if (Lifecycle == EMilFreePlayLifecycle::LegacySandbox || SessionId.IsNone()
		|| ScenarioPackageId.IsNone() || ScenarioPackageRevision.IsEmpty() || ScenarioId.IsNone()
		|| PlayerActorId.IsNone() || DifficultyId.IsNone() || StartedAt.GetTicks() <= 0 || EndsAt <= StartedAt)
	{
		OutErrors.Add(TEXT("Aktiver Freies-Spiel-Vertrag ist unvollstaendig"));
	}
	if (EvaluationRevision < 0)
		OutErrors.Add(TEXT("Freies-Spiel-Auswertungsrevision ist ungueltig"));
	if (Lifecycle == EMilFreePlayLifecycle::Running
		&& (PlayerOutcome != EMilFreePlayOutcome::None || CompletedAt.GetTicks() > 0
			|| !WinnerActorIds.IsEmpty() || !CompletionReason.IsEmpty()))
	{
		OutErrors.Add(TEXT("Laufendes Freies Spiel enthaelt bereits einen Abschluss"));
	}
	if (Lifecycle == EMilFreePlayLifecycle::Completed
		&& (PlayerOutcome == EMilFreePlayOutcome::None || CompletedAt.GetTicks() <= 0
			|| CompletionReason.TrimStartAndEnd().IsEmpty()))
	{
		OutErrors.Add(TEXT("Abgeschlossenes Freies Spiel besitzt kein gueltiges Ergebnis"));
	}
	if (Lifecycle == EMilFreePlayLifecycle::Completed
		&& ((PlayerOutcome == EMilFreePlayOutcome::Victory && !WinnerIds.Contains(PlayerActorId))
			|| (PlayerOutcome == EMilFreePlayOutcome::Defeat
				&& (WinnerIds.IsEmpty() || WinnerIds.Contains(PlayerActorId)))))
	{
		OutErrors.Add(TEXT("Freies-Spiel-Spielerausgang widerspricht der Gewinnerliste"));
	}
	return OutErrors.IsEmpty();
}

bool MilSim::WorldMap::BuildFreePlaySessionContract(const FMilFreePlayScenarioPackage& Package,
	FName ScenarioId, FName SessionId, FName PlayerActorId, FName DifficultyId, int32 RandomSeed,
	FMilFreePlaySessionContract& OutContract, FString* OutError)
{
	const FMilFreePlayScenarioDefinition* Scenario = Package.FindScenario(ScenarioId);
	const FName ChosenDifficulty = DifficultyId.IsNone() && Scenario ? Scenario->DefaultDifficultyId : DifficultyId;
	if (!Scenario || SessionId.IsNone() || !Scenario->PlayableActorIds.Contains(PlayerActorId)
		|| !Scenario->DifficultyIds.Contains(ChosenDifficulty) || !Package.FindDifficulty(ChosenDifficulty))
	{
		if (OutError) *OutError = TEXT("Freies-Spiel-Auswahl passt nicht zum Szenariovertrag");
		return false;
	}
	FMilFreePlaySessionContract Contract;
	Contract.bEnabled = true;
	Contract.Lifecycle = EMilFreePlayLifecycle::Running;
	Contract.SessionId = SessionId;
	Contract.ScenarioPackageId = Package.PackageId;
	Contract.ScenarioPackageRevision = Package.PackageRevision;
	Contract.ScenarioId = Scenario->Id;
	Contract.PlayerActorId = PlayerActorId;
	Contract.DifficultyId = ChosenDifficulty;
	Contract.RandomSeed = RandomSeed;
	Contract.StartedAt = Scenario->StartsAt;
	Contract.EndsAt = Scenario->EndsAt;
	TArray<FString> Errors;
	if (!Contract.ValidateBasic(Errors))
	{
		if (OutError) *OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	OutContract = MoveTemp(Contract);
	return true;
}

bool MilSim::WorldMap::StartFreePlaySession(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& Package,
	const FMilFreePlayNewGameSelection& Selection, FMilWorldMapSession& OutSession, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	TArray<FString> Errors;
	if (!Package.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
		return Fail(FString::Join(Errors, TEXT("; ")));
	const FMilFreePlayScenarioDefinition* Scenario = Package.FindScenario(Selection.ScenarioId);
	if (!Scenario) return Fail(TEXT("Ausgewaehltes Freies-Spiel-Szenario ist unbekannt"));

	const FName DifficultyId = Selection.DifficultyId.IsNone()
		? Scenario->DefaultDifficultyId : Selection.DifficultyId;
	const FName SessionId(*FString::Printf(TEXT("freeplay-session:%s:%s:%s:%d"),
		*Selection.ScenarioId.ToString(), *Selection.PlayerActorId.ToString(),
		*DifficultyId.ToString(), Selection.RandomSeed));
	FMilFreePlaySessionContract Contract;
	FString Error;
	if (!BuildFreePlaySessionContract(Package, Selection.ScenarioId, SessionId,
		Selection.PlayerActorId, DifficultyId, Selection.RandomSeed, Contract, &Error))
	{
		return Fail(Error);
	}

	FMilWorldMapSession Candidate;
	if (!Candidate.InitializeRegionalLogisticsSlice(Map, Forces, Politics, Logistics, &Error))
		return Fail(Error);
	Candidate.InitializePersonnelFromPackage(UnitValues);
	Candidate.InitializeEquipmentFromPackage(UnitValues);
	Candidate.InitializeReadinessFromPackage(UnitValues);
	Candidate.OperationsPackageId = Operations.PackageId;
	Candidate.OperationsPackageRevision = Operations.PackageRevision;
	if (Candidate.RebuildFrontSections(Map, Forces, Operations,
		TEXT("WK8-M2 reproduzierbarer Spielstart"), &Error) == INDEX_NONE)
	{
		return Fail(Error);
	}
	Candidate.CurrentTime = Scenario->StartsAt;
	Candidate.FreePlay = Contract;
	for (FName ActorId : Scenario->PlayableActorIds)
	{
		const EMilStrategicControlMode Mode = ActorId == Selection.PlayerActorId
			? EMilStrategicControlMode::Human : EMilStrategicControlMode::AI;
		if (!Candidate.SetActorControlMode(Forces, ActorId, Mode,
			TEXT("WK8-M2 Akteurswahl beim Spielstart"), &Error))
		{
			return Fail(Error);
		}
	}
	Errors.Reset();
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
		return Fail(FString::Join(Errors, TEXT("; ")));
	if (!EvaluateFreePlayVictoryConditions(Map, Forces, Logistics, UnitValues, Operations,
		Package, Candidate, &Error)) return Fail(Error);
	OutSession = MoveTemp(Candidate);
	return true;
}

bool MilSim::WorldMap::EvaluateFreePlayVictoryConditions(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	const FMilStrategicUnitValuesPackage& UnitValues, const FMilStrategicOperationsPackage& Operations,
	const FMilFreePlayScenarioPackage& Package, FMilWorldMapSession& Session, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (!Session.FreePlay.bEnabled) return Fail(TEXT("Session ist kein aktives Freies Spiel"));
	if (Session.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed) return true;
	if (Session.FreePlay.ScenarioPackageId != Package.PackageId
		|| Session.FreePlay.ScenarioPackageRevision != Package.PackageRevision)
		return Fail(TEXT("Session und Freies-Spiel-Paket besitzen unterschiedliche Bindungen"));
	const FMilFreePlayScenarioDefinition* Scenario = Package.FindScenario(Session.FreePlay.ScenarioId);
	if (!Scenario) return Fail(TEXT("Freies-Spiel-Szenario der Session fehlt"));
	if (!Session.FreePlay.VictoryConditionStates.IsEmpty()
		&& Session.FreePlay.VictoryConditionStates.ContainsByPredicate([&Session](const auto& State)
			{ return State.EvaluatedAt != Session.CurrentTime; }) == false) return true;

	FMilWorldMapSession Candidate = Session;
	Candidate.FreePlay.VictoryConditionStates.Reset(Scenario->VictoryConditions.Num());
	for (const FMilFreePlayVictoryConditionDefinition& Definition : Scenario->VictoryConditions)
	{
		double Value = 0.0;
		int32 Known = 0;
		FString Detail;
		switch (Definition.Type)
		{
		case EMilFreePlayVictoryConditionType::ControlRegions:
			for (FName RegionId : Definition.TargetIds)
			{
				const FMilWorldMapRegion* Region = Map.FindRegion(RegionId);
				const FMilControlArea* Area = Region ? Candidate.FindControlAt(Region->LabelPosition()) : nullptr;
				if (Area && ResolveControllerActor(Area->ControllerStateId, Forces, Operations, Candidate)
					== Definition.BeneficiaryActorId) Value += 1.0;
			}
			Known = Definition.TargetIds.Num();
			Value = Known > 0 ? Value / static_cast<double>(Known) : 0.0;
			Detail = FString::Printf(TEXT("%.0f %% der Zielregionen kontrolliert"), Value * 100.0);
			break;
		case EMilFreePlayVictoryConditionType::ControlInfrastructure:
			for (FName TargetId : Definition.TargetIds)
			{
				const bool bLink = HasTransportLink(Map, TargetId);
				const FMilInfrastructureStatus* Status = Candidate.FindInfrastructureStatus(TargetId, bLink);
				if (Status && ResolveControllerActor(Status->ControllerStateId, Forces, Operations, Candidate)
					== Definition.BeneficiaryActorId) Value += 1.0;
			}
			Known = Definition.TargetIds.Num();
			Value = Known > 0 ? Value / static_cast<double>(Known) : 0.0;
			Detail = FString::Printf(TEXT("%.0f %% der Zielinfrastruktur kontrolliert"), Value * 100.0);
			break;
		case EMilFreePlayVictoryConditionType::ReduceEnemyReadiness:
			Value = 1.0 - ActorReadiness(Candidate, Logistics, UnitValues,
				Definition.TargetActorId, Definition.TargetIds, Known);
			Detail = FString::Printf(TEXT("gegnerische Bereitschaft %.1f %% (%d bekannte Verbaende)"),
				(1.0 - Value) * 100.0, Known);
			break;
		case EMilFreePlayVictoryConditionType::PreserveOwnReadiness:
			Value = ActorReadiness(Candidate, Logistics, UnitValues,
				Definition.BeneficiaryActorId, Definition.TargetIds, Known);
			Detail = FString::Printf(TEXT("eigene Bereitschaft %.1f %% (%d bekannte Verbaende)"),
				Value * 100.0, Known);
			break;
		case EMilFreePlayVictoryConditionType::SurviveUntil:
			Value = FMath::Clamp((Candidate.CurrentTime - Scenario->StartsAt).GetTotalSeconds()
				/ FMath::Max(1.0, (Scenario->EndsAt - Scenario->StartsAt).GetTotalSeconds()), 0.0, 1.0);
			Known = 1;
			Detail = FString::Printf(TEXT("Szenariozeit zu %.1f %% abgelaufen"), Value * 100.0);
			break;
		}
		FMilFreePlayVictoryConditionState& State = Candidate.FreePlay.VictoryConditionStates.AddDefaulted_GetRef();
		State.ConditionId = Definition.Id;
		State.BeneficiaryActorId = Definition.BeneficiaryActorId;
		State.Progress = Definition.Threshold > 0.0
			? FMath::Clamp(Value / Definition.Threshold, 0.0, 1.0) : 1.0;
		State.bSatisfied = Known > 0 && Value + KINDA_SMALL_NUMBER >= Definition.Threshold;
		State.bRequired = Definition.bRequired;
		State.EvaluatedAt = Candidate.CurrentTime;
		State.Explanation = FString::Printf(TEXT("%s; Ziel %.1f %%: %s"), *Detail,
			Definition.Threshold * 100.0, State.bSatisfied ? TEXT("erfuellt") : TEXT("offen"));
	}
	++Candidate.FreePlay.EvaluationRevision;

	TArray<FName> Winners;
	for (FName ActorId : Scenario->PlayableActorIds)
	{
		int32 Required = 0;
		bool bAllRequired = true;
		for (const FMilFreePlayVictoryConditionState& State : Candidate.FreePlay.VictoryConditionStates)
		{
			if (State.BeneficiaryActorId != ActorId || !State.bRequired) continue;
			++Required;
			bAllRequired &= State.bSatisfied;
		}
		if (Required > 0 && bAllRequired) Winners.Add(ActorId);
	}
	const bool bTimedOut = Candidate.CurrentTime >= Scenario->EndsAt;
	if (Winners.IsEmpty() && bTimedOut)
	{
		double BestScore = -1.0;
		for (FName ActorId : Scenario->PlayableActorIds)
		{
			double Score = 0.0;
			int32 Count = 0;
			for (const FMilFreePlayVictoryConditionState& State : Candidate.FreePlay.VictoryConditionStates)
			{
				if (State.BeneficiaryActorId == ActorId) { Score += State.Progress; ++Count; }
			}
			Score = Count > 0 ? Score / static_cast<double>(Count) : 0.0;
			if (Score > BestScore + KINDA_SMALL_NUMBER) { BestScore = Score; Winners = {ActorId}; }
			else if (FMath::IsNearlyEqual(Score, BestScore)) Winners.Add(ActorId);
		}
	}
	if (!Winners.IsEmpty() || bTimedOut)
	{
		Winners.Sort([](FName A, FName B) { return A.ToString() < B.ToString(); });
		Candidate.FreePlay.Lifecycle = EMilFreePlayLifecycle::Completed;
		Candidate.FreePlay.WinnerActorIds = Winners;
		Candidate.FreePlay.CompletedAt = Candidate.CurrentTime;
		Candidate.FreePlay.PlayerOutcome = Winners.Num() != 1 ? EMilFreePlayOutcome::Draw
			: Winners[0] == Candidate.FreePlay.PlayerActorId
				? EMilFreePlayOutcome::Victory : EMilFreePlayOutcome::Defeat;
		Candidate.FreePlay.CompletionReason = bTimedOut
			? TEXT("Szenariozeit abgelaufen; hoechster erklaerbarer Zielfortschritt entscheidet")
			: TEXT("Alle erforderlichen Siegbedingungen eines Akteurs sind erfuellt");
	}
	TArray<FString> Errors;
	if (!Candidate.FreePlay.ValidateBasic(Errors)) return Fail(FString::Join(Errors, TEXT("; ")));
	Session = MoveTemp(Candidate);
	return true;
}

bool MilSim::WorldMap::AdvanceFreePlayStrategicStep(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& Package,
	double RequestedHours, FMilWorldMapSession& Session, FMilStrategicStepRecord& OutRecord, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (!Session.FreePlay.bEnabled || Session.FreePlay.Lifecycle != EMilFreePlayLifecycle::Running)
		return Fail(TEXT("Strategischer Schritt benoetigt ein laufendes Freies Spiel"));
	if (Session.bPaused) return Fail(TEXT("Strategischer Schritt ist waehrend Pause gesperrt"));
	if (!FMath::IsFinite(RequestedHours) || RequestedHours <= 0.0 || RequestedHours > 24.0)
		return Fail(TEXT("Strategischer Schritt muss zwischen 0 und 24 Stunden liegen"));
	const double RemainingHours = (Session.FreePlay.EndsAt - Session.CurrentTime).GetTotalHours();
	const double Hours = FMath::Min(RequestedHours, RemainingHours);
	if (Hours <= UE_DOUBLE_SMALL_NUMBER) return Fail(TEXT("Szenariozeitraum ist bereits abgelaufen"));

	FMilWorldMapSession Candidate = Session;
	FMilStrategicStepRecord Record;
	Record.Revision = Candidate.StrategicStepRevision + 1;
	Record.Id = FName(*FString::Printf(TEXT("strategic-step:%08d"), Record.Revision));
	Record.StartedAt = Candidate.CurrentTime;
	Record.Hours = Hours;
	Record.Seed = static_cast<int32>(FCrc::StrCrc32(*FString::Printf(TEXT("%d|%d"),
		Candidate.FreePlay.RandomSeed, Record.Revision)));
	auto AddPhase = [&Record](EMilStrategicStepPhase Phase, int32 Changes, const FString& Explanation)
	{
		FMilStrategicStepPhaseResult& Result = Record.Phases.AddDefaulted_GetRef();
		Result.Phase = Phase;
		Result.ChangeCount = FMath::Max(0, Changes);
		Result.Explanation = Explanation;
	};

	const int32 ResourceTransactionsBefore = Candidate.ResourceTransactions.Num();
	const int32 EventsBefore = Candidate.Events.Num() + Candidate.PoliticalEvents.Num()
		+ Candidate.LogisticsEvents.Num() + Candidate.FreePlay.EventApplications.Num();
	Candidate.AdvanceHours(Map, Logistics, Hours);
	FString DueEventError;
	ApplyDueFreePlayEvents(Map, Forces, Logistics, Package, Candidate, &DueEventError);
	if (!DueEventError.IsEmpty()) return Fail(DueEventError);
	AddPhase(EMilStrategicStepPhase::TimeAndMovement,
		Candidate.Events.Num() + Candidate.PoliticalEvents.Num() + Candidate.LogisticsEvents.Num()
			+ Candidate.FreePlay.EventApplications.Num() - EventsBefore,
		FString::Printf(TEXT("Zeit, Bewegung, Grundverbrauch und faellige Szenarioereignisse um %.2f Stunden fortgeschrieben"), Hours));

	const int32 PoliticsBefore = Candidate.PoliticalAIDecisions.Num();
	Candidate.RunPoliticalAI(Map, Forces, Politics, Record.Seed, 12);
	AddPhase(EMilStrategicStepPhase::Politics, Candidate.PoliticalAIDecisions.Num() - PoliticsBefore,
		TEXT("Faellige politische KI-Akteure stabil nach Akteurs-ID geplant"));

	const int32 LogisticsBefore = Candidate.LogisticsAIDecisions.Num() + Candidate.LogisticsEvents.Num();
	double RemainingLogisticsHours = Hours;
	while (RemainingLogisticsHours > UE_DOUBLE_SMALL_NUMBER)
	{
		const double SubstepHours = FMath::Min(1.0, RemainingLogisticsHours);
		Candidate.AdvanceLogisticsFacilities(Map, Forces, Logistics, SubstepHours);
		Candidate.AdvanceShipments(Map, Forces, Politics, Logistics, SubstepHours);
		RemainingLogisticsHours -= SubstepHours;
	}
	Candidate.RunLogisticsAI(Map, Forces, Politics, Logistics, Record.Seed, 12);
	CompactPeriodicResourceTransactions(Candidate, ResourceTransactionsBefore);
	AddPhase(EMilStrategicStepPhase::Logistics,
		Candidate.LogisticsAIDecisions.Num() + Candidate.LogisticsEvents.Num() - LogisticsBefore,
		TEXT("Produktion, Instandsetzung, Transporte und faellige Logistik-KI verarbeitet"));

	TArray<const FMilStrategicFormation*> SortedFormations;
	for (const FMilStrategicFormation& Formation : Candidate.Formations) SortedFormations.Add(&Formation);
	SortedFormations.Sort([](const auto& A, const auto& B) { return A.Id.ToString() < B.Id.ToString(); });
	int32 DerivedValues = 0;
	for (const FMilStrategicFormation* Formation : SortedFormations)
	{
		FMilStrategicReadinessResult Result;
		FString Error;
		if (!Candidate.DeriveReadiness(Logistics, UnitValues, Formation->Id, Result, &Error))
			return Fail(FString::Printf(TEXT("Einheitenwertephase fuer %s fehlgeschlagen: %s"),
				*Formation->Id.ToString(), *Error));
		++DerivedValues;
	}
	AddPhase(EMilStrategicStepPhase::UnitValues, DerivedValues,
		TEXT("Bereitschaft aller Verbaende stabil nach Formations-ID abgeleitet"));

	FString Error;
	const int32 FrontChanges = Candidate.RebuildFrontSections(Map, Forces, Operations,
		TEXT("WK8-M4 gemeinsamer strategischer Schritt"), &Error);
	if (FrontChanges == INDEX_NONE) return Fail(Error);
	const int32 StrategicAIBefore = Candidate.FreePlayStrategicAIDecisions.Num();
	RunFreePlayStrategicAI(Map, Forces, Logistics, UnitValues, Operations, Package,
		Record.Seed, 12, Candidate, &Error);
	if (!Error.IsEmpty()) return Fail(Error);
	AddPhase(EMilStrategicStepPhase::Fronts,
		FrontChanges + Candidate.FreePlayStrategicAIDecisions.Num() - StrategicAIBefore,
		TEXT("Strategische KI priorisiert eigene Ziele und Reserven; freie Frontabschnitte werden erneuert"));

	const int32 EngagementChanges = Candidate.RebuildEngagementCandidates(Forces, Operations,
		TEXT("WK8-M4 gemeinsamer strategischer Schritt"), &Error);
	if (EngagementChanges == INDEX_NONE) return Fail(Error);
	AddPhase(EMilStrategicStepPhase::Engagements, EngagementChanges,
		TEXT("Kontakt- und Gefechtskandidaten aus bestaetigtem Operationszustand erneuert"));

	const int32 EvaluationBefore = Candidate.FreePlay.EvaluationRevision;
	if (!EvaluateFreePlayVictoryConditions(Map, Forces, Logistics, UnitValues, Operations,
		Package, Candidate, &Error)) return Fail(Error);
	AddPhase(EMilStrategicStepPhase::Victory,
		Candidate.FreePlay.EvaluationRevision - EvaluationBefore,
		Candidate.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed
			? TEXT("Siegbedingungen ausgewertet und Szenario abgeschlossen")
			: TEXT("Siegbedingungen ausgewertet; Szenario bleibt aktiv"));

	Record.EndedAt = Candidate.CurrentTime;
	FString RecordError;
	if (!Record.Validate(&RecordError)) return Fail(RecordError);
	Candidate.StrategicStepRevision = Record.Revision;
	Candidate.StrategicStepHistory.Add(Record);
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
		return Fail(FString::Join(Errors, TEXT("; ")));
	Session = MoveTemp(Candidate);
	OutRecord = MoveTemp(Record);
	return true;
}

int32 MilSim::WorldMap::RunFreePlayStrategicAI(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	const FMilStrategicUnitValuesPackage& UnitValues, const FMilStrategicOperationsPackage& Operations,
	const FMilFreePlayScenarioPackage& Package, int32 Seed, int32 MaximumDecisions,
	FMilWorldMapSession& Session, FString* OutError)
{
	if (OutError) OutError->Reset();
	if (!Session.FreePlay.bEnabled || Session.FreePlay.Lifecycle != EMilFreePlayLifecycle::Running)
	{
		if (OutError) *OutError = TEXT("Strategische KI benoetigt ein laufendes Freies Spiel");
		return 0;
	}
	const FMilFreePlayScenarioDefinition* Scenario = Package.FindScenario(Session.FreePlay.ScenarioId);
	const FMilFreePlayDifficultyDefinition* Difficulty = Package.FindDifficulty(Session.FreePlay.DifficultyId);
	if (!Scenario || !Difficulty)
	{
		if (OutError) *OutError = TEXT("Strategische KI findet Szenario oder Schwierigkeit nicht");
		return 0;
	}
	FMilWorldMapSession Candidate = Session;
	TArray<FName> AIActors;
	for (FName ActorId : Scenario->PlayableActorIds)
	{
		const FMilStrategicActorState* State = Candidate.FindActorState(ActorId);
		if (State && State->ControlMode == EMilStrategicControlMode::AI) AIActors.Add(ActorId);
	}
	AIActors.Sort(FNameLexicalLess());
	int32 Executed = 0;
	int32 Planned = 0;
	for (FName ActorId : AIActors)
	{
		if (MaximumDecisions >= 0 && Planned >= MaximumDecisions) break;
		FMilFreePlayStrategicAIDecision Decision;
		Decision.Id = FName(*FString::Printf(TEXT("freeplay-strategic-ai:%08d"),
			Candidate.FreePlayStrategicAIDecisions.Num() + 1));
		Decision.ActorId = ActorId;
		Decision.Seed = Seed;
		Decision.PlannedAt = Candidate.CurrentTime;
		auto AddFactor = [&Decision](FName Id, double Value, bool bKnown, const FString& Explanation)
		{
			FMilFreePlayStrategicAIFactor& Factor = Decision.Factors.AddDefaulted_GetRef();
			Factor.Id = Id;
			Factor.Value = FMath::Clamp(Value, 0.0, 1.5);
			Factor.bKnown = bKnown;
			Factor.Explanation = Explanation;
		};

		double GoalProgress = 0.0;
		int32 GoalCount = 0;
		for (const FMilFreePlayVictoryConditionState& Goal : Candidate.FreePlay.VictoryConditionStates)
			if (Goal.BeneficiaryActorId == ActorId) { GoalProgress += Goal.Progress; ++GoalCount; }
		GoalProgress = GoalCount > 0 ? GoalProgress / GoalCount : 0.0;

		double Supply = 0.0;
		int32 SupplyCount = 0;
		double Readiness = 0.0;
		int32 ReadinessCount = 0;
		TArray<const FMilStrategicFormation*> Available;
		for (const FMilStrategicFormation& Formation : Candidate.Formations)
		{
			if (Formation.ActorId != ActorId) continue;
			if (const FMilStrategicFormationSupplyState* SupplyState = Candidate.FindFormationSupply(Formation.Id))
			{
				if (SupplyState->SupplyLevel != EMilStrategicSupplyLevel::Unknown)
				{
					Supply += SupplyState->LogisticalReadiness;
					++SupplyCount;
				}
			}
			FMilStrategicReadinessResult Result;
			if (Candidate.DeriveReadiness(Logistics, UnitValues, Formation.Id, Result) && Result.bValueKnown)
			{
				Readiness += Result.Value;
				++ReadinessCount;
			}
			const bool bAssigned = Candidate.FrontAssignments.ContainsByPredicate(
				[&Formation](const auto& Assignment) { return Assignment.bActive && Assignment.FormationId == Formation.Id; });
			if (!bAssigned && Formation.Condition.Availability == EMilStrategicAvailability::Active)
				Available.Add(&Formation);
		}
		Supply = SupplyCount > 0 ? Supply / SupplyCount : 0.0;
		Readiness = ReadinessCount > 0 ? Readiness / ReadinessCount : 0.0;
		Available.Sort([](const auto& A, const auto& B) { return A.Id.ToString() < B.Id.ToString(); });

		TArray<const FMilStrategicFrontSection*> Sections;
		for (const FMilStrategicFrontSection& Section : Candidate.FrontSections)
			if (Section.SideAActorId == ActorId || Section.SideBActorId == ActorId) Sections.Add(&Section);
		Sections.Sort([](const auto& A, const auto& B) { return A.Id.ToString() < B.Id.ToString(); });
		const FMilStrategicFrontSection* SelectedSection = nullptr;
		double FrontNeed = 0.0;
		for (const FMilStrategicFrontSection* Section : Sections)
		{
			double Committed = 0.0;
			for (const FMilStrategicFrontAssignment& Assignment : Candidate.FrontAssignments)
			{
				const FMilStrategicFormation* Formation = Candidate.FindFormation(Assignment.FormationId);
				if (Assignment.bActive && Assignment.SectionId == Section->Id
					&& Formation && Formation->ActorId == ActorId) Committed += Assignment.CommittedFraction;
			}
			const double Need = FMath::Clamp(1.0 - Committed, 0.0, 1.0);
			if (!SelectedSection || Need > FrontNeed + KINDA_SMALL_NUMBER)
			{
				SelectedSection = Section;
				FrontNeed = Need;
			}
		}
		const double ReserveAvailability = Candidate.Formations.IsEmpty() ? 0.0
			: FMath::Clamp(static_cast<double>(Available.Num()) / 4.0, 0.0, 1.0);
		AddFactor(TEXT("victory_goal_urgency"), 1.0 - GoalProgress, GoalCount > 0,
			TEXT("Nur eigener bestaetigter Siegzielfortschritt; keine gegnerischen Detailwerte"));
		AddFactor(TEXT("own_supply_risk"), 1.0 - Supply, SupplyCount > 0,
			TEXT("Mittlere bekannte Versorgung eigener Verbaende"));
		AddFactor(TEXT("own_readiness_risk"), 1.0 - Readiness, ReadinessCount > 0,
			TEXT("Mittlere abgeleitete Bereitschaft eigener Verbaende"));
		AddFactor(TEXT("front_need"), FrontNeed, SelectedSection != nullptr,
			TEXT("Ungedeckter eigener Anteil des stabil gewaehlten Frontabschnitts"));
		AddFactor(TEXT("reserve_availability"), ReserveAvailability, true,
			TEXT("Verfuegbare, noch nicht zugewiesene eigene aktive Verbaende"));
		Decision.Score = FMath::Clamp(((1.0 - GoalProgress) * 0.25 + (1.0 - Supply) * 0.20
			+ (1.0 - Readiness) * 0.20 + FrontNeed * 0.25 + ReserveAvailability * 0.10)
			* Difficulty->AIPlanningMultiplier, 0.0, 1.0);

		if (!SelectedSection)
		{
			Decision.Type = EMilFreePlayStrategicAIDecisionType::NoFront;
			Decision.Explanation = TEXT("Kein eigener Frontabschnitt verfuegbar; keine Operation erzeugt");
		}
		else if ((SupplyCount > 0 && Supply < 0.25) || (ReadinessCount > 0 && Readiness < 0.25))
		{
			Decision.Type = EMilFreePlayStrategicAIDecisionType::DeferForSupply;
			Decision.SectionId = SelectedSection->Id;
			Decision.Explanation = TEXT("Frontverstaerkung wegen eigener Versorgung oder Bereitschaft zurueckgestellt");
		}
		else if (Available.IsEmpty())
		{
			Decision.Type = EMilFreePlayStrategicAIDecisionType::PreserveReserve;
			Decision.SectionId = SelectedSection->Id;
			Decision.Explanation = TEXT("Keine ungebundene aktive eigene Reserve fuer neue Zuweisung");
		}
		else
		{
			Decision.Type = EMilFreePlayStrategicAIDecisionType::ReinforceFront;
			Decision.SectionId = SelectedSection->Id;
			Decision.FormationId = Available[0]->Id;
			Decision.Explanation = TEXT("Hoechster eigener Frontbedarf wird mit stabil gewaehlter Reserve verstaerkt");
			FMilWorldMapSession Working = Candidate;
			const double Fraction = FMath::Clamp(0.35 + (Difficulty->AIPlanningMultiplier - 1.0) * 0.1, 0.25, 0.6);
			const FName AssignmentId(*FString::Printf(TEXT("front-assignment:ai:%s:%s"),
				*Decision.Id.ToString(), *Decision.FormationId.ToString()));
			FString Error;
			bool bApplied = Working.SetFrontAssignment(Forces, Operations, ActorId,
				EMilStrategicControlMode::AI, AssignmentId, Decision.SectionId, Decision.FormationId,
				EMilStrategicFrontAssignmentRole::Supporting, Fraction, Working.CurrentTime,
				Working.CurrentTime + FTimespan::FromDays(7.0), 0,
				TEXT("WK8-M5 strategische KI: priorisierte Frontverstaerkung"), &Error);
			if (bApplied)
			{
				FMilStrategicOperationOrder Order;
				Order.Id = FName(*FString::Printf(TEXT("operation-order:ai:%s:%s:hold"),
					*Decision.Id.ToString(), *Decision.FormationId.ToString()));
				Order.DefinitionId = TEXT("operation-order-type:hold-front");
				Order.RequestingActorId = ActorId;
				Order.SectionId = Decision.SectionId;
				Order.FormationIds = {Decision.FormationId};
				Order.AssemblyNodeId = Available[0]->CurrentNodeId;
				Order.EarliestStart = Working.CurrentTime;
				Order.ExpectedEnd = Working.CurrentTime + FTimespan::FromDays(7.0);
				Order.MainEffort = Fraction;
				Order.RulesOfEngagementId = TEXT("roe:default-defensive");
				Order.AbortConditions.MinimumReadiness = 0.25;
				Order.AbortConditions.MinimumSupply = 0.20;
				Order.AbortConditions.LatestEnd = Order.ExpectedEnd;
				Order.Status = EMilStrategicOperationOrderStatus::Issued;
				bApplied = Working.SetOperationOrder(Map, Forces, Operations, ActorId,
					EMilStrategicControlMode::AI, Order, 0,
					TEXT("WK8-M5 strategische KI: Front halten"), &Error);
			}
			Decision.bExecuted = bApplied;
			if (bApplied) { Candidate = MoveTemp(Working); ++Executed; }
			else Decision.FailureReason = Error;
		}
		FString DecisionError;
		if (!Decision.Validate(&DecisionError))
		{
			if (OutError) *OutError = DecisionError;
			return 0;
		}
		Candidate.FreePlayStrategicAIDecisions.Add(MoveTemp(Decision));
		++Planned;
	}
	Session = MoveTemp(Candidate);
	return Executed;
}

int32 MilSim::WorldMap::ApplyDueFreePlayEvents(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	const FMilFreePlayScenarioPackage& Package, FMilWorldMapSession& Session, FString* OutError)
{
	if (OutError) OutError->Reset();
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return INDEX_NONE;
	};
	if (!Session.FreePlay.bEnabled || Session.FreePlay.Lifecycle != EMilFreePlayLifecycle::Running)
		return Fail(TEXT("Szenarioereignisse benoetigen ein laufendes Freies Spiel"));
	const FMilFreePlayScenarioDefinition* Scenario = Package.FindScenario(Session.FreePlay.ScenarioId);
	if (!Scenario) return Fail(TEXT("Szenarioereignisse finden den aktiven Szenariovertrag nicht"));

	TArray<const FMilFreePlayEventDefinition*> DueEvents;
	for (const FMilFreePlayEventDefinition& Event : Scenario->Events)
	{
		const bool bApplied = Session.FreePlay.EventApplications.ContainsByPredicate(
			[&Event](const auto& Application) { return Application.EventId == Event.Id; });
		if (!bApplied && Event.TriggerAt <= Session.CurrentTime) DueEvents.Add(&Event);
	}
	DueEvents.Sort([](const auto& A, const auto& B)
	{
		return A.TriggerAt == B.TriggerAt ? A.Id.ToString() < B.Id.ToString() : A.TriggerAt < B.TriggerAt;
	});

	FMilWorldMapSession Candidate = Session;
	for (const FMilFreePlayEventDefinition* Event : DueEvents)
	{
		const FMilStrategicActorState* ActorState = Candidate.FindActorState(Event->ActorId);
		if (!ActorState) return Fail(FString::Printf(TEXT("Ereignis %s findet seinen Akteur nicht"), *Event->Id.ToString()));
		FName RelatedObjectId;
		FString Explanation;
		if (Event->Type == EMilFreePlayEventType::Mobilization
			|| Event->Type == EMilFreePlayEventType::Reinforcement)
		{
			FMilStrategicFormation* Formation = Candidate.FindFormation(Event->FormationId);
			if (!Formation || Formation->ActorId != Event->ActorId)
				return Fail(FString::Printf(TEXT("Ereignis %s findet seinen Verband nicht"), *Event->Id.ToString()));
			if (Event->Type == EMilFreePlayEventType::Mobilization)
			{
				if (Formation->Condition.Availability != EMilStrategicAvailability::Reserve)
					return Fail(FString::Printf(TEXT("Ereignis %s erwartet einen Reserveverband"), *Event->Id.ToString()));
				Formation->Condition.Availability = EMilStrategicAvailability::Mobilizing;
				Explanation = TEXT("Reserveverband hat die Mobilisierung begonnen");
			}
			else
			{
				if (Formation->Condition.Availability != EMilStrategicAvailability::Mobilizing
					&& Formation->Condition.Availability != EMilStrategicAvailability::Reserve)
					return Fail(FString::Printf(TEXT("Ereignis %s erwartet Reserve oder Mobilisierung"), *Event->Id.ToString()));
				Formation->Condition.Availability = EMilStrategicAvailability::Active;
				Explanation = TEXT("Verstaerkungsverband ist aktiv verfuegbar");
			}
			Formation->Condition.EarliestAvailability = Candidate.CurrentTime;
			++Formation->Condition.Revision;
			Formation->Condition.ChangedAt = Candidate.CurrentTime;
			Formation->Condition.ChangeReason = Event->Description;
			FMilStrategicEvent& StrategicEvent = Candidate.Events.AddDefaulted_GetRef();
			StrategicEvent.Time = Candidate.CurrentTime;
			StrategicEvent.FormationId = Formation->Id;
			StrategicEvent.EventType = Event->Type == EMilFreePlayEventType::Mobilization
				? TEXT("FreePlayMobilization") : TEXT("FreePlayReinforcement");
			StrategicEvent.Message = Event->Description;
			RelatedObjectId = Formation->Id;
		}
		else
		{
			const FName OrderId(*FString::Printf(TEXT("production-order:freeplay:%s"), *Event->Id.ToString()));
			FString Error;
			if (!Candidate.CreateProductionOrder(Map, Forces, Logistics, Event->ActorId,
				ActorState->ControlMode, OrderId, Event->SiteId, Event->RecipeId,
				Event->RequestedBatches, Event->Description, &Error))
			{
				return Fail(FString::Printf(TEXT("Ereignis %s konnte Produktion nicht anlegen: %s"),
					*Event->Id.ToString(), *Error));
			}
			RelatedObjectId = OrderId;
			Explanation = TEXT("Einmaliger Produktionsauftrag wurde autorisiert angelegt");
		}
		FMilFreePlayEventApplication& Application = Candidate.FreePlay.EventApplications.AddDefaulted_GetRef();
		Application.EventId = Event->Id;
		Application.Type = Event->Type;
		Application.ActorId = Event->ActorId;
		Application.RelatedObjectId = RelatedObjectId;
		Application.AppliedAt = Candidate.CurrentTime;
		Application.Explanation = Explanation;
	}
	Session = MoveTemp(Candidate);
	return DueEvents.Num();
}
