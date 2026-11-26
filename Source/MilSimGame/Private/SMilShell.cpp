#include "SMilShell.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "MilSaveGame.h"
#include "MilScenarioSubsystem.h"
#include "SMilMainMenu.h"
#include "SMilSettingsMenu.h"
#include "MilGraphicsSubsystem.h"
#include "MilAudioSubsystem.h"
#include "SMilWorldMenu.h"
#include "MilCredits.h"

namespace
{
	const FLinearColor ShellTitleColor(1.f, 0.85f, 0.4f);
	const FLinearColor ShellTextColor(0.85f, 0.85f, 0.85f);
	const FLinearColor ShellDimColor(0.55f, 0.55f, 0.55f);

	TSharedRef<SButton> ShellButton(const FString& Text, TFunction<void()> OnClick, float MinWidth = 280.f)
	{
		return SNew(SButton)
			.OnClicked_Lambda([OnClick]() { OnClick(); return FReply::Handled(); })
			[
				SNew(SBox).MinDesiredWidth(MinWidth).Padding(FMargin(8.f, 5.f))
				[
					SNew(STextBlock).Text(FText::FromString(Text))
				]
			];
	}
}

void SMilShell::Construct(const FArguments& InArgs)
{
	GameInstance = InArgs._GameInstance;
	PlayerController = InArgs._PlayerController;

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.04f, 0.05f, 0.06f, 0.97f))
		.Padding(FMargin(32.f, 24.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.f)
			[
				SAssignNew(Switcher, SWidgetSwitcher)
				+ SWidgetSwitcher::Slot()[BuildStart()]
				+ SWidgetSwitcher::Slot()
				[
					SNew(SMilMainMenu)
					.GameInstance(GameInstance)
					.PlayerController(PlayerController)
					.OnBack(SMilMainMenu::FOnBack::CreateLambda([this]() { Show(EPage::Start); }))
				]
				+ SWidgetSwitcher::Slot()
				[
					SNew(SMilWorldMenu)
					.GameInstance(GameInstance)
					.OnBack(SMilWorldMenu::FOnBack::CreateLambda([this]() { Show(EPage::Start); }))
				]
				+ SWidgetSwitcher::Slot()[BuildSaves()]
				+ SWidgetSwitcher::Slot()
				[
					SNew(SMilSettingsMenu)
					.Graphics(GameInstance.IsValid() ? GameInstance->GetSubsystem<UMilGraphicsSubsystem>() : nullptr)
					.Audio(GameInstance.IsValid() ? GameInstance->GetSubsystem<UMilAudioSubsystem>() : nullptr)
					.OnBack(SMilSettingsMenu::FOnBack::CreateLambda([this]() { Show(EPage::Start); }))
				]
				+ SWidgetSwitcher::Slot()[BuildCredits()]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
			[
				SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(Status); }).ColorAndOpacity(FLinearColor(1.f, 0.6f, 0.3f))
			]
		]
	];
	// GS-M5: Nach einem Weltkartengefecht nicht am Spielstart stranden, sondern mit dem Rueckgabepaket direkt
	// wieder in die strategische Arbeitsflaeche wechseln. Anwenden/Quittieren folgt in GS-M6.
	Show(GameInstance.IsValid() && GameInstance->HasReturnedBattleResult() ? EPage::World : EPage::Start);
}

void SMilShell::Show(EPage Page)
{
	if (Page == EPage::Saves)
	{
		RefreshSaves();
	}
	if (Page == EPage::Start)
	{
		Status.Reset();
	}
	if (Switcher.IsValid())
	{
		Switcher->SetActiveWidgetIndex(static_cast<int32>(Page));
	}
}

