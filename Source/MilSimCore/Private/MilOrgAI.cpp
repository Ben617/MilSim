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

		switch (Memory.State)
		{
		case EMilOrgAIState::Hold:
			if (Perception.bContact)
			{
				Memory.State = EMilOrgAIState::Engage;
				Actions.bSetPosture = true;
				Actions.Posture = EngagePosture;
				Actions.bSetROE = true;
				Actions.ROE = MilSimTags::ROE_FireAtWill;
			}
			break;

		case EMilOrgAIState::Engage:
			if (!Memory.bHasWithdrawn && Losses >= Params.WithdrawLossFraction)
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
