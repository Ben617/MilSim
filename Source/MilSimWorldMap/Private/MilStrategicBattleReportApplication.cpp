#include "MilStrategicSimulation.h"

namespace
{
	double LocalDistanceKm(const FMilGeoCoordinate& A, const FMilGeoCoordinate& B)
	{
		const double CosLatitude = FMath::Max(0.1,
			FMath::Cos(FMath::DegreesToRadians((A.Latitude + B.Latitude) * 0.5)));
		const double X = (B.Longitude - A.Longitude) * CosLatitude * 111.32;
		const double Y = (B.Latitude - A.Latitude) * 111.32;
		return FMath::Sqrt(X * X + Y * Y);
	}

	FMilGeoCoordinate ShiftCoordinate(const FMilGeoCoordinate& Source, double EastKm,
		double NorthKm)
	{
		const double CosLatitude = FMath::Max(0.1,
			FMath::Cos(FMath::DegreesToRadians(Source.Latitude)));
		return FMilGeoCoordinate(
			FMath::Clamp(Source.Latitude + NorthKm / 111.32, -90.0, 90.0),
			FMath::Clamp(Source.Longitude + EastKm / (111.32 * CosLatitude), -180.0, 180.0));
	}

	bool FindFrontNormal(const FMilFrontLine& Front, const FMilGeoCoordinate& Center,
		double& OutEast, double& OutNorth)
	{
		double Best = TNumericLimits<double>::Max();
		OutEast = 0.0;
		OutNorth = 1.0;
		for (int32 Index = 1; Index < Front.Points.Num(); ++Index)
		{
			const FMilGeoCoordinate Mid(
				(Front.Points[Index - 1].Latitude + Front.Points[Index].Latitude) * 0.5,
				(Front.Points[Index - 1].Longitude + Front.Points[Index].Longitude) * 0.5);
			const double Distance = LocalDistanceKm(Mid, Center);
			if (Distance >= Best) continue;
			const double CosLatitude = FMath::Max(0.1,
				FMath::Cos(FMath::DegreesToRadians(Mid.Latitude)));
			const double East = (Front.Points[Index].Longitude
				- Front.Points[Index - 1].Longitude) * CosLatitude;
			const double North = Front.Points[Index].Latitude
				- Front.Points[Index - 1].Latitude;
			const double Length = FMath::Sqrt(East * East + North * North);
			if (Length <= UE_DOUBLE_SMALL_NUMBER) continue;
			Best = Distance;
			OutEast = -North / Length;
			OutNorth = East / Length;
		}
		return Best < TNumericLimits<double>::Max();
	}

	int64 ResourceAmount(const TArray<FMilStrategicResourceAmount>& Amounts, FName ResourceId)
	{
		const FMilStrategicResourceAmount* Amount = Amounts.FindByPredicate(
			[ResourceId](const auto& Candidate) { return Candidate.ResourceId == ResourceId; });
		return Amount ? Amount->Quantity : 0;
	}
}

