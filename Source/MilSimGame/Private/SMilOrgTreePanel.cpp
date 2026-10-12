#include "SMilOrgTreePanel.h"
#include "Widgets/Layout/SWrapBox.h"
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
					SNew(STextBlock)
					.Text(LOCTEXT("Title", "Organisation (Debug)  [Tab]"))
					.ColorAndOpacity(FLinearColor::White)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(SButton)
					.Text(this, &SMilOrgTreePanel::GetDefaultROEText)
					.OnClicked(this, &SMilOrgTreePanel::OnDefaultROEClicked)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					BuildSpeedButtons()
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(this, &SMilOrgTreePanel::GetCombatStatsText)
					.ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.6f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SNew(STextBlock)
					.Text(this, &SMilOrgTreePanel::GetPerfStatsText)
					.ColorAndOpacity(FLinearColor(0.6f, 0.9f, 0.9f))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SAssignNew(FormationBox, SVerticalBox)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
				[
					SAssignNew(TacticBox, SVerticalBox)
				]
				+ SVerticalBox::Slot().FillHeight(1.f)
				[
					SAssignNew(TreeView, STreeView<TSharedPtr<FMilOrgTreeItem>>)
					.TreeItemsSource(&RootItems)
					.SelectionMode(ESelectionMode::Single)
					.OnGenerateRow(this, &SMilOrgTreePanel::GenerateRow)
					.OnGetChildren(this, &SMilOrgTreePanel::GetTreeChildren)
					.OnSelectionChanged(this, &SMilOrgTreePanel::OnTreeSelectionChanged)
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
	RefreshFormationBox();
	RefreshTacticBox();
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
	if (bTreeDirty)
	{
		RebuildTree();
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
	int32 Own = 0, Moving = 0;
	for (const FMilUnitId Unit : Selected)
	{
		const FMilUnitIdentity* Identity = Store.FindIdentity(Unit);
		const FMilUnitOrderState* Order = Store.FindOrderState(Unit);
		Own += Identity && Identity->Faction == Selection->GetPlayerFaction() && Store.CanAct(Unit) ? 1 : 0;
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

	Text += Own > 0
		? FString::Printf(TEXT("\nBefehle ausfuehrbar: ja (%d eigene Einheiten)"), Own)
		: FString(TEXT("\nBefehle ausfuehrbar: nein (keine eigenen Einheiten)"));
	return FText::FromString(Text);
}

#undef LOCTEXT_NAMESPACE

void SMilOrgTreePanel::RefreshFormationBox()
{
	if (!FormationBox.IsValid() || !PlayerController.IsValid())
	{
		return;
	}
	AMilPlayerController::FFormationChoices Choices;
	const bool bAny = PlayerController->GetFormationChoices(Choices);
	// Signatur: nur neu aufbauen, wenn sich etwas Sichtbares aendert
	FString Signature = bAny ? Choices.Header : FString();
	for (const TArray<AMilPlayerController::FFormationChoice>* List : { &Choices.Infantry, &Choices.Vehicles })
	{
		Signature += TEXT("|");
		for (const AMilPlayerController::FFormationChoice& Choice : *List)
		{
			Signature += Choice.Tag.ToString() + (Choice.bActive ? TEXT("*") : TEXT("")) + (Choice.bSubstituted ? TEXT("~") : TEXT(""));
		}
	}
	if (Signature == FormationSignature)
	{
		return;
	}
	FormationSignature = Signature;
	FormationBox->ClearChildren();
	if (!bAny)
	{
		FormationBox->AddSlot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("Formation: Verband im Baum anklicken")))
			.ColorAndOpacity(FLinearColor(0.7f, 0.7f, 0.7f))
		];
		return;
	}
	FormationBox->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text(FText::FromString(TEXT("Formation – ") + Choices.Header + (Choices.bMixedEchelons ? TEXT("  (verschiedene Ebenen)") : TEXT(""))))
		.ColorAndOpacity(FLinearColor(0.7f, 0.9f, 1.f))
		.AutoWrapText(true)
	];
	auto AddList = [this](const TArray<AMilPlayerController::FFormationChoice>& List, bool bVehicle)
	{
		if (List.IsEmpty())
		{
			return;
		}
		TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(2.f, 2.f));
		Wrap->AddSlot()
		[
			SNew(STextBlock)
			.Text(FText::FromString(bVehicle ? TEXT("Fz (Strg+Num):") : TEXT("Soldaten (Num):")))
			.ColorAndOpacity(FLinearColor(0.8f, 0.8f, 0.8f))
		];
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
			const FLinearColor Color = Choice.bSubstituted ? FLinearColor(0.6f, 0.6f, 0.6f) : Choice.bActive ? FLinearColor(1.f, 0.8f, 0.2f) : FLinearColor::White;
			Wrap->AddSlot()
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
		FormationBox->AddSlot().AutoHeight()
		[
			Wrap
		];
	};
	AddList(Choices.Infantry, false);
	AddList(Choices.Vehicles, true);
}

