#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilVehicleMovementSubsystem.generated.h"

class UMilVehicleSubsystem;
class UMilCrewSubsystem;
class UMilSurfaceSubsystem;

// Bodenbewegung der Fahrzeuge (Phase 5, P5-M4). Je Schritt: fahrbereit (Fahrer, Kraftstoff, Antrieb), Untergrund,
// Kinematik (MilSim::VehicleMovement::Step), Bodenhoehe, Kraftstoff, Laerm. Pfade auf dem Fahrzeug-Navmesh
// (Agent "Vehicle"). Fahrbefehle kommen aus dem Befehlssystem (direkt an Fahrzeuge oder ueber die Gruppe).
UCLASS()
class MILSIMGAME_API UMilVehicleMovementSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void SimulateStep(float StepSeconds);

	// Fahrzeuge nebeneinander zum Ziel (Front zum Ziel); BackOffset: so weit hinter dem Ziel anhalten (Fahrzeug folgt
	// der abgesessenen Gruppe). Liefert die Zahl der Fahrzeuge mit Weg.
	int32 ExecuteMove(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target, bool bFast, float BackOffset = 0.f);
	void Stop(TConstArrayView<FMilVehicleId> Vehicles);

	bool IsMoving(FMilVehicleId Vehicle) const;
	// Fahrbereit: Fahrer handlungsfaehig, Kraftstoff vorhanden, Antrieb nicht zerstoert, Fahrzeug nicht zerstoert
	bool CanDrive(FMilVehicleId Vehicle) const;
	// Je Fahrzeugindex (Stand des letzten Schritts)
	float GetNoiseRange(int32 VehicleIndex) const { return NoiseRanges.IsValidIndex(VehicleIndex) ? NoiseRanges[VehicleIndex] : 0.f; }
	FGameplayTag GetSurface(int32 VehicleIndex) const { return Surfaces.IsValidIndex(VehicleIndex) ? Surfaces[VehicleIndex] : FGameplayTag(); }

	// Agent fuer das Fahrzeug-Navmesh (DefaultEngine.ini, SupportedAgents "Vehicle")
	static constexpr float NavAgentRadius = 150.f;
	static constexpr float NavAgentHeight = 250.f;
	// Abstand, mit dem Fahrzeuge einer abgesessenen Gruppe folgen
	static constexpr float FollowBackOffset = 2000.f;

private:
	float ComputeMobilityFactor(int32 VehicleIndex) const;
	bool CanDriveIndex(int32 VehicleIndex) const;

	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSurfaceSubsystem> SurfaceSubsystem;

	TArray<float> NoiseRanges;
	TArray<FGameplayTag> Surfaces;
};
