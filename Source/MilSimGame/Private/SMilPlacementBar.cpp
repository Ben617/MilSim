#include "SMilPlacementBar.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "MilPlayerController.h"
#include "MilScenarioSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilSimSettings.h"
#include "MilStructure.h"
#include "Widgets/Layout/SWrapBox.h"

void SMilPlacementBar::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
	// KE-M6: Reihe "Befestigen" - Art waehlen, rechte Maustaste setzt; Kosten je Stueck in Bau-Punkten
	for (const TSoftObjectPtr<UMilStructureDefinition>& Soft : GetDefault<UMilSimSettings>()->StructureDefinitions)
	{
		const UMilStructureDefinition* Definition = Soft.LoadSynchronous();
		if (Definition && !Definition->bTunnel)
		{
			FortTypes.Add(Definition);
		}
	}
	TSharedRef<SWrapBox> FortRow = SNew(SWrapBox).PreferredSize(1400.f);
	auto Scenario = [this]() -> UMilScenarioSubsystem*
	{
		return PlayerController.IsValid() && PlayerController->GetWorld() ? PlayerController->GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
	};
	FortRow->AddSlot().Padding(0, 0, 10, 2).VAlign(VAlign_Center)
	[
		SNew(STextBlock).ColorAndOpacity(FLinearColor(0.8f, 0.85f, 0.9f)).Text_Lambda([Scenario]()
		{
			const UMilScenarioSubsystem* S = Scenario();
			const float Budget = S ? S->GetFortBudget(0) : 0.f;
			return FText::FromString(Budget >= 1.f ? FString::Printf(TEXT("Befestigen (%.0f Bau-Punkte):"), Budget)
				: FString(TEXT("Befestigen: keine Bau-Punkte (in der Kraefteauswahl kaufen)")));
		})
	];
	for (int32 k = 0; k < FortTypes.Num(); ++k)
	{
		const UMilStructureDefinition* Definition = FortTypes[k].Get();
		const bool bLine = UMilEngineeringSubsystem::IsLineStructure(*Definition);
		const FString Label = FString::Printf(TEXT("%s%s %.0f%s"), *Definition->DisplayName.ToString(), bLine ? TEXT(" ~") : TEXT(""),
			UMilScenarioSubsystem::FortCost(*Definition), bLine ? TEXT("/3 m") : TEXT(""));
		FortRow->AddSlot().Padding(0, 0, 4, 2)
		[
			SNew(SButton)
			.IsEnabled_Lambda([Scenario]() { const UMilScenarioSubsystem* S = Scenario(); return S && S->GetFortBudget(0) >= 1.f; })
			.ButtonColorAndOpacity_Lambda([this, k]()
			{
				const bool bArmed = PlayerController.IsValid() && PlayerController->GetPlacementFort() == FortTypes[k].Get();
				return bArmed ? FLinearColor(1.f, 0.75f, 0.3f) : FLinearColor::White;
			})
			.OnClicked_Lambda([this, k]()
			{
				if (PlayerController.IsValid())
				{
					const bool bArmed = PlayerController->GetPlacementFort() == FortTypes[k].Get();
					PlayerController->ArmPlacementFort(bArmed ? nullptr : FortTypes[k].Get());
				}
				return FReply::Handled();
			})
			[SNew(STextBlock).Text(FText::FromString(Label))]
		];
	}
	FortRow->AddSlot().Padding(8, 0, 0, 2)
	[
		SNew(SButton)
		.OnClicked_Lambda([this]() { if (PlayerController.IsValid()) { PlayerController->ArmPlacementFort(nullptr); } return FReply::Handled(); })
		[SNew(STextBlock).Text(FText::FromString(TEXT("Verbaende versetzen")))]
	];
	ChildSlot
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Top)
	.Padding(FMargin(0.f, 12.f))
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.04f, 0.05f, 0.06f, 0.92f))
		.Padding(FMargin(16.f, 8.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 16, 0)
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f))
				.Text(FText::FromString(TEXT("Aufstellung  -  Verband waehlen, rechte Maustaste versetzt ihn im eigenen Raum (Umschalt: nur ausrichten), Eingabetaste beginnt das Gefecht")))
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SButton)
				.OnClicked_Lambda([this]()
				{
					if (PlayerController.IsValid())
					{
						if (UMilScenarioSubsystem* Scenario = PlayerController->GetWorld()->GetSubsystem<UMilScenarioSubsystem>())
						{
							Scenario->EndPlacementPhase();
						}
						PlayerController->UpdatePlacementBar();
					}
					return FReply::Handled();
				})
				[
					SNew(SBox).MinDesiredWidth(160.f).Padding(FMargin(6.f, 2.f))
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Gefecht beginnen")))
					]
				]
			]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)[FortRow]
		]
	];
}
