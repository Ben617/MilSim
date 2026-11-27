#pragma once

#include "CoreMinimal.h"
#include "MilBattleContract.h"
#include "MilStrategicSimulation.h"
#include "MilWorldMapData.h"
#include "MilWorldMapTools.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class MILSIMWORLDMAP_API SMilWorldMapView : public SLeafWidget
{
public:
	DECLARE_DELEGATE_FourParams(FOnSelectionChanged, FName, FName, FName, FName)

	SLATE_BEGIN_ARGS(SMilWorldMapView) {}
		SLATE_ARGUMENT(FMilWorldMapDocument, Document)
		SLATE_EVENT(FOnSelectionChanged, OnSelectionChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }

	void ResetView();
	void ZoomBy(double Factor);
	void SetAdministrativeBoundariesVisible(bool bVisible) { bShowAdministrativeBoundaries = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetGridVisible(bool bVisible) { bShowGrid = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetInfrastructureVisible(bool bVisible) { bShowInfrastructure = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetTransportModeVisible(EMilTransportMode Mode, bool bVisible);
	void SetFrontsVisible(bool bVisible) { bShowFronts = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetClaimsVisible(bool bVisible) { bShowClaims = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetControlVisible(bool bVisible) { bShowControl = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetPoliticalRelationsVisible(bool bVisible) { bShowPoliticalRelations = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetAlliancesVisible(bool bVisible) { bShowAlliances = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetAccessVisible(bool bVisible) { bShowAccess = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetTensionVisible(bool bVisible) { bShowTension = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetFormationsVisible(bool bVisible) { bShowFormations = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetSupplyVisible(bool bVisible) { bShowSupply = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetLogisticsRoutesVisible(bool bVisible) { bShowLogisticsRoutes = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetCapacityVisible(bool bVisible) { bShowCapacity = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetLogisticsSitesVisible(bool bVisible) { bShowLogisticsSites = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetLogisticsDisruptionsVisible(bool bVisible) { bShowLogisticsDisruptions = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetOperationOrdersVisible(bool bVisible) { bShowOperationOrders = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetEngagementsVisible(bool bVisible) { bShowEngagements = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetReconnaissanceVisible(bool bVisible) { bShowReconnaissance = bVisible; Invalidate(EInvalidateWidgetReason::Paint); }
	void SetHighlightedRoute(const TArray<FName>& NodeIds) { HighlightedRoute = NodeIds; Invalidate(EInvalidateWidgetReason::Paint); }
	bool FocusFeature(EMilWorldMapFeatureKind Kind, FName Id);
	bool FocusFormation(FName Id);
	void SetSessionData(const FMilWorldMapSession& Session);
	void SetPoliticalData(const FMilStrategicForcePackage& Forces,
		const FMilWorldMapSession& Session, FName SelectedActorId);
	void SetLogisticsData(const FMilStrategicLogisticsPackage& Logistics,
		const FMilWorldMapSession& Session, FName SelectedActorId);
	void SetUnitValueOverlay(FName OverlayId, const TMap<FName, double>& Values)
	{
		ActiveUnitValueOverlay = OverlayId;
		UnitValueOverlayValues = Values;
		Invalidate(EInvalidateWidgetReason::Paint);
	}
	bool MoveFrontPoint(FName FrontId, int32 PointIndex, const FMilGeoCoordinate& NewPosition);
	bool AreAdministrativeBoundariesVisible() const { return bShowAdministrativeBoundaries; }
	bool IsGridVisible() const { return bShowGrid; }
	bool IsInfrastructureVisible() const { return bShowInfrastructure; }
	bool IsTransportModeVisible(EMilTransportMode Mode) const;
	bool AreFrontsVisible() const { return bShowFronts; }
	bool AreClaimsVisible() const { return bShowClaims; }
	bool IsControlVisible() const { return bShowControl; }
	bool ArePoliticalRelationsVisible() const { return bShowPoliticalRelations; }
	bool AreAlliancesVisible() const { return bShowAlliances; }
	bool IsAccessVisible() const { return bShowAccess; }
	bool IsTensionVisible() const { return bShowTension; }
	bool AreFormationsVisible() const { return bShowFormations; }
	bool IsSupplyVisible() const { return bShowSupply; }
	bool AreLogisticsRoutesVisible() const { return bShowLogisticsRoutes; }
	bool IsCapacityVisible() const { return bShowCapacity; }
	bool AreLogisticsSitesVisible() const { return bShowLogisticsSites; }
	bool AreLogisticsDisruptionsVisible() const { return bShowLogisticsDisruptions; }
	bool AreOperationOrdersVisible() const { return bShowOperationOrders; }
	bool AreEngagementsVisible() const { return bShowEngagements; }
	bool IsReconnaissanceVisible() const { return bShowReconnaissance; }
	double GetZoom() const { return ViewTransform.Zoom; }

private:
	FMilWorldMapDocument Document;
	FMilWorldMapSpatialIndex SpatialIndex;
	MilSim::WorldMap::FViewTransform ViewTransform;
	FOnSelectionChanged OnSelectionChanged;
	FName SelectedRegionId;
	FName SelectedSeaAreaId;
	FName SelectedNodeId;
	FName SelectedFormationId;
	TArray<FName> HighlightedRoute;
	TArray<FMilStrategicFormation> Formations;
	TArray<FMilInfrastructureStatus> InfrastructureStates;
	TArray<FMilDiplomaticRelationState> DiplomaticRelations;
	TArray<FMilDiplomaticAgreementState> DiplomaticAgreements;
	TArray<FMilStrategicFormationSupplyState> FormationSupplyStates;
	TArray<FMilStrategicShipmentState> Shipments;
	TArray<FMilStrategicCapacityReservation> CapacityReservations;
	TArray<FMilStrategicLogisticsSiteDefinition> LogisticsSites;
	TArray<FMilStrategicProductionOrder> ProductionOrders;
	TArray<FMilStrategicRestorationTask> RestorationTasks;
	TArray<FMilStrategicLogisticsDisruption> LogisticsDisruptions;
	TArray<FMilStrategicFrontSection> FrontSections;
	TArray<FMilStrategicFrontAssignment> FrontAssignments;
	TArray<FMilStrategicOperationOrder> OperationOrders;
	TArray<FMilStrategicEngagement> Engagements;
	TArray<FMilStrategicBattlePackageRecord> BattlePackages;
	TMap<FName, FName> ActorByStateId;
	FName SelectedPoliticalActorId;
	FName ActiveUnitValueOverlay;
	TMap<FName, double> UnitValueOverlayValues;
	bool bPanning = false;
	bool bShowAdministrativeBoundaries = true;
	bool bShowGrid = true;
	bool bShowInfrastructure = true;
	bool bShowRoads = true;
	bool bShowRail = true;
	bool bShowWaterways = true;
	bool bShowFronts = true;
	bool bShowClaims = true;
	bool bShowControl = true;
	bool bShowPoliticalRelations = false;
	bool bShowAlliances = false;
	bool bShowAccess = false;
	bool bShowTension = false;
	bool bShowFormations = true;
	bool bShowSupply = false;
	bool bShowLogisticsRoutes = false;
	bool bShowCapacity = false;
	bool bShowLogisticsSites = false;
	bool bShowLogisticsDisruptions = false;
	bool bShowOperationOrders = true;
	bool bShowEngagements = true;
	bool bShowReconnaissance = false;
};

struct MILSIMWORLDMAP_API FMilWorldMapWorkspaceLayout
{
	static constexpr float LeftWorkspaceWidth = 360.f;
	static constexpr float RightOverlayWidth = 220.f;
	static constexpr bool bOverlaysModifySimulation = false;
	static TArray<FName> LeftPanelOrder();
	static TArray<FName> RightOverlayOrder();
	static FName ResolveActorForSelection(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilWorldMapSession& Session,
		FName RegionId, FName NodeId, FName FormationId, FName CurrentActorId);
	static TMap<FName, double> BuildUnitValueOverlayValues(const FMilWorldMapSession& Session,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FName OverlayId);
	static FString BuildUnitValueDetailText(const FMilWorldMapSession& Session,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FName FormationId);
	static FString BuildUnitValueComparisonText(const FMilWorldMapSession& Session,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FName LeftFormationId, FName RightFormationId);
};

	// Vollbild-Weltkartenmodus. Strategische Simulation bleibt von Gefechts-Subsystemen getrennt.
class MILSIMWORLDMAP_API SMilWorldMap : public SCompoundWidget
{
public:
	DECLARE_DELEGATE(FOnBack)
	DECLARE_DELEGATE_RetVal_TwoParams(bool, FOnStartBattle, const FMilBattleRequest&, FString&)
	DECLARE_DELEGATE(FOnReturnedBattleConsumed)

	SLATE_BEGIN_ARGS(SMilWorldMap) {}
		SLATE_EVENT(FOnBack, OnBack)
		SLATE_EVENT(FOnStartBattle, OnStartBattle)
		SLATE_EVENT(FOnReturnedBattleConsumed, OnReturnedBattleConsumed)
		SLATE_ARGUMENT(TOptional<FMilBattleRequest>, ReturnedBattleRequest)
		SLATE_ARGUMENT(TOptional<FMilBattleResult>, ReturnedBattleResult)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FOnBack OnBack;
	FOnStartBattle OnStartBattle;
	FOnReturnedBattleConsumed OnReturnedBattleConsumed;
	TOptional<FMilBattleRequest> ReturnedBattleRequest;
	TOptional<FMilBattleResult> ReturnedBattleResult;
	FMilWorldMapDocument Document;
	FMilStrategicForcePackage ForcePackage;
	FMilStrategicPoliticsPackage PoliticsPackage;
	FMilStrategicLogisticsPackage LogisticsPackage;
	FMilStrategicUnitValuesPackage UnitValuesPackage;
	FMilStrategicOperationsPackage OperationsPackage;
	FMilFreePlayScenarioPackage FreePlayPackage;
	FMilWorldMapSession Session;
	TSharedPtr<SMilWorldMapView> MapView;
	TSharedPtr<class SEditableTextBox> SearchBox;
	FName SelectedRegionId;
	FName SelectedSeaAreaId;
	FName SelectedNodeId;
	FName SelectedFormationId;
	FName SelectedActorId;
	bool bForcePackageLoaded = false;
	bool bPoliticsPackageLoaded = false;
	bool bLogisticsPackageLoaded = false;
	bool bUnitValuesPackageLoaded = false;
	bool bOperationsPackageLoaded = false;
	bool bFreePlayPackageLoaded = false;
	FMilFreePlayNewGameSelection NewGameSelection;
	FName ActiveUnitValueOverlay;
	FString Status;

	void SelectFeature(FName RegionId, FName SeaAreaId, FName NodeId, FName FormationId);
	void ShowExampleRoute();
	void RunSearch();
	void ShowImportReport();
	void ShiftExampleFront();
	void AdvanceSixHours();
	void TogglePause();
	void SaveSession();
	void LoadSession();
	void ValidateSession();
	void IssueVerticalSliceOrders();
	void CycleActor();
	void CycleNewGameScenario();
	void CycleNewGameActor();
	void CycleNewGameDifficulty();
	void StartNewFreePlay();
	FString NewGameSelectionText() const;
	void EvaluateFreePlayGoals();
	FString FreePlayGoalsText() const;
	void SelectParentFormation();
	void SelectFirstChildFormation();
	void RunTechnicalController();
	void RunLogisticsPlanner();
	void IssueExampleOperation();
	void RunContactCheck();
	void DecideFirstEngagement(EMilStrategicBattleResolutionMode Mode);
	void MaterializeFirstBattlePackage();
	void StartFirstTacticalBattle();
	void ResolveFirstBattlePackage();
	void ExportFirstBattlePackage();
	void ImportBattleReport();
	void ApplyFirstBattleReport();
	void RefreshMapView();
	FString PoliticalRelationsText() const;
	FString PoliticalAgreementsText() const;
	FString LogisticsSelectionText() const;
	FString LogisticsAIText() const;
	FString UnitValueSelectionText() const;
	FString UnitValueComparisonText() const;
	FString OperationsText() const;
	void ToggleUnitValueOverlay(FName OverlayId);
	FString SessionFilePath() const;
	FString BattlePackageFilePath() const;
	FString BattleReportFilePath() const;
	FString BattleReturnSessionFilePath() const;
	bool ApplyReturnedBattle();
};
