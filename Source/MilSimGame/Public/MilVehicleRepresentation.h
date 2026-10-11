#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilVehicleRepresentation.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMilVehicleDefinition;
class UMilVehicleSubsystem;

// PLATZHALTER-Darstellung eines Fahrzeugs (P5-M2): Quader in Fahrzeuggroesse und Fraktionsfarbe, je Waffenstation
// ein schmaler Zylinder (Lauf) auf Lafettenhoehe. Keine Physik, nur Sichtbarkeit; Simulation liegt im Fahrzeugspeicher.
UCLASS(NotPlaceable)
class MILSIMGAME_API AMilVehicleRepresentationActor : public AActor
{
	GENERATED_BODY()

public:
	AMilVehicleRepresentationActor();

	void InitializeRepresentation(FMilVehicleId InVehicle, const UMilVehicleDefinition& Definition, const FLinearColor& Color);
	void SetStationYaw(int32 Station, float RelativeYaw);
	void SetDestroyed(bool bDestroyed);
	FMilVehicleId GetVehicleId() const { return VehicleId; }

private:
	UPROPERTY(VisibleAnywhere, Category = "MilSim") TObjectPtr<UStaticMeshComponent> Body;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Barrels;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	FMilVehicleId VehicleId;
	FLinearColor BaseColor = FLinearColor::White;
};

// Verwaltet die Platzhalter-Actors der Fahrzeuge (wenige Objekte -> immer Actors, kein ISM).
// Aktualisierung je Frame aus dem Simulations-Subsystem (Interpolation zwischen den Schritten).
UCLASS()
class MILSIMGAME_API UMilVehicleRepresentationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void UpdateRepresentations(float Alpha);
	AMilVehicleRepresentationActor* FindActor(FMilVehicleId Vehicle) const;

private:
	void HandleVehicleCreated(FMilVehicleId Vehicle);
	void HandleVehicleRemoved(FMilVehicleId Vehicle);

	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TMap<FMilVehicleId, TObjectPtr<AMilVehicleRepresentationActor>> Actors;
};
