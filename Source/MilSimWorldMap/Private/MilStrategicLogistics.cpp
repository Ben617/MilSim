#include "MilStrategicLogistics.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
	bool HasStableLogisticsId(FName Id)
	{
		return !Id.IsNone() && Id.ToString().Contains(TEXT(":"));
	}

	bool HasValidResourceAmounts(const TArray<FMilStrategicResourceAmount>& Amounts,
		const FMilStrategicLogisticsPackage& Package)
	{
		TSet<FName> ResourceIds;
		for (const FMilStrategicResourceAmount& Amount : Amounts)
		{
			if (!Package.FindResource(Amount.ResourceId) || ResourceIds.Contains(Amount.ResourceId)
				|| Amount.Quantity < 0)
			{
				return false;
			}
			ResourceIds.Add(Amount.ResourceId);
		}
		return true;
	}
}

FName FMilStrategicLogisticsPackage::ResolveAlias(FName Id) const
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

const FMilStrategicResourceDefinition* FMilStrategicLogisticsPackage::FindResource(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return ResourceDefinitions.FindByPredicate([Resolved](const FMilStrategicResourceDefinition& Resource)
	{
		return Resource.Id == Resolved;
	});
}

const FMilStrategicLogisticsProfileDefinition* FMilStrategicLogisticsPackage::FindProfile(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return LogisticsProfiles.FindByPredicate([Resolved](const FMilStrategicLogisticsProfileDefinition& Profile)
	{
		return Profile.Id == Resolved;
	});
}

bool FMilStrategicLogisticsPackage::Validate(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion) OutErrors.Add(TEXT("Ungueltige Logistik-Paketversion"));
	if (!HasStableLogisticsId(PackageId) || PackageRevision.IsEmpty() || ReferenceDate.IsEmpty())
		OutErrors.Add(TEXT("Logistikpaket ohne stabile Identitaet, Revision oder Referenzdatum"));
	if (MapPackageId != Map.PackageId || !CompatibleMapRevisions.Contains(Map.PackageRevision))
		OutErrors.Add(TEXT("Logistikpaket ist nicht mit dem Weltkartenpaket kompatibel"));
	if (ForcePackageId != Forces.PackageId || !CompatibleForceRevisions.Contains(Forces.PackageRevision))
		OutErrors.Add(TEXT("Logistikpaket ist nicht mit dem Streitkraeftepaket kompatibel"));

	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (!HasStableLogisticsId(Source.Id) || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty()
			|| Source.License.IsEmpty() || Source.SourceUrl.IsEmpty() || Source.DataDate.IsEmpty()
			|| Source.Sha256.Len() != 64)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Logistikquelle: %s"),
				*Source.Id.ToString()));
		}
		SourceIds.Add(Source.Id);
	}

	TSet<FName> ObjectIds;
	for (const FMilStrategicResourceDefinition& Resource : ResourceDefinitions)
	{
		const FString TacticalTag = Resource.TacticalSupplyTag.ToString();
		if (!HasStableLogisticsId(Resource.Id) || ObjectIds.Contains(Resource.Id)
			|| Resource.DisplayName.IsEmpty() || Resource.SmallestUnitName.IsEmpty()
			|| !FMath::IsFinite(Resource.KilogramsPerUnit) || Resource.KilogramsPerUnit < 0.0
			|| !FMath::IsFinite(Resource.CubicMetersPerUnit) || Resource.CubicMetersPerUnit < 0.0
			|| (!Resource.TacticalSupplyTag.IsNone() && !TacticalTag.StartsWith(TEXT("MilSim.Supply.")))
			|| !SourceIds.Contains(Resource.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Ressourcendefinition: %s"),
				*Resource.Id.ToString()));
		}
		ObjectIds.Add(Resource.Id);
	}
	if (ResourceDefinitions.IsEmpty()) OutErrors.Add(TEXT("Logistikpaket besitzt keine Ressourcendefinitionen"));

	for (const FMilStrategicLogisticsProfileDefinition& Profile : LogisticsProfiles)
	{
		TSet<FName> ProfileResourceIds;
		bool bEntriesValid = !Profile.Resources.IsEmpty();
		for (const FMilStrategicLogisticsProfileEntry& Entry : Profile.Resources)
		{
			bEntriesValid &= FindResource(Entry.ResourceId) && !ProfileResourceIds.Contains(Entry.ResourceId)
				&& Entry.TargetQuantity >= Entry.MinimumQuantity
				&& Entry.MinimumQuantity >= Entry.CriticalQuantity && Entry.CriticalQuantity >= 0
				&& Entry.ReserveConsumptionPerHour >= 0 && Entry.StationaryConsumptionPerHour >= 0
				&& Entry.MovingConsumptionPerHour >= 0 && Entry.ConsumptionPerKilometer >= 0;
			ProfileResourceIds.Add(Entry.ResourceId);
		}
		if (!HasStableLogisticsId(Profile.Id) || ObjectIds.Contains(Profile.Id)
			|| Profile.DisplayName.IsEmpty() || !bEntriesValid || !SourceIds.Contains(Profile.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges oder doppeltes Logistikprofil: %s"),
				*Profile.Id.ToString()));
		}
		ObjectIds.Add(Profile.Id);
	}

	for (const FMilStrategicStockpileSeed& Seed : StockpileSeeds)
	{
		if (!HasStableLogisticsId(Seed.Id) || ObjectIds.Contains(Seed.Id) || !Map.FindNode(Seed.NodeId)
			|| !Forces.FindActor(Seed.OwnerActorId) || Seed.CapacityKilograms < 0
			|| Seed.CapacityCubicMeters < 0 || !HasValidResourceAmounts(Seed.Amounts, *this)
			|| (!Seed.bAmountsKnown && !Seed.Amounts.IsEmpty()) || !SourceIds.Contains(Seed.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Lager-Seed: %s"), *Seed.Id.ToString()));
		}
		ObjectIds.Add(Seed.Id);
	}

	TSet<FName> FormationSeedIds;
	for (const FMilStrategicFormationSupplySeed& Seed : FormationSupplySeeds)
	{
		if (!Forces.FindFormation(Seed.FormationId) || FormationSeedIds.Contains(Seed.FormationId)
			|| !FindProfile(Seed.ProfileId) || !HasValidResourceAmounts(Seed.Amounts, *this)
			|| (!Seed.bAmountsKnown && !Seed.Amounts.IsEmpty()) || !SourceIds.Contains(Seed.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger oder doppelter Formationsversorgungs-Seed: %s"),
				*Seed.FormationId.ToString()));
		}
		FormationSeedIds.Add(Seed.FormationId);
	}

	TSet<FName> LegacyIds;
	for (const FMilWorldMapIdAlias& Alias : IdAliases)
	{
		if (!HasStableLogisticsId(Alias.LegacyId) || LegacyIds.Contains(Alias.LegacyId)
			|| Alias.LegacyId == Alias.CurrentId || !ObjectIds.Contains(Alias.CurrentId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Logistik-ID-Aliasregel: %s"),
				*Alias.LegacyId.ToString()));
		}
		LegacyIds.Add(Alias.LegacyId);
	}
	return OutErrors.IsEmpty();
}

