#include "MilStrategicUnitValues.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
	bool HasStableUnitValuesId(FName Id)
	{
		return !Id.IsNone() && Id.ToString().Contains(TEXT(":"));
	}

	bool HasValidCapabilityContributions(
		const TArray<FMilStrategicCapabilityContribution>& Contributions)
	{
		if (Contributions.IsEmpty()) return false;
		TSet<EMilStrategicCapabilityDimension> Dimensions;
		for (const FMilStrategicCapabilityContribution& Contribution : Contributions)
		{
			if (Dimensions.Contains(Contribution.Dimension)
				|| !FMath::IsFinite(Contribution.ValuePerUnit) || Contribution.ValuePerUnit < 0.0
				|| Contribution.Explanation.TrimStartAndEnd().IsEmpty())
			{
				return false;
			}
			Dimensions.Add(Contribution.Dimension);
		}
		return true;
	}
}

bool FMilStrategicFactMetadata::Validate(const TSet<FName>& SourceIds, FString* OutError) const
{
	auto Fail = [OutError](const TCHAR* Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	if (!SourceIds.Contains(SourceId) || AsOfDate.IsEmpty())
		return Fail(TEXT("Faktmetadaten benoetigen eine bekannte Quelle und einen Stichtag"));
	if (!bValueKnown)
	{
		if (Minimum != 0.0 || BestEstimate != 0.0 || Maximum != 0.0)
			return Fail(TEXT("Unbekannte Fakten duerfen keine Zahlenwerte tragen"));
		return true;
	}
	if (!FMath::IsFinite(Minimum) || !FMath::IsFinite(BestEstimate) || !FMath::IsFinite(Maximum)
		|| Minimum > BestEstimate || BestEstimate > Maximum)
		return Fail(TEXT("Bekannte Faktbandbreite ist ungueltig"));
	if (DataQuality == EMilStrategicDataQuality::Derived && DerivationNote.TrimStartAndEnd().IsEmpty())
		return Fail(TEXT("Abgeleitete Fakten benoetigen eine Herleitungsnotiz"));
	return true;
}

FName FMilStrategicUnitValuesPackage::ResolveAlias(FName Id) const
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

const FMilStrategicPersonnelCategoryDefinition* FMilStrategicUnitValuesPackage::FindPersonnelCategory(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return PersonnelCategoryDefinitions.FindByPredicate(
		[Resolved](const FMilStrategicPersonnelCategoryDefinition& Category)
		{
			return Category.Id == Resolved;
		});
}

const FMilStrategicFormationPersonnelSeed* FMilStrategicUnitValuesPackage::FindPersonnelSeed(
	FName FormationId) const
{
	return FormationPersonnelSeeds.FindByPredicate(
		[FormationId](const FMilStrategicFormationPersonnelSeed& Seed)
		{
			return Seed.FormationId == FormationId;
		});
}

const FMilStrategicEquipmentCategoryDefinition* FMilStrategicUnitValuesPackage::FindEquipmentCategory(
	FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return EquipmentCategoryDefinitions.FindByPredicate(
		[Resolved](const FMilStrategicEquipmentCategoryDefinition& Category)
		{
			return Category.Id == Resolved;
		});
}

const FMilStrategicEquipmentSystemDefinition* FMilStrategicUnitValuesPackage::FindEquipmentSystem(
	FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return EquipmentSystemDefinitions.FindByPredicate(
		[Resolved](const FMilStrategicEquipmentSystemDefinition& System)
		{
			return System.Id == Resolved;
		});
}

const FMilStrategicFormationEquipmentSeed* FMilStrategicUnitValuesPackage::FindEquipmentSeed(
	FName FormationId) const
{
	return FormationEquipmentSeeds.FindByPredicate(
		[FormationId](const FMilStrategicFormationEquipmentSeed& Seed)
		{
			return Seed.FormationId == FormationId;
		});
}

const FMilStrategicReadinessFactorDefinition* FMilStrategicUnitValuesPackage::FindReadinessFactor(
	EMilStrategicReadinessFactorType Factor) const
{
	return ReadinessFactorDefinitions.FindByPredicate(
		[Factor](const FMilStrategicReadinessFactorDefinition& Definition)
		{
			return Definition.Factor == Factor;
		});
}

const FMilStrategicReadinessBaseSeed* FMilStrategicUnitValuesPackage::FindReadinessSeed(
	FName FormationId) const
{
	return FormationReadinessSeeds.FindByPredicate(
		[FormationId](const FMilStrategicReadinessBaseSeed& Seed)
		{
			return Seed.FormationId == FormationId;
		});
}

bool FMilStrategicUnitValuesPackage::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion) OutErrors.Add(TEXT("Ungueltige Einheitenwerte-Paketversion"));
	if (!HasStableUnitValuesId(PackageId) || PackageRevision.IsEmpty() || ReferenceDate.IsEmpty())
		OutErrors.Add(TEXT("Einheitenwertepaket ohne stabile Identitaet, Revision oder Referenzdatum"));
	if (MapPackageId != Map.PackageId || !CompatibleMapRevisions.Contains(Map.PackageRevision))
		OutErrors.Add(TEXT("Einheitenwertepaket ist nicht mit dem Weltkartenpaket kompatibel"));
	if (ForcePackageId != Forces.PackageId || !CompatibleForceRevisions.Contains(Forces.PackageRevision))
		OutErrors.Add(TEXT("Einheitenwertepaket ist nicht mit dem Streitkraeftepaket kompatibel"));
	if (LogisticsPackageId != Logistics.PackageId
		|| !CompatibleLogisticsRevisions.Contains(Logistics.PackageRevision))
		OutErrors.Add(TEXT("Einheitenwertepaket ist nicht mit dem Logistikpaket kompatibel"));

	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (!HasStableUnitValuesId(Source.Id) || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty()
			|| Source.License.IsEmpty() || Source.SourceUrl.IsEmpty() || Source.DataDate.IsEmpty()
			|| Source.Sha256.Len() != 64)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Einheitenwertequelle: %s"),
				*Source.Id.ToString()));
		}
		SourceIds.Add(Source.Id);
	}
	if (Sources.IsEmpty()) OutErrors.Add(TEXT("Einheitenwertepaket besitzt keine Quellen"));

	TSet<FName> CategoryIds;
	for (const FMilStrategicPersonnelCategoryDefinition& Category : PersonnelCategoryDefinitions)
	{
		const FMilStrategicResourceDefinition* ReplacementResource =
			Logistics.FindResource(Category.ReplacementResourceId);
		if (!HasStableUnitValuesId(Category.Id) || CategoryIds.Contains(Category.Id)
			|| Category.DisplayName.IsEmpty() || !SourceIds.Contains(Category.SourceId)
			|| !ReplacementResource
			|| (ReplacementResource && ReplacementResource->Category != EMilStrategicResourceCategory::Personnel)
			|| Category.PersonnelPerContributionUnit <= 0
			|| !HasValidCapabilityContributions(Category.CapabilityContributions))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Personalkategorie: %s"),
				*Category.Id.ToString()));
		}
		CategoryIds.Add(Category.Id);
	}
	if (PersonnelCategoryDefinitions.IsEmpty())
		OutErrors.Add(TEXT("Einheitenwertepaket besitzt keine Personalkategorien"));

	TSet<FName> SeedFormationIds;
	for (const FMilStrategicFormationPersonnelSeed& Seed : FormationPersonnelSeeds)
	{
		TSet<FName> SeedCategoryIds;
		bool bCategoriesValid = !Seed.Categories.IsEmpty();
		for (const FMilStrategicPersonnelCategorySeed& Category : Seed.Categories)
		{
			FString MetadataError;
			const bool bCountsValid = Category.bKnown
				? Category.Authorized >= 0 && Category.Assigned >= 0 && Category.Assigned <= Category.Authorized
					&& Category.Deployable >= 0 && Category.Wounded >= 0 && Category.Unavailable >= 0
					&& Category.InTraining >= 0 && Category.ReplacementPending >= 0
					&& Category.Deployable + Category.Wounded + Category.Unavailable + Category.InTraining
						== Category.Assigned
				: Category.Authorized == 0 && Category.Assigned == 0 && Category.Deployable == 0
					&& Category.Wounded == 0 && Category.Unavailable == 0 && Category.InTraining == 0
					&& Category.ReplacementPending == 0;
			bCategoriesValid &= CategoryIds.Contains(Category.CategoryId)
				&& !SeedCategoryIds.Contains(Category.CategoryId) && bCountsValid
				&& Category.Metadata.bValueKnown == Category.bKnown
				&& Category.Metadata.Validate(SourceIds, &MetadataError);
			SeedCategoryIds.Add(Category.CategoryId);
		}
		if (!Forces.FindFormation(Seed.FormationId) || SeedFormationIds.Contains(Seed.FormationId)
			|| !bCategoriesValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Personal-Seed: %s"),
				*Seed.FormationId.ToString()));
		}
		SeedFormationIds.Add(Seed.FormationId);
	}

	TSet<FName> EquipmentCategoryIds;
	for (const FMilStrategicEquipmentCategoryDefinition& Category : EquipmentCategoryDefinitions)
	{
		if (!HasStableUnitValuesId(Category.Id) || CategoryIds.Contains(Category.Id)
			|| EquipmentCategoryIds.Contains(Category.Id) || Category.DisplayName.IsEmpty()
			|| !SourceIds.Contains(Category.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Ausruestungskategorie: %s"),
				*Category.Id.ToString()));
		}
		EquipmentCategoryIds.Add(Category.Id);
	}
	if (EquipmentCategoryDefinitions.IsEmpty())
		OutErrors.Add(TEXT("Einheitenwertepaket besitzt keine Ausruestungskategorien"));

	TSet<FName> EquipmentSystemIds;
	for (const FMilStrategicEquipmentSystemDefinition& System : EquipmentSystemDefinitions)
	{
		const FMilStrategicResourceDefinition* Resource = Logistics.FindResource(System.ReplacementResourceId);
		const FMilStrategicResourceDefinition* RepairResource = Logistics.FindResource(System.RepairResourceId);
		if (!HasStableUnitValuesId(System.Id) || CategoryIds.Contains(System.Id)
			|| EquipmentCategoryIds.Contains(System.Id) || EquipmentSystemIds.Contains(System.Id)
			|| !EquipmentCategoryIds.Contains(System.CategoryId) || System.DisplayName.IsEmpty()
			|| System.VariantName.IsEmpty() || !Resource
			|| (Resource && Resource->Category != EMilStrategicResourceCategory::Equipment)
			|| !RepairResource
			|| (RepairResource && RepairResource->Category != EMilStrategicResourceCategory::SpareParts)
			|| System.CrewRequired <= 0 || System.RepairPartsPerSystem <= 0
			|| !SourceIds.Contains(System.SourceId)
			|| !HasValidCapabilityContributions(System.CapabilityContributions))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Ausruestungsvariante: %s"),
				*System.Id.ToString()));
		}
		EquipmentSystemIds.Add(System.Id);
	}
	if (EquipmentSystemDefinitions.IsEmpty())
		OutErrors.Add(TEXT("Einheitenwertepaket besitzt keine Ausruestungsvarianten"));

	TSet<FName> EquipmentSeedFormationIds;
	for (const FMilStrategicFormationEquipmentSeed& Seed : FormationEquipmentSeeds)
	{
		TSet<FName> SeedSystemIds;
		bool bSystemsValid = !Seed.Systems.IsEmpty();
		for (const FMilStrategicEquipmentSystemSeed& System : Seed.Systems)
		{
			FString MetadataError;
			const bool bCountsValid = System.bKnown
				? System.Authorized >= 0 && System.Present >= 0 && System.Present <= System.Authorized
					&& System.Operational >= 0 && System.Damaged >= 0 && System.InMaintenance >= 0
					&& System.AwaitingParts >= 0 && System.ReplacementPending >= 0
					&& System.Operational + System.Damaged + System.InMaintenance + System.AwaitingParts
						== System.Present
				: System.Authorized == 0 && System.Present == 0 && System.Operational == 0
					&& System.Damaged == 0 && System.InMaintenance == 0 && System.AwaitingParts == 0
					&& System.ReplacementPending == 0;
			bSystemsValid &= EquipmentSystemIds.Contains(System.SystemId)
				&& !SeedSystemIds.Contains(System.SystemId) && bCountsValid
				&& System.Metadata.bValueKnown == System.bKnown
				&& System.Metadata.Validate(SourceIds, &MetadataError);
			SeedSystemIds.Add(System.SystemId);
		}
		if (!Forces.FindFormation(Seed.FormationId)
			|| EquipmentSeedFormationIds.Contains(Seed.FormationId) || !bSystemsValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Ausruestungs-Seed: %s"),
				*Seed.FormationId.ToString()));
		}
		EquipmentSeedFormationIds.Add(Seed.FormationId);
	}

	TSet<EMilStrategicReadinessFactorType> ReadinessFactors;
	for (const FMilStrategicReadinessFactorDefinition& Definition : ReadinessFactorDefinitions)
	{
		TSet<EMilStrategicCapabilityDimension> Dimensions;
		bool bDimensionsValid = !Definition.AffectedDimensions.IsEmpty();
		for (EMilStrategicCapabilityDimension Dimension : Definition.AffectedDimensions)
		{
			bDimensionsValid &= !Dimensions.Contains(Dimension);
			Dimensions.Add(Dimension);
		}
		if (ReadinessFactors.Contains(Definition.Factor)
			|| !FMath::IsFinite(Definition.OverallWeight) || Definition.OverallWeight <= 0.0
			|| !FMath::IsFinite(Definition.ReferenceValue) || Definition.ReferenceValue <= 0.0
			|| !bDimensionsValid || Definition.Explanation.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(TEXT("Ungueltige oder doppelte Bereitschaftsfaktordefinition"));
		}
		ReadinessFactors.Add(Definition.Factor);
	}
	if (ReadinessFactors.Num() != 8)
		OutErrors.Add(TEXT("Einheitenwertepaket benoetigt genau acht Bereitschaftsfaktoren"));

	TSet<FName> ReadinessSeedFormationIds;
	for (const FMilStrategicReadinessBaseSeed& Seed : FormationReadinessSeeds)
	{
		auto ValidValue = [](bool bKnown, double Value)
		{
			return FMath::IsFinite(Value) && (bKnown ? Value >= 0.0 && Value <= 1.0 : Value == 0.0);
		};
		FString MetadataError;
		const bool bAnyKnown = Seed.bTrainingKnown || Seed.bExperienceKnown
			|| Seed.bMoraleKnown || Seed.bCohesionKnown;
		if (!Forces.FindFormation(Seed.FormationId)
			|| ReadinessSeedFormationIds.Contains(Seed.FormationId)
			|| !ValidValue(Seed.bTrainingKnown, Seed.Training)
			|| !ValidValue(Seed.bExperienceKnown, Seed.Experience)
			|| !ValidValue(Seed.bMoraleKnown, Seed.Morale)
			|| !ValidValue(Seed.bCohesionKnown, Seed.Cohesion)
			|| Seed.Metadata.bValueKnown != bAnyKnown
			|| !Seed.Metadata.Validate(SourceIds, &MetadataError))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Bereitschafts-Seed: %s"),
				*Seed.FormationId.ToString()));
		}
		ReadinessSeedFormationIds.Add(Seed.FormationId);
	}

	TSet<FName> LegacyIds;
	for (const FMilWorldMapIdAlias& Alias : IdAliases)
	{
		if (!HasStableUnitValuesId(Alias.LegacyId) || !HasStableUnitValuesId(Alias.CurrentId)
			|| LegacyIds.Contains(Alias.LegacyId) || Alias.LegacyId == Alias.CurrentId)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Einheitenwerte-ID-Aliasregel: %s"),
				*Alias.LegacyId.ToString()));
		}
		LegacyIds.Add(Alias.LegacyId);
	}
	TSet<FString> CompatibleRevisions;
	for (const FString& Revision : CompatiblePackageRevisions)
	{
		if (Revision.IsEmpty() || Revision == PackageRevision || CompatibleRevisions.Contains(Revision))
			OutErrors.Add(FString::Printf(TEXT("Ungueltige kompatible Einheitenwerterevision: %s"), *Revision));
		CompatibleRevisions.Add(Revision);
	}
	return OutErrors.IsEmpty();
}

bool FMilStrategicUnitValuesPackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Einheitenwertepaket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicUnitValuesPackage::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	FMilStrategicUnitValuesPackage& OutPackage, TArray<FString>& OutErrors)
{
	FMilStrategicUnitValuesPackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		OutErrors = {TEXT("Einheitenwertedatei ist kein gueltiges Paket-JSON")};
		return false;
	}
	if (!Candidate.Validate(Map, Forces, Logistics, OutErrors)) return false;
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilStrategicUnitValuesPackage::SaveJsonFile(const FString& Filename, FString* OutError) const
{
	FString Json;
	if (!ToJsonString(Json, OutError)) return false;
	if (!FFileHelper::SaveStringToFile(Json, *Filename, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Einheitenwertepaket konnte nicht geschrieben werden: %s"),
			*Filename);
		return false;
	}
	return true;
}

bool FMilStrategicUnitValuesPackage::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
	FMilStrategicUnitValuesPackage& OutPackage, TArray<FString>& OutErrors)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		OutErrors = {FString::Printf(TEXT("Einheitenwertedatei nicht gelesen: %s"), *Filename)};
		return false;
	}
	return FromJsonString(Json, Map, Forces, Logistics, OutPackage, OutErrors);
}
