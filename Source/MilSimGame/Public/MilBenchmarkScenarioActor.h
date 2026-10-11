#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MilBenchmarkSubsystem.h"
#include "MilBenchmarkScenarioActor.generated.h"

// In der Karte platziert (Stress-Karte): erzeugt beim Spielstart ein Lastszenario des Benchmarks und erteilt dessen
// Befehle - zum Ansehen im Spiel (Darstellung, Bildrate, Verhalten). In automatisierten Tests inaktiv (die Tests bauen
// ihre Szenarien selbst auf).
UCLASS()
class MILSIMGAME_API AMilBenchmarkScenarioActor : public AActor
{
	GENERATED_BODY()

public:
	AMilBenchmarkScenarioActor();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0"))
	int32 Soldiers = 5000;

	// Lastfall: Idle = nur aufstellen, Move/Fight/Order/Far/Assault = mit Befehlen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	EMilBenchmarkScenario Scenario = EMilBenchmarkScenario::Fight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim")
	bool bSpawnOnBeginPlay = true;

protected:
	virtual void BeginPlay() override;
};
