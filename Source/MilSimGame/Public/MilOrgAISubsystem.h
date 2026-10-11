#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilOrgAI.h"
#include "MilOrgAISubsystem.generated.h"

class UMilCommandSubsystem;
class UMilOrganizationSubsystem;
class UMilUnitSubsystem;

// KI fuer alle obersten Verbaende, die nicht zur Spielerfraktion gehoeren. Entscheidet im groben Takt
// (MilSim::OrgAI::Decide) und erteilt Befehle ausschliesslich ueber UMilCommandSubsystem (gleicher Weg wie der Spieler).
UCLASS()
class MILSIMGAME_API UMilOrgAISubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Vom UMilSimulationSubsystem im festen Takt
	void SimulateStep(float StepSeconds);

	// Zustand eines KI-Verbandes (false, wenn der Verband nicht von der KI gefuehrt wird)
	bool GetOrgState(FMilOrgId Org, EMilOrgAIState& OutState) const;

	// Entscheidungstakt neu beginnen (Szenariostart, siehe UMilSimulationSubsystem::ResetStepPhase)
	void ResetDecisionTimer() { DecisionTimer = 0.f; }

private:
	void DecideFor(FMilOrgId Org, FMilOrgAIMemory& Memory, float DeltaSeconds);

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCommandSubsystem> CommandSubsystem;

	FMilOrgAIParams Params;
	TMap<FMilOrgId, FMilOrgAIMemory> Memories;
	float DecisionTimer = 0.f;
};
