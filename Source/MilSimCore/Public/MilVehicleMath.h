#pragma once

#include "CoreMinimal.h"

// Geometrie fuer Fahrzeuge (P5-M2): Fahrzeugkoerper als ausgerichteter Quader. Ursprung = Bodenmitte,
// Ausrichtung = Gierwinkel, Abmessungen (Laenge X, Breite Y, Hoehe Z).
namespace MilSim::VehicleMath
{
	// Strahl gegen Fahrzeugquader: Entfernung entlang Direction (normiert) bis zum Eintritt, < 0 wenn kein Treffer
	// innerhalb MaxDistance. Startpunkt im Quader -> 0.
	MILSIMCORE_API float IntersectRay(const FVector& Origin, const FVector& Direction, float MaxDistance,
		const FVector& BaseLocation, float Yaw, const FVector& Dimensions);

	// Weltpunkt eines lokalen Versatzes (X vorn, Y rechts) relativ zur Fahrzeugmitte
	MILSIMCORE_API FVector LocalToWorld(const FVector& BaseLocation, float Yaw, const FVector2D& LocalOffset);
}
