#include "MilStrategicPolitics.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
	bool HasStablePoliticsId(FName Id)
	{
		return !Id.IsNone() && Id.ToString().Contains(TEXT(":"));
	}

	bool IsUnitFactor(double Value)
	{
		return Value >= 0.0 && Value <= 1.0;
	}
}

FName FMilStrategicPoliticsPackage::MakeRelationId(FName ActorAId, FName ActorBId)
{
	FString A = ActorAId.ToString();
	FString B = ActorBId.ToString();
	if (B < A) Swap(A, B);
	return FName(*FString::Printf(TEXT("relation:%s--%s"), *A, *B));
}

FName FMilStrategicPoliticsPackage::ResolveAlias(FName Id) const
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

const FMilDiplomaticRelationSeed* FMilStrategicPoliticsPackage::FindRelation(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return RelationSeeds.FindByPredicate([Resolved](const FMilDiplomaticRelationSeed& Relation)
	{
		return Relation.Id == Resolved;
	});
}

bool FMilStrategicPoliticsPackage::Validate(const FMilStrategicForcePackage& Forces,
	TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion) OutErrors.Add(TEXT("Ungueltige Politik-Paketversion"));
	if (!HasStablePoliticsId(PackageId) || PackageRevision.IsEmpty() || ReferenceDate.IsEmpty())
		OutErrors.Add(TEXT("Politikpaket ohne stabile Identitaet, Revision oder Referenzdatum"));
	if (ForcePackageId != Forces.PackageId || !CompatibleForceRevisions.Contains(Forces.PackageRevision))
		OutErrors.Add(TEXT("Politikpaket ist nicht mit dem Streitkraeftepaket kompatibel"));
	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (!HasStablePoliticsId(Source.Id) || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty()
			|| Source.License.IsEmpty() || Source.SourceUrl.IsEmpty() || Source.DataDate.IsEmpty()
			|| Source.Sha256.Len() != 64)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Politikquelle: %s"), *Source.Id.ToString()));
		}
		SourceIds.Add(Source.Id);
	}
	TSet<FName> ObjectIds;
	TSet<FString> Pairs;
	for (const FMilDiplomaticRelationSeed& Relation : RelationSeeds)
	{
		const FString Pair = FMilStrategicPoliticsPackage::MakeRelationId(Relation.ActorAId, Relation.ActorBId).ToString();
		if (!HasStablePoliticsId(Relation.Id) || ObjectIds.Contains(Relation.Id) || Pairs.Contains(Pair)
			|| Relation.ActorAId == Relation.ActorBId || !Forces.FindActor(Relation.ActorAId)
			|| !Forces.FindActor(Relation.ActorBId) || Relation.Id != FMilStrategicPoliticsPackage::MakeRelationId(
				Relation.ActorAId, Relation.ActorBId) || !SourceIds.Contains(Relation.SourceId)
			|| (Relation.bMetricsKnown && (!IsUnitFactor(Relation.Trust) || !IsUnitFactor(Relation.Tension)
				|| !IsUnitFactor(Relation.Threat))))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte politische Beziehung: %s"),
				*Relation.Id.ToString()));
		}
		ObjectIds.Add(Relation.Id);
		Pairs.Add(Pair);
	}
	for (const FMilPoliticalAgreementTemplate& Agreement : AgreementTemplates)
	{
		if (!HasStablePoliticsId(Agreement.Id) || ObjectIds.Contains(Agreement.Id) || Agreement.DisplayName.IsEmpty()
			|| !SourceIds.Contains(Agreement.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Vertragsvorlage: %s"), *Agreement.Id.ToString()));
		}
		ObjectIds.Add(Agreement.Id);
	}
	for (const FMilPoliticalGoalProfileDefinition& Goal : GoalProfiles)
	{
		TSet<EMilPoliticalGoalType> Types;
		for (EMilPoliticalGoalType Type : Goal.AllowedGoals) Types.Add(Type);
		if (!HasStablePoliticsId(Goal.Id) || ObjectIds.Contains(Goal.Id) || Goal.DisplayName.IsEmpty()
			|| Goal.AllowedGoals.IsEmpty() || Types.Num() != Goal.AllowedGoals.Num()
			|| !SourceIds.Contains(Goal.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges oder doppeltes politisches Zielprofil: %s"),
				*Goal.Id.ToString()));
		}
		ObjectIds.Add(Goal.Id);
	}
	TSet<FName> LegacyIds;
	for (const FMilWorldMapIdAlias& Alias : IdAliases)
	{
		if (!HasStablePoliticsId(Alias.LegacyId) || LegacyIds.Contains(Alias.LegacyId)
			|| Alias.LegacyId == Alias.CurrentId || !ObjectIds.Contains(Alias.CurrentId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Politik-ID-Aliasregel: %s"), *Alias.LegacyId.ToString()));
		}
		LegacyIds.Add(Alias.LegacyId);
	}
	return OutErrors.IsEmpty();
}

bool FMilStrategicPoliticsPackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Politikpaket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicPoliticsPackage::FromJsonString(const FString& Json, const FMilStrategicForcePackage& Forces,
	FMilStrategicPoliticsPackage& OutPackage, TArray<FString>& OutErrors)
{
	FMilStrategicPoliticsPackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		OutErrors = {TEXT("Politikdatei ist kein gueltiges Paket-JSON")};
		return false;
	}
	if (!Candidate.Validate(Forces, OutErrors)) return false;
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilStrategicPoliticsPackage::SaveJsonFile(const FString& Filename, FString* OutError) const
{
	FString Json;
	if (!ToJsonString(Json, OutError)) return false;
	if (!FFileHelper::SaveStringToFile(Json, *Filename, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Politikpaket konnte nicht geschrieben werden: %s"), *Filename);
		return false;
	}
	return true;
}

bool FMilStrategicPoliticsPackage::LoadJsonFile(const FString& Filename, const FMilStrategicForcePackage& Forces,
	FMilStrategicPoliticsPackage& OutPackage, TArray<FString>& OutErrors)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		OutErrors = {FString::Printf(TEXT("Politikdatei nicht gelesen: %s"), *Filename)};
		return false;
	}
	return FromJsonString(Json, Forces, OutPackage, OutErrors);
}

FString LexToString(EMilDiplomaticFormalState State)
{
	switch (State)
	{
	case EMilDiplomaticFormalState::Peace: return TEXT("Frieden");
	case EMilDiplomaticFormalState::Conflict: return TEXT("Konflikt");
	case EMilDiplomaticFormalState::War: return TEXT("Krieg");
	case EMilDiplomaticFormalState::Ceasefire: return TEXT("Waffenstillstand");
	default: return TEXT("Unbekannt");
	}
}

FString LexToString(EMilDiplomaticAttitude Attitude)
{
	switch (Attitude)
	{
	case EMilDiplomaticAttitude::Cooperative: return TEXT("Kooperativ");
	case EMilDiplomaticAttitude::Neutral: return TEXT("Neutral");
	case EMilDiplomaticAttitude::Wary: return TEXT("Vorsichtig");
	case EMilDiplomaticAttitude::Hostile: return TEXT("Feindselig");
	default: return TEXT("Unbekannt");
	}
}

FString LexToString(EMilDiplomaticProposalStatus Status)
{
	switch (Status)
	{
	case EMilDiplomaticProposalStatus::Open: return TEXT("Offen");
	case EMilDiplomaticProposalStatus::Accepted: return TEXT("Angenommen");
	case EMilDiplomaticProposalStatus::Rejected: return TEXT("Abgelehnt");
	case EMilDiplomaticProposalStatus::Expired: return TEXT("Abgelaufen");
	case EMilDiplomaticProposalStatus::Withdrawn: return TEXT("Zurueckgezogen");
	default: return TEXT("Unbekannt");
	}
}

FLinearColor MilDiplomaticRelationColor(const FMilDiplomaticRelationState& Relation,
	bool bTensionOverlay)
{
	if (bTensionOverlay)
	{
		if (!Relation.bMetricsKnown) return FLinearColor(0.42f, 0.45f, 0.48f, 0.8f);
		const double Value = FMath::Clamp(Relation.Tension, 0.0, 1.0);
		const FLinearColor Low(0.18f, 0.62f, 0.88f, 0.92f);
		const FLinearColor Mid(0.95f, 0.78f, 0.18f, 0.95f);
		const FLinearColor High(0.86f, 0.18f, 0.42f, 1.f);
		return Value <= 0.5 ? FMath::Lerp(Low, Mid, static_cast<float>(Value * 2.0))
			: FMath::Lerp(Mid, High, static_cast<float>((Value - 0.5) * 2.0));
	}

	if (Relation.FormalState == EMilDiplomaticFormalState::War)
		return FLinearColor(0.9f, 0.08f, 0.16f, 1.f);
	if (Relation.FormalState == EMilDiplomaticFormalState::Conflict)
		return FLinearColor(0.96f, 0.48f, 0.12f, 1.f);
	if (Relation.FormalState == EMilDiplomaticFormalState::Ceasefire)
		return FLinearColor(0.68f, 0.4f, 0.86f, 1.f);

	switch (Relation.Attitude)
	{
	case EMilDiplomaticAttitude::Cooperative: return FLinearColor(0.16f, 0.72f, 0.78f, 0.95f);
	case EMilDiplomaticAttitude::Neutral: return FLinearColor(0.66f, 0.7f, 0.74f, 0.88f);
	case EMilDiplomaticAttitude::Wary: return FLinearColor(0.95f, 0.78f, 0.18f, 0.95f);
	case EMilDiplomaticAttitude::Hostile: return FLinearColor(0.86f, 0.18f, 0.62f, 1.f);
	default: return FLinearColor(0.42f, 0.45f, 0.48f, 0.8f);
	}
}
