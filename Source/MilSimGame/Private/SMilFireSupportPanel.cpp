#include "SMilFireSupportPanel.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "MilAirSupportSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilVehicleDefinition.h"

namespace
{
	const FLinearColor FsActiveColor(1.f, 0.8f, 0.2f);
	const FLinearColor FsLabelColor(0.75f, 0.75f, 0.75f);
	const FLinearColor FsTitleColor(1.f, 0.9f, 0.6f);

	TSharedRef<SWrapBox> FsMakeRow(const TCHAR* Label)
	{
		TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(2.f, 2.f));
		Wrap->AddSlot().VAlign(VAlign_Center)
		[
			SNew(SBox).MinDesiredWidth(96.f)
			[
				SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FsLabelColor)
			]
		];
		return Wrap;
	}

	FString FsKm(float Cm)
	{
		return FString::Printf(TEXT("%.1f"), Cm / 100000.f);
	}

	const TCHAR* FsAirStateText(EMilAirMissionState State)
	{
		switch (State)
		{
		case EMilAirMissionState::Approaching:	return TEXT("im Anflug");
		case EMilAirMissionState::OnStation:	return TEXT("ueber dem Gefechtsfeld");
		case EMilAirMissionState::Departing:	return TEXT("Rueckflug");
		case EMilAirMissionState::Finished:		return TEXT("beendet");
		}
		return TEXT("?");
	}
}

void SMilFireSupportPanel::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
	ChildSlot
	[
		SNew(SBox)
		.WidthOverride(560.f)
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
	Gather();
	Signature = BuildSignature();
	Rebuild();
}

void SMilFireSupportPanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (InCurrentTime < NextCheck || !PlayerController.IsValid() || !PlayerController->IsFireSupportPanelOpen())
	{
		return;
	}
	NextCheck = InCurrentTime + 0.25;
	Gather();
	const FString Now = BuildSignature();
	if (Now != Signature)
	{
		Signature = Now;
		Rebuild();
	}
}

