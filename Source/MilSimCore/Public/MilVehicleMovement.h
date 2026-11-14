#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

struct FMilVehicleTransform;
struct FMilVehicleMotion;
struct FMilVehicleState;
struct FMilVehicleMovementParams;
struct FMilVehicleFuelParams;
struct FMilVehicleNoiseParams;
struct FMilSurfaceFactors;
class UMilVehicleDefinition;

// Bodenfahrzeuge (Phase 5, P5-M4): vereinfachtes kinematisches Modell ohne Physik. Fahrzeug faehrt nur in
// Blickrichtung (kein seitliches Gleiten), Gierrate begrenzt durch Geschwindigkeit / Wenderadius, Beschleunigung und
// Bremsweg; folgt einem Pfad (Wegpunkte). Kraftstoff nach Strecke, Untergrund und Leerlauf; Laerm nach Fahrzustand.
namespace MilSim::VehicleMovement
{
	struct FStepResult
	{
		float Distance = 0.f;	// zurueckgelegte Strecke (cm)
		bool bArrived = false;	// letzter Wegpunkt erreicht und angehalten
	};

	// Ein Schritt entlang Motion.Waypoints. Bei bCanDrive == false (kein Fahrer, kein Kraftstoff, Antrieb zerstoert)
	// wird nur abgebremst. SpeedFactor: Untergrund x Schaden (0..1).
	MILSIMCORE_API FStepResult Step(FMilVehicleTransform& Transform, FMilVehicleMotion& Motion, const FMilVehicleMovementParams& Params,
		float SpeedFactor, bool bCanDrive, float DeltaSeconds);

	// Kraftstoffverbrauch: Strecke x Verbrauch je km x Untergrund + Leerlauf bei laufendem Motor; leer = 0
	MILSIMCORE_API void ConsumeFuel(FMilVehicleState& State, const FMilVehicleFuelParams& Params, float DistanceCm, float FuelFactor, float DeltaSeconds);

	// Hoerweite: aus (Motor aus), Stand oder Fahrt, mal Untergrund
	MILSIMCORE_API float NoiseRange(const FMilVehicleNoiseParams& Params, bool bEngineOn, bool bMoving, float NoiseFactor);

	// Faktoren fuer einen Untergrund (neutral, wenn der Typ keine Angabe hat)
	MILSIMCORE_API FMilSurfaceFactors FindSurfaceFactors(const UMilVehicleDefinition& Definition, const FGameplayTag& Surface);

	// Abstand, ab dem ein Wegpunkt als erreicht gilt, und Ankunftsradius am Ziel
	constexpr float WaypointRadius = 300.f;
	constexpr float ArriveRadius = 150.f;
	// Spieltest 2026-11-14: Fahrzeuge, die ihr Ziel nicht erreichen (im Wendekreis, Hindernis), kreisten endlos darum.
	// Kommt ein Fahrzeug dem letzten Wegpunkt so lange nicht um StallProgress naeher, haelt es an und gilt als angekommen.
	constexpr float StallSeconds = 4.f;
	constexpr float StallProgress = 50.f;
}
