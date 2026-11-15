#pragma once

#include "CoreMinimal.h"

// Gezeichnete Linien vereinfachen (Spieltest 2026-11-15: im Karteneditor gezogene Graeben hatten falsche Uebergaenge).
// Eine mit der Maus gezogene Linie besteht aus vielen Punkten mit Zittern und Rueckwaertsknicken. Graeben setzen an
// jedem Punkt ein Eckstueck - bei sehr kurzen Strecken bzw. spitzen Knicken stehen diese Ecken falsch oder
// ueberlappen sich. Rein (keine Welt).
namespace MilSim::Line
{
	// 1. Ramer-Douglas-Peucker mit Toleranz (cm), 2. innere Punkte naeher als MinEdge am vorigen entfernen,
	// 3. Knicke spitzer als MaxTurnDegrees (Richtungswechsel) entfernen. Anfang und Ende bleiben.
	MILSIMCORE_API void Simplify(TArray<FVector2D>& Points, double Tolerance, double MinEdge, double MaxTurnDegrees = 100.0);
	MILSIMCORE_API void Simplify(TArray<FVector>& Points, double Tolerance, double MinEdge, double MaxTurnDegrees = 100.0);

	// Front einer gezeichneten Linie wie UMilEngineeringSubsystem::PlanStructureLine: links der Zeichnung, ausser die
	// Linie liegt ueberwiegend so, dass links zu From hin zeigt; bFlip dreht. Liefert +1 = links, -1 = rechts.
	MILSIMCORE_API int32 FrontSide(TConstArrayView<FVector2D> Points, const FVector2D& From, bool bFlip);
}
