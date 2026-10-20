#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MilGameMode.generated.h"

// Standard-GameMode fuer MilSim. M2: Zuschauer-Pawn zum Umsehen; RTS-Kamera folgt in M3.
UCLASS()
class MILSIMGAME_API AMilGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMilGameMode();
	// Gefechtsaufstellung (F1-M1): vom Menue vorgemerkte Aufstellung fuer diese Karte aufbauen
	virtual void StartPlay() override;
};
