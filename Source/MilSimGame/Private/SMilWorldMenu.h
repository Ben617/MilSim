#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

// Weltkarten-Bildschirm (Kapitel M2, M2-M3): **Geruest**. Die Weltkarte selbst ist Version 0.5.x der
// Langfristvision (docs/VISION_LONGTERM.md) und noch nicht gebaut; dieser Bildschirm haelt ihren Platz im Menue
// und sagt ehrlich, was schon traegt und was fehlt. Die beiden Einstiege sind sichtbar abgeschaltet -
// PLATZHALTER, kein verstecktes Nichts.
class SMilWorldMenu : public SCompoundWidget
{
public:
	DECLARE_DELEGATE(FOnBack)

	SLATE_BEGIN_ARGS(SMilWorldMenu) {}
		SLATE_EVENT(FOnBack, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FOnBack OnBack;
};
