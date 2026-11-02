#pragma once

#include "CoreMinimal.h"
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
	void SetHighlightedRoute(const TArray<FName>& NodeIds) { HighlightedRoute = NodeIds; Invalidate(EInvalidateWidgetReason::Paint); }
	bool FocusFeature(EMilWorldMapFeatureKind Kind, FName Id);
	bool FocusFormation(FName Id);
	void SetSessionData(const FMilWorldMapSession& Session);
	bool MoveFrontPoint(FName FrontId, int32 PointIndex, const FMilGeoCoordinate& NewPosition);
	bool AreAdministrativeBoundariesVisible() const { return bShowAdministrativeBoundaries; }
	bool IsGridVisible() const { return bShowGrid; }
	bool IsInfrastructureVisible() const { return bShowInfrastructure; }
	bool IsTransportModeVisible(EMilTransportMode Mode) const;
	bool AreFrontsVisible() const { return bShowFronts; }
	bool AreClaimsVisible() const { return bShowClaims; }
	bool IsControlVisible() const { return bShowControl; }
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
};

	// Vollbild-Weltkartenmodus. Strategische Simulation bleibt von Gefechts-Subsystemen getrennt.
class MILSIMWORLDMAP_API SMilWorldMap : public SCompoundWidget
{
public:
	DECLARE_DELEGATE(FOnBack)

	SLATE_BEGIN_ARGS(SMilWorldMap) {}
		SLATE_EVENT(FOnBack, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	FOnBack OnBack;
	FMilWorldMapDocument Document;
	FMilStrategicForcePackage ForcePackage;
	FMilWorldMapSession Session;
	TSharedPtr<SMilWorldMapView> MapView;
	TSharedPtr<class SEditableTextBox> SearchBox;
	FName SelectedRegionId;
	FName SelectedSeaAreaId;
	FName SelectedNodeId;
	FName SelectedFormationId;
	FName SelectedActorId;
	bool bForcePackageLoaded = false;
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
	void SelectParentFormation();
	void SelectFirstChildFormation();
	void RunTechnicalController();
	FString SessionFilePath() const;
};
