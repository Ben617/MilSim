#include "MilStrategicCampaign.h"

#include "JsonObjectConverter.h"
#include "MilStrategicFreePlay.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicSimulation.h"
#include "MilStrategicUnitValues.h"
#include "Misc/FileHelper.h"
#include "Misc/SecureHash.h"

const FMilCampaignDefinition* FMilCampaignPackage::FindCampaign(FName Id) const
{
	return Campaigns.FindByPredicate([Id](const auto& Campaign) { return Campaign.Id == Id; });
}

const FMilCampaignChapterDefinition* FMilCampaignDefinition::FindChapter(FName ChapterId) const
{
	return Chapters.FindByPredicate([ChapterId](const auto& Chapter) { return Chapter.Id == ChapterId; });
}

bool FMilCampaignPackage::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& FreePlay,
	TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion || PackageId.IsNone() || PackageRevision.IsEmpty())
		OutErrors.Add(TEXT("Kampagnenpaket besitzt ungueltigen Kopf oder Formatversion"));
	if (MapPackageId != Map.PackageId || MapPackageRevision != Map.PackageRevision)
		OutErrors.Add(TEXT("Kampagnenpaket verweist auf ein anderes Weltkartenpaket"));
	if (ForcePackageId != Forces.PackageId || ForcePackageRevision != Forces.PackageRevision)
		OutErrors.Add(TEXT("Kampagnenpaket verweist auf ein anderes Streitkraeftepaket"));
	if (PoliticsPackageId != Politics.PackageId || PoliticsPackageRevision != Politics.PackageRevision)
		OutErrors.Add(TEXT("Kampagnenpaket verweist auf ein anderes Politikpaket"));
	if (LogisticsPackageId != Logistics.PackageId || LogisticsPackageRevision != Logistics.PackageRevision)
		OutErrors.Add(TEXT("Kampagnenpaket verweist auf ein anderes Logistikpaket"));
	if (UnitValuesPackageId != UnitValues.PackageId || UnitValuesPackageRevision != UnitValues.PackageRevision)
		OutErrors.Add(TEXT("Kampagnenpaket verweist auf ein anderes Einheitenwertepaket"));
	if (OperationsPackageId != Operations.PackageId || OperationsPackageRevision != Operations.PackageRevision)
		OutErrors.Add(TEXT("Kampagnenpaket verweist auf ein anderes Operationspaket"));
	if (FreePlayPackageId != FreePlay.PackageId || FreePlayPackageRevision != FreePlay.PackageRevision)
		OutErrors.Add(TEXT("Kampagnenpaket verweist auf ein anderes Freies-Spiel-Paket"));

	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (Source.Id.IsNone() || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty()
			|| Source.License.IsEmpty() || Source.SourceUrl.IsEmpty() || Source.DataDate.IsEmpty()
			|| Source.Sha256.Len() != 64)
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Kampagnenquelle: %s"), *Source.Id.ToString()));
		SourceIds.Add(Source.Id);
	}
	TSet<FName> CampaignIds;
	TSet<FName> PrologueIds;
	TSet<FName> InitialChapterIds;
	TSet<FName> AllChapterIds;
	TSet<FName> AllObjectiveIds;
	TSet<FName> AllConditionIds;
	for (const FMilCampaignDefinition& Campaign : Campaigns)
	{
		const FMilFreePlayScenarioDefinition* Scenario = FreePlay.FindScenario(Campaign.InitialScenarioId);
		bool bValid = !Campaign.Id.IsNone() && !CampaignIds.Contains(Campaign.Id)
			&& !Campaign.DisplayName.TrimStartAndEnd().IsEmpty()
			&& !Campaign.Description.TrimStartAndEnd().IsEmpty() && Scenario
			&& !Campaign.InitialChapterId.IsNone() && !InitialChapterIds.Contains(Campaign.InitialChapterId)
			&& !Campaign.Prologue.Id.IsNone() && !PrologueIds.Contains(Campaign.Prologue.Id)
			&& !Campaign.Prologue.Title.TrimStartAndEnd().IsEmpty()
			&& !Campaign.Prologue.Summary.TrimStartAndEnd().IsEmpty()
			&& !Campaign.Prologue.BriefingLines.IsEmpty()
			&& SourceIds.Contains(Campaign.Prologue.SourceId)
			&& Campaign.StartsAt.GetTicks() > 0 && Campaign.EndsAt > Campaign.StartsAt
			&& Campaign.StartsAt == Scenario->StartsAt && Campaign.EndsAt == Scenario->EndsAt
			&& !Campaign.PlayableActorIds.IsEmpty()
			&& Campaign.PlayableActorIds.Contains(Campaign.DefaultPlayerActorId)
			&& !Campaign.DifficultyIds.IsEmpty()
			&& Campaign.DifficultyIds.Contains(Campaign.DefaultDifficultyId)
			&& SourceIds.Contains(Campaign.SourceId);
		TSet<FName> ActorIds;
		for (FName ActorId : Campaign.PlayableActorIds)
		{
			bValid &= Forces.FindActor(ActorId) && !ActorIds.Contains(ActorId)
				&& Scenario && Scenario->PlayableActorIds.Contains(ActorId);
			ActorIds.Add(ActorId);
		}
		TSet<FName> DifficultyIds;
		for (FName DifficultyId : Campaign.DifficultyIds)
		{
			bValid &= FreePlay.FindDifficulty(DifficultyId) && !DifficultyIds.Contains(DifficultyId)
				&& Scenario && Scenario->DifficultyIds.Contains(DifficultyId);
			DifficultyIds.Add(DifficultyId);
		}
		for (const FString& BriefingLine : Campaign.Prologue.BriefingLines)
			bValid &= !BriefingLine.TrimStartAndEnd().IsEmpty();

		TSet<FName> CampaignChapterIds;
		for (const FMilCampaignChapterDefinition& Chapter : Campaign.Chapters)
		{
			bValid &= !Chapter.Id.IsNone() && !CampaignChapterIds.Contains(Chapter.Id)
				&& !AllChapterIds.Contains(Chapter.Id);
			CampaignChapterIds.Add(Chapter.Id);
			AllChapterIds.Add(Chapter.Id);
		}
		bValid &= !Campaign.Chapters.IsEmpty() && CampaignChapterIds.Contains(Campaign.InitialChapterId);
		const FMilCampaignChapterDefinition* InitialChapter = Campaign.FindChapter(Campaign.InitialChapterId);
		bValid &= InitialChapter && InitialChapter->Phase == EMilCampaignChapterPhase::Prologue
			&& InitialChapter->StartsAt == Campaign.StartsAt;
		for (const FMilCampaignChapterDefinition& Chapter : Campaign.Chapters)
		{
			bValid &= !Chapter.DisplayName.TrimStartAndEnd().IsEmpty()
				&& !Chapter.Description.TrimStartAndEnd().IsEmpty()
				&& Chapter.StartsAt >= Campaign.StartsAt && Chapter.EndsAt <= Campaign.EndsAt
				&& Chapter.EndsAt > Chapter.StartsAt && !Chapter.Objectives.IsEmpty()
				&& !Chapter.EntryConditions.IsEmpty() && !Chapter.CompletionConditions.IsEmpty()
				&& SourceIds.Contains(Chapter.SourceId)
				&& (Chapter.bTerminal ? Chapter.AllowedNextChapterIds.IsEmpty()
					: !Chapter.AllowedNextChapterIds.IsEmpty());
			TSet<FName> NextIds;
			for (FName NextId : Chapter.AllowedNextChapterIds)
			{
				bValid &= NextId != Chapter.Id && CampaignChapterIds.Contains(NextId)
					&& !NextIds.Contains(NextId);
				NextIds.Add(NextId);
			}
			for (const FMilCampaignObjectiveDefinition& Objective : Chapter.Objectives)
			{
				bValid &= !Objective.Id.IsNone() && !AllObjectiveIds.Contains(Objective.Id)
					&& !Objective.DisplayName.TrimStartAndEnd().IsEmpty()
					&& !Objective.Description.TrimStartAndEnd().IsEmpty();
				AllObjectiveIds.Add(Objective.Id);
			}
			auto ValidateCondition = [&bValid, &AllConditionIds](const FMilCampaignConditionDefinition& Condition)
			{
				bValid &= !Condition.Id.IsNone() && !AllConditionIds.Contains(Condition.Id)
					&& !Condition.Description.TrimStartAndEnd().IsEmpty();
				if (Condition.Type == EMilCampaignConditionType::AtOrAfterTime)
					bValid &= Condition.ThresholdTime.GetTicks() > 0;
				if (Condition.Type == EMilCampaignConditionType::StrategicStepRevisionAtLeast)
					bValid &= Condition.ThresholdRevision > 0;
				AllConditionIds.Add(Condition.Id);
			};
			for (const FMilCampaignConditionDefinition& Condition : Chapter.EntryConditions)
				ValidateCondition(Condition);
			for (const FMilCampaignConditionDefinition& Condition : Chapter.CompletionConditions)
				ValidateCondition(Condition);
		}
		if (!bValid)
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Kampagnendefinition: %s"), *Campaign.Id.ToString()));
		CampaignIds.Add(Campaign.Id);
		PrologueIds.Add(Campaign.Prologue.Id);
		InitialChapterIds.Add(Campaign.InitialChapterId);
	}
	if (Sources.IsEmpty() || Campaigns.IsEmpty())
		OutErrors.Add(TEXT("Kampagnenpaket benoetigt Quellen und mindestens eine Kampagne"));
	return OutErrors.IsEmpty();
}

