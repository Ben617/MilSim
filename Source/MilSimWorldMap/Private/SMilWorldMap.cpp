#include "SMilWorldMap.h"

#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor MapBackground(0.025f, 0.045f, 0.06f, 1.f);
	const FLinearColor GridColor(0.13f, 0.19f, 0.22f, 1.f);
	const FLinearColor BoundaryColor(0.7f, 0.75f, 0.78f, 1.f);
	const FLinearColor SelectedColor(1.f, 0.78f, 0.18f, 1.f);

	TSharedRef<SButton> ToolButton(const FString& Label, TFunction<void()> Action)
	{
		return SNew(SButton)
			.OnClicked_Lambda([Action]() { Action(); return FReply::Handled(); })
			[
				SNew(SBox).MinDesiredWidth(78.f).Padding(FMargin(5.f, 2.f))
				[
					SNew(STextBlock).Justification(ETextJustify::Center).Text(FText::FromString(Label))
				]
			];
	}
}

void SMilWorldMapView::Construct(const FArguments& InArgs)
{
	Document = InArgs._Document;
	OnRegionSelected = InArgs._OnRegionSelected;
	ResetView();
}

FVector2D SMilWorldMapView::ComputeDesiredSize(float LayoutScaleMultiplier) const
{
	return FVector2D(900.f, 560.f);
}

int32 SMilWorldMapView::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D ViewSize = AllottedGeometry.GetLocalSize();
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, MapBackground);

	if (bShowGrid)
	{
		for (int32 Longitude = -180; Longitude <= 180; ++Longitude)
		{
			const FVector2D A = ViewTransform.GeoToScreen(FMilGeoCoordinate(-85.0, Longitude), ViewSize);
			const FVector2D B = ViewTransform.GeoToScreen(FMilGeoCoordinate(85.0, Longitude), ViewSize);
			if ((A.X >= 0.0 && A.X <= ViewSize.X) || (B.X >= 0.0 && B.X <= ViewSize.X))
			{
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), {A, B},
					ESlateDrawEffect::None, GridColor, true, 1.f);
			}
		}
		for (int32 Latitude = -80; Latitude <= 80; ++Latitude)
		{
			const FVector2D A = ViewTransform.GeoToScreen(FMilGeoCoordinate(Latitude, -180.0), ViewSize);
			const FVector2D B = ViewTransform.GeoToScreen(FMilGeoCoordinate(Latitude, 180.0), ViewSize);
			if ((A.Y >= 0.0 && A.Y <= ViewSize.Y) || (B.Y >= 0.0 && B.Y <= ViewSize.Y))
			{
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), {A, B},
					ESlateDrawEffect::None, GridColor, true, 1.f);
			}
		}
	}

	if (bShowAdministrativeBoundaries)
	{
		for (const FMilWorldMapRegion& Region : Document.Regions)
		{
			const TArray<FVector2D> Points = ViewTransform.ProjectClosedBoundary(Region.Boundary, ViewSize);
			if (!Points.IsEmpty())
			{
				const bool bSelected = Region.Id == SelectedRegionId;
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(), Points,
					ESlateDrawEffect::None, bSelected ? SelectedColor : Region.MapColor + BoundaryColor * 0.35f,
					true, bSelected ? 4.f : 2.f);
			}
		}
	}
	return LayerId + 2;
}

FReply SMilWorldMapView::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::MiddleMouseButton || MouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		bPanning = true;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		const FVector2D Local = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
		const FMilWorldMapRegion* Region = Document.FindRegionAt(ViewTransform.ScreenToGeo(Local, MyGeometry.GetLocalSize()));
		SelectedRegionId = Region ? Region->Id : NAME_None;
		OnRegionSelected.ExecuteIfBound(SelectedRegionId);
		Invalidate(EInvalidateWidgetReason::Paint);
		return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
	}
	return FReply::Unhandled();
}

FReply SMilWorldMapView::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bPanning && (MouseEvent.GetEffectingButton() == EKeys::MiddleMouseButton || MouseEvent.GetEffectingButton() == EKeys::RightMouseButton))
	{
		bPanning = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

FReply SMilWorldMapView::OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bPanning && HasMouseCapture())
	{
		ViewTransform.PanPixels(MouseEvent.GetCursorDelta());
		Invalidate(EInvalidateWidgetReason::Paint);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SMilWorldMapView::OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	ZoomBy(MouseEvent.GetWheelDelta() > 0.f ? 1.2 : 1.0 / 1.2);
	return FReply::Handled();
}

void SMilWorldMapView::ResetView()
{
	ViewTransform.CenterDegrees = FVector2D(11.0, 51.0);
	ViewTransform.Zoom = 1.0;
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMilWorldMapView::ZoomBy(double Factor)
{
	ViewTransform.ZoomBy(Factor);
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMilWorldMap::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	Document = FMilWorldMapDocument::MakeMilestoneSample();
	TArray<FString> Errors;
	Status = Document.Validate(Errors)
		? TEXT("WK-M1 bis WK-M3: fiktiver, textbasierter Testdatensatz - keine politische Aussage.")
		: FString::Join(Errors, TEXT("; "));

	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
			[
				ToolButton(TEXT("Zurueck"), [this]() { OnBack.ExecuteIfBound(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 18, 0)
			[
				SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
				.Text(FText::FromString(TEXT("Weltkarte"))).ColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
			[
				ToolButton(TEXT("+"), [this]() { if (MapView.IsValid()) MapView->ZoomBy(1.25); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
			[
				ToolButton(TEXT("-"), [this]() { if (MapView.IsValid()) MapView->ZoomBy(0.8); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
			[
				ToolButton(TEXT("Zentrieren"), [this]() { if (MapView.IsValid()) MapView->ResetView(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 4, 0)
			[
				ToolButton(TEXT("Grenzen"), [this]()
				{
					if (MapView.IsValid()) MapView->SetAdministrativeBoundariesVisible(!MapView->AreAdministrativeBoundariesVisible());
				})
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				ToolButton(TEXT("Gradnetz"), [this]() { if (MapView.IsValid()) MapView->SetGridVisible(!MapView->IsGridVisible()); })
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f)
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(MapBackground).Padding(1.f)
				[
					SAssignNew(MapView, SMilWorldMapView)
					.Document(Document)
					.OnRegionSelected(SMilWorldMapView::FOnRegionSelected::CreateSP(this, &SMilWorldMap::SelectRegion))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(12, 0, 0, 0)
			[
				SNew(SBox).WidthOverride(280.f)
				[
					SNew(SBorder).Padding(12.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
							.Text(FText::FromString(TEXT("Auswahl")))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 18)
						[
							SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
							{
								const FMilWorldMapRegion* Region = Document.FindRegion(SelectedRegionId);
								return FText::FromString(Region
									? FString::Printf(TEXT("%s\nStaat: %s\nID: %s"), *Region->DisplayName, *Region->ParentId.ToString(), *Region->Id.ToString())
									: TEXT("Keine Region ausgewaehlt"));
							})
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.65f, 0.68f, 0.7f))
							.Text(FText::FromString(TEXT("Linksklick: Region waehlen\nMittlere/rechte Maustaste: verschieben\nMausrad: zoomen")))
						]
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.6f, 0.68f, 0.72f))
			.Text_Lambda([this]()
			{
				return FText::FromString(FString::Printf(TEXT("%s  Zoom %.2fx"), *Status, MapView.IsValid() ? MapView->GetZoom() : 1.0));
			})
		]
	];
}

void SMilWorldMap::SelectRegion(FName RegionId)
{
	SelectedRegionId = RegionId;
}
