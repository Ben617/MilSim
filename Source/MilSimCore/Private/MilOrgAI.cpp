#include "MilOrgAI.h"
#include "MilGameplayTags.h"

const FPrimaryAssetType UMilOrgAIDefinition::PrimaryAssetType(TEXT("MilOrgAIDefinition"));

FPrimaryAssetId UMilOrgAIDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

const TCHAR* LexToString(EMilOrgAIState State)
{
	switch (State)
	{
	case EMilOrgAIState::Hold:     return TEXT("Halten");
	case EMilOrgAIState::Engage:   return TEXT("Gefecht");
	case EMilOrgAIState::Withdraw: return TEXT("Ausweichen");
	case EMilOrgAIState::Attack:   return TEXT("Angriff");
	case EMilOrgAIState::Support:  return TEXT("Unterstuetzung");
	case EMilOrgAIState::Patrol:   return TEXT("Patrouille");
	}
	return TEXT("?");
}

const TCHAR* LexToString(EMilCommandAIMode Mode)
{
	switch (Mode)
	{
	case EMilCommandAIMode::Defend: return TEXT("Verteidigen");
	case EMilCommandAIMode::Attack: return TEXT("Angriff");
	case EMilCommandAIMode::Delay: return TEXT("Verzoegern");
	default: return TEXT("-");
	}
}

namespace MilSim::OrgAI
{
	void GroupEnemies(TConstArrayView<FVector> Locations, float CellSize, TArray<FMilEnemyGroup>& Out)
	{
		Out.Reset();
		TMap<FIntPoint, int32> Cells;
		TArray<FIntPoint> Keys;
		TArray<FVector> Sums;
		for (const FVector& L : Locations)
		{
			const FIntPoint Key(FMath::FloorToInt(L.X / CellSize), FMath::FloorToInt(L.Y / CellSize));
			int32& Index = Cells.FindOrAdd(Key, INDEX_NONE);
			if (Index == INDEX_NONE)
			{
				Index = Out.Num();
				Out.AddDefaulted();
				Keys.Add(Key);
				Sums.Add(FVector::ZeroVector);
			}
			Sums[Index] += L;
			++Out[Index].Count;
		}
		for (int32 k = 0; k < Out.Num(); ++k)
		{
			Out[k].Location = Sums[k] / Out[k].Count;
		}
		// deterministisch: nach Zelle sortieren
		TArray<int32> Order;
		for (int32 k = 0; k < Out.Num(); ++k) { Order.Add(k); }
		Order.Sort([&Keys](int32 A, int32 B) { return Keys[A].X != Keys[B].X ? Keys[A].X < Keys[B].X : Keys[A].Y < Keys[B].Y; });
		TArray<FMilEnemyGroup> Sorted;
		for (const int32 k : Order) { Sorted.Add(Out[k]); }
		Out = MoveTemp(Sorted);
	}

	FMilCommandAIDecision DecideCommand(const FMilCommandAIPerception& Perception, const FMilOrgAIParams& Params)
	{
		FMilCommandAIDecision Decision;
		if (Perception.ActiveUnits <= 0)
		{
			return Decision;
		}
		int32 EnemyCount = 0;
		FVector EnemySum = FVector::ZeroVector;
		for (const FMilEnemyGroup& Group : Perception.Enemies)
		{
			EnemyCount += Group.Count;
			EnemySum += Group.Location * Group.Count;
		}
		const float Strength = Perception.InitialUnits > 0 ? static_cast<float>(Perception.ActiveUnits) / Perception.InitialUnits : 1.f;
		if (Strength < Params.DelayStrength && EnemyCount > 0)
		{
			// vom Gegner weg ausweichen
			const FVector Away = (Perception.OwnCentroid - EnemySum / EnemyCount).GetSafeNormal2D();
			Decision.Mode = EMilCommandAIMode::Delay;
			Decision.Target = Perception.OwnCentroid + (Away.IsNearlyZero() ? FVector(-1.f, 0.f, 0.f) : Away) * Params.DelayDistance;
			return Decision;
		}
		if (EnemyCount == 0)
		{
			Decision.Mode = Perception.bHasObjective && Strength >= 0.75f ? EMilCommandAIMode::Attack : EMilCommandAIMode::Defend;
			Decision.Target = Decision.Mode == EMilCommandAIMode::Attack ? Perception.Objective : Perception.OwnCentroid;
			return Decision;
		}
		if (Perception.ActiveUnits >= Params.AttackRatio * EnemyCount)
		{
			// Schwerpunkt: schwaechste Gruppe, naehere bevorzugt (Gruppenstaerke + Entfernung je ClusterSize)
			float Best = TNumericLimits<float>::Max();
			for (const FMilEnemyGroup& Group : Perception.Enemies)
			{
				const float Score = Group.Count + FVector::Dist2D(Group.Location, Perception.OwnCentroid) / FMath::Max(1.f, Params.ClusterSize);
				if (Score < Best)
				{
					Best = Score;
					Decision.Target = Group.Location;
				}
			}
			Decision.Mode = EMilCommandAIMode::Attack;
			return Decision;
		}
		Decision.Mode = EMilCommandAIMode::Defend;
		Decision.Target = Perception.OwnCentroid;
		return Decision;
	}

