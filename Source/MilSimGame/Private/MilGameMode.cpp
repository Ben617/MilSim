#include "MilGameMode.h"
#include "MilHUD.h"
#include "MilPlayerController.h"
#include "MilRtsCameraPawn.h"
#include "MilSaveGame.h"
#include "MilScenarioSubsystem.h"
#include "MilSimLog.h"
#include "Engine/World.h"

AMilGameMode::AMilGameMode()
{
	DefaultPawnClass = AMilRtsCameraPawn::StaticClass();
	PlayerControllerClass = AMilPlayerController::StaticClass();
	HUDClass = AMilHUD::StaticClass();
}

void AMilGameMode::StartPlay()
{
	Super::StartPlay();
	UMilGameInstance* GameInstance = Cast<UMilGameInstance>(GetGameInstance());
	// Spielstand laden (SL-M4): Er bringt Kraefte, Welt und Szenario mit, deshalb wird keine Aufstellung aufgebaut.
	if (GameInstance && GameInstance->HasPendingLoad())
	{
		const FString Slot = GameInstance->GetPendingLoadSlot();
		GameInstance->ClearPendingLoad();
		FString Reason;
		if (UMilSaveSubsystem* Saves = GetWorld()->GetSubsystem<UMilSaveSubsystem>())
		{
			if (Saves->LoadFromSlot(Slot, &Reason))
			{
				UE_LOG(LogMilSim, Log, TEXT("Spielstand \"%s\" ist im Gefecht angekommen"), *Slot);
			}
			else
			{
				UE_LOG(LogMilSim, Error, TEXT("Spielstand \"%s\" nicht geladen: %s"), *Slot, *Reason);
			}
		}
		return;
	}
	if (GameInstance && GameInstance->ShouldBuildIn(GetWorld()))
	{
		if (UMilScenarioSubsystem* Scenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>())
		{
			FString Error;
			if (!Scenario->BuildScenario(GameInstance->GetPendingSetup(), &Error))
			{
				UE_LOG(LogMilSim, Error, TEXT("Gefechtsaufstellung nicht aufgebaut: %s"), *Error);
			}
		}
	}
}
