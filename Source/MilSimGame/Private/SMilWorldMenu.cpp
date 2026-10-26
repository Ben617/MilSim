#include "SMilWorldMenu.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor WorldMenuTitleColor(1.f, 0.85f, 0.4f);
	const FLinearColor WorldMenuTextColor(0.85f, 0.85f, 0.85f);
	const FLinearColor WorldMenuDimColor(0.55f, 0.55f, 0.55f);
	const FLinearColor WorldMenuDoneColor(0.6f, 0.85f, 0.6f);
	const FLinearColor WorldMenuOpenColor(0.9f, 0.7f, 0.5f);

	TSharedRef<SWidget> Line(const FString& Text, FLinearColor Color)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).ColorAndOpacity(Color).AutoWrapText(true);
	}
}

void SMilWorldMenu::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;

	// Abgeschalteter Einstieg: sichtbar vorhanden, aber nicht anklickbar - so ist zu sehen, was kommt.
	auto Disabled = [](const FString& Text, const FString& Hint)
	{
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SButton).IsEnabled(false)
				[
					SNew(SBox).MinDesiredWidth(260.f).Padding(FMargin(6.f, 3.f))[SNew(STextBlock).Text(FText::FromString(Text))]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 1, 0, 6)[Line(Hint, WorldMenuDimColor)];
	};

	TSharedRef<SVerticalBox> Facts = SNew(SVerticalBox);
	for (const TCHAR* Done : {
		TEXT("Dauerhafte Kennungen fuer Soldaten, Fahrzeuge und Verbaende ueber alle Ebenen"),
		TEXT("Ein Zustand in mehreren Aufloesungen statt zweier Datenbestaende (Aggregation, Simulations-LOD)"),
		TEXT("Gliederungen bis zur Brigade; das Bataillon fuehrt sich selbst"),
		TEXT("Speichern und Laden des vollstaendigen Zustands (Kapitel SL)"),
		TEXT("Versorgung, Logistik und Auftraege im Gefecht") })
	{
		Facts->AddSlot().AutoHeight().Padding(0, 1)[Line(FString(TEXT("+  ")) + Done, WorldMenuDoneColor)];
	}

	TSharedRef<SVerticalBox> Missing = SNew(SVerticalBox);
	for (const TCHAR* Open : {
		TEXT("0.5.1  Weltkarte mit Regionen, Grenzen und realer Infrastruktur (Strassen, Bahn, Haefen, Flugplaetze)"),
		TEXT("0.5.2  Staaten und ihre Streitkraefte"),
		TEXT("0.5.3  Internationales Politiksystem"),
		TEXT("0.5.4  Ressourcen und strategische Logistik"),
		TEXT("0.5.5  Belastbare Werte fuer Verbaende und Waffensysteme"),
		TEXT("0.5.6  Fronten, Auftraege und Schlachtausloesung") })
	{
		Missing->AddSlot().AutoHeight().Padding(0, 1)[Line(FString(TEXT("-  ")) + Open, WorldMenuOpenColor)];
	}

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).ColorAndOpacity(WorldMenuTitleColor)
			.Text(FText::FromString(TEXT("Weltkarte")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
		[
			Line(TEXT("Strategisches Spiel auf einer persistenten Welt: ein Staat mit Streitkraeften, Gebieten, ")
				TEXT("Infrastruktur und Versorgung. Fronten entstehen im Krieg; trifft man auf den Gegner, wird das ")
				TEXT("Gefecht taktisch gespielt, der KI ueberlassen oder gerechnet. Siehe docs/VISION_LONGTERM.md."), WorldMenuTextColor)
		]
		+ SVerticalBox::Slot().AutoHeight()[Disabled(TEXT("Freies Spiel"), TEXT("Noch nicht verfuegbar - braucht Weltkarte und Staaten (0.5.1 / 0.5.2)."))]
		+ SVerticalBox::Slot().AutoHeight()[Disabled(TEXT("Kampagne"), TEXT("Noch nicht verfuegbar - kommt mit Version 0.6.x auf der strategischen Sandbox."))]
		+ SVerticalBox::Slot().FillHeight(1.f).Padding(0, 12, 0, 0)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(WorldMenuTextColor)
					.Text(FText::FromString(TEXT("Was dafuer schon steht")))
				]
				+ SVerticalBox::Slot().AutoHeight()[Facts]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 4)
				[
					SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(WorldMenuTextColor)
					.Text(FText::FromString(TEXT("Was noch fehlt")))
				]
				+ SVerticalBox::Slot().AutoHeight()[Missing]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
		[
			SNew(SButton)
			.OnClicked_Lambda([this]() { OnBack.ExecuteIfBound(); return FReply::Handled(); })
			[
				SNew(SBox).MinDesiredWidth(160.f).Padding(FMargin(6.f, 3.f))[SNew(STextBlock).Text(FText::FromString(TEXT("Zurueck")))]
			]
		]
	];
}
