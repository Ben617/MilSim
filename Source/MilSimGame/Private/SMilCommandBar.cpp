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
	SetVisibility(TAttribute<EVisibility>::CreateLambda([this]()
	{
		return PlayerController.IsValid() && !PlayerController->IsSelectionEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
	}));
	ChildSlot
	[
		SNew(SBox)
		.MaxDesiredWidth(900.f)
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
	FString Result = PC->GetSelectionSummary() + TEXT("|") + Available.ToStringSimple();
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
	Result += PC->GetArmedText();
	if (PC->GetArmedCommand() == MilSimTags::Command_FireMission)
	{
		TArray<FMilFireSupportChoice> Choices;
		PC->GetFireSupportChoices(Choices);
		for (const FMilFireSupportChoice& Choice : Choices)
		{
			Result += Choice.Label + (Choice.bChosen ? TEXT("*") : TEXT(""));
		}
	}
	// Haltung der Auswahl (gemeinsam oder gemischt)
	const FMilUnitStore& Store = PC->GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	TSet<FGameplayTag> Postures;
	for (const FMilUnitId Unit : PC->GetSelectionComponent()->GetSelection().GetUnits())
	{
		if (const FMilUnitPosture* Posture = Store.FindPosture(Unit))
		{
			Postures.Add(Posture->Current);
		}
	}
	Result += Postures.Num() == 1 ? Postures.Array()[0].ToString() : FString(TEXT("gemischt"));
	return Result;
}

void SMilCommandBar::Rebuild()
{
	Content->ClearChildren();
	FGameplayTagContainer Available;
	PlayerController->GetAvailableCommands(Available);
	Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		SNew(STextBlock)
		.Text(FText::FromString(PlayerController->GetSelectionSummary()))
		.ColorAndOpacity(FLinearColor(0.7f, 0.9f, 1.f))
		.AutoWrapText(true)
	];
	AddCommandRow(Available);
	AddPostureAndROERow(Available);
	AddFormationRows();
	AddTacticRows(Available);
	AddFireSupportRow();
	// Bauen (ENG-M2): Bauwerke, die die Auswahl bauen darf; danach Rechtsklick auf den Bauort
	if (Available.HasTagExact(MilSimTags::Command_Build))
	{
		TArray<TPair<FGameplayTag, FString>> Choices;
		PlayerController->GetBuildChoices(Choices);
		if (!Choices.IsEmpty())
		{
			TSharedRef<SWrapBox> Row = MakeRow(TEXT("Bauen:"));
			const FString Armed = PlayerController->GetArmedText();
			for (const TPair<FGameplayTag, FString>& Choice : Choices)
			{
				const FGameplayTag StructureTag = Choice.Key;
				Row->AddSlot()
				[
					SNew(SButton)
					.Text(FText::FromString(Choice.Value))
					.ButtonColorAndOpacity(Armed.Contains(Choice.Value) ? ActiveColor : FLinearColor::White)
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
	}
}

void SMilCommandBar::AddCommandRow(const FGameplayTagContainer& Available)
{
	TSharedRef<SWrapBox> Row = MakeRow(TEXT("Befehle:"));
	auto Add = [this, &Row, &Available](const FGameplayTag& Command, const TCHAR* Label)
	{
		if (!Available.HasTagExact(Command))
		{
			return;
		}
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Label))
			.OnClicked_Lambda([this, Command]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->SubmitBarCommand(Command);
				}
				return FReply::Handled();
			})
		];
	};
	Add(MilSimTags::Command_Stop, TEXT("Halt [H]"));
	Add(MilSimTags::Command_Hold, TEXT("Halten [G]"));
	Add(MilSimTags::Command_Observe, TEXT("Beobachten [O]"));
	Add(MilSimTags::Command_Withdraw, TEXT("Rueckzug [U]"));
	Add(MilSimTags::Command_Reload, TEXT("Nachladen [N]"));
	Add(MilSimTags::Command_FormTeam, TEXT("Trupp bilden [T]"));
	Add(MilSimTags::Command_Mount, TEXT("Aufsitzen [I]"));
	Add(MilSimTags::Command_SwitchSeat, TEXT("Sitz wechseln [Shift+I]"));
	Add(MilSimTags::Command_Dismount, TEXT("Absitzen [K]"));
	Add(MilSimTags::Command_Load, TEXT("Laden (Depot)"));
	Add(MilSimTags::Command_Unload, TEXT("Entladen (Depot)"));
	Add(MilSimTags::Command_FormTaskForce, TEXT("Kampfgruppe bilden"));
	Add(MilSimTags::Command_RestoreOrg, TEXT("Rueckfuehren"));
	Add(MilSimTags::Command_Unhitch, TEXT("Abkoppeln"));
	Add(MilSimTags::Command_ToggleRelocate, TEXT("Stellungswechsel an/aus"));
	Add(MilSimTags::Command_RecoverBridge, TEXT("Bruecke aufnehmen"));
	Row->AddSlot().VAlign(VAlign_Center)
	[
		SNew(STextBlock)
		.Text(FText::FromString(TEXT("Rechtsklick: Bewegen · Shift schnell · Strg Angreifen · Alt Verteidigen")))
		.ColorAndOpacity(LabelColor)
	];
	Content->AddSlot().AutoHeight()[Row];
}

