#include "MilStrategicOperations.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
	bool HasStableOperationsId(FName Id)
	{
		return !Id.IsNone() && Id.ToString().Contains(TEXT(":"));
	}

	bool HasCompatibleBinding(FName ActualId, const FString& ActualRevision,
		FName ExpectedId, const TArray<FString>& CompatibleRevisions)
	{
		return ActualId == ExpectedId && CompatibleRevisions.Contains(ActualRevision);
	}
}

FName FMilStrategicOperationsPackage::ResolveAlias(FName Id) const
{
	TSet<FName> Visited;
	FName Current = Id;
	while (!Current.IsNone() && !Visited.Contains(Current))
	{
		Visited.Add(Current);
		const FMilWorldMapIdAlias* Alias = IdAliases.FindByPredicate([Current](const auto& Candidate)
		{
			return Candidate.LegacyId == Current;
		});
		if (!Alias) break;
		Current = Alias->CurrentId;
	}
	return Current;
}

const FMilStrategicOperationOrderDefinition* FMilStrategicOperationsPackage::FindOrderDefinition(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return OrderDefinitions.FindByPredicate([Resolved](const auto& Definition)
	{
		return Definition.Id == Resolved;
	});
}

const FMilStrategicBattleMapDefinition* FMilStrategicOperationsPackage::FindBattleMap(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return BattleMapDefinitions.FindByPredicate([Resolved](const auto& Definition)
	{
		return Definition.Id == Resolved;
	});
}

const FMilStrategicResolutionProfileDefinition* FMilStrategicOperationsPackage::FindResolutionProfile(
	FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return ResolutionProfiles.FindByPredicate([Resolved](const auto& Definition)
	{
		return Definition.Id == Resolved;
	});
}

