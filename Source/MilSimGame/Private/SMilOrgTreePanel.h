#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Views/STreeView.h"
#include "MilIds.h"
#include "MilVehicleList.h"

class AMilPlayerController;
class ITableRow;
class STableViewBase;

struct FMilOrgTreeItem
{
	FMilOrgId Org;
	TArray<TSharedPtr<FMilOrgTreeItem>> Children;
};

// Fahrzeugbaum (K-M5): Gruppe (Fraktion, oberster Verband) oder Fahrzeug
struct FMilVehicleTreeItem
{
	FString Text;
	FLinearColor Color = FLinearColor::White;
	FMilVehicleId Vehicle;		// ungueltig = Gruppe
	TArray<TSharedPtr<FMilVehicleTreeItem>> Children;
};

// Depot-Reiter (Spieltest 2026-11-16): Depot bzw. Gut im Bestand
struct FMilDepotTreeItem
{
	FString Text;
	FVector Location = FVector::ZeroVector;
	bool bDepot = false;
	TArray<TSharedPtr<FMilDepotTreeItem>> Children;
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
	// Doppelklick: Verband waehlen und Kamera dorthin (Wunsch aus dem Spieltest)
	void OnTreeDoubleClick(TSharedPtr<FMilOrgTreeItem> Item);
	void ExpandRecursive(const TSharedPtr<FMilOrgTreeItem>& Item);
	TSharedPtr<FMilOrgTreeItem> BuildItem(FMilOrgId Org) const;

	FText GetRowText(FMilOrgId Org) const;
	FSlateColor GetRowColor(FMilOrgId Org) const;
	FLinearColor StrengthColor(TConstArrayView<FMilUnitId> Units) const;
	FText GetDetailsText() const;
	FText GetCombatStatsText() const;
	// Depots (P6-M2): Fraktion, Ladebereich, Bestand je Gut
	FText GetDepotText() const;
	// Reiter "Verbaende | Fahrzeuge" (K-M5)
	TSharedRef<SWidget> BuildTabButton(int32 Tab, const TCHAR* Label);
	TSharedRef<SWidget> BuildVehicleTab();
	void RefreshVehicleTree();
	TSharedRef<ITableRow> GenerateVehicleRow(TSharedPtr<FMilVehicleTreeItem> Item, const TSharedRef<STableViewBase>& OwnerTable);
	void GetVehicleChildren(TSharedPtr<FMilVehicleTreeItem> Item, TArray<TSharedPtr<FMilVehicleTreeItem>>& OutChildren);
	void OnVehicleSelectionChanged(TSharedPtr<FMilVehicleTreeItem> Item, ESelectInfo::Type SelectInfo);
	void OnVehicleDoubleClick(TSharedPtr<FMilVehicleTreeItem> Item);
	FText GetPerfStatsText() const;
	// Spieltest 2026-11-16: Reiter Teilstreitkraft (Heer, Luftwaffe, Marine) unter "Verbaende" und "Fahrzeuge"
	TSharedRef<SWidget> BuildServiceButton(int32 Service);
	// Reiter "Depots": eigene Depots mit Ladebereich und Bestand; Doppelklick faehrt die Kamera hin
	TSharedRef<SWidget> BuildDepotTab();
	void RefreshDepotTree();
	TSharedRef<ITableRow> GenerateDepotRow(TSharedPtr<FMilDepotTreeItem> Item, const TSharedRef<STableViewBase>& OwnerTable);
	void GetDepotChildren(TSharedPtr<FMilDepotTreeItem> Item, TArray<TSharedPtr<FMilDepotTreeItem>>& OutChildren);
	void OnDepotDoubleClick(TSharedPtr<FMilDepotTreeItem> Item);

	UWorld* GetWorld() const;

	TWeakObjectPtr<AMilPlayerController> PlayerController;
	TArray<TSharedPtr<FMilOrgTreeItem>> RootItems;
	TSharedPtr<STreeView<TSharedPtr<FMilOrgTreeItem>>> TreeView;
	FDelegateHandle HierarchyChangedHandle;
	FDelegateHandle OrgLayoutChangedHandle;
	bool bTreeDirty = false;
	int32 ActiveTab = 0;
	EMilVehicleListFilter VehicleFilter = EMilVehicleListFilter::Own;
	TArray<TSharedPtr<FMilVehicleTreeItem>> VehicleRoots;
	TMap<FMilVehicleId, TSharedPtr<FMilVehicleTreeItem>> VehicleItems;
	TSharedPtr<STreeView<TSharedPtr<FMilVehicleTreeItem>>> VehicleTree;
	FString VehicleSignature;
	double NextVehicleRefresh = 0.0;
	int32 ActiveService = 0;				// 0 Heer, 1 Luftwaffe, 2 Marine
	int32 ServiceCounts[3] = { 0, 0, 0 };	// oberste Verbaende je Teilstreitkraft
	TArray<TSharedPtr<FMilDepotTreeItem>> DepotRoots;
	TSharedPtr<STreeView<TSharedPtr<FMilDepotTreeItem>>> DepotTree;
	FString DepotSignature;
	double NextDepotRefresh = 0.0;
};
