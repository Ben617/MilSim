#include "MilPlayerController.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputActionValue.h"
#include "MilInputSet.h"
#include "MilRtsCameraPawn.h"
#include "MilSimLog.h"

AMilPlayerController::AMilPlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

void AMilPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (IsLocalController())
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways); // fuer Kartenrand-Scrollen
		SetInputMode(InputMode);

		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(GetOrCreateInputSet()->MappingContext, 0);
		}
	}
}

void AMilPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	GetOrCreateInputSet();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogMilSim, Error, TEXT("Kein EnhancedInputComponent - DefaultInputComponentClass in DefaultInput.ini pruefen."));
		return;
	}
	Input->BindAction(InputSet->CameraPan, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraPan);
	Input->BindAction(InputSet->CameraZoom, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraZoom);
	Input->BindAction(InputSet->CameraRotate, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraRotate);
	Input->BindAction(InputSet->CameraTilt, ETriggerEvent::Triggered, this, &AMilPlayerController::OnCameraTilt);
	Input->BindAction(InputSet->CameraDrag, ETriggerEvent::Started, this, &AMilPlayerController::OnCameraDragStarted);
	Input->BindAction(InputSet->CameraDrag, ETriggerEvent::Completed, this, &AMilPlayerController::OnCameraDragCompleted);
	Input->BindAction(InputSet->MouseDelta, ETriggerEvent::Triggered, this, &AMilPlayerController::OnMouseDelta);
	Input->BindAction(InputSet->CameraReset, ETriggerEvent::Started, this, &AMilPlayerController::OnCameraReset);
}

UMilInputSet* AMilPlayerController::GetOrCreateInputSet()
{
	if (!InputSet)
	{
		InputSet = UMilInputSet::CreateDefault(this);
	}
	return InputSet;
}

AMilRtsCameraPawn* AMilPlayerController::GetCameraPawn() const
{
	return GetPawn<AMilRtsCameraPawn>();
}

void AMilPlayerController::OnCameraPan(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddPanInput(Value.Get<FVector2D>());
	}
}

void AMilPlayerController::OnCameraZoom(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddZoomInput(Value.Get<float>());
	}
}

void AMilPlayerController::OnCameraRotate(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddRotateInput(Value.Get<float>());
	}
}

void AMilPlayerController::OnCameraTilt(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->AddTiltInput(Value.Get<float>());
	}
}

void AMilPlayerController::OnCameraDragStarted(const FInputActionValue& Value)
{
	bCameraDragging = true;
}

void AMilPlayerController::OnCameraDragCompleted(const FInputActionValue& Value)
{
	bCameraDragging = false;
}

void AMilPlayerController::OnMouseDelta(const FInputActionValue& Value)
{
	if (!bCameraDragging)
	{
		return;
	}
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		const bool bRotate = IsInputKeyDown(EKeys::LeftAlt) || IsInputKeyDown(EKeys::RightAlt);
		CameraPawn->AddDragInput(Value.Get<FVector2D>(), bRotate);
	}
}

void AMilPlayerController::OnCameraReset(const FInputActionValue& Value)
{
	if (AMilRtsCameraPawn* CameraPawn = GetCameraPawn())
	{
		CameraPawn->ResetView();
	}
}