bool FMilStrategicOperationsPackage::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion) OutErrors.Add(TEXT("Ungueltige Operations-Paketversion"));
	if (!HasStableOperationsId(PackageId) || PackageRevision.IsEmpty() || ReferenceDate.IsEmpty())
		OutErrors.Add(TEXT("Operationspaket ohne stabile Identitaet, Revision oder Referenzdatum"));
	if (!HasCompatibleBinding(Map.PackageId, Map.PackageRevision, MapPackageId, CompatibleMapRevisions))
		OutErrors.Add(TEXT("Operationspaket ist nicht mit dem Weltkartenpaket kompatibel"));
	if (!HasCompatibleBinding(Forces.PackageId, Forces.PackageRevision, ForcePackageId, CompatibleForceRevisions))
		OutErrors.Add(TEXT("Operationspaket ist nicht mit dem Streitkraeftepaket kompatibel"));
	if (!HasCompatibleBinding(Politics.PackageId, Politics.PackageRevision,
		PoliticsPackageId, CompatiblePoliticsRevisions))
		OutErrors.Add(TEXT("Operationspaket ist nicht mit dem Politikpaket kompatibel"));
	if (!HasCompatibleBinding(Logistics.PackageId, Logistics.PackageRevision,
		LogisticsPackageId, CompatibleLogisticsRevisions))
		OutErrors.Add(TEXT("Operationspaket ist nicht mit dem Logistikpaket kompatibel"));
	if (!HasCompatibleBinding(UnitValues.PackageId, UnitValues.PackageRevision,
		UnitValuesPackageId, CompatibleUnitValuesRevisions))
		OutErrors.Add(TEXT("Operationspaket ist nicht mit dem Einheitenwertepaket kompatibel"));
	if (!FMath::IsFinite(MinimumSectionLengthKm) || !FMath::IsFinite(MaximumSectionLengthKm)
		|| MinimumSectionLengthKm <= 0.0 || MaximumSectionLengthKm < MinimumSectionLengthKm
		|| !FMath::IsFinite(ContactDistanceKm) || ContactDistanceKm <= 0.0
		|| !FMath::IsFinite(EscalationThreshold) || EscalationThreshold < 0.0 || EscalationThreshold > 1.0)
	{
		OutErrors.Add(TEXT("Operationspaket besitzt ungueltige Front- oder Kontaktschwellen"));
	}

	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (!HasStableOperationsId(Source.Id) || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty()
			|| Source.License.IsEmpty() || Source.SourceUrl.IsEmpty() || Source.DataDate.IsEmpty()
			|| Source.Sha256.Len() != 64)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Operationsquelle: %s"),
				*Source.Id.ToString()));
		}
		SourceIds.Add(Source.Id);
	}
	if (Sources.IsEmpty()) OutErrors.Add(TEXT("Operationspaket besitzt keine Quellen"));

	TSet<FName> BoundFrontIds;
	for (const FMilStrategicFrontSideBinding& Binding : FrontSideBindings)
	{
		if (!HasStableOperationsId(Binding.FrontId) || BoundFrontIds.Contains(Binding.FrontId)
			|| !Forces.FindActor(Binding.SideAActorId) || !Forces.FindActor(Binding.SideBActorId)
			|| Binding.SideAActorId == Binding.SideBActorId || !SourceIds.Contains(Binding.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Frontseitenbindung: %s"),
				*Binding.FrontId.ToString()));
		}
		BoundFrontIds.Add(Binding.FrontId);
	}

	TSet<FName> DefinitionIds;
	TSet<EMilStrategicOperationOrderType> OrderTypes;
	for (const FMilStrategicOperationOrderDefinition& Definition : OrderDefinitions)
	{
		if (!HasStableOperationsId(Definition.Id) || DefinitionIds.Contains(Definition.Id)
			|| OrderTypes.Contains(Definition.Type) || Definition.DisplayName.IsEmpty()
			|| !SourceIds.Contains(Definition.SourceId)
			|| !FMath::IsFinite(Definition.MinimumCommittedFraction)
			|| !FMath::IsFinite(Definition.MaximumCommittedFraction)
			|| Definition.MinimumCommittedFraction < 0.0
			|| Definition.MaximumCommittedFraction > 1.0
			|| Definition.MinimumCommittedFraction > Definition.MaximumCommittedFraction)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Operationsauftragsdefinition: %s"),
				*Definition.Id.ToString()));
		}
		DefinitionIds.Add(Definition.Id);
		OrderTypes.Add(Definition.Type);
	}
	if (OrderTypes.Num() != 9) OutErrors.Add(TEXT("Operationspaket benoetigt genau neun Auftragstypen"));

	for (const FMilStrategicBattleMapDefinition& Definition : BattleMapDefinitions)
	{
		bool bRegionsValid = !Definition.RegionIds.IsEmpty();
		TSet<FName> RegionIds;
		for (FName RegionId : Definition.RegionIds)
		{
			bRegionsValid &= Map.FindRegion(RegionId) != nullptr && !RegionIds.Contains(RegionId);
			RegionIds.Add(RegionId);
		}
		if (!HasStableOperationsId(Definition.Id) || DefinitionIds.Contains(Definition.Id)
			|| Definition.DisplayName.IsEmpty() || Definition.MapAssetPath.IsEmpty()
			|| !SourceIds.Contains(Definition.SourceId) || !bRegionsValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Gefechtskartendefinition: %s"),
				*Definition.Id.ToString()));
		}
		DefinitionIds.Add(Definition.Id);
	}
	if (BattleMapDefinitions.IsEmpty()) OutErrors.Add(TEXT("Operationspaket besitzt keine Gefechtskarten"));

	TSet<EMilStrategicBattleResolutionMode> ResolutionModes;
	for (const FMilStrategicResolutionProfileDefinition& Profile : ResolutionProfiles)
	{
		TSet<EMilStrategicCapabilityDimension> Dimensions;
		bool bDimensionsValid = !Profile.RequiredDimensions.IsEmpty();
		for (EMilStrategicCapabilityDimension Dimension : Profile.RequiredDimensions)
		{
			bDimensionsValid &= !Dimensions.Contains(Dimension);
			Dimensions.Add(Dimension);
		}
		TSet<EMilStrategicBattlePhase> Phases;
		bool bPhasesValid = !Profile.Phases.IsEmpty();
		for (EMilStrategicBattlePhase Phase : Profile.Phases)
		{
			bPhasesValid &= !Phases.Contains(Phase);
			Phases.Add(Phase);
		}
		if (!HasStableOperationsId(Profile.Id) || DefinitionIds.Contains(Profile.Id)
			|| ResolutionModes.Contains(Profile.Mode) || Profile.DisplayName.IsEmpty()
			|| !SourceIds.Contains(Profile.SourceId) || !bDimensionsValid || !bPhasesValid
			|| Profile.Explanation.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges oder doppeltes Aufloesungsprofil: %s"),
				*Profile.Id.ToString()));
		}
		DefinitionIds.Add(Profile.Id);
		ResolutionModes.Add(Profile.Mode);
	}
	if (ResolutionModes.Num() != 3)
		OutErrors.Add(TEXT("Operationspaket benoetigt genau drei Aufloesungsprofile"));

	TSet<FName> LegacyIds;
	for (const FMilWorldMapIdAlias& Alias : IdAliases)
	{
		if (!HasStableOperationsId(Alias.LegacyId) || !HasStableOperationsId(Alias.CurrentId)
			|| LegacyIds.Contains(Alias.LegacyId) || Alias.LegacyId == Alias.CurrentId
			|| !DefinitionIds.Contains(Alias.CurrentId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Operations-ID-Aliasregel: %s"),
				*Alias.LegacyId.ToString()));
		}
		LegacyIds.Add(Alias.LegacyId);
	}
	TSet<FString> CompatibleRevisions;
	for (const FString& Revision : CompatiblePackageRevisions)
	{
		if (Revision.IsEmpty() || Revision == PackageRevision || CompatibleRevisions.Contains(Revision))
			OutErrors.Add(FString::Printf(TEXT("Ungueltige kompatible Operationsrevision: %s"), *Revision));
		CompatibleRevisions.Add(Revision);
	}
	return OutErrors.IsEmpty();
}

bool FMilStrategicOperationsPackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Operationspaket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicOperationsPackage::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FMilStrategicOperationsPackage& OutPackage, TArray<FString>& OutErrors)
{
	FMilStrategicOperationsPackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		OutErrors = {TEXT("Operationsdatei ist kein gueltiges Paket-JSON")};
		return false;
	}
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, OutErrors)) return false;
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilStrategicOperationsPackage::SaveJsonFile(const FString& Filename, FString* OutError) const
{
	FString Json;
	if (!ToJsonString(Json, OutError)) return false;
	if (!FFileHelper::SaveStringToFile(Json, *Filename, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Operationspaket konnte nicht geschrieben werden: %s"),
			*Filename);
		return false;
	}
	return true;
}

bool FMilStrategicOperationsPackage::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FMilStrategicOperationsPackage& OutPackage, TArray<FString>& OutErrors)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		OutErrors = {FString::Printf(TEXT("Operationsdatei nicht gelesen: %s"), *Filename)};
		return false;
	}
	return FromJsonString(Json, Map, Forces, Politics, Logistics, UnitValues, OutPackage, OutErrors);
}
