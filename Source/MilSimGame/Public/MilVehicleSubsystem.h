#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilVehicleStore.h"
#include "MilVehicleSubsystem.generated.h"

class UMilVehicleDefinition;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilVehicleEvent, FMilVehicleId);

// Besitzer des Fahrzeugspeichers (P5-M2). Erzeugt/entfernt Fahrzeuge, haelt ihre Definitionen am Leben und meldet
// Aenderungen (Darstellung, Auswahl). Simulation (Bewegung, Besatzung, Kampf) folgt in P5-M3 ... M5.
UCLASS()
class MILSIMGAME_API UMilVehicleSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	FMilVehicleId CreateVehicle(const UMilVehicleDefinition& Definition, const FMilVehicleSpawnParams& Params);
	bool RemoveVehicle(FMilVehicleId Vehicle);

	const FMilVehicleStore& GetStore() const { return Store; }
	FMilVehicleStore& GetStoreMutable() { return Store; }

	// Fahrzeug, in dem ein Soldat sitzt (ungueltig = keins); Sitzindex ueber den Speicher
	FMilVehicleId FindVehicleOfUnit(FMilUnitId Unit) const;

	FMilVehicleEvent OnVehicleCreated;
	FMilVehicleEvent OnVehicleRemoved;

private:
	FMilVehicleStore Store;

	UPROPERTY(Transient)
	TArray<TObjectPtr<const UMilVehicleDefinition>> Definitions;
};
