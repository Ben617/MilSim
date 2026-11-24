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
	case EMilOrgAIState::Delay:    return TEXT("Verzoegern");
	case EMilOrgAIState::Observe:  return TEXT("Beobachten");
	case EMilOrgAIState::Suppress: return TEXT("Niederhalten");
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

float FMilPlanOrder::DistanceToAxis(const FVector& Point) const
{
	if (Width <= 0.f)
	{
		return 0.f;
	}
	const FVector2D A(AxisStart);
	const FVector2D B(AxisEnd);
	const FVector2D P(Point);
	const FVector2D AB = B - A;
	const float LengthSq = AB.SizeSquared();
	if (LengthSq < 1.f)
	{
		return FVector2D::Distance(P, A);
	}
	const float T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / LengthSq, 0.f, 1.f);
	return FVector2D::Distance(P, A + AB * T);
}

bool FMilPlanOrder::IsInLane(const FVector& Point) const
{
	return Width > 0.f && DistanceToAxis(Point) <= 0.5f * Width;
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
		// Vorgabe aus dem Strategieplan (ST-M4): Reserve und Sicherung bleiben ohne Kontakt in ihrem Raum,
		// statt wie bisher von sich aus auf die naechste Feindgruppe vorzugehen. Mit Kontakt gilt weiter die
		// Entscheidung des Verbandes - der Plan schlaegt den Kontakt nicht aus dem Feld.
		const FMilPlanOrder& Plan = Perception.Plan;
		const bool bPlanHolds = Plan.bValid && Perception.Enemies.IsEmpty();
		if (bPlanHolds && (Plan.Task == EMilStrategyTask::Reserve || Plan.Task == EMilStrategyTask::Screen))
		{
			Decision.Mode = EMilCommandAIMode::Defend;
			Decision.Target = Plan.Task == EMilStrategyTask::Reserve ? Plan.Area : Plan.Target;
			return Decision;
		}
		int32 EnemyCount = 0;
		float EnemyStrength = 0.f;
		FVector EnemySum = FVector::ZeroVector;
		for (const FMilEnemyGroup& Group : Perception.Enemies)
		{
			EnemyCount += Group.Count;
			EnemyStrength += Group.StrengthOrCount();
			EnemySum += Group.Location * Group.Count;
		}
		// Kampfwert statt Kopfzahl (KA-M6); ohne gesetzte Werte bleibt es die Kopfzahl
		const float OwnStrength = Perception.OwnValue > 0.f ? Perception.OwnValue : static_cast<float>(Perception.ActiveUnits);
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
			// Mit Plan (ST-M4): Hauptstoss und Fesseln gehen auf das Ziel ihres Streifens vor, nicht auf das
			// Szenarioziel - bei der Umfassung zuerst auf den Zwischenpunkt. Die Verteidigung haelt ihre Linie.
			if (bPlanHolds && Strength >= 0.75f
				&& (Plan.Task == EMilStrategyTask::MainEffort || Plan.Task == EMilStrategyTask::Fixing))
			{
				Decision.Mode = EMilCommandAIMode::Attack;
				Decision.Target = Plan.bHasWaypoint && FVector::Dist2D(Perception.OwnCentroid, Plan.Waypoint) > Params.RetargetDistance
					? Plan.Waypoint : Plan.Target;
				return Decision;
			}
			Decision.Mode = Perception.bHasObjective && Strength >= 0.75f ? EMilCommandAIMode::Attack : EMilCommandAIMode::Defend;
			Decision.Target = Decision.Mode == EMilCommandAIMode::Attack ? Perception.Objective : Perception.OwnCentroid;
			return Decision;
		}
		// Fesseln (ST-M4): Der Verband bindet den Gegner vor seiner Front, er stoesst nicht durch - auch nicht
		// bei Ueberlegenheit. Der Durchstoss ist Sache des Schwerpunkts.
		if (Plan.bValid && Plan.Task == EMilStrategyTask::Fixing)
		{
			Decision.Mode = EMilCommandAIMode::Defend;
			Decision.Target = Perception.OwnCentroid;
			return Decision;
		}
		if (OwnStrength >= Params.AttackRatio * EnemyStrength)
		{
			// Schwerpunkt: schwaechste Gruppe, naehere bevorzugt (Gruppenstaerke + Entfernung je ClusterSize).
			// Mit Plan (ST-M4) zaehlen Gruppen im eigenen Streifen zuerst - der Verband bleibt in seinem Raum.
			float Best = TNumericLimits<float>::Max();
			bool bFoundInLane = false;
			for (const FMilEnemyGroup& Group : Perception.Enemies)
			{
				const bool bInLane = Plan.bValid && Plan.IsInLane(Group.Location);
				if (bFoundInLane && !bInLane)
				{
					continue;
				}
				const float Score = Group.StrengthOrCount() + FVector::Dist2D(Group.Location, Perception.OwnCentroid) / FMath::Max(1.f, Params.ClusterSize);
				if (bInLane && !bFoundInLane)
				{
					bFoundInLane = true;
					Best = Score;
					Decision.Target = Group.Location;
					continue;
				}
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
		// Kampfwert statt Kopfzahl (KA-M6): Panzerzug und Moersertrupp sind nicht mehr gleich stark. Ohne
		// gesetzte Werte bleibt es die alte Rechnung (Koepfe x Erfahrung, N-M7); die Erfahrung steckt im
		// Kampfwert schon drin und wird dann nicht zweimal gezaehlt.
		const float OwnStrength = Perception.OwnValue > 0.f
			? Perception.OwnValue : Perception.ActiveUnits * Perception.ExperienceFactor;
		const float EnemyStrength = Perception.EnemyValue > 0.f
			? Perception.EnemyValue : static_cast<float>(EnemyEstimate);
		const bool bSuperior = !bLowAmmo && Params.bCanAttack && Perception.KnownEnemies > 0
			&& OwnStrength >= FMath::Max(1.f, Params.AttackStrengthRatio * Perception.NightAttackFactor) * EnemyStrength;	// NA-M5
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
		// Unterlegen: der Gegner ist nach Kampfwert (bzw. Kopfzahl) staerker
		const bool bInferior = EnemyStrength > 0.f && OwnStrength < EnemyStrength;

		// Bei Kontakt: angreifen (ueberlegen) oder Gefecht aus der Stellung (unterlegen mit Taktiken: Verteidigen)
		// Verzoegern (KA-M7): Der Gegner ist nach Kampfwert deutlich ueberlegen, aber es bleibt Raum im Ruecken -
		// dann hinhaltend kaempfen statt stehend zu verteidigen oder gleich auszuweichen.
		const bool bShouldDelay = Params.bCanDelay && Params.bUseTactics && Params.DelayTactic.IsValid()
			&& Perception.bHasRoomBehind && EnemyStrength > 0.f
			&& EnemyStrength >= Params.DelayStrengthRatio * OwnStrength;
		// Koordination (KA-M7): Ein Nachbarverband desselben uebergeordneten Verbandes greift dasselbe Ziel an -
		// dann niederhalten statt eines zweiten Angriffs auf dasselbe Ziel.
		const bool bNeighbourHasIt = Params.bCoordinateWithNeighbours && Perception.bNeighbourAttacks
			&& FVector::Dist2D(Perception.NeighbourTarget, Perception.EnemyCentroid) <= Params.SameTargetDistance;

		auto EnterContact = [&]()
		{
			Actions.bSetROE = true;
			Actions.ROE = MilSimTags::ROE_FireAtWill;
			if (bNeighbourHasIt)
			{
				Memory.State = EMilOrgAIState::Suppress;
				Actions.bSetPosture = true;
				Actions.Posture = EngagePosture;
				Actions.bOrder = true;
				Actions.OrderType = MilSimTags::Command_Suppress;
				Actions.OrderTarget = Perception.EnemyCentroid;
			}
			else if (bSuperior)
			{
				Memory.State = EMilOrgAIState::Attack;
				OrderTactic(Params.AttackTactic, MilSimTags::Command_Assault, Perception.EnemyCentroid);
			}
			else if (bShouldDelay)
			{
				// Hinhaltend: Stellungsfolge vom Standort nach hinten (Taktik Verzoegern, T-M8)
				FVector Away = (Perception.OwnCentroid - Perception.EnemyCentroid) * FVector(1.f, 1.f, 0.f);
				Away = Away.IsNearlyZero() ? FVector(-1.f, 0.f, 0.f) : Away.GetSafeNormal();
				Memory.State = EMilOrgAIState::Delay;
				Actions.bSetPosture = true;
				Actions.Posture = EngagePosture;
				OrderTactic(Params.DelayTactic, MilSimTags::Command_Withdraw, Perception.OwnCentroid + Away * Params.DelayDistance);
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

		// Vorgabe aus dem Strategieplan (ST-M4): Reserve und Sicherung gehen ohne eigenen Kontakt nicht von
		// sich aus vor - auch nicht zur Unterstuetzung. Ohne Plan bleibt alles wie vor Kapitel ST.
		const bool bHeldBackByPlan = Perception.Plan.bValid && !Perception.bContact
			&& (Perception.Plan.Task == EMilStrategyTask::Reserve || Perception.Plan.Task == EMilStrategyTask::Screen);

		switch (Memory.State)
		{
		case EMilOrgAIState::Hold:
		case EMilOrgAIState::Patrol:
			if (Perception.bContact)
			{
				EnterContact();
			}
			else if (bHeldBackByPlan)
			{
				// im zugewiesenen Raum bleiben (Reserve: Verfuegungsraum, Sicherung: Streifen)
				Memory.State = EMilOrgAIState::Hold;
				const FVector Where = Perception.Plan.Task == EMilStrategyTask::Reserve
					? Perception.Plan.Area : Perception.Plan.Target;
				if (!Perception.bMoving && FVector::Dist2D(Perception.OwnCentroid, Where) > Params.RetargetDistance)
				{
					Actions.bOrder = true;
					Actions.OrderType = MilSimTags::Command_Move;
					Actions.OrderTarget = Where;
				}
			}
			else if (Params.bCanObserve && Params.bUseTactics && Params.ObserveTactic.IsValid() && Perception.bThreatNearby
				&& Perception.KnownEnemies == 0 && Perception.NearbyContacts == 0 && !Memory.bHasWithdrawn)
			{
				// Lage unklar (KA-M7): Bedrohung bekannt, aber nichts gesehen - beobachten statt blind vorzugehen
				Memory.State = EMilOrgAIState::Observe;
				Actions.bSetPosture = true;
				Actions.Posture = MilSimTags::Posture_Prone;
				OrderTactic(Params.ObserveTactic, MilSimTags::Command_Hold, Perception.ThreatCenter);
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

		case EMilOrgAIState::Delay:
		case EMilOrgAIState::Observe:
		case EMilOrgAIState::Suppress:
			if (!bCanWithdraw)
			{
				if (Perception.bContact && (bSuperior || (Memory.State != EMilOrgAIState::Suppress && bNeighbourHasIt)
					|| (Memory.State == EMilOrgAIState::Observe && Perception.KnownEnemies > 0)))
				{
					EnterContact();	// Lage geklaert oder Ueberlegenheit erreicht
				}
				else if (!Perception.bContact && Memory.SecondsSinceContact >= Params.DisengageSeconds && !Perception.bMoving)
				{
					Memory.State = EMilOrgAIState::Hold;
					Actions.bSetPosture = true;
					Actions.Posture = MilSimTags::Posture_Standing;
				}
				break;
			}
			Memory.State = EMilOrgAIState::Engage;	// hohe Verluste: weiter unten Ausweichen
			[[fallthrough]];

		case EMilOrgAIState::Attack:
			if (bCanWithdraw)
			{
				Memory.State = EMilOrgAIState::Engage; // weiter unten: Ausweichen
			}
			else if (Perception.bContact && Perception.KnownEnemies > 0 && bInferior)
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
		if (!Params.bRequestFireSupport || Memory.FireSupportCooldown > 0.f || !Perception.bContact)
		{
			return false;
		}
		// KA-M7: Liegt der Gegner in Deckung, hilft Steilfeuer und nicht mehr Gewehrfeuer - dann schon bei der
		// halben Mindestzahl anfordern. Ebenso, wenn er nach Kampfwert ueberlegen ist.
		const bool bEnemyInCover = Perception.EnemyCoverFraction >= Params.FireSupportCoverFraction;
		const float OwnStrength = Perception.OwnValue > 0.f
			? Perception.OwnValue : Perception.ActiveUnits * Perception.ExperienceFactor;
		const bool bOutgunned = Perception.EnemyValue > 0.f && Perception.EnemyValue > OwnStrength;
		const int32 MinEnemies = bEnemyInCover || bOutgunned
			? FMath::Max(1, Params.FireSupportMinEnemies / 2) : Params.FireSupportMinEnemies;
		if (FMath::Max(Perception.KnownEnemies, Perception.EnemiesAtTarget) < MinEnemies
			|| FVector::Dist2D(Perception.OwnCentroid, Perception.EnemyCentroid) < Params.FireSupportMinDistance)
		{
			return false;
		}
		Memory.FireSupportCooldown = Params.FireSupportInterval;
		OutTarget = Perception.EnemyCentroid;
		return true;
	}
}
