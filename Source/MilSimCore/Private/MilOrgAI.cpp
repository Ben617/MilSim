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

namespace MilSim::OrgAI
{
	FMilOrgAIActions Decide(FMilOrgAIMemory& Memory, const FMilOrgAIPerception& Perception, const FMilOrgAIParams& Params, float DeltaSeconds)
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
		const bool bSuperior = Params.bCanAttack && Perception.KnownEnemies > 0
			&& Perception.ActiveUnits >= Params.AttackStrengthRatio * Perception.KnownEnemies;
		const bool bCanWithdraw = !Memory.bHasWithdrawn && Losses >= Params.WithdrawLossFraction;

		// Bei Kontakt: angreifen (ueberlegen) oder Gefecht aus der Stellung
		auto EnterContact = [&]()
		{
			Actions.bSetROE = true;
			Actions.ROE = MilSimTags::ROE_FireAtWill;
			if (bSuperior)
			{
				Memory.State = EMilOrgAIState::Attack;
				Actions.bOrder = true;
				Actions.OrderType = MilSimTags::Command_Assault;
				Actions.OrderTarget = Perception.EnemyCentroid;
			}
			else
			{
				Memory.State = EMilOrgAIState::Engage;
				Actions.bSetPosture = true;
				Actions.Posture = EngagePosture;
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
				// Unterlegen: Angriff einstellen, aus der Stellung kaempfen
				Memory.State = EMilOrgAIState::Engage;
				Actions.bOrder = true;
				Actions.OrderType = MilSimTags::Command_Hold;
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
				Actions.bMove = true;
				Actions.bMoveFast = true;
				Actions.MoveTarget = Perception.OwnCentroid + Away * Params.WithdrawDistance;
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
}
