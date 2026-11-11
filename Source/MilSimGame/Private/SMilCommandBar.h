#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "GameplayTagContainer.h"
#include "MilCommandBarLayout.h"

class AMilPlayerController;
class SVerticalBox;
class SWrapBox;

// Befehlsleiste (K-M4; PLATZHALTER-Optik), seit 2026-11-11 in zwei Bereichen (Vorgabe des Benutzers):
//  - Section General: rechts unter dem Einheiten-/Fahrzeugbaum - Bewegen, Haltung, Bereitschaft, Einsatzregel,
//    Gliederung; fuer alle Einheitentypen gleich.
//  - Section Specific: unten in der Mitte - was vom Typ der Auswahl abhaengt: Formationen (Fuss/Fahrzeug),
//    Taktiken, Kampf, Gebaeude, Fahrzeuge, Pioniere mit Bauwerken, Logistik, Waffe der Feueranforderung.
// Welche Befehle es gibt, entscheidet das Befehlssystem; wo sie stehen, die Tabelle in MilCommandBarLayout.h.
// Nur bei Auswahl sichtbar. Keine Spiellogik: Klicks gehen an den PlayerController.
class SMilCommandBar : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilCommandBar) : _Section(EMilBarSection::Specific), _MaxWidth(900.f) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
		SLATE_ARGUMENT(EMilBarSection, Section)
		SLATE_ARGUMENT(float, MaxWidth)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	// Inhalt nur neu aufbauen, wenn sich etwas Sichtbares aendert (Signatur)
	void Rebuild();
	FString BuildSignature() const;
	// Eintraege der Tabelle fuer diesen Bereich, eine Zeile je Gruppe
	void AddTableRows(const FGameplayTagContainer& Available);
	void AddFormationRows();
	void AddTacticRow();
	void AddSecondaryRow(const FGameplayTagContainer& Available);
	void AddBuildRow(const FGameplayTagContainer& Available);
	void AddFireSupportRow();
	bool IsEntryActive(const FMilBarEntry& Entry) const;

	TWeakObjectPtr<AMilPlayerController> PlayerController;
	EMilBarSection Section = EMilBarSection::Specific;
	TSharedPtr<SVerticalBox> Content;
	FString Signature;
	double NextCheck = 0.0;
	// Haltungen und Einsatzregeln der Auswahl (fuer die Hervorhebung), beim Neuaufbau gesammelt
	TSet<FGameplayTag> SelectionPostures;
	TSet<FGameplayTag> SelectionROEs;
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
