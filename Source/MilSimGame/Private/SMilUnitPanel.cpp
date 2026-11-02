#include "SMilUnitPanel.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "MilGameplayTags.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilSelectionStats.h"

namespace
{
	const FLinearColor PanelTitleColor(1.f, 0.85f, 0.4f);
	const FLinearColor PanelTextColor(0.85f, 0.85f, 0.85f);
	const FLinearColor PanelDimColor(0.55f, 0.55f, 0.55f);
	const FLinearColor PanelBarBack(0.15f, 0.15f, 0.17f, 1.f);
	const FLinearColor PanelBarOk(0.45f, 0.65f, 0.45f);
	const FLinearColor PanelBarWarn(0.85f, 0.7f, 0.3f);
	const FLinearColor PanelBarBad(0.8f, 0.35f, 0.3f);

	// Farbe nur als Warnung: neutral, ab Warn gelb, ab Bad rot. Bei bInverted ist ein hoher Wert schlecht
	// (Unterdrueckung, Erschoepfung).
	FLinearColor BarColor(float Value, float Warn, float Bad, bool bInverted = false)
	{
		const float V = bInverted ? 1.f - Value : Value;
		return V <= Bad ? PanelBarBad : V <= Warn ? PanelBarWarn : PanelBarOk;
	}

	TSharedRef<SWidget> Text(const FString& In, FLinearColor Color = PanelTextColor, bool bBold = false, int32 Size = 10)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(In))
			.ColorAndOpacity(Color)
			.Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size))
			.AutoWrapText(true);
	}

	// Balken mit Zahl: ein Balken allein ist nicht ablesbar, eine Zahl allein nicht auf einen Blick erfassbar
	TSharedRef<SWidget> Bar(const FString& Label, float Fraction, const FString& Value, FLinearColor Color)
	{
		const float Clamped = FMath::Clamp(Fraction, 0.f, 1.f);
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f)[Text(Label, PanelDimColor)]
				+ SHorizontalBox::Slot().AutoWidth()[Text(Value, PanelTextColor)]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 1, 0, 5)
			[
				SNew(SBox).HeightOverride(7.f)
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
					.BorderBackgroundColor(PanelBarBack)
					.Padding(FMargin(1.f))
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(FMath::Max(Clamped, 0.001f))
						[
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
							.BorderBackgroundColor(Color)
							[SNew(SBox).HeightOverride(5.f)]
						]
						+ SHorizontalBox::Slot().FillWidth(FMath::Max(1.f - Clamped, 0.001f))[SNew(SSpacer)]
					]
				]
			];
	}

	TSharedRef<SWidget> Separator()
	{
		return SNew(SBox).HeightOverride(1.f).Padding(FMargin(0.f, 6.f))
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.12f))
				[SNew(SBox).HeightOverride(1.f)]
			];
	}

	FString ShortTag(const FGameplayTag& Tag)
	{
		if (!Tag.IsValid())
		{
			return FString();
		}
		FString Name = Tag.ToString();
		FString Last;
		return Name.Split(TEXT("."), nullptr, &Last, ESearchCase::IgnoreCase, ESearchDir::FromEnd) ? Last : Name;
	}

	FString PostureName(const FGameplayTag& Tag)
	{
		return Tag == MilSimTags::Posture_Prone ? TEXT("liegend")
			: Tag == MilSimTags::Posture_Kneeling ? TEXT("kniend")
			: Tag == MilSimTags::Posture_Standing ? TEXT("stehend") : FString();
	}

	// Erkennungszeichen des Standes: nur bei Aenderung neu zeichnen (das Panel haengt am Sekundentakt dahinter)
	uint32 Signature(const FMilSelectionStats& S)
	{
		uint32 H = GetTypeHash(S.bValid) ^ GetTypeHash(S.Name);
		H = HashCombine(H, GetTypeHash(S.Active));
		H = HashCombine(H, GetTypeHash(S.Target));
		H = HashCombine(H, GetTypeHash(S.Losses()));
		H = HashCombine(H, GetTypeHash(FMath::RoundToInt(S.Morale * 50.f)));
		H = HashCombine(H, GetTypeHash(FMath::RoundToInt(S.Suppression * 50.f)));
		H = HashCombine(H, GetTypeHash(FMath::RoundToInt(S.AmmoFraction * 50.f)));
		H = HashCombine(H, GetTypeHash(FMath::RoundToInt(S.FuelFraction * 50.f)));
		H = HashCombine(H, GetTypeHash(S.InCover));
		H = HashCombine(H, GetTypeHash(S.Grenades));
		H = HashCombine(H, GetTypeHash(S.OrderText));
		H = HashCombine(H, GetTypeHash(S.TacticText));
		H = HashCombine(H, GetTypeHash(S.ROEText));
		H = HashCombine(H, GetTypeHash(S.Orgs.Num()));
		return H;
	}
}