void SMilFireSupportPanel::Gather()
{
	Weapons.Reset();
	AirMissions.Reset();
	HiddenWeapons = 0;
	AirHeader.Reset();
	bAirAvailable = false;
	Report.Reset();
	AMilPlayerController* PC = PlayerController.Get();
	UWorld* World = PC ? PC->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	const FGameplayTag Faction = PC->GetSelectionComponent()->GetPlayerFaction();
	const UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
	const UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
	if (Combat)
	{
		TArray<UMilCombatSubsystem::FFireSupportStatus> All;
		Combat->GetAllFireSupport(Faction, All);
		// Laufende Auftraege zuerst, dann feuerbereite, dann der Rest (ausgefallen, ohne Bestand)
		All.StableSort([](const UMilCombatSubsystem::FFireSupportStatus& A, const UMilCombatSubsystem::FFireSupportStatus& B)
		{
			return A.bActive != B.bActive ? A.bActive : A.bReady != B.bReady ? A.bReady : false;
		});
		for (const UMilCombatSubsystem::FFireSupportStatus& Line : All)
		{
			if (Weapons.Num() >= MaxWeaponRows)
			{
				++HiddenWeapons;
				continue;
			}
			FWeaponRow& Row = Weapons.AddDefaulted_GetRef();
			Row.Unit = Line.Unit;
			Row.Vehicle = Line.Vehicle;
			Row.bActive = Line.bActive;
			Row.bReady = Line.bReady;
			Row.bChosen = (Line.Unit.IsValid() && Line.Unit == PC->GetChosenFireUnit()) || (Line.Vehicle.IsValid() && Line.Vehicle == PC->GetChosenFireVehicle());
			FString OrgName;
			if (Orgs)
			{
				const FMilOrgId Org = Line.Unit.IsValid() ? Orgs->GetModel().GetOrgOfUnit(Line.Unit) : Orgs->GetModel().GetOrgOfVehicle(Line.Vehicle);
				if (const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Org))
				{
					OrgName = Node->Name;
				}
			}
			Row.Name = OrgName.IsEmpty() ? Line.Name : FString::Printf(TEXT("%s - %s"), *Line.Name, *OrgName);
			Row.State = FString::Printf(TEXT("%s, %d Schuss, Reichweite %s-%s km"), *Line.State, Line.Ammo, *FsKm(Line.MinRange), *FsKm(Line.MaxRange));
			if (Line.bActive)
			{
				Row.State += FString::Printf(TEXT("\n   Auftrag: %s %d/%d Schuss, Ziel %s km entfernt"), Line.bSmoke ? TEXT("Nebel") : TEXT("Spreng"),
					Line.RoundsFired, Line.RoundsTotal, *FsKm(Line.Distance));
			}
		}
	}
	if (const UMilAirSupportSubsystem* Air = World->GetSubsystem<UMilAirSupportSubsystem>())
	{
		// ND-M7: mehrere Vorraete je Seite (z. B. Eurofighter und Tornado) - je einer pro Zeile; der erste mit
		// Einsaetzen fliegt bei der naechsten Anforderung
		TArray<const FMilAirSupportStock*> Own = Air->GetStocks(Faction);
		if (Own.IsEmpty())
		{
			if (const FMilAirSupportStock* Default = Air->FindStock(Faction))
			{
				Own.Add(Default);
			}
		}
		if (!Own.IsEmpty())
		{
			const FMilAirSupportStock* Next = Air->FindStock(Faction);
			for (const FMilAirSupportStock* Stock : Own)
			{
				const UMilVehicleDefinition* Aircraft = Stock->Aircraft.LoadSynchronous();
				bAirAvailable |= Stock->Missions > 0;
				AirHeader += FString::Printf(TEXT("%s%s%s: %d Einsaetze, Anflug %.0f s, Verweildauer %.0f s"), AirHeader.IsEmpty() ? TEXT("") : TEXT("\n"),
					Own.Num() > 1 && Stock == Next ? TEXT("> ") : TEXT(""),
					Aircraft ? *Aircraft->DisplayName.ToString() : TEXT("Flugzeug"), Stock->Missions, Stock->ApproachSeconds, Stock->StationSeconds);
			}
		}
		else
		{
			AirHeader = TEXT("keine Luftunterstuetzung im Szenario");
		}
		for (const FMilAirMission& Mission : Air->GetMissions())
		{
			if (Mission.Faction != Faction || Mission.State == EMilAirMissionState::Finished)
			{
				continue;
			}
			FAirRow& Row = AirMissions.AddDefaulted_GetRef();
			Row.MissionId = Mission.Id;
			Row.bCanRetarget = Mission.State != EMilAirMissionState::Departing && Mission.RoundsLeft > 0;
			Row.Text = Mission.State == EMilAirMissionState::Approaching
				? FString::Printf(TEXT("Einsatz %d: %s (%.0f s), %d Waffen"), Mission.Id, FsAirStateText(Mission.State), Mission.StateSeconds, Mission.RoundsLeft)
				: Mission.State == EMilAirMissionState::OnStation
				? FString::Printf(TEXT("Einsatz %d: %s, noch %.0f s, %d Waffen"), Mission.Id, FsAirStateText(Mission.State), Mission.StationLeft, Mission.RoundsLeft)
				: FString::Printf(TEXT("Einsatz %d: %s"), Mission.Id, FsAirStateText(Mission.State));
		}
	}
	if (const UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>())
	{
		const UMilCommandSubsystem::FMilPanelReport& Last = Commands->GetLastPanelReport();
		if (Last.Faction == Faction && Last.Time >= 0.0)
		{
			// auf ganze 5 s gerundet, damit das Panel nicht jede Sekunde neu aufgebaut wird
			const int32 Ago = FMath::FloorToInt32((World->GetTimeSeconds() - Last.Time) / 5.0) * 5;
			Report = FString::Printf(TEXT("%s (vor %d s)"), *Last.Text, Ago);
		}
	}
}

