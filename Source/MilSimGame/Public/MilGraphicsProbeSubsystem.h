#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilGraphicsStats.h"
#include "MilGraphicsProbeSubsystem.generated.h"

// Was ausser der Messreihe in den Bericht gehoert: woran gemessen wurde
struct FMilGraphicsContext
{
	FString Label;
	FString Adapter;			// Grafikkarte, wie die Engine sie meldet
	FIntPoint Resolution = FIntPoint::ZeroValue;
	int32 QualityLevel = -1;	// Qualitaetsstufe der Engine 0..3 (-1 = gemischt/unbekannt)
	int32 Soldiers = 0;
	int32 Vehicles = 0;
	int32 RepresentationActors = 0;		// Einheiten als eigene Actor (nah)
	int32 InstancedComponents = 0;		// ISM-Bauteile in der Welt
	int32 Instances = 0;				// Instanzen darin
	int64 UsedPhysicalBytes = 0;		// Arbeitsspeicher des Prozesses
	int64 TextureBytes = 0;				// Texturspeicher (streaming + fest), soweit die Grafikschnittstelle ihn meldet
	int64 VideoMemoryBytes = 0;			// Grafikspeicher der Karte
	float CameraDistance = 0.f;
	// Aufteilung des Spiel-Threads je Bild (aus dem Simulations-Profiler, ms): Simulationsschritte, Darstellung
	// fortschreiben, HUD zeichnen. Der Rest (Spiel-Thread minus diese drei) ist Engine: Actor, Bauteile, Slate,
	// Warten auf den Render-Thread.
	double SimMsPerFrame = 0.0;
	double RepresentationMs = 0.0;
	double HudMs = 0.0;
	double StepMs = 0.0;			// mittlere Dauer eines Simulationsschritts
	double StepsPerFrame = 0.0;
	FString TopSegments;			// die teuersten Abschnitte des Schritts, "Name ms; ..."
};

// Grafik-Messwerkzeug (Kapitel GR, GR-M4): sammelt ueber eine feste Zahl von Bildern Bildzeit (gesamt,
// Spiel-Thread, Render-Thread, Grafikkarte), Zeichenaufrufe und Dreiecke aus den Zaehlern der Engine und schreibt
// Kennwerte samt Rahmenbedingungen als JSON nach Saved/Benchmarks und als Zeile nach Saved/Benchmarks/graphics.csv.
//
// Es misst die **Darstellung** und braucht darum echtes Rendering: mit -NullRHI gibt es keine Bilder, Start()
// lehnt dann ab. Die Simulationslast messen weiterhin die Lastfaelle (UMilBenchmarkSubsystem), die ohne Grafik
// laufen. Konsole: MilSim.Gfx.Measure [Bilder=600] [Name], MilSim.Gfx.Quality <0..3>.
UCLASS()
class MILSIMGAME_API UMilGraphicsProbeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// Kann hier ueberhaupt gemessen werden? (false ohne Rendering, z. B. -NullRHI)
	static bool CanMeasure();

	// Messung beginnen: SkipFrames Bilder verwerfen (Einschwingen), dann Frames Bilder sammeln.
	// false, wenn schon eine laeuft oder nicht gemessen werden kann.
	bool Start(int32 Frames, const FString& Label, int32 SkipFrames = 30);
	bool IsMeasuring() const { return bMeasuring; }
	// Ergebnis der letzten abgeschlossenen Messung
	bool HasResult() const { return bHasResult; }
	const FMilGraphicsSummary& GetSummary() const { return Summary; }
	const FMilGraphicsContext& GetContext() const { return Context; }
	const FString& GetReportPath() const { return ReportPath; }

	// Qualitaetsstufe der Engine (0 niedrig .. 3 episch) fuer alle Gruppen setzen. Das sind die Stufen der
	// Engine; die eigenen Stufen des Spiels entstehen in GR-M11 aus den Messwerten.
	static void SetQualityLevel(int32 Level);
	static int32 GetQualityLevel();

private:
	void Finish();
	void CollectContext();
	FString WriteReport() const;

	TArray<FMilFrameSample> Samples;
	FMilGraphicsSummary Summary;
	FMilGraphicsContext Context;
	FString ReportPath;
	int32 FramesWanted = 0;
	int32 FramesToSkip = 0;
	bool bMeasuring = false;
	bool bHasResult = false;
};