bool FMilCampaignPackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson))
	{
		if (OutError) *OutError = TEXT("Kampagnenpaket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilCampaignPackage::FromJsonString(const FString& Json, FMilCampaignPackage& OutPackage,
	FString* OutError)
{
	FMilCampaignPackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0)
		|| Candidate.FormatVersion != LatestFormatVersion)
	{
		if (OutError) *OutError = TEXT("Kampagnenpaket ist kein gueltiges Format-1-JSON");
		return false;
	}
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilCampaignPackage::LoadJsonFile(const FString& Filename, FMilCampaignPackage& OutPackage,
	FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Kampagnenpaket konnte nicht gelesen werden: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, OutPackage, OutError);
}

bool FMilCampaignSessionContract::ValidateBasic(TArray<FString>& OutErrors) const
{
	if (!bEnabled)
	{
		if (Lifecycle != EMilCampaignLifecycle::Inactive || !SessionId.IsNone()
			|| !CampaignPackageId.IsNone() || !CampaignPackageRevision.IsEmpty() || !CampaignId.IsNone()
			|| !PlayerActorId.IsNone() || !DifficultyId.IsNone() || RandomSeed != 0
			|| StartsAt.GetTicks() > 0 || EndsAt.GetTicks() > 0 || !PrologueId.IsNone()
			|| StartedAt.GetTicks() > 0 || !ActiveChapterId.IsNone()
			|| ChapterRevision != 0 || !ChapterTransitions.IsEmpty())
			OutErrors.Add(TEXT("Deaktivierter Kampagnenvertrag enthaelt aktive Daten"));
		return OutErrors.IsEmpty();
	}
	if (Lifecycle == EMilCampaignLifecycle::Inactive || SessionId.IsNone() || CampaignPackageId.IsNone()
		|| CampaignPackageRevision.IsEmpty() || CampaignId.IsNone() || PlayerActorId.IsNone()
		|| DifficultyId.IsNone() || StartsAt.GetTicks() <= 0 || EndsAt <= StartsAt || ChapterRevision < 0)
		OutErrors.Add(TEXT("Aktiver Kampagnenvertrag ist unvollstaendig"));
	if (Lifecycle == EMilCampaignLifecycle::Configured
		&& (!PrologueId.IsNone() || StartedAt.GetTicks() > 0 || !ActiveChapterId.IsNone()
			|| ChapterRevision != 0 || !ChapterTransitions.IsEmpty()))
		OutErrors.Add(TEXT("Konfigurierte Kampagne besitzt bereits Kapitelfortschritt"));
	if ((Lifecycle == EMilCampaignLifecycle::Running || Lifecycle == EMilCampaignLifecycle::Completed)
		&& (PrologueId.IsNone() || StartedAt != StartsAt || ActiveChapterId.IsNone()
			|| ChapterRevision < 1 || ChapterRevision != ChapterTransitions.Num()))
		OutErrors.Add(TEXT("Gestartete Kampagne besitzt keinen vollstaendigen Prolog- und Kapitelbeleg"));
	FName PreviousChapterId;
	FDateTime PreviousOccurredAt;
	TSet<FName> EnteredChapterIds;
	for (int32 Index = 0; Index < ChapterTransitions.Num(); ++Index)
	{
		const FMilCampaignChapterTransition& Transition = ChapterTransitions[Index];
		const bool bInitial = Index == 0;
		if (Transition.Revision != Index + 1 || Transition.ToChapterId.IsNone()
			|| Transition.OccurredAt.GetTicks() <= 0 || Transition.Reason.TrimStartAndEnd().IsEmpty()
			|| (Transition.bWorldStatePreserved ? Transition.WorldStateFingerprint.Len() != 40
				: !Transition.WorldStateFingerprint.IsEmpty())
			|| EnteredChapterIds.Contains(Transition.ToChapterId)
			|| (bInitial ? !Transition.FromChapterId.IsNone() : Transition.FromChapterId != PreviousChapterId)
			|| (!bInitial && Transition.OccurredAt < PreviousOccurredAt))
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Kampagnen-Kapiteluebergang %d"), Index + 1));
		EnteredChapterIds.Add(Transition.ToChapterId);
		PreviousChapterId = Transition.ToChapterId;
		PreviousOccurredAt = Transition.OccurredAt;
	}
	if (!ChapterTransitions.IsEmpty() && ActiveChapterId != ChapterTransitions.Last().ToChapterId)
		OutErrors.Add(TEXT("Aktives Kampagnenkapitel stimmt nicht mit der Uebergangshistorie ueberein"));
	return OutErrors.IsEmpty();
}