FString SMilFireSupportPanel::BuildSignature() const
{
	// Spieltest 2026-11-27 ("Menue J flackert, als ob es staendig neu geladen wird"): Frueher stand hier jeder Text -
	// ein Soldat, der kurz ruckelt ("in Bewegung" <-> "feuerbereit"), ein Countdown oder die Meldungszeit bauten das
	// ganze Panel neu auf (Scrollstand weg, Bild springt). Jetzt nur noch die Struktur; die Texte sind gebunden.
	const AMilPlayerController* PC = PlayerController.Get();
	FString Result = PC ? FString::Printf(TEXT("%d|%d|%s|%d|%d|%d|"), PC->IsFireSupportSmoke() ? 1 : 0, PC->GetFireSupportRounds(),
		*PC->GetArmedCommand().ToString(), PC->GetArmedAirMission(), PC->GetChosenFireUnit().IsValid() ? 1 : 0,
		PC->GetChosenFireVehicle().IsValid() ? 1 : 0) : FString();
	for (const FWeaponRow& Row : Weapons)
	{
		Result += FString::Printf(TEXT("%u/%u%s%s%s|"), Row.Unit.Value, Row.Vehicle.Value, Row.bChosen ? TEXT("*") : TEXT(""),
			Row.bActive ? TEXT("a") : TEXT(""), Row.bReady ? TEXT("r") : TEXT(""));
	}
	Result += FString::Printf(TEXT("%d|%d|"), HiddenWeapons > 0 ? 1 : 0, bAirAvailable ? 1 : 0);
	for (const FAirRow& Row : AirMissions)
	{
		Result += FString::Printf(TEXT("%d%s|"), Row.MissionId, Row.bCanRetarget ? TEXT("+") : TEXT(""));
	}
	return Result + (Report.IsEmpty() ? TEXT("") : TEXT("m"));
}

void SMilFireSupportPanel::Rebuild()
{
	Content->ClearChildren();
	if (!PlayerController.IsValid())
	{
		return;
	}
	Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Feuerunterstuetzung"))).ColorAndOpacity(FsTitleColor)
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SButton)
			.Text(FText::FromString(TEXT("Schliessen [J]")))
			.OnClicked_Lambda([this]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->ToggleFireSupportPanel();
				}
				return FReply::Handled();
			})
		]
	];
	AddControlRows();
	AddWeaponRows();
	AddAirRows();
	if (!Report.IsEmpty())
	{
		Content->AddSlot().AutoHeight().Padding(0, 6, 0, 0)
		[
			SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("Letzte Meldung: %s"), *Report)); })
			.ColorAndOpacity(FsLabelColor).AutoWrapText(true)
		];
	}
}

