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
class UMilPlaceholderBodyComponent;

// PLATZHALTER-Darstellung eines Fahrzeugs (P5-M2, erweitert in GR-M3): Rumpf und Aufbau als
// zusammengesetzter Platzhalter aus dem Darstellungssatz MilSim.Visual.Vehicle, je Waffenstation ein
// TURM mit Rohr - vorher schwebte das Rohr frei auf Lafettenhoehe. Der Turm dreht mit der Station
// (SetStationYaw aus der Simulation), damit sichtbar ist, wohin das Fahrzeug zielt.
// Keine Physik, nur Sichtbarkeit; die Simulation liegt im Fahrzeugspeicher.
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
	// GR-M3: je Waffenstation ein Turmkoerper, der das Rohr traegt und mit ihm dreht
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Turrets;
	// GR-M3: Rumpf und Aufbau als zusammengesetzter Platzhalter; leer, wenn der Satz keine Teile fuehrt
	UPROPERTY(VisibleAnywhere, Category = "MilSim") TObjectPtr<UMilPlaceholderBodyComponent> PlaceholderBody;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyMaterial;
	// Farbe der Wanne aus dem Darstellungssatz; der Turm traegt sie, damit er zum Rumpf gehoert und
	// nicht zur Fraktion (sonst ist das ganze Fahrzeug blau).
	FLinearColor TurretColor = FLinearColor(0.3f, 0.32f, 0.22f);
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
