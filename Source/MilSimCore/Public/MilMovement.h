#pragma once

#include "CoreMinimal.h"
#include "MilUnitData.h"

namespace MilSim::Movement
{
	struct FStepParams
	{
		// Maximale Drehgeschwindigkeit der Blickrichtung
		float TurnRateDegreesPerSecond = 540.f;
	};

	// Gebuendelter Bewegungsschritt fuer alle Einheiten (spaeter: Mass-Prozessor ueber Chunks).
	// Einheiten folgen exakt ihren Wegpunkten mit DesiredSpeed (kein Ueberschiessen).
	// Am Ende des Pfades: Zustand Idle, Geschwindigkeit 0; Index landet in OutFinishedIndices.
	MILSIMCORE_API void Step(
		TArrayView<FMilUnitTransform> Transforms,
		TArrayView<FMilUnitMovement> Movements,
		TArrayView<FMilUnitOrderState> OrderStates,
		TArrayView<FMilUnitPath> Paths,
		float DeltaSeconds,
		const FStepParams& Params,
		TArray<int32>& OutFinishedIndices);
}
