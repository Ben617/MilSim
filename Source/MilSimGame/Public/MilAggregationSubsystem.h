#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilAggregate.h"
#include "MilIds.h"
#include "MilAggregationSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilOrganizationSubsystem;
class UMilFormationSubsystem;
class UMilSimLODSubsystem;

// Aggregierte Verbaende (P3-M5): oberste Verbaende ohne Gegner im Umkreis (Rand zu Rand >= AggregateDistance, kein
// Kontakt) werden als ein Datensatz gefuehrt (Core: MilAggregate). Nur der Formationsanker wird einzeln simuliert;
// die uebrigen Soldaten werden starr mitgefuehrt und gestaffelt (1 Hz) auf das Navmesh projiziert. Sie sind von
// Formationsfolgen, Abstandshaltung und deren Navmesh-Pruefungen ausgenommen. Bei Annaeherung eines Gegners
// (< 90 % der Grenze), Kontakt, Ausfall des Ankers oder Aenderung der Formationszuordnung wird disaggregiert:
// Positionen aufs Navmesh, Einzeldaten unveraendert. Entscheidung nur aus dem Simulationszustand (reproduzierbar).
// CVar MilSim.Aggregation.Enabled.
UCLASS()
class MILSIMGAME_API UMilAggregationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Im Schritt nach dem Simulations-LOD: aggregieren/disaggregieren
	void UpdateStep();
	// Im Schritt nach der Pfadbewegung: Mitglieder dem Anker nachfuehren
	void FollowAnchors();

	// Je Einheitenindex: 1 = starr mitgefuehrt (nicht einzeln simuliert)
	TConstArrayView<uint8> GetFrozenMask() const { return FrozenMask; }
	bool IsAggregated(FMilOrgId Org) const { return Records.Contains(Org); }
	const FMilAggregateRecord* FindRecord(FMilOrgId Org) const { return Records.Find(Org); }
	int32 NumAggregatedOrgs() const { return Records.Num(); }
	int32 NumFrozenUnits() const;

	// Ab diesem Gegnerabstand (Rand zu Rand) wird aggregiert; unter 90 % davon disaggregiert
	float AggregateDistance = 110000.f;
	float DisaggregateFactor = 0.9f;

private:
	bool CanAggregate(FMilOrgId Root, FMilUnitId& OutAnchor, TArray<FMilUnitId>& OutUnits) const;
	void Disaggregate(FMilOrgId Org);
	void RebuildFrozenMask();
	void HandleUnitRemoved(FMilUnitId Unit);

	TMap<FMilOrgId, FMilAggregateRecord> Records;
	// Stand der Formationszuordnung beim Aggregieren (Aenderung -> disaggregieren)
	TMap<FMilOrgId, int32> RecordFormationRevision;
	TArray<uint8> FrozenMask;
	bool bMaskDirty = true;

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilFormationSubsystem> FormationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSimLODSubsystem> SimLODSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilNavClearanceSubsystem> ClearanceSubsystem;
};
