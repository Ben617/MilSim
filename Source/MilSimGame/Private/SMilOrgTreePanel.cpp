#include "SMilOrgTreePanel.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Framework/Application/SlateApplication.h"
#include "MilSimProfiling.h"
#include "MilOrderSubsystem.h"
#include "MilContextCommand.h"
#include "MilMoraleSubsystem.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "MilCombatSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "MilSimSettings.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilPerceptionSubsystem.h"
#include "Widgets/Views/STableRow.h"
#include "MilCommandSubsystem.h"
#include "MilEchelonDefinition.h"
#include "MilFormationDefinition.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilPlayerController.h"
#include "MilSelectionComponent.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilLogisticsSubsystem.h"
#include "MilPosture.h"

#define LOCTEXT_NAMESPACE "MilOrgTreePanel"

namespace
{
	FText CommandDisplayName(const FGameplayTag& Type)
	{
		if (Type == MilSimTags::Command_Move) { return LOCTEXT("CmdMove", "Bewegen"); }
		if (Type == MilSimTags::Command_MoveFast) { return LOCTEXT("CmdMoveFast", "Schnell bewegen"); }
		if (Type == MilSimTags::Command_Stop) { return LOCTEXT("CmdStop", "Halt"); }
		if (Type.IsValid() && FString(MilSim::Context::DisplayName(Type)) != TEXT("?")) { return FText::FromString(MilSim::Context::DisplayName(Type)); }
		return Type.IsValid() ? FText::FromName(Type.GetTagName()) : LOCTEXT("CmdNone", "kein Auftrag");
	}

	FString OrderStatusDisplay(const FMilOrder& Order)
	{
		const TCHAR* Status = TEXT("?");
		switch (Order.Status)
		{
		case EMilOrderStatus::Pending: Status = TEXT("wartet"); break;
		case EMilOrderStatus::Active: Status = TEXT("aktiv"); break;
		case EMilOrderStatus::Succeeded: Status = TEXT("erfuellt"); break;
		case EMilOrderStatus::Failed: Status = TEXT("fehlgeschlagen"); break;
		case EMilOrderStatus::Aborted: Status = TEXT("abgebrochen"); break;
		}
		FString Result;
		if (Order.Result.IsValid())
		{
			const FString Name = Order.Result.ToString();
			int32 Dot;
			Result = FString::Printf(TEXT(" (%s)"), Name.FindLastChar(TEXT('.'), Dot) ? *Name.Mid(Dot + 1) : *Name);
		}
		return FString::Printf(TEXT("%s%s, %.0f s, %d/%d Einheiten"), Status, *Result, Order.ElapsedSeconds,
			Order.IsFinished() ? Order.Arrived : Order.RemainingUnits.Num(), Order.Units.Num());
	}

	FText ConditionDisplayName(const FGameplayTag& Condition)
	{
		if (Condition == MilSimTags::Condition_Healthy) { return LOCTEXT("CondHealthy", "einsatzfaehig"); }
		if (Condition == MilSimTags::Condition_Wounded) { return LOCTEXT("CondWounded", "verwundet"); }
		if (Condition == MilSimTags::Condition_Incapacitated) { return LOCTEXT("CondIncap", "kampfunfaehig"); }
		if (Condition == MilSimTags::Condition_Dead) { return LOCTEXT("CondDead", "gefallen"); }
		if (Condition == MilSimTags::Condition_Captured) { return LOCTEXT("CondCaptured", "gefangen"); }
		return FText::FromName(Condition.GetTagName());
	}

	FText PostureDisplayName(const FGameplayTag& Posture)
	{
		if (Posture == MilSimTags::Posture_Standing) { return LOCTEXT("PostStand", "stehend"); }
		if (Posture == MilSimTags::Posture_Kneeling) { return LOCTEXT("PostKneel", "kniend"); }
		if (Posture == MilSimTags::Posture_Prone) { return LOCTEXT("PostProne", "liegend"); }
		return FText::FromName(Posture.GetTagName());
	}

	FText StateDisplayName(const FGameplayTag& State)
	{
		if (State == MilSimTags::UnitState_Idle) { return LOCTEXT("StateIdle", "bereit"); }
		if (State == MilSimTags::UnitState_Moving) { return LOCTEXT("StateMoving", "in Bewegung"); }
		return FText::FromName(State.GetTagName());
	}

	FString LastTagSegment(const FGameplayTag& Tag)
	{
		FString Name = Tag.ToString();
		int32 Dot;
		return Name.FindLastChar(TEXT('.'), Dot) ? Name.RightChop(Dot + 1) : Name;
	}
}

void SMilOrgTreePanel::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;

	ChildSlot
	[
		SNew(SBox)
		.WidthOverride(420.f)
		.HeightOverride(620.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.65f))
			.Padding(8.f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 2, 0)
					[
						BuildTabButton(0, TEXT("Verbaende"))
					]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0)
					[
						BuildTabButton(1, TEXT("Fahrzeuge"))
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("Title", "[Tab] ein/aus"))
						.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					// Statistik und Leistungswerte einklappbar (K-M4); Befehle stehen in der Leiste unten
					SNew(SExpandableArea)
					.AreaTitle(FText::FromString(TEXT("Debug-Werte")))
					.InitiallyCollapsed(true)
					.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.f))
					.BodyContent()
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[
							SNew(STextBlock)
							.Text(this, &SMilOrgTreePanel::GetCombatStatsText)
							.ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.6f))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock)
							.Text(this, &SMilOrgTreePanel::GetPerfStatsText)
							.ColorAndOpacity(FLinearColor(0.6f, 0.9f, 0.9f))
						]
					]
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SNew(SWidgetSwitcher)
					.WidgetIndex_Lambda([this]() { return ActiveTab; })
					+ SWidgetSwitcher::Slot()
					[
						SAssignNew(TreeView, STreeView<TSharedPtr<FMilOrgTreeItem>>)
						.TreeItemsSource(&RootItems)
						.SelectionMode(ESelectionMode::Single)
						.OnGenerateRow(this, &SMilOrgTreePanel::GenerateRow)
						.OnGetChildren(this, &SMilOrgTreePanel::GetTreeChildren)
						.OnSelectionChanged(this, &SMilOrgTreePanel::OnTreeSelectionChanged)
						.OnMouseButtonDoubleClick(this, &SMilOrgTreePanel::OnTreeDoubleClick)
					]
					+ SWidgetSwitcher::Slot()
					[
						BuildVehicleTab()
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
				[
					SNew(STextBlock)
					.Text(this, &SMilOrgTreePanel::GetDepotText)
					.ColorAndOpacity(FLinearColor(0.75f, 0.9f, 0.75f))
					.AutoWrapText(true)
					.Visibility_Lambda([this]() { return GetDepotText().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
				[
					SNew(STextBlock)
					.Text(this, &SMilOrgTreePanel::GetDetailsText)
					.ColorAndOpacity(FLinearColor::White)
					.AutoWrapText(true)
				]
			]
		]
	];

	if (UWorld* World = GetWorld())
	{
		if (UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>())
		{
			HierarchyChangedHandle = Orgs->OnHierarchyChanged.AddSP(this, &SMilOrgTreePanel::MarkTreeDirty);
			OrgLayoutChangedHandle = Orgs->OnOrgLayoutChanged.AddSP(this, &SMilOrgTreePanel::MarkTreeDirtyForOrg);
		}
	}
	RebuildTree();
}

