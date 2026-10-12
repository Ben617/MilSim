#include "MilWeaponCycle.h"
#include "MilGameplayTags.h"
#include "MilUnitDefinition.h"

const TCHAR* LexToString(EMilFireResult Result)
{
	switch (Result)
	{
	case EMilFireResult::Fired:     return TEXT("Fired");
	case EMilFireResult::NoWeapon:  return TEXT("NoWeapon");
	case EMilFireResult::Cooldown:  return TEXT("Cooldown");
	case EMilFireResult::Reloading: return TEXT("Reloading");
	case EMilFireResult::OutOfAmmo: return TEXT("OutOfAmmo");
	}
	return TEXT("Unknown");
}

namespace MilSim::Weapons
{
	namespace
	{
		// Bestes Ersatzmagazin: meiste Patronen, bei Gleichstand niedrigster Index (deterministisch)
		int32 FindBestSpareMagazine(const FMilUnitWeaponState& State)
		{
			int32 Best = INDEX_NONE;
			for (int32 i = 0; i < State.Magazines.Num(); ++i)
			{
				if (i != State.LoadedMagazine && State.Magazines[i] > 0 && (Best == INDEX_NONE || State.Magazines[i] > State.Magazines[Best]))
				{
					Best = i;
				}
			}
			return Best;
		}
	}

	FMilUnitWeaponState MakeInitialState(const FMilWeaponStats& Stats, int32 MagazineCount)
	{
		FMilUnitWeaponState State;
		State.bHasWeapon = true;
		State.Magazines.Init(Stats.MagazineCapacity, FMath::Max(0, MagazineCount));
		State.LoadedMagazine = State.Magazines.IsEmpty() ? INDEX_NONE : 0;
		State.BurstShotsRemaining = Stats.BurstLength;
		return State;
	}

	int32 TotalRounds(const FMilUnitWeaponState& State)
	{
		int32 Sum = 0;
		for (const int32 Rounds : State.Magazines)
		{
			Sum += Rounds;
		}
		return Sum;
	}

	int32 SpareMagazines(const FMilUnitWeaponState& State)
	{
		int32 Count = 0;
		for (int32 i = 0; i < State.Magazines.Num(); ++i)
		{
			Count += (i != State.LoadedMagazine && State.Magazines[i] > 0) ? 1 : 0;
		}
		return Count;
	}

	void Tick(FMilUnitWeaponState& State, const FMilWeaponStats& Stats, float DeltaSeconds)
	{
		if (!State.bHasWeapon)
		{
			return;
		}
		State.CooldownRemaining = FMath::Max(0.f, State.CooldownRemaining - DeltaSeconds);
		if (State.ReloadRemaining > 0.f)
		{
			State.ReloadRemaining -= DeltaSeconds;
			if (State.ReloadRemaining <= UE_KINDA_SMALL_NUMBER)
			{
				State.ReloadRemaining = 0.f;
				// Altes Magazin bleibt (auch leer) im Bestand, das volleste wird eingesetzt
				const int32 Best = FindBestSpareMagazine(State);
				if (Best != INDEX_NONE)
				{
					State.LoadedMagazine = Best;
				}
				State.BurstShotsRemaining = Stats.BurstLength;
			}
		}
	}

	EMilFireResult TryFire(FMilUnitWeaponState& State, const FMilWeaponStats& Stats)
	{
		if (!State.bHasWeapon)
		{
			return EMilFireResult::NoWeapon;
		}
		if (State.IsReloading())
		{
			return EMilFireResult::Reloading;
		}
		if (State.RoundsLoaded() <= 0)
		{
			return StartReload(State, Stats) ? EMilFireResult::Reloading : EMilFireResult::OutOfAmmo;
		}
		if (State.CooldownRemaining > 0.f)
		{
			return EMilFireResult::Cooldown;
		}

		--State.Magazines[State.LoadedMagazine];
		--State.BurstShotsRemaining;
		if (State.BurstShotsRemaining <= 0)
		{
			State.BurstShotsRemaining = Stats.BurstLength;
			State.CooldownRemaining = Stats.GetShotInterval() + Stats.BurstPauseSeconds;
		}
		else
		{
			State.CooldownRemaining = Stats.GetShotInterval();
		}
		if (State.RoundsLoaded() <= 0)
		{
			StartReload(State, Stats);
		}
		return EMilFireResult::Fired;
	}

	bool StartReload(FMilUnitWeaponState& State, const FMilWeaponStats& Stats)
	{
		if (!State.bHasWeapon || State.IsReloading())
		{
			return false;
		}
		const int32 Best = FindBestSpareMagazine(State);
		if (Best == INDEX_NONE || State.Magazines[Best] <= State.RoundsLoaded())
		{
			return false; // kein besseres Magazin vorhanden
		}
		State.ReloadRemaining = FMath::Max(UE_KINDA_SMALL_NUMBER, Stats.ReloadSeconds);
		return true;
	}
}

namespace MilSim::Health
{
	FMilUnitHealth MakeInitialHealth(const FMilUnitStats& Stats)
	{
		FMilUnitHealth Health;
		Health.MaxHealth = FMath::Max(1.f, Stats.MaxHealth);
		Health.Health = Health.MaxHealth;
		Health.Condition = ConditionFor(Health.Health, Stats);
		return Health;
	}

	FGameplayTag ConditionFor(float Health, const FMilUnitStats& Stats)
	{
		const float Fraction = Health / FMath::Max(1.f, Stats.MaxHealth);
		if (Health <= 0.f)
		{
			return MilSimTags::Condition_Dead;
		}
		if (Fraction < Stats.IncapacitatedBelowFraction)
		{
			return MilSimTags::Condition_Incapacitated;
		}
		if (Fraction < Stats.WoundedBelowFraction)
		{
			return MilSimTags::Condition_Wounded;
		}
		return MilSimTags::Condition_Healthy;
	}

	bool ApplyDamage(FMilUnitHealth& Health, float Damage, const FMilUnitStats& Stats)
	{
		if (Health.Condition == MilSimTags::Condition_Dead || Health.Condition == MilSimTags::Condition_Captured || Damage <= 0.f)
		{
			return false;
		}
		const FGameplayTag Before = Health.Condition;
		Health.Health = FMath::Max(0.f, Health.Health - Damage);
		Health.Condition = ConditionFor(Health.Health, Stats);
		return Health.Condition != Before;
	}

	bool CanAct(const FMilUnitHealth& Health)
	{
		return Health.Condition == MilSimTags::Condition_Healthy || Health.Condition == MilSimTags::Condition_Wounded;
	}
}
