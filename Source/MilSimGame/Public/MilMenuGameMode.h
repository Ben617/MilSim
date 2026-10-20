#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MilMenuGameMode.generated.h"

class SWidget;

// Menue "Gefechtsaufstellung" (Kapitel F1, F1-M2): eigener Spielmodus der Menuekarte L_MainMenu - kein RTS, nur die Oberflaeche
UCLASS()
class MILSIMGAME_API AMilMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMilMenuGameMode();
};

// Spielersteuerung im Menue: zeigt das Slate-Menue (SMilMainMenu), Maus frei, Eingabe nur fuer die Oberflaeche
UCLASS()
class MILSIMGAME_API AMilMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMilMenuPlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	TSharedPtr<SWidget> MenuRoot;
};