void SMilCommandBar::AddPostureAndROERow(const FGameplayTagContainer& Available)
{
	if (!Available.HasTagExact(MilSimTags::Command_SetPosture) && !Available.HasTagExact(MilSimTags::Command_SetROE))
	{
		return;
	}
	TSharedRef<SWrapBox> Row = MakeRow(TEXT("Haltung:"));
	const FMilUnitStore& Store = PlayerController->GetWorld()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
	TSet<FGameplayTag> Postures, ROEs;
	for (const FMilUnitId Unit : PlayerController->GetSelectionComponent()->GetSelection().GetUnits())
	{
		if (const FMilUnitPosture* Posture = Store.FindPosture(Unit)) { Postures.Add(Posture->Current); }
		if (const FMilUnitCombat* Combat = Store.FindCombat(Unit)) { ROEs.Add(Combat->ROE); }
	}
	auto Add = [this, &Row](const FGameplayTag& Command, const FGameplayTag& Parameter, const TCHAR* Label, bool bActive)
	{
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Label))
			.ButtonColorAndOpacity(bActive ? ActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, Command, Parameter]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->SubmitBarCommand(Command, Parameter);
				}
				return FReply::Handled();
			})
		];
	};
	if (Available.HasTagExact(MilSimTags::Command_SetPosture))
	{
		const bool bOne = Postures.Num() == 1;
		Add(MilSimTags::Command_SetPosture, MilSimTags::Posture_Standing, TEXT("Stehen [Y]"), bOne && Postures.Contains(MilSimTags::Posture_Standing));
		Add(MilSimTags::Command_SetPosture, MilSimTags::Posture_Kneeling, TEXT("Knien [X]"), bOne && Postures.Contains(MilSimTags::Posture_Kneeling));
		Add(MilSimTags::Command_SetPosture, MilSimTags::Posture_Prone, TEXT("Liegen [C]"), bOne && Postures.Contains(MilSimTags::Posture_Prone));
	}
	if (Available.HasTagExact(MilSimTags::Command_SetROE))
	{
		Row->AddSlot().VAlign(VAlign_Center).Padding(FMargin(12.f, 0.f, 4.f, 0.f))
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Einsatzregel [B]:"))).ColorAndOpacity(LabelColor)
		];
		const bool bOne = ROEs.Num() == 1;
		Add(MilSimTags::Command_SetROE, MilSimTags::ROE_FireAtWill, TEXT("Feuer frei"), bOne && ROEs.Contains(MilSimTags::ROE_FireAtWill));
		Add(MilSimTags::Command_SetROE, MilSimTags::ROE_HoldFire, TEXT("Feuer halten"), bOne && ROEs.Contains(MilSimTags::ROE_HoldFire));
		Add(MilSimTags::Command_SetROE, MilSimTags::ROE_Inherit, TEXT("Uebernehmen"), false);
	}
	Content->AddSlot().AutoHeight()[Row];
}

