#include "MilStrategicSimulation.h"

#include "Misc/Crc.h"

namespace
{
	int64 FindResourceAmount(const TArray<FMilStrategicResourceAmount>& Amounts, FName ResourceId)
	{
		const FMilStrategicResourceAmount* Amount = Amounts.FindByPredicate([ResourceId](const auto& Candidate)
		{
			return Candidate.ResourceId == ResourceId;
		});
		return Amount ? Amount->Quantity : 0;
	}

	bool NameLess(FName A, FName B)
	{
		return A.ToString() < B.ToString();
	}

	const FMilStrategicResolutionProfileDefinition* FindResolutionProfileForMode(
		const FMilStrategicOperationsPackage& Operations, EMilStrategicBattleResolutionMode Mode)
	{
		return Operations.ResolutionProfiles.FindByPredicate([Mode](const auto& Profile)
		{
			return Profile.Mode == Mode;
		});
	}

	const FMilStrategicBattleMapDefinition* SelectBattleMap(
		const FMilStrategicOperationsPackage& Operations, const FMilStrategicFrontSection& Section)
	{
		TArray<const FMilStrategicBattleMapDefinition*> Candidates;
		for (const FMilStrategicBattleMapDefinition& Definition : Operations.BattleMapDefinitions)
		{
			if (Definition.RegionIds.ContainsByPredicate([&Section](FName RegionId)
			{
				return Section.RegionIds.Contains(RegionId);
			})) Candidates.Add(&Definition);
		}
		Candidates.Sort([](const auto& A, const auto& B) { return NameLess(A.Id, B.Id); });
		return Candidates.IsEmpty() ? nullptr : Candidates[0];
	}
}

FMilStrategicBattlePackageRecord* FMilWorldMapSession::FindBattlePackage(FName Id)
{
	return BattlePackages.FindByPredicate([Id](const auto& Package) { return Package.Id == Id; });
}

const FMilStrategicBattlePackageRecord* FMilWorldMapSession::FindBattlePackage(FName Id) const
{
	return BattlePackages.FindByPredicate([Id](const auto& Package) { return Package.Id == Id; });
}

