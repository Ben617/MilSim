#include "MilSupply.h"
#include "MilCombatData.h"

const FPrimaryAssetType UMilSupplyDefinition::PrimaryAssetType(TEXT("MilSupplyDefinition"));

float FMilInventory::Get(const FGameplayTag& Supply) const
{
	const FMilInventoryItem* Item = Items.FindByPredicate([&](const FMilInventoryItem& I) { return I.Supply == Supply; });
	return Item ? Item->Amount : 0.f;
}

void FMilInventory::Add(const FGameplayTag& Supply, float Amount)
{
	if (!Supply.IsValid() || Amount <= 0.f)
	{
		return;
	}
	if (FMilInventoryItem* Item = Items.FindByPredicate([&](const FMilInventoryItem& I) { return I.Supply == Supply; }))
	{
		Item->Amount += Amount;
		return;
	}
	Items.Add({ Supply, Amount });
}

float FMilInventory::Remove(const FGameplayTag& Supply, float Amount)
{
	const int32 Index = Items.IndexOfByPredicate([&](const FMilInventoryItem& I) { return I.Supply == Supply; });
	if (Index == INDEX_NONE || Amount <= 0.f)
	{
		return 0.f;
	}
	const float Taken = FMath::Min(Amount, Items[Index].Amount);
	Items[Index].Amount -= Taken;
	if (Items[Index].Amount <= UE_KINDA_SMALL_NUMBER)
	{
		Items.RemoveAt(Index);
	}
	return Taken;
}

bool FMilInventory::IsEmpty() const
{
	return !Items.ContainsByPredicate([](const FMilInventoryItem& I) { return I.Amount > 0.f; });
}

void FMilSupplyCatalog::Add(const UMilSupplyDefinition* Definition)
{
	if (Definition && Definition->Supply.IsValid())
	{
		ByTag.Add(Definition->Supply, Definition);
	}
}

const UMilSupplyDefinition* FMilSupplyCatalog::Find(const FGameplayTag& Supply) const
{
	const UMilSupplyDefinition* const* Found = ByTag.Find(Supply);
	return Found ? *Found : nullptr;
}

FGameplayTag FMilSupplyCatalog::ForAmmo(const FGameplayTag& AmmoType) const
{
	for (const TPair<FGameplayTag, const UMilSupplyDefinition*>& Pair : ByTag)
	{
		if (AmmoType.IsValid() && Pair.Value->AmmoTypes.HasTagExact(AmmoType))
		{
			return Pair.Key;
		}
	}
	return FGameplayTag();
}

FGameplayTag FMilSupplyCatalog::ForWeaponClass(const FGameplayTag& WeaponClass) const
{
	for (const TPair<FGameplayTag, const UMilSupplyDefinition*>& Pair : ByTag)
	{
		if (WeaponClass.IsValid() && Pair.Value->WeaponClasses.HasTagExact(WeaponClass))
		{
			return Pair.Key;
		}
	}
	return FGameplayTag();
}

float FMilSupplyCatalog::WeightOf(const FMilInventory& Inventory) const
{
	float Sum = 0.f;
	for (const FMilInventoryItem& Item : Inventory.Items)
	{
		const UMilSupplyDefinition* Definition = Find(Item.Supply);
		Sum += Item.Amount * (Definition ? Definition->WeightKg : 0.f);
	}
	return Sum;
}

float FMilSupplyCatalog::VolumeOf(const FMilInventory& Inventory) const
{
	float Sum = 0.f;
	for (const FMilInventoryItem& Item : Inventory.Items)
	{
		const UMilSupplyDefinition* Definition = Find(Item.Supply);
		Sum += Item.Amount * (Definition ? Definition->VolumeM3 : 0.f);
	}
	return Sum;
}

float FMilSupplyCatalog::MaxAddable(const FMilInventory& Inventory, const FGameplayTag& Supply, float CapacityKg, float CapacityM3) const
{
	const UMilSupplyDefinition* Definition = Find(Supply);
	if (!Definition)
	{
		return 0.f;
	}
	float Result = TNumericLimits<float>::Max();
	if (CapacityKg > 0.f && Definition->WeightKg > 0.f)
	{
		Result = FMath::Min(Result, FMath::Max(0.f, CapacityKg - WeightOf(Inventory)) / Definition->WeightKg);
	}
	if (CapacityM3 > 0.f && Definition->VolumeM3 > 0.f)
	{
		Result = FMath::Min(Result, FMath::Max(0.f, CapacityM3 - VolumeOf(Inventory)) / Definition->VolumeM3);
	}
	return Result;
}

namespace MilSim::Supply
{
	FSoldierNeed SoldierNeed(const FMilUnitWeaponState& Weapon, int32 MagazineCapacity, int32 MagazineCount,
		int32 Grenades, int32 GrenadeTarget, int32 SecondaryAmmo, int32 SecondaryTarget)
	{
		FSoldierNeed Need;
		if (Weapon.bHasWeapon && MagazineCapacity > 0)
		{
			int32 Rounds = 0;
			for (const int32 InMagazine : Weapon.Magazines)
			{
				Rounds += FMath::Max(0, InMagazine);
			}
			Need.Rounds = FMath::Max(0, MagazineCapacity * MagazineCount - Rounds);
		}
		Need.Grenades = FMath::Max(0, GrenadeTarget - Grenades);
		Need.SecondaryAmmo = FMath::Max(0, SecondaryTarget - SecondaryAmmo);
		return Need;
	}

	int32 RefillMagazines(FMilUnitWeaponState& Weapon, int32 MagazineCapacity, int32 MagazineCount, int32 AvailableRounds)
	{
		if (!Weapon.bHasWeapon || MagazineCapacity <= 0 || AvailableRounds <= 0)
		{
			return 0;
		}
		int32 Used = 0;
		auto TopUp = [&](int32 Index)
		{
			const int32 Add = FMath::Min(MagazineCapacity - Weapon.Magazines[Index], AvailableRounds - Used);
			if (Add > 0)
			{
				Weapon.Magazines[Index] += Add;
				Used += Add;
			}
		};
		// Reservemagazine, dann das eingesetzte
		for (int32 i = 0; i < Weapon.Magazines.Num() && Used < AvailableRounds; ++i)
		{
			if (i != Weapon.LoadedMagazine)
			{
				TopUp(i);
			}
		}
		if (Weapon.Magazines.IsValidIndex(Weapon.LoadedMagazine) && Used < AvailableRounds)
		{
			TopUp(Weapon.LoadedMagazine);
		}
		// Neue Magazine bis zum Sollbestand
		while (Weapon.Magazines.Num() < MagazineCount && Used < AvailableRounds)
		{
			const int32 Add = FMath::Min(MagazineCapacity, AvailableRounds - Used);
			Weapon.Magazines.Add(Add);
			Used += Add;
		}
		if (Weapon.LoadedMagazine == INDEX_NONE && !Weapon.Magazines.IsEmpty())
		{
			Weapon.LoadedMagazine = 0;
		}
		return Used;
	}

	float RoundsFraction(const FMilUnitWeaponState& Weapon, int32 MagazineCapacity, int32 MagazineCount)
	{
		const int32 Target = MagazineCapacity * MagazineCount;
		if (!Weapon.bHasWeapon || Target <= 0)
		{
			return 1.f;
		}
		int32 Rounds = 0;
		for (const int32 InMagazine : Weapon.Magazines)
		{
			Rounds += FMath::Max(0, InMagazine);
		}
		return FMath::Clamp(static_cast<float>(Rounds) / Target, 0.f, 1.f);
	}
}