void SMilFireSupportPanel::AddControlRows()
{
	AMilPlayerController* PC = PlayerController.Get();
	// Munition
	TSharedRef<SWrapBox> Ammo = FsMakeRow(TEXT("Munition:"));
	for (const bool bSmoke : { false, true })
	{
		Ammo->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(bSmoke ? TEXT("Nebel") : TEXT("Spreng")))
			.ButtonColorAndOpacity(PC->IsFireSupportSmoke() == bSmoke ? FsActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, bSmoke]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->SetFireSupportSmoke(bSmoke);
				}
				return FReply::Handled();
			})
		];
	}
	Content->AddSlot().AutoHeight()[Ammo];
	// Schuss je Rohr (0 = Vorgabe der Waffe)
	TSharedRef<SWrapBox> Rounds = FsMakeRow(TEXT("Schuss je Rohr:"));
	for (const int32 Count : { 0, 1, 3, 6, 12 })
	{
		Rounds->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Count == 0 ? FString(TEXT("Vorgabe")) : FString::FromInt(Count)))
			.ButtonColorAndOpacity(PC->GetFireSupportRounds() == Count ? FsActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, Count]()
			{
				if (PlayerController.IsValid())
				{
					PlayerController->SetFireSupportRounds(Count);
				}
				return FReply::Handled();
			})
		];
	}
	Content->AddSlot().AutoHeight()[Rounds];
	// Ziel waehlen
	const bool bArmed = PC->GetArmedCommand() == MilSimTags::Command_FireSupport;
	const bool bAuto = !PC->GetChosenFireUnit().IsValid() && !PC->GetChosenFireVehicle().IsValid();
	TSharedRef<SWrapBox> Fire = FsMakeRow(TEXT("Steilfeuer:"));
	Fire->AddSlot()
	[
		SNew(SButton)
		.Text(FText::FromString(TEXT("automatisch")))
		.ToolTipText(FText::FromString(TEXT("naechste freie Waffe mit dem Ziel in Reichweite (mit ihrer Batterie)")))
		.ButtonColorAndOpacity(bAuto ? FsActiveColor : FLinearColor::White)
		.OnClicked_Lambda([this]()
		{
			if (PlayerController.IsValid())
			{
				PlayerController->SelectFireSupport(FMilUnitId(), FMilVehicleId());
			}
			return FReply::Handled();
		})
	];
	Fire->AddSlot()
	[
		SNew(SButton)
		.Text(FText::FromString(bArmed ? TEXT("Ziel: Rechtsklick (Shift: weitere)") : TEXT("Feuer anfordern")))
		.ToolTipText(FText::FromString(TEXT("Ziel mit Rechtsklick im Gelaende; Shift haelt die Anforderung fuer weitere Ziele scharf")))
		.ButtonColorAndOpacity(bArmed ? FsActiveColor : FLinearColor::White)
		.OnClicked_Lambda([this, bArmed]()
		{
			if (PlayerController.IsValid())
			{
				if (bArmed)
				{
					PlayerController->CancelArmedCommand();
				}
				else
				{
					PlayerController->ArmFireSupport();
				}
			}
			return FReply::Handled();
		})
	];
	Content->AddSlot().AutoHeight().Padding(0, 0, 0, 4)[Fire];
}

void SMilFireSupportPanel::AddWeaponRows()
{
	Content->AddSlot().AutoHeight().Padding(0, 4, 0, 2)
	[
		SNew(STextBlock)
		.Text_Lambda([this]()
		{
			return FText::FromString(Weapons.IsEmpty() ? FString(TEXT("Keine Steilfeuerwaffen auf der eigenen Seite."))
				: FString::Printf(TEXT("Waffen (%d) - Klick waehlt die Waffe, erneuter Klick wieder automatisch:"), Weapons.Num() + HiddenWeapons));
		})
		.ColorAndOpacity(FsTitleColor)
	];
	TSharedRef<SVerticalBox> List = SNew(SVerticalBox);
	for (int32 RowIndex = 0; RowIndex < Weapons.Num(); ++RowIndex)
	{
		const FWeaponRow& Row = Weapons[RowIndex];
		const FMilUnitId Unit = Row.Unit;
		const FMilVehicleId Vehicle = Row.Vehicle;
		const bool bChosen = Row.bChosen;
		const FLinearColor TextColor = !Row.bReady ? FLinearColor(0.6f, 0.6f, 0.6f) : Row.bActive ? FLinearColor(1.f, 0.7f, 0.4f) : FLinearColor::White;
		TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SButton)
				.ButtonColorAndOpacity(bChosen ? FsActiveColor : FLinearColor(0.35f, 0.35f, 0.35f))
				.OnClicked_Lambda([this, Unit, Vehicle, bChosen]()
				{
					if (PlayerController.IsValid())
					{
						PlayerController->SelectFireSupport(bChosen ? FMilUnitId() : Unit, bChosen ? FMilVehicleId() : Vehicle);
					}
					return FReply::Handled();
				})
				[
					SNew(STextBlock)
					.Text_Lambda([this, RowIndex]()
					{
						return Weapons.IsValidIndex(RowIndex) ? FText::FromString(Weapons[RowIndex].Name + TEXT("\n   ") + Weapons[RowIndex].State) : FText::GetEmpty();
					})
					.ColorAndOpacity(TextColor)
					.AutoWrapText(true)
				]
			];
		if (Row.bActive)
		{
			Line->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(4, 0, 0, 0)
			[
				SNew(SButton)
				.Text(FText::FromString(TEXT("Feuer einstellen")))
				.OnClicked_Lambda([this, Unit, Vehicle]()
				{
					if (PlayerController.IsValid())
					{
						PlayerController->SubmitCeaseFire(Unit, Vehicle);
					}
					return FReply::Handled();
				})
			];
		}
		List->AddSlot().AutoHeight().Padding(0, 1)[Line];
	}
	if (HiddenWeapons > 0)
	{
		List->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("... und %d weitere"), HiddenWeapons)); })
			.ColorAndOpacity(FsLabelColor)
		];
	}
	Content->AddSlot().AutoHeight()
	[
		SNew(SBox)
		.MaxDesiredHeight(380.f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				List
			]
		]
	];
}

