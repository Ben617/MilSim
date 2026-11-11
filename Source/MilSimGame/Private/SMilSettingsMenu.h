#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class UMilGraphicsSubsystem;

// Einstellungen (Kapitel M2, M2-M5; Bild seit GR-M11).
//
// Der Abschnitt **Bild** wirkt: Grafikstufe (Niedrig/Mittel/Hoch aus den Projekteinstellungen) und
// Einzelschalter, sofort angewendet und beim Spieler gespeichert - alles ueber UMilGraphicsSubsystem, im Widget
// steht keine Logik. Die Abschnitte Ton, Steuerung und Spiel sind weiterhin **PLATZHALTER** (Entscheidung des
// Benutzers vom 2026-10-26) und deshalb ausgegraut; der Hinweis darauf steht im Bildschirm selbst.
class SMilSettingsMenu : public SCompoundWidget
{
public:
	DECLARE_DELEGATE(FOnBack)

	SLATE_BEGIN_ARGS(SMilSettingsMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<UMilGraphicsSubsystem>, Graphics)
		SLATE_EVENT(FOnBack, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedRef<SWidget> BuildGraphicsSection();

	TWeakObjectPtr<UMilGraphicsSubsystem> Graphics;
	FOnBack OnBack;
};
