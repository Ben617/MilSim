#include "MilStrategicBattleRequest.h"
#include "MilStrategicSimulation.h"
#include "MilStrategicForces.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicOperations.h"

namespace MilSim::WorldMap
{
	namespace
	{
		FMilBattleGeoPoint Geo(const FMilGeoCoordinate& C)
		{
			FMilBattleGeoPoint P;
			P.Latitude = C.Latitude;
			P.Longitude = C.Longitude;
			return P;
		}

		bool IsAttack(EMilStrategicOperationOrderType Type)
		{
			return Type == EMilStrategicOperationOrderType::Attack || Type == EMilStrategicOperationOrderType::PrepareAttack
				|| Type == EMilStrategicOperationOrderType::PrepareCounterattack;
		}

		double BridgeSideCapability(const FMilStrategicBattlePackageRecord& Package, FName ActorId, EMilStrategicCapabilityDimension Dimension)
		{
			double Sum = 0.0;
			for (const FMilStrategicBattleFormationSnapshot& Formation : Package.Formations)
			{
				if (Formation.ActorId != ActorId)
				{
					continue;
				}
				const FMilStrategicBattleCapabilitySnapshot* Capability = Formation.Capabilities.FindByPredicate(
					[Dimension](const FMilStrategicBattleCapabilitySnapshot& C) { return C.Dimension == Dimension; });
				Sum += Capability ? (Capability->bKnown ? Capability->AdjustedValue : Capability->BaseValue) : 0.0;
			}
			return Sum;
		}
	}

