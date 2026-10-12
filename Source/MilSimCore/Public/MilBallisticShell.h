#pragma once

#include "CoreMinimal.h"

// Ballistik fuer schwere Munition (E-M3): Handgranaten, Granatpistole, Panzerabwehr, Moerser, Artillerie fliegen als berechnete
// Geschosse (Schwerkraft, einfacher Luftwiderstand, Flugzeit, Aufschlag). Gewehrkugeln bleiben analytisch (MilBallistics).
namespace MilSim::Shell
{
	struct FState
	{
		FVector Position = FVector::ZeroVector;
		FVector Velocity = FVector::ZeroVector;
		float Time = 0.f;
	};

	constexpr float Gravity = 980.f;	// cm/s^2

	// Ein Zeitschritt (halbimplizit): Schwerkraft nach unten, Luftwiderstand proportional zu v^2 (Drag in 1/cm)
	MILSIMCORE_API void Step(FState& State, float DeltaSeconds, float Drag = 0.f);

	// Abwurfgeschwindigkeit fuer einen festen Abwurfwinkel (Grad ueber der Horizontalen), um To zu treffen (ohne Widerstand).
	// false, wenn mit diesem Winkel unerreichbar.
	MILSIMCORE_API bool VelocityForAngle(const FVector& From, const FVector& To, float AngleDegrees, FVector& OutVelocity);

	// Abschuss mit fester Muendungsgeschwindigkeit: flache (bHighArc = false) bzw. steile Flugbahn (Moerser, Artillerie).
	// false, wenn das Ziel ausser Reichweite ist.
	MILSIMCORE_API bool VelocityForSpeed(const FVector& From, const FVector& To, float Speed, bool bHighArc, FVector& OutVelocity);

	// Flugzeit bis zur Hoehe des Ziels (ohne Widerstand); negativ, wenn nicht erreicht
	MILSIMCORE_API float FlightTime(const FVector& From, const FVector& Velocity, float TargetZ);
}
