#include "MilStrategicBattleRequest.h"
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
}