	static FMilOrgAIActions DecideCore(FMilOrgAIMemory& Memory, const FMilOrgAIPerception& Perception, const FMilOrgAIParams& Params, float DeltaSeconds)
	{
		FMilOrgAIActions Actions;
		if (Perception.ActiveUnits <= 0)
		{
			return Actions;
		}
		Memory.SecondsSinceContact = Perception.bContact ? 0.f : Memory.SecondsSinceContact + DeltaSeconds;
		const float Losses = Perception.InitialUnits > 0 ? 1.f - static_cast<float>(Perception.ActiveUnits) / Perception.InitialUnits : 0.f;
		const FGameplayTag EngagePosture = Params.EngagePosture.IsValid() ? Params.EngagePosture : MilSimTags::Posture_Kneeling.GetTag();
		if (!Memory.bHasHome)
		{
			Memory.bHasHome = true;
			Memory.Home = Perception.OwnCentroid;
		}
		// Gegnerstaerke: eigene Ziele; mit Taktiken (T-M8) zusaetzlich die gemeldeten Kontakte im Umkreis
		const int32 EnemyEstimate = Params.bUseTactics ? FMath::Max(Perception.KnownEnemies, Perception.NearbyContacts) : Perception.KnownEnemies;
		const bool bLowAmmo = Perception.AmmoFraction < Params.WithdrawAmmoFraction; // P6-M6
		const bool bSuperior = !bLowAmmo && Params.bCanAttack && Perception.KnownEnemies > 0
			&& Perception.ActiveUnits * Perception.ExperienceFactor >= Params.AttackStrengthRatio * EnemyEstimate; // erfahrene Verbaende greifen eher an (N-M7)
		// Ausweichen: hohe Verluste oder Munitionsmangel im Gefecht (einmalig)
		const bool bCanWithdraw = !Memory.bHasWithdrawn && (Losses >= Params.WithdrawLossFraction || (bLowAmmo && Perception.bContact));

		// Taktik als Auftrag (T-M8), sonst der bisherige Auftragstyp
		auto OrderTactic = [&](const FGameplayTag& Tactic, const FGameplayTag& Fallback, const FVector& Target)
		{
			Actions.bOrder = true;
			const bool bTactic = Params.bUseTactics && Tactic.IsValid();
			Actions.OrderType = bTactic ? FGameplayTag(MilSimTags::Command_Tactic) : Fallback;
			Actions.OrderParameter = bTactic ? Tactic : FGameplayTag();
			Actions.OrderTarget = Target;
		};
		// Unterlegen: mehr bekannte Gegner (eigene Ziele bzw. gemeldete Kontakte im Umkreis) als eigene Soldaten
		const bool bInferior = EnemyEstimate > 0 && Perception.ActiveUnits < EnemyEstimate;

		// Bei Kontakt: angreifen (ueberlegen) oder Gefecht aus der Stellung (unterlegen mit Taktiken: Verteidigen)
		auto EnterContact = [&]()
		{
			Actions.bSetROE = true;
			Actions.ROE = MilSimTags::ROE_FireAtWill;
			if (bSuperior)
			{
				Memory.State = EMilOrgAIState::Attack;
				OrderTactic(Params.AttackTactic, MilSimTags::Command_Assault, Perception.EnemyCentroid);
			}
			else
			{
				Memory.State = EMilOrgAIState::Engage;
				Actions.bSetPosture = true;
				Actions.Posture = EngagePosture;
				if (Params.bUseTactics && bInferior && Params.DefendTactic.IsValid())
				{
					OrderTactic(Params.DefendTactic, MilSimTags::Command_Hold, Perception.OwnCentroid);
				}
			}
		};
		auto PatrolStep = [&]()
		{
			// Vier Punkte um den Ausgangsort (Nord, Ost, Sued, West), reihum
			static const FVector Offsets[] = { FVector(1.f, 0.f, 0.f), FVector(0.f, 1.f, 0.f), FVector(-1.f, 0.f, 0.f), FVector(0.f, -1.f, 0.f) };
			Memory.State = EMilOrgAIState::Patrol;
			Actions.bOrder = true;
			Actions.OrderType = MilSimTags::Command_Move;
			Actions.OrderTarget = Memory.Home + Offsets[Memory.PatrolIndex % 4] * Params.PatrolRadius;
			Memory.PatrolIndex = (Memory.PatrolIndex + 1) % 4;
		};

		switch (Memory.State)
		{
		case EMilOrgAIState::Hold:
		case EMilOrgAIState::Patrol:
			if (Perception.bContact)
			{
				EnterContact();
			}
			else if (Params.bCanSupport && Perception.bThreatNearby && !Memory.bHasWithdrawn)
			{
				// Verbuendete im Gefecht: zur Unterstuetzung auf die Bedrohung vorgehen
				Memory.State = EMilOrgAIState::Support;
				Actions.bSetROE = true;
				Actions.ROE = MilSimTags::ROE_FireAtWill;
				Actions.bOrder = true;
				Actions.OrderType = MilSimTags::Command_Assault;
				Actions.OrderTarget = Perception.ThreatCenter;
				// Mit Taktiken (T-M8): Bedrohung in Reichweite niederhalten statt vorzugehen
				if (Params.bUseTactics && FVector::Dist2D(Perception.OwnCentroid, Perception.ThreatCenter) <= Params.SuppressSupportRange)
				{
					Actions.OrderType = MilSimTags::Command_Suppress;
				}
			}
			else if (Params.bPatrol && !Perception.bMoving)
			{
				PatrolStep();
			}
			break;

		case EMilOrgAIState::Support:
			if (Perception.bContact)
			{
				EnterContact();
			}
			else if (!Perception.bMoving && !Perception.bThreatNearby)
			{
				Memory.State = EMilOrgAIState::Hold;
			}
			break;

		case EMilOrgAIState::Attack:
			if (bCanWithdraw)
			{
				Memory.State = EMilOrgAIState::Engage; // weiter unten: Ausweichen
			}
			else if (Perception.bContact && Perception.KnownEnemies > 0 && Perception.ActiveUnits < Perception.KnownEnemies)
			{
				// Unterlegen: Angriff einstellen, aus der Stellung kaempfen (mit Taktiken: Verteidigen)
				Memory.State = EMilOrgAIState::Engage;
				OrderTactic(Params.DefendTactic, MilSimTags::Command_Hold, Perception.OwnCentroid);
				Actions.bSetPosture = true;
				Actions.Posture = EngagePosture;
				break;
			}
			else
			{
				if (!Perception.bContact && Memory.SecondsSinceContact >= Params.DisengageSeconds && !Perception.bMoving)
				{
					Memory.State = EMilOrgAIState::Hold;
				}
				break;
			}
			[[fallthrough]];

		case EMilOrgAIState::Engage:
			if (Memory.State == EMilOrgAIState::Engage && bSuperior && !bCanWithdraw && Perception.bContact)
			{
				EnterContact(); // Ueberlegenheit erreicht -> Angriff
			}
			else if (bCanWithdraw)
			{
				// Vom Gegner weg absetzen (aufstehen, schnell bewegen, weiter Feuer frei)
				Memory.State = EMilOrgAIState::Withdraw;
				Memory.bHasWithdrawn = true;
				FVector Away = (Perception.OwnCentroid - Perception.EnemyCentroid) * FVector(1.f, 1.f, 0.f);
				Away = Away.IsNearlyZero() ? FVector(-1.f, 0.f, 0.f) : Away.GetSafeNormal();
				Actions.bSetPosture = true;
				Actions.Posture = MilSimTags::Posture_Standing;
				if (Params.bUseTactics && Params.WithdrawTactic.IsValid())
				{
					// Ueberschlagend ausweichen (T-M8)
					OrderTactic(Params.WithdrawTactic, MilSimTags::Command_Withdraw, Perception.OwnCentroid + Away * Params.WithdrawDistance);
				}
				else
				{
					Actions.bMove = true;
					Actions.bMoveFast = true;
					Actions.MoveTarget = Perception.OwnCentroid + Away * Params.WithdrawDistance;
				}
			}
			else if (!Perception.bContact && Memory.SecondsSinceContact >= Params.DisengageSeconds)
			{
				Memory.State = EMilOrgAIState::Hold;
				Actions.bSetPosture = true;
				Actions.Posture = MilSimTags::Posture_Standing;
			}
			break;

		case EMilOrgAIState::Withdraw:
			if (!Perception.bMoving)
			{
				// Angekommen: neue Stellung, Gefechtshaltung
				Memory.State = EMilOrgAIState::Hold;
				Actions.bSetPosture = true;
				Actions.Posture = EngagePosture;
			}
			break;
		}
		return Actions;
	}

