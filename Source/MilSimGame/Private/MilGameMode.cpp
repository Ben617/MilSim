#include "MilGameMode.h"
#include "GameFramework/SpectatorPawn.h"

AMilGameMode::AMilGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
}
