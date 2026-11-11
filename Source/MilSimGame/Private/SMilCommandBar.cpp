#include "SMilCommandBar.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "MilGameplayTags.h"
#include "MilEngineeringSubsystem.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilUnitSubsystem.h"
#include "MilSimSettings.h"

namespace
{
	const FLinearColor ActiveColor(1.f, 0.8f, 0.2f);
	const FLinearColor LabelColor(0.75f, 0.75f, 0.75f);

	TSharedRef<SWrapBox> MakeRow(const TCHAR* Label)
	{
		TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(2.f, 2.f));
		Wrap->AddSlot().VAlign(VAlign_Center)
		[
			SNew(SBox).MinDesiredWidth(86.f)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(LabelColor)
			]
		];
		return Wrap;
	}
}

void SMilTopBar::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			SNew(SButton)
			.Text_Lambda([this]()
			{
				const bool bHold = PlayerController.IsValid() && PlayerController->GetDefaultROE() == MilSimTags::ROE_HoldFire;
				return FText::FromString(bHold ? TEXT("Alle: FEUER HALTEN") : TEXT("Alle: FEUER FREI"));
			})
			.ToolTipText(FText::FromString(TEXT("Einsatzregel der obersten eigenen Verbaende; manuell geaenderte behalten ihre")))
			.OnClicked_Lambda([this]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->ToggleDefaultROE();
				}
				return FReply::Handled();
			})
		]
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 4, 0)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Tempo [P, +/-]:"))).ColorAndOpacity(FLinearColor::White)
		];
	// Planung (D-M1): Steuerungsmittel zeichnen bzw. loeschen, unabhaengig von der Auswahl
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0, 4, 0)
	[
		SNew(STextBlock).Text(FText::FromString(TEXT("Planung:"))).ColorAndOpacity(FLinearColor::White)
	];
	const TPair<FGameplayTag, const TCHAR*> Planning[] = { { MilSimTags::Measure_PhaseLine, TEXT("PL") }, { MilSimTags::Measure_Boundary, TEXT("Streifen") },
		{ MilSimTags::Measure_Objective, TEXT("Ziel") }, { MilSimTags::Measure_Assembly, TEXT("VR") }, { MilSimTags::Measure_Rally, TEXT("SP") }, { FGameplayTag(), TEXT("Loeschen") } };
	for (const TPair<FGameplayTag, const TCHAR*>& Entry : Planning)
	{
		const FGameplayTag Type = Entry.Key;
		Row->AddSlot().AutoWidth().Padding(0, 0, 2, 0)
		[
			SNew(SButton)
			.Text(FText::FromString(Entry.Value))
			.ButtonColorAndOpacity_Lambda([this, Type]()
			{
				const bool bActive = PlayerController.IsValid() && (Type.IsValid()
					? PlayerController->GetArmedCommand() == MilSimTags::Command_DrawMeasure && PlayerController->GetArmedTactic() == Type
					: PlayerController->GetArmedCommand() == MilSimTags::Command_DeleteMeasure);
				return bActive ? ActiveColor : FLinearColor::White;
			})
			.OnClicked_Lambda([this, Type]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->ArmCommand(Type.IsValid() ? MilSimTags::Command_DrawMeasure : MilSimTags::Command_DeleteMeasure, Type);
				}
				return FReply::Handled();
			})
		];
	}
	// Abbrechen (Spieltest-Befund S4-5): Esc ist im Editor doppelt belegt, darum sichtbar in der Leiste.
	// Nur zu sehen, solange ueberhaupt etwas scharf geschaltet ist.
	Row->AddSlot().AutoWidth().Padding(6, 0, 2, 0)
	[
		SNew(SButton)
		.Text(FText::FromString(TEXT("Abbrechen [Esc/Rueck]")))
		.ToolTipText(FText::FromString(TEXT("Scharf geschalteten Befehl samt Vorschau verwerfen")))
		.Visibility_Lambda([this]()
		{
			return PlayerController.IsValid() && PlayerController->HasArmedCommand() ? EVisibility::Visible : EVisibility::Collapsed;
		})
		.ButtonColorAndOpacity(ActiveColor)
		.OnClicked_Lambda([this]()
		{
			if (PlayerController.IsValid())
			{
				PlayerController->CancelArmedCommand();
			}
			return FReply::Handled();
		})
	];
	for (const float Preset : GetDefault<UMilSimSettings>()->TimeScalePresets)
	{
		Row->AddSlot().AutoWidth().Padding(0, 0, 2, 0)
		[
			SNew(SButton)
			.Text(FText::FromString(Preset <= 0.f ? TEXT("II") : TEXT("x") + FString::SanitizeFloat(Preset, 0)))
			.ButtonColorAndOpacity_Lambda([this, Preset]()
			{
				const bool bActive = PlayerController.IsValid() && FMath::IsNearlyEqual(PlayerController->GetSimulationSpeed(), Preset);
				return bActive ? ActiveColor : FLinearColor::White;
			})
			.OnClicked_Lambda([this, Preset]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->SetSimulationSpeed(Preset);
				}
				return FReply::Handled();
			})
		];
	}
	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.65f))
		.Padding(4.f)
		[
			Row
		]
	];
}