TSharedRef<SWidget> SMilShell::BuildStart()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 32)).ColorAndOpacity(ShellTitleColor)
			.Text(FText::FromString(TEXT("MilSim")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 28)
		[
			SNew(STextBlock).ColorAndOpacity(ShellDimColor)
			.Text(FText::FromString(TEXT("Militaerische Sandbox-Simulation")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ShellButton(TEXT("Gefecht"), [this]() { Show(EPage::Battle); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 1, 0, 8)
			[
				SNew(STextBlock).ColorAndOpacity(ShellDimColor).AutoWrapText(true)
				.Text(FText::FromString(TEXT("Ein einzelnes Gefecht aufstellen und spielen: Karte, Kraefte, Optionen, Karteneditor.")))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ShellButton(TEXT("Weltkarte"), [this]() { Show(EPage::World); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 1, 0, 8)
			[
				SNew(STextBlock).ColorAndOpacity(ShellDimColor).AutoWrapText(true)
				.Text(FText::FromString(TEXT("Strategische Weltkarte: Regionen auswaehlen, Karte verschieben und zoomen (WK-M1 bis WK-M3).")))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ShellButton(TEXT("Spiel laden"), [this]() { Show(EPage::Saves); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 1, 0, 8)
			[
				SNew(STextBlock).ColorAndOpacity(ShellDimColor).AutoWrapText(true)
				.Text(FText::FromString(TEXT("Ein gespeichertes Gefecht fortsetzen. Der Stand bringt Karte, Kraefte und Lage mit.")))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ShellButton(TEXT("Einstellungen"), [this]() { Show(EPage::Settings); })]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 1, 0, 8)
			[
				SNew(STextBlock).ColorAndOpacity(ShellDimColor).AutoWrapText(true)
				.Text(FText::FromString(TEXT("Bild, Ton, Steuerung, Spiel. Noch ohne Funktion - der Bildschirm zeigt, was vorgesehen ist.")))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 3)
		[
			ShellButton(TEXT("Lizenzen und Quellen"), [this]() { Show(EPage::Credits); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
		[
			ShellButton(TEXT("Beenden"), [this]()
			{
				if (PlayerController.IsValid())
				{
					UKismetSystemLibrary::QuitGame(PlayerController.Get(), PlayerController.Get(), EQuitPreference::Quit, false);
				}
			})
		];
}

TSharedRef<SWidget> SMilShell::BuildCredits()
{
	TArray<FMilCreditEntry> Entries;
	TArray<FString> Problems;
	const bool bFound = MilSim::Credits::LoadRegister(Entries, &Problems);
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (const FString& Line : MilSim::Credits::FormatLines(Entries))
	{
		List->AddSlot().AutoHeight().Padding(0, 2)
		[
			SNew(STextBlock).ColorAndOpacity(ShellTextColor).AutoWrapText(true).Text(FText::FromString(Line))
		];
	}
	if (Entries.IsEmpty())
	{
		List->AddSlot().AutoHeight()
		[
			SNew(STextBlock).ColorAndOpacity(ShellDimColor)
			.Text(FText::FromString(bFound ? TEXT("Noch keine fremden Inhalte eingetragen.") : TEXT("Register nicht gefunden.")))
		];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).ColorAndOpacity(ShellTitleColor)
			.Text(FText::FromString(TEXT("Lizenzen und Quellen")))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
		[
			SNew(STextBlock).ColorAndOpacity(ShellDimColor).AutoWrapText(true)
			.Text(FText::FromString(TEXT("Fremde Inhalte im Spiel mit Urheber, Lizenz und Quelle. Werte realer Fahrzeuge und Waffen sind Spielwerte aus oeffentlichen Angaben; Typbezeichnungen dienen nur der Beschreibung.")))
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[List]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
		[
			ShellButton(TEXT("Zurueck"), [this]() { Show(EPage::Start); }, 160.f)
		];
}

TSharedRef<SWidget> SMilShell::BuildSaves()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).ColorAndOpacity(ShellTitleColor)
			.Text(FText::FromString(TEXT("Spiel laden")))
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(SaveBox, SVerticalBox)]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
		[
			ShellButton(TEXT("Zurueck"), [this]() { Show(EPage::Start); }, 160.f)
		];
}

void SMilShell::RefreshSaves()
{
	if (!SaveBox.IsValid())
	{
		return;
	}
	SaveBox->ClearChildren();
	const TArray<FMilSaveSlotInfo> Slots = UMilSaveSubsystem::ListSlots();
	if (Slots.IsEmpty())
	{
		SaveBox->AddSlot().AutoHeight()
		[
			SNew(STextBlock).ColorAndOpacity(ShellDimColor)
			.Text(FText::FromString(TEXT("Keine Spielstaende vorhanden. Im Gefecht mit F10 das Pausemenue oeffnen und speichern.")))
		];
		return;
	}
	for (const FMilSaveSlotInfo& Info : Slots)
	{
		const FString Label = FString::Printf(TEXT("%s%s"), Info.bAutoSave ? TEXT("[Auto]  ") : TEXT(""), *Info.DisplayName);
		const FString Detail = FString::Printf(TEXT("%s  -  %d Soldaten, %d Fahrzeuge, %.0f min Gefecht"),
			*Info.SavedAt.ToString(TEXT("%d.%m.%Y %H:%M")), Info.UnitCount, Info.VehicleCount, Info.Elapsed / 60.f);
		const FString Slot = Info.SlotName;
		SaveBox->AddSlot().AutoHeight().Padding(0, 2)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SButton)
				.OnClicked_Lambda([this, Slot]()
				{
					FString Error;
					if (!GameInstance.IsValid() || !GameInstance->LoadGame(Slot, &Error))
					{
						Status = FString::Printf(TEXT("Spielstand nicht geladen: %s"), *Error);
					}
					return FReply::Handled();
				})
				[
					SNew(SBox).MinDesiredWidth(420.f).Padding(FMargin(6.f, 3.f))[SNew(STextBlock).Text(FText::FromString(Label))]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(10, 0, 0, 4)
			[
				SNew(STextBlock).ColorAndOpacity(ShellDimColor).Text(FText::FromString(Detail))
			]
		];
	}
}
