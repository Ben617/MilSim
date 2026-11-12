#include "MilCombatValue.h"
#include "MilVehicleDefinition.h"
#include "MilWeaponDefinition.h"

const FPrimaryAssetType UMilCombatValueDefinition::PrimaryAssetType(TEXT("MilCombatValueDefinition"));

FPrimaryAssetId UMilCombatValueDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::Combat
{
	// Waffenguete: drei Anteile, jeder beim Standardgewehr genau 1 -> Summe 1,0
	static float WeaponFactor(float DamagePerMinute, float EffectiveRange, float Penetration, const FMilCombatValueWeights& W)
	{
		const float Firepower = FMath::Min(DamagePerMinute / FMath::Max(1.f, W.ReferenceDamagePerMinute), W.MaxFirepowerFactor);
		const float Reach = FMath::Min(EffectiveRange / FMath::Max(1.f, W.ReferenceRange), W.MaxRangeFactor);
		const float AntiArmor = FMath::Min(Penetration / FMath::Max(0.1f, W.ReferencePenetration), W.MaxAntiArmorFactor);
		return W.FirepowerShare * Firepower + W.RangeShare * Reach + W.AntiArmorShare * AntiArmor;
	}

	float Value(const FMilCombatValueSoldier& Soldier, const FMilCombatValueWeights& Weights)
	{
		const float Weapon = Soldier.bHasWeapon
			? WeaponFactor(Soldier.DamagePerMinute, Soldier.EffectiveRange, Soldier.Penetration, Weights)
			: Weights.UnarmedFactor;
		// Zustand: jeder Anteil 1,0 im Bestzustand
		const float Ammo = FMath::Lerp(Weights.EmptyAmmoFactor, 1.f, FMath::Clamp(Soldier.AmmoFraction, 0.f, 1.f));
		const float Morale = Soldier.bBroken
			? Weights.BrokenFactor
			: FMath::Lerp(1.f, Weights.SuppressedFactor, FMath::Clamp(Soldier.Suppression, 0.f, 1.f));
		const float Fatigue = FMath::Lerp(1.f, Weights.ExhaustedFactor, FMath::Clamp(Soldier.Fatigue, 0.f, 1.f));
		const float Experience = FMath::Clamp(Soldier.ExperienceFactor, 0.25f, 4.f);
		return FMath::Max(0.f, Weapon * Ammo * Morale * Fatigue * Experience);
	}

	float Value(const FMilCombatValueVehicle& Vehicle, const FMilCombatValueWeights& Weights)
	{
		// Waffe wie beim Soldaten, dazu die Panzerung; alles mal dem Grundwert eines Fahrzeugs
		const float Weapon = Vehicle.bArmed && Vehicle.DamagePerMinute > 0.f
			? WeaponFactor(Vehicle.DamagePerMinute, Vehicle.EffectiveRange, Vehicle.Penetration, Weights) : 0.f;
		const float Armor = Weights.ArmorShare * (Vehicle.ArmorMm / FMath::Max(1.f, Weights.ReferenceArmor));
		float Factor = Weapon + Armor;
		if (!Vehicle.bMobile)
		{
			Factor *= Weights.ImmobileFactor;	// Stellung ohne Beweglichkeit (Kette weg)
		}
		if (!Vehicle.bArmed)
		{
			Factor *= Weights.DisarmedFactor;	// Transportmittel oder Turm ausgefallen
		}
		return FMath::Max(0.f, Weights.VehicleBase * Factor);
	}

	float GroupValue(TConstArrayView<FMilCombatValueSoldier> Soldiers, TConstArrayView<FMilCombatValueVehicle> Vehicles,
		const FMilCombatValueWeights& Weights, float CoverFraction, float ElevationFraction)
	{
		float Sum = 0.f;
		for (const FMilCombatValueSoldier& Soldier : Soldiers)
		{
			Sum += Value(Soldier, Weights);
		}
		for (const FMilCombatValueVehicle& Vehicle : Vehicles)
		{
			Sum += Value(Vehicle, Weights);
		}
		// Lage (KA-A): gedeckt und erhoeht kaempft derselbe Verband mehr wert
		const float Position = 1.f
			+ Weights.CoverBonus * FMath::Clamp(CoverFraction, 0.f, 1.f)
			+ Weights.ElevationBonus * FMath::Clamp(ElevationFraction, 0.f, 1.f);
		return Sum * Position;
	}

	float EstimateValue(int32 SoldierContacts, int32 VehicleContacts, const FMilCombatValueWeights& Weights)
	{
		return FMath::Max(0, SoldierContacts) * Weights.EnemySoldierEstimate
			+ FMath::Max(0, VehicleContacts) * Weights.EnemyVehicleEstimate;
	}

	FMilCombatValueVehicle VehicleFromDefinition(const UMilVehicleDefinition& Definition)
	{
		FMilCombatValueVehicle Value;
		// Staerkste Waffenstation zaehlt (ein Panzer mit Kanone und MG ist nicht die Summe beider)
		for (const FMilWeaponStationDef& Station : Definition.WeaponStations)
		{
			if (!Station.Weapon)
			{
				continue;
			}
			const FMilWeaponStats& Stats = Station.Weapon->Stats;
			const float DamagePerMinute = Stats.Damage * Stats.RoundsPerMinute;
			if (DamagePerMinute > Value.DamagePerMinute)
			{
				Value.DamagePerMinute = DamagePerMinute;
				Value.EffectiveRange = Stats.EffectiveRange;
				Value.Penetration = Stats.Penetration;
			}
		}
		const FMilVehicleArmor& Armor = Definition.Armor;
		Value.ArmorMm = 0.25f * (Armor.Front + Armor.Side + Armor.Rear + Armor.Top);
		Value.bArmed = !Definition.WeaponStations.IsEmpty();
		return Value;
	}
}