void SMilCommandBar::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
	Section = InArgs._Section;
	SetVisibility(TAttribute<EVisibility>::CreateLambda([this]()
	{
		return PlayerController.IsValid() && !PlayerController->IsSelectionEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
	}));
	ChildSlot
	[
		SNew(SBox)
		.MaxDesiredWidth(InArgs._MaxWidth)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.7f))
			.Padding(8.f)
			[
				SAssignNew(Content, SVerticalBox)
			]
		]
	];
}

void SMilCommandBar::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	// Pruefung gedrosselt (4x je Sekunde): Auswahl, verfuegbare Befehle, Zustaende
	if (InCurrentTime < NextCheck || !PlayerController.IsValid() || PlayerController->IsSelectionEmpty())
	{
		return;
	}
	NextCheck = InCurrentTime + 0.25;
	const FString NewSignature = BuildSignature();
	if (NewSignature != Signature)
	{
		Signature = NewSignature;
		Rebuild();
	}
}

FString SMilCommandBar::BuildSignature() const
{
	AMilPlayerController* PC = PlayerController.Get();
	FGameplayTagContainer Available;
	PC->GetAvailableCommands(Available);
	FString Result = PC->GetSelectionSummary() + TEXT("|") + Available.ToStringSimple() + TEXT("|") + PC->GetArmedText();
	if (Section == EMilBarSection::Specific)
	{
		AMilPlayerController::FFormationChoices Formations;
		if (PC->GetFormationChoices(Formations))
		{
			Result += Formations.Header;
			for (const TArray<AMilPlayerController::FFormationChoice>* List : { &Formations.Infantry, &Formations.Vehicles })
			{
				for (const AMilPlayerController::FFormationChoice& Choice : *List)
				{
					Result += Choice.Tag.ToString() + (Choice.bActive ? TEXT("*") : TEXT("")) + (Choice.bSubstituted ? TEXT("~") : TEXT(""));
				}
			}
		}
		TArray<TPair<FGameplayTag, FString>> Tactics;
		FString Running;
		PC->GetTacticChoices(Tactics, Running);
		Result += Running;
		for (const TPair<FGameplayTag, FString>& Tactic : Tactics)
		{
			Result += Tactic.Key.ToString();
		}
		TArray<TPair<FGameplayTag, FString>> Secondaries;
		PC->GetSecondaryChoices(Secondaries);
		for (const TPair<FGameplayTag, FString>& Secondary : Secondaries)
		{
			Result += Secondary.Value;
		}
		TArray<TPair<FGameplayTag, FString>> Builds;
		PC->GetBuildChoices(Builds);
		for (const TPair<FGameplayTag, FString>& Build : Builds)
		{
			Result += Build.Value;
		}
		if (PC->GetArmedCommand() == MilSimTags::Command_FireMission)
		{
			TArray<FMilFireSupportChoice> Choices;
			PC->GetFireSupportChoices(Choices);
			for (const FMilFireSupportChoice& Choice : Choices)
			{
				Result += Choice.Label + (Choice.bChosen ? TEXT("*") : TEXT(""));
			}
		}
	}
	else
	{
		// Haltung und Einsatzregel der Auswahl (gemeinsam oder gemischt) - fuer die Hervorhebung
		const FMilUnitStore& Store = PC->GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		TSet<FGameplayTag> Postures, ROEs;
		for (const FMilUnitId Unit : PC->GetSelectionComponent()->GetSelection().GetUnits())
		{
			if (const FMilUnitPosture* Posture = Store.FindPosture(Unit)) { Postures.Add(Posture->Current); }
			if (const FMilUnitCombat* Combat = Store.FindCombat(Unit)) { ROEs.Add(Combat->ROE); }
		}
		Result += Postures.Num() == 1 ? Postures.Array()[0].ToString() : FString(TEXT("gemischt"));
		Result += ROEs.Num() == 1 ? ROEs.Array()[0].ToString() : FString(TEXT("gemischt"));
	}
	return Result;
}

