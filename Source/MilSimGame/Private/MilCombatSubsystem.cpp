#include "MilCombatSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilCombatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilCombatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
}

void UMilCombatSubsystem::SimulateStep(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const TArrayView<FMilUnitWeaponState> Weapons = Store.GetWeaponStatesMutable();
	const TConstArrayView<FMilWeaponStats> WeaponStats = Store.GetWeaponStats();
	const TConstArrayView<FMilUnitHealth> Health = Store.GetHealth();
	for (int32 i = 0; i < Weapons.Num(); ++i)
	{
		if (MilSim::Health::CanAct(Health[i]))
		{
			MilSim::Weapons::Tick(Weapons[i], WeaponStats[i], StepSeconds);
		}
	}
}
