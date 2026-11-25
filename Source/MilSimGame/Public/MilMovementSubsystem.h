#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilSpatialGrid.h"
#include "MilMovementSubsystem.generated.h"

class UMilUnitSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilUnitMovementEvent, FMilUnitId);

// Bewegt alle Einheiten gebuendelt entlang ihrer Pfade (MilSim::Movement::Step).
// Wird vom UMilSimulationSubsystem im festen Takt aufgerufen; tickt nicht selbst.
// Phase 3: wird zum Mass-Prozessor; Aktualisierungsrate dann abhaengig von Simulations-LOD.
UCLASS()
class MILSIMGAME_API UMilMovementSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Grundlast 2: Haltungs- x Unterdrueckungsfaktor je Einheit aus dem letzten SimulateStep, einmal abholbar
	 *  (danach false, damit ein Aufruf ohne vorherigen Bewegungsschritt selbst rechnet). */
	bool ConsumePostureMoraleFactors(TArray<float>& Out)
	{
		if (!bPostureMoraleFresh)
		{
			return false;
		}
		bPostureMoraleFresh = false;
		Out = PostureMoraleFactors;
		return true;
	}

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void SimulateStep(float StepSeconds);

	// Abstandshaltung zwischen Einheiten (nach Pfad- und Formationsbewegung); Verschiebungen ins Hindernis
	// werden per Navmesh-Strahl verworfen
	// DeferredValidation (je Einheitenindex, optional): 1 = Navmesh-Pruefung der Verschiebung uebernimmt die gestaffelte
	// Folger-Pruefung des Formationssystems (Simulations-LOD), hier keine eigene Pruefung
	// Frozen (optional): 1 = starr mitgefuehrt (aggregierter Verband) -> unbeweglich, keine Pruefung
	// FollowRemaining (optional, K-M2): Restweg der Folger zum Platz -> Vorrang beim Ausweichen zweier laufender Einheiten
	void ResolveSeparation(const FMilSpatialGrid& Grid, TConstArrayView<uint8> DeferredValidation = {}, TConstArrayView<uint8> Frozen = {},
		TConstArrayView<float> FollowRemaining = {});

	// Debug-Zeichnung (CVar MilSim.Debug.ShowPaths), einmal pro Frame
	void DrawDebug() const;

	FMilUnitMovementEvent OnUnitMovementFinished;

private:
	UPROPERTY(Transient) TObjectPtr<class UMilNavClearanceSubsystem> ClearanceSubsystem;

	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;

	TArray<int32> FinishedScratch;
	TArray<float> SpeedCapScratch;
	// Grundlast 2: Haltung x Unterdrueckung aus diesem Schritt fuer die Formation (sonst rechnet sie es noch einmal)
	TArray<float> PostureMoraleFactors;
	bool bPostureMoraleFresh = false;
	// Untergrund der Infanterie (A-M2, Schnee): Faktor je Einheit, gestaffelt 1 Hz aufgefrischt, nur wenn es Schnee gibt
	TArray<float> SurfaceFactors;
	int64 SurfaceStep = 0;
	// Fernweg verfeinern: je Einheit alle RefineInterval Schritte, hoechstens MaxRefinesPerStep Einheiten je Schritt
	static constexpr int32 RefineInterval = 10;
	static constexpr int32 MaxRefinesPerStep = 16;
	TArray<FVector> SeparationBefore;
	TArray<float> RadiusScratch;
	TArray<float> RemainingScratch;
	TArray<uint8> MobileScratch;
	TArray<int32> MovedScratch;
};
