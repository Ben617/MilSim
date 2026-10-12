#include "MilUnitSubsystem.h"
#include "MilUnitDefinition.h"
#include "MilSimLog.h"
#include "MilGameplayTags.h"
#include "MilWeaponDefinition.h"
#include "MilWeaponCycle.h"
#include "MilSimSettings.h"
#include "MilExperience.h"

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
	// Erfahrung und Handgranaten (N-M1/N-M4)
	if (const UMilExperienceDefinition* Experience = GetExperienceDefinition())
	{
		MilSim::Experience::SetLevel(*Store.FindExperienceMutable(Id), Experience->Levels,
			Definition.StartExperienceLevel >= 0 ? Definition.StartExperienceLevel : Experience->DefaultLevel);
	}
	Store.FindCombatMutable(Id)->Grenades = Definition.GrenadeCount;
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

const UMilExperienceDefinition* UMilUnitSubsystem::GetExperienceDefinition() const
{
	if (!bExperienceLoaded)
	{
		bExperienceLoaded = true;
		ExperienceDefinition = GetDefault<UMilSimSettings>()->ExperienceDefinition.LoadSynchronous();
	}
	return ExperienceDefinition;
}

void UMilUnitSubsystem::SetExperienceLevel(FMilUnitId Id, int32 Level)
{
	const UMilExperienceDefinition* Experience = GetExperienceDefinition();
	if (FMilUnitExperience* Unit = Store.FindExperienceMutable(Id); Unit && Experience)
	{
		MilSim::Experience::SetLevel(*Unit, Experience->Levels, Level);
	}
}

bool UMilUnitSubsystem::AddExperience(FMilUnitId Id, float Points)
{
	const UMilExperienceDefinition* Experience = GetExperienceDefinition();
	FMilUnitExperience* Unit = Store.FindExperienceMutable(Id);
	if (!Experience || !Unit || !Store.CanAct(Id) || !MilSim::Experience::AddPoints(*Unit, Experience->Levels, Points))
	{
		return false;
	}
	UE_LOG(LogMilSim, Log, TEXT("Einheit %s steigt auf: %s (%.0f Punkte)"), *Id.ToString(), *Experience->Levels[Unit->Level].DisplayName.ToString(), Unit->Points);
	OnExperienceLevelUp.Broadcast(Id, Unit->Level);
	return true;
}

FString UMilUnitSubsystem::GetExperienceName(FMilUnitId Id, bool bShort) const
{
	const UMilExperienceDefinition* Experience = GetExperienceDefinition();
	const FMilUnitExperience* Unit = Store.FindExperience(Id);
	if (!Experience || !Unit || !Experience->Levels.IsValidIndex(Unit->Level))
	{
		return FString();
	}
	return bShort ? Experience->Levels[Unit->Level].ShortName : Experience->Levels[Unit->Level].DisplayName.ToString();
}

void UMilUnitSubsystem::CaptureUnit(FMilUnitId Id)
{
	FMilUnitHealth* Health = Store.FindHealthMutable(Id);
	if (!Health || !MilSim::Health::CanAct(*Health))
	{
		return;
	}
	const FGameplayTag Before = Health->Condition;
	Health->Condition = MilSimTags::Condition_Captured;
	Store.FindPathMutable(Id)->Reset();
	FMilUnitMovement* Movement = Store.FindMovementMutable(Id);
	Movement->Velocity = FVector::ZeroVector;
	Movement->DesiredSpeed = 0.f;
	Store.FindOrderStateMutable(Id)->State = MilSimTags::UnitState_Idle;
	Store.FindWeaponStateMutable(Id)->ReloadRemaining = 0.f;
	Store.FindCombatMutable(Id)->Target = FMilUnitId();
	Store.FindCombatMutable(Id)->CloseCombatTarget = FMilUnitId();
	UE_LOG(LogMilSim, Log, TEXT("Einheit %s ergibt sich (gefangen)"), *Id.ToString());
	OnUnitConditionChanged.Broadcast(Id, Before, Health->Condition);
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
