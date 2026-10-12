#include "MilVehicleDamage.h"
#include "MilGameplayTags.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleStore.h"

namespace MilSim::VehicleDamage
{
	int32 PickZone(const UMilVehicleDefinition& Definition, FRandomStream& Random)
	{
		float Total = 0.f;
		for (const FMilVehicleZoneDef& Zone : Definition.Zones)
		{
			Total += FMath::Max(0.f, Zone.HitWeight);
		}
		if (Total <= 0.f)
		{
			return Definition.Zones.IsEmpty() ? INDEX_NONE : 0;
		}
		float Pick = Random.FRand() * Total;
		for (int32 z = 0; z < Definition.Zones.Num(); ++z)
		{
			Pick -= FMath::Max(0.f, Definition.Zones[z].HitWeight);
			if (Pick <= 0.f)
			{
				return z;
			}
		}
		return Definition.Zones.Num() - 1;
	}

	FHitOutcome ApplyHit(const UMilVehicleDefinition& Definition, FMilVehicleRuntime& Runtime, FMilVehicleState& State,
		float Damage, float Penetration, FRandomStream& Random, const FGameplayTag& WeaponClass, float SideArmor)
	{
		// Schadensfaktor je Waffenkategorie (ungeschuetzt z. B. Gewehr 0,25, Panzerabwehr 4); geschuetzt zusaetzlich Durchschlag
		const float Factor = Definition.DamageFactorFor(WeaponClass);
		if (State.bDestroyed || Factor <= 0.f || (Definition.bArmorRequiresPenetration && Penetration < SideArmor))
		{
			return FHitOutcome();
		}
		FHitOutcome Outcome = ApplyHit(Definition, Runtime, State, Damage * Factor, TNumericLimits<float>::Max(), Random);
		if (!State.bDestroyed && Definition.CatastrophicDamage > 0.f && Damage * Factor >= Definition.CatastrophicDamage)
		{
			// Totalverlust (E-M6): Rumpf zerstoert
			const int32 Hull = Definition.FindZone(MilSimTags::VehicleZone_Hull);
			if (Runtime.ZoneHealth.IsValidIndex(Hull))
			{
				Runtime.ZoneHealth[Hull] = 0.f;
			}
			State.bDestroyed = true;
			State.bEngineOn = false;
			Outcome.bDestroyed = true;
		}
		return Outcome;
	}

	FHitOutcome ApplyHit(const UMilVehicleDefinition& Definition, FMilVehicleRuntime& Runtime, FMilVehicleState& State,
		float Damage, float Penetration, FRandomStream& Random)
	{
		FHitOutcome Outcome;
		if (State.bDestroyed || Penetration < Definition.Armor.Minimum())
		{
			return Outcome;
		}
		Outcome.bPenetrated = true;
		Outcome.Zone = PickZone(Definition, Random);
		if (!Runtime.ZoneHealth.IsValidIndex(Outcome.Zone))
		{
			return Outcome;
		}
		float& Health = Runtime.ZoneHealth[Outcome.Zone];
		Health = FMath::Max(0.f, Health - Damage);
		const FGameplayTag& Zone = Definition.Zones[Outcome.Zone].Zone;
		if (Zone == MilSimTags::VehicleZone_Crew)
		{
			Outcome.CrewDamage = Damage * 0.5f;
		}
		else if (Zone == MilSimTags::VehicleZone_Fuel && Health <= 0.f)
		{
			State.Fuel = 0.f;
		}
		else if (Zone == MilSimTags::VehicleZone_Hull && Health <= 0.f)
		{
			State.bDestroyed = true;
			State.bEngineOn = false;
			Outcome.bDestroyed = true;
		}
		return Outcome;
	}

	bool AreWeaponsOperational(const UMilVehicleDefinition& Definition, const FMilVehicleRuntime& Runtime, const FMilVehicleState& State)
	{
		if (State.bDestroyed)
		{
			return false;
		}
		const int32 Zone = Definition.FindZone(MilSimTags::VehicleZone_Weapons);
		return Zone == INDEX_NONE || !Runtime.ZoneHealth.IsValidIndex(Zone) || Runtime.ZoneHealth[Zone] > 0.f;
	}
}