void SMilFireSupportPanel::AddAirRows()
{
	AMilPlayerController* PC = PlayerController.Get();
	Content->AddSlot().AutoHeight().Padding(0, 6, 0, 2)
	[
		SNew(STextBlock).Text_Lambda([this]() { return FText::FromString(FString::Printf(TEXT("Luftunterstuetzung: %s"), *AirHeader)); })
		.ColorAndOpacity(FsTitleColor).AutoWrapText(true)
	];
	const bool bArmedNew = PC->GetArmedCommand() == MilSimTags::Command_AirStrike && PC->GetArmedAirMission() == INDEX_NONE;
	if (bAirAvailable)
	{
		TSharedRef<SWrapBox> Row = FsMakeRow(TEXT("Einsatz:"));
		Row->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(bArmedNew ? TEXT("Ziel: Rechtsklick") : TEXT("Luftunterstuetzung anfordern")))
			.ButtonColorAndOpacity(bArmedNew ? FsActiveColor : FLinearColor::White)
			.OnClicked_Lambda([this, bArmedNew]()
			{
				if (PlayerController.IsValid())
				{
					if (bArmedNew)
					{
						PlayerController->CancelArmedCommand();
					}
					else
					{
						PlayerController->ArmAirStrike();
					}
				}
				return FReply::Handled();
			})
		];
		Content->AddSlot().AutoHeight()[Row];
	}
	for (int32 MissionIndex = 0; MissionIndex < AirMissions.Num(); ++MissionIndex)
	{
		const FAirRow& Mission = AirMissions[MissionIndex];
		const int32 Id = Mission.MissionId;
		const bool bArmed = PC->GetArmedCommand() == MilSimTags::Command_AirStrike && PC->GetArmedAirMission() == Id;
		TSharedRef<SHorizontalBox> Line = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Text_Lambda([this, MissionIndex]()
				{
					return AirMissions.IsValidIndex(MissionIndex) ? FText::FromString(AirMissions[MissionIndex].Text) : FText::GetEmpty();
				}).ColorAndOpacity(FLinearColor::White)
			];
		if (Mission.bCanRetarget)
		{
			Line->AddSlot().AutoWidth().Padding(4, 0, 0, 0)
			[
				SNew(SButton)
				.Text(FText::FromString(bArmed ? TEXT("Ziel: Rechtsklick") : TEXT("Neues Ziel")))
				.ButtonColorAndOpacity(bArmed ? FsActiveColor : FLinearColor::White)
				.OnClicked_Lambda([this, Id, bArmed]()
				{
					if (PlayerController.IsValid())
					{
						if (bArmed)
						{
							PlayerController->CancelArmedCommand();
						}
						else
						{
							PlayerController->ArmAirStrike(Id);
						}
					}
					return FReply::Handled();
				})
			];
		}
		Content->AddSlot().AutoHeight().Padding(0, 1)[Line];
	}
}