void SMilCommandBar::Rebuild()
{
	Content->ClearChildren();
	FGameplayTagContainer Available;
	PlayerController->GetAvailableCommands(Available);
	if (Section == EMilBarSection::General)
	{
		const FMilUnitStore& Store = PlayerController->GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		SelectionPostures.Reset();
		SelectionROEs.Reset();
		for (const FMilUnitId Unit : PlayerController->GetSelectionComponent()->GetSelection().GetUnits())
		{
			if (const FMilUnitPosture* Posture = Store.FindPosture(Unit)) { SelectionPostures.Add(Posture->Current); }
			if (const FMilUnitCombat* Combat = Store.FindCombat(Unit)) { SelectionROEs.Add(Combat->ROE); }
		}
		Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Allgemeine Befehle"))).ColorAndOpacity(FLinearColor(0.7f, 0.9f, 1.f))
		];
		AddTableRows(Available);
		Content->AddSlot().AutoHeight().Padding(0, 4, 0, 0)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("Rechtsklick: Bewegen · Shift schnell · Strg Angreifen · Alt Verteidigen")))
			.ColorAndOpacity(LabelColor).AutoWrapText(true)
		];
		return;
	}
	// Speziell: was die Auswahl nach Typ und Faehigkeit kann
	Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		SNew(STextBlock)
		.Text(FText::FromString(PlayerController->GetSelectionSummary()))
		.ColorAndOpacity(FLinearColor(0.7f, 0.9f, 1.f))
		.AutoWrapText(true)
	];
	AddFormationRows();
	AddTacticRow();
	AddTableRows(Available);
	AddSecondaryRow(Available);
	AddBuildRow(Available);
	AddFireSupportRow();
}

bool SMilCommandBar::IsEntryActive(const FMilBarEntry& Entry) const
{
	if (Entry.Command == MilSimTags::Command_SetPosture)
	{
		return SelectionPostures.Num() == 1 && SelectionPostures.Contains(Entry.Parameter);
	}
	if (Entry.Command == MilSimTags::Command_SetROE)
	{
		return Entry.Parameter != MilSimTags::ROE_Inherit && SelectionROEs.Num() == 1 && SelectionROEs.Contains(Entry.Parameter);
	}
	return Entry.Action == EMilBarAction::Arm && PlayerController.IsValid() && PlayerController->GetArmedCommand() == Entry.Command
		&& PlayerController->GetArmedTactic() == Entry.Parameter;
}

