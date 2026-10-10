#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MilPlayerController.generated.h"

class AMilRtsCameraPawn;
class UMilInputSet;
struct FInputActionValue;

// Lokale Eingabe -> Kamera. Spaeter (M4+) auch Auswahl und Befehlsanforderungen;
// der Weltzustand wird hier nie direkt veraendert.
UCLASS()
class MILSIMGAME_API AMilPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMilPlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	UMilInputSet* GetOrCreateInputSet();
	AMilRtsCameraPawn* GetCameraPawn() const;

	void OnCameraPan(const FInputActionValue& Value);
	void OnCameraZoom(const FInputActionValue& Value);
	void OnCameraRotate(const FInputActionValue& Value);
	void OnCameraTilt(const FInputActionValue& Value);
	void OnCameraDragStarted(const FInputActionValue& Value);
	void OnCameraDragCompleted(const FInputActionValue& Value);
	void OnMouseDelta(const FInputActionValue& Value);
	void OnCameraReset(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<UMilInputSet> InputSet;

	bool bCameraDragging = false;
};
