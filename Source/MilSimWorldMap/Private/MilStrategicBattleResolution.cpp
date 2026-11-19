#include "MilStrategicSimulation.h"

namespace
{
	FString PhaseName(EMilStrategicBattlePhase Phase)
	{
		const UEnum* Enum = StaticEnum<EMilStrategicBattlePhase>();
		return Enum ? Enum->GetNameStringByValue(static_cast<int64>(Phase)) : TEXT("Unknown");
	}

	double CapabilityValue(const FMilStrategicBattleFormationSnapshot& Formation,
		EMilStrategicCapabilityDimension Dimension)
	{
		const FMilStrategicBattleCapabilitySnapshot* Capability = Formation.Capabilities.FindByPredicate(
			[Dimension](const auto& Candidate) { return Candidate.Dimension == Dimension; });
		return Capability ? (Capability->bKnown ? Capability->AdjustedValue : Capability->BaseValue) : 0.0;
	}

	double SideCapability(const FMilStrategicBattlePackageRecord& Package, FName ActorId,
		EMilStrategicCapabilityDimension Dimension)
	{
		double Sum = 0.0;
		for (const FMilStrategicBattleFormationSnapshot& Formation : Package.Formations)
			if (Formation.ActorId == ActorId) Sum += CapabilityValue(Formation, Dimension);
		return Sum;
	}

	int32 TotalDeployable(const FMilStrategicBattleFormationSnapshot& Formation)
	{
		int32 Total = 0;
		for (const FMilStrategicBattlePersonnelSnapshot& Personnel : Formation.Personnel)
			Total += Personnel.Deployable;
		return Total;
	}

	FString EffectKey(FName FormationId, FName DetailId)
	{
		return FormationId.ToString() + TEXT("|") + DetailId.ToString();
	}
}

FMilStrategicBattleReportRecord* FMilWorldMapSession::FindBattleReport(FName Id)
{
	return BattleReports.FindByPredicate([Id](const auto& Report) { return Report.Id == Id; });
}

const FMilStrategicBattleReportRecord* FMilWorldMapSession::FindBattleReport(FName Id) const
{
	return BattleReports.FindByPredicate([Id](const auto& Report) { return Report.Id == Id; });
}

bool FMilWorldMapSession::ImportBattleReport(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics,
	const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations,
	const FMilStrategicBattleReportRecord& Report, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	const FMilStrategicBattlePackageRecord* Package = FindBattlePackage(Report.BattlePackageId);
	if (!Package || !Package->bActive)
		return Fail(TEXT("Kein aktives Battle-Package fuer den externen Gefechtsbericht"));
	if (Report.Id.IsNone() || Report.bApplied || Report.AppliedAt.GetTicks() > 0
		|| Report.ContentHash.Len() != 64 || Report.ContentHash != Report.ComputeContentHash()
		|| Report.BattlePackageHash != Package->ContentHash
		|| Report.ResolutionMode != Package->ResolutionMode
		|| Report.RandomSeed != Package->RandomSeed)
		return Fail(TEXT("Externer Gefechtsbericht passt nicht unveraenderlich zum Battle-Package"));
	if (const FMilStrategicBattleReportRecord* Existing = BattleReports.FindByPredicate(
		[&Report](const auto& Candidate) { return Candidate.BattlePackageId == Report.BattlePackageId; }))
	{
		return Existing->Id == Report.Id && Existing->ContentHash == Report.ContentHash
			? true : Fail(TEXT("Battle-Package besitzt bereits einen anderen Gefechtsbericht"));
	}
	FMilWorldMapSession Candidate = *this;
	Candidate.BattleReports.Add(Report);
	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
		return Fail(FString::Printf(TEXT("Externer Gefechtsbericht verletzt Sessioninvarianten: %s"),
			*FString::Join(Errors, TEXT("; "))));
	*this = MoveTemp(Candidate);
	return true;
}

