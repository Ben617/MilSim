#include "SMilWorldMap.h"
#include "MilStrategicBattleRequest.h"

#include "InputCoreTypes.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SGridPanel.h"
#include "Widgets/Layout/SScrollBox.h"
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

	double UiGeoDistanceKm(const FMilGeoCoordinate& A, const FMilGeoCoordinate& B)
	{
		const double CosLatitude = FMath::Max(0.1,
			FMath::Cos(FMath::DegreesToRadians((A.Latitude + B.Latitude) * 0.5)));
		const double X = (B.Longitude - A.Longitude) * CosLatitude;
		const double Y = B.Latitude - A.Latitude;
		return FMath::Sqrt(X * X + Y * Y) * 111.32;
	}

	FMilGeoCoordinate UiPointAtFrontDistance(const FMilFrontLine& Front, double DistanceKm)
	{
		if (Front.Points.IsEmpty()) return FMilGeoCoordinate();
		double Traversed = 0.0;
		for (int32 Index = 1; Index < Front.Points.Num(); ++Index)
		{
			const double Segment = UiGeoDistanceKm(Front.Points[Index - 1], Front.Points[Index]);
			if (DistanceKm <= Traversed + Segment || Index == Front.Points.Num() - 1)
			{
				const double Alpha = Segment > UE_DOUBLE_SMALL_NUMBER
					? FMath::Clamp((DistanceKm - Traversed) / Segment, 0.0, 1.0) : 0.0;
				return FMilGeoCoordinate(
					FMath::Lerp(Front.Points[Index - 1].Latitude, Front.Points[Index].Latitude, Alpha),
					FMath::Lerp(Front.Points[Index - 1].Longitude, Front.Points[Index].Longitude, Alpha));
			}
			Traversed += Segment;
		}
		return Front.Points.Last();
	}
}

TArray<FName> FMilWorldMapWorkspaceLayout::LeftPanelOrder()
{
	return {TEXT("Politics"), TEXT("Military"), TEXT("Operations"), TEXT("Logistics")};
}

TArray<FName> FMilWorldMapWorkspaceLayout::RightOverlayOrder()
{
	return {TEXT("Boundaries"), TEXT("Grid"), TEXT("Claims"), TEXT("Control"), TEXT("Relations"),
		TEXT("Alliances"), TEXT("Access"), TEXT("Tension"), TEXT("Infrastructure"), TEXT("Road"),
		TEXT("Rail"), TEXT("Water"), TEXT("Forces"), TEXT("Fronts"), TEXT("Supply"),
		TEXT("LogisticsRoutes"), TEXT("Capacity"), TEXT("LogisticsSites"), TEXT("LogisticsDisruptions"),
		TEXT("Readiness"), TEXT("Personnel"), TEXT("Equipment"), TEXT("Mobility"), TEXT("CapabilityGap"),
		TEXT("OperationOrders"), TEXT("Engagements"), TEXT("Reconnaissance")};
}

TMap<FName, double> FMilWorldMapWorkspaceLayout::BuildUnitValueOverlayValues(
	const FMilWorldMapSession& Session, const FMilStrategicLogisticsPackage& Logistics,
	const FMilStrategicUnitValuesPackage& UnitValues, FName OverlayId)
{
	TMap<FName, double> Result;
	for (const FMilStrategicFormation& Formation : Session.Formations)
	{
		double Value = 0.0;
		bool bKnown = false;
		if (OverlayId == TEXT("Personnel"))
		{
			int64 Authorized = 0;
			int64 Deployable = 0;
			bKnown = !Formation.Condition.PersonnelCategories.IsEmpty();
			for (const FMilStrategicPersonnelCategoryState& State : Formation.Condition.PersonnelCategories)
			{
				bKnown &= State.bKnown;
				if (State.bKnown) { Authorized += State.Authorized; Deployable += State.Deployable; }
			}
			bKnown &= Authorized > 0;
			if (bKnown) Value = static_cast<double>(Deployable) / static_cast<double>(Authorized);
		}
		else if (OverlayId == TEXT("Equipment"))
		{
			int64 Authorized = 0;
			int64 Operational = 0;
			bKnown = !Formation.Condition.EquipmentSystems.IsEmpty();
			for (const FMilStrategicEquipmentSystemState& State : Formation.Condition.EquipmentSystems)
			{
				bKnown &= State.bKnown;
				if (State.bKnown) { Authorized += State.Authorized; Operational += State.Operational; }
			}
			bKnown &= Authorized > 0;
			if (bKnown) Value = static_cast<double>(Operational) / static_cast<double>(Authorized);
		}
		else
		{
			FMilStrategicReadinessResult Readiness;
			if (Session.DeriveReadiness(Logistics, UnitValues, Formation.Id, Readiness))
			{
				if (OverlayId == TEXT("Readiness"))
				{
					bKnown = Readiness.bValueKnown;
					Value = Readiness.Value;
				}
				else if (OverlayId == TEXT("Mobility"))
				{
					const FMilStrategicAdjustedCapabilityValue* Mobility =
						Readiness.AdjustedCapabilities.FindByPredicate(
						[](const FMilStrategicAdjustedCapabilityValue& Candidate)
						{
							return Candidate.Dimension == EMilStrategicCapabilityDimension::Mobility;
						});
					bKnown = Mobility && Mobility->bModifierKnown;
					Value = Mobility ? Mobility->AdjustedValue / 100.0 : 0.0;
				}
				else if (OverlayId == TEXT("CapabilityGap"))
				{
					double Sum = 0.0;
					int32 Count = 0;
					for (const FMilStrategicAdjustedCapabilityValue& Capability : Readiness.AdjustedCapabilities)
					{
						if (!Capability.bModifierKnown || Capability.BaseValue <= 0.0) continue;
						Sum += Capability.Modifier;
						++Count;
					}
					bKnown = Count > 0;
					Value = bKnown ? 1.0 - Sum / Count : 0.0;
				}
			}
		}
		if (bKnown) Result.Add(Formation.Id, FMath::Clamp(Value, 0.0, 1.0));
	}
	return Result;
}

FString FMilWorldMapWorkspaceLayout::BuildUnitValueDetailText(const FMilWorldMapSession& Session,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FName FormationId)
{
	const FMilStrategicFormation* Formation = Session.FindFormation(FormationId);
	if (!Formation) return TEXT("Kein Verband fuer Einheitenwerte ausgewaehlt.");
	FMilStrategicCapabilityResult Capabilities;
	FMilStrategicReadinessResult Readiness;
	if (!Session.DeriveCapabilities(UnitValues, FormationId, Capabilities)
		|| !Session.DeriveReadiness(Logistics, UnitValues, FormationId, Readiness))
		return TEXT("Einheitenwerte konnten nicht abgeleitet werden.");
	TArray<FString> Rows;
	Rows.Add(FString::Printf(TEXT("EINHEITENWERTE · %s"), *Formation->DisplayName));
	Rows.Add(FString::Printf(TEXT("Bereitschaft: %s %.1f %%"),
		Readiness.bComplete ? TEXT("vollständig") : TEXT("teilbekannt"), Readiness.Value * 100.0));
	for (const FMilStrategicCapabilityValue& Value : Capabilities.Values)
	{
		const UEnum* Enum = StaticEnum<EMilStrategicCapabilityDimension>();
		Rows.Add(FString::Printf(TEXT("%s: %.2f"),
			Enum ? *Enum->GetNameStringByValue(static_cast<int64>(Value.Dimension)) : TEXT("?"), Value.Value));
	}
	Rows.Add(FString::Printf(TEXT("Quellenfaktoren: %d Fähigkeiten · %d Bereitschaft"),
		Capabilities.Factors.Num(), Readiness.Factors.Num()));
	return FString::Join(Rows, TEXT("\n"));
}

FString FMilWorldMapWorkspaceLayout::BuildUnitValueComparisonText(const FMilWorldMapSession& Session,
	const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
	FName LeftFormationId, FName RightFormationId)
{
	FMilStrategicReadinessResult Left;
	FMilStrategicReadinessResult Right;
	if (!Session.DeriveReadiness(Logistics, UnitValues, LeftFormationId, Left)
		|| !Session.DeriveReadiness(Logistics, UnitValues, RightFormationId, Right))
		return TEXT("Vergleich nicht verfügbar.");
	return FString::Printf(TEXT("VERGLEICH\n%s: %.1f %%\n%s: %.1f %%\nDifferenz: %+.1f Punkte"),
		*LeftFormationId.ToString(), Left.Value * 100.0, *RightFormationId.ToString(), Right.Value * 100.0,
		(Left.Value - Right.Value) * 100.0);
}

FName FMilWorldMapWorkspaceLayout::ResolveActorForSelection(const FMilWorldMapDocument& Map,
	const FMilStrategicForcePackage& Forces, const FMilWorldMapSession& Session,
	FName RegionId, FName NodeId, FName FormationId, FName CurrentActorId)
{
	if (const FMilStrategicFormation* Formation = Session.FindFormation(FormationId)) return Formation->ActorId;
	const FMilWorldMapRegion* Region = Map.FindRegion(RegionId);
	if (!Region)
	{
		if (const FMilInfrastructureNode* Node = Map.FindNode(NodeId)) Region = Map.FindRegion(Node->RegionId);
	}
	if (Region)
	{
		if (const FMilStrategicActorDefinition* Actor = Forces.Actors.FindByPredicate([Region](
			const FMilStrategicActorDefinition& Candidate)
			{
				return Candidate.StateId == Region->StateId;
			})) return Actor->Id;
	}
	return CurrentActorId;
}