SMilOrgTreePanel::~SMilOrgTreePanel()
{
	if (UWorld* World = GetWorld())
	{
		if (UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>())
		{
			Orgs->OnHierarchyChanged.Remove(HierarchyChangedHandle);
			Orgs->OnOrgLayoutChanged.Remove(OrgLayoutChangedHandle);
		}
	}
}

UWorld* SMilOrgTreePanel::GetWorld() const
{
	return PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
}

TSharedPtr<FMilOrgTreeItem> SMilOrgTreePanel::BuildItem(FMilOrgId Org) const
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	TSharedPtr<FMilOrgTreeItem> Item = MakeShared<FMilOrgTreeItem>();
	Item->Org = Org;
	if (const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Org))
	{
		for (const FMilOrgId Child : Node->Children)
		{
			Item->Children.Add(BuildItem(Child));
		}
	}
	return Item;
}

void SMilOrgTreePanel::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (bTreeDirty)
	{
		RebuildTree();
	}
	// Fahrzeugbaum (K-M5): nur sichtbar aktualisiert, zweimal je Sekunde
	if (ActiveTab == 1 && InCurrentTime >= NextVehicleRefresh)
	{
		NextVehicleRefresh = InCurrentTime + 0.5;
		RefreshVehicleTree();
	}
}

void SMilOrgTreePanel::RebuildTree()
{
	bTreeDirty = false;
	RootItems.Reset();
	UWorld* World = GetWorld();
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (Orgs)
	{
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			RootItems.Add(BuildItem(Root));
		}
	}
	if (TreeView.IsValid())
	{
		TreeView->RequestTreeRefresh();
		for (const TSharedPtr<FMilOrgTreeItem>& Item : RootItems)
		{
			ExpandRecursive(Item);
		}
	}
}

void SMilOrgTreePanel::ExpandRecursive(const TSharedPtr<FMilOrgTreeItem>& Item)
{
	TreeView->SetItemExpansion(Item, true);
	for (const TSharedPtr<FMilOrgTreeItem>& Child : Item->Children)
	{
		ExpandRecursive(Child);
	}
}

TSharedRef<ITableRow> SMilOrgTreePanel::GenerateRow(TSharedPtr<FMilOrgTreeItem> Item, const TSharedRef<STableViewBase>& OwnerTable)
{
	const FMilOrgId Org = Item->Org;
	return SNew(STableRow<TSharedPtr<FMilOrgTreeItem>>, OwnerTable)
	[
		SNew(STextBlock)
		.Text(this, &SMilOrgTreePanel::GetRowText, Org)
		.ColorAndOpacity(this, &SMilOrgTreePanel::GetRowColor, Org)
	];
}

void SMilOrgTreePanel::GetTreeChildren(TSharedPtr<FMilOrgTreeItem> Item, TArray<TSharedPtr<FMilOrgTreeItem>>& OutChildren)
{
	OutChildren = Item->Children;
}

void SMilOrgTreePanel::OnTreeDoubleClick(TSharedPtr<FMilOrgTreeItem> Item)
{
	// Doppelklick im Baum: Verband waehlen und die Kamera dorthin springen lassen
	if (Item.IsValid() && PlayerController.IsValid())
	{
		if (UMilSelectionComponent* Selection = PlayerController->GetSelectionComponent())
		{
			Selection->SelectOrganization(Item->Org, EMilSelectionMode::Replace);
		}
		PlayerController->FocusCameraOnSelection();
	}
}

void SMilOrgTreePanel::OnTreeSelectionChanged(TSharedPtr<FMilOrgTreeItem> Item, ESelectInfo::Type SelectInfo)
{
	if (!Item.IsValid() || SelectInfo == ESelectInfo::Direct || !PlayerController.IsValid())
	{
		return;
	}
	if (UMilSelectionComponent* Selection = PlayerController->GetSelectionComponent())
	{
		Selection->SelectOrganization(Item->Org, EMilSelectionMode::Replace);
	}
	// Baumauswahl nur als Klickziel verwenden; Hervorhebung erfolgt ueber die Zeilenfarbe
	TreeView->ClearSelection();
}