bool FMilStrategicLogisticsPackage::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Logistikpaket konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicLogisticsPackage::FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FMilStrategicLogisticsPackage& OutPackage,
	TArray<FString>& OutErrors)
{
	FMilStrategicLogisticsPackage Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		OutErrors = {TEXT("Logistikdatei ist kein gueltiges Paket-JSON")};
		return false;
	}
	if (!Candidate.Validate(Map, Forces, OutErrors)) return false;
	OutPackage = MoveTemp(Candidate);
	return true;
}

bool FMilStrategicLogisticsPackage::SaveJsonFile(const FString& Filename, FString* OutError) const
{
	FString Json;
	if (!ToJsonString(Json, OutError)) return false;
	if (!FFileHelper::SaveStringToFile(Json, *Filename, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Logistikpaket konnte nicht geschrieben werden: %s"), *Filename);
		return false;
	}
	return true;
}

bool FMilStrategicLogisticsPackage::LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, FMilStrategicLogisticsPackage& OutPackage,
	TArray<FString>& OutErrors)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		OutErrors = {FString::Printf(TEXT("Logistikdatei nicht gelesen: %s"), *Filename)};
		return false;
	}
	return FromJsonString(Json, Map, Forces, OutPackage, OutErrors);
}

FString LexToString(EMilStrategicResourceCategory Category)
{
	switch (Category)
	{
	case EMilStrategicResourceCategory::Personnel: return TEXT("Personal");
	case EMilStrategicResourceCategory::Ammunition: return TEXT("Munition");
	case EMilStrategicResourceCategory::Fuel: return TEXT("Treibstoff");
	case EMilStrategicResourceCategory::SpareParts: return TEXT("Ersatzteile");
	case EMilStrategicResourceCategory::Medical: return TEXT("Sanitaet");
	case EMilStrategicResourceCategory::Equipment: return TEXT("Ausruestung");
	case EMilStrategicResourceCategory::Construction: return TEXT("Baumaterial");
	case EMilStrategicResourceCategory::GeneralSupply: return TEXT("Versorgung");
	default: return TEXT("Unbekannt");
	}
}
