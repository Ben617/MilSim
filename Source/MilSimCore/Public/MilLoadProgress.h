#pragma once

#include "CoreMinimal.h"

// Kapitel KG (KG-M2): Fortschritt beim Aufbau einer erzeugten Welt. Generator und Weltbauer melden ihre Abschnitte
// mit Anteil (0..1) und Text; die Anzeige (Ladebildschirm im Spiel, Fortschrittsdialog im Editor) liest sie.
// Gemeldet wird auf dem Spiel-Thread; gelesen auch vom Thread des Ladebildschirms, deshalb mit Sperre.
// Ohne laufende Anzeige kosten die Meldungen nur die Sperre.
namespace MilSim::LoadProgress
{
	// Aufbau beginnt bzw. endet (verschachtelt erlaubt; nur die aeusserste Klammer zaehlt)
	MILSIMCORE_API void Begin();
	MILSIMCORE_API void End();
	MILSIMCORE_API bool IsActive();

	// Abschnitt melden: Fraction = erreichter Anteil des ganzen Aufbaus (steigt nur), Text = was jetzt laeuft
	MILSIMCORE_API void Report(float Fraction, const FText& Text);
	// Anteil innerhalb eines Bereichs [From, To] (fuer Schleifen in einem Abschnitt)
	MILSIMCORE_API void ReportWithin(float From, float To, float Inner, const FText& Text);

	MILSIMCORE_API void Get(float& OutFraction, FText& OutText);

	// Wird nach jeder Meldung auf dem meldenden Thread gerufen (Editor: Fortschrittsdialog weiterschalten)
	MILSIMCORE_API void SetListener(TFunction<void(float, const FText&)> Listener);

	// Abschnitte des Aufbaus (Anteile aus der Messung KG-M1 bei 20 x 40 km)
	inline constexpr float GeneratorStart = 0.00f;
	inline constexpr float GeneratorEnd = 0.12f;
	inline constexpr float TerrainEnd = 0.42f;
	inline constexpr float RoadsEnd = 0.77f;
	inline constexpr float StructuresEnd = 0.95f;
	inline constexpr float WorldEnd = 0.98f;
}

// Klammer um einen Aufbau (Begin/End)
struct FMilLoadProgressScope
{
	FMilLoadProgressScope() { MilSim::LoadProgress::Begin(); }
	~FMilLoadProgressScope() { MilSim::LoadProgress::End(); }
};
