#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

// Einstellungen (Kapitel M2, M2-M5): **PLATZHALTER**. Der Bildschirm zeigt die vorgesehenen Bereiche - Bild,
// Ton, Steuerung, Spiel -, aber **keines der Bedienelemente wirkt**. Entscheidung des Benutzers vom
// 2026-10-26: "Einstellungsbildschirm, ja, aber erstmal ohne Funktion."
//
// Der Hinweis darauf steht im Bildschirm selbst, nicht nur in der Doku: Wer die Regler sieht, soll nicht
// glauben, sie taeten etwas.
class SMilSettingsMenu : public SCompoundWidget
{
public:
	DECLARE_DELEGATE(FOnBack)

	SLATE_BEGIN_ARGS(SMilSettingsMenu) {}
		SLATE_EVENT(FOnBack, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FOnBack OnBack;
};
