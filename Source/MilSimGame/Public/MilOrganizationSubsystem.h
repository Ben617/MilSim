#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilOrganizationModel.h"
#include "MilOrganizationSubsystem.generated.h"

class UMilOrgTemplate;

// Haelt die Organisationshierarchie einer Welt und erzeugt Verbaende aus Templates.
UCLASS()
class MILSIMGAME_API UMilOrganizationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Erzeugt Organisation und Einheiten. Aufstellung Phase 1: Raster um Origin (Formationen folgen in M6).
	FMilOrgId SpawnFromTemplate(const UMilOrgTemplate& Template, const FGameplayTag& Faction, const FTransform& Origin, float UnitSpacing);

	const FMilOrganizationModel& GetModel() const { return Model; }

	// Hierarchie ins Log schreiben (Konsole: MilSim.Debug.DumpOrgs)
	void DumpToLog() const;

private:
	void DumpOrgRecursive(FMilOrgId Org, int32 Depth) const;

	UPROPERTY()
	FMilOrganizationModel Model;
};
