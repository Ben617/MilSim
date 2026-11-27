#include "MilMedicalSubsystem.h"
#include "Engine/World.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilLogisticsSubsystem.h"
#include "MilScenarioSettingsActor.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilMedicalSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilMedicalSubsystem::Deinitialize()
{
	Casualties.Reset();
	MedicTargets.Reset();
	Treating.Reset();
	Super::Deinitialize();
}

bool UMilMedicalSubsystem::IsEnabled() const
{
	const AMilScenarioSettingsActor* Scenario = AMilScenarioSettingsActor::Find(GetWorld());
	return Scenario && Scenario->bWounding;
}

bool UMilMedicalSubsystem::ShouldSurvive(FMilUnitId Unit)
{
	if (!IsEnabled() || Casualties.Contains(Unit))
	{
		return false; // ein schon Verwundeter stirbt am naechsten Treffer
	}
	const uint32 Hash = HashCombine(GetTypeHash(Unit), ++HitCounter * 2654435761u);
	return static_cast<float>(Hash % 1000u) / 1000.f < GetDefault<UMilSimSettings>()->WoundSurvivalChance;
}

void UMilMedicalSubsystem::AddCasualty(FMilUnitId Unit)
{
	if (!Casualties.Contains(Unit))
	{
		Casualties.Add(Unit);
		UE_LOG(LogMilSim, Log, TEXT("%s schwer verwundet"), *Unit.ToString());
	}
}

float UMilMedicalSubsystem::DownLimitSeconds(FMilUnitId Unit)
{
	// reproduzierbar je Soldat: Streuung aus der Kennung
	const uint32 Hash = ::GetTypeHash(Unit.Value * 2654435761u);
	return DownMinSeconds + DownSpreadSeconds * static_cast<float>(Hash % 1000u) / 1000.f;
}

void UMilMedicalSubsystem::UpdateDown(float Seconds)
{
	UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (!Units)
	{
		return;
	}
	const FMilUnitStore& Store = Units->GetStore();
	TArray<FMilUnitId> Dying;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitId Id = Store.GetIdentities()[i].Id;
		if (Store.GetHealth()[i].Condition != MilSimTags::Condition_Incapacitated || Casualties.Contains(Id))
		{
			continue;
		}
		float& Down = DownSeconds.FindOrAdd(Id);
		Down += Seconds;
		if (Down >= DownLimitSeconds(Id))
		{
			Dying.Add(Id);
		}
	}
	// wer nicht mehr kampfunfaehig ist (tot, geheilt, entfernt), faellt aus der Liste
	for (auto It = DownSeconds.CreateIterator(); It; ++It)
	{
		const FMilUnitHealth* Health = Store.FindHealth(It.Key());
		if (!Health || Health->Condition != MilSimTags::Condition_Incapacitated)
		{
			It.RemoveCurrent();
		}
	}
	for (const FMilUnitId Id : Dying)
	{
		if (const FMilUnitHealth* Health = Store.FindHealth(Id))
		{
			Units->ApplyDamage(Id, Health->MaxHealth * 10.f);
			UE_LOG(LogMilSim, Log, TEXT("Einheit %s: an der Verwundung gestorben (%.0f s kampfunfaehig)"), *Id.ToString(), DownSeconds.FindRef(Id));
			DownSeconds.Remove(Id);
			++DiedOfWounds;
		}
	}
}

void UMilMedicalSubsystem::SimulateStep(float StepSeconds)
{
	DownAccumulator += StepSeconds;
	if (DownAccumulator >= 1.f)
	{
		const float Seconds = DownAccumulator;
		DownAccumulator = 0.f;
		UpdateDown(Seconds);
	}
	if (Casualties.IsEmpty())
	{
		return;
	}
	FollowVehicles();
	Accumulator += StepSeconds;
	if (Accumulator >= 1.f)
	{
		Accumulator -= 1.f;
		Evaluate();
	}
}

void UMilMedicalSubsystem::FollowVehicles()
{
	// Aufgenommene Verwundete fahren mit (Einheitenspeicher bleibt Quelle der Wahrheit)
	UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	for (const TPair<FMilUnitId, FCasualty>& Pair : Casualties)
	{
		if (!Pair.Value.Vehicle.IsValid())
		{
			continue;
		}
		const FMilVehicleTransform* VT = Vehicles->GetStore().FindTransform(Pair.Value.Vehicle);
		if (FMilUnitTransform* T = Units->GetStoreMutable().FindTransformMutable(Pair.Key); T && VT)
		{
			T->Location = VT->Location;
		}
	}
}

