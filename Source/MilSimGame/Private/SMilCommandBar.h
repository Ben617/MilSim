#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "GameplayTagContainer.h"

class AMilPlayerController;
class SVerticalBox;

// Befehlsleiste (Kapitel Korrekturen, K-M4; PLATZHALTER-Optik): am unteren Rand, nur bei Auswahl sichtbar. Zeigt nur Befehle,
// die die Auswahl ausfuehren kann (Regel im Befehlssystem), Haltung, Einsatzregel (inkl. "Uebernehmen"), Formation, Taktik/Feuer
// und bei scharfer Feueranforderung die erreichbaren Steilfeuerwaffen (K-M6). Keine Spiellogik: Klicks gehen an den PlayerController.
class SMilCommandBar : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilCommandBar) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	// Inhalt nur neu aufbauen, wenn sich etwas Sichtbares aendert (Signatur)
	void Rebuild();
	FString BuildSignature() const;
	void AddCommandRow(const FGameplayTagContainer& Available);
	void AddPostureAndROERow(const FGameplayTagContainer& Available);
	void AddFormationRows();
	void AddTacticRows(const FGameplayTagContainer& Available);
	void AddFireSupportRow();

	TWeakObjectPtr<AMilPlayerController> PlayerController;
	TSharedPtr<SVerticalBox> Content;
	FString Signature;
	double NextCheck = 0.0;
};

// Kleine Leiste oben rechts (K-M4): Spieltempo und Einsatzregel der Spielerseite (oberste eigene Verbaende)
class SMilTopBar : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilTopBar) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<AMilPlayerController> PlayerController;
};