void SMilOrgTreePanel::RefreshTacticBox()
{
	if (!TacticBox.IsValid() || !PlayerController.IsValid())
	{
		return;
	}
	TArray<TPair<FGameplayTag, FString>> Tactics;
	FString Running;
	const bool bAny = PlayerController->GetTacticChoices(Tactics, Running);
	FString Signature = bAny ? Running + PlayerController->GetArmedText() : FString();
	for (const TPair<FGameplayTag, FString>& Tactic : Tactics)
	{
		Signature += TEXT("|") + Tactic.Key.ToString();
	}
	// Zusatzwaffen der Auswahl (E-M6), mit Bestand
	TArray<TPair<FGameplayTag, FString>> Secondaries;
	PlayerController->GetSecondaryChoices(Secondaries);
	for (const TPair<FGameplayTag, FString>& Secondary : Secondaries)
	{
		Signature += TEXT("|") + Secondary.Value;
	}
	if (Signature == TacticSignature)
	{
		return;
	}
	TacticSignature = Signature;
	TacticBox->ClearChildren();
	if (!bAny)
	{
		return;
	}
	TacticBox->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text(FText::FromString(Running.IsEmpty() ? FString(TEXT("Taktik (danach Rechtsklick auf das Ziel):")) : TEXT("Taktik – ") + Running))
		.ColorAndOpacity(FLinearColor(1.f, 0.75f, 0.5f))
		.AutoWrapText(true)
	];
	TSharedRef<SWrapBox> Wrap = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(2.f, 2.f));
	auto AddButton = [this, &Wrap](const FString& Label, const FGameplayTag& Command, const FGameplayTag& Tactic)
	{
		const bool bArmed = PlayerController->GetArmedText().Contains(Label);
		Wrap->AddSlot()
		[
			SNew(SButton)
			.Text(FText::FromString(Label))
			.ButtonColorAndOpacity(bArmed ? FLinearColor(1.f, 0.8f, 0.2f) : FLinearColor::White)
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
	for (const TPair<FGameplayTag, FString>& Tactic : Tactics)
	{
		AddButton(Tactic.Value, MilSimTags::Command_Tactic, Tactic.Key);
	}
	AddButton(TEXT("Niederhalten"), MilSimTags::Command_Suppress, FGameplayTag());
	AddButton(TEXT("Unterdruecken"), MilSimTags::Command_Neutralize, FGameplayTag());
	AddButton(TEXT("Handgranate"), MilSimTags::Command_Grenade, FGameplayTag());
	AddButton(TEXT("Nahkampf"), MilSimTags::Command_CloseCombat, FGameplayTag());
	AddButton(TEXT("Feueranforderung"), MilSimTags::Command_FireMission, FGameplayTag());
	for (const TPair<FGameplayTag, FString>& Secondary : Secondaries)
	{
		AddButton(Secondary.Value, MilSimTags::Command_Secondary, Secondary.Key);
	}
	TacticBox->AddSlot().AutoHeight()
	[
		Wrap
	];
}

FText SMilOrgTreePanel::GetDefaultROEText() const
{
	const bool bHold = PlayerController.IsValid() && PlayerController->GetDefaultROE() == MilSimTags::ROE_HoldFire;
	return FText::FromString(bHold ? TEXT("Eigene Einheiten: FEUER HALTEN (umschalten)") : TEXT("Eigene Einheiten: FEUER FREI bei Sicht (umschalten)"));
}

TSharedRef<SWidget> SMilOrgTreePanel::BuildSpeedButtons()
{
	// Eine Schaltflaeche je Tempostufe; die aktive ist hervorgehoben
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 6, 0)
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("Tempo:")))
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
				return bActive ? FLinearColor(1.f, 0.8f, 0.2f) : FLinearColor::White;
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
	return Row;
}

FReply SMilOrgTreePanel::OnDefaultROEClicked()
{
	if (PlayerController.IsValid())
	{
		PlayerController->ToggleDefaultROE();
	}
	return FReply::Handled();
}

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