void SMilCommandBar::AddTableRows(const FGameplayTagContainer& Available)
{
	TArray<const FMilBarEntry*> Entries;
	MilSim::CommandBar::CollectEntries(Section, Available, UMilEngineeringSubsystem::AntiPersonnelMinesAllowed(PlayerController->GetWorld()), Entries);
	TSharedPtr<SWrapBox> Row;
	EMilBarGroup RowGroup = EMilBarGroup::Count;
	for (const FMilBarEntry* Entry : Entries)
	{
		if (!Row.IsValid() || Entry->Group != RowGroup)
		{
			Row = MakeRow(MilSim::CommandBar::GroupLabel(Entry->Group));
			RowGroup = Entry->Group;
			Content->AddSlot().AutoHeight()[Row.ToSharedRef()];
		}
		const FGameplayTag Command = Entry->Command;
		const FGameplayTag Parameter = Entry->Parameter;
		const bool bArm = Entry->Action == EMilBarAction::Arm;
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Entry->Label))
			.ButtonColorAndOpacity(IsEntryActive(*Entry) ? ActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, Command, Parameter, bArm]()
			{
				if (PlayerController.IsValid())
				{
					if (bArm)
					{
						PlayerController->ArmCommand(Command, Parameter);
					}
					else
					{
						PlayerController->SubmitBarCommand(Command, Parameter);
					}
				}
				return FReply::Handled();
			})
		];
	}
}

void SMilCommandBar::AddFormationRows()
{
	AMilPlayerController::FFormationChoices Choices;
	if (!PlayerController->GetFormationChoices(Choices))
	{
		return;
	}
	// Formationen haengen davon ab, ob die Auswahl zu Fuss, aufgesessen oder gepanzert ist: Der PlayerController
	// liefert nur, was zur Auswahl passt (Fuss- und Fahrzeugformationen getrennt, ersetzte Formationen markiert).
	auto AddList = [this](const TArray<AMilPlayerController::FFormationChoice>& List, bool bVehicle)
	{
		if (List.IsEmpty())
		{
			return;
		}
		TSharedRef<SWrapBox> Row = MakeRow(bVehicle ? TEXT("Fz-Form. (Strg+Num):") : TEXT("Formation (Num):"));
		for (int32 k = 0; k < List.Num(); ++k)
		{
			const AMilPlayerController::FFormationChoice& Choice = List[k];
			FString Label = FString::Printf(TEXT("%d %s"), k + 1, *Choice.Name);
			if (!Choice.Hint.IsEmpty())
			{
				Label += FString::Printf(TEXT(" (%s)"), *Choice.Hint);
			}
			if (Choice.bSubstituted)
			{
				Label += FString::Printf(TEXT(" – jetzt %s"), *Choice.SubstituteName);
			}
			const FGameplayTag Tag = Choice.Tag;
			const FLinearColor Color = Choice.bSubstituted ? FLinearColor(0.6f, 0.6f, 0.6f) : Choice.bActive ? ActiveColor : FLinearColor::White;
			Row->AddSlot()
			[
				SNew(SButton)
				.Text(FText::FromString(Label))
				.ButtonColorAndOpacity(Color)
				.OnClicked_Lambda([this, Tag]()
				{
					if (PlayerController.IsValid())
					{
						PlayerController->RequestFormation(Tag);
					}
					return FReply::Handled();
				})
			];
		}
		Content->AddSlot().AutoHeight()[Row];
	};
	AddList(Choices.Infantry, false);
	AddList(Choices.Vehicles, true);
}

void SMilCommandBar::AddTacticRow()
{
	TArray<TPair<FGameplayTag, FString>> Tactics;
	FString Running;
	PlayerController->GetTacticChoices(Tactics, Running);
	if (Tactics.IsEmpty() && Running.IsEmpty())
	{
		return;
	}
	TSharedRef<SWrapBox> Row = MakeRow(TEXT("Taktik:"));
	for (const TPair<FGameplayTag, FString>& Tactic : Tactics)
	{
		const FGameplayTag TacticTag = Tactic.Key;
		const bool bArmed = PlayerController->GetArmedCommand() == MilSimTags::Command_Tactic && PlayerController->GetArmedTactic() == TacticTag;
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Tactic.Value))
			.ButtonColorAndOpacity(bArmed ? ActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, TacticTag]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->ArmCommand(MilSimTags::Command_Tactic, TacticTag);
				}
				return FReply::Handled();
			})
		];
	}
	if (!Running.IsEmpty())
	{
		Row->AddSlot().VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("laeuft: ") + Running)).ColorAndOpacity(FLinearColor(1.f, 0.75f, 0.5f))
		];
	}
	Content->AddSlot().AutoHeight()[Row];
}