	FMilOrgAIActions Decide(FMilOrgAIMemory& Memory, const FMilOrgAIPerception& Perception, const FMilOrgAIParams& Params, float DeltaSeconds)
	{
		FMilOrgAIActions Actions = DecideCore(Memory, Perception, Params, DeltaSeconds);
		if (!Params.bUseVehicles || Perception.ActiveUnits <= 0)
		{
			return Actions;
		}
		const bool bMounted = Perception.MountedUnits * 2 > Perception.ActiveUnits;
		// Ausgefallene Fahrzeuge verlassen
		Actions.bDismountDisabled = Perception.bVehicleDisabled;
		// Kontakt aufgesessen: absitzen (Fahrer/Schuetze bleiben zur Feuerunterstuetzung); laufender Auftrag ohne Aufsitzen
		if (Perception.bContact && Perception.MountedUnits > 0)
		{
			Actions.bDismountKeepCrew = true;
			Memory.bAwaitingMount = false;
		}
		// Warten aufs Aufsitzen: zurueckgehaltenen Auftrag erteilen, sobald aufgesessen (bzw. Zeitgrenze, Kontakt)
		if (Memory.bAwaitingMount)
		{
			Memory.MountWait += DeltaSeconds;
			// Freigabe, wenn niemand mehr einsteigt (alle Plaetze belegt bzw. alle drin), nach der Zeitgrenze oder bei Kontakt
			const bool bMountDone = Perception.MountedUnits > 0 && Perception.BoardingUnits == 0 && Memory.MountWait > DeltaSeconds;
			if (bMountDone || Memory.MountWait >= Params.MountTimeout || Perception.bContact)
			{
				Memory.bAwaitingMount = false;
				Actions.bOrder = true;
				Actions.OrderType = Memory.PendingOrderType;
				Actions.OrderParameter = Memory.PendingOrderParameter;
				Actions.OrderTarget = Memory.PendingOrderTarget;
			}
			else
			{
				Actions.bOrder = false;
			}
			return Actions;
		}
		// Weite Bewegung zu Fuss, ohne Kontakt, mit fahrbereiten Fahrzeugen: erst aufsitzen, Auftrag zurueckhalten
		if (Actions.bOrder && !Perception.bContact && !bMounted && Perception.bHasDrivableVehicles
			&& Actions.OrderType != MilSimTags::Command_Hold
			&& FVector::Dist2D(Perception.OwnCentroid, Actions.OrderTarget) > Params.MountDistance)
		{
			Memory.bAwaitingMount = true;
			Memory.MountWait = 0.f;
			Memory.PendingOrderType = Actions.OrderType;
			Memory.PendingOrderParameter = Actions.OrderParameter;
			Memory.PendingOrderTarget = Actions.OrderTarget;
			Actions.bOrder = false;
			Actions.bMount = true;
		}
		return Actions;
	}

	bool ShouldRequestFireSupport(FMilOrgAIMemory& Memory, const FMilOrgAIPerception& Perception, const FMilOrgAIParams& Params,
		float DeltaSeconds, FVector& OutTarget)
	{
		Memory.FireSupportCooldown = FMath::Max(0.f, Memory.FireSupportCooldown - DeltaSeconds);
		if (!Params.bRequestFireSupport || Memory.FireSupportCooldown > 0.f || !Perception.bContact
			|| FMath::Max(Perception.KnownEnemies, Perception.EnemiesAtTarget) < Params.FireSupportMinEnemies
			|| FVector::Dist2D(Perception.OwnCentroid, Perception.EnemyCentroid) < Params.FireSupportMinDistance)
		{
			return false;
		}
		Memory.FireSupportCooldown = Params.FireSupportInterval;
		OutTarget = Perception.EnemyCentroid;
		return true;
	}
}