FText SMilOrgTreePanel::GetRowText(FMilOrgId Org) const
{
	UWorld* World = GetWorld();
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	const FMilOrgNode* Node = Orgs ? Orgs->GetModel().FindOrg(Org) : nullptr;
	if (!Node)
	{
		return FText::GetEmpty();
	}

	const UMilEchelonDefinition* Echelon = Orgs->FindEchelonDefinition(Node->Echelon);
	const FString EchelonName = Echelon && !Echelon->ShortName.IsEmpty() ? Echelon->ShortName.ToString() : LastTagSegment(Node->Echelon);

	TArray<FMilUnitId> Units;
	Orgs->GetModel().CollectUnitsRecursive(Org, Units);

	// Ist/Soll (E-M1)
	const UMilUnitSubsystem* UnitSys = World->GetSubsystem<UMilUnitSubsystem>();
	const UMilUnitSubsystem::FStrength Strength = UnitSys ? UnitSys->ComputeStrength(Units) : UMilUnitSubsystem::FStrength();
	FString Text = FString::Printf(TEXT("%s  [%s, %s]  %d/%d Soldaten"), *Node->Name, *EchelonName, *LastTagSegment(Node->Faction), Strength.Active, Strength.Target);
	TArray<FMilVehicleId> OrgVehicles;
	Orgs->GetModel().CollectVehiclesRecursive(Org, OrgVehicles);
	if (!OrgVehicles.IsEmpty())
	{
		Text += FString::Printf(TEXT(", %d Fahrzeuge"), OrgVehicles.Num());
	}
	if (Node->bIndependent)
	{
		Text += TEXT("  [selbststaendig]");
	}
	Text += Node->Commander.IsValid() ? FString::Printf(TEXT("  Fuehrer %s"), *Node->Commander.ToString()) : FString(TEXT("  ohne Fuehrer"));
	if (const UMilFormationSubsystem* Formations = World->GetSubsystem<UMilFormationSubsystem>())
	{
		const UMilFormationDefinition* Formation = Formations->FindDefinition(Formations->GetEffectiveFormationTag(Org));
		Text += FString::Printf(TEXT("  {%s}"), Formation ? *Formation->DisplayName.ToString() : TEXT("-"));
	}
	// Einsatzregel des Verbandes (K-M3): eigene oder uebernommen
	{
		const FGameplayTag Setting = GetDefault<UMilSimSettings>()->DefaultROE;
		const FGameplayTag Effective = Orgs->GetModel().ResolveROE(Org, Setting.IsValid() ? Setting : MilSimTags::ROE_FireAtWill.GetTag());
		Text += FString::Printf(TEXT("  %s%s"), Effective == MilSimTags::ROE_HoldFire ? TEXT("Feuer halten") : TEXT("Feuer frei"),
			Node->ROE.IsValid() ? TEXT(" (eigene)") : TEXT(""));
	}
	// Versorgungslage (P6-M4): Munition/Kraftstoff, Warnung unter der Bedarfsschwelle; laufender Versorgungsauftrag
	if (const UMilLogisticsSubsystem* Logistics = World->GetSubsystem<UMilLogisticsSubsystem>())
	{
		const FMilOrgSupplyStatus Supply = Logistics->GetOrgSupplyStatus(Org);
		Text += FString::Printf(TEXT("  Mun %.0f %%%s"), Supply.AmmoFraction * 100.f, Supply.bNeedsAmmo ? TEXT("!") : TEXT(""));
		if (!OrgVehicles.IsEmpty())
		{
			Text += FString::Printf(TEXT(" Kst %.0f %%%s"), Supply.FuelFraction * 100.f, Supply.bNeedsFuel ? TEXT("!") : TEXT(""));
		}
		if (Supply.DamagedVehicles > 0)
		{
			Text += FString::Printf(TEXT(" %d beschaedigt"), Supply.DamagedVehicles);
		}
		if (const EMilResupplyPhase Phase = Logistics->GetResupplyPhase(Org); Phase != EMilResupplyPhase::None)
		{
			Text += FString::Printf(TEXT("  [Versorgen: %s]"), LexToString(Phase));
		}
	}
	EMilOrgAIState AIState;
	if (const UMilOrgAISubsystem* AI = World->GetSubsystem<UMilOrgAISubsystem>(); AI && AI->GetOrgState(Org, AIState))
	{
		Text += FString::Printf(TEXT("  KI: %s"), LexToString(AIState));
	}
	if (Node->CurrentCommand.IsValid())
	{
		const UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		Text += FString::Printf(TEXT("  -> %s"), *CommandDisplayName(Commands ? Commands->GetActiveCommandType(Node->CurrentCommand) : FGameplayTag()).ToString());
	}
	return FText::FromString(Text);
}

FLinearColor SMilOrgTreePanel::StrengthColor(TConstArrayView<FMilUnitId> Units) const
{
	// Ampel nach Ist/Soll (E-M1): gruen >= 75 %, gelb >= 50 %, rot darunter
	const UWorld* World = GetWorld();
	const UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	if (!UnitSys || Units.IsEmpty())
	{
		return FLinearColor::White;
	}
	const float Fraction = UnitSys->ComputeStrength(Units).Fraction();
	return Fraction >= 0.75f ? FLinearColor(0.85f, 1.f, 0.85f) : Fraction >= 0.5f ? FLinearColor(1.f, 0.9f, 0.4f) : FLinearColor(1.f, 0.45f, 0.4f);
}

FSlateColor SMilOrgTreePanel::GetRowColor(FMilOrgId Org) const
{
	UWorld* World = GetWorld();
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	const UMilSelectionComponent* Selection = PlayerController.IsValid() ? PlayerController->GetSelectionComponent() : nullptr;
	if (!Orgs || !Selection || Selection->GetSelection().IsEmpty())
	{
		TArray<FMilUnitId> All;
		if (Orgs) { Orgs->GetModel().CollectUnitsRecursive(Org, All); }
		return StrengthColor(All);
	}
	TArray<FMilUnitId> Units;
	Orgs->GetModel().CollectUnitsRecursive(Org, Units);
	int32 Selected = 0;
	for (const FMilUnitId Unit : Units)
	{
		Selected += Selection->GetSelection().Contains(Unit) ? 1 : 0;
	}
	if (Selected == 0 || Units.IsEmpty())
	{
		return StrengthColor(Units);
	}
	return Selected == Units.Num() ? FLinearColor(0.3f, 1.f, 0.4f) : FLinearColor(0.8f, 0.9f, 0.5f);
}