	bool MakeBattleRequest(const FMilStrategicBattlePackageRecord& Package, const FMilStrategicEngagement& Engagement,
		const FMilStrategicForcePackage& Forces, const FMilStrategicOperationsPackage& Operations, FName HumanActorId,
		FMilBattleRequest& OutRequest, TArray<FString>& OutProblems)
	{
		const int32 Before = OutProblems.Num();
		FMilBattleRequest R;
		R.RequestId = Package.Id;
		R.PackageId = Package.Id;
		R.PackageHash = Package.ContentHash;
		R.EngagementId = Package.EngagementId;
		R.OperationId = FName(*FString::Printf(TEXT("%s@%lld"), *Package.Id.ToString(), Package.CreatedAt.GetTicks()));
		R.SourceSessionRevision = Package.SourceSessionRevision;
		R.Seed = Package.RandomSeed;
		// Karte: Kartenpaket der Weltkarte, sonst erzeugt aus dem Gefechtsraum
		R.Map.MapAssetPath = Package.MapAssetPath;
		R.Map.Seed = Package.RandomSeed;
		const float Size = static_cast<float>(FMath::Clamp(Package.RadiusKm * 2000.0, 1500.0, 8000.0));
		R.Map.SizeMetersX = Size;
		R.Map.SizeMetersY = Size;
		R.Map.bGeoReferenced = true;
		R.Map.Center = Geo(Package.Center);
		R.InfrastructureObjectIds = Package.InfrastructureNodeIds;
		// Seiten
		const FName SideActors[2] = { Engagement.SideAActorId, Engagement.SideBActorId };
		const TArray<FName>* Known[2] = { &Package.SideAKnownEnemyFormationIds, &Package.SideBKnownEnemyFormationIds };
		static const TCHAR* Factions[2] = { TEXT("MilSim.Faction.Blue"), TEXT("MilSim.Faction.Red") };
		TMap<FName, int32> SideOfFormation;
		for (int32 S = 0; S < 2; ++S)
		{
			FMilBattleSide& Side = R.Sides.AddDefaulted_GetRef();
			Side.ActorId = SideActors[S];
			Side.Faction = Factions[S];
			const FMilStrategicActorDefinition* Actor = Forces.FindActor(SideActors[S]);
			Side.Nation = Actor ? Actor->StateId.ToString() : FString();
			Side.Control = Package.ResolutionMode == EMilStrategicBattleResolutionMode::TacticalPlayer && !HumanActorId.IsNone()
				&& HumanActorId == SideActors[S] ? EMilBattleControl::Player : EMilBattleControl::AI;
			Side.KnownEnemyFormationIds = *Known[S];
			Side.Order = EMilBattleOrder::Defend;
		}
		if (SideActors[0].IsNone() || SideActors[1].IsNone())
		{
			OutProblems.Add(TEXT("Gefecht ohne zwei Seiten (SideA/SideB)"));
		}
		// Verbaende
		for (const FMilStrategicBattleFormationSnapshot& Snap : Package.Formations)
		{
			FMilBattleFormation& F = R.Formations.AddDefaulted_GetRef();
			F.FormationId = Snap.FormationId;
			F.ParentFormationId = Snap.OperationalParentFormationId;
			F.Side = Snap.ActorId == SideActors[0] ? 0 : Snap.ActorId == SideActors[1] ? 1 : -1;
			if (F.Side < 0)
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Akteur %s gehoert zu keiner Seite des Gefechts"), *Snap.FormationId.ToString(), *Snap.ActorId.ToString()));
				F.Side = 0;
			}
			SideOfFormation.Add(Snap.FormationId, F.Side);
			const FMilForceStructureDefinition* Structure = Forces.FindStructure(Snap.StructureDefinitionId);
			F.TacticalTemplateId = Structure ? Structure->TacticalTemplateId : NAME_None;
			F.Position = Geo(Snap.Position);
			for (const FMilStrategicBattlePersonnelSnapshot& P : Snap.Personnel)
			{
				FMilBattlePersonnel& Out = F.Personnel.AddDefaulted_GetRef();
				Out.CategoryId = P.CategoryId;
				Out.Deployable = P.Deployable;
				Out.Wounded = P.Wounded;
			}
			for (const FMilStrategicBattleSystemSnapshot& S : Snap.Systems)
			{
				FMilBattleSystem& Out = F.Systems.AddDefaulted_GetRef();
				Out.SystemId = S.SystemId;
				Out.Operational = S.Operational;
				Out.Damaged = S.Damaged;
			}
			for (const FMilStrategicResourceAmount& A : Snap.Supply.Inventory.Amounts)
			{
				FMilBattleSupply& Out = F.Supply.AddDefaulted_GetRef();
				Out.ResourceId = A.ResourceId;
				Out.Available = static_cast<double>(A.Quantity);
			}
			for (const FMilStrategicBattleResourceReservation& Reservation : Package.ResourceReservations)
			{
				if (Reservation.FormationId != Snap.FormationId)
				{
					continue;
				}
				FMilBattleSupply* Supply = F.Supply.FindByPredicate([&Reservation](const FMilBattleSupply& S) { return S.ResourceId == Reservation.ResourceId; });
				if (!Supply)
				{
					Supply = &F.Supply.AddDefaulted_GetRef();
					Supply->ResourceId = Reservation.ResourceId;
				}
				Supply->MaximumConsumption = static_cast<double>(Reservation.MaximumConsumption);
			}
			F.Readiness = Snap.bReadinessKnown ? static_cast<float>(FMath::Clamp(Snap.DerivedReadiness, 0.0, 1.0)) : 1.f;
		}
		// Auftrag je Seite aus den Quellauftraegen
		for (const FMilStrategicOperationOrder& Order : Package.SourceOrders)
		{
			const FMilStrategicOperationOrderDefinition* Definition = Operations.FindOrderDefinition(Order.DefinitionId);
			if (!Definition || !IsAttack(Definition->Type))
			{
				continue;
			}
			for (const FName Formation : Order.FormationIds)
			{
				if (const int32* Side = SideOfFormation.Find(Formation))
				{
					R.Sides[*Side].Order = EMilBattleOrder::Attack;
				}
			}
		}
		// Ziel des Gefechts
		if (!Engagement.ObjectiveId.IsNone())
		{
			FMilBattleObjective& Objective = R.Objectives.AddDefaulted_GetRef();
			Objective.ObjectiveId = Engagement.ObjectiveId;
			Objective.Position = Geo(Engagement.Center);
		}
		MilSim::BattleContract::Seal(R);
		MilSim::BattleContract::Validate(R, OutProblems);
		OutRequest = MoveTemp(R);
		return OutProblems.Num() == Before;
	}

	bool MakeBattleReport(const FMilBattleResult& Result, const FMilBattleRequest& Request,
		const FMilStrategicBattlePackageRecord& Package, const FMilStrategicOperationsPackage& Operations,
		FMilStrategicBattleReportRecord& OutReport, TArray<FString>& OutProblems)
	{
		const int32 Before = OutProblems.Num();
		MilSim::BattleContract::Validate(Request, OutProblems);
		MilSim::BattleContract::Validate(Result, &Request, OutProblems);
		if (Request.PackageId != Package.Id || Request.PackageHash != Package.ContentHash)
		{
			OutProblems.Add(TEXT("Anfrage gehoert nicht zu diesem Gefechtspaket (PackageId bzw. Pruefsumme)"));
		}
		if (Request.Sides.Num() != 2 || Request.Sides[0].ActorId != Package.SideAActorId || Request.Sides[1].ActorId != Package.SideBActorId)
		{
			OutProblems.Add(TEXT("Seiten der Anfrage passen nicht zu SideA/SideB des Pakets"));
		}
		if (Package.ResolutionMode != EMilStrategicBattleResolutionMode::TacticalPlayer && Package.ResolutionMode != EMilStrategicBattleResolutionMode::TacticalAI)
		{
			OutProblems.Add(TEXT("Nur taktisch aufgeloeste Pakete erwarten ein Gefechtsergebnis"));
		}
		const FMilStrategicResolutionProfileDefinition* Profile = Operations.FindResolutionProfile(Package.ResolutionProfileId);
		if (!Profile)
		{
			OutProblems.Add(FString::Printf(TEXT("Aufloesungsprofil %s fehlt"), *Package.ResolutionProfileId.ToString()));
		}
		if (OutProblems.Num() != Before)
		{
			return false;
		}

		const double Radius = Package.RadiusKm;
		FMilStrategicBattleReportRecord Report;
		Report.Id = FName(*(TEXT("battle-report:") + Result.ResultId.ToString()));
		Report.BattlePackageId = Package.Id;
		Report.BattlePackageHash = Package.ContentHash;
		Report.ResolutionMode = Package.ResolutionMode;
		Report.RandomSeed = Package.RandomSeed;
		Report.CreatedAt = Package.CreatedAt + FTimespan::FromMinutes(FMath::Max(1.0, static_cast<double>(Result.PlayedMinutes)));
		Report.TerritorialShiftKm = FMath::Clamp(static_cast<double>(Result.TerritorialShiftKm), -Radius, Radius);

		// Ausgaenge je Verband des Pakets
		int32 Effects[2][2] = { { 0, 0 }, { 0, 0 } };	// [Seite][Personal, Systeme]
		for (const FMilStrategicBattleFormationSnapshot& Snap : Package.Formations)
		{
			const FMilBattleFormationResult* FR = Result.Formations.FindByPredicate([&Snap](const FMilBattleFormationResult& C) { return C.FormationId == Snap.FormationId; });
			const int32 Side = Snap.ActorId == Package.SideAActorId ? 0 : 1;
			FMilStrategicBattleFormationOutcome& Outcome = Report.FormationOutcomes.AddDefaulted_GetRef();
			Outcome.FormationId = Snap.FormationId;
			for (const FMilStrategicBattlePersonnelSnapshot& P : Snap.Personnel)
			{
				FMilStrategicBattlePersonnelEffect& E = Outcome.Personnel.AddDefaulted_GetRef();
				E.CategoryId = P.CategoryId;
				if (const FMilBattlePersonnelLoss* L = FR ? FR->PersonnelLosses.FindByPredicate([&P](const FMilBattlePersonnelLoss& C) { return C.CategoryId == P.CategoryId; }) : nullptr)
				{
					E.Killed = L->Killed;
					E.Wounded = L->Wounded;
					E.Missing = L->Missing;
					E.Captured = L->Captured;
				}
				const int32 Total = E.Killed + E.Wounded + E.Missing + E.Captured;
				if (Total > P.Deployable)
				{
					OutProblems.Add(FString::Printf(TEXT("%s: %d Personalverluste %s bei %d Einsatzbereiten"), *Snap.FormationId.ToString(), Total, *P.CategoryId.ToString(), P.Deployable));
				}
				Effects[Side][0] += Total;
			}
			for (const FMilStrategicBattleSystemSnapshot& S : Snap.Systems)
			{
				FMilStrategicBattleSystemEffect& E = Outcome.Systems.AddDefaulted_GetRef();
				E.SystemId = S.SystemId;
				if (const FMilBattleSystemLoss* L = FR ? FR->SystemLosses.FindByPredicate([&S](const FMilBattleSystemLoss& C) { return C.SystemId == S.SystemId; }) : nullptr)
				{
					E.Destroyed = L->Destroyed + L->Abandoned;
					E.Damaged = L->Damaged;
				}
				if (E.Destroyed + E.Damaged > S.Operational)
				{
					OutProblems.Add(FString::Printf(TEXT("%s: Systemverluste %s ueber dem einsatzbereiten Bestand"), *Snap.FormationId.ToString(), *S.SystemId.ToString()));
				}
				Effects[Side][1] += E.Destroyed + E.Damaged;
			}
			for (const FMilStrategicBattleResourceReservation& Reservation : Package.ResourceReservations)
			{
				if (Reservation.FormationId != Snap.FormationId)
				{
					continue;
				}
				FMilStrategicBattleResourceEffect& E = Outcome.Resources.AddDefaulted_GetRef();
				E.ResourceId = Reservation.ResourceId;
				if (const FMilBattleConsumption* U = FR ? FR->Consumption.FindByPredicate([&Reservation](const FMilBattleConsumption& C) { return C.ResourceId == Reservation.ResourceId; }) : nullptr)
				{
					E.Consumed = FMath::Clamp<int64>(FMath::RoundToInt64(U->Consumed), 0, Reservation.MaximumConsumption);
				}
			}
			if (FR)
			{
				for (const FMilBattlePersonnelLoss& L : FR->PersonnelLosses)
				{
					if (!Snap.Personnel.ContainsByPredicate([&L](const FMilStrategicBattlePersonnelSnapshot& C) { return C.CategoryId == L.CategoryId; }))
					{
						OutProblems.Add(FString::Printf(TEXT("%s: Personalkategorie %s fehlt im Paket"), *Snap.FormationId.ToString(), *L.CategoryId.ToString()));
					}
				}
				for (const FMilBattleSystemLoss& L : FR->SystemLosses)
				{
					if (!Snap.Systems.ContainsByPredicate([&L](const FMilStrategicBattleSystemSnapshot& C) { return C.SystemId == L.SystemId; }))
					{
						OutProblems.Add(FString::Printf(TEXT("%s: System %s fehlt im Paket"), *Snap.FormationId.ToString(), *L.SystemId.ToString()));
					}
				}
				Outcome.MoraleDelta = FMath::Clamp(static_cast<double>(FR->MoraleDelta), -1.0, 1.0);
				Outcome.ExperienceDelta = FMath::Clamp(static_cast<double>(FR->ExperienceDelta), 0.0, 1.0);
				Outcome.DisplacementKm = FMath::Clamp(static_cast<double>(FR->DisplacementKm), -Radius, Radius);
			}
			else
			{
				// Ohne Ergebnis (nicht eingesetzt): bewegt sich mit seiner Seite (Vorzeichen wie der WK7-Aufloeser)
				Outcome.DisplacementKm = Side == 0 ? Report.TerritorialShiftKm : -Report.TerritorialShiftKm;
			}
		}

		// PLATZHALTER Phasen (siehe Kopf)
		const double Share = Radius > UE_DOUBLE_SMALL_NUMBER ? FMath::Clamp(0.5 + Report.TerritorialShiftKm / (2.0 * Radius), 0.0, 1.0) : 0.5;
		bool bEffectsPlaced = false;
		for (const EMilStrategicBattlePhase Phase : Profile->Phases)
		{
			const FMilStrategicBattlePhaseDefinition* Definition = Operations.FindBattlePhase(Phase);
			if (!Definition)
			{
				OutProblems.Add(TEXT("Aufloesungsprofil referenziert eine fehlende Phasendefinition"));
				continue;
			}
			FMilStrategicBattlePhaseResult& Out = Report.Phases.AddDefaulted_GetRef();
			Out.Phase = Phase;
			Out.RandomFactor = 1.0;
			Out.SideAPhaseShare = Share;
			for (const FMilStrategicBattleCapabilityWeight& Weight : Definition->CapabilityWeights)
			{
				FMilStrategicBattlePhaseDimensionResult& D = Out.Dimensions.AddDefaulted_GetRef();
				D.Dimension = Weight.Dimension;
				D.Weight = Weight.Weight;
				D.SideAValue = BridgeSideCapability(Package, Package.SideAActorId, Weight.Dimension);
				D.SideBValue = BridgeSideCapability(Package, Package.SideBActorId, Weight.Dimension);
				const double Total = D.SideAValue + D.SideBValue;
				D.SideAShare = Total > UE_DOUBLE_SMALL_NUMBER ? D.SideAValue / Total : 0.5;
				D.Explanation = FString::Printf(TEXT("Paket: A %.3f / B %.3f; Gewicht %.2f"), D.SideAValue, D.SideBValue, D.Weight);
			}
			if (Phase == EMilStrategicBattlePhase::Fire && !bEffectsPlaced)
			{
				Out.SideAPersonnelEffects = Effects[0][0];
				Out.SideBPersonnelEffects = Effects[1][0];
				Out.SideASystemEffects = Effects[0][1];
				Out.SideBSystemEffects = Effects[1][1];
				bEffectsPlaced = true;
			}
			Out.Explanation = FString::Printf(TEXT("Taktisch aufgeloest; Phase nicht einzeln erfasst, A-Anteil %.3f aus dem Raumgewinn."), Share);
		}

		// Ende
		const int32 InitiatorSide = Package.InitiatorActorId == Package.SideAActorId ? 0 : Package.InitiatorActorId == Package.SideBActorId ? 1
			: Request.Sides[0].Order == EMilBattleOrder::Attack ? 0 : 1;
		switch (Result.EndReason)
		{
		case EMilBattleEndReason::Victory:
			Report.EndReason = Result.WinningSide == InitiatorSide ? EMilStrategicBattleEndReason::ObjectiveSecured
				: Result.WinningSide >= 0 ? EMilStrategicBattleEndReason::AttackerRepulsed : EMilStrategicBattleEndReason::Stalemate;
			break;
		case EMilBattleEndReason::Withdrawal:
		case EMilBattleEndReason::Aborted:
			Report.EndReason = EMilStrategicBattleEndReason::Withdrawal;
			break;
		default:
			Report.EndReason = EMilStrategicBattleEndReason::Stalemate;
			break;
		}

		for (const FMilBattleInfrastructureEffect& E : Result.Infrastructure)
		{
			if (!Package.InfrastructureNodeIds.Contains(E.ObjectId))
			{
				OutProblems.Add(FString::Printf(TEXT("%s: Infrastruktur gehoert nicht zum Paket"), *E.ObjectId.ToString()));
				continue;
			}
			FMilStrategicBattleInfrastructureEffect& Out = Report.InfrastructureEffects.AddDefaulted_GetRef();
			Out.ObjectId = E.ObjectId;
			Out.DamageFraction = FMath::Clamp(static_cast<double>(E.DamageFraction), 0.0, 1.0);
			Out.Explanation = E.Explanation;
		}
		Report.Summary = !Result.Summary.TrimStartAndEnd().IsEmpty() ? Result.Summary
			: FString::Printf(TEXT("Taktisches Gefecht nach %.0f min beendet; Raumverschiebung %.2f km."), Result.PlayedMinutes, Report.TerritorialShiftKm);
		Report.ContentHash = Report.ComputeContentHash();
		if (OutProblems.Num() != Before)
		{
			return false;
		}
		OutReport = MoveTemp(Report);
		return true;
	}

	bool ApplyBattleResult(const FMilBattleResult& Result, const FMilBattleRequest& Request,
		const FMilStrategicBattlePackageRecord& Package, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, FName ApplicationId, const FString& Reason,
		FMilWorldMapSession& InOutSession, FMilStrategicBattleReportRecord& OutReport,
		FMilStrategicBattleReportApplication& OutApplication, TArray<FString>& OutProblems,
		FString* OutError)
	{
		OutReport = FMilStrategicBattleReportRecord();
		OutApplication = FMilStrategicBattleReportApplication();
		auto Fail = [OutError](const FString& Message)
		{
			if (OutError) { *OutError = Message; }
			return false;
		};
		if (ApplicationId.IsNone())
		{
			return Fail(TEXT("Gefechtsruecklauf benoetigt eine stabile Vorgangs-ID"));
		}
		FMilStrategicBattleReportRecord Report;
		if (!MakeBattleReport(Result, Request, Package, Operations, Report, OutProblems))
		{
			return Fail(OutProblems.IsEmpty() ? TEXT("Gefechtsergebnis konnte nicht in einen Bericht umgewandelt werden")
				: FString::Join(OutProblems, TEXT("; ")));
		}
		if (const FMilStrategicBattleReportApplication* Existing = InOutSession.BattleReportApplications.FindByPredicate(
			[ApplicationId](const auto& Candidate) { return Candidate.Id == ApplicationId; }))
		{
			if (Existing->BattleReportId != Report.Id || Existing->BattleReportHash != Report.ContentHash)
			{
				return Fail(TEXT("Vorgangs-ID gehoert bereits zu einem anderen Gefechtsergebnis"));
			}
			const FMilStrategicBattleReportRecord* ExistingReport = InOutSession.FindBattleReport(Report.Id);
			if (!ExistingReport)
			{
				return Fail(TEXT("Quittierter Gefechtsbericht fehlt in der Session"));
			}
			OutReport = *ExistingReport;
			OutApplication = *Existing;
			return true;
		}

		FMilWorldMapSession Candidate = InOutSession;
		FString Error;
		if (!Candidate.ImportBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations, Report, &Error))
		{
			return Fail(Error);
		}
		FMilStrategicBattleReportApplication Application;
		if (!Candidate.ApplyBattleReport(Map, Forces, Politics, Logistics, UnitValues, Operations,
			ApplicationId, Report.Id, Reason, Application, &Error))
		{
			return Fail(Error);
		}
		InOutSession = MoveTemp(Candidate);
		OutReport = MoveTemp(Report);
		OutApplication = MoveTemp(Application);
		return true;
	}
}