bool MilSim::WorldMap::BuildCampaignSessionContract(const FMilCampaignPackage& Package,
	FName CampaignId, FName SessionId, FName PlayerActorId, FName DifficultyId, int32 RandomSeed,
	FMilCampaignSessionContract& OutContract, FString* OutError)
{
	const FMilCampaignDefinition* Campaign = Package.FindCampaign(CampaignId);
	const FName ChosenDifficulty = DifficultyId.IsNone() && Campaign
		? Campaign->DefaultDifficultyId : DifficultyId;
	if (!Campaign || SessionId.IsNone() || !Campaign->PlayableActorIds.Contains(PlayerActorId)
		|| !Campaign->DifficultyIds.Contains(ChosenDifficulty))
	{
		if (OutError) *OutError = TEXT("Kampagnenauswahl passt nicht zum Paketvertrag");
		return false;
	}
	FMilCampaignSessionContract Contract;
	Contract.bEnabled = true;
	Contract.Lifecycle = EMilCampaignLifecycle::Configured;
	Contract.SessionId = SessionId;
	Contract.CampaignPackageId = Package.PackageId;
	Contract.CampaignPackageRevision = Package.PackageRevision;
	Contract.CampaignId = Campaign->Id;
	Contract.PlayerActorId = PlayerActorId;
	Contract.DifficultyId = ChosenDifficulty;
	Contract.RandomSeed = RandomSeed;
	Contract.StartsAt = Campaign->StartsAt;
	Contract.EndsAt = Campaign->EndsAt;
	TArray<FString> Errors;
	if (!Contract.ValidateBasic(Errors))
	{
		if (OutError) *OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	OutContract = MoveTemp(Contract);
	return true;
}

bool MilSim::WorldMap::BuildCampaignPrologueView(const FMilCampaignPackage& Package,
	const FMilStrategicForcePackage& Forces, const FMilFreePlayScenarioPackage& FreePlay,
	const FMilCampaignSessionContract& Contract, FMilCampaignPrologueView& OutPrologue,
	FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (!Contract.bEnabled || Contract.Lifecycle != EMilCampaignLifecycle::Running
		|| Contract.CampaignPackageId != Package.PackageId
		|| Contract.CampaignPackageRevision != Package.PackageRevision)
		return Fail(TEXT("Kampagnenvertrag ist nicht laufend oder passt nicht zum Paket"));
	const FMilCampaignDefinition* Campaign = Package.FindCampaign(Contract.CampaignId);
	const FMilStrategicActorDefinition* Actor = Forces.FindActor(Contract.PlayerActorId);
	const FMilFreePlayDifficultyDefinition* Difficulty = FreePlay.FindDifficulty(Contract.DifficultyId);
	const FMilFreePlayScenarioDefinition* Scenario = Campaign
		? FreePlay.FindScenario(Campaign->InitialScenarioId) : nullptr;
	if (!Campaign || !Actor || !Difficulty || !Scenario
		|| Contract.PrologueId != Campaign->Prologue.Id)
		return Fail(TEXT("Prologreferenzen koennen nicht aus den gebundenen Paketen aufgeloest werden"));

	FMilCampaignPrologueView Prologue;
	Prologue.CampaignId = Campaign->Id;
	Prologue.PrologueId = Campaign->Prologue.Id;
	Prologue.Title = Campaign->Prologue.Title;
	Prologue.Summary = Campaign->Prologue.Summary;
	Prologue.BriefingLines = Campaign->Prologue.BriefingLines;
	Prologue.SelectionFacts = {
		FString::Printf(TEXT("Kampagne: %s"), *Campaign->DisplayName),
		FString::Printf(TEXT("Spielerakteur: %s"), *Actor->DisplayName),
		FString::Printf(TEXT("Schwierigkeit: %s"), *Difficulty->DisplayName),
		FString::Printf(TEXT("Ausgangsszenario: %s"), *Scenario->DisplayName),
		FString::Printf(TEXT("Zeitraum: %s bis %s"),
			*Campaign->StartsAt.ToIso8601(), *Campaign->EndsAt.ToIso8601())
	};
	OutPrologue = MoveTemp(Prologue);
	return true;
}

bool MilSim::WorldMap::StartCampaignSession(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& FreePlay,
	const FMilCampaignPackage& Campaigns, const FMilCampaignNewGameSelection& Selection,
	FMilWorldMapSession& OutSession, FMilCampaignPrologueView& OutPrologue, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	TArray<FString> Errors;
	if (!Campaigns.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, FreePlay, Errors))
		return Fail(FString::Join(Errors, TEXT("; ")));
	const FMilCampaignDefinition* Campaign = Campaigns.FindCampaign(Selection.CampaignId);
	if (!Campaign) return Fail(TEXT("Ausgewaehlte Kampagne ist unbekannt"));
	const FName DifficultyId = Selection.DifficultyId.IsNone()
		? Campaign->DefaultDifficultyId : Selection.DifficultyId;
	const FName SessionId(*FString::Printf(TEXT("campaign-session:%s:%s:%s:%d"),
		*Campaign->Id.ToString(), *Selection.PlayerActorId.ToString(),
		*DifficultyId.ToString(), Selection.RandomSeed));
	FMilCampaignSessionContract Contract;
	FString Error;
	if (!BuildCampaignSessionContract(Campaigns, Campaign->Id, SessionId,
		Selection.PlayerActorId, DifficultyId, Selection.RandomSeed, Contract, &Error))
		return Fail(Error);

	FMilFreePlayNewGameSelection FreePlaySelection;
	FreePlaySelection.ScenarioId = Campaign->InitialScenarioId;
	FreePlaySelection.PlayerActorId = Selection.PlayerActorId;
	FreePlaySelection.DifficultyId = DifficultyId;
	FreePlaySelection.RandomSeed = Selection.RandomSeed;
	FMilWorldMapSession Candidate;
	if (!StartFreePlaySession(Map, Forces, Politics, Logistics, UnitValues, Operations,
		FreePlay, FreePlaySelection, Candidate, &Error))
		return Fail(Error);

	Contract.Lifecycle = EMilCampaignLifecycle::Running;
	Contract.PrologueId = Campaign->Prologue.Id;
	Contract.StartedAt = Campaign->StartsAt;
	Contract.ActiveChapterId = Campaign->InitialChapterId;
	Contract.ChapterRevision = 1;
	FMilCampaignChapterTransition InitialEntry;
	InitialEntry.Revision = 1;
	InitialEntry.ToChapterId = Campaign->InitialChapterId;
	InitialEntry.OccurredAt = Campaign->StartsAt;
	InitialEntry.Reason = TEXT("Kampagnenstart: initiales Kapitel betreten");
	Contract.ChapterTransitions.Add(MoveTemp(InitialEntry));
	Candidate.Campaign = Contract;
	Errors.Reset();
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
		return Fail(FString::Join(Errors, TEXT("; ")));
	FMilCampaignPrologueView Prologue;
	if (!BuildCampaignPrologueView(Campaigns, Forces, FreePlay, Contract, Prologue, &Error))
		return Fail(Error);

	OutSession = MoveTemp(Candidate);
	OutPrologue = MoveTemp(Prologue);
	return true;
}

