#include "MilUnitSubsystem.h"
#include "MilMedicalSubsystem.h"
#include "MilUnitDefinition.h"
#include "MilTraining.h"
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
	// Gewicht der Schutzausruestung mindert die Geschwindigkeit (E-M2)
	FMilUnitStats Stats = Definition.Stats;
	const float WeightFactor = FMath::Clamp(1.f - 0.005f * Stats.Protection.WeightKg, 0.5f, 1.f);
	Stats.MoveSpeed *= WeightFactor;
	Stats.FastMoveSpeed *= WeightFactor;
	// Kapitel AU: Koerperstufe auf Tempo und Erschoepfung (Regulaer = 1,0: Werte unveraendert)
	const UMilTrainingDefinition* Training = GetTrainingDefinition();
	int32 PhysicalLevel = INDEX_NONE;
	if (Training && !Training->PhysicalLevels.IsEmpty())
	{
		PhysicalLevel = FMath::Clamp(Definition.StartPhysicalLevel >= 0 ? Definition.StartPhysicalLevel : Training->DefaultPhysicalLevel,
			0, Training->PhysicalLevels.Num() - 1);
		const FMilPhysicalFactors& Physical = Training->PhysicalLevels[PhysicalLevel].Factors;
		ScalePhysicalStats(Stats, Physical.Speed, Physical.FatigueGain, Physical.Recovery);
	}
	const FMilUnitId Id = Store.Add(Definition.GetPrimaryAssetId(), Stats, FinalParams, Weapon, Definition.MagazineCount);
	Definitions.FindOrAdd(Definition.GetPrimaryAssetId(), &Definition);
	// Erfahrung und Handgranaten (N-M1/N-M4)
	if (const UMilExperienceDefinition* Experience = GetExperienceDefinition())
	{
		MilSim::Experience::SetLevel(*Store.FindExperienceMutable(Id), Experience->Levels,
			Definition.StartExperienceLevel >= 0 ? Definition.StartExperienceLevel : Experience->DefaultLevel);
	}
	if (Training)
	{
		FMilUnitTraining& UnitTraining = *Store.FindTrainingMutable(Id);
		MilSim::Training::SetCraftLevel(UnitTraining, Training->CraftLevels,
			Definition.StartCraftLevel >= 0 ? Definition.StartCraftLevel : Training->DefaultCraftLevel);
		MilSim::Training::SetPhysicalLevel(UnitTraining, Training->PhysicalLevels, PhysicalLevel);
	}
	Store.FindCombatMutable(Id)->Grenades = Definition.GrenadeCount;
	Store.FindCombatMutable(Id)->SmokeGrenades = Definition.SmokeGrenadeCount;
	SetSecondaryWeapon(Id, Definition.SecondaryWeapon, Definition.SecondaryAmmo); // E-M6
	UE_LOG(LogMilSim, Verbose, TEXT("Einheit %s erzeugt (%s) bei %s"), *Id.ToString(), *Definition.GetName(), *Params.Location.ToCompactString());
	OnUnitCreated.Broadcast(Id);
	return Id;
}

const UMilUnitDefinition* UMilUnitSubsystem::FindDefinition(FMilUnitId Id) const
{
	const FMilUnitIdentity* Identity = Store.FindIdentity(Id);
	const TObjectPtr<const UMilUnitDefinition>* Found = Identity ? Definitions.Find(Identity->DefinitionId) : nullptr;
	return Found ? Found->Get() : nullptr;
}

bool UMilUnitSubsystem::HasAnyAbility(FMilUnitId Id, const FGameplayTagContainer& Required) const
{
	if (Required.IsEmpty())
	{
		return true;
	}
	const UMilUnitDefinition* Definition = FindDefinition(Id);
	return Definition && Definition->Abilities.HasAny(Required);
}

