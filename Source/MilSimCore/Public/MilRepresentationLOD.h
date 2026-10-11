#pragma once

#include "CoreMinimal.h"

// Darstellungsstufe einer Einheit (P3-M3). Nur Darstellung - die Simulation ist davon unabhaengig.
enum class EMilRepresentationLevel : uint8
{
	Hidden,     // sehr fern: nicht gezeichnet
	Instanced,  // mittel/fern: Instanz in einem Instanced Static Mesh
	Actor,      // nah: eigener Darstellungs-Actor (spaeter Skelett/Animation)
};

struct FMilRepresentationLODParams
{
	// Bis zu diesem Abstand zum naechsten Betrachter eigener Actor
	float ActorDistance = 8000.f;
	// Ab diesem Abstand nicht mehr gezeichnet
	float HiddenDistance = 300000.f;
	// Relative Huelle um die Grenzen gegen Flackern (0.1 = +-10 %)
	float Hysteresis = 0.1f;
	// Hoechstzahl gleichzeitiger Actors (naechste zuerst)
	int32 MaxActors = 256;
};

namespace MilSim::RepresentationLOD
{
	// Abstand zum naechsten Betrachter; TNumericLimits<float>::Max(), wenn es keinen gibt
	MILSIMCORE_API float DistanceToNearestViewer(const FVector& Location, TConstArrayView<FVector> Viewers);

	// Neue Stufen aus Abstaenden und bisherigen Stufen (Hysterese). Die Actor-Obergrenze behaelt die naechsten
	// Einheiten (bisherige Actors leicht bevorzugt, Gleichstand nach Index -> deterministisch); der Rest wird Instanz.
	MILSIMCORE_API void ComputeLevels(TConstArrayView<float> Distances, const FMilRepresentationLODParams& Params,
		TArrayView<EMilRepresentationLevel> InOutLevels);
}