void SMilCommandBar::AddFormationRows()
{
	AMilPlayerController::FFormationChoices Choices;
	if (!PlayerController->GetFormationChoices(Choices))
	{
		return;
	}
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

void SMilCommandBar::AddTacticRows(const FGameplayTagContainer& Available)
{
	TArray<TPair<FGameplayTag, FString>> Tactics;
	FString Running;
	PlayerController->GetTacticChoices(Tactics, Running);
	TArray<TPair<FGameplayTag, FString>> Secondaries;
	PlayerController->GetSecondaryChoices(Secondaries);
	const FString Armed = PlayerController->GetArmedText();
	auto MakeButton = [this, &Armed](TSharedRef<SWrapBox>& Row, const FString& Label, const FGameplayTag& Command, const FGameplayTag& Tactic)
	{
		const bool bArmed = !Armed.IsEmpty() && Armed.Contains(Label);
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Label))
			.ButtonColorAndOpacity(bArmed ? ActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, Command, Tactic]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->ArmCommand(Command, Tactic);
				}
				return FReply::Handled();
			})
		];
	};
	if (!Tactics.IsEmpty() || !Running.IsEmpty())
	{
		TSharedRef<SWrapBox> Row = MakeRow(TEXT("Taktik:"));
		for (const TPair<FGameplayTag, FString>& Tactic : Tactics)
		{
			MakeButton(Row, Tactic.Value, MilSimTags::Command_Tactic, Tactic.Key);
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
	TSharedRef<SWrapBox> Fire = MakeRow(TEXT("Feuer:"));
	int32 Buttons = 0;
	auto AddIf = [&](const FGameplayTag& Command, const TCHAR* Label)
	{
		if (Available.HasTagExact(Command))
		{
			MakeButton(Fire, Label, Command, FGameplayTag());
			++Buttons;
		}
	};
	AddIf(MilSimTags::Command_Suppress, TEXT("Niederhalten"));
	AddIf(MilSimTags::Command_Neutralize, TEXT("Unterdruecken"));
	AddIf(MilSimTags::Command_Grenade, TEXT("Handgranate"));
	AddIf(MilSimTags::Command_Smoke, TEXT("Nebelgranate"));
	AddIf(MilSimTags::Command_Occupy, TEXT("Gebaeude besetzen"));
	AddIf(MilSimTags::Command_ClearBuilding, TEXT("Gebaeude raeumen"));
	AddIf(MilSimTags::Command_AttachOrg, TEXT("Unterstellen"));
	AddIf(MilSimTags::Command_Tow, TEXT("Anhaengen"));
	AddIf(MilSimTags::Command_LayBridge, TEXT("Bruecke legen"));
	AddIf(MilSimTags::Command_Assembly, TEXT("Bereitstellen"));
	AddIf(MilSimTags::Command_Secure, TEXT("Sichern"));
	AddIf(MilSimTags::Command_Fortify, TEXT("Stellung ausbauen"));	// UT-M8
	AddIf(MilSimTags::Command_Recon, TEXT("Aufklaeren"));	// UT-M11
	AddIf(MilSimTags::Command_Rally, TEXT("Sammeln"));
	AddIf(MilSimTags::Command_Reserve, TEXT("Reserve"));
	AddIf(MilSimTags::Command_Delay, TEXT("Verzoegern"));
	AddIf(MilSimTags::Command_CloseCombat, TEXT("Nahkampf"));
	AddIf(MilSimTags::Command_FireMission, TEXT("Feueranforderung"));
	if (Available.HasTagExact(MilSimTags::Command_FireMission))
	{
		MakeButton(Fire, TEXT("Feuer Nebel"), MilSimTags::Command_FireMission, MilSimTags::Ammo_Smoke); // Z-M2
		++Buttons;
	}
	AddIf(MilSimTags::Command_Resupply, TEXT("Versorgen"));
	AddIf(MilSimTags::Command_Repair, TEXT("Instandsetzen"));
	AddIf(MilSimTags::Command_ClearLane, TEXT("Gasse raeumen"));
	AddIf(MilSimTags::Command_Defuse, TEXT("Entschaerfen"));
	AddIf(MilSimTags::Command_Extinguish, TEXT("Loeschen"));	// KA-M10
	if (Available.HasTagExact(MilSimTags::Command_PlaceIED))
	{
		// Sprengfallen (Z-M6)
		MakeButton(Fire, TEXT("Sprengfalle (Druck)"), MilSimTags::Command_PlaceIED, MilSimTags::IEDTrigger_Pressure);
		MakeButton(Fire, TEXT("Sprengfalle (Annaeherung)"), MilSimTags::Command_PlaceIED, MilSimTags::IEDTrigger_Proximity);
		MakeButton(Fire, TEXT("Sprengfalle (Fern)"), MilSimTags::Command_PlaceIED, MilSimTags::IEDTrigger_Remote);
		Buttons += 3;
	}
	AddIf(MilSimTags::Command_Detonate, TEXT("Zuenden"));
	if (Available.HasTagExact(MilSimTags::Command_LayMines))
	{
		// Minen verlegen (Z-M5): Schuetzenminen nur, wenn das Szenario sie erlaubt
		MakeButton(Fire, TEXT("Panzerminen"), MilSimTags::Command_LayMines, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiTank")));
		++Buttons;
		if (UMilEngineeringSubsystem::AntiPersonnelMinesAllowed(PlayerController->GetWorld()))
		{
			MakeButton(Fire, TEXT("Schuetzenminen"), MilSimTags::Command_LayMines, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiPersonnel")));
			++Buttons;
		}
	}
	if (Available.HasTagExact(MilSimTags::Command_Secondary))
	{
		for (const TPair<FGameplayTag, FString>& Secondary : Secondaries)
		{
			MakeButton(Fire, Secondary.Value, MilSimTags::Command_Secondary, Secondary.Key);
			++Buttons;
		}
	}
	if (Buttons > 0)
	{
		Content->AddSlot().AutoHeight()[Fire];
	}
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
