#pragma once

#include "CoreMinimal.h"
#include "MilUnitData.h"
#include "MilUnitDefinition.h"
#include "MilSpatialGrid.h"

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
		float FacingOffset = 0.f;	// Blickrichtung im Stand relativ zum Anker (F-M1)
		// Formationstreue (UT-M7): eigene Toleranz am Sollplatz in cm; 0 = die der Parameter.
		// Je Eintrag und nicht global, weil sie am taktischen Profil des Verbandes haengt.
		float SettleTolerance = 0.f;
	};

	// Platzberechnung (K-M1): ersetzt die starre Formel Anker + Versatz gedreht um die Ankerblickrichtung, z. B. durch
	// Plaetze auf der Spur des Ankers (Nachfolgerprinzip)
	struct ISlotProvider
	{
		virtual ~ISlotProvider() = default;
		virtual FVector SlotOf(const FFollowEntry& Entry, const FMilUnitTransform& Anchor, bool bAnchorMoving) const = 0;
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
		TConstArrayView<float> SpeedFactors = {},		// optional je Einheit: Faktor auf die Aufholgeschwindigkeit (Haltung)
		TConstArrayView<FVector> TargetCorrections = {},	// optional je Eintrag: Verschiebung des Sollplatzes (Welt)
		const ISlotProvider* SlotProvider = nullptr,		// optional: eigene Platzberechnung (K-M1)
		TArrayView<float> OutRemaining = {});				// optional je Einheit: Restweg zum Platz (K-M2, Vorrang beim Ausweichen)

	// Abstandshaltung: ueberlappende Einheiten (2D, Koerperradien) werden auseinandergeschoben. Nicht bewegliche
	// Einheiten (Mobile = 0) sind feste Hindernisse, wenn bImmobileAreObstacles, sonst werden sie ignoriert
	// (z. B. Gefallene: am Boden liegend, blockieren nicht). Ein Durchlauf je Aufruf, Paare in Indexreihenfolge
	// (deterministisch). Grid: Raster ueber dieselben Indizes (Vorauswahl), QueryMargin deckt Bewegung seit dem Aufbau ab.
	MILSIMCORE_API void ResolveSeparation(
		TArrayView<FMilUnitTransform> Transforms,
		TConstArrayView<float> Radii,
		TConstArrayView<uint8> Mobile,
		const FMilSpatialGrid& Grid,
		float QueryMargin,
		TArray<int32>& OutMovedIndices,
		bool bImmobileAreObstacles = true,
		TConstArrayView<FVector> Velocities = {},	// optional: laufende Einheiten weichen stehenden seitlich aus
		TConstArrayView<float> Remaining = {});		// optional (K-M2): zwei laufende - wer naeher am Ziel ist, hat Vorrang, der andere weicht seitlich aus
}
