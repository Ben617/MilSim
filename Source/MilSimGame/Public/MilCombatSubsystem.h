#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilCombatSubsystem.generated.h"

class UMilUnitSubsystem;

// Kampfsimulation im festen Takt. P2-M3: Waffenzustand fortschreiben (Abklingzeit, Nachladen).
// P2-M5: Zielsuche, Feuern, Treffer, Geschosse.
UCLASS()
class MILSIMGAME_API UMilCombatSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void SimulateStep(float StepSeconds);

private:
	UPROPERTY(Transient)
	TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
};
