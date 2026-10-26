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
#include "MilSaveGame.h"
#include "MilScenarioSubsystem.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SEditableTextBox.h"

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
	// --- Speichern und Laden (SL-M4) ---
	Box->AddSlot().AutoHeight().Padding(0, 10, 0, 2)
	[
		SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.9f))
		.Text(FText::FromString(TEXT("Spielstand")))
	];
	Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Spiel speichern"), [this]()
	{
		UMilSaveSubsystem* Saves = PlayerController.IsValid() && PlayerController->GetWorld()
			? PlayerController->GetWorld()->GetSubsystem<UMilSaveSubsystem>() : nullptr;
		if (!Saves)
		{
			Status = TEXT("Speichern hier nicht moeglich");
			return;
		}
		const FString Name = FString::Printf(TEXT("Gefecht %s"), *FDateTime::Now().ToString(TEXT("%d.%m.%Y %H:%M")));
		const FString Slot = UMilSaveSubsystem::MakeSlotName(TEXT("Gefecht"));
		Status = Saves->SaveToSlot(Slot, Name) ? FString::Printf(TEXT("Gespeichert: %s"), *Name) : FString(TEXT("Speichern fehlgeschlagen"));
		RefreshSaveList();
	})];
	Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Spiel laden"), [this]()
	{
		bShowLoadList = !bShowLoadList;
		RefreshSaveList();
	})];
	Box->AddSlot().AutoHeight().Padding(0, 2)
	[
		SNew(SBox).MaxDesiredHeight(220.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(SaveList, SVerticalBox)]
		]
	];

	Box->AddSlot().AutoHeight().Padding(0, 10, 0, 2)[Button(TEXT("Zurueck zum Menue"), [this, GameInstance]()
	{
		// Autospeichern vor dem Beenden (Entscheidung des Benutzers): ein Stand auf eigenem Platz
		if (UMilSaveSubsystem* Saves = PlayerController.IsValid() && PlayerController->GetWorld()
			? PlayerController->GetWorld()->GetSubsystem<UMilSaveSubsystem>() : nullptr)
		{
			Saves->SaveAutoSave();
		}
		if (GameInstance) { GameInstance->ReturnToMenu(); }
	})];
	Box->AddSlot().AutoHeight().Padding(0, 2)[Button(TEXT("Beenden"), [this]()
	{
		if (PlayerController.IsValid())
		{
			if (UMilSaveSubsystem* Saves = PlayerController->GetWorld() ? PlayerController->GetWorld()->GetSubsystem<UMilSaveSubsystem>() : nullptr)
			{
				Saves->SaveAutoSave();
			}
			UKismetSystemLibrary::QuitGame(PlayerController.Get(), PlayerController.Get(), EQuitPreference::Quit, false);
		}
	})];
	Box->AddSlot().AutoHeight().Padding(0, 8, 0, 0)[SNew(STextBlock).ColorAndOpacity(FLinearColor(1.f, 0.6f, 0.3f)).Text_Lambda([this]() { return FText::FromString(Status); })];

	RefreshSaveList();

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

void SMilPauseMenu::RefreshSaveList()
{
	if (!SaveList.IsValid())
	{
		return;
	}
	SaveList->ClearChildren();
	if (!bShowLoadList)
	{
		return;
	}
	UMilGameInstance* GameInstance = PlayerController.IsValid() ? Cast<UMilGameInstance>(PlayerController->GetGameInstance()) : nullptr;
	const TArray<FMilSaveSlotInfo> Slots = UMilSaveSubsystem::ListSlots();
	if (Slots.IsEmpty())
	{
		SaveList->AddSlot().AutoHeight().Padding(0, 2)
		[
			SNew(STextBlock).ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f)).Text(FText::FromString(TEXT("Keine Spielstaende vorhanden")))
		];
		return;
	}
	for (const FMilSaveSlotInfo& Info : Slots)
	{
		const FString Label = FString::Printf(TEXT("%s%s  -  %s, %d Soldaten, %d Fahrzeuge, %.0f min"),
			Info.bAutoSave ? TEXT("[Auto] ") : TEXT(""), *Info.DisplayName,
			*Info.SavedAt.ToString(TEXT("%d.%m. %H:%M")), Info.UnitCount, Info.VehicleCount, Info.Elapsed / 60.f);
		const FString Slot = Info.SlotName;
		SaveList->AddSlot().AutoHeight().Padding(0, 1)
		[
			SNew(SButton)
			.OnClicked_Lambda([this, GameInstance, Slot]()
			{
				FString Error;
				if (GameInstance && !GameInstance->LoadGame(Slot, &Error))
				{
					Status = FString::Printf(TEXT("Laden fehlgeschlagen: %s"), *Error);
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(FText::FromString(Label))
			]
		];
	}
}
