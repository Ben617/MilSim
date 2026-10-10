#pragma once

#include "CoreMinimal.h"

// Fester Simulationstakt: sammelt Frame-Zeit und liefert die Anzahl der faelligen Simulationsschritte.
// Feste Schrittweite -> reproduzierbare Simulation (Feuerraten, Nachladen, Bewegung), unabhaengig von der Framerate.
struct MILSIMCORE_API FMilFixedStepClock
{
	explicit FMilFixedStepClock(float InStepsPerSecond = 20.f) { SetRate(InStepsPerSecond); }

	void SetRate(float StepsPerSecond);
	float GetStepSeconds() const { return StepSeconds; }

	// Liefert die Anzahl der jetzt auszufuehrenden Schritte (hoechstens MaxSteps).
	// Wird die Grenze erreicht, verfaellt die restliche Zeit (keine "Todesspirale" bei Lastspitzen).
	int32 Advance(float DeltaSeconds, int32 MaxSteps);

	// Anteil (0..1) zwischen letztem und naechstem Schritt, fuer die Interpolation der Darstellung
	float GetAlpha() const { return StepSeconds > 0.f ? static_cast<float>(Accumulator / StepSeconds) : 1.f; }

	int64 GetStepCount() const { return StepCount; }
	double GetSimulationTime() const { return StepCount * static_cast<double>(StepSeconds); }

private:
	float StepSeconds = 0.05f;
	double Accumulator = 0.0;
	int64 StepCount = 0;
};
