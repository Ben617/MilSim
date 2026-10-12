#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilScenarioSpawner.generated.h"

class UMilOrgTemplate;

// In der Karte platzierter Startpunkt eines Verbandes. Erzeugt bei Spielbeginn (nur autoritativ)
// Organisation und Einheiten aus einem Template. Ausrichtung des Actors = Blickrichtung des Verbandes.
UCLASS()
class MILSIMGAME_API AMilScenarioSpawner : public AActor
{
	GENERATED_BODY()

public:
	AMilScenarioSpawner();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	TObjectPtr<UMilOrgTemplate> Template;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "50", Units = "Centimeters"))
	float UnitSpacing = 250.f;

	// false = in automatisierten Tests nicht erzeugen (z. B. Vorfuehr-Verbaende, die bestehende Testablaeufe stoeren wuerden)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	bool bSpawnInAutomationTests = true;

	// true = Soldaten sitzen sofort auf ihren Fahrzeugen auf (z. B. Geschuetzbedienung auf Uebungskarten)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	bool bMountOnSpawn = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "MilSim")
	FMilOrgId SpawnedOrg;

protected:
	virtual void BeginPlay() override;
};
