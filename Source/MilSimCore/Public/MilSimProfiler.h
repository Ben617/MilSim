#pragma once

#include "CoreMinimal.h"

// Messabschnitte. "Schritt"-Abschnitte werden je Simulationsschritt aufsummiert (BeginStep/EndStep),
// "Frame"-Abschnitte je Frame direkt als Probe eingetragen (RecordFrameSample).
enum class EMilSimSegment : uint8
{
	// je Simulationsschritt
	Step,             // gesamter Schritt
	Commands,         // Befehle ausfuehren (inkl. Pfadsuche fuer Anker)
	FormationAssign,  // Formationszuordnung bei Bedarf
	SimLOD,           // Gefechtsrelevanz/Simulations-LOD bestimmen
	Aggregation,      // aggregieren/disaggregieren und Mitglieder nachfuehren
	Movement,         // Pfadbewegung
	Follow,           // Formationsfolgen (inkl. Navmesh-Pruefung und Umwege)
	Separation,       // Abstandshaltung
	Combat,           // Kampf gesamt
	CombatTargets,    //   davon Zielsuche (inkl. Sichtlinien)
	CombatFire,       //   davon Feuern/Treffer
	CombatProjectiles,//   davon Geschossflug
	AI,               // Verbands-KI
	Grid,             // Raumraster
	// Kapitel Leistung (L-M1): Systeme im Kampfblock und Unterabschnitte
	Perception,       // Wahrnehmung (Kontakte, Aufklaerung, Hoeren)
	Morale,           // Moral und Erfahrung
	Cover,            // Deckung und Gefahrenkarte
	Logistics,        // Logistik
	Engineering,      // Pioniere (Stellungen, Minen, IEDs)
	CombatStations,   // Waffenstationen der Fahrzeuge
	CombatSecondary,  // Nahkampf, Zusatzwaffen, Handgranaten
	FollowTrails,
	FollowRouting,	// Umwegplanung der Folger
	FollowValidate,	// Navmesh-Pruefung der Folgeschritte
	//     // Spur je Anker (Kurvenlaufen)
	// je Frame
	Frame,            // Frame-Zeit (DeltaTime)
	Representation,   // Darstellung interpolieren
	Hud,              // HUD zeichnen
	Count
};

// Zaehler je Simulationsschritt (Kosten treibende Abfragen und Zustandsgroessen)
enum class EMilSimCounter : uint8
{
	NavRaycasts,
	NavProjections,
	PathQueries,
	LineOfSightTraces,
	ShotTraces,
	TargetSearches,
	TargetSearchesDeferred, // faellige Zielsuchen, die wegen des Sichtlinien-Budgets verschoben wurden
	ActiveUnits,
	Projectiles,
	SimLODHigh,   // Einheiten je Simulations-LOD-Stufe
	SimLODMedium,
	SimLODLow,
	AggregatedUnits, // starr mitgefuehrte Soldaten aggregierter Verbaende
	Count
};

// Ringpuffer von Messwerten mit Mittelwert, Perzentil und Maximum (ueber die gespeicherten Werte)
class MILSIMCORE_API FMilSampleSeries
{
public:
	explicit FMilSampleSeries(int32 InCapacity = 1200) { SetCapacity(InCapacity); }

	void SetCapacity(int32 InCapacity);
	void Add(double Value);
	void Reset();

	int32 Num() const { return Samples.Num(); }
	double Last() const { return Samples.IsEmpty() ? 0.0 : Samples[(Next + Samples.Num() - 1) % Samples.Num()]; }
	double Mean() const;
	double Max() const;
	// Perzentil 0..100 (naechster Rang), 0 bei leerer Reihe
	double Percentile(double P) const;

private:
	TArray<double> Samples;
	int32 Capacity = 1200;
	int32 Next = 0;
};

// Messstatistik der Simulation: Zeiten in Millisekunden, Zaehler als Anzahl je Schritt.
// Rein (keine Welt), vom Simulations-Subsystem gehalten; Messpunkte nutzen FScope bzw. AddCount.
class MILSIMCORE_API FMilSimProfiler
{
public:
	explicit FMilSimProfiler(int32 Capacity = 1200);

	void SetCapacity(int32 Capacity);
	void Reset();

	void BeginStep();
	// Traegt die Summen des Schritts als je eine Probe in die Schritt-Reihen und Zaehler-Reihen ein
	void EndStep();
	bool IsInStep() const { return bInStep; }

	void AddMilliseconds(EMilSimSegment Segment, double Milliseconds);
	void AddCount(EMilSimCounter Counter, int64 Amount = 1);
	void SetCount(EMilSimCounter Counter, int64 Value);
	void RecordFrameSample(EMilSimSegment Segment, double Milliseconds);

	const FMilSampleSeries& GetSeries(EMilSimSegment Segment) const { return Series[static_cast<int32>(Segment)]; }
	const FMilSampleSeries& GetCounterSeries(EMilSimCounter Counter) const { return CounterSeries[static_cast<int32>(Counter)]; }
	int64 GetStepCount() const { return StepCount; }

	static bool IsStepSegment(EMilSimSegment Segment) { return Segment < EMilSimSegment::Frame; }
	static const TCHAR* GetSegmentName(EMilSimSegment Segment);
	static const TCHAR* GetCounterName(EMilSimCounter Counter);

	// Misst die Zeit bis zum Ende des Gueltigkeitsbereichs (Profiler darf nullptr sein)
	struct MILSIMCORE_API FScope
	{
		FScope(FMilSimProfiler* InProfiler, EMilSimSegment InSegment);
		~FScope();
		FScope(const FScope&) = delete;
		FScope& operator=(const FScope&) = delete;
	private:
		FMilSimProfiler* Profiler;
		EMilSimSegment Segment;
		uint64 StartCycles;
	};

private:
	FMilSampleSeries Series[static_cast<int32>(EMilSimSegment::Count)];
	FMilSampleSeries CounterSeries[static_cast<int32>(EMilSimCounter::Count)];
	double StepAccum[static_cast<int32>(EMilSimSegment::Count)] = {};
	int64 CounterAccum[static_cast<int32>(EMilSimCounter::Count)] = {};
	int64 StepCount = 0;
	bool bInStep = false;
};