void UMilMedicalSubsystem::Evaluate()
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	FMilUnitStore& Store = Units->GetStoreMutable();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>();
	const UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>();
	UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	FGameplayTagContainer MedicAbility;
	MedicAbility.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Medic"), false));
	static const FGameplayTag MedicalCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.MedicalTransport"), false);

	TArray<FMilUnitId> Keys;
	Casualties.GetKeys(Keys);
	Keys.Sort();
	// 1) Zustand der Verwundeten: tot, verbluten, Verbandsplatz
	for (const FMilUnitId Unit : Keys)
	{
		FCasualty& C = Casualties[Unit];
		const FMilUnitHealth* Health = Store.FindHealth(Unit);
		if (!Health || Health->Condition == MilSimTags::Condition_Dead)
		{
			Casualties.Remove(Unit);
			continue;
		}
		if (C.Depot != INDEX_NONE)
		{
			C.Recover += 1.f;
			if (C.Recover >= Settings->WoundRecoverSeconds)
			{
				// wieder einsatzfaehig (halbe Lebenspunkte)
				FMilUnitHealth* Mutable = Store.FindHealthMutable(Unit);
				const FGameplayTag Before = Mutable->Condition;
				Mutable->Health = Mutable->MaxHealth * 0.5f;
				Mutable->Condition = MilSim::Health::ConditionFor(Mutable->Health, *Store.FindStats(Unit));
				Units->OnUnitConditionChanged.Broadcast(Unit, Before, Mutable->Condition);
				Casualties.Remove(Unit);
				++Recovered;
				UE_LOG(LogMilSim, Log, TEXT("%s am Verbandsplatz versorgt, wieder einsatzfaehig"), *Unit.ToString());
			}
			continue;
		}
		if (!C.bStabilized && !C.Vehicle.IsValid())
		{
			C.Bleed += 1.f;
			if (C.Bleed >= Settings->BleedOutSeconds)
			{
				Casualties.Remove(Unit);
				++BledOut;
				Units->ApplyDamage(Unit, 100000.f);
				UE_LOG(LogMilSim, Log, TEXT("%s ohne Versorgung gestorben"), *Unit.ToString());
				continue;
			}
		}
	}
	Treating.Reset();
	// 2) Erste Hilfe: Sanitaeter laufen hin (bis MedicRange), jeder handlungsfaehige Soldat der Seite daneben hilft (halbe Geschwindigkeit)
	for (const FMilUnitId Unit : Keys)
	{
		FCasualty* C = Casualties.Find(Unit);
		const FMilUnitTransform* T = Store.FindTransform(Unit);
		if (!C || !T || C->bStabilized || C->Vehicle.IsValid() || C->Depot != INDEX_NONE)
		{
			continue;
		}
		const FGameplayTag Faction = Store.FindIdentity(Unit)->Faction;
		bool bHasHelper = false;
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			const FMilUnitId Helper = Store.GetIdentities()[i].Id;
			if (Store.GetIdentities()[i].Faction != Faction || !Store.CanAct(Helper) || (Crew && Crew->IsInVehicle(i)))
			{
				continue;
			}
			const float Distance = static_cast<float>(FVector::Dist2D(Store.GetTransforms()[i].Location, T->Location));
			const bool bMedic = Units->HasAnyAbility(Helper, MedicAbility);
			if (Distance <= 250.f)
			{
				C->Treatment += bMedic ? 1.f : 0.5f;
				// Darstellung: Sanitaeter und der erste Helfer knien am Verwundeten (nicht jeder Umstehende)
				if (bMedic || !bHasHelper)
				{
					Treating.Add(Helper);
					bHasHelper = true;
				}
			}
			else if (bMedic && Distance <= Settings->MedicRange && Commands)
			{
				FMilUnitId& Target = MedicTargets.FindOrAdd(Helper);
				if (Target != Unit && (!Target.IsValid() || !Casualties.Contains(Target) || Casualties[Target].bStabilized))
				{
					Target = Unit;
					FMilCommandRequest Move;
					Move.IssuerFaction = Faction;
					Move.CommandType = MilSimTags::Command_MoveFast;
					Move.bImmediate = true;
					Move.Units = { Helper };
					Move.TargetLocation = T->Location;
					Commands->SubmitRequest(Move);
				}
			}
		}
		if (C->Treatment >= Settings->FirstAidSeconds)
		{
			C->bStabilized = true;
			UE_LOG(LogMilSim, Log, TEXT("%s stabilisiert"), *Unit.ToString());
		}
	}
	// 3) Sanitaetsfahrzeuge: stehend Verwundete im Umkreis aufnehmen (bis zur Zahl der Mitfahrersitze), am eigenen Depot abgeben
	if (!Vehicles)
	{
		return;
	}
	const FMilVehicleStore& VStore = Vehicles->GetStore();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Def = VStore.GetDefinitions()[v];
		if (!Def || !Def->HasCapability(MedicalCap) || VStore.GetStates()[v].bDestroyed || FMath::Abs(VStore.GetMotions()[v].Speed) > 20.f)
		{
			continue;
		}
		const FMilVehicleId Id = VStore.GetIdentities()[v].Id;
		const FVector Location = VStore.GetTransforms()[v].Location;
		const FGameplayTag Faction = VStore.GetIdentities()[v].Faction;
		const int32 Depot = Logistics ? Logistics->FindDepotAt(Location, Faction) : INDEX_NONE;
		int32 Aboard = 0;
		for (TPair<FMilUnitId, FCasualty>& Pair : Casualties)
		{
			if (Pair.Value.Vehicle != Id)
			{
				continue;
			}
			if (Depot != INDEX_NONE)
			{
				Pair.Value.Vehicle = FMilVehicleId();
				Pair.Value.Depot = Depot;
				Store.FindTransformMutable(Pair.Key)->Location = Logistics->GetDepots()[Depot].Location;
				UE_LOG(LogMilSim, Log, TEXT("%s am Verbandsplatz abgegeben"), *Pair.Key.ToString());
			}
			else
			{
				++Aboard;
			}
		}
		const int32 Capacity = Def->CountSeats(MilSimTags::SeatRole_Passenger);
		if (Depot != INDEX_NONE)
		{
			continue;
		}
		for (TPair<FMilUnitId, FCasualty>& Pair : Casualties)
		{
			const FMilUnitTransform* T = Store.FindTransform(Pair.Key);
			if (Aboard < Capacity && !Pair.Value.Vehicle.IsValid() && Pair.Value.Depot == INDEX_NONE && T
				&& Store.FindIdentity(Pair.Key)->Faction == Faction && FVector::Dist2D(T->Location, Location) <= Settings->MedicalPickupRange)
			{
				Pair.Value.Vehicle = Id;
				++Aboard;
				UE_LOG(LogMilSim, Log, TEXT("%s von %s aufgenommen"), *Pair.Key.ToString(), *Id.ToString());
			}
		}
	}
}
