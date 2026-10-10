#pragma once

#include "CoreMinimal.h"
#include "MilCombatData.h"
#include "MilWeaponDefinition.h"

struct FMilUnitStats;

enum class EMilFireResult : uint8
{
	Fired,
	NoWeapon,
	Cooldown,		// Feuerrate/Stosspause
	Reloading,
	OutOfAmmo,		// keine Patrone mehr in irgendeinem Magazin
};

MILSIMCORE_API const TCHAR* LexToString(EMilFireResult Result);

// Reine Funktionen fuer Waffenablauf und Gesundheit (ohne Welt testbar, deterministisch).
namespace MilSim::Weapons
{
	// Alle Magazine voll, eines eingesetzt
	MILSIMCORE_API FMilUnitWeaponState MakeInitialState(const FMilWeaponStats& Stats, int32 MagazineCount);

	MILSIMCORE_API int32 TotalRounds(const FMilUnitWeaponState& State);
	// Anzahl nicht leerer Magazine ausser dem eingesetzten
	MILSIMCORE_API int32 SpareMagazines(const FMilUnitWeaponState& State);

	// Zeit fortschreiben: Abklingzeit, Nachladen (bei Abschluss Magazinwechsel)
	MILSIMCORE_API void Tick(FMilUnitWeaponState& State, const FMilWeaponStats& Stats, float DeltaSeconds);

	// Einen Schuss abgeben, falls moeglich. Leeres Magazin startet automatisch das Nachladen.
	MILSIMCORE_API EMilFireResult TryFire(FMilUnitWeaponState& State, const FMilWeaponStats& Stats);

	// Nachladen beginnen (Magazin mit den meisten Patronen). false, wenn sinnlos oder unmoeglich.
	MILSIMCORE_API bool StartReload(FMilUnitWeaponState& State, const FMilWeaponStats& Stats);
}

namespace MilSim::Health
{
	MILSIMCORE_API FMilUnitHealth MakeInitialHealth(const FMilUnitStats& Stats);

	// Zustand aus Lebenspunkten (Schwellen relativ zu MaxHealth aus den Einheitenwerten)
	MILSIMCORE_API FGameplayTag ConditionFor(float Health, const FMilUnitStats& Stats);

	// Schaden anwenden; liefert true, wenn sich der Zustand geaendert hat. Tote nehmen keinen Schaden mehr.
	MILSIMCORE_API bool ApplyDamage(FMilUnitHealth& Health, float Damage, const FMilUnitStats& Stats);

	// Handlungsfaehig (bewegen, feuern, Befehle annehmen)
	MILSIMCORE_API bool CanAct(const FMilUnitHealth& Health);
}
