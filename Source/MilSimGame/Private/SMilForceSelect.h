#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "MilForceSelectModel.h"

class SVerticalBox;
class SWrapBox;
struct FMilScenarioSetup;

// Kapitel EA (EA-M3, docs/CONCEPT_FORCESELECT.md §3): Einheitenauswahl einer Seite. Oben Staat (Auswahlmenue) und
// Punkte, links Knopfflaechen Teilstreitkraft -> Truppengattung -> Groesse und die Einheiten, rechts vier Fenster
// Land, See, Luft, Weltraum mit den gewaehlten Kraeften, darunter die Bau-Punkte fuer Befestigungen (EA-M3a).
// Blau und Rot sind zwei Bildschirme nacheinander. Logik in FMilForceSelectModel; das Widget zeigt nur an.
class SMilForceSelect : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilForceSelect) {}
		SLATE_ARGUMENT(FMilScenarioSetup*, Setup)
		SLATE_ARGUMENT(int32, Side)
		SLATE_EVENT(FSimpleDelegate, OnBack)
		SLATE_EVENT(FSimpleDelegate, OnNext)
		SLATE_EVENT(FSimpleDelegate, OnBuilder)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	// Eintraege neu lesen (Baukasten, geladene Aufstellung) und alles neu zeichnen
	void Refresh();
	const FMilForceSelectModel& GetModel() const { return Model; }

private:
	FMilScenarioSetup* Setup = nullptr;
	int32 Side = 0;
	FSimpleDelegate OnBack, OnNext, OnBuilder;
	FMilForceSelectModel Model;
	int32 Marked = INDEX_NONE;	// markierter Eintrag (Beschreibung)

	TArray<TPair<FGameplayTag, FString>> Nations;
	TArray<TSharedPtr<int32>> NationOptions;
	TSharedPtr<SWrapBox> ServiceBox, EchelonBox;
	TSharedPtr<SVerticalBox> BranchArea;	// ND-M1: Gattungen unter ihren Rollen
	TSharedPtr<SVerticalBox> EntryBox;
	TSharedPtr<SVerticalBox> WindowBoxes[4];

	void RefreshLeft();
	void RefreshRight();
	TSharedRef<SWidget> ChoiceButton(const FString& Text, bool bActive, bool bEnabled, const FString& Tooltip, TFunction<void()> OnClick) const;
	TSharedRef<SWidget> SmallButton(const FString& Text, TFunction<void()> OnClick, float Width = 24.f) const;
	FString NationName(const FGameplayTag& Nation) const;
};