bool FMilWorldMapSession::MaterializeBattlePackage(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, FName EngagementId,
	int32 ExpectedEngagementRevision, const FString& Reason,
	FMilStrategicBattlePackageRecord& OutPackage, FString* OutError)
{
	OutPackage = FMilStrategicBattlePackageRecord();
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	const FString TrimmedReason = Reason.TrimStartAndEnd();
	if (TrimmedReason.IsEmpty()) return Fail(TEXT("Battle-Package benoetigt eine Begruendung"));
	TArray<FString> PackageErrors;
	if (!Operations.Validate(Map, Forces, Politics, Logistics, UnitValues, PackageErrors))
		return Fail(FString::Join(PackageErrors, TEXT("; ")));
	if (Operations.PackageId != OperationsPackageId
		|| (Operations.PackageRevision != OperationsPackageRevision
			&& !Operations.CompatiblePackageRevisions.Contains(OperationsPackageRevision)))
		return Fail(TEXT("Session und Operationspaket sind nicht kompatibel gebunden"));

	const FMilStrategicEngagement* Engagement = FindEngagement(EngagementId);
	if (!Engagement) return Fail(TEXT("Unbekanntes strategisches Gefecht"));
	if (Engagement->Revision != ExpectedEngagementRevision)
		return Fail(TEXT("Gefecht besitzt nicht die erwartete Revision"));
	if (Engagement->Status != EMilStrategicEngagementStatus::Resolving)
		return Fail(TEXT("Battle-Package darf nur fuer ein entschiedenes Gefecht materialisiert werden"));
	if (const FMilStrategicBattlePackageRecord* Existing = BattlePackages.FindByPredicate(
		[EngagementId](const auto& Package) { return Package.EngagementId == EngagementId && Package.bActive; }))
	{
		if (Existing->SourceEngagementRevision != ExpectedEngagementRevision
			|| Existing->ContentHash != Existing->ComputeContentHash())
			return Fail(TEXT("Vorhandenes Battle-Package passt nicht mehr zur Gefechtsrevision"));
		OutPackage = *Existing;
		return true;
	}
	const FMilStrategicFrontSection* Section = FrontSections.FindByPredicate(
		[Engagement](const auto& Candidate) { return Candidate.Id == Engagement->SectionId; });
	if (!Section || Section->Revision != Engagement->SourceSectionRevision)
		return Fail(TEXT("Frontabschnitt wurde seit der Gefechtsentscheidung veraendert"));
	const FMilStrategicResolutionProfileDefinition* Profile =
		FindResolutionProfileForMode(Operations, Engagement->ResolutionMode);
	if (!Profile) return Fail(TEXT("Kein Aufloesungsprofil fuer den gewaehlten Modus"));
	const FMilStrategicBattleMapDefinition* BattleMap = SelectBattleMap(Operations, *Section);
	if (!BattleMap) return Fail(TEXT("Keine Gefechtskartenzuordnung fuer die betroffenen Regionen"));

	for (const FMilStrategicBattlePackageRecord& Package : BattlePackages)
	{
		if (!Package.bActive) continue;
		for (const FMilStrategicBattleFormationSnapshot& Snapshot : Package.Formations)
		{
			if (Engagement->FormationIds.Contains(Snapshot.FormationId))
				return Fail(FString::Printf(TEXT("Verband ist bereits in Battle-Package %s gebunden"),
					*Package.Id.ToString()));
		}
	}

	FMilWorldMapSession Candidate = *this;
	FMilStrategicBattlePackageRecord Package;
	Package.Id = FName(*(TEXT("battle-package:") + EngagementId.ToString()));
	Package.EngagementId = EngagementId;
	Package.SideAActorId = Engagement->SideAActorId;
	Package.SideBActorId = Engagement->SideBActorId;
	Package.InitiatorActorId = Engagement->InitiatorActorId;
	Package.SourceSessionRevision = FormatVersion;
	Package.SourceEngagementRevision = Engagement->Revision;
	Package.SourceSectionRevision = Section->Revision;
	const FMilFrontLine* SourceFront = FrontLines.FindByPredicate(
		[Section](const auto& Front) { return Front.Id == Section->FrontId; });
	if (!SourceFront) return Fail(TEXT("Front des Gefechtsabschnitts fehlt"));
	Package.SourceFrontRevision = SourceFront->Revision;
	Package.MapPackageRevision = MapPackageRevision;
	Package.ForcePackageRevision = ForcePackageRevision;
	Package.PoliticsPackageRevision = PoliticsPackageRevision;
	Package.LogisticsPackageRevision = LogisticsPackageRevision;
	Package.UnitValuesPackageRevision = UnitValuesPackageRevision;
	Package.OperationsPackageRevision = Operations.PackageRevision;
	Package.ResolutionMode = Engagement->ResolutionMode;
	Package.ResolutionProfileId = Profile->Id;
	Package.BattleMapId = BattleMap->Id;
	Package.MapAssetPath = BattleMap->MapAssetPath;
	Package.SectionId = Section->Id;
	Package.Center = Engagement->Center;
	Package.RadiusKm = Engagement->RadiusKm;
	Package.RegionIds = Section->RegionIds;
	Package.InfrastructureNodeIds = Section->InfrastructureNodeIds;
	Package.SourceOrderIds = Engagement->SourceOrderIds;
	Package.CreatedAt = CurrentTime;
	Package.RandomSeed = static_cast<int32>(FCrc::StrCrc32(
		*FString::Printf(TEXT("%s|%d|%s"), *EngagementId.ToString(), Engagement->Revision,
			*Operations.PackageRevision)) & 0x7fffffff);

	Package.RegionIds.Sort(NameLess);
	Package.InfrastructureNodeIds.Sort(NameLess);
	Package.SourceOrderIds.Sort(NameLess);
	for (FName OrderId : Package.SourceOrderIds)
	{
		const FMilStrategicOperationOrder* Order = FindOperationOrder(OrderId);
		if (!Order) return Fail(TEXT("Quellauftrag des Gefechts fehlt"));
		Package.SourceOrders.Add(*Order);
	}

	TArray<FName> FormationIds = Engagement->FormationIds;
	FormationIds.Sort(NameLess);
	for (FName FormationId : FormationIds)
	{
		const FMilStrategicFormation* Formation = FindFormation(FormationId);
		const FMilStrategicFormationSupplyState* Supply = FindFormationSupply(FormationId);
		if (!Formation || !Supply || !Supply->Inventory.bAmountsKnown)
			return Fail(FString::Printf(TEXT("Verband %s besitzt keinen vollstaendigen Gefechtsbestand"),
				*FormationId.ToString()));
		const FMilStrategicActorState* ActorState = ActorStates.FindByPredicate(
			[Formation](const auto& State) { return State.ActorId == Formation->ActorId; });
		if (!ActorState) return Fail(TEXT("Verband besitzt keinen autoritativen Akteurszustand"));

		FMilStrategicBattleFormationSnapshot& Snapshot = Package.Formations.AddDefaulted_GetRef();
		Snapshot.FormationId = FormationId;
		Snapshot.ActorId = Formation->ActorId;
		Snapshot.FormationDefinitionId = Formation->FormationDefinitionId;
		Snapshot.StructureDefinitionId = Formation->StructureDefinitionId;
		Snapshot.OperationalParentFormationId = Formation->OperationalParentFormationId;
		Snapshot.Position = Formation->Position;
		Snapshot.Supply = *Supply;
		Snapshot.SourceFormationRevision = Formation->Condition.Revision;
		for (const FMilStrategicPersonnelCategoryState& State : Formation->Condition.PersonnelCategories)
		{
			FMilStrategicBattlePersonnelSnapshot& Value = Snapshot.Personnel.AddDefaulted_GetRef();
			Value.CategoryId = State.CategoryId;
			Value.Assigned = State.Assigned;
			Value.Deployable = State.Deployable;
			Value.Wounded = State.Wounded;
			Value.Unavailable = State.Unavailable;
			Value.SourceRevision = State.Revision;
		}
		for (const FMilStrategicEquipmentSystemState& State : Formation->Condition.EquipmentSystems)
		{
			FMilStrategicBattleSystemSnapshot& Value = Snapshot.Systems.AddDefaulted_GetRef();
			Value.SystemId = State.SystemId;
			Value.Present = State.Present;
			Value.Operational = State.Operational;
			Value.Damaged = State.Damaged;
			Value.InMaintenance = State.InMaintenance;
			Value.SourceRevision = State.Revision;
		}
		FMilStrategicCapabilityResult Capabilities;
		FMilStrategicReadinessResult Readiness;
		FString DerivationError;
		if (!DeriveCapabilities(UnitValues, FormationId, Capabilities, &DerivationError)
			|| !DeriveReadiness(Logistics, UnitValues, FormationId, Readiness, &DerivationError))
			return Fail(DerivationError.IsEmpty() ? TEXT("Gefechtswerte konnten nicht abgeleitet werden") : DerivationError);
		Snapshot.DerivedReadiness = Readiness.Value;
		Snapshot.bReadinessKnown = Readiness.bValueKnown;
		for (const FMilStrategicCapabilityValue& Value : Capabilities.Values)
		{
			FMilStrategicBattleCapabilitySnapshot& BattleValue = Snapshot.Capabilities.AddDefaulted_GetRef();
			BattleValue.Dimension = Value.Dimension;
			BattleValue.BaseValue = Value.Value;
			const FMilStrategicAdjustedCapabilityValue* Adjusted = Readiness.AdjustedCapabilities.FindByPredicate(
				[&Value](const auto& CandidateValue) { return CandidateValue.Dimension == Value.Dimension; });
			BattleValue.AdjustedValue = Adjusted ? Adjusted->AdjustedValue : Value.Value;
			BattleValue.bKnown = Adjusted ? Adjusted->bModifierKnown : true;
		}

		if (Formation->ActorId == Engagement->SideAActorId)
			Package.SideBKnownEnemyFormationIds.Add(FormationId);
		else if (Formation->ActorId == Engagement->SideBActorId)
			Package.SideAKnownEnemyFormationIds.Add(FormationId);
		else return Fail(TEXT("Gefecht enthaelt Verband ausserhalb seiner beiden Seiten"));

		for (const FMilStrategicResourceAmount& Amount : Supply->Inventory.Amounts)
		{
			const int64 Available = Amount.Quantity
				- FindResourceAmount(Supply->Inventory.ReservedAmounts, Amount.ResourceId);
			if (Available <= 0) continue;
			const int64 MaximumConsumption = FMath::Clamp<int64>(
				FMath::FloorToInt64(static_cast<double>(Available) * Operations.BattleResourceReserveFraction),
				1, Available);
			if (!Candidate.ReserveResource(Forces, Logistics, Formation->ActorId, ActorState->ControlMode,
				EMilStrategicResourceContainerType::Formation, FormationId, Amount.ResourceId,
				MaximumConsumption, TrimmedReason, OutError)) return false;
			FMilStrategicBattleResourceReservation& Reservation =
				Package.ResourceReservations.AddDefaulted_GetRef();
			Reservation.FormationId = FormationId;
			Reservation.ResourceId = Amount.ResourceId;
			Reservation.MaximumConsumption = MaximumConsumption;
			Reservation.SourceInventoryRevision = Supply->Inventory.Revision;
		}
	}
	Package.SideAKnownEnemyFormationIds.Sort(NameLess);
	Package.SideBKnownEnemyFormationIds.Sort(NameLess);
	if (Package.ResourceReservations.IsEmpty())
		return Fail(TEXT("Battle-Package konnte keine Gefechtsressourcen reservieren"));
	Package.ContentHash = Package.ComputeContentHash();
	if (Package.ContentHash.Len() != 64) return Fail(TEXT("Battle-Package-Hash konnte nicht erzeugt werden"));
	Candidate.BattlePackages.Add(Package);
	*this = MoveTemp(Candidate);
	OutPackage = Package;
	return true;
}

