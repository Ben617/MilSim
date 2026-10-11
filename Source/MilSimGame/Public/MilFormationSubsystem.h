#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilMovement.h"
#include "MilFormationSubsystem.generated.h"

class UMilFormationDefinition;
class UMilOrganizationSubsystem;
class UMilUnitSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilUnitFormationEvent, FMilUnitId);

// Formationssystem: haelt fuer jede Einheit Anker und Sollversatz (FMilUnitFormationSlot im Einheitenspeicher)
// und bewegt Folger im festen Takt auf ihre Plaetze. Nur Wurzelanker (bzw. abgekoppelte Einheiten) folgen Pfaden.
UCLASS()
class MILSIMGAME_API UMilFormationSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Simulation (vom UMilSimulationSubsystem): Zuordnungen bei Bedarf neu berechnen, Folger bewegen
	void RebuildIfDirty();
	void SimulateFollowStep(float StepSeconds);
	void MarkDirty() { bDirty = true; }

	// Einheiten aus der Formation loesen (Einzelbefehl) bzw. wieder eingliedern
	void SetDetached(TConstArrayView<FMilUnitId> Units, bool bDetached);

	// Stellt einen Verband sofort in Formation auf (Mittelpunkt bei Origin, Blickrichtung = Origin-Yaw)
	void SnapOrgToFormation(FMilOrgId Org, const FTransform& Origin);

	// Formationsdaten
	FGameplayTag GetEffectiveFormationTag(FMilOrgId Org) const;
	FMilFormationParams GetParamsForOrg(FMilOrgId Org) const;
	const UMilFormationDefinition* FindDefinition(const FGameplayTag& FormationTag) const;
	// Formation fuer Schnelltaste F1.. (Index 0 = F1); nullptr, wenn nicht belegt
	const UMilFormationDefinition* GetHotkeyFormation(int32 Index) const;
	int32 NumHotkeyFormations() const { return HotkeyFormations.Num(); }

	// Folger hat seinen Platz bei stehendem Anker erreicht
	FMilUnitFormationEvent OnUnitFormationSettled;

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;

	UPROPERTY(Transient)
	TMap<FGameplayTag, TObjectPtr<const UMilFormationDefinition>> Definitions;

	UPROPERTY(Transient)
	TArray<TObjectPtr<const UMilFormationDefinition>> HotkeyFormations;

	TArray<MilSim::Movement::FFollowEntry> FollowEntries;
	TArray<int32> SettledScratch;
	TArray<float> SpeedFactorScratch;
	bool bDirty = true;
};
