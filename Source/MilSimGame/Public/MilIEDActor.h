#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MilIEDActor.generated.h"

// Sprengfalle im Szenario (ENG-M6): nur Anker, im Spiel unsichtbar; Ausloeser Fahrzeug (Druckplatte) oder Annaeherung.
UCLASS()
class MILSIMGAME_API AMilIEDActor : public AActor
{
	GENERATED_BODY()

public:
	AMilIEDActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IED", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	// true = jede Annaeherung (Soldat oder Fahrzeug), false = nur Fahrzeuge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IED")
	bool bProximityTrigger = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IED", meta = (ClampMin = "50", Units = "Centimeters"))
	float TriggerRadius = 300.f;

	int32 GetIEDIndex() const { return IEDIndex; }

protected:
	virtual void BeginPlay() override;

private:
	int32 IEDIndex = INDEX_NONE;
};