FText SMilOrgTreePanel::GetDetailsText() const
{
	UWorld* World = GetWorld();
	const UMilSelectionComponent* Selection = PlayerController.IsValid() ? PlayerController->GetSelectionComponent() : nullptr;
	const UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
	if (!Selection || !Units || !Orgs)
	{
		return FText::GetEmpty();
	}

	const TArray<FMilUnitId>& Selected = Selection->GetSelection().GetUnits();
	// Fahrzeuge (P5-M2): Typ, Gruppe, Besatzung, Kraftstoff, Bereiche, Munition
	FString VehicleText;
	if (const UMilVehicleSubsystem* Vehicles = World->GetSubsystem<UMilVehicleSubsystem>())
	{
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		int32 Shown = 0;
		for (const FMilVehicleId Vehicle : Selection->GetSelectedVehicles())
		{
			const int32 Index = VStore.IndexOf(Vehicle);
			if (Index == INDEX_NONE || ++Shown > 4)
			{
				continue;
			}
			const UMilVehicleDefinition* Def = VStore.GetDefinitions()[Index];
			const FMilVehicleRuntime& Runtime = VStore.GetRuntimes()[Index];
			const FMilVehicleState& State = VStore.GetStates()[Index];
			VehicleText += FString::Printf(TEXT("%s %s  (%s)  Besatzung %d/%d  Kraftstoff %.0f/%.0f l%s\n"), *Def->DisplayName.ToString(), *Vehicle.ToString(),
				*Orgs->GetOrgPath(VStore.GetIdentities()[Index].Org), VStore.CountOccupants(Vehicle), Def->Seats.Num(), State.Fuel, Def->Fuel.Capacity,
				State.bDestroyed ? TEXT("  ZERSTOERT") : TEXT(""));
			FString Zones;
			for (int32 z = 0; z < Def->Zones.Num() && z < Runtime.ZoneHealth.Num(); ++z)
			{
				Zones += FString::Printf(TEXT("%s %.0f%%  "), *LastTagSegment(Def->Zones[z].Zone), 100.f * Runtime.ZoneHealth[z] / FMath::Max(1.f, Def->Zones[z].MaxHealth));
			}
			VehicleText += TEXT("   ") + Zones + TEXT("\n");
			FString Crew;
			for (int32 s = 0; s < Def->Seats.Num() && s < Runtime.Seats.Num(); ++s)
			{
				Crew += FString::Printf(TEXT("%s: %s  "), *Def->Seats[s].DisplayName.ToString(), Runtime.Seats[s].IsValid() ? *Runtime.Seats[s].ToString() : TEXT("-"));
			}
			VehicleText += TEXT("   ") + Crew + TEXT("\n");
			for (int32 s = 0; s < Def->WeaponStations.Num() && s < Runtime.Stations.Num(); ++s)
			{
				FString Ammo;
				for (int32 a = 0; a < Def->WeaponStations[s].Ammo.Num() && a < Runtime.Stations[s].Rounds.Num(); ++a)
				{
					const UMilAmmoDefinition* AmmoDef = Def->WeaponStations[s].Ammo[a].Ammo;
					Ammo += FString::Printf(TEXT("%s %d  "), AmmoDef ? *AmmoDef->DisplayName.ToString() : TEXT("?"), Runtime.Stations[s].Rounds[a]);
				}
				VehicleText += FString::Printf(TEXT("   %s: %s\n"), *Def->WeaponStations[s].DisplayName.ToString(), *Ammo);
			}
		}
	}
	if (Selected.IsEmpty() && !VehicleText.IsEmpty())
	{
		return FText::FromString(VehicleText);
	}
	if (Selected.IsEmpty())
	{
		return LOCTEXT("NoSelection", "Keine Auswahl.\nLinksklick/Rahmen: auswaehlen, Klick im Baum: Verband auswaehlen.");
	}

	const FMilUnitStore& Store = Units->GetStore();
	int32 Own = 0, Moving = 0, OwnDown = 0;
	for (const FMilUnitId Unit : Selected)
	{
		const FMilUnitIdentity* Identity = Store.FindIdentity(Unit);
		const FMilUnitOrderState* Order = Store.FindOrderState(Unit);
		const bool bOwn = Identity && Identity->Faction == Selection->GetPlayerFaction();
		Own += bOwn && Store.CanAct(Unit) ? 1 : 0;
		OwnDown += bOwn && !Store.CanAct(Unit) ? 1 : 0;	// eigene, aber ausgefallen (S4-6)
		Moving += Order && Order->State == MilSimTags::UnitState_Moving ? 1 : 0;
	}

	FString Text;
	if (Selected.Num() == 1)
	{
		const FMilUnitId Unit = Selected[0];
		const FMilUnitIdentity* Identity = Store.FindIdentity(Unit);
		const FMilUnitOrderState* Order = Store.FindOrderState(Unit);
		if (!Identity || !Order)
		{
			return FText::GetEmpty();
		}
		Text = FString::Printf(TEXT("Einheit %s (%s)\nRolle: %s\nVerband: %s\nAuftrag: %s\nZustand: %s"),
			*Unit.ToString(), *Identity->DefinitionId.PrimaryAssetName.ToString(), *LastTagSegment(Identity->Role),
			*Orgs->GetOrgPath(Orgs->GetModel().GetOrgOfUnit(Unit)),
			*CommandDisplayName(Order->CommandType).ToString(), *StateDisplayName(Order->State).ToString());
		if (const FMilUnitHealth* Health = Store.FindHealth(Unit))
		{
			Text += FString::Printf(TEXT("\nGesundheit: %s (%.0f/%.0f)"), *ConditionDisplayName(Health->Condition).ToString(), Health->Health, Health->MaxHealth);
		}
		// Erfahrung und Handgranaten (N-M1/N-M4)
		const FString Experience = Units->GetExperienceName(Unit);
		if (!Experience.IsEmpty())
		{
			Text += FString::Printf(TEXT("\nErfahrung: %s (%.0f Punkte)"), *Experience, Store.FindExperience(Unit)->Points);
		}
		if (const FMilUnitCombat* Combat = Store.FindCombat(Unit))
		{
			Text += FString::Printf(TEXT("\nHandgranaten: %d%s"), Combat->Grenades, Combat->CloseCombatTarget.IsValid() ? TEXT(" - im Nahkampf") : TEXT(""));
		}
		if (const FMilUnitCombat* Combat = Store.FindCombat(Unit))
		{
			Text += FString::Printf(TEXT("\nFeuer: %s%s"), Combat->ROE == MilSimTags::ROE_HoldFire ? TEXT("halten") : TEXT("frei"),
				Combat->Target.IsValid() ? *FString::Printf(TEXT(" - Ziel %s%s"), *Combat->Target.ToString(), Combat->OrderedTarget == Combat->Target ? TEXT(" (befohlen)") : TEXT("")) : TEXT(""));
		}
		if (const FMilUnitMorale* Morale = Store.FindMorale(Unit))
		{
			Text += FString::Printf(TEXT("\nMoral: %.0f %%, Unterdrueckung: %.0f %%%s"), Morale->Morale * 100.f, Morale->Suppression * 100.f,
				Morale->bBroken ? TEXT(" - GEBROCHEN") : Morale->bSuppressedProne ? TEXT(" - niedergehalten") : TEXT(""));
		}
		if (const FMilUnitPosture* Posture = Store.FindPosture(Unit))
		{
			Text += Posture->IsTransitioning()
				? FString::Printf(TEXT("\nHaltung: %s -> %s (%.1f s)"), *PostureDisplayName(Posture->Current).ToString(), *PostureDisplayName(Posture->Target).ToString(), Posture->TransitionRemaining)
				: FString::Printf(TEXT("\nHaltung: %s"), *PostureDisplayName(Posture->Current).ToString());
		}
		if (const FMilUnitWeaponState* Weapon = Store.FindWeaponState(Unit); Weapon && Weapon->bHasWeapon)
		{
			Text += FString::Printf(TEXT("\nMunition: %d im Magazin, %d Ersatzmagazine, %d gesamt%s"),
				Weapon->RoundsLoaded(), MilSim::Weapons::SpareMagazines(*Weapon), MilSim::Weapons::TotalRounds(*Weapon),
				Weapon->IsReloading() ? TEXT(" - laedt nach") : TEXT(""));
		}
	}
	else
	{
		int32 Wounded = 0, Down = 0, Rounds = 0;
		for (const FMilUnitId Unit : Selected)
		{
			if (const FMilUnitHealth* Health = Store.FindHealth(Unit))
			{
				Wounded += Health->Condition == MilSimTags::Condition_Wounded ? 1 : 0;
				Down += MilSim::Health::CanAct(*Health) ? 0 : 1;
			}
			if (const FMilUnitWeaponState* Weapon = Store.FindWeaponState(Unit))
			{
				Rounds += MilSim::Weapons::TotalRounds(*Weapon);
			}
		}
		Text = FString::Printf(TEXT("%d Einheiten ausgewaehlt (%d in Bewegung)\nVerwundet: %d, ausgefallen: %d\nMunition gesamt: %d Schuss"),
			Selected.Num(), Moving, Wounded, Down, Rounds);
		// Erfahrung: Anzahl je Stufe (N-M1)
		TMap<FString, int32> ByLevel;
		TArray<FString> Order;
		for (const FMilUnitId Unit : Selected)
		{
			const FString Name = Units->GetExperienceName(Unit);
			if (!Name.IsEmpty() && Store.CanAct(Unit))
			{
				if (!ByLevel.Contains(Name)) { Order.Add(Name); }
				ByLevel.FindOrAdd(Name)++;
			}
		}
		if (!Order.IsEmpty())
		{
			Text += TEXT("\nErfahrung:");
			for (const FString& Name : Order)
			{
				Text += FString::Printf(TEXT(" %s %d"), *Name, ByLevel[Name]);
			}
		}
	}

	// Auftrag des obersten vollstaendig ausgewaehlten Verbandes (laufend oder zuletzt beendet)
	TArray<FMilOrgId> TopOrgs;
	Orgs->GetModel().FindTopOrgsFullyCovered(Selected, TopOrgs);
	// Staerke Soll/Ist (E-M1)
	if (!TopOrgs.IsEmpty())
	{
		TArray<FMilUnitId> OrgUnits;
		for (const FMilOrgId Top : TopOrgs) { Orgs->GetModel().CollectUnitsRecursive(Top, OrgUnits); }
		const UMilUnitSubsystem::FStrength S = Units->ComputeStrength(OrgUnits);
		Text += FString::Printf(TEXT("\nStaerke: Ist %d / Soll %d (%.0f %%) - verwundet %d, kampfunfaehig %d, gefallen %d, gefangen %d"),
			S.Active, S.Target, S.Fraction() * 100.f, S.Wounded, S.Incapacitated, S.Dead, S.Captured);
	}
	const UMilOrderSubsystem* OrderSys = World->GetSubsystem<UMilOrderSubsystem>();
	if (!TopOrgs.IsEmpty() && OrderSys)
	{
		const FMilOrgNode* Node = Orgs->GetModel().FindOrg(TopOrgs[0]);
		if (const UMilMoraleSubsystem* MoraleSys = World->GetSubsystem<UMilMoraleSubsystem>())
		{
			Text += FString::Printf(TEXT("\nEinsatzbereitschaft: %.0f %%"), MoraleSys->ComputeReadiness(TopOrgs[0]) * 100.f);
		}
		if (const FMilOrder* Active = Node ? OrderSys->FindOrder(Node->CurrentCommand) : nullptr)
		{
			Text += FString::Printf(TEXT("\nVerbandsauftrag: %s - %s"), *CommandDisplayName(Active->Type).ToString(), *OrderStatusDisplay(*Active));
			if (Active->bIsChain)
			{
				// Befehlskette: Teilauftraege mit Typ und Stand
				int32 Running = 0;
				FString Parts;
				for (const FMilCommandId Child : Active->Children)
				{
					const FMilOrder* ChildOrder = OrderSys->FindOrder(Child);
					Running += ChildOrder ? 1 : 0;
					if (ChildOrder)
					{
						Parts += FString::Printf(TEXT("\n   - %s (%d/%d)%s"), *CommandDisplayName(ChildOrder->Type).ToString(),
							ChildOrder->Arrived, ChildOrder->Units.Num(), ChildOrder->bRequiredForParent ? TEXT("") : TEXT(" [unterstuetzend]"));
					}
				}
				Text += FString::Printf(TEXT("\nTeilauftraege: %d laufend von %d"), Running, Active->Children.Num()) + Parts;
			}
		}
		else if (const FMilOrder* Last = OrderSys->FindLastOrderOfOrg(TopOrgs[0]))
		{
			Text += FString::Printf(TEXT("\nLetzter Auftrag: %s - %s"), *CommandDisplayName(Last->Type).ToString(), *OrderStatusDisplay(*Last));
		}
	}

	// Lage der Feueraufträge (Spieltest 2026-11-13): je Steilfeuerwaffe der Auswahl Zustand, Schuss, Ziel; dazu die
	// letzte Feueranforderung der eigenen Seite
	if (const UMilCombatSubsystem* CombatSys = World->GetSubsystem<UMilCombatSubsystem>())
	{
		TArray<UMilCombatSubsystem::FFireSupportStatus> Fire;
		CombatSys->GetFireSupportStatus(Selected, Selection->GetSelectedVehicles(), Fire);
		if (Fire.IsEmpty())
		{
			// K7-3 (Spieltest 2026-11-14: "keine Daten"): ohne Geschuetz in der Auswahl die laufenden Feuerauftraege der
			// eigenen Seite - wer ein Feuer angefordert hat, sieht so, wie es steht
			TArray<UMilCombatSubsystem::FFireSupportStatus> Running;
			CombatSys->GetActiveFireMissions(Selection->GetPlayerFaction(), Running);
			Text += FString::Printf(TEXT("\nFeuerauftraege der eigenen Seite: %d laufend"), Running.Num());
			for (int32 k = 0; k < FMath::Min(Running.Num(), 6); ++k)
			{
				const UMilCombatSubsystem::FFireSupportStatus& Line = Running[k];
				Text += FString::Printf(TEXT("\n   - %s: %s, %s %d/%d Schuss, Ziel %.1f km"), *Line.Name, *Line.State,
					Line.bSmoke ? TEXT("Nebel") : TEXT("Spreng"), Line.RoundsFired, Line.RoundsTotal, Line.Distance / 100000.f);
			}
			const UMilCombatSubsystem::FFireMissionReport& Last = CombatSys->GetLastFireMissionReport();
			if (Last.Time >= 0.0 && !Last.Text.IsEmpty() && Last.Faction == Selection->GetPlayerFaction())
			{
				Text += FString::Printf(TEXT("\n   Letzte Anforderung (vor %.0f s): %s"), World->GetTimeSeconds() - Last.Time, *Last.Text);
			}
		}
		else
		{
			int32 Active = 0;
			for (const UMilCombatSubsystem::FFireSupportStatus& Line : Fire) { Active += Line.bActive ? 1 : 0; }
			Text += FString::Printf(TEXT("\nFeuerunterstuetzung: %d Waffen, %d im Auftrag"), Fire.Num(), Active);
			const int32 Shown = FMath::Min(Fire.Num(), 8);
			for (int32 k = 0; k < Shown; ++k)
			{
				const UMilCombatSubsystem::FFireSupportStatus& Line = Fire[k];
				Text += FString::Printf(TEXT("\n   - %s: %s"), *Line.Name, *Line.State);
				if (Line.bActive)
				{
					Text += FString::Printf(TEXT(", %s %d/%d Schuss, Ziel %.1f km"), Line.bSmoke ? TEXT("Nebel") : TEXT("Spreng"),
						Line.RoundsFired, Line.RoundsTotal, Line.Distance / 100000.f);
				}
				Text += FString::Printf(TEXT(", Bestand %d"), Line.Ammo);
			}
			if (Fire.Num() > Shown)
			{
				Text += FString::Printf(TEXT("\n   ... und %d weitere"), Fire.Num() - Shown);
			}
			const UMilCombatSubsystem::FFireMissionReport& Report = CombatSys->GetLastFireMissionReport();
			if (Report.Time >= 0.0 && !Report.Text.IsEmpty())
			{
				Text += FString::Printf(TEXT("\n   Letzte Anforderung (vor %.0f s): %s"), World->GetTimeSeconds() - Report.Time, *Report.Text);
			}
		}
	}

	// Der Grund muss stimmen: "keine eigenen Einheiten" war irrefuehrend, wenn die eigenen nur ausgefallen
	// waren (Spieltest-Befund S4-6).
	Text += Own > 0
		? FString::Printf(TEXT("\nBefehle ausfuehrbar: ja (%d eigene Einheiten)"), Own)
		: OwnDown > 0
			? FString::Printf(TEXT("\nBefehle ausfuehrbar: nein (%d eigene Einheiten, alle ausgefallen)"), OwnDown)
			: FString(TEXT("\nBefehle ausfuehrbar: nein (keine eigenen Einheiten)"));
	return FText::FromString(Text);
}

