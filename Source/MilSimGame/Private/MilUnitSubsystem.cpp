#include "MilUnitSubsystem.h"
#include "MilUnitDefinition.h"
#include "MilSimLog.h"
#include "MilGameplayTags.h"
#include "MilWeaponDefinition.h"
#include "MilWeaponCycle.h"
#include "MilSimSettings.h"

bool UMilUnitSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilUnitSubsystem::Deinitialize()
{
	OnUnitCreated.Clear();
	OnUnitRemoved.Clear();
	OnUnitConditionChanged.Clear();
	Store.Reset();
	Super::Deinitialize();
}

FMilUnitId UMilUnitSubsystem::CreateUnit(const UMilUnitDefinition& Definition, const FMilUnitSpawnParams& Params)
{
	const FMilWeaponStats* Weapon = Definition.PrimaryWeapon ? &Definition.PrimaryWeapon->Stats : nullptr;
	FMilUnitSpawnParams FinalParams = Params;
	if (!FinalParams.Posture.IsValid())
	{
		FinalParams.Posture = Definition.DefaultPosture;
	}
	if (!FinalParams.ROE.IsValid())
	{
		FinalParams.ROE = GetDefault<UMilSimSettings>()->DefaultROE;
	}
	const FMilUnitId Id = Store.Add(Definition.GetPrimaryAssetId(), Definition.Stats, FinalParams, Weapon, Definition.MagazineCount);
	UE_LOG(LogMilSim, Verbose, TEXT("Einheit %s erzeugt (%s) bei %s"), *Id.ToString(), *Definition.GetName(), *Params.Location.ToCompactString());
	OnUnitCreated.Broadcast(Id);
	return Id;
}

bool UMilUnitSubsystem::RemoveUnit(FMilUnitId Id)
{
	if (!Store.Contains(Id))
	{
		return false;
	}
	OnUnitRemoved.Broadcast(Id); // vor dem Entfernen, damit Empfaenger noch Daten lesen koennen
	return Store.Remove(Id);
}

void UMilUnitSubsystem::ApplyDamage(FMilUnitId Id, float Damage)
{
	FMilUnitHealth* Health = Store.FindHealthMutable(Id);
	const FMilUnitStats* Stats = Store.FindStats(Id);
	if (!Health || !Stats)
	{
		return;
	}
	const FGameplayTag Before = Health->Condition;
	if (!MilSim::Health::ApplyDamage(*Health, Damage, *Stats))
	{
		return;
	}
	const FGameplayTag After = Health->Condition;
	UE_LOG(LogMilSim, Log, TEXT("Einheit %s: %s -> %s (%.0f/%.0f)"), *Id.ToString(), *Before.ToString(), *After.ToString(), Health->Health, Health->MaxHealth);

	if (!MilSim::Health::CanAct(*Health))
	{
		// Ausgefallene Einheiten bewegen sich nicht mehr und brechen das Nachladen ab
		Store.FindPathMutable(Id)->Reset();
		FMilUnitMovement* Movement = Store.FindMovementMutable(Id);
		Movement->Velocity = FVector::ZeroVector;
		Movement->DesiredSpeed = 0.f;
		FMilUnitOrderState* Order = Store.FindOrderStateMutable(Id);
		Order->State = MilSimTags::UnitState_Idle;
		Store.FindWeaponStateMutable(Id)->ReloadRemaining = 0.f;
	}
	OnUnitConditionChanged.Broadcast(Id, Before, After);
}