bool MilSim::WorldMap::EvaluateCampaignCondition(const FMilCampaignConditionDefinition& Condition,
	const FMilWorldMapSession& Session, bool& OutSatisfied, FString& OutExplanation)
{
	if (Condition.Id.IsNone() || Condition.Description.TrimStartAndEnd().IsEmpty())
	{
		OutExplanation = TEXT("Kapitelbedingung ist unvollstaendig");
		return false;
	}
	switch (Condition.Type)
	{
	case EMilCampaignConditionType::Always:
		OutSatisfied = true;
		OutExplanation = Condition.Description + TEXT(": erfuellt");
		return true;
	case EMilCampaignConditionType::AtOrAfterTime:
		if (Condition.ThresholdTime.GetTicks() <= 0)
		{
			OutExplanation = TEXT("Zeitbedingung besitzt keinen gueltigen Schwellwert");
			return false;
		}
		OutSatisfied = Session.GetCurrentTime() >= Condition.ThresholdTime;
		OutExplanation = FString::Printf(TEXT("%s: %s (aktuell %s, ab %s)"),
			*Condition.Description, OutSatisfied ? TEXT("erfuellt") : TEXT("offen"),
			*Session.GetCurrentTime().ToIso8601(), *Condition.ThresholdTime.ToIso8601());
		return true;
	case EMilCampaignConditionType::StrategicStepRevisionAtLeast:
		if (Condition.ThresholdRevision <= 0)
		{
			OutExplanation = TEXT("Revisionsbedingung besitzt keinen gueltigen Schwellwert");
			return false;
		}
		OutSatisfied = Session.StrategicStepRevision >= Condition.ThresholdRevision;
		OutExplanation = FString::Printf(TEXT("%s: %s (Revision %d von %d)"),
			*Condition.Description, OutSatisfied ? TEXT("erfuellt") : TEXT("offen"),
			Session.StrategicStepRevision, Condition.ThresholdRevision);
		return true;
	case EMilCampaignConditionType::FreePlayCompleted:
		OutSatisfied = Session.FreePlay.bEnabled
			&& Session.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed;
		OutExplanation = Condition.Description + (OutSatisfied ? TEXT(": erfuellt") : TEXT(": offen"));
		return true;
	default:
		OutExplanation = TEXT("Unbekannter Kapitelbedingungstyp");
		return false;
	}
}