bool FMilWorldMapSession::ResolveBattlePackage(const FMilStrategicOperationsPackage& Operations,
	FName BattlePackageId, FMilStrategicBattleReportRecord& OutReport, FString* OutError)
{
	OutReport = FMilStrategicBattleReportRecord();
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	const FMilStrategicBattlePackageRecord* Package = FindBattlePackage(BattlePackageId);
	if (!Package || !Package->bActive) return Fail(TEXT("Kein aktives Battle-Package fuer die Aufloesung"));
	if (Package->ContentHash != Package->ComputeContentHash())
		return Fail(TEXT("Battle-Package wurde nach der Materialisierung veraendert"));
	if (Package->OperationsPackageRevision != Operations.PackageRevision
		&& !Operations.CompatiblePackageRevisions.Contains(Package->OperationsPackageRevision))
		return Fail(TEXT("Battle-Package und Operationsregeln sind nicht kompatibel"));
	if (Package->ResolutionMode == EMilStrategicBattleResolutionMode::TacticalPlayer)
		return Fail(TEXT("Interaktives taktisches Gefecht muss einen externen Bericht liefern"));
	const FMilStrategicResolutionProfileDefinition* Profile =
		Operations.FindResolutionProfile(Package->ResolutionProfileId);
	if (!Profile || Profile->Mode != Package->ResolutionMode)
		return Fail(TEXT("Battle-Package besitzt kein passendes Aufloesungsprofil"));
	if (const FMilStrategicBattleReportRecord* Existing = BattleReports.FindByPredicate(
		[BattlePackageId](const auto& Report) { return Report.BattlePackageId == BattlePackageId; }))
	{
		if (Existing->BattlePackageHash != Package->ContentHash
			|| Existing->ContentHash != Existing->ComputeContentHash())
			return Fail(TEXT("Vorhandener Gefechtsbericht passt nicht mehr zum Battle-Package"));
		OutReport = *Existing;
		return true;
	}

	FMilStrategicBattleReportRecord Report;
	Report.Id = FName(*(TEXT("battle-report:") + BattlePackageId.ToString()));
	Report.BattlePackageId = BattlePackageId;
	Report.BattlePackageHash = Package->ContentHash;
	Report.ResolutionMode = Package->ResolutionMode;
	Report.RandomSeed = Package->RandomSeed;
	Report.CreatedAt = Package->CreatedAt + FTimespan::FromHours(6.0);
	FRandomStream Random(Package->RandomSeed);

	TMap<FName, int32> OutcomeIndices;
	TMap<FString, int32> RemainingPersonnel;
	TMap<FString, int32> RemainingSystems;
	TMap<FString, int64> RemainingResources;
	TMap<FString, int32> PersonnelEffectIndices;
	TMap<FString, int32> SystemEffectIndices;
	TMap<FString, int32> ResourceEffectIndices;
	for (const FMilStrategicBattleFormationSnapshot& Formation : Package->Formations)
	{
		const int32 OutcomeIndex = Report.FormationOutcomes.AddDefaulted();
		OutcomeIndices.Add(Formation.FormationId, OutcomeIndex);
		FMilStrategicBattleFormationOutcome& Outcome = Report.FormationOutcomes[OutcomeIndex];
		Outcome.FormationId = Formation.FormationId;
		for (const FMilStrategicBattlePersonnelSnapshot& Personnel : Formation.Personnel)
		{
			const int32 Index = Outcome.Personnel.AddDefaulted();
			Outcome.Personnel[Index].CategoryId = Personnel.CategoryId;
			const FString Key = EffectKey(Formation.FormationId, Personnel.CategoryId);
			PersonnelEffectIndices.Add(Key, Index);
			RemainingPersonnel.Add(Key, Personnel.Deployable);
		}
		for (const FMilStrategicBattleSystemSnapshot& System : Formation.Systems)
		{
			const int32 Index = Outcome.Systems.AddDefaulted();
			Outcome.Systems[Index].SystemId = System.SystemId;
			const FString Key = EffectKey(Formation.FormationId, System.SystemId);
			SystemEffectIndices.Add(Key, Index);
			RemainingSystems.Add(Key, System.Operational);
		}
	}
	for (const FMilStrategicBattleResourceReservation& Reservation : Package->ResourceReservations)
	{
		const int32* OutcomeIndex = OutcomeIndices.Find(Reservation.FormationId);
		if (!OutcomeIndex) return Fail(TEXT("Ressourcenreservierung ohne Formation im Manifest"));
		FMilStrategicBattleFormationOutcome& Outcome = Report.FormationOutcomes[*OutcomeIndex];
		const int32 Index = Outcome.Resources.AddDefaulted();
		Outcome.Resources[Index].ResourceId = Reservation.ResourceId;
		const FString Key = EffectKey(Reservation.FormationId, Reservation.ResourceId);
		ResourceEffectIndices.Add(Key, Index);
		RemainingResources.Add(Key, Reservation.MaximumConsumption);
	}

	double ManeuverShare = 0.5;
	double ExposureSum = 0.0;
	for (EMilStrategicBattlePhase Phase : Profile->Phases)
	{
		const FMilStrategicBattlePhaseDefinition* Definition = Operations.FindBattlePhase(Phase);
		if (!Definition) return Fail(TEXT("Aufloesungsprofil referenziert eine fehlende Phasendefinition"));
		FMilStrategicBattlePhaseResult& PhaseResult = Report.Phases.AddDefaulted_GetRef();
		PhaseResult.Phase = Phase;
		PhaseResult.RandomFactor = 1.0 + Random.FRandRange(-Definition->RandomVariance,
			Definition->RandomVariance);
		double WeightedShare = 0.0;
		double WeightSum = 0.0;
		for (const FMilStrategicBattleCapabilityWeight& Weight : Definition->CapabilityWeights)
		{
			FMilStrategicBattlePhaseDimensionResult& Dimension =
				PhaseResult.Dimensions.AddDefaulted_GetRef();
			Dimension.Dimension = Weight.Dimension;
			Dimension.Weight = Weight.Weight;
			Dimension.SideAValue = SideCapability(*Package, Package->SideAActorId, Weight.Dimension);
			Dimension.SideBValue = SideCapability(*Package, Package->SideBActorId, Weight.Dimension);
			const double Total = Dimension.SideAValue + Dimension.SideBValue;
			Dimension.SideAShare = Total > UE_DOUBLE_SMALL_NUMBER ? Dimension.SideAValue / Total : 0.5;
			Dimension.Explanation = FString::Printf(TEXT("A %.3f / B %.3f; Gewicht %.2f"),
				Dimension.SideAValue, Dimension.SideBValue, Dimension.Weight);
			WeightedShare += Dimension.SideAShare * Dimension.Weight;
			WeightSum += Dimension.Weight;
		}
		const double BaseShare = WeightSum > 0.0 ? WeightedShare / WeightSum : 0.5;
		const double AdjustedA = BaseShare * PhaseResult.RandomFactor;
		const double AdjustedB = 1.0 - BaseShare;
		PhaseResult.SideAPhaseShare = AdjustedA + AdjustedB > UE_DOUBLE_SMALL_NUMBER
			? FMath::Clamp(AdjustedA / (AdjustedA + AdjustedB), 0.0, 1.0) : 0.5;
		if (Phase == EMilStrategicBattlePhase::Maneuver) ManeuverShare = PhaseResult.SideAPhaseShare;
		ExposureSum += Definition->PersonnelExposure;
		const double SideAPressure = FMath::Clamp((1.0 - PhaseResult.SideAPhaseShare) * 2.0, 0.25, 1.75);
		const double SideBPressure = FMath::Clamp(PhaseResult.SideAPhaseShare * 2.0, 0.25, 1.75);

		for (const FMilStrategicBattleFormationSnapshot& Formation : Package->Formations)
		{
			const bool bSideA = Formation.ActorId == Package->SideAActorId;
			const double Pressure = bSideA ? SideAPressure : SideBPressure;
			FMilStrategicBattleFormationOutcome& Outcome =
				Report.FormationOutcomes[OutcomeIndices.FindChecked(Formation.FormationId)];
			for (const FMilStrategicBattlePersonnelSnapshot& Personnel : Formation.Personnel)
			{
				const FString Key = EffectKey(Formation.FormationId, Personnel.CategoryId);
				int32& Remaining = RemainingPersonnel.FindChecked(Key);
				const int32 Effects = FMath::Clamp(FMath::RoundToInt(
					static_cast<double>(Remaining) * Definition->PersonnelExposure * Pressure), 0, Remaining);
				Remaining -= Effects;
				FMilStrategicBattlePersonnelEffect& Effect =
					Outcome.Personnel[PersonnelEffectIndices.FindChecked(Key)];
				const double CapturedShare = Phase == EMilStrategicBattlePhase::Withdrawal ? 0.2 : 0.05;
				const int32 Killed = FMath::FloorToInt(static_cast<double>(Effects) * 0.25);
				const int32 Wounded = FMath::FloorToInt(static_cast<double>(Effects) * 0.55);
				const int32 Captured = FMath::FloorToInt(static_cast<double>(Effects) * CapturedShare);
				const int32 Missing = Effects - Killed - Wounded - Captured;
				Effect.Killed += Killed;
				Effect.Wounded += Wounded;
				Effect.Captured += Captured;
				Effect.Missing += Missing;
				if (bSideA) PhaseResult.SideAPersonnelEffects += Effects;
				else PhaseResult.SideBPersonnelEffects += Effects;
			}
			for (const FMilStrategicBattleSystemSnapshot& System : Formation.Systems)
			{
				const FString Key = EffectKey(Formation.FormationId, System.SystemId);
				int32& Remaining = RemainingSystems.FindChecked(Key);
				const int32 Effects = FMath::Clamp(FMath::RoundToInt(
					static_cast<double>(Remaining) * Definition->SystemExposure * Pressure), 0, Remaining);
				Remaining -= Effects;
				FMilStrategicBattleSystemEffect& Effect = Outcome.Systems[SystemEffectIndices.FindChecked(Key)];
				const int32 Destroyed = FMath::FloorToInt(static_cast<double>(Effects) * 0.4);
				Effect.Destroyed += Destroyed;
				Effect.Damaged += Effects - Destroyed;
				if (bSideA) PhaseResult.SideASystemEffects += Effects;
				else PhaseResult.SideBSystemEffects += Effects;
			}
		}
		for (const FMilStrategicBattleResourceReservation& Reservation : Package->ResourceReservations)
		{
			const FMilStrategicBattleFormationSnapshot* Formation = Package->Formations.FindByPredicate(
				[&Reservation](const auto& Candidate) { return Candidate.FormationId == Reservation.FormationId; });
			if (!Formation) return Fail(TEXT("Ressourcenreservierung verweist auf fehlenden Verband"));
			const bool bSideA = Formation->ActorId == Package->SideAActorId;
			const double Pressure = bSideA ? SideAPressure : SideBPressure;
			const FString Key = EffectKey(Reservation.FormationId, Reservation.ResourceId);
			int64& Remaining = RemainingResources.FindChecked(Key);
			const int64 Desired = FMath::RoundToInt64(static_cast<double>(Reservation.MaximumConsumption)
				* Definition->ResourceUseFraction * FMath::Clamp(0.5 + Pressure * 0.35, 0.5, 1.0));
			const int64 Consumed = FMath::Clamp<int64>(Desired, 0, Remaining);
			Remaining -= Consumed;
			FMilStrategicBattleFormationOutcome& Outcome =
				Report.FormationOutcomes[OutcomeIndices.FindChecked(Reservation.FormationId)];
			Outcome.Resources[ResourceEffectIndices.FindChecked(Key)].Consumed += Consumed;
		}
		PhaseResult.Explanation = FString::Printf(TEXT("%s A-Anteil %.3f; Zufallsfaktor %.3f. %s"),
			*PhaseName(Phase), PhaseResult.SideAPhaseShare, PhaseResult.RandomFactor,
			*Definition->Explanation);
	}

	Report.TerritorialShiftKm = FMath::Clamp((ManeuverShare - 0.5) * 2.0 * Package->RadiusKm,
		-Package->RadiusKm, Package->RadiusKm);
	const bool bInitiatorIsA = Package->InitiatorActorId == Package->SideAActorId;
	const double InitiatorShift = bInitiatorIsA ? Report.TerritorialShiftKm : -Report.TerritorialShiftKm;
	const double DecisiveThreshold = FMath::Max(0.25, Package->RadiusKm * 0.15);
	if (InitiatorShift > DecisiveThreshold) Report.EndReason = EMilStrategicBattleEndReason::ObjectiveSecured;
	else if (InitiatorShift < -DecisiveThreshold) Report.EndReason = EMilStrategicBattleEndReason::AttackerRepulsed;
	else Report.EndReason = ExposureSum > 0.04 ? EMilStrategicBattleEndReason::Exhaustion
		: EMilStrategicBattleEndReason::Stalemate;

	for (const FMilStrategicBattleFormationSnapshot& Formation : Package->Formations)
	{
		FMilStrategicBattleFormationOutcome& Outcome =
			Report.FormationOutcomes[OutcomeIndices.FindChecked(Formation.FormationId)];
		int32 PersonnelEffects = 0;
		for (const FMilStrategicBattlePersonnelEffect& Effect : Outcome.Personnel)
			PersonnelEffects += Effect.Killed + Effect.Wounded + Effect.Missing + Effect.Captured;
		const int32 Deployable = TotalDeployable(Formation);
		const double LossFraction = Deployable > 0
			? static_cast<double>(PersonnelEffects) / static_cast<double>(Deployable) : 0.0;
		Outcome.MoraleDelta = -FMath::Clamp(LossFraction * 1.5, 0.0, 0.4);
		Outcome.ExperienceDelta = FMath::Clamp(ExposureSum * 0.75, 0.0, 0.2);
		Outcome.DisplacementKm = Formation.ActorId == Package->SideAActorId
			? Report.TerritorialShiftKm : -Report.TerritorialShiftKm;
	}
	if (!Package->InfrastructureNodeIds.IsEmpty())
	{
		int32 FireEffects = 0;
		const FMilStrategicBattlePhaseResult* Fire = Report.Phases.FindByPredicate([](const auto& Phase)
		{
			return Phase.Phase == EMilStrategicBattlePhase::Fire;
		});
		if (Fire) FireEffects = Fire->SideAPersonnelEffects + Fire->SideBPersonnelEffects
			+ Fire->SideASystemEffects + Fire->SideBSystemEffects;
		if (FireEffects > 0)
		{
			FMilStrategicBattleInfrastructureEffect& Effect = Report.InfrastructureEffects.AddDefaulted_GetRef();
			Effect.ObjectId = Package->InfrastructureNodeIds[0];
			Effect.DamageFraction = FMath::Clamp(static_cast<double>(FireEffects) / 1000.0, 0.01, 0.25);
			Effect.Explanation = TEXT("Abgeleitete Infrastrukturwirkung der Feuerphase");
		}
	}
	Report.Summary = FString::Printf(TEXT("Sechs Phasen abgeschlossen; Raumverschiebung %.2f km; Ende %d."),
		Report.TerritorialShiftKm, static_cast<int32>(Report.EndReason));
	Report.ContentHash = Report.ComputeContentHash();
	if (Report.ContentHash.Len() != 64) return Fail(TEXT("Gefechtsbericht-Hash konnte nicht erzeugt werden"));
	BattleReports.Add(Report);
	OutReport = Report;
	return true;
}