void SMilCommandBar::AddSecondaryRow(const FGameplayTagContainer& Available)
{
	if (!Available.HasTagExact(MilSimTags::Command_Secondary))
	{
		return;
	}
	TArray<TPair<FGameplayTag, FString>> Secondaries;
	PlayerController->GetSecondaryChoices(Secondaries);
	if (Secondaries.IsEmpty())
	{
		return;
	}
	TSharedRef<SWrapBox> Row = MakeRow(TEXT("Zusatzwaffen:"));
	for (const TPair<FGameplayTag, FString>& Secondary : Secondaries)
	{
		const FGameplayTag WeaponTag = Secondary.Key;
		const bool bArmed = PlayerController->GetArmedCommand() == MilSimTags::Command_Secondary && PlayerController->GetArmedTactic() == WeaponTag;
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Secondary.Value))
			.ButtonColorAndOpacity(bArmed ? ActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, WeaponTag]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->ArmCommand(MilSimTags::Command_Secondary, WeaponTag);
				}
				return FReply::Handled();
			})
		];
	}
	Content->AddSlot().AutoHeight()[Row];
}

void SMilCommandBar::AddBuildRow(const FGameplayTagContainer& Available)
{
	// Bauen (ENG-M2): Bauwerke und Hindernisse, die die Auswahl bauen darf; danach Rechtsklick auf den Bauort
	if (!Available.HasTagExact(MilSimTags::Command_Build))
	{
		return;
	}
	TArray<TPair<FGameplayTag, FString>> Choices;
	PlayerController->GetBuildChoices(Choices);
	if (Choices.IsEmpty())
	{
		return;
	}
	TSharedRef<SWrapBox> Row = MakeRow(TEXT("Bauen:"));
	for (const TPair<FGameplayTag, FString>& Choice : Choices)
	{
		const FGameplayTag StructureTag = Choice.Key;
		const bool bArmed = PlayerController->GetArmedCommand() == MilSimTags::Command_Build && PlayerController->GetArmedTactic() == StructureTag;
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Choice.Value))
			.ButtonColorAndOpacity(bArmed ? ActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, StructureTag]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->ArmCommand(MilSimTags::Command_Build, StructureTag);
				}
				return FReply::Handled();
			})
		];
	}
	Content->AddSlot().AutoHeight()[Row];
}

void SMilCommandBar::AddFireSupportRow()
{
	// Feueranforderung scharf (K-M6): Waffe waehlen (oder im Gelaende anklicken), dann Ziel per Rechtsklick
	if (PlayerController->GetArmedCommand() != MilSimTags::Command_FireMission)
	{
		return;
	}
	TArray<FMilFireSupportChoice> Choices;
	PlayerController->GetFireSupportChoices(Choices);
	TSharedRef<SWrapBox> Row = MakeRow(TEXT("Waffe:"));
	bool bAnyChosen = false;
	for (const FMilFireSupportChoice& Choice : Choices)
	{
		bAnyChosen |= Choice.bChosen;
	}
	auto Add = [this, &Row](const FString& Label, FMilUnitId Unit, FMilVehicleId Vehicle, bool bActive)
	{
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Label))
			.ButtonColorAndOpacity(bActive ? ActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, Unit, Vehicle]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->SelectFireSupport(Unit, Vehicle);
				}
				return FReply::Handled();
			})
		];
	};
	Add(TEXT("automatisch"), FMilUnitId(), FMilVehicleId(), !bAnyChosen);
	for (const FMilFireSupportChoice& Choice : Choices)
	{
		Add(Choice.Label, Choice.Unit, Choice.Vehicle, Choice.bChosen);
	}
	Row->AddSlot().VAlign(VAlign_Center)
	[
		SNew(STextBlock).Text(FText::FromString(TEXT("(oder Moerser/Geschuetz anklicken)"))).ColorAndOpacity(LabelColor)
	];
	Content->AddSlot().AutoHeight()[Row];
}
