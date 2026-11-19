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

	uint32 RotateRight(uint32 Value, uint32 Bits)
	{
		return (Value >> Bits) | (Value << (32u - Bits));
	}

	FString ComputeSha256(const uint8* Data, int32 Length)
	{
		static constexpr uint32 Constants[64] = {
			0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
			0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
			0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
			0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
			0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
			0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
			0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
			0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
			0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
			0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
			0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
		uint32 State[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
			0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
		TArray<uint8> Message;
		Message.Append(Data, Length);
		const uint64 BitLength = static_cast<uint64>(Length) * 8u;
		Message.Add(0x80u);
		while ((Message.Num() % 64) != 56) Message.Add(0u);
		for (int32 Shift = 56; Shift >= 0; Shift -= 8)
			Message.Add(static_cast<uint8>((BitLength >> Shift) & 0xffu));
		for (int32 Offset = 0; Offset < Message.Num(); Offset += 64)
		{
			uint32 Words[64] = {};
			for (int32 Index = 0; Index < 16; ++Index)
			{
				const int32 Byte = Offset + Index * 4;
				Words[Index] = (static_cast<uint32>(Message[Byte]) << 24)
					| (static_cast<uint32>(Message[Byte + 1]) << 16)
					| (static_cast<uint32>(Message[Byte + 2]) << 8)
					| static_cast<uint32>(Message[Byte + 3]);
			}
			for (int32 Index = 16; Index < 64; ++Index)
			{
				const uint32 S0 = RotateRight(Words[Index - 15], 7) ^ RotateRight(Words[Index - 15], 18)
					^ (Words[Index - 15] >> 3);
				const uint32 S1 = RotateRight(Words[Index - 2], 17) ^ RotateRight(Words[Index - 2], 19)
					^ (Words[Index - 2] >> 10);
				Words[Index] = Words[Index - 16] + S0 + Words[Index - 7] + S1;
			}
			uint32 A = State[0], B = State[1], C = State[2], D = State[3];
			uint32 E = State[4], F = State[5], G = State[6], H = State[7];
			for (int32 Index = 0; Index < 64; ++Index)
			{
				const uint32 BigS1 = RotateRight(E, 6) ^ RotateRight(E, 11) ^ RotateRight(E, 25);
				const uint32 Choice = (E & F) ^ ((~E) & G);
				const uint32 Temp1 = H + BigS1 + Choice + Constants[Index] + Words[Index];
				const uint32 BigS0 = RotateRight(A, 2) ^ RotateRight(A, 13) ^ RotateRight(A, 22);
				const uint32 Majority = (A & B) ^ (A & C) ^ (B & C);
				const uint32 Temp2 = BigS0 + Majority;
				H = G; G = F; F = E; E = D + Temp1;
				D = C; C = B; B = A; A = Temp1 + Temp2;
			}
			State[0] += A; State[1] += B; State[2] += C; State[3] += D;
			State[4] += E; State[5] += F; State[6] += G; State[7] += H;
		}
		FString Result;
		Result.Reserve(64);
		for (uint32 Word : State) Result += FString::Printf(TEXT("%08x"), Word);
		return Result;
	}
}

FString FMilStrategicBattlePackageRecord::ComputeContentHash() const
{
	FMilStrategicBattlePackageRecord Canonical = *this;
	Canonical.ContentHash.Reset();
	// Runtime lifecycle state is not part of the immutable materialized manifest.
	Canonical.bActive = true;
	FString Json;
	if (!FJsonObjectConverter::UStructToJsonObjectString(Canonical, Json, 0, 0, 0, nullptr, true)) return FString();
	FTCHARToUTF8 Utf8(*Json);
	return ComputeSha256(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

bool FMilStrategicBattlePackageRecord::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Battle-Package konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicBattlePackageRecord::FromJsonString(const FString& Json,
	FMilStrategicBattlePackageRecord& OutPackage, FString* OutError)
{
	FMilStrategicBattlePackageRecord Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		if (OutError) *OutError = TEXT("Battle-Package-JSON ist ungueltig");
		return false;
	}
	if (Candidate.ContentHash.Len() != 64 || Candidate.ContentHash != Candidate.ComputeContentHash())
	{
		if (OutError) *OutError = TEXT("Battle-Package-JSON besitzt keinen gueltigen Inhaltshash");
		return false;
	}
	OutPackage = MoveTemp(Candidate);
	return true;
}

FString FMilStrategicBattleReportRecord::ComputeContentHash() const
{
	FMilStrategicBattleReportRecord Canonical = *this;
	Canonical.ContentHash.Reset();
	Canonical.bApplied = false;
	Canonical.AppliedAt = FDateTime();
	FString Json;
	if (!FJsonObjectConverter::UStructToJsonObjectString(Canonical, Json, 0, 0, 0, nullptr, true)) return FString();
	FTCHARToUTF8 Utf8(*Json);
	return ComputeSha256(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
}

bool FMilStrategicBattleReportRecord::ToJsonString(FString& OutJson, FString* OutError) const
{
	if (!FJsonObjectConverter::UStructToJsonObjectString(*this, OutJson, 0, 0, 0, nullptr, true))
	{
		if (OutError) *OutError = TEXT("Gefechtsbericht konnte nicht in JSON umgewandelt werden");
		return false;
	}
	return true;
}

bool FMilStrategicBattleReportRecord::FromJsonString(const FString& Json,
	FMilStrategicBattleReportRecord& OutReport, FString* OutError)
{
	FMilStrategicBattleReportRecord Candidate;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Json, &Candidate, 0, 0, true))
	{
		if (OutError) *OutError = TEXT("Gefechtsbericht-JSON ist ungueltig");
		return false;
	}
	if (Candidate.ContentHash.Len() != 64 || Candidate.ContentHash != Candidate.ComputeContentHash())
	{
		if (OutError) *OutError = TEXT("Gefechtsbericht-JSON besitzt keinen gueltigen Inhaltshash");
		return false;
	}
	OutReport = MoveTemp(Candidate);
	return true;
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

const FMilStrategicBattlePhaseDefinition* FMilStrategicOperationsPackage::FindBattlePhase(
	EMilStrategicBattlePhase Phase) const
{
	return BattlePhaseDefinitions.FindByPredicate([Phase](const auto& Definition)
	{
		return Definition.Phase == Phase;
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
		|| !FMath::IsFinite(EscalationThreshold) || EscalationThreshold < 0.0 || EscalationThreshold > 1.0
		|| !FMath::IsFinite(BattleResourceReserveFraction) || BattleResourceReserveFraction <= 0.0
		|| BattleResourceReserveFraction > 1.0)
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

	TSet<EMilStrategicBattlePhase> DefinedPhases;
	for (const FMilStrategicBattlePhaseDefinition& Definition : BattlePhaseDefinitions)
	{
		TSet<EMilStrategicCapabilityDimension> Dimensions;
		double WeightSum = 0.0;
		bool bWeightsValid = !Definition.CapabilityWeights.IsEmpty();
		for (const FMilStrategicBattleCapabilityWeight& Weight : Definition.CapabilityWeights)
		{
			bWeightsValid &= !Dimensions.Contains(Weight.Dimension) && FMath::IsFinite(Weight.Weight)
				&& Weight.Weight > 0.0;
			Dimensions.Add(Weight.Dimension);
			WeightSum += Weight.Weight;
		}
		if (DefinedPhases.Contains(Definition.Phase) || !bWeightsValid || WeightSum <= 0.0
			|| !FMath::IsFinite(Definition.PersonnelExposure) || Definition.PersonnelExposure < 0.0
			|| Definition.PersonnelExposure > 0.25 || !FMath::IsFinite(Definition.SystemExposure)
			|| Definition.SystemExposure < 0.0 || Definition.SystemExposure > 0.25
			|| !FMath::IsFinite(Definition.ResourceUseFraction) || Definition.ResourceUseFraction < 0.0
			|| Definition.ResourceUseFraction > 1.0 || !FMath::IsFinite(Definition.RandomVariance)
			|| Definition.RandomVariance < 0.0 || Definition.RandomVariance > 0.5
			|| Definition.Explanation.TrimStartAndEnd().IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Gefechtsphasendefinition: %d"),
				static_cast<int32>(Definition.Phase)));
		}
		DefinedPhases.Add(Definition.Phase);
	}
	if (DefinedPhases.Num() != 6)
		OutErrors.Add(TEXT("Operationspaket benoetigt genau sechs Gefechtsphasendefinitionen"));
	for (const FMilStrategicResolutionProfileDefinition& Profile : ResolutionProfiles)
	{
		for (EMilStrategicBattlePhase Phase : Profile.Phases)
			if (!DefinedPhases.Contains(Phase)) OutErrors.Add(TEXT("Aufloesungsprofil referenziert undefinierte Phase"));
	}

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
