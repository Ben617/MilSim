#include "MilStrategicUnitValues.h"

#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"

namespace
{
	bool HasStableUnitValuesId(FName Id)
	{
		return !Id.IsNone() && Id.ToString().Contains(TEXT(":"));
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