bool FMilWorldMapSession::ApplyBattleReport(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
	const FMilStrategicLogisticsPackage& Logistics,
	const FMilStrategicUnitValuesPackage& UnitValues,
	const FMilStrategicOperationsPackage& Operations, FName ApplicationId,
	FName BattleReportId, const FString& Reason,
	FMilStrategicBattleReportApplication& OutApplication, FString* OutError)
{
	OutApplication = FMilStrategicBattleReportApplication();
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError) *OutError = Message;
		return false;
	};
	const FString TrimmedReason = Reason.TrimStartAndEnd();
	if (ApplicationId.IsNone() || TrimmedReason.IsEmpty())
		return Fail(TEXT("Berichtsruecklauf benoetigt externe Vorgangs-ID und Grund"));
	if (const FMilStrategicBattleReportApplication* Existing =
		BattleReportApplications.FindByPredicate([ApplicationId](const auto& Candidate)
		{ return Candidate.Id == ApplicationId; }))
	{
		if (Existing->BattleReportId != BattleReportId)
			return Fail(TEXT("Externe Vorgangs-ID wurde bereits fuer einen anderen Bericht verwendet"));
		OutApplication = *Existing;
		return true;
	}

	const FMilStrategicBattleReportRecord* Report = FindBattleReport(BattleReportId);
	if (!Report) return Fail(TEXT("Gefechtsbericht fehlt"));
	const FMilStrategicBattlePackageRecord* Package = FindBattlePackage(Report->BattlePackageId);
	if (!Package || !Package->bActive) return Fail(TEXT("Battle-Package ist nicht mehr aktiv"));
	if (Report->bApplied || Report->AppliedAt.GetTicks() > 0)
		return Fail(TEXT("Gefechtsbericht wurde bereits ohne diese Vorgangs-ID angewendet"));
	if (Report->ContentHash != Report->ComputeContentHash()
		|| Report->BattlePackageHash != Package->ContentHash
		|| Package->ContentHash != Package->ComputeContentHash())
		return Fail(TEXT("Gefechtsbericht oder Battle-Package wurde veraendert"));
	if (OperationsPackageId != Operations.PackageId
		|| OperationsPackageRevision != Operations.PackageRevision)
		return Fail(TEXT("Operationspaketrevision stimmt nicht mit der Session ueberein"));

	const FMilStrategicFrontSection* Section = FrontSections.FindByPredicate(
		[Package](const auto& Candidate) { return Candidate.Id == Package->SectionId; });
	const FMilStrategicEngagement* Engagement = FindEngagement(Package->EngagementId);
	const FMilFrontLine* Front = Section ? FrontLines.FindByPredicate(
		[Section](const auto& Candidate) { return Candidate.Id == Section->FrontId; }) : nullptr;
	if (!Section || !Engagement || !Front || Section->Revision != Package->SourceSectionRevision
		|| Engagement->Revision != Package->SourceEngagementRevision
		|| Front->Revision != Package->SourceFrontRevision)
		return Fail(TEXT("Front-, Abschnitts- oder Gefechtsrevision ist seit der Materialisierung veraltet"));

	TMap<FName, int32> ReservationCounts;
	for (const FMilStrategicBattleResourceReservation& Reservation : Package->ResourceReservations)
		++ReservationCounts.FindOrAdd(Reservation.FormationId);
	for (const FMilStrategicBattleFormationSnapshot& Snapshot : Package->Formations)
	{
		const FMilStrategicFormation* Formation = FindFormation(Snapshot.FormationId);
		const FMilStrategicFormationSupplyState* Supply = FindFormationSupply(Snapshot.FormationId);
		if (!Formation || !Supply || Formation->ActorId != Snapshot.ActorId
			|| Formation->Condition.Revision != Snapshot.SourceFormationRevision
			|| Supply->Inventory.Revision != Snapshot.Supply.Inventory.Revision
				+ ReservationCounts.FindRef(Snapshot.FormationId))
			return Fail(FString::Printf(TEXT("Verband %s wurde seit dem Battle-Package veraendert"),
				*Snapshot.FormationId.ToString()));
		for (const FMilStrategicBattlePersonnelSnapshot& Source : Snapshot.Personnel)
		{
			const FMilStrategicPersonnelCategoryState* Current =
				FindPersonnelCategoryState(Snapshot.FormationId, Source.CategoryId);
			if (!Current || Current->Revision != Source.SourceRevision)
				return Fail(TEXT("Personalrevision ist seit dem Battle-Package veraltet"));
		}
		for (const FMilStrategicBattleSystemSnapshot& Source : Snapshot.Systems)
		{
			const FMilStrategicEquipmentSystemState* Current =
				FindEquipmentSystemState(Snapshot.FormationId, Source.SystemId);
			if (!Current || Current->Revision != Source.SourceRevision)
				return Fail(TEXT("Systemrevision ist seit dem Battle-Package veraltet"));
		}
	}
	for (const FMilStrategicBattleResourceReservation& Reservation : Package->ResourceReservations)
	{
		const FMilStrategicFormationSupplyState* Supply = FindFormationSupply(Reservation.FormationId);
		if (!Supply || ResourceAmount(Supply->Inventory.ReservedAmounts, Reservation.ResourceId)
			< Reservation.MaximumConsumption)
			return Fail(TEXT("Gefechtsressourcen sind nicht mehr vollstaendig reserviert"));
	}
	for (const FMilStrategicBattleInfrastructureEffect& Effect : Report->InfrastructureEffects)
	{
		const FMilInfrastructureStatus* Status = FindInfrastructureStatus(Effect.ObjectId, false);
		if (!Status || Status->ChangedAt > Package->CreatedAt)
			return Fail(TEXT("Infrastrukturzustand ist seit dem Battle-Package veraltet"));
	}

	FMilWorldMapSession Candidate = *this;
	Candidate.CurrentTime = Candidate.CurrentTime < Report->CreatedAt ? Report->CreatedAt : Candidate.CurrentTime;
	FMilStrategicBattleReportRecord* MutableReport = Candidate.FindBattleReport(BattleReportId);
	FMilStrategicBattlePackageRecord* MutablePackage = Candidate.FindBattlePackage(Package->Id);
	FMilStrategicEngagement* MutableEngagement = Candidate.FindEngagement(Package->EngagementId);
	FMilStrategicFrontSection* MutableSection = Candidate.FrontSections.FindByPredicate(
		[Package](const auto& Item) { return Item.Id == Package->SectionId; });
	FMilFrontLine* MutableFront = MutableSection ? Candidate.FrontLines.FindByPredicate(
		[MutableSection](const auto& Item) { return Item.Id == MutableSection->FrontId; }) : nullptr;
	if (!MutableReport || !MutablePackage || !MutableEngagement || !MutableFront)
		return Fail(TEXT("Arbeitskopie des Berichtsruecklaufs ist unvollstaendig"));

	FMilStrategicBattleReportApplication Application;
	Application.Id = ApplicationId;
	Application.BattleReportId = BattleReportId;
	Application.BattlePackageId = MutablePackage->Id;
	Application.BattleReportHash = MutableReport->ContentHash;
	Application.SourceSectionRevision = MutablePackage->SourceSectionRevision;
	Application.AppliedAt = Candidate.CurrentTime;
	Application.Reason = TrimmedReason;
	const FString EffectReason = FString::Printf(TEXT("Gefechtsbericht %s: %s"),
		*BattleReportId.ToString(), *TrimmedReason);

	for (const FMilStrategicBattleFormationOutcome& Outcome : MutableReport->FormationOutcomes)
	{
		FMilStrategicFormation* Formation = Candidate.FindFormation(Outcome.FormationId);
		const FMilStrategicActorState* ActorState = Formation
			? Candidate.FindActorState(Formation->ActorId) : nullptr;
		if (!Formation || !ActorState) return Fail(TEXT("Verband oder Akteurszustand fehlt in Arbeitskopie"));
		for (const FMilStrategicBattlePersonnelEffect& Effect : Outcome.Personnel)
		{
			FMilStrategicPersonnelCategoryState* Current =
				Candidate.FindPersonnelCategoryState(Outcome.FormationId, Effect.CategoryId);
			if (!Current) return Fail(TEXT("Personalgruppe fehlt in Arbeitskopie"));
			FMilStrategicPersonnelCategoryState Desired = *Current;
			const int32 Permanent = Effect.Killed + Effect.Missing + Effect.Captured;
			const int32 Total = Permanent + Effect.Wounded;
			Desired.Assigned -= Permanent;
			Desired.Deployable -= Total;
			Desired.Wounded += Effect.Wounded;
			const int32 ExpectedRevision = Current->Revision;
			if (!Candidate.UpdatePersonnelCategory(Forces, UnitValues, Formation->ActorId,
				ActorState->ControlMode, Outcome.FormationId, Desired, ExpectedRevision,
				EffectReason, OutError)) return false;
			if (Total > 0) ++Application.PersonnelEffectCount;
		}
		for (const FMilStrategicBattleSystemEffect& Effect : Outcome.Systems)
		{
			FMilStrategicEquipmentSystemState* Current =
				Candidate.FindEquipmentSystemState(Outcome.FormationId, Effect.SystemId);
			if (!Current) return Fail(TEXT("System fehlt in Arbeitskopie"));
			FMilStrategicEquipmentSystemState Desired = *Current;
			Desired.Present -= Effect.Destroyed;
			Desired.Operational -= Effect.Destroyed + Effect.Damaged;
			Desired.Damaged += Effect.Damaged;
			const int32 ExpectedRevision = Current->Revision;
			if (!Candidate.UpdateEquipmentSystem(Forces, UnitValues, Formation->ActorId,
				ActorState->ControlMode, Outcome.FormationId, Desired, ExpectedRevision,
				EffectReason, OutError)) return false;
			if (Effect.Destroyed + Effect.Damaged > 0) ++Application.SystemEffectCount;
		}
		FMilStrategicReadinessBaseState Readiness = Formation->Condition.ReadinessBase;
		Readiness.bMoraleKnown = true;
		Readiness.Morale = FMath::Clamp(Readiness.Morale + Outcome.MoraleDelta, 0.0, 1.0);
		Readiness.bExperienceKnown = true;
		Readiness.Experience = FMath::Clamp(Readiness.Experience + Outcome.ExperienceDelta, 0.0, 1.0);
		if (!Candidate.UpdateReadinessBase(Forces, UnitValues, Formation->ActorId,
			ActorState->ControlMode, Outcome.FormationId, Readiness,
			Formation->Condition.ReadinessBase.Revision, EffectReason, OutError)) return false;
		Formation = Candidate.FindFormation(Outcome.FormationId);
		Formation->Condition.Revision++;
		Formation->Condition.ChangedAt = Candidate.CurrentTime;
		Formation->Condition.ChangeReason = EffectReason;
	}

	for (const FMilStrategicBattleFormationOutcome& Outcome : MutableReport->FormationOutcomes)
	{
		for (const FMilStrategicBattleResourceEffect& Effect : Outcome.Resources)
		{
			const FMilStrategicBattleResourceReservation* Reservation =
				MutablePackage->ResourceReservations.FindByPredicate([&Outcome, &Effect](const auto& Item)
				{ return Item.FormationId == Outcome.FormationId && Item.ResourceId == Effect.ResourceId; });
			FMilStrategicFormation* Formation = Candidate.FindFormation(Outcome.FormationId);
			const FMilStrategicActorState* ActorState = Formation
				? Candidate.FindActorState(Formation->ActorId) : nullptr;
			if (!Reservation || !Formation || !ActorState) return Fail(TEXT("Ressourcenwirkung ist unvollstaendig"));
			if (Effect.Consumed > 0 && !Candidate.ConsumeFormationResource(Logistics,
				Outcome.FormationId, Effect.ResourceId, Effect.Consumed, true, EffectReason))
				return Fail(TEXT("Reservierter Gefechtsverbrauch konnte nicht gebucht werden"));
			const int64 Unused = Reservation->MaximumConsumption - Effect.Consumed;
			if (Unused > 0 && !Candidate.ReleaseResourceReservation(Forces, Logistics,
				Formation->ActorId, ActorState->ControlMode,
				EMilStrategicResourceContainerType::Formation, Outcome.FormationId,
				Effect.ResourceId, Unused, EffectReason, OutError)) return false;
			if (Effect.Consumed > 0) ++Application.ResourceEffectCount;
		}
	}

	for (const FMilStrategicBattleInfrastructureEffect& Effect : MutableReport->InfrastructureEffects)
	{
		FMilInfrastructureStatus* Status = Candidate.FindInfrastructureStatus(Effect.ObjectId, false);
		if (!Status) return Fail(TEXT("Infrastrukturwirkung verweist auf fehlendes Objekt"));
		const double Capacity = FMath::Clamp(Status->RemainingCapacityFactor
			* (1.0 - Effect.DamageFraction), 0.0, 1.0);
		const EMilInfrastructureCondition Condition = Capacity <= 0.05
			? EMilInfrastructureCondition::Destroyed : Capacity < 0.5
				? EMilInfrastructureCondition::Blocked : Capacity < 0.999
					? EMilInfrastructureCondition::Restricted : EMilInfrastructureCondition::Intact;
		if (!Candidate.SetInfrastructureCondition(Map, Effect.ObjectId, false, Condition,
			Capacity, Status->RestorationHours + Effect.DamageFraction * 72.0, EffectReason))
			return Fail(TEXT("Infrastrukturwirkung konnte nicht angewendet werden"));
		++Application.InfrastructureEffectCount;
	}

	double NormalEast = 0.0;
	double NormalNorth = 1.0;
	if (!FindFrontNormal(*MutableFront, MutablePackage->Center, NormalEast, NormalNorth))
		return Fail(TEXT("Frontnormale fuer Kontrollverschiebung konnte nicht bestimmt werden"));
	for (const FMilStrategicBattleFormationOutcome& Outcome : MutableReport->FormationOutcomes)
	{
		FMilStrategicFormation* Formation = Candidate.FindFormation(Outcome.FormationId);
		Formation->Position = ShiftCoordinate(Formation->Position,
			NormalEast * Outcome.DisplacementKm, NormalNorth * Outcome.DisplacementKm);
	}
	if (!FMath::IsNearlyZero(MutableReport->TerritorialShiftKm))
	{
		int32 NearestIndex = INDEX_NONE;
		double NearestDistance = TNumericLimits<double>::Max();
		for (int32 Index = 0; Index < MutableFront->Points.Num(); ++Index)
		{
			const double Distance = LocalDistanceKm(MutableFront->Points[Index], MutablePackage->Center);
			if (Distance < NearestDistance) { NearestDistance = Distance; NearestIndex = Index; }
		}
		if (NearestIndex == INDEX_NONE) return Fail(TEXT("Frontpunkt fuer Kontrollverschiebung fehlt"));
		MutableFront->Points[NearestIndex] = ShiftCoordinate(MutableFront->Points[NearestIndex],
			NormalEast * MutableReport->TerritorialShiftKm,
			NormalNorth * MutableReport->TerritorialShiftKm);
		++MutableFront->Revision;
		FMilBoundaryRevision& Revision = Candidate.BoundaryRevisions.AddDefaulted_GetRef();
		Revision.ObjectId = MutableFront->Id;
		Revision.Layer = EMilBoundaryLayer::FrontLine;
		Revision.Revision = MutableFront->Revision;
		Revision.EffectiveAt = Candidate.CurrentTime;
		Revision.Reason = EffectReason;
	}
	Application.ResultingFrontRevision = MutableFront->Revision;

	MutableEngagement->Status = EMilStrategicEngagementStatus::Completed;
	++MutableEngagement->Revision;
	MutableEngagement->ChangedAt = Candidate.CurrentTime;
	MutableEngagement->ChangeReason = EffectReason;
	FMilStrategicEngagementRevision& EngagementRevision =
		Candidate.EngagementRevisions.AddDefaulted_GetRef();
	EngagementRevision.EngagementId = MutableEngagement->Id;
	EngagementRevision.Revision = MutableEngagement->Revision;
	EngagementRevision.Type = EMilStrategicOperationsChangeType::StatusChanged;
	EngagementRevision.State = *MutableEngagement;
	EngagementRevision.RequestingActorId = MutablePackage->InitiatorActorId;
	EngagementRevision.ChangedAt = Candidate.CurrentTime;
	EngagementRevision.Reason = EffectReason;
	MutablePackage->bActive = false;
	MutableReport->bApplied = true;
	MutableReport->AppliedAt = Candidate.CurrentTime;
	Candidate.BattleReportApplications.Add(Application);
	Candidate.RefreshSupplyDemands(Logistics);

	TArray<FString> Errors;
	if (!Candidate.Validate(Map, Forces, Politics, Logistics, UnitValues, Operations, Errors))
		return Fail(FString::Printf(TEXT("Berichtsruecklauf verletzte Sessioninvarianten: %s"),
			*FString::Join(Errors, TEXT("; "))));
	*this = MoveTemp(Candidate);
	OutApplication = Application;
	return true;
}
