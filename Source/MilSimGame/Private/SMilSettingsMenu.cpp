#include "SMilSettingsMenu.h"
#include "MilGraphicsSubsystem.h"
#include "MilAudioSubsystem.h"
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

	// Zeile mit wirksamem Bedienelement (Abschnitt Bild)
	TSharedRef<SWidget> LiveRow(const FString& Label, TSharedRef<SWidget> Control, const FString& Hint = FString())
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[SNew(STextBlock).ColorAndOpacity(SettingsTextColor).Text(FText::FromString(Label))]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).ColorAndOpacity(SettingsDimColor).Font(FCoreStyle::GetDefaultFontStyle("Regular", 8))
					.Text(FText::FromString(Hint)).Visibility(Hint.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).MinDesiredWidth(260.f)[Control]
			];
	}

	const TCHAR* QualityName(int32 Value)
	{
		switch (FMath::Clamp(Value, 0, 3))
		{
		case 0: return TEXT("Niedrig");
		case 1: return TEXT("Mittel");
		case 2: return TEXT("Hoch");
		default: return TEXT("Sehr hoch");
		}
	}
}

TSharedRef<SWidget> SMilSettingsMenu::BuildGraphicsSection()
{
	const TWeakObjectPtr<UMilGraphicsSubsystem> Weak = Graphics;
	// Aendern: aktuellen Satz holen, einen Wert setzen, anwenden und speichern (alles im Subsystem)
	auto Change = [Weak](TFunctionRef<void(FMilGraphicsLevel&)> Edit)
	{
		if (UMilGraphicsSubsystem* G = Weak.Get())
		{
			FMilGraphicsLevel Level = G->GetCurrent();
			Edit(Level);
			G->SetCurrent(Level);
		}
	};
	// Knopf, der eine Gruppe der Engine durch 0..3 schaltet
	auto QualityRow = [Weak, Change](const FString& Label, int32 FMilGraphicsLevel::* Member, const FString& Hint = FString())
	{
		return LiveRow(Label,
			SNew(SButton)
			.OnClicked_Lambda([Change, Member]()
			{
				Change([Member](FMilGraphicsLevel& L) { L.*Member = (L.*Member + 1) % 4; });
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text_Lambda([Weak, Member]()
				{
					return FText::FromString(Weak.IsValid() ? QualityName(Weak->GetCurrent().*Member) : TEXT("-"));
				})
			], Hint);
	};
	auto CheckLive = [Weak, Change](const FString& Label, bool FMilGraphicsLevel::* Member, const FString& Hint = FString())
	{
		return LiveRow(Label,
			SNew(SCheckBox)
			.IsChecked_Lambda([Weak, Member]() { return Weak.IsValid() && Weak->GetCurrent().*Member ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Change, Member](ECheckBoxState State)
			{
				Change([Member, State](FMilGraphicsLevel& L) { L.*Member = State == ECheckBoxState::Checked; });
			}), Hint);
	};
	// Regler mit Wertanzeige; der Wert wird beim Loslassen uebernommen (nicht bei jeder Mausbewegung speichern)
	auto SliderLive = [Weak, Change](const FString& Label, float Min, float Max, TFunction<float(const FMilGraphicsLevel&)> Get,
		TFunction<void(FMilGraphicsLevel&, float)> Set, TFunction<FString(float)> Format, const FString& Hint = FString())
	{
		const TSharedRef<float> Pending = MakeShared<float>(-1.f);
		return LiveRow(Label,
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SSlider).MinValue(Min).MaxValue(Max)
				.Value_Lambda([Weak, Get, Pending, Min]() { return *Pending >= 0.f ? *Pending : Weak.IsValid() ? Get(Weak->GetCurrent()) : Min; })
				.OnValueChanged_Lambda([Pending](float Value) { *Pending = Value; })
				.OnMouseCaptureEnd_Lambda([Change, Set, Pending]()
				{
					if (*Pending >= 0.f)
					{
						const float Value = *Pending;
						Change([Set, Value](FMilGraphicsLevel& L) { Set(L, Value); });
						*Pending = -1.f;
					}
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
			[
				SNew(SBox).MinDesiredWidth(70.f)
				[
					SNew(STextBlock).ColorAndOpacity(SettingsTextColor).Text_Lambda([Weak, Get, Format, Pending, Min]()
					{
						return FText::FromString(Format(*Pending >= 0.f ? *Pending : Weak.IsValid() ? Get(Weak->GetCurrent()) : Min));
					})
				]
			], Hint);
	};

	// Stufen: ein Knopf je Stufe aus den Projekteinstellungen
	const TSharedRef<SHorizontalBox> PresetButtons = SNew(SHorizontalBox);
	if (const UMilGraphicsSubsystem* G = Weak.Get())
	{
		for (int32 Index = 0; Index < G->GetPresets().Num(); ++Index)
		{
			PresetButtons->AddSlot().AutoWidth().Padding(0, 0, 4, 0)
			[
				SNew(SButton)
				.OnClicked_Lambda([Weak, Index]()
				{
					if (UMilGraphicsSubsystem* Live = Weak.Get())
					{
						Live->ApplyPreset(Index);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text(FText::FromString(G->GetPresets()[Index].DisplayName))
					.ColorAndOpacity_Lambda([Weak, Index]()
					{
						return FSlateColor(Weak.IsValid() && Weak->GetPresetIndex() == Index ? SettingsTitleColor : FLinearColor::White);
					})
				]
			];
		}
	}
	static const int32 FrameLimits[] = { 0, 30, 60, 90, 120, 144 };

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			LiveRow(TEXT("Grafikstufe"),
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[PresetButtons]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
				[
					SNew(STextBlock).ColorAndOpacity(SettingsDimColor).Text_Lambda([Weak]()
					{
						const UMilGraphicsSubsystem* Live = Weak.Get();
						const int32 Preset = Live ? Live->GetPresetIndex() : INDEX_NONE;
						return FText::FromString(!Live ? TEXT("nicht verfuegbar") : Preset != INDEX_NONE
							? *FString::Printf(TEXT("Aktuell: %s"), *Live->GetPresets()[Preset].DisplayName) : TEXT("Aktuell: benutzerdefiniert"));
					})
				],
				TEXT("Setzt alle Werte darunter. Aendert nur das Bild, nie das Gefecht."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[QualityRow(TEXT("Schatten"), &FMilGraphicsLevel::ShadowQuality)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[CheckLive(TEXT("Lumen (globale Beleuchtung, Spiegelungen)"), &FMilGraphicsLevel::bLumen)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[QualityRow(TEXT("Texturen"), &FMilGraphicsLevel::TextureQuality)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[QualityRow(TEXT("Effekte"), &FMilGraphicsLevel::EffectsQuality)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[QualityRow(TEXT("Nachbearbeitung und Kantenglaettung"), &FMilGraphicsLevel::PostProcessQuality)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[QualityRow(TEXT("Vegetationsdichte"), &FMilGraphicsLevel::FoliageQuality,
			TEXT("Wirkt erst, wenn es Vegetation gibt."))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[QualityRow(TEXT("Sichtweite der Darstellung"), &FMilGraphicsLevel::ViewDistanceQuality,
			TEXT("Wie weit Gegenstaende gezeichnet werden - nicht, wie weit Einheiten sehen."))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			SliderLive(TEXT("Nahdarstellung der Soldaten bis"), MilSim::GraphicsSettings::MinActorDistance, MilSim::GraphicsSettings::MaxActorDistance,
				[](const FMilGraphicsLevel& L) { return L.ActorDistance; },
				[](FMilGraphicsLevel& L, float V) { L.ActorDistance = FMath::RoundToFloat(V / 500.f) * 500.f; },
				[](float V) { return FString::Printf(TEXT("%.0f m"), FMath::RoundToFloat(V / 500.f) * 5.f); },
				TEXT("Bis zu diesem Abstand zur Kamera einzeln dargestellt, dahinter vereinfacht."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			SliderLive(TEXT("Hoechstzahl einzeln dargestellter Soldaten"), 0.f, static_cast<float>(MilSim::GraphicsSettings::MaxActorsLimit),
				[](const FMilGraphicsLevel& L) { return static_cast<float>(L.MaxActors); },
				[](FMilGraphicsLevel& L, float V) { L.MaxActors = FMath::RoundToInt(V / 16.f) * 16; },
				[](float V) { return FString::Printf(TEXT("%d"), FMath::RoundToInt(V / 16.f) * 16); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			SliderLive(TEXT("Soldaten sichtbar bis"), MilSim::GraphicsSettings::MinHiddenDistance, MilSim::GraphicsSettings::MaxHiddenDistance,
				[](const FMilGraphicsLevel& L) { return L.HiddenDistance; },
				[](FMilGraphicsLevel& L, float V) { L.HiddenDistance = FMath::RoundToFloat(V / 10000.f) * 10000.f; },
				[](float V) { return FString::Printf(TEXT("%.0f m"), FMath::RoundToFloat(V / 10000.f) * 100.f); },
				TEXT("Nur das Zeichnen. Aufklaerung und Gefecht rechnen unabhaengig davon."))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			LiveRow(TEXT("Bilder je Sekunde begrenzen"),
				SNew(SButton)
				.OnClicked_Lambda([Change]()
				{
					Change([](FMilGraphicsLevel& L)
					{
						int32 Next = 0;
						for (int32 k = 0; k < UE_ARRAY_COUNT(FrameLimits); ++k)
						{
							if (FrameLimits[k] == L.FrameLimit)
							{
								Next = (k + 1) % UE_ARRAY_COUNT(FrameLimits);
							}
						}
						L.FrameLimit = FrameLimits[Next];
					});
					return FReply::Handled();
				})
				[
					SNew(STextBlock).Text_Lambda([Weak]()
					{
						const int32 Limit = Weak.IsValid() ? Weak->GetCurrent().FrameLimit : 0;
						return FText::FromString(Limit > 0 ? FString::Printf(TEXT("%d"), Limit) : FString(TEXT("Unbegrenzt")));
					})
				])
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[CheckLive(TEXT("Vertikale Synchronisation"), &FMilGraphicsLevel::bVSync)];
}

TSharedRef<SWidget> SMilSettingsMenu::BuildAudioSection()
{
	const TWeakObjectPtr<UMilAudioSubsystem> Weak = Audio;
	// Regler 0..100 %; uebernommen beim Loslassen (wie im Abschnitt Bild)
	auto Slider = [Weak](const FString& Label, float FMilAudioLevels::* Member, const FString& Hint = FString())
	{
		const TSharedRef<float> Pending = MakeShared<float>(-1.f);
		auto Current = [Weak, Member, Pending]() { return *Pending >= 0.f ? *Pending : Weak.IsValid() ? Weak->GetLevels().*Member : 0.f; };
		return LiveRow(Label,
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(SSlider).MinValue(0.f).MaxValue(1.f)
				.Value_Lambda(Current)
				.OnValueChanged_Lambda([Pending](float Value) { *Pending = Value; })
				.OnMouseCaptureEnd_Lambda([Weak, Member, Pending]()
				{
					if (*Pending >= 0.f)
					{
						if (UMilAudioSubsystem* A = Weak.Get())
						{
							FMilAudioLevels Levels = A->GetLevels();
							Levels.*Member = *Pending;
							A->SetLevels(Levels);
						}
						*Pending = -1.f;
					}
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 0, 0)
			[
				SNew(SBox).MinDesiredWidth(70.f)
				[
					SNew(STextBlock).ColorAndOpacity(SettingsTextColor)
					.Text_Lambda([Current]() { return FText::FromString(FString::Printf(TEXT("%d %%"), FMath::RoundToInt(Current() * 100.f))); })
				]
			], Hint);
	};
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Slider(TEXT("Gesamtlautstaerke"), &FMilAudioLevels::Master)]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Slider(TEXT("Gefechtsgeraeusche"), &FMilAudioLevels::Combat, TEXT("Schuesse, Einschlaege, Explosionen, Gefechtslaerm"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Slider(TEXT("Fahrzeuge"), &FMilAudioLevels::Vehicles, TEXT("Motoren und Luftfahrzeuge"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[Slider(TEXT("Oberflaeche"), &FMilAudioLevels::UI, TEXT("Klick bei Befehl, Auswahl, Warnung, Lagekarte"))]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)
		[
			LiveRow(TEXT("Oberflaechengeraeusche"),
				SNew(SCheckBox)
				.IsChecked_Lambda([Weak]() { return Weak.IsValid() && Weak->GetLevels().bUISounds ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
				.OnCheckStateChanged_Lambda([Weak](ECheckBoxState State)
				{
					if (UMilAudioSubsystem* A = Weak.Get())
					{
						FMilAudioLevels Levels = A->GetLevels();
						Levels.bUISounds = State == ECheckBoxState::Checked;
						A->SetLevels(Levels);
					}
				}), TEXT("aus: nur die Oberflaeche verstummt, der Gefechtston bleibt"))
		];
}

void SMilSettingsMenu::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	Graphics = InArgs._Graphics;
	Audio = InArgs._Audio;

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
				.Text(FText::FromString(TEXT("Die Abschnitte Bild und Ton wirken sofort und werden gespeichert. ")
					TEXT("PLATZHALTER: Aufloesung und Anzeigemodus sowie Steuerung und Spiel wirken noch nicht - sie sind deshalb ausgegraut.")))
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)[Group(TEXT("Bild"))]
				+ SVerticalBox::Slot().AutoHeight()[BuildGraphicsSection()]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 2)[ValueRow(TEXT("Aufloesung"), TEXT("1920 x 1080"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2)[ValueRow(TEXT("Anzeigemodus"), TEXT("Vollbild"))]

				+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 6)[Group(TEXT("Ton"))]
				+ SVerticalBox::Slot().AutoHeight()[BuildAudioSection()]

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
