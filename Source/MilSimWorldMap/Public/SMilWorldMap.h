#pragma once

#include "CoreMinimal.h"
#include "MilWorldMapData.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class MILSIMWORLDMAP_API SMilWorldMapView : public SLeafWidget
{
public:
	DECLARE_DELEGATE_OneParam(FOnRegionSelected, FName)

	SLATE_BEGIN_ARGS(SMilWorldMapView) {}
		SLATE_ARGUMENT(FMilWorldMapDocument, Document)
		SLATE_EVENT(FOnRegionSelected, OnRegionSelected)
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
	bool AreAdministrativeBoundariesVisible() const { return bShowAdministrativeBoundaries; }
	bool IsGridVisible() const { return bShowGrid; }
	double GetZoom() const { return ViewTransform.Zoom; }

private:
	FMilWorldMapDocument Document;
	MilSim::WorldMap::FViewTransform ViewTransform;
	FOnRegionSelected OnRegionSelected;
	FName SelectedRegionId;
	bool bPanning = false;
	bool bShowAdministrativeBoundaries = true;
	bool bShowGrid = true;
};

// Vollbild-Weltkartenmodus fuer WK-M1 bis WK-M3. Keine Verbindung zu Gefechts-Subsystemen.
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
	TSharedPtr<SMilWorldMapView> MapView;
	FName SelectedRegionId;
	FString Status;

	void SelectRegion(FName RegionId);
};