bool MilSim::WorldMap::BuildCampaignWorldStateFingerprint(const FMilWorldMapSession& Session,
	FString& OutFingerprint, FString* OutError)
{
	FMilWorldMapSession WorldState = Session;
	WorldState.Campaign = FMilCampaignSessionContract();
	FString Json;
	if (!WorldState.ToJsonString(Json, OutError)) return false;
	const FTCHARToUTF8 Utf8(*Json);
	OutFingerprint = FSHA1::HashBuffer(Utf8.Get(), Utf8.Length()).ToString();
	return OutFingerprint.Len() == 40;
}

bool MilSim::WorldMap::TransitionCampaignChapter(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& FreePlay,
	const FMilCampaignPackage& Campaigns, FName NextChapterId, const FString& Reason,
	FMilWorldMapSession& Session, FMilCampaignChapterTransition& OutTransition, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	TArray<FString> Errors;
	if (!Campaigns.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, FreePlay, Errors))
		return Fail(FString::Join(Errors, TEXT("; ")));
	if (!Session.Campaign.bEnabled || Session.Campaign.Lifecycle != EMilCampaignLifecycle::Running
		|| Session.Campaign.CampaignPackageId != Campaigns.PackageId
		|| Session.Campaign.CampaignPackageRevision != Campaigns.PackageRevision)
		return Fail(TEXT("Session besitzt keinen passenden laufenden Kampagnenvertrag"));
	if (NextChapterId.IsNone() || Reason.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Kapitelziel und Uebergangsgrund muessen gesetzt sein"));
	const FMilCampaignDefinition* Campaign = Campaigns.FindCampaign(Session.Campaign.CampaignId);
	const FMilCampaignChapterDefinition* Current = Campaign
		? Campaign->FindChapter(Session.Campaign.ActiveChapterId) : nullptr;
	const FMilCampaignChapterDefinition* Next = Campaign ? Campaign->FindChapter(NextChapterId) : nullptr;
	if (!Campaign || !Current || !Next)
		return Fail(TEXT("Aktuelles oder angefordertes Kampagnenkapitel fehlt"));
	if (!Current->AllowedNextChapterIds.Contains(NextChapterId))
		return Fail(TEXT("Angefordertes Folgekapitel ist fuer das aktive Kapitel nicht erlaubt"));
	if (Session.Campaign.ChapterTransitions.ContainsByPredicate([NextChapterId](const auto& Transition)
		{ return Transition.ToChapterId == NextChapterId; }))
		return Fail(TEXT("Kampagnenkapitel wurde bereits betreten"));
	if (Session.GetCurrentTime() < Next->StartsAt || Session.GetCurrentTime() > Next->EndsAt)
		return Fail(TEXT("Folgekapitel liegt ausserhalb seines erlaubten Zeitraums"));
	auto ConditionsSatisfied = [&Session, &Fail](const TArray<FMilCampaignConditionDefinition>& Conditions)
	{
		for (const FMilCampaignConditionDefinition& Condition : Conditions)
		{
			bool bSatisfied = false;
			FString Explanation;
			if (!EvaluateCampaignCondition(Condition, Session, bSatisfied, Explanation))
				return Fail(Explanation);
			if (!bSatisfied) return Fail(Explanation);
		}
		return true;
	};
	if (!ConditionsSatisfied(Current->CompletionConditions)
		|| !ConditionsSatisfied(Next->EntryConditions)) return false;

	FMilWorldMapSession Candidate = Session;
	FMilCampaignChapterTransition Transition;
	Transition.Revision = Candidate.Campaign.ChapterRevision + 1;
	Transition.FromChapterId = Current->Id;
	Transition.ToChapterId = Next->Id;
	Transition.OccurredAt = Candidate.GetCurrentTime();
	Transition.Reason = Reason.TrimStartAndEnd();
	Candidate.Campaign.ActiveChapterId = Next->Id;
	Candidate.Campaign.ChapterRevision = Transition.Revision;
	FString BeforeFingerprint;
	FString AfterFingerprint;
	FString FingerprintError;
	if (!BuildCampaignWorldStateFingerprint(Session, BeforeFingerprint, &FingerprintError)
		|| !BuildCampaignWorldStateFingerprint(Candidate, AfterFingerprint, &FingerprintError))
		return Fail(FingerprintError.IsEmpty()
			? TEXT("Weltzustandsfingerabdruck konnte nicht erzeugt werden") : FingerprintError);
	if (BeforeFingerprint != AfterFingerprint)
		return Fail(TEXT("Kapiteluebergang wuerde den strategischen Weltzustand veraendern"));
	Transition.bWorldStatePreserved = true;
	Transition.WorldStateFingerprint = BeforeFingerprint;
	Candidate.Campaign.ChapterTransitions.Add(Transition);
	Errors.Reset();
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
		return Fail(FString::Join(Errors, TEXT("; ")));
	Session = MoveTemp(Candidate);
	OutTransition = MoveTemp(Transition);
	return true;
}
