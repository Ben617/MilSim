#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilBallistics.h"
#include "MilIds.h"
#include "MilCombatSubsystem.generated.h"

class FMilSpatialGrid;
class UMilOrganizationSubsystem;
class UMilUnitSubsystem;

// Kampfsimulation im festen Takt (vom UMilSimulationSubsystem):
// Waffenzustand -> Zielsuche (gestaffelt, Sichtlinien-Budget) -> Feuern -> Sofortstrahl bzw. Geschoss -> Schaden.
// Treffer werden analytisch gegen Einheitenzylinder aus Simulationsdaten berechnet (keine Actor-Physik);
// die Umgebung verdeckt ueber Strahltests gegen die Welt (WorldStatic).
UCLASS()
class MILSIMGAME_API UMilCombatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	struct FFactionStats
	{
		int32 ShotsFired = 0;
		int32 EnemyHits = 0;
		int32 FriendlyHits = 0;
		int32 FriendlyBlocked = 0; // Schuesse unterlassen, weil Eigene in der Schussbahn standen (P4-M7)
	};

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Grid: Raumraster ueber Einheitenindizes (Stand letzter Schritt; nur Vorauswahl, exakte Tests mit aktuellen Daten)
	// GridGroups (optional, je Einheitenindex): Gruppe im Raster (Fraktion) -> Zielsuche fragt nur fremde Gruppen ab
	void SimulateStep(float StepSeconds, const FMilSpatialGrid& Grid, TConstArrayView<uint8> GridGroups = {});

	// Debug-Leuchtspuren (CVar MilSim.Debug.ShowShots), einmal pro Frame
	void DrawDebug() const;

	FFactionStats GetFactionStats(const FGameplayTag& Faction) const;
	int32 NumProjectilesInFlight() const { return Projectiles.Num(); }

private:
	struct FShotTrace
	{
		FVector Start = FVector::ZeroVector;
		FVector End = FVector::ZeroVector;
		bool bHitUnit = false;
		double Time = 0.0;
	};

	void PrepareStepData();
	void UpdateTargets(float StepSeconds, const FMilSpatialGrid& Grid);
	void FireWeapons(const FMilSpatialGrid& Grid);
	void ResolveShot(int32 Shooter, int32 Target, const FMilSpatialGrid& Grid);
	void StepProjectiles(float StepSeconds, const FMilSpatialGrid& Grid);
	// Einheit entlang eines Strahls treffen; liefert true bei Einheitentreffer
	bool TraceAndHit(const FVector& Origin, const FVector& Direction, float MaxDistance, int32 ExcludeIndex,
		const FGameplayTag& ShooterFaction, float Damage, const FMilSpatialGrid& Grid, FVector& OutEnd, float& OutBlockedAt);
	bool HasLineOfSight(const FVector& From, const FVector& To) const;
	float TraceWorld(const FVector& From, const FVector& Direction, float MaxDistance) const;
	void AddTrace(const FVector& Start, const FVector& End, bool bHitUnit);

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilSimLODSubsystem> SimLODSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilPerceptionSubsystem> PerceptionSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCrewSubsystem> CrewSubsystem;

	TArray<FMilProjectile> Projectiles;
	TArray<FShotTrace> Traces;
	TMap<FGameplayTag, FFactionStats> Stats;

	// Je Schritt aufbereitete Daten (Index = Einheitenindex)
	TArray<FVector> Bases;
	TArray<float> Radii;
	TArray<float> Heights;
	TMap<FMilOrgId, FMilUnitId> FocusTargets;
	TArray<int32> QueryScratch;
	int32 LineOfSightBudget = 0;
	TConstArrayView<uint8> CurrentGridGroups;

	// Zaehler fuer die Messstatistik (je Schritt zurueckgesetzt)
	mutable int32 NumLineOfSightTraces = 0;
	mutable int32 NumShotTraces = 0;
	int32 NumTargetSearches = 0;
	int32 NumTargetSearchesDeferred = 0;

	// Parameter (Phase 2 fest; spaeter in Einstellungen/Daten)
	float SearchInterval = 0.5f;
	// P3-M6: 128 -> 512 (mit 5 000 Soldaten wurden ~230 faellige Suchen je Schritt verschoben; Traces kosten ~2 us)
	int32 MaxLineOfSightTracesPerStep = 512;
	int32 MaxCandidatesPerSearch = 8;
	float MovingDispersionFactor = 2.f;
	float WoundedDispersionFactor = 1.5f;
	float DownedBodyHeight = 40.f;
};
