#include "MilGameMode.h"
#include "MilHUD.h"
#include "MilPlayerController.h"
#include "MilRtsCameraPawn.h"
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
	const UMilGameInstance* GameInstance = Cast<UMilGameInstance>(GetGameInstance());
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
