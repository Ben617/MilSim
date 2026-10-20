#include "MilMenuGameMode.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/SpectatorPawn.h"
#include "MilScenarioSubsystem.h"
#include "SMilMainMenu.h"

AMilMenuGameMode::AMilMenuGameMode()
{
	DefaultPawnClass = ASpectatorPawn::StaticClass();
	PlayerControllerClass = AMilMenuPlayerController::StaticClass();
	HUDClass = nullptr;
}

AMilMenuPlayerController::AMilMenuPlayerController()
{
	bShowMouseCursor = true;
}

void AMilMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Viewport)
	{
		return;
	}
	TSharedRef<SMilMainMenu> Menu = SNew(SMilMainMenu).GameInstance(Cast<UMilGameInstance>(GetGameInstance())).PlayerController(this);
	MenuRoot = Menu;
	Viewport->AddViewportWidgetContent(Menu, 20);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Menu);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

void AMilMenuPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MenuRoot.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
		{
			Viewport->RemoveViewportWidgetContent(MenuRoot.ToSharedRef());
		}
		MenuRoot.Reset();
	}
	Super::EndPlay(EndPlayReason);
}