TSharedRef<SWidget> SMilOrgTreePanel::BuildTabButton(int32 Tab, const TCHAR* Label)
{
	return SNew(SButton)
		.Text(FText::FromString(Label))
		.ButtonColorAndOpacity_Lambda([this, Tab]() { return ActiveTab == Tab ? FLinearColor(1.f, 0.8f, 0.2f) : FLinearColor::White; })
		.OnClicked_Lambda([this, Tab]()
		{
			ActiveTab = Tab;
			NextVehicleRefresh = 0.0;
			return FReply::Handled();
		});
}

TSharedRef<SWidget> SMilOrgTreePanel::BuildVehicleTab()
{
	TSharedRef<SHorizontalBox> Filters = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 4, 0)
		[
			SNew(STextBlock).Text(LOCTEXT("VehicleFilter", "Filter:")).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
		];
	const TPair<EMilVehicleListFilter, const TCHAR*> Options[] = {
		{ EMilVehicleListFilter::Own, TEXT("eigene") }, { EMilVehicleListFilter::Ready, TEXT("einsatzbereit") },
		{ EMilVehicleListFilter::Damaged, TEXT("beschaedigt") }, { EMilVehicleListFilter::All, TEXT("alle") } };
	for (const TPair<EMilVehicleListFilter, const TCHAR*>& Option : Options)
	{
		const EMilVehicleListFilter Filter = Option.Key;
		Filters->AddSlot().AutoWidth().Padding(0, 0, 2, 0)
		[
			SNew(SButton)
			.Text(FText::FromString(Option.Value))
			.ButtonColorAndOpacity_Lambda([this, Filter]() { return VehicleFilter == Filter ? FLinearColor(1.f, 0.8f, 0.2f) : FLinearColor::White; })
			.OnClicked_Lambda([this, Filter]()
			{
				VehicleFilter = Filter;
				NextVehicleRefresh = 0.0;
				return FReply::Handled();
			})
		];
	}
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			Filters
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("VehicleHint", "Klick waehlt (Shift/Strg mehrere), Doppelklick fokussiert"))
			.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SAssignNew(VehicleTree, STreeView<TSharedPtr<FMilVehicleTreeItem>>)
			.TreeItemsSource(&VehicleRoots)
			.SelectionMode(ESelectionMode::Multi)
			.OnGenerateRow(this, &SMilOrgTreePanel::GenerateVehicleRow)
			.OnGetChildren(this, &SMilOrgTreePanel::GetVehicleChildren)
			.OnSelectionChanged(this, &SMilOrgTreePanel::OnVehicleSelectionChanged)
			.OnMouseButtonDoubleClick(this, &SMilOrgTreePanel::OnVehicleDoubleClick)
		];
}