bool UMilUnitSubsystem::SetSecondaryWeapon(FMilUnitId Id, const UMilWeaponDefinition* Weapon, int32 Ammo)
{
	FMilUnitSecondary* Secondary = Store.FindSecondaryMutable(Id);
	if (!Secondary)
	{
		return false;
	}
	*Secondary = FMilUnitSecondary();
	if (Weapon && Weapon->Secondary.Effect != EMilSecondaryEffect::None)
	{
		Secondary->Weapon = Weapon;
		Secondary->Ammo = FMath::Max(0, Ammo);
		Secondary->SetupLeft = Weapon->Secondary.SetupSeconds; // Steilfeuerwaffe startet abgebaut (E-M8)
	}
	return true;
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

const UMilTrainingDefinition* UMilUnitSubsystem::GetTrainingDefinition() const
{
	if (!bTrainingLoaded)
	{
		bTrainingLoaded = true;
		TrainingDefinition = GetDefault<UMilSimSettings>()->TrainingDefinition.LoadSynchronous();
	}
	return TrainingDefinition;
}

void UMilUnitSubsystem::ScalePhysicalStats(FMilUnitStats& Stats, float Speed, float FatigueGain, float Recovery)
{
	if (Speed != 1.f)
	{
		Stats.MoveSpeed *= Speed;
		Stats.FastMoveSpeed *= Speed;
	}
	if (FatigueGain != 1.f)
	{
		Stats.Fatigue.PerSecondWalking *= FatigueGain;
		Stats.Fatigue.PerSecondRunning *= FatigueGain;
		Stats.Fatigue.PerDegreeSlope *= FatigueGain;
	}
	if (Recovery != 1.f)
	{
		Stats.Fatigue.RecoveryPerSecond *= Recovery;
	}
}

void UMilUnitSubsystem::SetCraftLevel(FMilUnitId Id, int32 Level)
{
	const UMilTrainingDefinition* Training = GetTrainingDefinition();
	if (FMilUnitTraining* Unit = Store.FindTrainingMutable(Id); Unit && Training)
	{
		MilSim::Training::SetCraftLevel(*Unit, Training->CraftLevels, Level);
	}
}

void UMilUnitSubsystem::SetPhysicalLevel(FMilUnitId Id, int32 Level)
{
	const UMilTrainingDefinition* Training = GetTrainingDefinition();
	FMilUnitTraining* Unit = Store.FindTrainingMutable(Id);
	FMilUnitStats* Stats = Store.FindStatsMutable(Id);
	if (!Unit || !Stats || !Training || Training->PhysicalLevels.IsEmpty())
	{
		return;
	}
	const FMilPhysicalFactors Before = Unit->Physical;
	MilSim::Training::SetPhysicalLevel(*Unit, Training->PhysicalLevels, Level);
	const FMilPhysicalFactors& After = Unit->Physical;
	// Verhaeltnis neu/alt: die Werte enthalten schon die bisherige Stufe
	ScalePhysicalStats(*Stats, After.Speed / FMath::Max(Before.Speed, 0.01f), After.FatigueGain / FMath::Max(Before.FatigueGain, 0.01f),
		After.Recovery / FMath::Max(Before.Recovery, 0.01f));
}

bool UMilUnitSubsystem::AddCraftPoints(FMilUnitId Id, float Points)
{
	const UMilTrainingDefinition* Training = GetTrainingDefinition();
	FMilUnitTraining* Unit = Store.FindTrainingMutable(Id);
	if (!Training || !Unit || Points <= 0.f || !MilSim::Training::AddCraftPoints(*Unit, Training->CraftLevels, Points))
	{
		return false;
	}
	UE_LOG(LogMilSim, Log, TEXT("Einheit %s: Handwerk steigt auf %s (%.1f Punkte)"), *Id.ToString(),
		*Training->CraftLevels[Unit->CraftLevel].DisplayName.ToString(), Unit->CraftPoints);
	OnCraftLevelUp.Broadcast(Id, Unit->CraftLevel);
	return true;
}

bool UMilUnitSubsystem::RaisePhysicalLevelFromPoints(FMilUnitId Id)
{
	const UMilTrainingDefinition* Training = GetTrainingDefinition();
	FMilUnitTraining* Unit = Store.FindTrainingMutable(Id);
	if (!Training || !Unit || Training->PhysicalLevels.IsEmpty())
	{
		return false;
	}
	const int32 NewLevel = MilSim::Training::PhysicalLevelForPoints(Training->PhysicalLevels, Unit->PhysicalPoints);
	if (NewLevel <= Unit->PhysicalLevel)
	{
		return false;
	}
	const float Points = Unit->PhysicalPoints;
	SetPhysicalLevel(Id, NewLevel);
	Unit->PhysicalPoints = Points;
	UE_LOG(LogMilSim, Log, TEXT("Einheit %s: Koerper steigt auf %s (%.1f Punkte)"), *Id.ToString(),
		*Training->PhysicalLevels[NewLevel].DisplayName.ToString(), Points);
	OnPhysicalLevelUp.Broadcast(Id, NewLevel);
	return true;
}

FString UMilUnitSubsystem::GetCraftName(FMilUnitId Id, bool bShort) const
{
	const UMilTrainingDefinition* Training = GetTrainingDefinition();
	const FMilUnitTraining* Unit = Store.FindTraining(Id);
	if (!Training || !Unit || !Training->CraftLevels.IsValidIndex(Unit->CraftLevel))
	{
		return FString();
	}
	const FMilCraftLevel& Level = Training->CraftLevels[Unit->CraftLevel];
	return bShort ? Level.ShortName : Level.DisplayName.ToString();
}

FString UMilUnitSubsystem::GetPhysicalName(FMilUnitId Id, bool bShort) const
{
	const UMilTrainingDefinition* Training = GetTrainingDefinition();
	const FMilUnitTraining* Unit = Store.FindTraining(Id);
	if (!Training || !Unit || !Training->PhysicalLevels.IsValidIndex(Unit->PhysicalLevel))
	{
		return FString();
	}
	const FMilPhysicalLevel& Level = Training->PhysicalLevels[Unit->PhysicalLevel];
	return bShort ? Level.ShortName : Level.DisplayName.ToString();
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

UMilUnitSubsystem::FStrength UMilUnitSubsystem::ComputeStrength(TConstArrayView<FMilUnitId> Units) const
{
	FStrength Result;
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitHealth* Health = Store.FindHealth(Unit);
		if (!Health)
		{
			continue;
		}
		++Result.Target;
		const FGameplayTag& Condition = Health->Condition;
		Result.Active += MilSim::Health::CanAct(*Health) ? 1 : 0;
		Result.Wounded += Condition == MilSimTags::Condition_Wounded ? 1 : 0;
		Result.Incapacitated += Condition == MilSimTags::Condition_Incapacitated ? 1 : 0;
		Result.Dead += Condition == MilSimTags::Condition_Dead ? 1 : 0;
		Result.Captured += Condition == MilSimTags::Condition_Captured ? 1 : 0;
	}
	return Result;
}

void UMilUnitSubsystem::ComputeFactionStrengths(TArray<TPair<FGameplayTag, FStrength>>& Out) const
{
	Out.Reset();
	const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
	const TConstArrayView<FMilUnitHealth> Health = Store.GetHealth();
	for (int32 i = 0; i < Identities.Num(); ++i)
	{
		TPair<FGameplayTag, FStrength>* Entry = Out.FindByPredicate([&](const TPair<FGameplayTag, FStrength>& P) { return P.Key == Identities[i].Faction; });
		if (!Entry)
		{
			Entry = &Out.Add_GetRef({ Identities[i].Faction, FStrength() });
		}
		++Entry->Value.Target;
		Entry->Value.Active += MilSim::Health::CanAct(Health[i]) ? 1 : 0;
	}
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
	// Verwundung (A-M10): ein toedlicher Treffer laesst den Soldaten mit Szenario-Schalter u. U. schwer verwundet zurueck
	UMilMedicalSubsystem* Medical = GetWorld() ? GetWorld()->GetSubsystem<UMilMedicalSubsystem>() : nullptr;
	if (Medical && Before != MilSimTags::Condition_Dead && Damage >= Health->Health && Health->Health > 1.f && Medical->ShouldSurvive(Id))
	{
		Damage = Health->Health - 1.f;
	}
	if (!MilSim::Health::ApplyDamage(*Health, Damage, *Stats))
	{
		return;
	}
	const FGameplayTag After = Health->Condition;
	if (Medical && After == MilSimTags::Condition_Incapacitated && Medical->IsEnabled())
	{
		Medical->AddCasualty(Id);
	}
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
