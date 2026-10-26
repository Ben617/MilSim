#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilSimClock.h"
#include "MilSimProfiler.h"
#include "MilSpatialGrid.h"
#include "MilSimulationSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilCommandSubsystem;
class UMilMovementSubsystem;
class UMilRepresentationSubsystem;
class UMilFormationSubsystem;
class UMilCombatSubsystem;
class UMilOrgAISubsystem;
class UMilTacticSubsystem;
class UMilExperienceSubsystem;
class UMilLogisticsSubsystem;
class UMilEngineeringSubsystem;
class UMilSmokeSubsystem;
class UMilReportSubsystem;
class UMilVehicleSystemsSubsystem;
class UMilMedicalSubsystem;
class UMilSimLODSubsystem;
class UMilAggregationSubsystem;
class UMilOrderSubsystem;
class UMilMoraleSubsystem;
class UMilCoverSubsystem;
class UMilPerceptionSubsystem;
class UMilVehicleSubsystem;
class UMilCrewSubsystem;
class UMilVehicleMovementSubsystem;
class UMilVehicleRepresentationSubsystem;

// Taktgeber der Simulation: einziger tickender Simulationsbaustein. Fuehrt pro festem Schritt in fester
// Reihenfolge aus: (1) vorherige Transforms sichern, (2) eingereihte Befehle + Auftraege fortschreiben, (3) Formationszuordnung bei Bedarf,
// (3b) Simulations-LOD, (3c) Aggregation, (4) Pfadbewegung (+ Mitglieder aggregierter Verbaende nachfuehren) (Anker/Einzeleinheiten/Umwege), (5) Formationsfolgen (navmesh-bewusst), (6) Abstandshaltung,
// (7) Kampf, (8) Verbands-KI, (9) Raumraster.
// Danach einmal pro Frame: Darstellung interpolieren. Phase 3: Reihenfolge entspricht Mass-Verarbeitungsphasen.
UCLASS()
class MILSIMGAME_API UMilSimulationSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	const FMilFixedStepClock& GetClock() const { return Clock; }

	// Spieltempo (0 = Pause, 1 = Echtzeit, bis 16). Sitzungseinstellung; im Mehrspieler nur auf dem Server (MULTIPLAYER.md).
	void SetTimeScale(float TimeScale);
	float GetTimeScale() const { return Clock.GetTimeScale(); }
	// Raster ueber Einheitenindizes des Einheitenspeichers (Stand: letzter Simulationsschritt)
	const FMilSpatialGrid& GetSpatialGrid() const { return SpatialGrid; }

	// Messstatistik je Schritt/Frame (immer aktiv, Kosten vernachlaessigbar); Anzeige im Panel, Benchmark-Berichte
	FMilSimProfiler& GetProfiler() { return Profiler; }
	const FMilSimProfiler& GetProfiler() const { return Profiler; }

	// Fuehrt sofort Steps feste Schritte aus, ohne auf Frame-Zeit zu warten (Benchmark/Tests). Darstellung wird nicht
	// aktualisiert; der Taktgeber laeuft danach normal weiter.
	void RunStepsImmediately(int32 Steps);

	// Szenariostart: setzt die schrittgebundenen Takte (Schrittzaehler fuer die LOD-Staffelung, Entscheidungstakt der
	// Verbands-KI) auf 0. Reproduzierbarkeit gilt fuer gleichen Ausgangszustand einschliesslich dieser Takte; ohne Aufruf
	// zaehlen sie ab Weltstart (dort laufen vor dem Erzeugen je nach Ladezeit unterschiedlich viele leere Schritte).
	void ResetStepPhase();
	int64 GetSimulatedSteps() const { return SimulatedSteps; }
	// Nach dem Laden eines Spielstands (SL-M2): Schrittzaehler fortsetzen, damit die Staffelung des
	// Simulations-LOD dieselbe bleibt wie vor dem Speichern.
	void SetSimulatedStepsAfterLoad(int64 Steps) { SimulatedSteps = Steps; }

private:
	void StepSimulation(float StepSeconds);

	FMilFixedStepClock Clock;
	FMilSimProfiler Profiler;
	// Anzahl ausgefuehrter Simulationsschritte (auch RunStepsImmediately) - Takt fuer den Simulations-LOD
	int64 SimulatedSteps = 0;
	FMilSpatialGrid SpatialGrid;
	TArray<FVector> GridPositionsScratch;
	// Rastergruppe je Einheitenindex (Fraktion) und feste Zuordnung Fraktion -> Gruppe (Reihenfolge des Auftretens)
	TArray<uint8> GridGroups;
	TMap<FGameplayTag, uint8> FactionGroups;
	int32 MaxStepsPerFrame = 5;

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCommandSubsystem> CommandSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilMovementSubsystem> MovementSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilRepresentationSubsystem> RepresentationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilFormationSubsystem> FormationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCombatSubsystem> CombatSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrgAISubsystem> OrgAISubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilTacticSubsystem> TacticSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilExperienceSubsystem> ExperienceSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilLogisticsSubsystem> LogisticsSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilEngineeringSubsystem> EngineeringSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSmokeSubsystem> SmokeSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilReportSubsystem> ReportSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSystemsSubsystem> VehicleSystemsSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilMedicalSubsystem> MedicalSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSimLODSubsystem> SimLODSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilAggregationSubsystem> AggregationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrderSubsystem> OrderSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilMoraleSubsystem> MoraleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCoverSubsystem> CoverSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilPerceptionSubsystem> PerceptionSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleMovementSubsystem> VehicleMovementSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleRepresentationSubsystem> VehicleRepresentationSubsystem;
	// Je Einheitenindex: von Formationsfolgen/Abstandshaltung ausgenommen (aggregiert oder in Deckung)
	TArray<uint8> ExcludedMask;
};
