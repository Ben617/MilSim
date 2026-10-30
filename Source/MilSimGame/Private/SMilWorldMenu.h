#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

// Einstieg in den eigenstaendigen Weltkartenmodus (WK-M1 bis WK-M3). Die eigentliche Karte lebt im
// Modul MilSimWorldMap und kennt keine Gefechtssubsysteme.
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