void SMilOrgTreePanel::RefreshVehicleTree()
{
	if (!VehicleTree.IsValid() || !PlayerController.IsValid())
	{
		return;
	}
	TArray<FMilVehicleListEntry> Entries;
	MilSim::VehicleList::Build(GetWorld(), VehicleFilter, PlayerController->GetSelectionComponent()->GetPlayerFaction(), Entries);
	FString Signature = FString::Printf(TEXT("%d|"), static_cast<int32>(VehicleFilter));
	for (const FMilVehicleListEntry& Entry : Entries)
	{
		Signature += FString::Printf(TEXT("%u:%u,"), Entry.Id.Value, Entry.TopOrg.Value);
	}
	auto ColorOf = [](const FMilVehicleListEntry& Entry)
	{
		// Ampel: Wrack/bewegungsunfaehig rot, beschaedigt oder ohne Fahrer/Kraftstoff gelb, sonst gruen
		return Entry.bDestroyed || Entry.bImmobile ? FLinearColor(1.f, 0.45f, 0.4f)
			: Entry.HealthFraction < 0.75f || !Entry.IsReady() ? FLinearColor(1.f, 0.9f, 0.4f) : FLinearColor(0.85f, 1.f, 0.85f);
	};
	if (Signature != VehicleSignature)
	{
		// Zusammensetzung geaendert: neu aufbauen (Fraktion -> oberster Verband -> Fahrzeug)
		VehicleSignature = Signature;
		VehicleRoots.Reset();
		VehicleItems.Reset();
		TSharedPtr<FMilVehicleTreeItem> FactionItem, OrgItem;
		FGameplayTag CurrentFaction;
		FMilOrgId CurrentOrg;
		for (const FMilVehicleListEntry& Entry : Entries)
		{
			if (!FactionItem.IsValid() || Entry.Faction != CurrentFaction)
			{
				CurrentFaction = Entry.Faction;
				FactionItem = MakeShared<FMilVehicleTreeItem>();
				FactionItem->Text = LastTagSegment(Entry.Faction);
				VehicleRoots.Add(FactionItem);
				OrgItem.Reset();
			}
			if (!OrgItem.IsValid() || Entry.TopOrg != CurrentOrg)
			{
				CurrentOrg = Entry.TopOrg;
				OrgItem = MakeShared<FMilVehicleTreeItem>();
				OrgItem->Text = Entry.TopOrgName.IsEmpty() ? FString(TEXT("ohne Verband")) : Entry.TopOrgName;
				FactionItem->Children.Add(OrgItem);
			}
			TSharedPtr<FMilVehicleTreeItem> Item = MakeShared<FMilVehicleTreeItem>();
			Item->Vehicle = Entry.Id;
			OrgItem->Children.Add(Item);
			VehicleItems.Add(Entry.Id, Item);
		}
		for (const TSharedPtr<FMilVehicleTreeItem>& Root : VehicleRoots)
		{
			VehicleTree->SetItemExpansion(Root, true);
			for (const TSharedPtr<FMilVehicleTreeItem>& Child : Root->Children)
			{
				VehicleTree->SetItemExpansion(Child, true);
			}
		}
		VehicleTree->RequestTreeRefresh();
	}
	// Zustaende in die vorhandenen Eintraege (Zeilen lesen Text/Farbe direkt)
	for (const FMilVehicleListEntry& Entry : Entries)
	{
		if (const TSharedPtr<FMilVehicleTreeItem>* Item = VehicleItems.Find(Entry.Id))
		{
			(*Item)->Text = Entry.Describe();
			(*Item)->Color = ColorOf(Entry);
		}
	}
	for (const TSharedPtr<FMilVehicleTreeItem>& Root : VehicleRoots)
	{
		int32 Count = 0;
		for (const TSharedPtr<FMilVehicleTreeItem>& Org : Root->Children)
		{
			Count += Org->Children.Num();
		}
		const int32 Space = Root->Text.Find(TEXT("  ("));
		Root->Text = (Space == INDEX_NONE ? Root->Text : Root->Text.Left(Space)) + FString::Printf(TEXT("  (%d Fahrzeuge)"), Count);
	}
}