bool FMilWorldMapSession::BuildBattleTransitionRequest(FName BattlePackageId,
	FMilStrategicBattleTransitionRequest& OutRequest, FString* OutError) const
{
	OutRequest = FMilStrategicBattleTransitionRequest();
	const FMilStrategicBattlePackageRecord* Package = FindBattlePackage(BattlePackageId);
	if (!Package || !Package->bActive)
	{
		if (OutError) *OutError = TEXT("Kein aktives Battle-Package fuer den Uebergang");
		return false;
	}
	if (Package->ContentHash != Package->ComputeContentHash())
	{
		if (OutError) *OutError = TEXT("Battle-Package wurde nach der Materialisierung veraendert");
		return false;
	}
	FString Json;
	FMilStrategicBattlePackageRecord RoundTrip;
	if (!Package->ToJsonString(Json, OutError)
		|| !FMilStrategicBattlePackageRecord::FromJsonString(Json, RoundTrip, OutError)
		|| RoundTrip.ContentHash != Package->ContentHash)
	{
		if (OutError && OutError->IsEmpty()) *OutError = TEXT("Battle-Package-Roundtrip fehlgeschlagen");
		return false;
	}
	OutRequest.BattlePackageId = Package->Id;
	OutRequest.BattlePackageHash = Package->ContentHash;
	OutRequest.ResolutionMode = Package->ResolutionMode;
	OutRequest.ResolutionProfileId = Package->ResolutionProfileId;
	OutRequest.BattleMapId = Package->BattleMapId;
	OutRequest.MapAssetPath = Package->MapAssetPath;
	OutRequest.bRequiresLevelLoad = Package->ResolutionMode != EMilStrategicBattleResolutionMode::Aggregated;
	return true;
}
