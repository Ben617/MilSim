#include "SMilPauseMenu.h"
#include "Engine/World.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/DateTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "MilPlayerController.h"
#include "MilScenarioSubsystem.h"

void SMilPauseMenu::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
	bResult = InArgs._bResult;
	auto Button = [](const FString& Text, TFunction<void()> OnClick)
	{
		return SNew(SButton)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(SBox).MinDesiredWidth(260.f).Padding(FMargin(6.f, 3.f))[SNew(STextBlock).Text(FText::FromString(Text))]
			];
	};
	UMilGameInstance* GameInstance = PlayerController.IsValid() ? Cast<UMilGameInstance>(PlayerController->GetGameInstance()) : nullptr;
	const bool bScenario = GameInstance && GameInstance->HasPendingSetup();
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 20)).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f))
			.Text(FText::FromString(bResult ? TEXT("Gefecht entschieden") : TEXT("Pause")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.85f)).Text_Lambda([this]()
			{
				const UMilScenarioSubsystem* Scenario = PlayerController.IsValid() && PlayerController->GetWorld() ? PlayerController->GetWorld()->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
				return FText::FromString(Scenario && Scenario->IsBuilt() ? Scenario->GetResultText() : FString(TEXT("Freies Gefecht (ohne Aufstellung aus dem Menue)")));
			})
		];
	if (!bResult)
	{
		Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Fortsetzen"), [this]() { if (PlayerController.IsValid()) { PlayerController->HidePauseMenu(); } })];
	}
	if (bScenario)
	{
		Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Neu starten (gleiche Aufstellung)"), [GameInstance]() { GameInstance->RestartScenario(); })];
		Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Aufstellung speichern"), [this, GameInstance]()
		{
			const FString Name = FString::Printf(TEXT("Gespeichert %s"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H-%M")));
			Status = MilSim::Scenario::SaveSetup(GameInstance->GetPendingSetup(), Name) ? FString::Printf(TEXT("Gespeichert als \"%s\""), *Name) : FString(TEXT("Speichern fehlgeschlagen"));
		})];
	}
	Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Zurueck zum Menue"), [GameInstance]() { if (GameInstance) { GameInstance->ReturnToMenu(); } })];
	Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Beenden"), [this]()
	{
		if (PlayerController.IsValid())
		{
			UKismetSystemLibrary::QuitGame(PlayerController.Get(), PlayerController.Get(), EQuitPreference::Quit, false);
		}
	})];
	Box->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[SNew(STextBlock).ColorAndOpacity(FLinearColor(1.f, 0.6f, 0.3f)).Text_Lambda([this]() { return FText::FromString(Status); })];

	ChildSlot
	.HAlign(HAlign_Center)
	.VAlign(VAlign_Center)
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.04f, 0.05f, 0.06f, 0.95f))
		.Padding(FMargin(24.f))
		[
			SNew(SBox).MinDesiredWidth(420.f)[Box]
		]
	];
}