void SMilUnitPanel::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
	ChildSlot
	[
		SNew(SBox).WidthOverride(300.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.04f, 0.05f, 0.06f, 0.88f))
			.Padding(FMargin(12.f, 10.f))
			.Visibility_Lambda([this]()
			{
				const AMilPlayerController* PC = PlayerController.Get();
				return PC && PC->GetSelectionStats().bValid ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
			})
			[
				SAssignNew(Content, SVerticalBox)
			]
		]
	];
	Rebuild();
}

void SMilUnitPanel::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	const AMilPlayerController* PC = PlayerController.Get();
	if (!PC)
	{
		return;
	}
	const uint32 Now = Signature(PC->GetSelectionStats());
	if (Now != LastSignature)
	{
		LastSignature = Now;
		Rebuild();
	}
}

void SMilUnitPanel::Rebuild()
{
	if (!Content.IsValid())
	{
		return;
	}
	Content->ClearChildren();
	const AMilPlayerController* PC = PlayerController.Get();
	if (!PC)
	{
		return;
	}
	const FMilSelectionStats& S = PC->GetSelectionStats();
	if (!S.bValid)
	{
		return;
	}

	// --- Kopf ---
	Content->AddSlot().AutoHeight()[Text(S.Name, PanelTitleColor, true, 14)];
	TArray<FString> Parts;
	if (const FString Echelon = ShortTag(S.Echelon); !Echelon.IsEmpty()) { Parts.Add(Echelon); }
	if (const FString Branch = ShortTag(S.Branch); !Branch.IsEmpty()) { Parts.Add(Branch); }
	if (const FString Faction = ShortTag(S.Faction); !Faction.IsEmpty()) { Parts.Add(Faction); }
	if (!S.ExperienceLevel.IsEmpty()) { Parts.Add(S.ExperienceLevel); }
	if (!Parts.IsEmpty())
	{
		Content->AddSlot().AutoHeight().Padding(0, 1, 0, 0)[Text(FString::Join(Parts, TEXT(" · ")), PanelDimColor)];
	}
	Content->AddSlot().AutoHeight()[Separator()];

	// --- Staerke und Verluste ---
	Content->AddSlot().AutoHeight()
	[
		Bar(TEXT("Staerke"), S.StrengthFraction(), FString::Printf(TEXT("%d / %d"), S.Active, S.Target),
			BarColor(S.StrengthFraction(), 0.7f, 0.5f))
	];
	TArray<FString> Losses;
	if (S.Wounded > 0) { Losses.Add(FString::Printf(TEXT("%d verwundet"), S.Wounded)); }
	if (S.Incapacitated > 0) { Losses.Add(FString::Printf(TEXT("%d ausgefallen"), S.Incapacitated)); }
	if (S.Dead > 0) { Losses.Add(FString::Printf(TEXT("%d gefallen"), S.Dead)); }
	if (S.Captured > 0) { Losses.Add(FString::Printf(TEXT("%d gefangen"), S.Captured)); }
	if (!Losses.IsEmpty())
	{
		Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Text(FString::Join(Losses, TEXT(" · ")), PanelDimColor)];
	}
	if (S.Vehicles > 0)
	{
		Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			Text(FString::Printf(TEXT("Fahrzeuge  %d / %d einsatzbereit"), S.VehiclesReady, S.Vehicles), PanelTextColor)
		];
	}
	Content->AddSlot().AutoHeight()[Separator()];

	// --- Zustand ---
	Content->AddSlot().AutoHeight()
	[
		Bar(TEXT("Moral"), S.Morale, FString::Printf(TEXT("%.0f %%"), S.Morale * 100.f), BarColor(S.Morale, 0.6f, 0.35f))
	];
	Content->AddSlot().AutoHeight()
	[
		Bar(TEXT("Unterdrueckung"), S.Suppression, FString::Printf(TEXT("%.0f %%"), S.Suppression * 100.f),
			BarColor(S.Suppression, 0.4f, 0.65f, true))
	];
	// Erschoepfung erst, wenn es sie gibt (UT-M4) - eine Null, die nichts bedeutet, waere irrefuehrend
	if (S.bHasFatigue)
	{
		Content->AddSlot().AutoHeight()
		[
			Bar(TEXT("Erschoepfung"), S.Fatigue, FString::Printf(TEXT("%.0f %%"), S.Fatigue * 100.f),
				BarColor(S.Fatigue, 0.4f, 0.7f, true))
		];
	}
	TArray<FString> Condition;
	if (const FString Posture = PostureName(S.Posture); !Posture.IsEmpty()) { Condition.Add(Posture); }
	if (S.InCover > 0) { Condition.Add(FString::Printf(TEXT("%d in Deckung"), S.InCover)); }
	if (S.Broken > 0) { Condition.Add(FString::Printf(TEXT("%d gebrochen"), S.Broken)); }
	if (!Condition.IsEmpty())
	{
		Content->AddSlot().AutoHeight()
		[
			Text(FString::Join(Condition, TEXT(" · ")), S.Broken > 0 ? PanelBarBad : PanelDimColor)
		];
	}
	Content->AddSlot().AutoHeight()[Separator()];

	// --- Munition und Versorgung ---
	Content->AddSlot().AutoHeight()
	[
		Bar(TEXT("Munition"), S.AmmoFraction, FString::Printf(TEXT("%.0f %%"), S.AmmoFraction * 100.f),
			BarColor(S.AmmoFraction, 0.5f, 0.25f))
	];
	TArray<FString> Extra;
	if (S.FullMagazines > 0) { Extra.Add(FString::Printf(TEXT("%d volle Magazine"), S.FullMagazines)); }
	if (S.Grenades > 0) { Extra.Add(FString::Printf(TEXT("%d Handgranaten"), S.Grenades)); }
	if (S.SecondaryAmmo > 0)
	{
		Extra.Add(FString::Printf(TEXT("%d %s"), S.SecondaryAmmo, S.SecondaryName.IsEmpty() ? TEXT("Zusatzwaffe") : *S.SecondaryName));
	}
	if (!Extra.IsEmpty())
	{
		Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Text(FString::Join(Extra, TEXT(" · ")), PanelDimColor)];
	}
	if (S.bHasFuel)
	{
		Content->AddSlot().AutoHeight()
		[
			Bar(TEXT("Treibstoff"), S.FuelFraction, FString::Printf(TEXT("%.0f %%"), S.FuelFraction * 100.f),
				BarColor(S.FuelFraction, 0.4f, 0.2f))
		];
	}
	if (S.bSupplyLow)
	{
		Content->AddSlot().AutoHeight()[Text(TEXT("Versorgung knapp"), PanelBarWarn)];
	}

	// --- Auftrag und taktisches Profil ---
	{
		Content->AddSlot().AutoHeight()[Separator()];
		// Profil (UT-M1): anklickbar - der Klick schaltet auf die naechste Vorlage
		{
			TWeakObjectPtr<AMilPlayerController> PCWeak = PlayerController;
			Content->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.08f))
				.ToolTipText(FText::FromString(TEXT("Klick: naechste Profilvorlage fuer die gewaehlten Verbaende")))
				.OnClicked_Lambda([PCWeak]()
				{
					if (AMilPlayerController* Controller = PCWeak.Get())
					{
						Controller->CycleTacticalProfile();
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("Profil     "), PanelDimColor)]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						Text(S.bMixedProfile ? TEXT("gemischt") : *S.ProfileName, PanelTextColor)
					]
				]
			];
		}
		// Angriffsart fuer den naechsten Befehl (UT-M3): anklickbar, schaltet weiter
		{
			TWeakObjectPtr<AMilPlayerController> PCWeak = PlayerController;
			const FString Variant = AMilPlayerController::DescribeAttackVariant(PC->GetAttackVariant());
			Content->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.08f))
				.ToolTipText(FText::FromString(TEXT("Klick: naechste Angriffsart fuer den naechsten Befehl")))
				.OnClicked_Lambda([PCWeak]()
				{
					if (AMilPlayerController* Controller = PCWeak.Get())
					{
						Controller->CycleAttackVariant();
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("Angriffsart"), PanelDimColor)]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(8, 0, 0, 0)
					[
						Text(Variant, PanelTextColor)
					]
				]
			];
		}
		// Verteidigungsart fuer den naechsten Befehl (UT-M8): anklickbar, schaltet weiter
		{
			TWeakObjectPtr<AMilPlayerController> PCWeak = PlayerController;
			const FString Defence = MilSim::Defence::VariantName(PC->GetDefenceVariant());
			Content->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.08f))
				.ToolTipText(FText::FromString(TEXT("Klick: naechste Verteidigungsart (Verteidigen, Halten, Verzoegern, Sichern, Stellung ausbauen)")))
				.OnClicked_Lambda([PCWeak]()
				{
					if (AMilPlayerController* Controller = PCWeak.Get())
					{
						Controller->CycleDefenceVariant();
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("Verteidigung"), PanelDimColor)]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(8, 0, 0, 0)
					[
						Text(Defence, PanelTextColor)
					]
				]
			];
		}
		// Art des Ausweichens fuer den naechsten Rueckzug (UT-M9): anklickbar, schaltet weiter
		{
			TWeakObjectPtr<AMilPlayerController> PCWeak = PlayerController;
			const FString Withdraw = MilSim::Withdraw::VariantName(PC->GetWithdrawVariant());
			Content->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.08f))
				.ToolTipText(FText::FromString(TEXT("Klick: naechste Art des Ausweichens (verdeckt, schnell, gedeckt, unter Druck, durchsickern)")))
				.OnClicked_Lambda([PCWeak]()
				{
					if (AMilPlayerController* Controller = PCWeak.Get())
					{
						Controller->CycleWithdrawVariant();
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("Ausweichen  "), PanelDimColor)]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						Text(Withdraw, PanelTextColor)
					]
				]
			];
		}
		// Marschart fuer den naechsten Marschbefehl (UT-M10): anklickbar, schaltet weiter
		{
			TWeakObjectPtr<AMilPlayerController> PCWeak = PlayerController;
			const FString March = MilSim::March::MarchName(PC->GetMarchType());
			Content->AddSlot().AutoHeight().Padding(0, 0, 0, 3)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.08f))
				.ToolTipText(FText::FromString(TEXT("Klick: naechste Marschart (Strasse, Gelaende, verdeckt, Eilmarsch, Gefechtsmarsch)")))
				.OnClicked_Lambda([PCWeak]()
				{
					if (AMilPlayerController* Controller = PCWeak.Get())
					{
						Controller->CycleMarchType();
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("Marschart   "), PanelDimColor)]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						Text(March, PanelTextColor)
					]
				]
			];
		}
		// Formation einstellen (UT-M7): schmaler/breiter, dichter/weiter, Schwerpunkt, zuruecksetzen
		{
			TWeakObjectPtr<AMilPlayerController> PCWeak = PlayerController;
			auto Small = [PCWeak](const FString& Label, const FString& Tip, TFunction<void(AMilPlayerController&)> Action)
			{
				return SNew(SButton)
					.ButtonColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.08f))
					.ToolTipText(FText::FromString(Tip))
					.OnClicked_Lambda([PCWeak, Action]()
					{
						if (AMilPlayerController* Controller = PCWeak.Get())
						{
							Action(*Controller);
						}
						return FReply::Handled();
					})
					[
						SNew(SBox).MinDesiredWidth(26.f).Padding(FMargin(2.f, 1.f))
						[
							SNew(STextBlock).Text(FText::FromString(Label)).Justification(ETextJustify::Center)
						]
					];
			};
			Content->AddSlot().AutoHeight().Padding(0, 0, 0, 2)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Text(TEXT("Formation"), PanelDimColor)]
				+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 2, 0)
				[Small(TEXT("<>"), TEXT("Breiter aufstellen"), [](AMilPlayerController& C) { C.AdjustFormationWidth(1.25f); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
				[Small(TEXT("><"), TEXT("Schmaler aufstellen"), [](AMilPlayerController& C) { C.AdjustFormationWidth(0.8f); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 2, 0)
				[Small(TEXT("+"), TEXT("Groessere Abstaende"), [](AMilPlayerController& C) { C.AdjustFormationSpacing(1.25f); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
				[Small(TEXT("-"), TEXT("Dichter zusammen"), [](AMilPlayerController& C) { C.AdjustFormationSpacing(0.8f); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
				[Small(TEXT("S"), TEXT("Schwerpunkt: mittig / links / rechts"), [](AMilPlayerController& C) { C.CycleFormationFocus(); })]
				+ SHorizontalBox::Slot().AutoWidth()
				[Small(TEXT("0"), TEXT("Formation zuruecksetzen"), [](AMilPlayerController& C) { C.ResetFormationAdjust(); })]
			];
			if (const FString Adjust = PC->DescribeFormationAdjust(); !Adjust.IsEmpty())
			{
				Content->AddSlot().AutoHeight().Padding(10, 0, 0, 4)[Text(Adjust, PanelDimColor)];
			}
		}
		if (!S.OrderText.IsEmpty())
		{
			Content->AddSlot().AutoHeight()[Text(FString::Printf(TEXT("Auftrag   %s"), *S.OrderText), PanelTextColor)];
		}
		if (!S.TacticText.IsEmpty())
		{
			Content->AddSlot().AutoHeight()[Text(S.TacticText, PanelDimColor)];
		}
		if (!S.ROEText.IsEmpty())
		{
			Content->AddSlot().AutoHeight()[Text(FString::Printf(TEXT("Feuer     %s"), *S.ROEText), PanelDimColor)];
		}
	}

	// --- Mehrfachauswahl: eine Zeile je Verband, der schlechteste oben; Klick waehlt ihn allein ---
	if (!S.Orgs.IsEmpty())
	{
		Content->AddSlot().AutoHeight()[Separator()];
		for (const FMilSelectionOrgRow& Row : S.Orgs)
		{
			const FMilOrgId Org = Row.Org;
			TWeakObjectPtr<AMilPlayerController> PCWeak = PlayerController;
			Content->AddSlot().AutoHeight().Padding(0, 1)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(FLinearColor(1.f, 1.f, 1.f, 0.08f))
				.OnClicked_Lambda([PCWeak, Org]()
				{
					if (AMilPlayerController* Controller = PCWeak.Get(); Controller && Controller->GetSelectionComponent())
					{
						Controller->GetSelectionComponent()->SelectOrganization(Org, EMilSelectionMode::Replace);
					}
					return FReply::Handled();
				})
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)[Text(Row.Name, PanelTextColor)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(6, 0, 6, 0)
					[
						Text(FString::Printf(TEXT("%d/%d"), Row.Active, Row.Target), PanelDimColor)
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						Text(FString::Printf(TEXT("%s %.0f %%"), *Row.WorstLabel, Row.WorstValue * 100.f),
							BarColor(Row.WorstValue, 0.6f, 0.35f))
					]
				]
			];
		}
	}
}
