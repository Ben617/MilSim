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

void SMilPlacementBar::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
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
	];
}
