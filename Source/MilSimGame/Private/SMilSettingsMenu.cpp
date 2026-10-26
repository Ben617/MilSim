#include "SMilSettingsMenu.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor SettingsTitleColor(1.f, 0.85f, 0.4f);
	const FLinearColor SettingsTextColor(0.85f, 0.85f, 0.85f);
	const FLinearColor SettingsDimColor(0.55f, 0.55f, 0.55f);
	const FLinearColor SettingsWarnColor(0.9f, 0.7f, 0.4f);

	TSharedRef<SWidget> Group(const FString& Title)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).ColorAndOpacity(SettingsTextColor)
			.Text(FText::FromString(Title));
	}

	// Zeile mit abgeschaltetem Bedienelement: sichtbar, was kommt - und dass es noch nicht wirkt
	TSharedRef<SWidget> Row(const FString& Label, TSharedRef<SWidget> Control)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).ColorAndOpacity(SettingsDimColor).Text(FText::FromString(Label))
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MinDesiredWidth(200.f).IsEnabled(false)[Control]
			];
	}

	TSharedRef<SWidget> SliderRow(const FString& Label, float Value)
	{
		return Row(Label, SNew(SSlider).Value(Value));
	}

	TSharedRef<SWidget> CheckRow(const FString& Label, bool bChecked)
	{
		return Row(Label, SNew(SCheckBox).IsChecked(bChecked ? ECheckBoxState::Checked : ECheckBoxState::Unchecked));
	}

	TSharedRef<SWidget> ValueRow(const FString& Label, const FString& Value)
	{
		return Row(Label, SNew(SButton)[SNew(STextBlock).Text(FText::FromString(Value))]);
	}
}

void SMilSettingsMenu::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).ColorAndOpacity(SettingsTitleColor)
			.Text(FText::FromString(TEXT("Einstellungen")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.25f, 0.18f, 0.06f, 0.9f))
			.Padding(FMargin(10.f, 7.f))
			[
				SNew(STextBlock).ColorAndOpacity(SettingsWarnColor).AutoWrapText(true)
				.Text(FText::FromString(TEXT("PLATZHALTER: Dieser Bildschirm zeigt, welche Einstellungen vorgesehen sind. ")
					TEXT("Keines der Bedienelemente wirkt bisher - sie sind deshalb ausgegraut.")))
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[Group(TEXT("Bild"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Aufloesung"), TEXT("1920 x 1080"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Anzeigemodus"), TEXT("Vollbild"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Grafikqualitaet"), TEXT("Hoch"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Sichtweite"), TEXT("Hoch"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[CheckRow(TEXT("Bildwiederholung begrenzen"), true)]

				+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 6)[Group(TEXT("Ton"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[SliderRow(TEXT("Gesamtlautstaerke"), 0.8f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[SliderRow(TEXT("Gefechtsgeraeusche"), 0.7f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[SliderRow(TEXT("Meldungen"), 0.9f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[SliderRow(TEXT("Musik"), 0.5f)]

				+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 6)[Group(TEXT("Steuerung"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[SliderRow(TEXT("Kamerageschwindigkeit"), 0.6f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[SliderRow(TEXT("Mausempfindlichkeit"), 0.5f)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[CheckRow(TEXT("Kante der Anzeige scrollt die Karte"), true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Tastenbelegung"), TEXT("Anpassen"))]

				+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 6)[Group(TEXT("Spiel"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Sprache"), TEXT("Deutsch"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[CheckRow(TEXT("Taktische Zeichen einblenden"), true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[CheckRow(TEXT("Einheitenpanel einblenden"), true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[CheckRow(TEXT("Meldungen des Gefechtsstands anzeigen"), true)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Schwierigkeit der KI"), TEXT("Normal"))]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
		[
			SNew(SButton)
			.OnClicked_Lambda([this]() { OnBack.ExecuteIfBound(); return FReply::Handled(); })
			[
				SNew(SBox).MinDesiredWidth(160.f).Padding(FMargin(6.f, 3.f))
				[SNew(STextBlock).Text(FText::FromString(TEXT("Zurueck")))]
			]
		]
	];
}
