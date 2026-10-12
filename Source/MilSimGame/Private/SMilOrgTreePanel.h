#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STreeView.h"
#include "MilIds.h"

class AMilPlayerController;
class ITableRow;
class STableViewBase;

struct FMilOrgTreeItem
{
	FMilOrgId Org;
	TArray<TSharedPtr<FMilOrgTreeItem>> Children;
};

// Debug-Oberflaeche (Phase 1, PLATZHALTER-Optik): Organisationshierarchie als Baum und Details zur Auswahl.
// Liest nur Zustand ueber Subsysteme; Klick auf eine Organisation waehlt deren Einheiten aus (ueber die
// Auswahlkomponente). Keine Spiellogik im Widget.
class SMilOrgTreePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SMilOrgTreePanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AMilPlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual ~SMilOrgTreePanel() override;

	// Baum aus dem aktuellen Organisationsmodell neu aufbauen
	void RebuildTree();
	// Hierarchieaenderung: Neuaufbau gebuendelt im naechsten Tick (viele Aenderungen je Schritt, z. B. Befehlsketten)
	void MarkTreeDirty() { bTreeDirty = true; }
	void MarkTreeDirtyForOrg(FMilOrgId) { bTreeDirty = true; }

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	TSharedRef<ITableRow> GenerateRow(TSharedPtr<FMilOrgTreeItem> Item, const TSharedRef<STableViewBase>& OwnerTable);
	void GetTreeChildren(TSharedPtr<FMilOrgTreeItem> Item, TArray<TSharedPtr<FMilOrgTreeItem>>& OutChildren);
	void OnTreeSelectionChanged(TSharedPtr<FMilOrgTreeItem> Item, ESelectInfo::Type SelectInfo);
	void ExpandRecursive(const TSharedPtr<FMilOrgTreeItem>& Item);
	TSharedPtr<FMilOrgTreeItem> BuildItem(FMilOrgId Org) const;

	FText GetRowText(FMilOrgId Org) const;
	FSlateColor GetRowColor(FMilOrgId Org) const;
	FLinearColor StrengthColor(TConstArrayView<FMilUnitId> Units) const;
	FText GetDetailsText() const;
	FText GetDefaultROEText() const;
	FReply OnDefaultROEClicked();
	TSharedRef<SWidget> BuildSpeedButtons();
	// Formationsanzeige (F-M5): moegliche Formationen der Auswahl, neu aufgebaut, wenn sich Auswahl/Formation aendert
	void RefreshFormationBox();
	// Taktikanzeige (T-M2): erlaubte Taktiken, Niederhalten/Unterdruecken, laufende Taktik
	void RefreshTacticBox();
	FText GetCombatStatsText() const;
	FText GetPerfStatsText() const;

	UWorld* GetWorld() const;

	TWeakObjectPtr<AMilPlayerController> PlayerController;
	TArray<TSharedPtr<FMilOrgTreeItem>> RootItems;
	TSharedPtr<STreeView<TSharedPtr<FMilOrgTreeItem>>> TreeView;
	FDelegateHandle HierarchyChangedHandle;
	FDelegateHandle OrgLayoutChangedHandle;
	bool bTreeDirty = false;
	TSharedPtr<class SVerticalBox> FormationBox;
	FString FormationSignature;
	TSharedPtr<class SVerticalBox> TacticBox;
	FString TacticSignature;
};
