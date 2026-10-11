#pragma once

#include "CoreMinimal.h"

// Fester Simulationstakt: sammelt Frame-Zeit und liefert die Anzahl der faelligen Simulationsschritte.
// Feste Schrittweite -> reproduzierbare Simulation (Feuerraten, Nachladen, Bewegung), unabhaengig von der Framerate.
struct MILSIMCORE_API FMilFixedStepClock
{
	explicit FMilFixedStepClock(float InStepsPerSecond = 20.f) { SetRate(InStepsPerSecond); }

	void SetRate(float StepsPerSecond);
	float GetStepSeconds() const { return StepSeconds; }

	// Spieltempo (Zeitskalierung): 0 = Pause, 1 = Echtzeit, 2 = doppelt ... (0..16). Die Schrittweite bleibt fest,
	// es laufen nur mehr bzw. weniger Schritte je Echtzeitsekunde -> Ergebnis unabhaengig vom Tempo (reproduzierbar).
	void SetTimeScale(float InTimeScale) { TimeScale = FMath::Clamp(InTimeScale, 0.f, 16.f); }
	float GetTimeScale() const { return TimeScale; }

	// Liefert die Anzahl der jetzt auszufuehrenden Schritte (hoechstens MaxSteps).
	// Wird die Grenze erreicht, verfaellt die restliche Zeit (keine "Todesspirale" bei Lastspitzen).
	int32 Advance(float DeltaSeconds, int32 MaxSteps);

	// Anteil (0..1) zwischen letztem und naechstem Schritt, fuer die Interpolation der Darstellung
	float GetAlpha() const { return StepSeconds > 0.f ? static_cast<float>(Accumulator / StepSeconds) : 1.f; }

	int64 GetStepCount() const { return StepCount; }
	double GetSimulationTime() const { return StepCount * static_cast<double>(StepSeconds); }

private:
	float StepSeconds = 0.05f;
	float TimeScale = 1.f;
	double Accumulator = 0.0;
	int64 StepCount = 0;
};

namespace MilSim::Clock
{
	// Naechste Tempostufe aus Presets (aufsteigend sortiert) relativ zum aktuellen Tempo: Direction > 0 schneller, < 0 langsamer.
	// Am Ende der Liste bleibt die letzte Stufe; leere Liste -> Current.
	MILSIMCORE_API float StepTimeScale(TConstArrayView<float> Presets, float Current, int32 Direction);
}
