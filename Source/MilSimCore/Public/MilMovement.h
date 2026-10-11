#pragma once

#include "CoreMinimal.h"
#include "MilUnitData.h"
#include "MilUnitDefinition.h"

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
		TArray<int32>& OutFinishedIndices,
		TConstArrayView<float> SpeedCaps = {});	// optional je Einheit: Hoechstgeschwindigkeit (z. B. durch Haltung)

	struct FFollowParams
	{
		// Innerhalb dieses Abstands zum Sollplatz gilt eine Einheit als eingenommen
		float SettleTolerance = 30.f;
		// Aufholverhalten: Geschwindigkeit = Ankergeschwindigkeit + Abstand * Gain (1/s)
		float CatchUpGain = 1.5f;
		// Hoechstgeschwindigkeit beim Aufholen relativ zur schnellen Marschgeschwindigkeit der Einheit
		float MaxSpeedFactor = 1.25f;
		float TurnRateDegreesPerSecond = 540.f;
	};

	struct FFollowEntry
	{
		int32 UnitIndex = INDEX_NONE;
		int32 AnchorIndex = INDEX_NONE;
		FVector2D Offset = FVector2D::ZeroVector;
	};

	// Formationsfolgen: jede Einheit strebt ihren Platz relativ zum (bereits aktualisierten) Anker an.
	// Entries muessen Anker vor Folgern enthalten. Einheiten, die ihren Platz bei stehendem Anker erreichen,
	// wechseln auf Idle und landen in OutSettledIndices.
	MILSIMCORE_API void FollowStep(
		TArrayView<FMilUnitTransform> Transforms,
		TArrayView<FMilUnitMovement> Movements,
		TArrayView<FMilUnitOrderState> OrderStates,
		TConstArrayView<FMilUnitPath> Paths,
		TConstArrayView<FMilUnitStats> Stats,
		TConstArrayView<FFollowEntry> Entries,
		float DeltaSeconds,
		const FFollowParams& Params,
		TArray<int32>& OutSettledIndices,
		TConstArrayView<float> SpeedFactors = {});	// optional je Einheit: Faktor auf die Aufholgeschwindigkeit (Haltung)
}
