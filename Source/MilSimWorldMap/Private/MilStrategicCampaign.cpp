#include "MilStrategicCampaign.h"

#include "JsonObjectConverter.h"
#include "MilStrategicFreePlay.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicUnitValues.h"
#include "Misc/FileHelper.h"

const FMilCampaignDefinition* FMilCampaignPackage::FindCampaign(FName Id) const
{
	return Campaigns.FindByPredicate([Id](const auto& Campaign) { return Campaign.Id == Id; });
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
	for (const FMilCampaignDefinition& Campaign : Campaigns)
	{
		const FMilFreePlayScenarioDefinition* Scenario = FreePlay.FindScenario(Campaign.InitialScenarioId);
		bool bValid = !Campaign.Id.IsNone() && !CampaignIds.Contains(Campaign.Id)
			&& !Campaign.DisplayName.TrimStartAndEnd().IsEmpty()
			&& !Campaign.Description.TrimStartAndEnd().IsEmpty() && Scenario
			&& Campaign.StartsAt.GetTicks() > 0 && Campaign.EndsAt > Campaign.StartsAt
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
		if (!bValid)
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Kampagnendefinition: %s"), *Campaign.Id.ToString()));
		CampaignIds.Add(Campaign.Id);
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
			|| StartsAt.GetTicks() > 0 || EndsAt.GetTicks() > 0 || !ActiveChapterId.IsNone()
			|| ChapterRevision != 0)
			OutErrors.Add(TEXT("Deaktivierter Kampagnenvertrag enthaelt aktive Daten"));
		return OutErrors.IsEmpty();
	}
	if (Lifecycle == EMilCampaignLifecycle::Inactive || SessionId.IsNone() || CampaignPackageId.IsNone()
		|| CampaignPackageRevision.IsEmpty() || CampaignId.IsNone() || PlayerActorId.IsNone()
		|| DifficultyId.IsNone() || StartsAt.GetTicks() <= 0 || EndsAt <= StartsAt || ChapterRevision < 0)
		OutErrors.Add(TEXT("Aktiver Kampagnenvertrag ist unvollstaendig"));
	if (Lifecycle == EMilCampaignLifecycle::Configured
		&& (!ActiveChapterId.IsNone() || ChapterRevision != 0))
		OutErrors.Add(TEXT("Konfigurierte Kampagne besitzt bereits Kapitelfortschritt"));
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
