#include "MilMoraleSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilTacticalProfile.h"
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
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();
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
	SurrenderAccumulator += StepSeconds;
	if (SurrenderAccumulator >= 1.f)
	{
		SurrenderAccumulator = 0.f;
		CheckSurrender();
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId, TInlineAllocator<8>> ToHalt;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (!MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			continue;
		}
		FMilUnitMorale& Morale = Store.GetMoraleMutable()[i];
		// Haltung nach Lage (UT-M4): Die Schwelle, ab der sich ein Soldat hinwirft, haengt an der
		// Deckungsprioritaet seines Verbandes (UT-M1) - wer Deckung hochhaelt, geht frueher zu Boden.
		// Grundlast (2026-11-15): die Parameter nur kopieren, wenn das Profil sie aendert (selten)
		const FMilMoraleParams* ParamsPtr = &Store.GetStats()[i].Morale;
		FMilMoraleParams Adjusted;
		// Das Profil kann die Schwellen nur senken, nie unter LowestProfileProne. Wer nicht liegt und darunter
		// unterdrueckt ist, wird davon nicht beruehrt - die Suche ueber die Gliederung entfaellt dann (das ist
		// fast jeder Soldat in fast jedem Schritt; vorher kostete sie im Lastfall Mech rund 0,3 ms je Schritt).
		static const float LowestProfileProne = 2.f * FMath::Min(
			FMath::Min(MilSim::Tactical::CoverSuppressionThreshold(EMilCoverPriority::Low), MilSim::Tactical::CoverSuppressionThreshold(EMilCoverPriority::Normal)),
			FMath::Min(MilSim::Tactical::CoverSuppressionThreshold(EMilCoverPriority::High), MilSim::Tactical::CoverSuppressionThreshold(EMilCoverPriority::VeryHigh)));
		const bool bProfileMatters = Morale.bSuppressedProne || Morale.Suppression >= LowestProfileProne;
		if (const UMilTacticalProfile* Profile = OrganizationSubsystem && bProfileMatters
			? OrganizationSubsystem->GetProfileOfUnit(Store.GetIdentities()[i].Id) : nullptr)
		{
			// Dieselbe Schwelle wie fuer die Deckungssuche, aber nie hoeher als der Wert der Einheit
			Adjusted = *ParamsPtr;
			Adjusted.ProneSuppression = FMath::Min(Adjusted.ProneSuppression,
				MilSim::Tactical::CoverSuppressionThreshold(Profile->CoverPriority) * 2.f);
			Adjusted.StandUpSuppression = FMath::Min(Adjusted.StandUpSuppression, Adjusted.ProneSuppression * 0.5f);
			ParamsPtr = &Adjusted;
		}
		const FMilUnitStats& Stats = Store.GetStats()[i];
		const FMilMoraleParams& Params = *ParamsPtr;
		const MilSim::Morale::FTickResult Result = MilSim::Morale::Tick(Morale, Params, StepSeconds);
		FMilUnitPosture& Posture = Store.GetPosturesMutable()[i];

		// Haltung nach Bedrohung (UT-M4): Wer im Stehen Feuer abbekommt, geht in die Knie - lange bevor er
		// sich bei hoher Unterdrueckung ganz hinwirft (ProneSuppression).
		//
		// Ausloeser ist **die eigene Unterdrueckung**, nicht blosser Sichtkontakt. Das ist Absicht: Wuerde
		// schon der Anblick eines Gegners zum Knien fuehren, kaeme ein Feuerschlag zu spaet - die Zielperson
		// waere bereits klein, und die Beinahetreffer gingen hoch ueber sie hinweg. So trifft der erste Feuer-
		// stoss noch den Stehenden, und erst danach geht er tiefer.
		// Nicht bei eigenem Feuerauftrag: Wer niederhaelt, bleibt in seiner Stellung. Und nicht, wer gerade
		// eine Deckung ansteuert - der soll den Weg zuegig zu Ende gehen statt kniend hinzukriechen.
		// Deckungszustand erst fragen, wenn alles andere schon fuer das Knien spricht (zwei Kartenzugriffe)
		auto IsHeadingForCover = [&]()
		{
			return CoverSubsystem && CoverSubsystem->IsUsingCover(Store.GetIdentities()[i].Id)
				&& !CoverSubsystem->IsInCover(Store.GetIdentities()[i].Id);
		};
		if (!Result.bGoProne && Posture.Target == MilSimTags::Posture_Standing
			&& Store.GetCombat()[i].FireMode == EMilFireMode::Normal
			&& Morale.Suppression >= KneelSuppression
			&& Store.GetMovements()[i].Velocity.Size2D() < 10.f && !IsHeadingForCover())
		{
			MilSim::Posture::Request(Posture, MilSimTags::Posture_Kneeling, Stats);
		}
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
	const bool bCouldAct = Before == MilSimTags::Condition_Healthy || Before == MilSimTags::Condition_Wounded; // gefangen zaehlt als Ausfall (N-M6)
	const bool bCanAct = After == MilSimTags::Condition_Healthy || After == MilSimTags::Condition_Wounded;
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
			MilSim::Morale::ApplyMoraleLoss(Store.GetMoraleMutable()[Index], Params.CasualtyMoraleLoss * Store.GetExperience()[Index].Factors.MoraleLoss);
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
			MilSim::Morale::ApplyMoraleLoss(Store.GetMoraleMutable()[Index], Store.GetStats()[Index].Morale.LeaderLossMoraleLoss * Store.GetExperience()[Index].Factors.MoraleLoss);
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

void UMilMoraleSubsystem::CheckSurrender()
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId> Surrendering;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (!Store.GetMorale()[i].bBroken || !MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			continue;
		}
		const FVector Here = Store.GetTransforms()[i].Location;
		const FGameplayTag& Faction = Store.GetIdentities()[i].Faction;
		int32 Enemies = 0;
		bool bFriendNear = false;
		for (int32 j = 0; j < Store.Num() && !bFriendNear; ++j)
		{
			if (j == i || !MilSim::Health::CanAct(Store.GetHealth()[j]))
			{
				continue;
			}
			const double DistSq = FVector::DistSquared2D(Here, Store.GetTransforms()[j].Location);
			if (Store.GetIdentities()[j].Faction == Faction)
			{
				bFriendNear = DistSq < FMath::Square(SurrenderFriendRadius);
			}
			else if (DistSq < FMath::Square(SurrenderEnemyRadius))
			{
				++Enemies;
			}
		}
		if (!bFriendNear && Enemies >= SurrenderEnemies)
		{
			Surrendering.Add(Store.GetIdentities()[i].Id);
		}
	}
	for (const FMilUnitId Unit : Surrendering)
	{
		UnitSubsystem->CaptureUnit(Unit);
		++Surrendered;
	}
}