TSharedRef<ITableRow> SMilOrgTreePanel::GenerateVehicleRow(TSharedPtr<FMilVehicleTreeItem> Item, const TSharedRef<STableViewBase>& OwnerTable)
{
	return SNew(STableRow<TSharedPtr<FMilVehicleTreeItem>>, OwnerTable)
		[
			SNew(STextBlock)
			.Text_Lambda([Item]() { return FText::FromString(Item->Text); })
			.ColorAndOpacity_Lambda([Item]() { return FSlateColor(Item->Color); })
		];
}

void SMilOrgTreePanel::GetVehicleChildren(TSharedPtr<FMilVehicleTreeItem> Item, TArray<TSharedPtr<FMilVehicleTreeItem>>& OutChildren)
{
	OutChildren = Item->Children;
}

void SMilOrgTreePanel::OnVehicleSelectionChanged(TSharedPtr<FMilVehicleTreeItem> Item, ESelectInfo::Type SelectInfo)
{
	if (SelectInfo == ESelectInfo::Direct || !PlayerController.IsValid())
	{
		return;
	}
	// Gewaehlte Fahrzeuge (Gruppe = alle Fahrzeuge darunter) -> Fahrzeugauswahl wie im Gelaende
	TArray<FMilVehicleId> Vehicles;
	TFunction<void(const TSharedPtr<FMilVehicleTreeItem>&)> Collect = [&](const TSharedPtr<FMilVehicleTreeItem>& Node)
	{
		if (Node->Vehicle.IsValid())
		{
			Vehicles.AddUnique(Node->Vehicle);
		}
		for (const TSharedPtr<FMilVehicleTreeItem>& Child : Node->Children)
		{
			Collect(Child);
		}
	};
	for (const TSharedPtr<FMilVehicleTreeItem>& Selected : VehicleTree->GetSelectedItems())
	{
		Collect(Selected);
	}
	if (!Vehicles.IsEmpty())
	{
		PlayerController->GetSelectionComponent()->SelectVehicles(Vehicles, EMilSelectionMode::Replace);
	}
}

