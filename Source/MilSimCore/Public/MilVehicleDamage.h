#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

class UMilVehicleDefinition;
struct FMilVehicleRuntime;
struct FMilVehicleState;

// Fahrzeugschaden (Phase 5, P5-M5) - vereinfachtes, erweiterbares Modell (Benutzerentscheidung):
// Durchschlag >= schwaechste Panzerung -> Wirkung, sonst keine (nur Unterdrueckung der Insassen). Der getroffene
// Bereich wird nach den Trefferanteilen der Definition gewaehlt (reproduzierbarer Zufall). Wirkungen:
//   Rumpf 0 -> zerstoert; Antrieb 0 -> bewegungsunfaehig (Bewegung liest den Bereich); Bewaffnung 0 -> Stationen aus;
//   Besatzungsraum -> ein Insasse erhaelt die Haelfte des Schadens; Kraftstoff 0 -> Tank leer.
// Panzerung je Seite und Trefferlage sind in den Daten vorbereitet, werden aber noch nicht ausgewertet.
namespace MilSim::VehicleDamage
{
	struct FHitOutcome
	{
		bool bPenetrated = false;
		int32 Zone = INDEX_NONE;		// getroffener Bereich (Index in Definition.Zones)
		bool bDestroyed = false;		// durch diesen Treffer zerstoert
		float CrewDamage = 0.f;			// Schaden fuer einen Insassen (Besatzungsraum)
	};

	MILSIMCORE_API int32 PickZone(const UMilVehicleDefinition& Definition, FRandomStream& Random);

	MILSIMCORE_API FHitOutcome ApplyHit(const UMilVehicleDefinition& Definition, FMilVehicleRuntime& Runtime, FMilVehicleState& State,
		float Damage, float Penetration, FRandomStream& Random);
	// E-M5: mit Waffenkategorie (Schadensfaktor der Definition) und Panzerung der getroffenen Seite (bei bArmorRequiresPenetration)
	MILSIMCORE_API FHitOutcome ApplyHit(const UMilVehicleDefinition& Definition, FMilVehicleRuntime& Runtime, FMilVehicleState& State,
		float Damage, float Penetration, FRandomStream& Random, const FGameplayTag& WeaponClass, float SideArmor);

	// Waffenstationen bedienbar (Bewaffnung nicht zerstoert, Fahrzeug nicht zerstoert)
	MILSIMCORE_API bool AreWeaponsOperational(const UMilVehicleDefinition& Definition, const FMilVehicleRuntime& Runtime, const FMilVehicleState& State);
}
