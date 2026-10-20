#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AMilPlayerController;

// Pausemenue im Spiel (Kapitel F1, F1-M2/M5): Fortsetzen, Neu starten (gleiche Aufstellung), Aufstellung speichern, Zurueck zum Menue,
// Beenden; als Ergebnisbildschirm mit dem Ergebnis der Siegbedingung (UMilScenarioSubsystem)
class SMilPauseMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilPauseMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
		SLATE_ARGUMENT(bool, bResult)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<AMilPlayerController> PlayerController;
	bool bResult = false;
	FString Status;
};
