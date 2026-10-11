#include "MilMoraleSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMorale.h"
#include "MilOrganizationSubsystem.h"
#include "MilPosture.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilMoraleSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilMoraleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	CommandSubsystem = Collection.InitializeDependency<UMilCommandSubsystem>();
	UnitSubsystem->OnUnitConditionChanged.AddUObject(this, &UMilMoraleSubsystem::HandleUnitConditionChanged);
	OrganizationSubsystem->OnCommanderLost.AddUObject(this, &UMilMoraleSubsystem::HandleCommanderLost);
}

void UMilMoraleSubsystem::Deinitialize()
{
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitConditionChanged.RemoveAll(this);
	}
	Super::Deinitialize();
}

FMilOrgId UMilMoraleSubsystem::RootOf(FMilOrgId Org) const
{
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	while (const FMilOrgNode* Node = Model.FindOrg(Org))
	{
		if (!Node->Parent.IsValid())
		{
			break;
		}
		Org = Node->Parent;
	}
	return Org;
}

void UMilMoraleSubsystem::SimulateStep(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId, TInlineAllocator<8>> ToHalt;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (!MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			continue;
		}
		FMilUnitMorale& Morale = Store.GetMoraleMutable()[i];
		const FMilUnitStats& Stats = Store.GetStats()[i];
		const MilSim::Morale::FTickResult Result = MilSim::Morale::Tick(Morale, Stats.Morale, StepSeconds);
		FMilUnitPosture& Posture = Store.GetPosturesMutable()[i];
		if (Result.bGoProne)
		{
			// Unter Beschuss hinwerfen; vorherige Haltung fuer das Aufstehen merken
			Morale.PostureBeforeSuppression = Posture.Target;
			MilSim::Posture::Request(Posture, MilSimTags::Posture_Prone, Stats);
			++NumWentProne;
		}
		if (Result.bStandUp && Morale.PostureBeforeSuppression.IsValid() && Posture.Target == MilSimTags::Posture_Prone)
		{
			MilSim::Posture::Request(Posture, Morale.PostureBeforeSuppression, Stats);
		}
		if (Result.bBroke)
		{
			// Moral gebrochen: Auftrag abbrechen, anhalten, hinlegen (bleibt liegen bis zur Erholung)
			ToHalt.Add(Store.GetIdentities()[i].Id);
			Morale.PostureBeforeSuppression = MilSimTags::Posture_Prone;
			MilSim::Posture::Request(Posture, MilSimTags::Posture_Prone, Stats);
			++NumBroke;
		}
	}
	if (!ToHalt.IsEmpty())
	{
		CommandSubsystem->HaltUnits(ToHalt);
		UE_LOG(LogMilSimCommand, Log, TEXT("Moral gebrochen: %d Einheiten brechen ab"), ToHalt.Num());
	}
}

void UMilMoraleSubsystem::HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After)
{
	const bool bCouldAct = Before != MilSimTags::Condition_Incapacitated && Before != MilSimTags::Condition_Dead;
	const bool bCanAct = After != MilSimTags::Condition_Incapacitated && After != MilSimTags::Condition_Dead;
	if (!bCouldAct || bCanAct)
	{
		return; // nur der Uebergang zu "ausgefallen" zaehlt
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitTransform* Where = Store.FindTransform(Unit);
	const FMilUnitIdentity* Victim = Store.FindIdentity(Unit);
	const FMilOrgId VictimOrg = Model.GetOrgOfUnit(Unit);
	if (!Where || !Victim || !VictimOrg.IsValid())
	{
		return;
	}
	// Kameraden des obersten Verbandes im Umkreis
	TArray<FMilUnitId> Comrades;
	Model.CollectUnitsRecursive(RootOf(VictimOrg), Comrades);
	for (const FMilUnitId Comrade : Comrades)
	{
		const int32 Index = Store.IndexOf(Comrade);
		if (Index == INDEX_NONE || Comrade == Unit || !MilSim::Health::CanAct(Store.GetHealth()[Index]))
		{
			continue;
		}
		const FMilMoraleParams& Params = Store.GetStats()[Index].Morale;
		if (FVector::DistSquared2D(Store.GetTransforms()[Index].Location, Where->Location) <= FMath::Square(Params.CasualtyRadius))
		{
			MilSim::Morale::ApplyMoraleLoss(Store.GetMoraleMutable()[Index], Params.CasualtyMoraleLoss);
		}
	}
}

void UMilMoraleSubsystem::HandleCommanderLost(FMilOrgId Org, FMilUnitId Lost, FMilUnitId Successor)
{
	// Fuehrerausfall (tatsaechlicher Befehlshaber, unabhaengig von der Rolle): ganzer gefuehrter Verband
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId> Led;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Led);
	for (const FMilUnitId Member : Led)
	{
		const int32 Index = Store.IndexOf(Member);
		if (Index != INDEX_NONE && Member != Lost && MilSim::Health::CanAct(Store.GetHealth()[Index]))
		{
			MilSim::Morale::ApplyMoraleLoss(Store.GetMoraleMutable()[Index], Store.GetStats()[Index].Morale.LeaderLossMoraleLoss);
		}
	}
}

float UMilMoraleSubsystem::ComputeReadiness(FMilOrgId Org) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Units;
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Org, Units);
	if (Units.IsEmpty())
	{
		return 0.f;
	}
	int32 Active = 0, Rounds = 0, FullRounds = 0;
	float MoraleSum = 0.f;
	for (const FMilUnitId Unit : Units)
	{
		const int32 Index = Store.IndexOf(Unit);
		if (Index == INDEX_NONE)
		{
			continue;
		}
		const FMilUnitWeaponState& Weapon = Store.GetWeaponStates()[Index];
		FullRounds += Weapon.Magazines.Num() * Store.GetWeaponStats()[Index].MagazineCapacity;
		if (!MilSim::Health::CanAct(Store.GetHealth()[Index]))
		{
			continue;
		}
		++Active;
		Rounds += MilSim::Weapons::TotalRounds(Weapon);
		MoraleSum += Store.GetMorale()[Index].Morale;
	}
	return Active == 0 ? 0.f : MilSim::Morale::Readiness(static_cast<float>(Active) / Units.Num(),
		FullRounds > 0 ? static_cast<float>(Rounds) / FullRounds : 1.f, MoraleSum / Active);
}
