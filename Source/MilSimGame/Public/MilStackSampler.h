#pragma once

#include "CoreMinimal.h"
#include "HAL/Runnable.h"
#include "HAL/ThreadSafeBool.h"

class FRunnableThread;

// Grundlast (2026-11-24): Stichproben-Messwerkzeug fuer die Lastfaelle.
//
// Ein eigener Thread haelt den Ziel-Thread (den Spiel-Thread) in festen Abstaenden kurz an, liest seinen
// Aufrufstapel ueber FPlatformStackWalk::CaptureThreadStackBackTrace und laesst ihn weiterlaufen. Erst nach dem Lauf
// werden die Adressen in Funktionsnamen uebersetzt und ausgewertet:
//  - Eigenzeit: oberster Rahmen (die Funktion, die gerade rechnet - oft eine Engine-Hilfsfunktion);
//  - Eigenzeit MilSim: der oberste Rahmen aus dem Projekt (rechnet Engine-Hilfen dem Aufrufer im Spiel zu);
//  - Gesamtzeit: die Funktion steht irgendwo im Stapel (je Stichprobe einmal gezaehlt).
//
// Nur fuer Messlaeufe (Konsole MilSim.Perf.Sample, Bericht Saved/Benchmarks/Samples_*.md), nicht im Spiel. Das
// Anhalten kostet je Stichprobe einige Mikrosekunden; die Abschnittszeiten eines Laufs mit Stichproben sind deshalb
// etwas hoeher und nicht mit Laeufen ohne zu vergleichen. Anteile sind verlaesslich, Absolutwerte nicht.
class MILSIMGAME_API FMilStackSampler : public FRunnable
{
public:
	static constexpr int32 MaxDepth = 48;

	explicit FMilStackSampler(uint32 InTargetThreadId, float InIntervalMs = 1.f);
	virtual ~FMilStackSampler() override;

	// Startet den Messthread (auf dem Spiel-Thread aufrufen); Finish haelt ihn an und wartet auf ihn.
	void Begin();
	void Finish();
	int32 NumSamples() const { return Depths.Num(); }

	// Bericht als Markdown (Tabellen mit TopN Zeilen). Uebersetzt die Adressen (beim ersten Mal langsam: Symbole).
	// StackFilter: nur Stichproben mit einem Rahmen, der so beginnt (leer = alle, z. B. fuer den Kartenaufbau)
	FString BuildReport(const FString& Title, double MeanStepMs, int32 TopN = 50, const FString& StackFilter = TEXT("UMilSimulationSubsystem::")) const;

	// FRunnable
	virtual uint32 Run() override;
	virtual void Stop() override { bStopping = true; }

private:
	uint32 TargetThreadId = 0;
	float IntervalMs = 1.f;
	FThreadSafeBool bStopping = false;
	FRunnableThread* Thread = nullptr;
	// Stapel hintereinander; Depths[i] Rahmen der Stichprobe i (nur der Messthread schreibt, gelesen nach Finish)
	TArray<uint64> Frames;
	TArray<int32> Depths;
};