void SMilWorldMapView::Construct(const FArguments& InArgs)
{
	Document = InArgs._Document;
	OnSelectionChanged = InArgs._OnSelectionChanged;
	SpatialIndex.Build(Document);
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
	FMilGeoBounds VisibleBounds;
	VisibleBounds.Include(ViewTransform.ScreenToGeo(FVector2D::ZeroVector, ViewSize));
	VisibleBounds.Include(ViewTransform.ScreenToGeo(ViewSize, ViewSize));
	TSet<FName> VisibleRegions;
	TSet<FName> VisibleSeas;
	TSet<FName> VisibleNodes;
	TSet<FName> VisibleLinks;
	TSet<FName> VisibleBoundaries;
	for (const FMilSpatialFeatureRef& Ref : SpatialIndex.Query(VisibleBounds))
	{
		switch (Ref.Kind)
		{
		case EMilWorldMapFeatureKind::Region: VisibleRegions.Add(Ref.Id); break;
		case EMilWorldMapFeatureKind::SeaArea: VisibleSeas.Add(Ref.Id); break;
		case EMilWorldMapFeatureKind::InfrastructureNode: VisibleNodes.Add(Ref.Id); break;
		case EMilWorldMapFeatureKind::TransportLink: VisibleLinks.Add(Ref.Id); break;
		case EMilWorldMapFeatureKind::RecognizedBoundary: VisibleBoundaries.Add(Ref.Id); break;
		default: break;
		}
	}
	const EMilWorldMapDetailLevel DetailLevel = MilSim::WorldMap::Tools::DetailLevelForZoom(ViewTransform.Zoom);
	struct FLabelCandidate
	{
		int32 Priority = 0;
		FVector2D Position;
		FString Text;
		FSlateFontInfo Font;
		FLinearColor Color = FLinearColor::White;
	};
	TArray<FLabelCandidate> Labels;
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

	if (bShowInfrastructure)
	{
		auto IsRoutePair = [this](FName A, FName B)
		{
			for (int32 Index = 1; Index < HighlightedRoute.Num(); ++Index)
			{
				if ((HighlightedRoute[Index - 1] == A && HighlightedRoute[Index] == B)
					|| (HighlightedRoute[Index - 1] == B && HighlightedRoute[Index] == A)) return true;
			}
			return false;
		};
		for (const FMilTransportLink& Link : Document.TransportLinks)
		{
			const bool bModeVisible = Link.Mode == EMilTransportMode::Road ? bShowRoads
				: Link.Mode == EMilTransportMode::Rail ? bShowRail
				: Link.Mode == EMilTransportMode::Water ? bShowWaterways : true;
			if (!VisibleLinks.Contains(Link.Id) || !bModeVisible || !MilSim::WorldMap::Tools::ShouldDraw(Link, DetailLevel)) continue;
			const FMilInfrastructureNode* From = Document.FindNode(Link.FromNodeId);
			const FMilInfrastructureNode* To = Document.FindNode(Link.ToNodeId);
			if (!From || !To) continue;
			FLinearColor Color = Link.Mode == EMilTransportMode::Rail ? FLinearColor(0.75f, 0.35f, 0.25f)
				: Link.Mode == EMilTransportMode::Water ? FLinearColor(0.2f, 0.55f, 0.9f)
				: FLinearColor(0.5f, 0.52f, 0.54f);
			const FMilInfrastructureStatus* Status = InfrastructureStates.FindByPredicate([&Link](const FMilInfrastructureStatus& Candidate)
			{
				return Candidate.bTransportLink && Candidate.ObjectId == Link.Id;
			});
			if (Link.bBlocked || (Status && (Status->Condition == EMilInfrastructureCondition::Blocked
				|| Status->Condition == EMilInfrastructureCondition::Destroyed))) Color = FLinearColor(0.45f, 0.12f, 0.12f);
			else if (Status && Status->Condition != EMilInfrastructureCondition::Intact) Color = FLinearColor(0.9f, 0.58f, 0.12f);
			const bool bRoute = IsRoutePair(Link.FromNodeId, Link.ToNodeId);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(),
				{ViewTransform.GeoToScreen(From->Position, ViewSize), ViewTransform.GeoToScreen(To->Position, ViewSize)},
				ESlateDrawEffect::None, bRoute ? SelectedColor : Color, true, bRoute ? 5.f : 2.f);
		}
	}

	auto DrawLogisticsLink = [this, &OutDrawElements, &AllottedGeometry, ViewSize, LayerId](
		FName LinkId, const FLinearColor& Color, float Thickness)
	{
		const FMilTransportLink* Link = Document.TransportLinks.FindByPredicate(
			[LinkId](const FMilTransportLink& Candidate) { return Candidate.Id == LinkId; });
		const FMilInfrastructureNode* From = Link ? Document.FindNode(Link->FromNodeId) : nullptr;
		const FMilInfrastructureNode* To = Link ? Document.FindNode(Link->ToNodeId) : nullptr;
		if (!From || !To) return;
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 12, AllottedGeometry.ToPaintGeometry(),
			{ViewTransform.GeoToScreen(From->Position, ViewSize), ViewTransform.GeoToScreen(To->Position, ViewSize)},
			ESlateDrawEffect::None, Color, true, Thickness);
	};
	if (bShowCapacity)
	{
		for (const FMilStrategicCapacityReservation& Reservation : CapacityReservations)
			if (Reservation.bActive) DrawLogisticsLink(Reservation.LinkId,
				FLinearColor(0.15f, 0.82f, 0.95f, 0.9f), 4.f);
	}
	if (bShowLogisticsRoutes)
	{
		for (const FMilStrategicShipmentState& Shipment : Shipments)
		{
			if ((!SelectedPoliticalActorId.IsNone() && Shipment.ActorId != SelectedPoliticalActorId)
				|| Shipment.Status == EMilStrategicShipmentStatus::Delivered
				|| Shipment.Status == EMilStrategicShipmentStatus::Cancelled) continue;
			for (const FMilStrategicLogisticsRouteLeg& Leg : Shipment.RouteLegs)
				DrawLogisticsLink(Leg.LinkId, Shipment.Status == EMilStrategicShipmentStatus::Suspended
					? FLinearColor(1.f, 0.45f, 0.12f) : FLinearColor(0.25f, 1.f, 0.55f), 6.f);
		}
	}
	if (bShowLogisticsDisruptions)
	{
		for (const FMilStrategicLogisticsDisruption& Disruption : LogisticsDisruptions)
			if (Disruption.bActive) DrawLogisticsLink(Disruption.LinkId,
				FLinearColor(1.f, 0.12f, 0.2f, 0.95f), 8.f);
	}
	if (bShowLogisticsSites)
	{
		for (const FMilStrategicLogisticsSiteDefinition& Site : LogisticsSites)
		{
			if (!SelectedPoliticalActorId.IsNone() && Site.OwnerActorId != SelectedPoliticalActorId) continue;
			const FMilInfrastructureNode* Node = Document.FindNode(Site.NodeId);
			if (!Node) continue;
			const FVector2D Position = ViewTransform.GeoToScreen(Node->Position, ViewSize);
			const FVector2D Size(15.f, 15.f);
			const bool bBusy = ProductionOrders.ContainsByPredicate([&Site](const FMilStrategicProductionOrder& Order)
			{
				return Order.SiteId == Site.Id && Order.Status == EMilStrategicProductionOrderStatus::Active;
			}) || RestorationTasks.ContainsByPredicate([&Site](const FMilStrategicRestorationTask& Task)
			{
				return Task.SiteId == Site.Id && Task.Status == EMilStrategicRestorationTaskStatus::Active;
			});
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 13,
				AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position - Size * 0.5)),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None,
				bBusy ? FLinearColor(0.95f, 0.65f, 0.15f) : FLinearColor(0.35f, 0.85f, 1.f));
		}
	}

	if ((bShowPoliticalRelations || bShowTension) && !SelectedPoliticalActorId.IsNone())
	{
		for (const FMilWorldMapRegion& Region : Document.Regions)
		{
			if (!VisibleRegions.Contains(Region.Id) || !MilSim::WorldMap::Tools::ShouldDraw(Region, DetailLevel)) continue;
			const FName* RegionActorId = ActorByStateId.Find(Region.StateId);
			if (!RegionActorId || *RegionActorId == SelectedPoliticalActorId) continue;
			const FName RelationId = FMilStrategicPoliticsPackage::MakeRelationId(
				SelectedPoliticalActorId, *RegionActorId);
			const FMilDiplomaticRelationState* Relation = DiplomaticRelations.FindByPredicate(
				[RelationId](const FMilDiplomaticRelationState& Candidate)
				{
					return Candidate.RelationId == RelationId;
				});
			if (!Relation) continue;
			const FLinearColor Color = MilDiplomaticRelationColor(*Relation, bShowTension);
			for (int32 PolygonIndex = 0; PolygonIndex < Region.PolygonCount(); ++PolygonIndex)
			{
				const TArray<FMilGeoCoordinate>* Outer = Region.OuterRing(PolygonIndex);
				if (!Outer) continue;
				const TArray<FVector2D> Points = ViewTransform.ProjectClosedBoundary(*Outer, ViewSize);
				if (!Points.IsEmpty()) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 3,
					AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true,
					bShowTension && Relation->bMetricsKnown ? 7.f : 5.f);
			}
		}
	}
	if ((bShowAlliances || bShowAccess) && !SelectedPoliticalActorId.IsNone())
	{
		for (const FMilWorldMapRegion& Region : Document.Regions)
		{
			if (!VisibleRegions.Contains(Region.Id) || !MilSim::WorldMap::Tools::ShouldDraw(Region, DetailLevel)) continue;
			const FName* RegionActorId = ActorByStateId.Find(Region.StateId);
			if (!RegionActorId) continue;
			bool bHighlighted = false;
			for (const FMilDiplomaticAgreementState& Agreement : DiplomaticAgreements)
			{
				if (!Agreement.bActive) continue;
				if (bShowAlliances && Agreement.TemplateId == TEXT("agreement-template:alliance")
					&& Agreement.SignatoryActorIds.Contains(SelectedPoliticalActorId)
					&& Agreement.SignatoryActorIds.Contains(*RegionActorId)) bHighlighted = true;
				if (bShowAccess)
				{
					for (const FMilStrategicAccessClause& Clause : Agreement.AccessClauses)
					{
						if (Clause.BeneficiaryActorId == SelectedPoliticalActorId
							&& Clause.GrantingActorId == *RegionActorId
							&& (Clause.StateIds.IsEmpty() || Clause.StateIds.Contains(Region.StateId))
							&& (Clause.RegionIds.IsEmpty() || Clause.RegionIds.Contains(Region.Id)))
							bHighlighted = true;
					}
				}
			}
			if (!bHighlighted) continue;
			for (int32 PolygonIndex = 0; PolygonIndex < Region.PolygonCount(); ++PolygonIndex)
			{
				const TArray<FMilGeoCoordinate>* Outer = Region.OuterRing(PolygonIndex);
				if (!Outer) continue;
				const TArray<FVector2D> Points = ViewTransform.ProjectClosedBoundary(*Outer, ViewSize);
				if (!Points.IsEmpty()) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 4,
					AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
					bShowAccess ? FLinearColor(0.2f, 0.85f, 0.48f, 1.f)
						: FLinearColor(0.2f, 0.72f, 0.95f, 1.f), true, 8.f);
			}
		}
	}

	if (bShowAdministrativeBoundaries)
	{
		for (const FMilWorldMapSeaArea& Sea : Document.SeaAreas)
		{
			if (!VisibleSeas.Contains(Sea.Id)) continue;
			for (const FMilGeoPolygon& Polygon : Sea.Polygons)
			{
				const TArray<FVector2D> Points = ViewTransform.ProjectClosedBoundary(Polygon.Outer.Points, ViewSize);
				if (!Points.IsEmpty()) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 3,
					AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
					Sea.Id == SelectedSeaAreaId ? SelectedColor : FLinearColor(0.18f, 0.42f, 0.62f, 0.75f), true,
					Sea.Id == SelectedSeaAreaId ? 4.f : 2.f);
			}
			if (ViewTransform.Zoom >= 0.8)
			{
				FLabelCandidate& Label = Labels.AddDefaulted_GetRef();
				Label.Priority = 1200;
				Label.Position = ViewTransform.GeoToScreen(Sea.LabelPosition(), ViewSize);
				Label.Text = Sea.DisplayName;
				Label.Font = FCoreStyle::GetDefaultFontStyle("Regular", 9);
				Label.Color = FLinearColor(0.45f, 0.68f, 0.85f);
			}
		}
		for (const FMilWorldMapRegion& Region : Document.Regions)
		{
			if (!VisibleRegions.Contains(Region.Id) || !MilSim::WorldMap::Tools::ShouldDraw(Region, DetailLevel)) continue;
			for (int32 PolygonIndex = 0; PolygonIndex < Region.PolygonCount(); ++PolygonIndex)
			{
				const TArray<FMilGeoCoordinate>* Outer = Region.OuterRing(PolygonIndex);
				if (!Outer) continue;
				const TArray<FVector2D> Points = ViewTransform.ProjectClosedBoundary(*Outer, ViewSize);
				if (!Points.IsEmpty())
				{
					const bool bSelected = Region.Id == SelectedRegionId;
					FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 3, AllottedGeometry.ToPaintGeometry(), Points,
						ESlateDrawEffect::None, bSelected ? SelectedColor : Region.MapColor + BoundaryColor * 0.35f,
						true, bSelected ? 4.f : 2.f);
				}
				if (Region.Polygons.IsValidIndex(PolygonIndex))
				{
					for (const FMilGeoRing& Hole : Region.Polygons[PolygonIndex].Holes)
					{
						const TArray<FVector2D> HolePoints = ViewTransform.ProjectClosedBoundary(Hole.Points, ViewSize);
						if (!HolePoints.IsEmpty()) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 3,
							AllottedGeometry.ToPaintGeometry(), HolePoints, ESlateDrawEffect::None, MapBackground, true, 2.f);
					}
				}
			}
			if (Region.AdministrativeLevel <= 1 || DetailLevel == EMilWorldMapDetailLevel::Near)
			{
				FLabelCandidate& Label = Labels.AddDefaulted_GetRef();
				Label.Priority = MilSim::WorldMap::Tools::LabelPriority(Region) + (Region.Id == SelectedRegionId ? 10000 : 0);
				Label.Position = ViewTransform.GeoToScreen(Region.LabelPosition(), ViewSize) + FVector2D(4.0, -8.0);
				Label.Text = Region.DisplayName;
				Label.Font = FCoreStyle::GetDefaultFontStyle(Region.AdministrativeLevel <= 1 ? "Bold" : "Regular", 9);
				Label.Color = FLinearColor(0.86f, 0.88f, 0.9f);
			}
		}
		for (const FMilRecognizedBoundary& Boundary : Document.RecognizedBoundaries)
		{
			if (!VisibleBoundaries.Contains(Boundary.Id)) continue;
			TArray<FVector2D> Points;
			for (const FMilGeoCoordinate& Coordinate : Boundary.Points) Points.Add(ViewTransform.GeoToScreen(Coordinate, ViewSize));
			if (Points.Num() >= 2) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 5,
				AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
				Boundary.Status == EMilBoundaryStatus::Disputed ? FLinearColor(0.95f, 0.55f, 0.15f) : FLinearColor(0.88f, 0.88f, 0.88f),
				true, Boundary.Status == EMilBoundaryStatus::Disputed ? 3.f : 2.f);
		}
	}
	if (bShowClaims)
	{
		for (const FMilTerritorialClaim& Claim : Document.TerritorialClaims)
		{
			for (const FMilGeoPolygon& Polygon : Claim.Polygons)
			{
				const TArray<FVector2D> Points = ViewTransform.ProjectClosedBoundary(Polygon.Outer.Points, ViewSize);
				if (!Points.IsEmpty()) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 6,
					AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, FLinearColor(0.72f, 0.32f, 0.85f, 0.9f), true, 3.f);
			}
		}
	}
	if (bShowControl)
	{
		for (const FMilControlArea& Control : Document.ControlAreas)
		{
			const FMilWorldMapState* State = Document.FindState(Control.ControllerStateId);
			const FLinearColor Color = State ? State->MapColor : FLinearColor(0.25f, 0.8f, 0.4f);
			for (const FMilGeoPolygon& Polygon : Control.Polygons)
			{
				const TArray<FVector2D> Points = ViewTransform.ProjectClosedBoundary(Polygon.Outer.Points, ViewSize);
				if (!Points.IsEmpty()) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 6,
					AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Color, true, 4.f);
			}
		}
	}

	if (bShowInfrastructure)
	{
		for (const FMilInfrastructureNode& Node : Document.InfrastructureNodes)
		{
			if (!VisibleNodes.Contains(Node.Id) || !MilSim::WorldMap::Tools::ShouldDraw(Node, DetailLevel)) continue;
			const FVector2D Position = ViewTransform.GeoToScreen(Node.Position, ViewSize);
			const bool bSelected = Node.Id == SelectedNodeId;
			const FVector2D Size = bSelected ? FVector2D(10.0, 10.0) : FVector2D(7.0, 7.0);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 5,
				AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position - Size * 0.5)),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None,
				bSelected ? SelectedColor : FLinearColor(0.9f, 0.9f, 0.82f));
			if (DetailLevel != EMilWorldMapDetailLevel::World || Node.Importance >= 9)
			{
				FLabelCandidate& Label = Labels.AddDefaulted_GetRef();
				Label.Priority = MilSim::WorldMap::Tools::LabelPriority(Node) + (bSelected ? 10000 : 0);
				Label.Position = Position + FVector2D(7.0, -7.0);
				Label.Text = Node.DisplayName;
				Label.Font = FCoreStyle::GetDefaultFontStyle("Regular", 8);
				Label.Color = FLinearColor(0.82f, 0.84f, 0.86f);
			}
		}
	}
	Labels.Sort([](const FLabelCandidate& A, const FLabelCandidate& B)
	{
		return A.Priority != B.Priority ? A.Priority > B.Priority : A.Text < B.Text;
	});
	TArray<FSlateRect> OccupiedLabels;
	for (const FLabelCandidate& Label : Labels)
	{
		const FVector2D Size(FMath::Max(24.0, Label.Text.Len() * 5.5), 12.0);
		const FSlateRect Bounds(Label.Position.X, Label.Position.Y, Label.Position.X + Size.X, Label.Position.Y + Size.Y);
		const bool bOverlaps = OccupiedLabels.ContainsByPredicate([&Bounds](const FSlateRect& Other)
		{
			return Bounds.Left < Other.Right && Bounds.Right > Other.Left && Bounds.Top < Other.Bottom && Bounds.Bottom > Other.Top;
		});
		if (bOverlaps) continue;
		OccupiedLabels.Add(Bounds);
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 5, AllottedGeometry.ToOffsetPaintGeometry(Label.Position),
			Label.Text, Label.Font, ESlateDrawEffect::None, Label.Color);
	}
	if (bShowFronts)
	{
		for (const FMilFrontLine& Front : Document.FrontLines)
		{
			TArray<FVector2D> Points;
			for (const FMilGeoCoordinate& Coordinate : Front.Points) Points.Add(ViewTransform.GeoToScreen(Coordinate, ViewSize));
			if (Points.Num() >= 2)
			{
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 6, AllottedGeometry.ToPaintGeometry(), Points,
					ESlateDrawEffect::None, FLinearColor(0.45f, 0.08f, 0.08f, 0.45f), true, 10.f);
				FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 7, AllottedGeometry.ToPaintGeometry(), Points,
					ESlateDrawEffect::None, FLinearColor(1.f, 0.25f, 0.12f, 1.f), true, 3.f);
			}
		}
	}
	if (bShowOperationOrders)
	{
		for (const FMilStrategicOperationOrder& Order : OperationOrders)
		{
			if (!SelectedPoliticalActorId.IsNone() && Order.RequestingActorId != SelectedPoliticalActorId) continue;
			TArray<FVector2D> Points;
			for (const FMilGeoCoordinate& Coordinate : Order.Axis)
				Points.Add(ViewTransform.GeoToScreen(Coordinate, ViewSize));
			if (Points.Num() < 2 && !Order.FormationIds.IsEmpty())
			{
				const FMilStrategicFormation* Formation = Formations.FindByPredicate(
					[&Order](const auto& Candidate) { return Candidate.Id == Order.FormationIds[0]; });
				const FMilStrategicFrontSection* Section = FrontSections.FindByPredicate(
					[&Order](const auto& Candidate) { return Candidate.Id == Order.SectionId; });
				const FMilFrontLine* Front = Section ? Document.FrontLines.FindByPredicate(
					[Section](const auto& Candidate) { return Candidate.Id == Section->FrontId; }) : nullptr;
				if (Formation && Section && Front)
				{
					Points.Add(ViewTransform.GeoToScreen(Formation->Position, ViewSize));
					Points.Add(ViewTransform.GeoToScreen(UiPointAtFrontDistance(*Front,
						(Section->StartDistanceKm + Section->EndDistanceKm) * 0.5), ViewSize));
				}
			}
			if (Points.Num() >= 2) FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 12,
				AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
				FLinearColor(1.f, 0.72f, 0.12f, 0.95f), true, 4.f);
		}
	}
	if (bShowEngagements)
	{
		for (const FMilStrategicEngagement& Engagement : Engagements)
		{
			if (!SelectedPoliticalActorId.IsNone() && Engagement.SideAActorId != SelectedPoliticalActorId
				&& Engagement.SideBActorId != SelectedPoliticalActorId) continue;
			const FVector2D Center = ViewTransform.GeoToScreen(Engagement.Center, ViewSize);
			const FLinearColor Color = Engagement.Status == EMilStrategicEngagementStatus::Completed
				? FLinearColor(0.25f, 0.85f, 0.42f) : Engagement.Status == EMilStrategicEngagementStatus::Resolving
					? FLinearColor(1.f, 0.2f, 0.12f) : FLinearColor(1.f, 0.72f, 0.12f);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 13, AllottedGeometry.ToPaintGeometry(),
				{Center + FVector2D(-9, -9), Center + FVector2D(9, 9)}, ESlateDrawEffect::None, Color, true, 3.f);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 13, AllottedGeometry.ToPaintGeometry(),
				{Center + FVector2D(-9, 9), Center + FVector2D(9, -9)}, ESlateDrawEffect::None, Color, true, 3.f);
		}
	}
	if (bShowReconnaissance && !SelectedPoliticalActorId.IsNone())
	{
		for (const FMilStrategicBattlePackageRecord& Package : BattlePackages)
		{
			const TArray<FName>* KnownIds = Package.SideAActorId == SelectedPoliticalActorId
				? &Package.SideAKnownEnemyFormationIds : Package.SideBActorId == SelectedPoliticalActorId
					? &Package.SideBKnownEnemyFormationIds : nullptr;
			if (!KnownIds) continue;
			for (FName FormationId : *KnownIds)
			{
				const FMilStrategicBattleFormationSnapshot* Snapshot = Package.Formations.FindByPredicate(
					[FormationId](const auto& Candidate) { return Candidate.FormationId == FormationId; });
				if (!Snapshot) continue;
				const FVector2D Center = ViewTransform.GeoToScreen(Snapshot->Position, ViewSize);
				const FVector2D Size(30.f, 30.f);
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 12,
					AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Center - Size * 0.5)),
					FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None,
					FLinearColor(0.25f, 0.75f, 1.f, 0.18f));
			}
		}
	}
	if (bShowFormations) for (const FMilStrategicFormation& Formation : Formations)
	{
		const FVector2D Position = ViewTransform.GeoToScreen(Formation.Position, ViewSize);
		const FMilWorldMapState* State = Document.FindState(Formation.StateId);
		const FMilStrategicFormationSupplyState* Supply = bShowSupply
			? FormationSupplyStates.FindByPredicate([&Formation](const FMilStrategicFormationSupplyState& Candidate)
			{ return Candidate.FormationId == Formation.Id; }) : nullptr;
		const FLinearColor SupplyColor = !Supply ? FLinearColor(0.55f, 0.55f, 0.55f)
			: Supply->SupplyLevel == EMilStrategicSupplyLevel::Depleted ? FLinearColor(0.85f, 0.05f, 0.05f)
			: Supply->SupplyLevel == EMilStrategicSupplyLevel::Critical ? FLinearColor(1.f, 0.2f, 0.05f)
			: Supply->SupplyLevel == EMilStrategicSupplyLevel::Low ? FLinearColor(1.f, 0.7f, 0.1f)
			: FLinearColor(0.2f, 0.9f, 0.35f);
		const double* UnitValue = UnitValueOverlayValues.Find(Formation.Id);
		const FLinearColor UnitValueColor = UnitValue
			? FLinearColor::LerpUsingHSV(FLinearColor(0.9f, 0.08f, 0.05f),
				FLinearColor(0.15f, 0.9f, 0.3f), static_cast<float>(*UnitValue))
			: FLinearColor(0.45f, 0.45f, 0.45f);
		const FLinearColor Color = Formation.Id == SelectedFormationId ? SelectedColor
			: !ActiveUnitValueOverlay.IsNone() ? UnitValueColor
			: bShowSupply ? SupplyColor
			: State ? State->MapColor : FLinearColor(0.9f, 0.9f, 0.9f);
		const FVector2D Size = Formation.Id == SelectedFormationId ? FVector2D(24.0, 16.0) : FVector2D(20.0, 13.0);
		const FVector2D TopLeft = Position - Size * 0.5;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 8,
			AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(TopLeft)),
			FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Color * 0.22f);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 9, AllottedGeometry.ToPaintGeometry(),
			{TopLeft, TopLeft + FVector2D(Size.X, 0.0), TopLeft + Size,
				TopLeft + FVector2D(0.0, Size.Y), TopLeft}, ESlateDrawEffect::None, Color, true, 1.5f);
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 10,
			AllottedGeometry.ToOffsetPaintGeometry(TopLeft + FVector2D(3.0, -10.0)),
			MilStrategicSymbolModifier(Formation.Echelon), FCoreStyle::GetDefaultFontStyle("Bold", 7),
			ESlateDrawEffect::None, Color);
		if (ViewTransform.Zoom >= 1.2 || Formation.Id == SelectedFormationId)
		{
			FSlateDrawElement::MakeText(OutDrawElements, LayerId + 11,
				AllottedGeometry.ToOffsetPaintGeometry(Position + FVector2D(8.0, -8.0)), Formation.Id.ToString(),
				FCoreStyle::GetDefaultFontStyle("Bold", 8), ESlateDrawEffect::None, FLinearColor::White);
		}
	}
	return LayerId + 13;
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
		const FMilGeoCoordinate Geo = ViewTransform.ScreenToGeo(Local, MyGeometry.GetLocalSize());
		SelectedFormationId = NAME_None;
		double BestFormationDistance = 12.0;
		if (bShowFormations) for (const FMilStrategicFormation& Formation : Formations)
		{
			const double Distance = FVector2D::Distance(Local, ViewTransform.GeoToScreen(Formation.Position, MyGeometry.GetLocalSize()));
			if (Distance < BestFormationDistance)
			{
				SelectedFormationId = Formation.Id;
				BestFormationDistance = Distance;
			}
		}
		SelectedNodeId = NAME_None;
		double BestNodeDistance = 11.0;
		const double ClickDegrees = 12.0 / FMath::Max(ViewTransform.BasePixelsPerDegree * ViewTransform.Zoom, 1.0);
		for (const FMilSpatialFeatureRef& Ref : SpatialIndex.Query(
			FMilGeoBounds::Around(Geo, ClickDegrees), EMilWorldMapFeatureKind::InfrastructureNode))
		{
			const FMilInfrastructureNode* Node = Document.FindNode(Ref.Id);
			if (!Node || !MilSim::WorldMap::Tools::ShouldDraw(*Node, MilSim::WorldMap::Tools::DetailLevelForZoom(ViewTransform.Zoom))) continue;
			const double Distance = FVector2D::Distance(Local, ViewTransform.GeoToScreen(Node->Position, MyGeometry.GetLocalSize()));
			if (bShowInfrastructure && Distance < BestNodeDistance)
			{
				SelectedNodeId = Node->Id;
				BestNodeDistance = Distance;
			}
		}
		const FMilWorldMapRegion* Region = SpatialIndex.FindRegionAt(Document, Geo);
		SelectedRegionId = Region ? Region->Id : NAME_None;
		const FMilWorldMapSeaArea* Sea = Region ? nullptr : Document.FindSeaAreaAt(Geo);
		SelectedSeaAreaId = Sea ? Sea->Id : NAME_None;
		if (!SelectedFormationId.IsNone()) SelectedNodeId = NAME_None;
		OnSelectionChanged.ExecuteIfBound(SelectedRegionId, SelectedSeaAreaId, SelectedNodeId, SelectedFormationId);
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
	if (Document.PackageId == TEXT("package:central-europe-pilot"))
	{
		ViewTransform.CenterDegrees = FVector2D(9.5, 50.5);
		ViewTransform.Zoom = 0.65;
	}
	else
	{
		ViewTransform.CenterDegrees = FVector2D(11.0, 51.0);
		ViewTransform.Zoom = 1.0;
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMilWorldMapView::ZoomBy(double Factor)
{
	ViewTransform.ZoomBy(Factor);
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMilWorldMapView::SetTransportModeVisible(EMilTransportMode Mode, bool bVisible)
{
	if (Mode == EMilTransportMode::Road) bShowRoads = bVisible;
	else if (Mode == EMilTransportMode::Rail) bShowRail = bVisible;
	else if (Mode == EMilTransportMode::Water) bShowWaterways = bVisible;
	Invalidate(EInvalidateWidgetReason::Paint);
}

bool SMilWorldMapView::IsTransportModeVisible(EMilTransportMode Mode) const
{
	if (Mode == EMilTransportMode::Road) return bShowRoads;
	if (Mode == EMilTransportMode::Rail) return bShowRail;
	if (Mode == EMilTransportMode::Water) return bShowWaterways;
	return true;
}

bool SMilWorldMapView::FocusFeature(EMilWorldMapFeatureKind Kind, FName Id)
{
	FMilGeoCoordinate Position;
	SelectedRegionId = NAME_None;
	SelectedSeaAreaId = NAME_None;
	SelectedNodeId = NAME_None;
	SelectedFormationId = NAME_None;
	if (Kind == EMilWorldMapFeatureKind::Region)
	{
		const FMilWorldMapRegion* Region = Document.FindRegion(Id);
		if (!Region) return false;
		SelectedRegionId = Region->Id;
		Position = Region->LabelPosition();
	}
	else if (Kind == EMilWorldMapFeatureKind::SeaArea)
	{
		const FMilWorldMapSeaArea* Sea = Document.FindSeaArea(Id);
		if (!Sea) return false;
		SelectedSeaAreaId = Sea->Id;
		Position = Sea->LabelPosition();
	}
	else if (Kind == EMilWorldMapFeatureKind::InfrastructureNode)
	{
		const FMilInfrastructureNode* Node = Document.FindNode(Id);
		if (!Node) return false;
		SelectedNodeId = Node->Id;
		Position = Node->Position;
	}
	else return false;
	ViewTransform.CenterDegrees = FVector2D(Position.Longitude, Position.Latitude);
	ViewTransform.Zoom = FMath::Max(ViewTransform.Zoom, 2.0);
	OnSelectionChanged.ExecuteIfBound(SelectedRegionId, SelectedSeaAreaId, SelectedNodeId, SelectedFormationId);
	Invalidate(EInvalidateWidgetReason::Paint);
	return true;
}

bool SMilWorldMapView::FocusFormation(FName Id)
{
	const FMilStrategicFormation* Formation = Formations.FindByPredicate([Id](const FMilStrategicFormation& Candidate)
	{
		return Candidate.Id == Id;
	});
	if (!Formation) return false;
	SelectedRegionId = NAME_None;
	SelectedSeaAreaId = NAME_None;
	SelectedNodeId = NAME_None;
	SelectedFormationId = Formation->Id;
	ViewTransform.CenterDegrees = FVector2D(Formation->Position.Longitude, Formation->Position.Latitude);
	ViewTransform.Zoom = FMath::Max(ViewTransform.Zoom, 2.0);
	OnSelectionChanged.ExecuteIfBound(SelectedRegionId, SelectedSeaAreaId, SelectedNodeId, SelectedFormationId);
	Invalidate(EInvalidateWidgetReason::Paint);
	return true;
}

bool SMilWorldMapView::MoveFrontPoint(FName FrontId, int32 PointIndex, const FMilGeoCoordinate& NewPosition)
{
	const bool bMoved = Document.MoveFrontPoint(FrontId, PointIndex, NewPosition);
	if (bMoved) Invalidate(EInvalidateWidgetReason::Paint);
	return bMoved;
}

void SMilWorldMapView::SetSessionData(const FMilWorldMapSession& Session)
{
	Document.FrontLines = Session.FrontLines;
	Document.TerritorialClaims = Session.TerritorialClaims;
	Document.ControlAreas = Session.ControlAreas;
	Document.BoundaryRevisions = Session.BoundaryRevisions;
	Formations = Session.Formations;
	InfrastructureStates = Session.InfrastructureStates;
	FrontSections = Session.FrontSections;
	FrontAssignments = Session.FrontAssignments;
	OperationOrders = Session.OperationOrders;
	Engagements = Session.Engagements;
	BattlePackages = Session.BattlePackages;
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMilWorldMapView::SetPoliticalData(const FMilStrategicForcePackage& Forces,
	const FMilWorldMapSession& Session, FName SelectedActorId)
{
	ActorByStateId.Reset();
	for (const FMilStrategicActorDefinition& Actor : Forces.Actors)
	{
		if (!Actor.StateId.IsNone() && !ActorByStateId.Contains(Actor.StateId))
			ActorByStateId.Add(Actor.StateId, Actor.Id);
	}
	DiplomaticRelations = Session.DiplomaticRelations;
	DiplomaticAgreements = Session.DiplomaticAgreements;
	SelectedPoliticalActorId = SelectedActorId;
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMilWorldMapView::SetLogisticsData(const FMilStrategicLogisticsPackage& Logistics,
	const FMilWorldMapSession& Session, FName SelectedActorId)
{
	FormationSupplyStates = Session.FormationSupplyStates;
	Shipments = Session.Shipments;
	CapacityReservations = Session.CapacityReservations;
	LogisticsSites = Logistics.SiteDefinitions;
	ProductionOrders = Session.ProductionOrders;
	RestorationTasks = Session.RestorationTasks;
	LogisticsDisruptions = Session.LogisticsDisruptions;
	SelectedPoliticalActorId = SelectedActorId;
	Invalidate(EInvalidateWidgetReason::Paint);
}

void SMilWorldMap::Construct(const FArguments& InArgs)
{
	OnBack = InArgs._OnBack;
	OnStartBattle = InArgs._OnStartBattle;
	OnReturnedBattleConsumed = InArgs._OnReturnedBattleConsumed;
	ReturnedBattleRequest = InArgs._ReturnedBattleRequest;
	ReturnedBattleResult = InArgs._ReturnedBattleResult;
	const FString DataFile = FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.json");
	FString LoadError;
	if (!FMilWorldMapDocument::LoadJsonFile(DataFile, Document, &LoadError))
	{
		Document = FMilWorldMapDocument::MakeMilestoneSample();
		Status = FString::Printf(TEXT("Textdaten nicht geladen (%s) - C++-Rueckfall aktiv."), *LoadError);
	}
	TArray<FString> Errors;
	if (Status.IsEmpty())
	{
		Status = Document.Validate(Errors)
			? FString::Printf(TEXT("WK2-M7: %d Regionen, %d Infrastrukturknoten, %d Verkehrsverbindungen; Referenz %s."),
				Document.Regions.Num(), Document.InfrastructureNodes.Num(), Document.TransportLinks.Num(), *Document.ReferenceDate)
			: FString::Join(Errors, TEXT("; "));
	}
	TArray<FString> ForceErrors;
	bForcePackageLoaded = FMilStrategicForcePackage::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK3_CentralEuropeForces.json"),
		Document, ForcePackage, ForceErrors);
	if (bForcePackageLoaded)
	{
		TArray<FString> PoliticsErrors;
		TArray<FString> LogisticsErrors;
		TArray<FString> UnitValuesErrors;
		bPoliticsPackageLoaded = FMilStrategicPoliticsPackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK4_CentralEuropePolitics.json"),
			ForcePackage, PoliticsPackage, PoliticsErrors);
		bLogisticsPackageLoaded = FMilStrategicLogisticsPackage::LoadJsonFile(
			FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK5_CentralEuropeLogistics.json"),
			Document, ForcePackage, LogisticsPackage, LogisticsErrors);
		bUnitValuesPackageLoaded = bLogisticsPackageLoaded
			&& FMilStrategicUnitValuesPackage::LoadJsonFile(
				FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK6_CentralEuropeUnitValues.json"),
				Document, ForcePackage, LogisticsPackage, UnitValuesPackage, UnitValuesErrors);
		TArray<FString> OperationsErrors;
		TArray<FString> FreePlayErrors;
		bOperationsPackageLoaded = bPoliticsPackageLoaded && bLogisticsPackageLoaded
			&& bUnitValuesPackageLoaded
			&& FMilStrategicOperationsPackage::LoadJsonFile(
				FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK7_CentralEuropeOperations.json"),
				Document, ForcePackage, PoliticsPackage, LogisticsPackage, UnitValuesPackage,
				OperationsPackage, OperationsErrors);
		FString FreePlayLoadError;
		bFreePlayPackageLoaded = bOperationsPackageLoaded
			&& FMilFreePlayScenarioPackage::LoadJsonFile(
				FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK8_CentralEuropeFreePlay.json"),
				FreePlayPackage, &FreePlayLoadError)
			&& FreePlayPackage.Validate(Document, ForcePackage, PoliticsPackage, LogisticsPackage,
				UnitValuesPackage, OperationsPackage, FreePlayErrors);
		if (!FreePlayLoadError.IsEmpty()) FreePlayErrors.Add(FreePlayLoadError);
		if (bFreePlayPackageLoaded && !FreePlayPackage.Scenarios.IsEmpty())
		{
			const FMilFreePlayScenarioDefinition& Scenario = FreePlayPackage.Scenarios[0];
			NewGameSelection.ScenarioId = Scenario.Id;
			NewGameSelection.PlayerActorId = Scenario.DefaultPlayerActorId;
			NewGameSelection.DifficultyId = Scenario.DefaultDifficultyId;
		}
		SelectedActorId = TEXT("actor:exercise:blue");
		if (bPoliticsPackageLoaded)
		{
			FString SliceError;
			bPoliticsPackageLoaded = bLogisticsPackageLoaded
				? Session.InitializeRegionalLogisticsSlice(
					Document, ForcePackage, PoliticsPackage, LogisticsPackage, &SliceError)
				: Session.InitializeRegionalPoliticalSlice(
					Document, ForcePackage, PoliticsPackage, &SliceError);
			if (!bPoliticsPackageLoaded) PoliticsErrors.Add(SliceError);
		}
		else
		{
			Session.InitializeFormationsFromPackage(Document, ForcePackage);
			Session.AddFictionalTrainingOverlay(Document);
		}
		if (bLogisticsPackageLoaded && !bPoliticsPackageLoaded)
			Session.InitializeLogisticsFromPackage(LogisticsPackage);
		if (bUnitValuesPackageLoaded)
		{
			Session.InitializePersonnelFromPackage(UnitValuesPackage);
			Session.InitializeEquipmentFromPackage(UnitValuesPackage);
			Session.InitializeReadinessFromPackage(UnitValuesPackage);
		}
		if (bOperationsPackageLoaded)
		{
			Session.OperationsPackageId = OperationsPackage.PackageId;
			Session.OperationsPackageRevision = OperationsPackage.PackageRevision;
			FString SectionError;
			if (Session.RebuildFrontSections(Document, ForcePackage, OperationsPackage,
				TEXT("WK7-M3 initiale Operationsansicht"), &SectionError) == INDEX_NONE)
			{
				bOperationsPackageLoaded = false;
				OperationsErrors.Add(SectionError);
			}
		}
		int32 ActiveShipments = 0;
		for (const FMilStrategicShipmentState& Shipment : Session.Shipments)
		{
			ActiveShipments += Shipment.Status != EMilStrategicShipmentStatus::Delivered
				&& Shipment.Status != EMilStrategicShipmentStatus::Cancelled;
		}
		Status = bPoliticsPackageLoaded && bLogisticsPackageLoaded && bUnitValuesPackageLoaded
			? bOperationsPackageLoaded
				? FString::Printf(TEXT("WK7-M8: %d Frontabschnitte; drei Aufloesungswege und Ruecklauf bereit."),
					Session.FrontSections.Num())
				: FString::Printf(TEXT("Operationspaket nicht geladen: %s"), *FString::Join(OperationsErrors, TEXT("; ")))
			: bPoliticsPackageLoaded
				? FString::Printf(TEXT("Logistikpaket nicht geladen: %s"), *FString::Join(LogisticsErrors, TEXT("; ")))
				: FString::Printf(TEXT("Politikpaket nicht geladen: %s"), *FString::Join(PoliticsErrors, TEXT("; ")));
		if (bFreePlayPackageLoaded)
			Status = TEXT("WK8-M2: Freies-Spiel-Auswahl bereit; Szenario, Akteur und Schwierigkeit waehlen.");
		else if (bOperationsPackageLoaded)
			Status = FString::Printf(TEXT("Freies-Spiel-Paket nicht geladen: %s"),
				*FString::Join(FreePlayErrors, TEXT("; ")));
	}
	else
	{
		IssueVerticalSliceOrders();
		Status += FString::Printf(TEXT(" Streitkraeftepaket nicht geladen: %s"), *FString::Join(ForceErrors, TEXT("; ")));
	}
	if (ReturnedBattleRequest.IsSet() || ReturnedBattleResult.IsSet())
	{
		ApplyReturnedBattle();
	}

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
			+ SHorizontalBox::Slot().AutoWidth()
			[
				ToolButton(TEXT("Route pruefen"), [this]() { ShowExampleRoute(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				ToolButton(TEXT("Front verschieben"), [this]() { ShiftExampleFront(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				ToolButton(TEXT("+6 h"), [this]() { AdvanceSixHours(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				ToolButton(TEXT("Pause"), [this]() { TogglePause(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				ToolButton(TEXT("Speichern"), [this]() { SaveSession(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				ToolButton(TEXT("Laden"), [this]() { LoadSession(); })
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(4, 0, 0, 0)
			[
				ToolButton(TEXT("Pruefen"), [this]() { ValidateSession(); })
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.f).MaxWidth(360.f).Padding(0, 0, 6, 0)
			[
				SAssignNew(SearchBox, SEditableTextBox).HintText(FText::FromString(TEXT("Stabile ID, Quell-ID oder Name")))
			]
			+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 6, 0)
			[
				ToolButton(TEXT("Suchen"), [this]() { RunSearch(); })
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				ToolButton(TEXT("Importbericht"), [this]() { ShowImportReport(); })
			]
		]
		+ SVerticalBox::Slot().FillHeight(1.f)
		[
			SNew(SGridPanel).FillColumn(1, 1.f)
			+ SGridPanel::Slot(1, 0).Padding(12, 0)
			[
				SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(MapBackground).Padding(1.f)
				[
					SAssignNew(MapView, SMilWorldMapView)
					.Document(Document)
					.OnSelectionChanged(SMilWorldMapView::FOnSelectionChanged::CreateSP(this, &SMilWorldMap::SelectFeature))
				]
			]
			+ SGridPanel::Slot(0, 0)
			[
				SNew(SBox).WidthOverride(FMilWorldMapWorkspaceLayout::LeftWorkspaceWidth)
				[
					SNew(SBorder).Padding(12.f)
					[
						SNew(SScrollBox)
						+ SScrollBox::Slot()
						[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
							.Text(FText::FromString(TEXT("NEUES SPIEL")))
							.ColorAndOpacity(FLinearColor(0.75f, 0.9f, 0.55f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 6)
						[
							SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
							{
								return FText::FromString(NewGameSelectionText());
							})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Szenario wechseln"), [this]() { CycleNewGameScenario(); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Spielerakteur wechseln"), [this]() { CycleNewGameActor(); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Schwierigkeit wechseln"), [this]() { CycleNewGameDifficulty(); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
						[ ToolButton(TEXT("Freies Spiel starten"), [this]() { StartNewFreePlay(); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 4)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
							.Text(FText::FromString(TEXT("ZIELE")))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[
							SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
							{
								return FText::FromString(FreePlayGoalsText());
							})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
						[ ToolButton(TEXT("Ziele pruefen"), [this]() { EvaluateFreePlayGoals(); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(SBorder).Padding(FMargin(0, 1)).BorderBackgroundColor(FLinearColor(0.2f, 0.25f, 0.3f))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
							.Text(FText::FromString(TEXT("POLITIK")))
							.ColorAndOpacity(FLinearColor(0.45f, 0.75f, 1.f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 6)
						[
							SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
							{
								const FMilStrategicActorDefinition* Actor = bForcePackageLoaded
									? ForcePackage.FindActor(SelectedActorId) : nullptr;
								const FMilStrategicActorState* ActorState = Session.FindActorState(SelectedActorId);
								return FText::FromString(FString::Printf(
									TEXT("Akteur: %s\nSteuerung: %s\nPolitikdaten: %s\n\n%s"),
									Actor ? *Actor->DisplayName : *SelectedActorId.ToString(),
									ActorState ? *LexToString(ActorState->ControlMode) : TEXT("-"),
									bPoliticsPackageLoaded ? TEXT("fiktive Ausgangslage") : TEXT("nicht geladen"),
									*(PoliticalRelationsText() + TEXT("\n\n") + PoliticalAgreementsText())));
							})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 12)
						[
							ToolButton(TEXT("Akteur wechseln"), [this]() { CycleActor(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(SBorder).Padding(FMargin(0, 1)).BorderBackgroundColor(FLinearColor(0.2f, 0.25f, 0.3f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 6)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
							.Text(FText::FromString(TEXT("MILITAER")))
							.ColorAndOpacity(FLinearColor(1.f, 0.78f, 0.35f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[
							ToolButton(TEXT("Elternverband"), [this]() { SelectParentFormation(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[
							ToolButton(TEXT("Erstes Kind"), [this]() { SelectFirstChildFormation(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
						[
							ToolButton(TEXT("KI planen"), [this]() { RunTechnicalController(); })
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
							.Text(FText::FromString(TEXT("Auswahl")))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 18)
						[
							SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
							{
								const FMilStrategicFormation* Formation = Session.FindFormation(SelectedFormationId);
								if (Formation)
								{
									const FMilStrategicFormationDefinition* Definition = bForcePackageLoaded
										? ForcePackage.FindFormation(Formation->FormationDefinitionId) : nullptr;
									const FMilStrategicActorDefinition* Actor = bForcePackageLoaded
										? ForcePackage.FindActor(Formation->ActorId) : nullptr;
									const FMilStrategicActorState* ActorState = Session.FindActorState(Formation->ActorId);
									const FMilStrategicFormationSupplyState* Supply = bLogisticsPackageLoaded
										? Session.FindFormationSupply(Formation->Id) : nullptr;
									return FText::FromString(FString::Printf(
										TEXT("%s  [%s]\nAkteur: %s (%s)\nOrg. Eltern: %s\nOperativ: %s\nBereitschaft: %s %.0f %%\nVersorgung: %s%s\nDatenstatus: %s\nKnoten: %s\nID: %s"),
										*Formation->DisplayName, *MilStrategicSymbolModifier(Formation->Echelon),
										Actor ? *Actor->DisplayName : *Formation->ActorId.ToString(),
										ActorState ? *LexToString(ActorState->ControlMode) : TEXT("-"),
										Definition && !Definition->ParentFormationId.IsNone()
											? *Definition->ParentFormationId.ToString() : TEXT("-"),
										Formation->OperationalParentFormationId.IsNone()
											? TEXT("organisatorisch") : *Formation->OperationalParentFormationId.ToString(),
										Formation->Condition.bReadinessKnown ? TEXT("bekannt") : TEXT("unbekannt"),
										Formation->Condition.Readiness * 100.0,
										Supply ? *LexToString(Supply->SupplyLevel) : TEXT("nicht geladen"),
										Supply ? *FString::Printf(TEXT(" (%.0f %%)"), Supply->LogisticalReadiness * 100.0) : TEXT(""),
										*LexToString(Formation->Condition.DataQuality),
										*Formation->CurrentNodeId.ToString(), *Formation->Id.ToString()));
								}
								const FMilInfrastructureNode* Node = Document.FindNode(SelectedNodeId);
								if (Node)
								{
									const FMilWorldMapSource* Source = Document.FindSource(Node->SourceId);
									const FMilInfrastructureStatus* InfrastructureStatus = Session.FindInfrastructureStatus(Node->Id, false);
									return FText::FromString(FString::Printf(
										TEXT("%s\nTyp: %s\nRegion: %s\nZustand: %s\nBedeutung: %d\nQuelle: %s\nQuell-ID: %s\nDatenstand: %s\nID: %s"),
										*Node->DisplayName, *LexToString(Node->Type), *Node->RegionId.ToString(),
										InfrastructureStatus ? *LexToString(InfrastructureStatus->Condition) : TEXT("-"), Node->Importance,
										Source ? *Source->Title : *Node->SourceId.ToString(), *Node->SourceFeatureId,
										*Node->DataDate, *Node->Id.ToString()));
								}
								const FMilWorldMapSeaArea* Sea = Document.FindSeaArea(SelectedSeaAreaId);
								if (Sea)
								{
									return FText::FromString(FString::Printf(TEXT("%s\nSeegebiet\nQuelle: %s\nID: %s"),
										*Sea->DisplayName, *Sea->SourceId.ToString(), *Sea->Id.ToString()));
								}
								const FMilWorldMapRegion* Region = Document.FindRegion(SelectedRegionId);
								const FMilWorldMapState* State = Region ? Document.FindState(Region->StateId) : nullptr;
								return FText::FromString(Region
									? FString::Printf(TEXT("%s\nStaat: %s\nEbene: %d\nOberregion: %s\nQuelle: %s\nID: %s"), *Region->DisplayName,
										State ? *State->DisplayName : TEXT("?"), Region->AdministrativeLevel,
										Region->ParentRegionId.IsNone() ? TEXT("-") : *Region->ParentRegionId.ToString(),
										*Region->SourceId.ToString(), *Region->Id.ToString())
									: TEXT("Keine Region oder Infrastruktur ausgewaehlt"));
							})
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.65f, 0.68f, 0.7f))
							.Text(FText::FromString(TEXT("Linksklick: Verband, Region oder Infrastruktur waehlen\nMittlere/rechte Maustaste: verschieben\nMausrad: zoomen\n+6 h: strategische Bewegung fortsetzen")))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 4)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))
							.Text(FText::FromString(TEXT("Einheitenwerte")))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(STextBlock).AutoWrapText(true)
							.Text_Lambda([this]() { return FText::FromString(UnitValueSelectionText()); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.78f, 0.72f, 0.55f))
							.Text_Lambda([this]() { return FText::FromString(UnitValueComparisonText()); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 6)
						[
							SNew(SBorder).Padding(FMargin(0, 1)).BorderBackgroundColor(FLinearColor(0.2f, 0.25f, 0.3f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 6)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
							.Text(FText::FromString(TEXT("OPERATIONEN")))
							.ColorAndOpacity(FLinearColor(1.f, 0.5f, 0.38f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Auswahl zuweisen + Halten"), [this]() { IssueExampleOperation(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Kontakte pruefen"), [this]() { RunContactCheck(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Gefecht: Aggregiert"), [this]()
								{ DecideFirstEngagement(EMilStrategicBattleResolutionMode::Aggregated); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Gefecht: Taktik-KI"), [this]()
								{ DecideFirstEngagement(EMilStrategicBattleResolutionMode::TacticalAI); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Gefecht: Spieler"), [this]()
								{ DecideFirstEngagement(EMilStrategicBattleResolutionMode::TacticalPlayer); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Battle-Paket erstellen"), [this]() { MaterializeFirstBattlePackage(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Taktisches Gefecht starten"), [this]() { StartFirstTacticalBattle(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Battle-Paket aufloesen"), [this]() { ResolveFirstBattlePackage(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Paket exportieren"), [this]() { ExportFirstBattlePackage(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Taktik-Bericht laden"), [this]() { ImportBattleReport(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Bericht anwenden"), [this]() { ApplyFirstBattleReport(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(STextBlock).AutoWrapText(true)
							.Text_Lambda([this]() { return FText::FromString(OperationsText()); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 6)
						[
							SNew(SBorder).Padding(FMargin(0, 1)).BorderBackgroundColor(FLinearColor(0.2f, 0.25f, 0.3f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 6)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
							.Text(FText::FromString(TEXT("LOGISTIK")))
							.ColorAndOpacity(FLinearColor(0.35f, 0.95f, 0.65f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							ToolButton(TEXT("Logistik-KI planen"), [this]() { RunLogisticsPlanner(); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
							{
								return FText::FromString(LogisticsSelectionText());
							})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
						[
							SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.68f, 0.78f, 0.72f))
							.Text_Lambda([this]() { return FText::FromString(LogisticsAIText()); })
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 18, 0, 4)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))
							.Text(FText::FromString(TEXT("Letztes Ereignis")))
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).AutoWrapText(true).Text_Lambda([this]()
							{
								if (!Session.PoliticalEvents.IsEmpty())
								{
									const FMilPoliticalEvent& Event = Session.PoliticalEvents.Last();
									return FText::FromString(FString::Printf(TEXT("%s · %s · r%d\n%s"),
										*Event.Time.ToString(TEXT("%d.%m. %H:%M")), *Event.EventType.ToString(),
										Event.Revision, *Event.Message));
								}
								if (Session.Events.IsEmpty()) return FText::FromString(TEXT("Noch kein Ereignis."));
								const FMilStrategicEvent& Event = Session.Events.Last();
								return FText::FromString(FString::Printf(TEXT("%s · %s\n%s"),
									*Event.Time.ToString(TEXT("%d.%m. %H:%M")), *Event.FormationId.ToString(), *Event.Message));
							})
						]
						]
					]
				]
			]
			+ SGridPanel::Slot(2, 0)
			[
				SNew(SBox).WidthOverride(FMilWorldMapWorkspaceLayout::RightOverlayWidth)
				[
					SNew(SBorder).Padding(10.f)
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
						[
							SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
							.Text(FText::FromString(TEXT("OVERLAYS")))
							.ColorAndOpacity(FLinearColor(0.55f, 0.85f, 1.f))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Staatsgrenzen"), [this]() { if (MapView.IsValid()) MapView->SetAdministrativeBoundariesVisible(!MapView->AreAdministrativeBoundariesVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Gradnetz"), [this]() { if (MapView.IsValid()) MapView->SetGridVisible(!MapView->IsGridVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Ansprueche"), [this]() { if (MapView.IsValid()) MapView->SetClaimsVisible(!MapView->AreClaimsVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Kontrolle"), [this]() { if (MapView.IsValid()) MapView->SetControlVisible(!MapView->IsControlVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Beziehungen"), [this]() { if (MapView.IsValid()) MapView->SetPoliticalRelationsVisible(!MapView->ArePoliticalRelationsVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Buendnisse"), [this]() { if (MapView.IsValid()) MapView->SetAlliancesVisible(!MapView->AreAlliancesVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Zugang"), [this]() { if (MapView.IsValid()) MapView->SetAccessVisible(!MapView->IsAccessVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Spannung"), [this]() { if (MapView.IsValid()) MapView->SetTensionVisible(!MapView->IsTensionVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Infrastruktur"), [this]() { if (MapView.IsValid()) MapView->SetInfrastructureVisible(!MapView->IsInfrastructureVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Strasse"), [this]() { if (MapView.IsValid()) MapView->SetTransportModeVisible(EMilTransportMode::Road, !MapView->IsTransportModeVisible(EMilTransportMode::Road)); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Bahn"), [this]() { if (MapView.IsValid()) MapView->SetTransportModeVisible(EMilTransportMode::Rail, !MapView->IsTransportModeVisible(EMilTransportMode::Rail)); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Wasser"), [this]() { if (MapView.IsValid()) MapView->SetTransportModeVisible(EMilTransportMode::Water, !MapView->IsTransportModeVisible(EMilTransportMode::Water)); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Streitkraefte"), [this]() { if (MapView.IsValid()) MapView->SetFormationsVisible(!MapView->AreFormationsVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Fronten"), [this]() { if (MapView.IsValid()) MapView->SetFrontsVisible(!MapView->AreFrontsVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Versorgung"), [this]() { if (MapView.IsValid()) MapView->SetSupplyVisible(!MapView->IsSupplyVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Nachschubrouten"), [this]() { if (MapView.IsValid()) MapView->SetLogisticsRoutesVisible(!MapView->AreLogisticsRoutesVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Kapazitaet"), [this]() { if (MapView.IsValid()) MapView->SetCapacityVisible(!MapView->IsCapacityVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Logistikstandorte"), [this]() { if (MapView.IsValid()) MapView->SetLogisticsSitesVisible(!MapView->AreLogisticsSitesVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight()
						[ ToolButton(TEXT("Engpaesse/Stoerungen"), [this]() { if (MapView.IsValid()) MapView->SetLogisticsDisruptionsVisible(!MapView->AreLogisticsDisruptionsVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 4)
						[ ToolButton(TEXT("Bereitschaft"), [this]() { ToggleUnitValueOverlay(TEXT("Readiness")); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Personal"), [this]() { ToggleUnitValueOverlay(TEXT("Personnel")); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Ausrüstung"), [this]() { ToggleUnitValueOverlay(TEXT("Equipment")); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Mobilität"), [this]() { ToggleUnitValueOverlay(TEXT("Mobility")); }) ]
						+ SVerticalBox::Slot().AutoHeight()
						[ ToolButton(TEXT("Fähigkeitslücke"), [this]() { ToggleUnitValueOverlay(TEXT("CapabilityGap")); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 4)
						[ ToolButton(TEXT("Auftraege"), [this]() { if (MapView.IsValid()) MapView->SetOperationOrdersVisible(!MapView->AreOperationOrdersVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
						[ ToolButton(TEXT("Gefechte"), [this]() { if (MapView.IsValid()) MapView->SetEngagementsVisible(!MapView->AreEngagementsVisible()); }) ]
						+ SVerticalBox::Slot().AutoHeight()
						[ ToolButton(TEXT("Aufklaerung"), [this]() { if (MapView.IsValid()) MapView->SetReconnaissanceVisible(!MapView->IsReconnaissanceVisible()); }) ]
					]
				]
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor(0.6f, 0.68f, 0.72f))
			.Text_Lambda([this]()
			{
				return FText::FromString(FString::Printf(TEXT("%s  Zeit %s  Zoom %.2fx"), *Status,
					*Session.GetCurrentTime().ToString(TEXT("%d.%m.%Y %H:%M")), MapView.IsValid() ? MapView->GetZoom() : 1.0));
			})
		]
	];
	RefreshMapView();
}

void SMilWorldMap::SelectFeature(FName RegionId, FName SeaAreaId, FName NodeId, FName FormationId)
{
	SelectedRegionId = RegionId;
	SelectedSeaAreaId = SeaAreaId;
	SelectedNodeId = NodeId;
	SelectedFormationId = FormationId;
	if (bForcePackageLoaded) SelectedActorId = FMilWorldMapWorkspaceLayout::ResolveActorForSelection(
		Document, ForcePackage, Session, RegionId, NodeId, FormationId, SelectedActorId);
	RefreshMapView();
}

void SMilWorldMap::ShowExampleRoute()
{
	if (Document.TransportLinks.IsEmpty())
	{
		Status = TEXT("Keine Verkehrsverbindungen im Paket.");
		return;
	}
	const FMilTransportLink& Example = Document.TransportLinks[0];
	FMilRouteRequest Request;
	Request.FromNodeId = Example.FromNodeId;
	Request.ToNodeId = Example.ToNodeId;
	Request.AllowedModes.Add(Example.Mode);
	Request.bAllowModeChanges = false;
	FMilRouteResult Route;
	if (Document.FindRoute(Request, Session.InfrastructureStates, Route))
	{
		Status = FString::Printf(TEXT("%sroute %s - %s: %.0f km, %.1f h, Engpass %.0f."),
			*LexToString(Example.Mode), *Example.FromNodeId.ToString(), *Example.ToNodeId.ToString(),
			Route.LengthKm, Route.TravelHours, Route.BottleneckCapacity);
		if (MapView.IsValid()) MapView->SetHighlightedRoute(Route.NodeIds);
	}
	else
	{
		Status = TEXT("Keine durchgehende Strassenroute gefunden.");
		if (MapView.IsValid()) MapView->SetHighlightedRoute(TArray<FName>());
	}
}

void SMilWorldMap::RunSearch()
{
	const FString Query = SearchBox.IsValid() ? SearchBox->GetText().ToString() : FString();
	if (bForcePackageLoaded)
	{
		const TArray<FMilStrategicFormationSearchResult> Formations =
			ForcePackage.SearchFormations(Query, SelectedActorId, NAME_None, 20);
		if (!Formations.IsEmpty())
		{
			SelectedFormationId = Formations[0].FormationId;
			if (MapView.IsValid()) MapView->FocusFormation(SelectedFormationId);
			Status = FString::Printf(TEXT("Streitkraeftesuche '%s': %d Treffer fuer %s; %s ausgewaehlt."),
				*Query, Formations.Num(), *SelectedActorId.ToString(), *Formations[0].DisplayName);
			return;
		}
	}
	const TArray<FMilWorldMapSearchResult> Results = MilSim::WorldMap::Tools::Search(Document, Query, 20);
	if (Results.IsEmpty())
	{
		Status = FString::Printf(TEXT("Keine Weltkartenobjekte fuer '%s' gefunden."), *Query);
		return;
	}
	const FMilWorldMapSearchResult& First = Results[0];
	const bool bFocused = MapView.IsValid() && MapView->FocusFeature(First.Kind, First.Id);
	Status = FString::Printf(TEXT("Suche '%s': %d Treffer; erster Treffer %s (%s)%s."), *Query, Results.Num(),
		*First.DisplayName, *First.Id.ToString(), bFocused ? TEXT(" fokussiert") : TEXT(" nicht kartierbar"));
}

FString SMilWorldMap::NewGameSelectionText() const
{
	if (!bFreePlayPackageLoaded) return TEXT("Freies-Spiel-Paket nicht verfuegbar.");
	const FMilFreePlayScenarioDefinition* Scenario = FreePlayPackage.FindScenario(NewGameSelection.ScenarioId);
	const FMilFreePlayDifficultyDefinition* Difficulty = FreePlayPackage.FindDifficulty(NewGameSelection.DifficultyId);
	const FMilStrategicActorDefinition* Actor = ForcePackage.FindActor(NewGameSelection.PlayerActorId);
	if (!Scenario) return TEXT("Keine gueltige Szenarioauswahl.");
	const FString Running = Session.FreePlay.bEnabled
		? FString::Printf(TEXT("\nAktiv: %s / Seed %d"), *Session.FreePlay.SessionId.ToString(), Session.FreePlay.RandomSeed)
		: FString();
	return FString::Printf(TEXT("Szenario: %s\nSpieler: %s\nSchwierigkeit: %s\nZeitraum: %s - %s\nSeed: %d%s"),
		*Scenario->DisplayName, Actor ? *Actor->DisplayName : *NewGameSelection.PlayerActorId.ToString(),
		Difficulty ? *Difficulty->DisplayName : *NewGameSelection.DifficultyId.ToString(),
		*Scenario->StartsAt.ToString(TEXT("%d.%m.%Y %H:%M")),
		*Scenario->EndsAt.ToString(TEXT("%d.%m.%Y %H:%M")), NewGameSelection.RandomSeed, *Running);
}

void SMilWorldMap::CycleNewGameScenario()
{
	if (!bFreePlayPackageLoaded || FreePlayPackage.Scenarios.IsEmpty()) return;
	const int32 Index = FreePlayPackage.Scenarios.IndexOfByPredicate([this](const auto& Scenario)
	{
		return Scenario.Id == NewGameSelection.ScenarioId;
	});
	const FMilFreePlayScenarioDefinition& Scenario =
		FreePlayPackage.Scenarios[(FMath::Max(Index, -1) + 1) % FreePlayPackage.Scenarios.Num()];
	NewGameSelection.ScenarioId = Scenario.Id;
	NewGameSelection.PlayerActorId = Scenario.DefaultPlayerActorId;
	NewGameSelection.DifficultyId = Scenario.DefaultDifficultyId;
	Status = FString::Printf(TEXT("Szenario gewaehlt: %s."), *Scenario.DisplayName);
}

void SMilWorldMap::CycleNewGameActor()
{
	const FMilFreePlayScenarioDefinition* Scenario = bFreePlayPackageLoaded
		? FreePlayPackage.FindScenario(NewGameSelection.ScenarioId) : nullptr;
	if (!Scenario || Scenario->PlayableActorIds.IsEmpty()) return;
	const int32 Index = Scenario->PlayableActorIds.IndexOfByKey(NewGameSelection.PlayerActorId);
	NewGameSelection.PlayerActorId =
		Scenario->PlayableActorIds[(FMath::Max(Index, -1) + 1) % Scenario->PlayableActorIds.Num()];
	const FMilStrategicActorDefinition* Actor = ForcePackage.FindActor(NewGameSelection.PlayerActorId);
	Status = FString::Printf(TEXT("Spielerakteur gewaehlt: %s."),
		Actor ? *Actor->DisplayName : *NewGameSelection.PlayerActorId.ToString());
}

void SMilWorldMap::CycleNewGameDifficulty()
{
	const FMilFreePlayScenarioDefinition* Scenario = bFreePlayPackageLoaded
		? FreePlayPackage.FindScenario(NewGameSelection.ScenarioId) : nullptr;
	if (!Scenario || Scenario->DifficultyIds.IsEmpty()) return;
	const int32 Index = Scenario->DifficultyIds.IndexOfByKey(NewGameSelection.DifficultyId);
	NewGameSelection.DifficultyId =
		Scenario->DifficultyIds[(FMath::Max(Index, -1) + 1) % Scenario->DifficultyIds.Num()];
	const FMilFreePlayDifficultyDefinition* Difficulty =
		FreePlayPackage.FindDifficulty(NewGameSelection.DifficultyId);
	Status = FString::Printf(TEXT("Schwierigkeit gewaehlt: %s."),
		Difficulty ? *Difficulty->DisplayName : *NewGameSelection.DifficultyId.ToString());
}

void SMilWorldMap::StartNewFreePlay()
{
	if (!bFreePlayPackageLoaded)
	{
		Status = TEXT("Freies Spiel kann ohne gueltiges WK8-Paket nicht gestartet werden.");
		return;
	}
	FMilWorldMapSession NewSession;
	FString Error;
	if (!MilSim::WorldMap::StartFreePlaySession(Document, ForcePackage, PoliticsPackage, LogisticsPackage,
		UnitValuesPackage, OperationsPackage, FreePlayPackage, NewGameSelection, NewSession, &Error))
	{
		Status = FString::Printf(TEXT("Spielstart abgelehnt: %s"), *Error);
		return;
	}
	Session = MoveTemp(NewSession);
	SelectedActorId = Session.FreePlay.PlayerActorId;
	SelectedRegionId = NAME_None;
	SelectedSeaAreaId = NAME_None;
	SelectedNodeId = NAME_None;
	SelectedFormationId = NAME_None;
	Status = FString::Printf(TEXT("WK8-M2 gestartet: %s als %s auf %s (Seed %d)."),
		*Session.FreePlay.ScenarioId.ToString(), *SelectedActorId.ToString(),
		*Session.FreePlay.DifficultyId.ToString(), Session.FreePlay.RandomSeed);
	RefreshMapView();
}

FString SMilWorldMap::FreePlayGoalsText() const
{
	if (!Session.FreePlay.bEnabled) return TEXT("Noch kein Freies Spiel gestartet.");
	TArray<FString> Rows;
	const double TotalHours = (Session.FreePlay.EndsAt - Session.FreePlay.StartedAt).GetTotalHours();
	const double ElapsedHours = (Session.CurrentTime - Session.FreePlay.StartedAt).GetTotalHours();
	const double TimeProgress = TotalHours > UE_DOUBLE_SMALL_NUMBER
		? FMath::Clamp(ElapsedHours / TotalHours, 0.0, 1.0) : 0.0;
	Rows.Add(FString::Printf(TEXT("LAGE\n%s · Zeit %.0f %% · Schritt r%d · %s"),
		*Session.CurrentTime.ToString(TEXT("%d.%m.%Y %H:%M")), TimeProgress * 100.0,
		Session.StrategicStepRevision, Session.bPaused ? TEXT("pausiert") : TEXT("laufend")));
	for (const FMilFreePlayVictoryConditionState& State : Session.FreePlay.VictoryConditionStates)
	{
		Rows.Add(FString::Printf(TEXT("%s%s: %.0f %%\n%s"), State.bRequired ? TEXT("[Pflicht] ") : TEXT(""),
			*State.ConditionId.ToString(), State.Progress * 100.0, *State.Explanation));
	}
	if (Rows.Num() == 1) Rows.Add(TEXT("Ziele noch nicht ausgewertet."));
	const FMilFreePlayScenarioDefinition* Scenario = bFreePlayPackageLoaded
		? FreePlayPackage.FindScenario(Session.FreePlay.ScenarioId) : nullptr;
	const FMilFreePlayEventDefinition* NextEvent = nullptr;
	if (Scenario)
	{
		for (const FMilFreePlayEventDefinition& Event : Scenario->Events)
		{
			const bool bApplied = Session.FreePlay.EventApplications.ContainsByPredicate(
				[&Event](const auto& Application) { return Application.EventId == Event.Id; });
			if (!bApplied && (!NextEvent || Event.TriggerAt < NextEvent->TriggerAt
				|| (Event.TriggerAt == NextEvent->TriggerAt && Event.Id.ToString() < NextEvent->Id.ToString())))
			{
				NextEvent = &Event;
			}
		}
	}
	Rows.Add(NextEvent
		? FString::Printf(TEXT("NAECHSTES EREIGNIS\n%s · %s\n%s"),
			*NextEvent->TriggerAt.ToString(TEXT("%d.%m.%Y %H:%M")), *NextEvent->DisplayName, *NextEvent->Description)
		: TEXT("NAECHSTES EREIGNIS\nKeine offenen Szenarioereignisse."));
	if (!Session.FreePlay.EventApplications.IsEmpty())
	{
		TArray<FString> EventRows;
		const int32 First = FMath::Max(0, Session.FreePlay.EventApplications.Num() - 6);
		for (int32 Index = First; Index < Session.FreePlay.EventApplications.Num(); ++Index)
		{
			const FMilFreePlayEventApplication& Application = Session.FreePlay.EventApplications[Index];
			EventRows.Add(FString::Printf(TEXT("%s · %s\n%s"),
				*Application.AppliedAt.ToString(TEXT("%d.%m. %H:%M")), *Application.EventId.ToString(),
				*Application.Explanation));
		}
		Rows.Add(FString::Printf(TEXT("EREIGNISSE (%d)\n%s"), Session.FreePlay.EventApplications.Num(),
			*FString::Join(EventRows, TEXT("\n"))));
	}
	if (Session.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed)
	{
		const TCHAR* Outcome = Session.FreePlay.PlayerOutcome == EMilFreePlayOutcome::Victory ? TEXT("Sieg")
			: Session.FreePlay.PlayerOutcome == EMilFreePlayOutcome::Defeat ? TEXT("Niederlage") : TEXT("Unentschieden");
		Rows.Add(FString::Printf(TEXT("ABSCHLUSSBERICHT: %s\n%s\n%d Schritte · %d Ereignisse · %d Gefechtsberichte"),
			Outcome, *Session.FreePlay.CompletionReason, Session.StrategicStepRevision,
			Session.FreePlay.EventApplications.Num(), Session.BattleReports.Num()));
	}
	return FString::Join(Rows, TEXT("\n\n"));
}

void SMilWorldMap::EvaluateFreePlayGoals()
{
	if (!bFreePlayPackageLoaded || !Session.FreePlay.bEnabled)
	{
		Status = TEXT("Zielauswertung benoetigt ein gestartetes Freies Spiel.");
		return;
	}
	FString Error;
	if (!MilSim::WorldMap::EvaluateFreePlayVictoryConditions(Document, ForcePackage, LogisticsPackage,
		UnitValuesPackage, OperationsPackage, FreePlayPackage, Session, &Error))
	{
		Status = FString::Printf(TEXT("Zielauswertung abgelehnt: %s"), *Error);
		return;
	}
	Status = Session.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed
		? FString::Printf(TEXT("WK8-M3 abgeschlossen: %s"), *Session.FreePlay.CompletionReason)
		: FString::Printf(TEXT("WK8-M3: %d Ziele in Revision %d ausgewertet."),
			Session.FreePlay.VictoryConditionStates.Num(), Session.FreePlay.EvaluationRevision);
}

void SMilWorldMap::CycleActor()
{
	if (!bForcePackageLoaded || ForcePackage.Actors.IsEmpty()) return;
	int32 CurrentIndex = ForcePackage.Actors.IndexOfByPredicate([this](const FMilStrategicActorDefinition& Actor)
	{
		return Actor.Id == SelectedActorId;
	});
	for (int32 Offset = 1; Offset <= ForcePackage.Actors.Num(); ++Offset)
	{
		const FMilStrategicActorDefinition& Candidate =
			ForcePackage.Actors[(FMath::Max(CurrentIndex, -1) + Offset) % ForcePackage.Actors.Num()];
		if (!Candidate.bPlayable) continue;
		SelectedActorId = Candidate.Id;
		const FMilStrategicActorState* State = Session.FindActorState(SelectedActorId);
		Status = FString::Printf(TEXT("Akteur: %s (%s), %d Formationen."), *Candidate.DisplayName,
			State ? *LexToString(State->ControlMode) : TEXT("ohne Zustand"),
			ForcePackage.SearchFormations(TEXT(""), SelectedActorId).Num());
		RefreshMapView();
		return;
	}
}

void SMilWorldMap::SelectParentFormation()
{
	if (!bForcePackageLoaded) return;
	const FMilStrategicFormation* Formation = Session.FindFormation(SelectedFormationId);
	const FMilStrategicFormationDefinition* Definition = Formation
		? ForcePackage.FindFormation(Formation->FormationDefinitionId) : nullptr;
	if (!Formation || !Definition) return;
	const FName ParentId = Formation->OperationalParentFormationId.IsNone()
		? Definition->ParentFormationId : Formation->OperationalParentFormationId;
	if (ParentId.IsNone())
	{
		Status = TEXT("Ausgewaehlte Formation ist ein Wurzelverband.");
		return;
	}
	SelectedFormationId = ParentId;
	if (MapView.IsValid()) MapView->FocusFormation(ParentId);
}

void SMilWorldMap::SelectFirstChildFormation()
{
	if (!bForcePackageLoaded) return;
	const TArray<const FMilStrategicFormationDefinition*> Children =
		ForcePackage.GetChildFormations(SelectedFormationId);
	if (Children.IsEmpty())
	{
		Status = TEXT("Ausgewaehlte Formation besitzt keine Weltkarten-Kinder.");
		return;
	}
	SelectedFormationId = Children[0]->Id;
	if (MapView.IsValid()) MapView->FocusFormation(SelectedFormationId);
}

void SMilWorldMap::RunTechnicalController()
{
	if (!bForcePackageLoaded) return;
	TArray<FName> Goals;
	for (const FMilInfrastructureNode& Node : Document.InfrastructureNodes)
	{
		if (Node.Importance >= 7) Goals.Add(Node.Id);
	}
	const int32 Issued = Session.IssueTechnicalActorOrders(Document, ForcePackage, SelectedActorId, Goals, 8, 37);
	RefreshMapView();
	const FMilStrategicActorState* State = Session.FindActorState(SelectedActorId);
	Status = FString::Printf(TEXT("Technischer Controller %s: %d Zielverlegungen; Steuerung %s. Keine Diplomatie, kein Gefecht."),
		*SelectedActorId.ToString(), Issued, State ? *LexToString(State->ControlMode) : TEXT("fehlt"));
}

void SMilWorldMap::RunLogisticsPlanner()
{
	if (!bForcePackageLoaded || !bPoliticsPackageLoaded || !bLogisticsPackageLoaded) return;
	const int32 Before = Session.LogisticsAIDecisions.Num();
	const int32 Executed = Session.RunLogisticsAI(
		Document, ForcePackage, PoliticsPackage, LogisticsPackage, 73, 12);
	const int32 Planned = Session.LogisticsAIDecisions.Num() - Before;
	RefreshMapView();
	Status = FString::Printf(TEXT("WK5-M7 Logistik-KI: %d Entscheidungen, %d ausgefuehrt; nur faellige AI-Akteure."),
		Planned, Executed);
}

void SMilWorldMap::ShowImportReport()
{
	FMilWorldMapImportReport Report;
	FString Error;
	if (!FMilWorldMapImportReport::LoadJsonFile(
		FPaths::ProjectContentDir() / TEXT("MilSim/WorldMap/WK2_CentralEurope.import.json"), Report, &Error))
	{
		Status = Error;
		return;
	}
	TArray<FString> Errors;
	const bool bValid = Report.ValidateAgainst(Document, Errors);
	Status = FString::Printf(TEXT("Importbericht: %s; %d Quellen, %d Warnungen, %d Fehler; %d Knoten, %d Verbindungen."),
		bValid ? TEXT("gueltig") : *FString::Join(Errors, TEXT("; ")), Report.SourceFiles.Num(), Report.Warnings.Num(),
		Report.Errors.Num(), Report.Counts.FindRef(TEXT("infrastructureNodes")), Report.Counts.FindRef(TEXT("transportLinks")));
}

void SMilWorldMap::ShiftExampleFront()
{
	FMilFrontLine* Front = Session.FrontLines.FindByPredicate([](const FMilFrontLine& Candidate)
	{
		return Candidate.Id == TEXT("front:fictional:wk2-regional-slice");
	});
	if (!Front && !Session.FrontLines.IsEmpty()) Front = &Session.FrontLines[0];
	if (!Front || Front->Points.Num() < 3)
	{
		Status = TEXT("Beispielfront fehlt oder ist ungueltig.");
		return;
	}
	FMilGeoCoordinate NewMiddle = Front->Points[1];
	NewMiddle.Latitude += 0.12;
	const FName FrontId = Front->Id;
	if (Session.MoveFrontPoint(FrontId, 1, NewMiddle, TEXT("Manuelle Verschiebung in der Weltkartenansicht")))
	{
		RefreshMapView();
		Front = Session.FrontLines.FindByPredicate([FrontId](const FMilFrontLine& Candidate) { return Candidate.Id == FrontId; });
		Status = FString::Printf(TEXT("Frontpunkt nach Norden verschoben; Revision %d. Verwaltungsgrenzen bleiben unveraendert."),
			Front ? Front->Revision : -1);
	}
}

void SMilWorldMap::AdvanceSixHours()
{
	if (!bFreePlayPackageLoaded || !Session.FreePlay.bEnabled)
	{
		Status = TEXT("Gemeinsamer Zeitschritt benoetigt ein gestartetes Freies Spiel.");
		return;
	}
	FMilStrategicStepRecord Record;
	FString Error;
	if (!MilSim::WorldMap::AdvanceFreePlayStrategicStep(Document, ForcePackage, PoliticsPackage,
		LogisticsPackage, UnitValuesPackage, OperationsPackage, FreePlayPackage, 6.0, Session, Record, &Error))
	{
		Status = FString::Printf(TEXT("Strategischer Schritt abgelehnt: %s"), *Error);
		return;
	}
	RefreshMapView();
	Status = Session.FreePlay.Lifecycle == EMilFreePlayLifecycle::Completed
		? FString::Printf(TEXT("WK8-M4 Schritt %d abgeschlossen; %s"),
			Record.Revision, *Session.FreePlay.CompletionReason)
		: FString::Printf(TEXT("WK8-M4 Schritt %d: %.2f h, Seed %d; Phasen %d/%d/%d/%d/%d/%d/%d Aenderungen."),
			Record.Revision, Record.Hours, Record.Seed,
			Record.Phases[0].ChangeCount, Record.Phases[1].ChangeCount, Record.Phases[2].ChangeCount,
			Record.Phases[3].ChangeCount, Record.Phases[4].ChangeCount, Record.Phases[5].ChangeCount,
			Record.Phases[6].ChangeCount);
}

void SMilWorldMap::TogglePause()
{
	Session.bPaused = !Session.bPaused;
	Status = Session.bPaused ? TEXT("Strategische Zeit pausiert.") : TEXT("Strategische Zeit laeuft.");
}

FString SMilWorldMap::SessionFilePath() const
{
	return FPaths::ProjectSavedDir() / TEXT("WorldMap/WorldMap_QuickSave.json");
}

FString SMilWorldMap::BattlePackageFilePath() const
{
	return FPaths::ProjectSavedDir() / TEXT("WorldMap/WK7_BattlePackage.json");
}

FString SMilWorldMap::BattleReportFilePath() const
{
	return FPaths::ProjectSavedDir() / TEXT("WorldMap/WK7_BattleReport.json");
}

FString SMilWorldMap::BattleReturnSessionFilePath() const
{
	return FPaths::ProjectSavedDir() / TEXT("WorldMap/GS_ActiveBattleSession.json");
}

void SMilWorldMap::SaveSession()
{
	IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("WorldMap")), true);
	FString Error;
	Status = Session.SaveJsonFile(SessionFilePath(), &Error)
		? FString::Printf(TEXT("WK7-M8: Session gespeichert (%d Verbaende, %d Gefechtsberichte)."),
			Session.Formations.Num(), Session.BattleReports.Num())
		: Error;
}

void SMilWorldMap::LoadSession()
{
	FMilWorldMapSession Loaded;
	FString Error;
	const bool bLoaded = bOperationsPackageLoaded
		? FMilWorldMapSession::LoadJsonFile(SessionFilePath(), Document, ForcePackage, PoliticsPackage,
			LogisticsPackage, UnitValuesPackage, OperationsPackage, Loaded, &Error)
		: bPoliticsPackageLoaded && bLogisticsPackageLoaded && bUnitValuesPackageLoaded
		? FMilWorldMapSession::LoadJsonFile(SessionFilePath(), Document, ForcePackage, PoliticsPackage,
			LogisticsPackage, UnitValuesPackage, Loaded, &Error)
		: bPoliticsPackageLoaded && bLogisticsPackageLoaded
		? FMilWorldMapSession::LoadJsonFile(SessionFilePath(), Document, ForcePackage, PoliticsPackage,
			LogisticsPackage, Loaded, &Error)
		: bPoliticsPackageLoaded
		? FMilWorldMapSession::LoadJsonFile(SessionFilePath(), Document, ForcePackage, PoliticsPackage, Loaded, &Error)
		: bForcePackageLoaded
			? FMilWorldMapSession::LoadJsonFile(SessionFilePath(), Document, ForcePackage, Loaded, &Error)
			: FMilWorldMapSession::LoadJsonFile(SessionFilePath(), Document, Loaded, &Error);
	if (!bLoaded)
	{
		Status = Error;
		return;
	}
	Session = MoveTemp(Loaded);
	SelectedFormationId = NAME_None;
	RefreshMapView();
	Status = FString::Printf(TEXT("WK7-M8: Session geladen (%d Verbaende, %d Gefechtsberichte, %d Ruecklaeufe)."),
		Session.Formations.Num(), Session.BattleReports.Num(), Session.BattleReportApplications.Num());
}

void SMilWorldMap::ValidateSession()
{
	TArray<FString> Errors;
	int32 ActiveAssignmentCount = 0;
	for (const FMilStrategicFrontAssignment& Assignment : Session.FrontAssignments)
		ActiveAssignmentCount += Assignment.bActive ? 1 : 0;
	const bool bValid = bOperationsPackageLoaded
		? Session.Validate(Document, ForcePackage, PoliticsPackage, LogisticsPackage,
			UnitValuesPackage, OperationsPackage, Errors)
		: bPoliticsPackageLoaded && bLogisticsPackageLoaded && bUnitValuesPackageLoaded
		? Session.Validate(Document, ForcePackage, PoliticsPackage, LogisticsPackage, UnitValuesPackage, Errors)
		: bPoliticsPackageLoaded && bLogisticsPackageLoaded
		? Session.Validate(Document, ForcePackage, PoliticsPackage, LogisticsPackage, Errors)
		: bPoliticsPackageLoaded
		? Session.Validate(Document, ForcePackage, PoliticsPackage, Errors)
		: bForcePackageLoaded ? Session.Validate(Document, ForcePackage, Errors) : Session.Validate(Document, Errors);
	Status = bValid
		? FString::Printf(TEXT("WK7-M8: Session gueltig; %d Abschnitte, %d Zuweisungen, %d Auftraege, %d Ruecklaeufe."),
			Session.FrontSections.Num(), ActiveAssignmentCount, Session.OperationOrders.Num(),
			Session.BattleReportApplications.Num())
		: FString::Printf(TEXT("Sessionfehler: %s"), *FString::Join(Errors, TEXT("; ")));
}

void SMilWorldMap::IssueVerticalSliceOrders()
{
	const int32 FormationCount = Document.InfrastructureNodes.IsEmpty() ? 0 : 50;
	const int32 Orders = Session.InitializeRegionalSlice(Document, FormationCount, 16);
	if (FormationCount > 0 && Document.PackageId == TEXT("package:central-europe-pilot"))
	{
		Status = FString::Printf(TEXT("WK2-M7: regionaler Vertical-Slice mit %d Verbaenden, %d Marschauftraegen und fiktiver Uebungslage."),
			Session.Formations.Num(), Orders);
	}
}

void SMilWorldMap::RefreshMapView()
{
	if (!MapView.IsValid()) return;
	MapView->SetSessionData(Session);
	if (bForcePackageLoaded) MapView->SetPoliticalData(ForcePackage, Session, SelectedActorId);
	if (bLogisticsPackageLoaded) MapView->SetLogisticsData(LogisticsPackage, Session, SelectedActorId);
	if (bUnitValuesPackageLoaded && !ActiveUnitValueOverlay.IsNone())
	{
		MapView->SetUnitValueOverlay(ActiveUnitValueOverlay,
			FMilWorldMapWorkspaceLayout::BuildUnitValueOverlayValues(
				Session, LogisticsPackage, UnitValuesPackage, ActiveUnitValueOverlay));
	}
	else MapView->SetUnitValueOverlay(NAME_None, {});
}

void SMilWorldMap::ToggleUnitValueOverlay(FName OverlayId)
{
	ActiveUnitValueOverlay = ActiveUnitValueOverlay == OverlayId ? NAME_None : OverlayId;
	RefreshMapView();
}

FString SMilWorldMap::UnitValueSelectionText() const
{
	if (!bUnitValuesPackageLoaded) return TEXT("Einheitenwertepaket nicht geladen.");
	return FMilWorldMapWorkspaceLayout::BuildUnitValueDetailText(
		Session, LogisticsPackage, UnitValuesPackage, SelectedFormationId);
}

FString SMilWorldMap::UnitValueComparisonText() const
{
	if (!bUnitValuesPackageLoaded || SelectedFormationId.IsNone()) return TEXT("Vergleich: keine Auswahl.");
	const FMilStrategicFormation* Selected = Session.FindFormation(SelectedFormationId);
	const FMilStrategicFormation* Other = Selected ? Session.Formations.FindByPredicate(
		[Selected](const FMilStrategicFormation& Candidate)
		{
			return Candidate.Id != Selected->Id && Candidate.ActorId == Selected->ActorId
				&& Candidate.Condition.ReadinessBase.Revision > 0;
		}) : nullptr;
	return Other ? FMilWorldMapWorkspaceLayout::BuildUnitValueComparisonText(
		Session, LogisticsPackage, UnitValuesPackage, SelectedFormationId, Other->Id)
		: TEXT("Vergleich: kein zweiter bekannter Verband.");
}

void SMilWorldMap::IssueExampleOperation()
{
	if (!bOperationsPackageLoaded)
	{
		Status = TEXT("WK7-Operationspaket ist nicht geladen.");
		return;
	}
	const FMilStrategicFormation* Formation = Session.FindFormation(SelectedFormationId);
	if (!Formation)
	{
		Formation = Session.Formations.FindByPredicate([this](const FMilStrategicFormation& Candidate)
		{
			return Candidate.ActorId == SelectedActorId
				&& Candidate.Condition.Availability == EMilStrategicAvailability::Active;
		});
	}
	if (!Formation)
	{
		Status = TEXT("Kein einsatzfaehiger Verband des ausgewaehlten Akteurs gefunden.");
		return;
	}
	const FMilStrategicFrontSection* Section = Session.FrontSections.FindByPredicate(
		[Formation](const FMilStrategicFrontSection& Candidate)
		{
			return Candidate.SideAActorId == Formation->ActorId || Candidate.SideBActorId == Formation->ActorId;
		});
	const FMilStrategicActorState* ActorState = Session.FindActorState(Formation->ActorId);
	if (!Section || !ActorState)
	{
		Status = TEXT("Verband besitzt keinen befehlbaren Frontabschnitt.");
		return;
	}
	const FName AssignmentId(*FString::Printf(TEXT("front-assignment:%s"), *Formation->Id.ToString()));
	const FMilStrategicFrontAssignment* ExistingAssignment = Session.FindFrontAssignment(AssignmentId);
	FString Error;
	if (!Session.SetFrontAssignment(ForcePackage, OperationsPackage, Formation->ActorId,
		ActorState->ControlMode, AssignmentId, Section->Id, Formation->Id,
		EMilStrategicFrontAssignmentRole::MainEffort, 0.5, Session.CurrentTime,
		Session.CurrentTime + FTimespan::FromDays(7.0), ExistingAssignment ? ExistingAssignment->Revision : 0,
		TEXT("WK7-M3 Bedienprobe: Verband dem Frontabschnitt zugewiesen"), &Error))
	{
		Status = Error;
		return;
	}
	const FName OrderId(*FString::Printf(TEXT("operation-order:%s:hold"), *Formation->Id.ToString()));
	FMilStrategicOperationOrder Order;
	if (const FMilStrategicOperationOrder* ExistingOrder = Session.FindOperationOrder(OrderId)) Order = *ExistingOrder;
	Order.Id = OrderId;
	Order.DefinitionId = TEXT("operation-order-type:hold-front");
	Order.RequestingActorId = Formation->ActorId;
	Order.SectionId = Section->Id;
	Order.FormationIds = {Formation->Id};
	Order.AssemblyNodeId = Formation->CurrentNodeId;
	Order.EarliestStart = Session.CurrentTime;
	Order.ExpectedEnd = Session.CurrentTime + FTimespan::FromDays(7.0);
	Order.MainEffort = 0.5;
	Order.RulesOfEngagementId = TEXT("roe:default-defensive");
	Order.AbortConditions.MinimumReadiness = 0.25;
	Order.AbortConditions.MinimumSupply = 0.20;
	Order.AbortConditions.LatestEnd = Order.ExpectedEnd;
	Order.Status = EMilStrategicOperationOrderStatus::Issued;
	const FMilStrategicOperationOrder* ExistingOrder = Session.FindOperationOrder(OrderId);
	if (!Session.SetOperationOrder(Document, ForcePackage, OperationsPackage, Formation->ActorId,
		ActorState->ControlMode, Order, ExistingOrder ? ExistingOrder->Revision : 0,
		TEXT("WK7-M3 Bedienprobe: Front halten ausgegeben"), &Error))
	{
		Status = Error;
		return;
	}
	SelectedFormationId = Formation->Id;
	Status = FString::Printf(TEXT("WK7-M3: %s ist %s mit Auftrag Front halten zugewiesen."),
		*Formation->DisplayName, *Section->Id.ToString());
}

FString SMilWorldMap::OperationsText() const
{
	if (!bOperationsPackageLoaded) return TEXT("Operationspaket nicht geladen.");
	TArray<FString> Rows;
	Rows.Add(FString::Printf(TEXT("Frontabschnitte: %d"), Session.FrontSections.Num()));
	for (int32 Index = Session.FreePlayStrategicAIDecisions.Num() - 1; Index >= 0; --Index)
	{
		const FMilFreePlayStrategicAIDecision& Decision = Session.FreePlayStrategicAIDecisions[Index];
		if (SelectedActorId != NAME_None && Decision.ActorId != SelectedActorId) continue;
		const TCHAR* Type = Decision.Type == EMilFreePlayStrategicAIDecisionType::ReinforceFront
			? TEXT("Front verstaerken")
			: Decision.Type == EMilFreePlayStrategicAIDecisionType::DeferForSupply
				? TEXT("wegen Versorgung vertagen")
				: Decision.Type == EMilFreePlayStrategicAIDecisionType::PreserveReserve
					? TEXT("Reserve erhalten") : TEXT("kein Frontabschnitt");
		Rows.Add(FString::Printf(TEXT("Strategische KI: %s · Prioritaet %.0f %% · %s\n%s"),
			Type, Decision.Score * 100.0, Decision.bExecuted ? TEXT("ausgefuehrt") : TEXT("nicht ausgefuehrt"),
			*Decision.Explanation));
		for (const FMilFreePlayStrategicAIFactor& Factor : Decision.Factors)
			Rows.Add(FString::Printf(TEXT("  %s: %.0f %% · %s"),
				*Factor.Id.ToString(), Factor.Value * 100.0, *Factor.Explanation));
		if (!Decision.FailureReason.IsEmpty()) Rows.Add(FString::Printf(TEXT("  Grund: %s"), *Decision.FailureReason));
		break;
	}
	for (const FMilStrategicFrontAssignment& Assignment : Session.FrontAssignments)
	{
		if (!Assignment.bActive) continue;
		const FMilStrategicFormation* Formation = Session.FindFormation(Assignment.FormationId);
		if (SelectedActorId != NAME_None && Formation && Formation->ActorId != SelectedActorId) continue;
		const TCHAR* Role = Assignment.Role == EMilStrategicFrontAssignmentRole::MainEffort ? TEXT("Schwerpunkt")
			: Assignment.Role == EMilStrategicFrontAssignmentRole::Reserve ? TEXT("Reserve")
			: Assignment.Role == EMilStrategicFrontAssignmentRole::Reconnaissance ? TEXT("Aufklaerung")
			: TEXT("Unterstuetzung");
		Rows.Add(FString::Printf(TEXT("%s: %s %.0f %% -> %s"),
			Formation ? *Formation->DisplayName : *Assignment.FormationId.ToString(), Role,
			Assignment.CommittedFraction * 100.0, *Assignment.SectionId.ToString()));
	}
	for (const FMilStrategicOperationOrder& Order : Session.OperationOrders)
	{
		if (SelectedActorId != NAME_None && Order.RequestingActorId != SelectedActorId) continue;
		const FMilStrategicOperationOrderDefinition* Definition = OperationsPackage.FindOrderDefinition(Order.DefinitionId);
		const TCHAR* StatusText = Order.Status == EMilStrategicOperationOrderStatus::Draft ? TEXT("Entwurf")
			: Order.Status == EMilStrategicOperationOrderStatus::Issued ? TEXT("Ausgegeben")
			: Order.Status == EMilStrategicOperationOrderStatus::Preparing ? TEXT("Vorbereitung")
			: Order.Status == EMilStrategicOperationOrderStatus::Active ? TEXT("Aktiv")
			: Order.Status == EMilStrategicOperationOrderStatus::Suspended ? TEXT("Ausgesetzt")
			: Order.Status == EMilStrategicOperationOrderStatus::Completed ? TEXT("Abgeschlossen")
			: TEXT("Abgebrochen");
		Rows.Add(FString::Printf(TEXT("Auftrag: %s · %s · r%d"),
			Definition ? *Definition->DisplayName : *Order.DefinitionId.ToString(), StatusText, Order.Revision));
	}
	for (const FMilStrategicEngagement& Engagement : Session.Engagements)
	{
		if (SelectedActorId != NAME_None && Engagement.SideAActorId != SelectedActorId
			&& Engagement.SideBActorId != SelectedActorId) continue;
		const TCHAR* StatusText = Engagement.Status == EMilStrategicEngagementStatus::Candidate ? TEXT("Kandidat")
			: Engagement.Status == EMilStrategicEngagementStatus::AwaitingDecision ? TEXT("Entscheidung offen")
			: Engagement.Status == EMilStrategicEngagementStatus::Resolving ? TEXT("Aufloesung")
			: Engagement.Status == EMilStrategicEngagementStatus::Completed ? TEXT("Abgeschlossen")
			: TEXT("Entfallen");
		Rows.Add(FString::Printf(TEXT("Gefecht: %s · %s · %d Verbaende\n%s"),
			*Engagement.SectionId.ToString(), StatusText, Engagement.FormationIds.Num(),
			*Engagement.TriggerExplanation));
	}
	for (const FMilStrategicBattlePackageRecord& Package : Session.BattlePackages)
	{
		const FMilStrategicEngagement* Engagement = Session.FindEngagement(Package.EngagementId);
		if (SelectedActorId != NAME_None && Engagement
			&& Engagement->SideAActorId != SelectedActorId && Engagement->SideBActorId != SelectedActorId) continue;
		const TCHAR* Mode = Package.ResolutionMode == EMilStrategicBattleResolutionMode::TacticalPlayer
			? TEXT("Taktisch Spieler") : Package.ResolutionMode == EMilStrategicBattleResolutionMode::TacticalAI
				? TEXT("Taktisch KI") : TEXT("Aggregiert");
		Rows.Add(FString::Printf(TEXT("Battle-Paket: %s · %s · %d Verbaende · %s\nKarte: %s"),
			*Package.Id.ToString(), Mode, Package.Formations.Num(),
			Package.bActive ? TEXT("aktiv") : TEXT("abgeschlossen"), *Package.MapAssetPath));
	}
	for (const FMilStrategicBattleReportRecord& Report : Session.BattleReports)
	{
		const FMilStrategicBattlePackageRecord* Package = Session.FindBattlePackage(Report.BattlePackageId);
		const FMilStrategicEngagement* Engagement = Package ? Session.FindEngagement(Package->EngagementId) : nullptr;
		if (SelectedActorId != NAME_None && Engagement
			&& Engagement->SideAActorId != SelectedActorId && Engagement->SideBActorId != SelectedActorId) continue;
		Rows.Add(FString::Printf(TEXT("Gefechtsbericht: %s · %d Phasen · %.2f km · %s\n%s"),
			*Report.Id.ToString(), Report.Phases.Num(), Report.TerritorialShiftKm,
			Report.bApplied ? TEXT("angewendet") : TEXT("offen"), *Report.Summary));
	}
	for (const FMilStrategicBattleReportApplication& Application : Session.BattleReportApplications)
		Rows.Add(FString::Printf(TEXT("Ruecklauf: %s · Front r%d · P%d/S%d/R%d/I%d"),
			*Application.Id.ToString(), Application.ResultingFrontRevision,
			Application.PersonnelEffectCount, Application.SystemEffectCount,
			Application.ResourceEffectCount, Application.InfrastructureEffectCount));
	if (Rows.Num() == 1) Rows.Add(TEXT("Noch keine Zuweisung oder kein Auftrag fuer diesen Akteur."));
	return FString::Join(Rows, TEXT("\n"));
}

void SMilWorldMap::RunContactCheck()
{
	if (!bOperationsPackageLoaded)
	{
		Status = TEXT("WK7-Operationspaket ist nicht geladen.");
		return;
	}
	FString Error;
	const int32 Changes = Session.RebuildEngagementCandidates(ForcePackage, OperationsPackage,
		TEXT("WK7-M4 manuelle Kontaktpruefung"), &Error);
	Status = Changes == INDEX_NONE ? Error
		: FString::Printf(TEXT("WK7-M4: Kontaktpruefung abgeschlossen; %d Aenderungen, %d Gefechtsdatensaetze."),
			Changes, Session.Engagements.Num());
}

void SMilWorldMap::DecideFirstEngagement(EMilStrategicBattleResolutionMode Mode)
{
	const FMilStrategicActorState* ActorState = Session.FindActorState(SelectedActorId);
	FMilStrategicEngagement* Engagement = Session.Engagements.FindByPredicate([this](const auto& Candidate)
	{
		return (Candidate.SideAActorId == SelectedActorId || Candidate.SideBActorId == SelectedActorId)
			&& (Candidate.Status == EMilStrategicEngagementStatus::Candidate
				|| Candidate.Status == EMilStrategicEngagementStatus::AwaitingDecision);
	});
	if (!ActorState || !Engagement)
	{
		Status = TEXT("Kein entscheidbarer Gefechtskandidat fuer den ausgewaehlten Akteur.");
		return;
	}
	FString Error;
	const TCHAR* ModeText = Mode == EMilStrategicBattleResolutionMode::TacticalPlayer
		? TEXT("taktisch durch Spieler") : Mode == EMilStrategicBattleResolutionMode::TacticalAI
			? TEXT("durch taktische KI") : TEXT("aggregiert");
	Status = Session.DecideEngagementResolution(ForcePackage, SelectedActorId, ActorState->ControlMode,
		Engagement->Id, Mode, Engagement->Revision,
		TEXT("WK7-M8 manuelle Wahl des Aufloesungswegs"), &Error)
		? FString::Printf(TEXT("WK7-M8: %s wird %s aufgeloest."),
			*Engagement->Id.ToString(), ModeText) : Error;
	RefreshMapView();
}

void SMilWorldMap::MaterializeFirstBattlePackage()
{
	FMilStrategicEngagement* Engagement = Session.Engagements.FindByPredicate([this](const auto& Candidate)
	{
		return (Candidate.SideAActorId == SelectedActorId || Candidate.SideBActorId == SelectedActorId)
			&& Candidate.Status == EMilStrategicEngagementStatus::Resolving;
	});
	if (!bOperationsPackageLoaded || !Engagement)
	{
		Status = TEXT("Kein entschiedenes Gefecht fuer ein Battle-Package vorhanden.");
		return;
	}
	const FName EngagementId = Engagement->Id;
	const int32 EngagementRevision = Engagement->Revision;
	FMilStrategicBattlePackageRecord Package;
	FString Error;
	if (!Session.MaterializeBattlePackage(Document, ForcePackage, PoliticsPackage, LogisticsPackage,
		UnitValuesPackage, OperationsPackage, EngagementId, EngagementRevision,
		TEXT("WK7-M5 manuelle Battle-Package-Materialisierung"), Package, &Error))
	{
		Status = Error;
		return;
	}
	FMilStrategicBattleTransitionRequest Transition;
	if (!Session.BuildBattleTransitionRequest(Package.Id, Transition, &Error))
	{
		Status = Error;
		return;
	}
	Status = FString::Printf(TEXT("WK7-M5: %s bereit; %s auf %s."), *Package.Id.ToString(),
		Transition.bRequiresLevelLoad ? TEXT("Leveluebergang") : TEXT("Resolver-Uebergabe"),
		*Transition.MapAssetPath);
	RefreshMapView();
}

void SMilWorldMap::StartFirstTacticalBattle()
{
	if (!bOperationsPackageLoaded || !OnStartBattle.IsBound())
	{
		Status = TEXT("Taktischer Leveluebergang ist nicht verfuegbar.");
		return;
	}
	const FMilStrategicBattlePackageRecord* Package = Session.BattlePackages.FindByPredicate(
		[this](const auto& Candidate)
		{
			const FMilStrategicEngagement* Engagement = Session.FindEngagement(Candidate.EngagementId);
			return Candidate.bActive && Candidate.ResolutionMode == EMilStrategicBattleResolutionMode::TacticalPlayer
				&& Engagement && (Engagement->SideAActorId == SelectedActorId
					|| Engagement->SideBActorId == SelectedActorId);
		});
	const FMilStrategicEngagement* Engagement = Package ? Session.FindEngagement(Package->EngagementId) : nullptr;
	if (!Package || !Engagement)
	{
		Status = TEXT("Kein aktives Spieler-Battle-Package zum Starten vorhanden.");
		return;
	}
	FMilBattleRequest Request;
	TArray<FString> Problems;
	if (!MilSim::WorldMap::MakeBattleRequest(*Package, *Engagement, ForcePackage, OperationsPackage,
		SelectedActorId, Request, Problems))
	{
		Status = Problems.IsEmpty() ? TEXT("Battle-Package konnte nicht in eine Gefechtsanfrage umgewandelt werden.")
			: FString::Join(Problems, TEXT("; "));
		return;
	}
	IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("WorldMap")), true);
	FString Error;
	if (!Session.SaveJsonFile(BattleReturnSessionFilePath(), &Error))
	{
		Status = Error;
		return;
	}
	const FString PackageId = Package->Id.ToString();
	Status = FString::Printf(TEXT("GS-M6: %s gespeichert; taktischer Levelwechsel wird gestartet."), *PackageId);
	if (!OnStartBattle.Execute(Request, Error))
	{
		Status = Error.IsEmpty() ? TEXT("Taktisches Gefecht konnte nicht gestartet werden.") : Error;
		return;
	}
}

bool SMilWorldMap::ApplyReturnedBattle()
{
	if (!ReturnedBattleRequest.IsSet() || !ReturnedBattleResult.IsSet())
	{
		Status = TEXT("GS-M6: Rueckkehrpaket ist unvollstaendig; Weltkartenzustand blieb unveraendert.");
		return false;
	}
	if (!bOperationsPackageLoaded)
	{
		Status = TEXT("GS-M6: Operationsdaten fehlen; Rueckkehrpaket wurde nicht quittiert.");
		return false;
	}
	FMilWorldMapSession Candidate;
	FString Error;
	if (!FMilWorldMapSession::LoadJsonFile(BattleReturnSessionFilePath(), Document, ForcePackage,
		PoliticsPackage, LogisticsPackage, UnitValuesPackage, OperationsPackage, Candidate, &Error))
	{
		Status = FString::Printf(TEXT("GS-M6: gespeicherte Gefechtssession konnte nicht geladen werden: %s"), *Error);
		return false;
	}
	const FMilBattleRequest& Request = ReturnedBattleRequest.GetValue();
	const FMilBattleResult& Result = ReturnedBattleResult.GetValue();
	const FMilStrategicBattlePackageRecord* Package = Candidate.FindBattlePackage(Request.PackageId);
	if (!Package)
	{
		Status = TEXT("GS-M6: Battle-Package der Rueckgabe fehlt; Session blieb unveraendert.");
		return false;
	}
	const FName ApplicationId(*FString::Printf(TEXT("battle-application:tactical:%s"), *Request.RequestId.ToString()));
	FMilStrategicBattleReportRecord Report;
	FMilStrategicBattleReportApplication Application;
	TArray<FString> Problems;
	if (!MilSim::WorldMap::ApplyBattleResult(Result, Request, *Package, Document, ForcePackage,
		PoliticsPackage, LogisticsPackage, UnitValuesPackage, OperationsPackage, ApplicationId,
		TEXT("GS-M6 taktischer End-to-End-Ruecklauf"), Candidate, Report, Application, Problems, &Error))
	{
		Status = Error.IsEmpty() ? FString::Join(Problems, TEXT("; ")) : Error;
		return false;
	}
	if (!Candidate.SaveJsonFile(BattleReturnSessionFilePath(), &Error))
	{
		Status = FString::Printf(TEXT("GS-M6: angewendete Session konnte nicht sicher gespeichert werden: %s"), *Error);
		return false;
	}
	Session = MoveTemp(Candidate);
	OnReturnedBattleConsumed.ExecuteIfBound();
	ReturnedBattleRequest.Reset();
	ReturnedBattleResult.Reset();
	Status = FString::Printf(TEXT("GS-M6: Gefecht %s genau einmal angewendet; Front r%d, P%d/S%d/R%d/I%d."),
		*Report.Id.ToString(), Application.ResultingFrontRevision, Application.PersonnelEffectCount,
		Application.SystemEffectCount, Application.ResourceEffectCount, Application.InfrastructureEffectCount);
	return true;
}

void SMilWorldMap::ResolveFirstBattlePackage()
{
	FMilStrategicBattlePackageRecord* Package = Session.BattlePackages.FindByPredicate([this](const auto& Candidate)
	{
		const FMilStrategicEngagement* Engagement = Session.FindEngagement(Candidate.EngagementId);
		return Candidate.bActive && Engagement
			&& (Engagement->SideAActorId == SelectedActorId || Engagement->SideBActorId == SelectedActorId);
	});
	if (!bOperationsPackageLoaded || !Package)
	{
		Status = TEXT("Kein aktives Battle-Package fuer den ausgewaehlten Akteur.");
		return;
	}
	if (Package->ResolutionMode == EMilStrategicBattleResolutionMode::TacticalPlayer)
	{
		Status = FString::Printf(TEXT("WK7-M8: %s ist fuer taktisches Spielen exportbereit; externen Bericht laden."),
			*Package->Id.ToString());
		return;
	}
	const FName PackageId = Package->Id;
	FMilStrategicBattleReportRecord Report;
	FString Error;
	Status = Session.ResolveBattlePackage(OperationsPackage, PackageId, Report, &Error)
		? FString::Printf(TEXT("WK7-M8: %s in %d Phasen aufgeloest; Raumverschiebung %.2f km."),
			*PackageId.ToString(), Report.Phases.Num(), Report.TerritorialShiftKm)
		: Error;
	RefreshMapView();
}

void SMilWorldMap::ExportFirstBattlePackage()
{
	const FMilStrategicBattlePackageRecord* Package = Session.BattlePackages.FindByPredicate(
		[this](const auto& Candidate)
		{
			const FMilStrategicEngagement* Engagement = Session.FindEngagement(Candidate.EngagementId);
			return Candidate.bActive && Engagement
				&& (Engagement->SideAActorId == SelectedActorId || Engagement->SideBActorId == SelectedActorId);
		});
	if (!Package)
	{
		Status = TEXT("Kein aktives Battle-Package zum Exportieren vorhanden.");
		return;
	}
	FString Json;
	FString Error;
	IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir() / TEXT("WorldMap")), true);
	if (!Package->ToJsonString(Json, &Error)
		|| !FFileHelper::SaveStringToFile(Json, *BattlePackageFilePath(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		Status = Error.IsEmpty() ? TEXT("Battle-Package konnte nicht exportiert werden.") : Error;
		return;
	}
	Status = FString::Printf(TEXT("WK7-M8: Battle-Package exportiert: %s"), *BattlePackageFilePath());
}

void SMilWorldMap::ImportBattleReport()
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *BattleReportFilePath()))
	{
		Status = FString::Printf(TEXT("Taktischer Gefechtsbericht fehlt: %s"), *BattleReportFilePath());
		return;
	}
	FMilStrategicBattleReportRecord Report;
	FString Error;
	if (!FMilStrategicBattleReportRecord::FromJsonString(Json, Report, &Error)
		|| !Session.ImportBattleReport(Document, ForcePackage, PoliticsPackage, LogisticsPackage,
			UnitValuesPackage, OperationsPackage, Report, &Error))
	{
		Status = Error;
		return;
	}
	Status = FString::Printf(TEXT("WK7-M8: externer Bericht %s hashgeprueft importiert."),
		*Report.Id.ToString());
	RefreshMapView();
}

void SMilWorldMap::ApplyFirstBattleReport()
{
	FMilStrategicBattleReportRecord* Report = Session.BattleReports.FindByPredicate(
		[this](const auto& Candidate)
		{
			const FMilStrategicBattlePackageRecord* Package = Session.FindBattlePackage(Candidate.BattlePackageId);
			const FMilStrategicEngagement* Engagement = Package ? Session.FindEngagement(Package->EngagementId) : nullptr;
			return !Candidate.bApplied && Engagement
				&& (Engagement->SideAActorId == SelectedActorId || Engagement->SideBActorId == SelectedActorId);
		});
	if (!Report)
	{
		Status = TEXT("Kein offener Gefechtsbericht fuer den ausgewaehlten Akteur.");
		return;
	}
	const FName ReportId = Report->Id;
	const FName ApplicationId(*FString::Printf(TEXT("battle-application:ui:%s"), *ReportId.ToString()));
	FMilStrategicBattleReportApplication Application;
	FString Error;
	if (!Session.ApplyBattleReport(Document, ForcePackage, PoliticsPackage, LogisticsPackage,
		UnitValuesPackage, OperationsPackage, ApplicationId, ReportId,
		TEXT("WK7-M8 Bedienfluss: Gefechtsbericht anwenden"), Application, &Error))
	{
		Status = Error;
		return;
	}
	Status = FString::Printf(TEXT("WK7-M8: Bericht angewendet; Front r%d, Wirkungen P%d/S%d/R%d/I%d."),
		Application.ResultingFrontRevision, Application.PersonnelEffectCount,
		Application.SystemEffectCount, Application.ResourceEffectCount,
		Application.InfrastructureEffectCount);
	RefreshMapView();
}

FString SMilWorldMap::PoliticalRelationsText() const
{
	if (!bPoliticsPackageLoaded || SelectedActorId.IsNone()) return TEXT("Keine Beziehungsmatrix.");
	TArray<FString> Rows;
	for (const FMilDiplomaticRelationState& Relation : Session.DiplomaticRelations)
	{
		if (Relation.ActorAId != SelectedActorId && Relation.ActorBId != SelectedActorId) continue;
		const FName OtherId = Relation.ActorAId == SelectedActorId ? Relation.ActorBId : Relation.ActorAId;
		const FMilStrategicActorDefinition* Other = ForcePackage.FindActor(OtherId);
		const FString Metrics = Relation.bMetricsKnown
			? FString::Printf(TEXT("V %.0f | S %.0f | B %.0f"), Relation.Trust * 100.0,
				Relation.Tension * 100.0, Relation.Threat * 100.0)
			: TEXT("Werte unbekannt");
		Rows.Add(FString::Printf(TEXT("%s: %s / %s · %s · r%d"),
			Other ? *Other->ShortName : *OtherId.ToString(), *LexToString(Relation.FormalState),
			*LexToString(Relation.Attitude), *Metrics, Relation.Revision));
	}
	Rows.Sort();
	return FString::Printf(TEXT("Beziehungsmatrix (%d)\n%s"), Rows.Num(), *FString::Join(Rows, TEXT("\n")));
}

FString SMilWorldMap::PoliticalAgreementsText() const
{
	TArray<FString> AgreementRows;
	for (const FMilDiplomaticAgreementState& Agreement : Session.DiplomaticAgreements)
	{
		if (!Agreement.SignatoryActorIds.Contains(SelectedActorId)) continue;
		const FMilPoliticalAgreementTemplate* AgreementTemplate = PoliticsPackage.AgreementTemplates.FindByPredicate(
			[&Agreement](const FMilPoliticalAgreementTemplate& Candidate)
			{
				return Candidate.Id == Agreement.TemplateId;
			});
		AgreementRows.Add(FString::Printf(TEXT("%s: %s · r%d"),
			AgreementTemplate ? *AgreementTemplate->DisplayName : *Agreement.TemplateId.ToString(),
			Agreement.bActive ? TEXT("aktiv") : TEXT("beendet"), Agreement.Revision));
	}
	AgreementRows.Sort();
	TArray<FString> ProposalRows;
	for (const FMilDiplomaticProposal& Proposal : Session.DiplomaticProposals)
	{
		if (Proposal.SenderActorId != SelectedActorId && !Proposal.RecipientActorIds.Contains(SelectedActorId)) continue;
		ProposalRows.Add(FString::Printf(TEXT("%s: %s · r%d"), *Proposal.Id.ToString(),
			*LexToString(Proposal.Status), Proposal.Revision));
	}
	ProposalRows.Sort();
	TArray<FString> GoalRows;
	for (const FMilPoliticalGoalState& Goal : Session.PoliticalGoals)
	{
		if (Goal.ActorId != SelectedActorId) continue;
		GoalRows.Add(FString::Printf(TEXT("%s: Prioritaet %.0f %% · r%d"), *Goal.Id.ToString(),
			Goal.Priority * 100.0, Goal.Revision));
	}
	GoalRows.Sort();
	const FString Agreements = AgreementRows.IsEmpty() ? TEXT("Vertraege: keine")
		: FString::Printf(TEXT("Vertraege (%d)\n%s"), AgreementRows.Num(), *FString::Join(AgreementRows, TEXT("\n")));
	const FString Proposals = ProposalRows.IsEmpty() ? TEXT("Angebote: keine")
		: FString::Printf(TEXT("Angebote (%d)\n%s"), ProposalRows.Num(), *FString::Join(ProposalRows, TEXT("\n")));
	const FString Goals = GoalRows.IsEmpty() ? TEXT("Ziele: keine")
		: FString::Printf(TEXT("Ziele (%d)\n%s"), GoalRows.Num(), *FString::Join(GoalRows, TEXT("\n")));
	TArray<FString> DecisionRows;
	for (const FMilPoliticalAIDecision& Decision : Session.PoliticalAIDecisions)
	{
		if (Decision.ActorId != SelectedActorId && Decision.TargetActorId != SelectedActorId) continue;
		DecisionRows.Add(FString::Printf(TEXT("%s: Typ %d · %.2f · %s"), *Decision.ActorId.ToString(),
			static_cast<int32>(Decision.Type), Decision.Score,
			Decision.bExecuted ? TEXT("ausgefuehrt") : TEXT("keine Aktion")));
	}
	const FString Decisions = DecisionRows.IsEmpty() ? TEXT("KI-Entscheidungen: keine")
		: FString::Printf(TEXT("KI-Entscheidungen (%d)\n%s"), DecisionRows.Num(),
			*FString::Join(DecisionRows, TEXT("\n")));
	return Agreements + TEXT("\n") + Proposals + TEXT("\n") + Goals + TEXT("\n") + Decisions;
}

FString SMilWorldMap::LogisticsSelectionText() const
{
	if (!bLogisticsPackageLoaded) return TEXT("Logistikdaten nicht geladen.");
	TArray<FString> Rows;
	if (const FMilStrategicFormationSupplyState* Supply = Session.FindFormationSupply(SelectedFormationId))
	{
		Rows.Add(FString::Printf(TEXT("Formation: %s · %.0f %% · Reichweite %s"),
			*LexToString(Supply->SupplyLevel), Supply->LogisticalReadiness * 100.0,
			Supply->EnduranceHours >= 0.0 ? *FString::Printf(TEXT("%.1f h"), Supply->EnduranceHours) : TEXT("unbekannt")));
		for (const FMilStrategicResourceAmount& Amount : Supply->Inventory.Amounts)
		{
			const int64 Free = Session.GetResourceQuantity(EMilStrategicResourceContainerType::Formation,
				Supply->FormationId, Amount.ResourceId, true);
			Rows.Add(FString::Printf(TEXT("%s: %lld frei"), *Amount.ResourceId.ToString(), Free));
			if (Rows.Num() >= 6) break;
		}
		const int32 Demands = Session.SupplyDemands.FilterByPredicate([this](const FMilStrategicSupplyDemandState& Demand)
		{ return Demand.FormationId == SelectedFormationId; }).Num();
		Rows.Add(FString::Printf(TEXT("Offene Bedarfe: %d"), Demands));
	}
	else
	{
		for (const FMilStrategicStockpileState& Stockpile : Session.StrategicStockpiles)
		{
			if (Stockpile.OwnerActorId != SelectedActorId
				|| (!SelectedNodeId.IsNone() && Stockpile.NodeId != SelectedNodeId)) continue;
			Rows.Add(FString::Printf(TEXT("Depot %s"), *Stockpile.Id.ToString()));
			for (const FMilStrategicResourceAmount& Amount : Stockpile.Inventory.Amounts)
			{
				Rows.Add(FString::Printf(TEXT("%s: %lld frei"), *Amount.ResourceId.ToString(),
					Session.GetResourceQuantity(EMilStrategicResourceContainerType::Stockpile,
						Stockpile.Id, Amount.ResourceId, true)));
				if (Rows.Num() >= 6) break;
			}
			break;
		}
	}
	int32 OpenOrders = 0;
	int32 ActiveShipments = 0;
	for (const FMilStrategicSupplyOrder& Order : Session.SupplyOrders)
		OpenOrders += Order.ActorId == SelectedActorId
			&& Order.Status != EMilStrategicSupplyOrderStatus::Delivered
			&& Order.Status != EMilStrategicSupplyOrderStatus::Cancelled;
	for (const FMilStrategicShipmentState& Shipment : Session.Shipments)
		ActiveShipments += Shipment.ActorId == SelectedActorId
			&& Shipment.Status != EMilStrategicShipmentStatus::Delivered
			&& Shipment.Status != EMilStrategicShipmentStatus::Cancelled;
	Rows.Add(FString::Printf(TEXT("Auftraege: %d · Transporte: %d"), OpenOrders, ActiveShipments));
	if (!Session.ResourceTransactions.IsEmpty())
	{
		const FMilStrategicResourceTransaction& Last = Session.ResourceTransactions.Last();
		Rows.Add(FString::Printf(TEXT("Letzte Buchung: %s · %s · %lld→%lld"),
			*Last.ContainerId.ToString(), *Last.ResourceId.ToString(), Last.PreviousQuantity, Last.NewQuantity));
	}
	return Rows.IsEmpty() ? TEXT("Keine Logistikdaten fuer die gemeinsame Auswahl.")
		: FString::Join(Rows, TEXT("\n"));
}

FString SMilWorldMap::LogisticsAIText() const
{
	for (int32 Index = Session.LogisticsAIDecisions.Num() - 1; Index >= 0; --Index)
	{
		const FMilStrategicLogisticsAIDecision& Decision = Session.LogisticsAIDecisions[Index];
		if (Decision.ActorId != SelectedActorId) continue;
		return FString::Printf(TEXT("Letzte Logistik-KI: Typ %d · Wert %.2f · %s\n%s%s"),
			static_cast<int32>(Decision.Type), Decision.Score,
			Decision.bExecuted ? TEXT("ausgefuehrt") : TEXT("keine Aktion"),
			*Decision.Explanation,
			Decision.FailureReason.IsEmpty() ? TEXT("")
				: *FString::Printf(TEXT("\nGrund: %s"), *Decision.FailureReason));
	}
	return TEXT("Noch keine Logistik-KI-Entscheidung fuer diesen Akteur.");
}
