#pragma once

#include "CoreMinimal.h"

// Grafikmessung (Kapitel GR, GR-M4): Auswertung der Messreihe - rein, ohne Engine-Rendering, damit sie testbar ist.
// Die Werte je Bild sammelt UMilGraphicsProbeSubsystem (Spielmodul) aus den Zaehlern der Engine.
struct FMilFrameSample
{
	float FrameMs = 0.f;	// ganzes Bild (Wanduhr)
	float GameMs = 0.f;		// Spiel-Thread
	float RenderMs = 0.f;	// Render-Thread
	float GpuMs = 0.f;		// Grafikkarte
	int32 DrawCalls = 0;
	int32 Triangles = 0;
};

struct FMilSeriesStats
{
	double Mean = 0.0;
	double P50 = 0.0;
	double P95 = 0.0;
	double P99 = 0.0;
	double Max = 0.0;
};

struct FMilGraphicsSummary
{
	int32 Frames = 0;
	FMilSeriesStats Frame;
	FMilSeriesStats Game;
	FMilSeriesStats Render;
	FMilSeriesStats Gpu;
	FMilSeriesStats DrawCalls;
	FMilSeriesStats Triangles;
	// Bilder je Sekunde aus der mittleren Bildzeit bzw. aus dem 99. Perzentil ("so schlecht wird es")
	double FpsMean = 0.0;
	double FpsP99 = 0.0;
};

namespace MilSim::Graphics
{
	// Kennwerte einer Reihe (Perzentile nach der Methode "naechster Rang"); leere Reihe -> Nullen
	MILSIMCORE_API FMilSeriesStats Summarize(TConstArrayView<double> Values);

	// Kennwerte der Messreihe
	MILSIMCORE_API FMilGraphicsSummary Summarize(TConstArrayView<FMilFrameSample> Samples);

	// Budget (docs/CONCEPT_CONTENT.md, Entscheidung 12): bei Stufe "mittel" 60 Bilder je Sekunde.
	// Gemessen wird am 95. Perzentil der Bildzeit, nicht am Mittel - ein Mittel von 60 mit Rucklern ist keins.
	MILSIMCORE_API bool MeetsFrameBudget(const FMilGraphicsSummary& Summary, double TargetFps);
}
