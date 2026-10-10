#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilUnitStore.h"
#include "MilUnitSubsystem.generated.h"

class UMilUnitDefinition;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilUnitEvent, FMilUnitId);

// Besitzt den Simulationszustand aller Einheiten einer Welt. Einzige Wahrheit fuer Position,
// Bewegung und Auftragszustand; Actors sind nur Darstellung (siehe UMilRepresentationSubsystem).
UCLASS()
class MILSIMGAME_API UMilUnitSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	FMilUnitId CreateUnit(const UMilUnitDefinition& Definition, const FMilUnitSpawnParams& Params);
	bool RemoveUnit(FMilUnitId Id);

	const FMilUnitStore& GetStore() const { return Store; }
	// Schreibzugriff nur fuer Simulationssysteme (Bewegung, Befehle), nicht fuer UI
	FMilUnitStore& GetStoreMutable() { return Store; }

	FMilUnitEvent OnUnitCreated;
	FMilUnitEvent OnUnitRemoved;

private:
	UPROPERTY()
	FMilUnitStore Store;
};
