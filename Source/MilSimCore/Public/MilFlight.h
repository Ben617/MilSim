#pragma once

#include "CoreMinimal.h"

struct FMilVehicleTransform;
struct FMilVehicleMotion;
struct FMilVehicleMovementParams;
struct FMilVehicleFlightParams;

// Hubschrauber (Phase 5, P5-M7): vereinfachtes Flugmodell ohne Physik.
// Ablauf: senkrecht auf Uebergangshoehe steigen (halbe Reiseflughoehe), dann in Reiseflughoehe zum Ziel (Drehen auf der
// Stelle mit fester Gierrate, Beschleunigung/Bremsweg wie am Boden), ueber dem Ziel schweben und senkrecht landen.
// Ohne Pilot/Kraftstoff bzw. zerstoert: Notlandung (Sinkflug an Ort und Stelle).
namespace MilSim::Flight
{
	struct FStepResult
	{
		float Distance = 0.f;	// horizontal zurueckgelegt (cm)
		bool bLanded = false;	// am Boden
	};

	// CruiseOverride (C-M1, Hoehenstufe): > 0 ersetzt FMilVehicleFlightParams::CruiseAltitude
	MILSIMCORE_API FStepResult Step(FMilVehicleTransform& Transform, FMilVehicleMotion& Motion, const FMilVehicleMovementParams& Movement,
		const FMilVehicleFlightParams& Flight, bool bCanFly, float GroundZ, float DeltaSeconds, float CruiseOverride = 0.f);

	// Starrfluegler (C-M4): faehrt nie auf der Stelle - fliegt mit Reisegeschwindigkeit, dreht mit begrenzter Rate auf den naechsten
	// Wegpunkt ein und haelt die Hoehenstufe; ohne Flugfaehigkeit (Treffer, kein Pilot) sinkt er und stuerzt ab (bLanded = Aufschlag)
	MILSIMCORE_API FStepResult StepFixedWing(FMilVehicleTransform& Transform, FMilVehicleMotion& Motion, const FMilVehicleMovementParams& Movement,
		const FMilVehicleFlightParams& Flight, bool bCanFly, float GroundZ, float DeltaSeconds, float CruiseAltitude);

	// Landeplatz geeignet: alle Bodenhoehen (Mitte und Kreis) innerhalb MaxDeviation der Mitte, keine Probe ohne Boden
	MILSIMCORE_API bool IsLandingZoneValid(TConstArrayView<float> GroundHeights, float CenterHeight, float MaxDeviation);

	constexpr float ArriveRadius = 200.f;
}
