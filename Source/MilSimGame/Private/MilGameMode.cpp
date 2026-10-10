#include "MilGameMode.h"
#include "MilHUD.h"
#include "MilPlayerController.h"
#include "MilRtsCameraPawn.h"

AMilGameMode::AMilGameMode()
{
	DefaultPawnClass = AMilRtsCameraPawn::StaticClass();
	PlayerControllerClass = AMilPlayerController::StaticClass();
	HUDClass = AMilHUD::StaticClass();
}
