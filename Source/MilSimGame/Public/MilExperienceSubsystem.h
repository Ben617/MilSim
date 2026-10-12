#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilExperienceSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilOrganizationSubsystem;
class UMilSimLODSubsystem;

// Erfahrungsgewinn (N-M3): je Sekunde Punkte fuer Soldaten unter Beschuss; ueberstandene Gefechte (oberster Verband war im
// Kontakt und ist es seit EngagementEndSeconds nicht mehr) geben allen handlungsfaehigen Soldaten Punkte. Treffer verbucht
// das Kampfsystem direkt. Aufstieg ueber UMilUnitSubsystem::AddExperience (Ereignis OnExperienceLevelUp).
UCLASS()
class MILSIMGAME_API UMilExperienceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void SimulateStep(float StepSeconds);

	int32 NumEngagementsCompleted() const { return EngagementsCompleted; }

	static constexpr float UpdateSeconds = 1.f;
	static constexpr float EngagementEndSeconds = 15.f;
	static constexpr float MinEngagementSeconds = 5.f;

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilSimLODSubsystem> SimLODSubsystem;

	struct FEngagement
	{
		float ContactSeconds = 0.f;
		float QuietSeconds = 0.f;
	};
	TMap<FMilOrgId, FEngagement> Engagements;
	float Accumulator = 0.f;
	int32 EngagementsCompleted = 0;
};