void SMilOrgTreePanel::OnVehicleDoubleClick(TSharedPtr<FMilVehicleTreeItem> Item)
{
	if (Item.IsValid() && PlayerController.IsValid())
	{
		OnVehicleSelectionChanged(Item, ESelectInfo::OnMouseClick);
		PlayerController->FocusCameraOnSelection();
	}
}

FText SMilOrgTreePanel::GetDepotText() const
{
	const UWorld* World = GetWorld();
	const UMilLogisticsSubsystem* Logistics = World ? World->GetSubsystem<UMilLogisticsSubsystem>() : nullptr;
	if (!Logistics || Logistics->GetDepots().IsEmpty())
	{
		return FText::GetEmpty();
	}
	const FMilSupplyCatalog& Catalog = Logistics->GetCatalog();
	FString Text;
	for (const FMilDepotState& Depot : Logistics->GetDepots())
	{
		Text += FString::Printf(TEXT("%sDepot %s (%s, %.0f m):"), Text.IsEmpty() ? TEXT("") : TEXT("\n"), *Depot.Name, *LastTagSegment(Depot.Faction), Depot.Radius / 100.f);
		for (const FMilInventoryItem& Item : Depot.Stock.Items)
		{
			const UMilSupplyDefinition* Definition = Catalog.Find(Item.Supply);
			Text += FString::Printf(TEXT("  %s %.0f"), Definition ? *Definition->DisplayName.ToString() : *LastTagSegment(Item.Supply), Item.Amount);
		}
	}
	return FText::FromString(Text);
}

#undef LOCTEXT_NAMESPACE

FText SMilOrgTreePanel::GetPerfStatsText() const
{
	const FMilSimProfiler* Profiler = MilSim::Profiling::Get(GetWorld());
	if (!Profiler)
	{
		return FText::GetEmpty();
	}
	const FMilSampleSeries& Step = Profiler->GetSeries(EMilSimSegment::Step);
	const FMilSampleSeries& Frame = Profiler->GetSeries(EMilSimSegment::Frame);
	const double FrameMs = Frame.Mean();
	return FText::FromString(FString::Printf(TEXT("Sim-Schritt %.2f ms (p95 %.2f, max %.2f)  Einheiten %d\nFrame %.1f ms (%.0f FPS)  Darstellung %.2f ms  HUD %.2f ms"),
		Step.Mean(), Step.Percentile(95.0), Step.Max(), static_cast<int32>(Profiler->GetCounterSeries(EMilSimCounter::ActiveUnits).Last()),
		FrameMs, FrameMs > 0.0 ? 1000.0 / FrameMs : 0.0,
		Profiler->GetSeries(EMilSimSegment::Representation).Mean(), Profiler->GetSeries(EMilSimSegment::Hud).Mean()));
}

FText SMilOrgTreePanel::GetCombatStatsText() const
{
	UWorld* World = GetWorld();
	const UMilCombatSubsystem* Combat = World ? World->GetSubsystem<UMilCombatSubsystem>() : nullptr;
	if (!Combat)
	{
		return FText::GetEmpty();
	}
	const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"), false);
	const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"), false);
	const UMilCombatSubsystem::FFactionStats B = Combat->GetFactionStats(Blue);
	const UMilCombatSubsystem::FFactionStats R = Combat->GetFactionStats(Red);
	FString ContactText;
	if (const UMilPerceptionSubsystem* Perception = World->GetSubsystem<UMilPerceptionSubsystem>())
	{
		auto Describe = [Perception](const FGameplayTag& Faction)
		{
			const FMilContactList* List = Perception->FindContacts(Faction);
			const int32 Seen = List ? List->NumSeen(Perception->GetTime(), UMilPerceptionSubsystem::SeenMemorySeconds) : 0;
			return FString::Printf(TEXT("%d gesehen/%d gehoert"), Seen, List ? List->Num() - Seen : 0);
		};
		ContactText = FString::Printf(TEXT("\nKontakte  Blau %s  Rot %s"), *Describe(Blue), *Describe(Red));
	}
	if (B.VehicleHits + B.VehicleHitsNoEffect + R.VehicleHits + R.VehicleHitsNoEffect > 0)
	{
		ContactText += FString::Printf(TEXT("\nFahrzeugtreffer (Wirkung/ohne/zerstoert)  Blau %d/%d/%d  Rot %d/%d/%d"),
			B.VehicleHits, B.VehicleHitsNoEffect, B.VehiclesDestroyed, R.VehicleHits, R.VehicleHitsNoEffect, R.VehiclesDestroyed);
	}
	return FText::FromString(FString::Printf(TEXT("Schuesse/Treffer  Blau %d/%d  Rot %d/%d  (Geschosse im Flug: %d)%s"),
		B.ShotsFired, B.EnemyHits, R.ShotsFired, R.EnemyHits, Combat->NumProjectilesInFlight(), *ContactText));
}
