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
				&& Condition.Threshold >= 0.0 && Condition.Threshold <= 1.0
				&& !Condition.Description.TrimStartAndEnd().IsEmpty();
			if (!Condition.TargetActorId.IsNone()) bConditionValid &= Forces.FindActor(Condition.TargetActorId) != nullptr;
			if (Condition.Type != EMilFreePlayVictoryConditionType::SurviveUntil)
				bConditionValid &= !Condition.TargetIds.IsEmpty();
			for (FName TargetId : Condition.TargetIds)
			{
				if (Condition.Type == EMilFreePlayVictoryConditionType::ControlRegions)
					bConditionValid &= Map.FindRegion(TargetId) != nullptr;
				else if (Condition.Type == EMilFreePlayVictoryConditionType::ControlInfrastructure)
					bConditionValid &= Map.FindNode(TargetId) != nullptr || HasTransportLink(Map, TargetId);
			}
			if (!bConditionValid)
				OutErrors.Add(FString::Printf(TEXT("Ungueltige Siegbedingung %s in Szenario %s"),
					*Condition.Id.ToString(), *Scenario.Id.ToString()));
			ConditionIds.Add(Condition.Id);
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
	if (!bEnabled)
	{
		if (Lifecycle != EMilFreePlayLifecycle::LegacySandbox || !SessionId.IsNone()
			|| !ScenarioPackageId.IsNone() || !ScenarioPackageRevision.IsEmpty() || !ScenarioId.IsNone()
			|| !PlayerActorId.IsNone() || !DifficultyId.IsNone() || RandomSeed != 0
			|| StartedAt.GetTicks() > 0 || EndsAt.GetTicks() > 0)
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
	OutSession = MoveTemp(Candidate);
	return true;
}
