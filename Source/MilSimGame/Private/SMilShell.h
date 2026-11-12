#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class APlayerController;
class SVerticalBox;
class SWidgetSwitcher;
class UMilGameInstance;

// Startmenue (Kapitel M2, docs/CONCEPT_MENU2.md): das Dach ueber den Spielarten. Darunter liegen das Gefechtsmenue
// (SMilMainMenu, bisher das Hauptmenue) und der Weltkarten-Bildschirm (SMilWorldMenu, Geruest); dazu die
// Spielstaende aus Kapitel SL, die zu keiner der beiden Spielarten allein gehoeren.
//
// Keine Spiellogik im Widget: Alles laeuft ueber UMilGameInstance und UMilSaveSubsystem.
class SMilShell : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilShell) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UMilGameInstance>, GameInstance)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }

	// Reihenfolge wie die Seiten des Switchers
	enum class EPage : int32 { Start = 0, Battle, World, Saves, Settings, Credits };
	void Show(EPage Page);

private:
	TWeakObjectPtr<UMilGameInstance> GameInstance;
	TWeakObjectPtr<APlayerController> PlayerController;
	TSharedPtr<SWidgetSwitcher> Switcher;
	TSharedPtr<SVerticalBox> SaveBox;
	FString Status;

	TSharedRef<SWidget> BuildStart();
	TSharedRef<SWidget> BuildSaves();
	void RefreshSaves();
	// Lizenzen und Quellen (GR-M12): das Register Content/MilSim/Credits/CREDITS.md
	TSharedRef<SWidget> BuildCredits();
};
