#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class AMilPlayerController;
class SVerticalBox;

// Einheitenpanel (Kapitel UP, docs/CONCEPT_UNITPANEL.md): links am Bildschirmrand, sobald etwas ausgewaehlt ist.
// Zeigt Staerke und Verluste, Zustand (Moral, Unterdrueckung, Haltung, Deckung), Munition und Versorgung sowie
// den laufenden Auftrag; bei mehreren Verbaenden eine Zeile je Verband mit dem schlechtesten Wert.
//
// Keine Spiellogik: Die Werte kommen fertig aus AMilPlayerController::GetSelectionStats() (einmal je Sekunde
// gerechnet). Das Widget liest nur und baut sich neu, wenn sich etwas geaendert hat.
class SMilUnitPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilUnitPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

private:
	TWeakObjectPtr<AMilPlayerController> PlayerController;
	TSharedPtr<SVerticalBox> Content;
	// Erkennungszeichen des zuletzt gezeichneten Standes: nur bei Aenderung neu aufbauen
	uint32 LastSignature = 0;

	void Rebuild();
};
