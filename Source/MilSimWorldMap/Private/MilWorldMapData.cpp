#include "MilWorldMapData.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FMilWorldMapState MakeState(const TCHAR* Id, const TCHAR* Name, const TCHAR* ShortName, FLinearColor Color)
	{
		FMilWorldMapState Result;
		Result.Id = Id;
		Result.DisplayName = Name;
		Result.ShortName = ShortName;
		Result.MapColor = Color;
		return Result;
	}

	FMilWorldMapRegion MakeRegion(const TCHAR* Id, const TCHAR* Name, const TCHAR* StateId, FLinearColor Color,
		std::initializer_list<FMilGeoCoordinate> Boundary)
	{
		FMilWorldMapRegion Result;
		Result.Id = Id;
		Result.DisplayName = Name;
		Result.StateId = StateId;
		Result.MapColor = Color;
		Result.Boundary.Append(Boundary.begin(), static_cast<int32>(Boundary.size()));
		FMilGeoPolygon& Polygon = Result.Polygons.AddDefaulted_GetRef();
		Polygon.Outer.Points = Result.Boundary;
		return Result;
	}

	bool ParseCoordinate(const TSharedPtr<FJsonValue>& Value, FMilGeoCoordinate& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
		if (!Value.IsValid() || !Value->TryGetArray(Pair) || !Pair || Pair->Num() < 2)
		{
			return false;
		}
		Out.Latitude = (*Pair)[0]->AsNumber();
		Out.Longitude = (*Pair)[1]->AsNumber();
		return Out.IsValid();
	}

	bool ParseRing(const TArray<TSharedPtr<FJsonValue>>& Values, FMilGeoRing& Out)
	{
		Out.Points.Reset();
		for (const TSharedPtr<FJsonValue>& Value : Values)
		{
			FMilGeoCoordinate Coordinate;
			if (!ParseCoordinate(Value, Coordinate)) return false;
			Out.Points.Add(Coordinate);
		}
		return Out.Points.Num() >= 3;
	}

	void AddLegacySource(FMilWorldMapDocument& Document)
	{
		if (!Document.Sources.IsEmpty()) return;
		FMilWorldMapSource& Source = Document.Sources.AddDefaulted_GetRef();
		Source.Id = TEXT("source:legacy-wk");
		Source.Title = TEXT("WK-M1-bis-M9 Legacy-Testdaten");
		Source.License = TEXT("Projektinterne Testdaten");
		Source.DataDate = TEXT("2026-10-30");
	}

	FLinearColor ParseColor(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, FLinearColor Fallback)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Object->TryGetArrayField(Field, Values) || !Values || Values->Num() < 3)
		{
			return Fallback;
		}
		return FLinearColor(
			static_cast<float>((*Values)[0]->AsNumber()), static_cast<float>((*Values)[1]->AsNumber()),
			static_cast<float>((*Values)[2]->AsNumber()), Values->Num() > 3 ? static_cast<float>((*Values)[3]->AsNumber()) : 1.f);
	}

	EMilInfrastructureType ParseInfrastructureType(const FString& Text)
	{
		if (Text == TEXT("RoadJunction")) return EMilInfrastructureType::RoadJunction;
		if (Text == TEXT("RailJunction")) return EMilInfrastructureType::RailJunction;
		if (Text == TEXT("Port")) return EMilInfrastructureType::Port;
		if (Text == TEXT("Airfield")) return EMilInfrastructureType::Airfield;
		if (Text == TEXT("Depot")) return EMilInfrastructureType::Depot;
		if (Text == TEXT("Bridge")) return EMilInfrastructureType::Bridge;
		if (Text == TEXT("Tunnel")) return EMilInfrastructureType::Tunnel;
		if (Text == TEXT("MountainPass")) return EMilInfrastructureType::MountainPass;
		if (Text == TEXT("RailwayStation")) return EMilInfrastructureType::RailwayStation;
		if (Text == TEXT("BorderCrossing")) return EMilInfrastructureType::BorderCrossing;
		if (Text == TEXT("TransferHub")) return EMilInfrastructureType::TransferHub;
		return EMilInfrastructureType::City;
	}

	EMilTransportMode ParseTransportMode(const FString& Text)
	{
		if (Text == TEXT("Rail")) return EMilTransportMode::Rail;
		if (Text == TEXT("Water")) return EMilTransportMode::Water;
		if (Text == TEXT("Air")) return EMilTransportMode::Air;
		return EMilTransportMode::Road;
	}

	EMilBoundaryStatus ParseBoundaryStatus(const FString& Text)
	{
		if (Text == TEXT("Disputed")) return EMilBoundaryStatus::Disputed;
		if (Text == TEXT("Ceasefire")) return EMilBoundaryStatus::Ceasefire;
		if (Text == TEXT("Scenario")) return EMilBoundaryStatus::Scenario;
		return EMilBoundaryStatus::Recognized;
	}

	void ParsePolygons(const TSharedPtr<FJsonObject>& Object, TArray<FMilGeoPolygon>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Polygons = nullptr;
		if (!Object->TryGetArrayField(TEXT("polygons"), Polygons) || !Polygons) return;
		for (const TSharedPtr<FJsonValue>& PolygonValue : *Polygons)
		{
			const TSharedPtr<FJsonObject> PolygonObject = PolygonValue->AsObject();
			if (!PolygonObject) continue;
			const TArray<TSharedPtr<FJsonValue>>* Outer = nullptr;
			if (!PolygonObject->TryGetArrayField(TEXT("outer"), Outer) || !Outer) continue;
			FMilGeoPolygon Polygon;
			if (!ParseRing(*Outer, Polygon.Outer)) continue;
			const TArray<TSharedPtr<FJsonValue>>* Holes = nullptr;
			if (PolygonObject->TryGetArrayField(TEXT("holes"), Holes) && Holes)
			{
				for (const TSharedPtr<FJsonValue>& HoleValue : *Holes)
				{
					const TArray<TSharedPtr<FJsonValue>>* HolePoints = nullptr;
					if (!HoleValue->TryGetArray(HolePoints) || !HolePoints) continue;
					FMilGeoRing Hole;
					if (ParseRing(*HolePoints, Hole)) Polygon.Holes.Add(MoveTemp(Hole));
				}
			}
			Out.Add(MoveTemp(Polygon));
		}
	}
}

FMilGeoCoordinate FMilWorldMapRegion::LabelPosition() const
{
	const TArray<FMilGeoCoordinate>* Ring = OuterRing(0);
	if (!Ring || Ring->IsEmpty()) return FMilGeoCoordinate();
	double Latitude = 0.0;
	double Longitude = 0.0;
	for (const FMilGeoCoordinate& Coordinate : *Ring)
	{
		Latitude += Coordinate.Latitude;
		Longitude += Coordinate.Longitude;
	}
	return FMilGeoCoordinate(Latitude / Ring->Num(), Longitude / Ring->Num());
}

const TArray<FMilGeoCoordinate>* FMilWorldMapRegion::OuterRing(int32 PolygonIndex) const
{
	if (!Polygons.IsEmpty())
	{
		return Polygons.IsValidIndex(PolygonIndex) ? &Polygons[PolygonIndex].Outer.Points : nullptr;
	}
	return PolygonIndex == 0 && !Boundary.IsEmpty() ? &Boundary : nullptr;
}

FMilGeoCoordinate FMilWorldMapSeaArea::LabelPosition() const
{
	if (Polygons.IsEmpty() || Polygons[0].Outer.Points.IsEmpty()) return FMilGeoCoordinate();
	double Latitude = 0.0;
	double Longitude = 0.0;
	for (const FMilGeoCoordinate& Coordinate : Polygons[0].Outer.Points)
	{
		Latitude += Coordinate.Latitude;
		Longitude += Coordinate.Longitude;
	}
	return FMilGeoCoordinate(Latitude / Polygons[0].Outer.Points.Num(), Longitude / Polygons[0].Outer.Points.Num());
}

bool FMilWorldMapDocument::Validate(TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (FormatVersion != LatestFormatVersion || PackageId.IsNone() || PackageRevision.IsEmpty())
	{
		OutErrors.Add(TEXT("Ungueltige Weltkarten-Paketversion oder fehlende Paketidentitaet"));
	}
	TSet<FName> SourceIds;
	for (const FMilWorldMapSource& Source : Sources)
	{
		if (Source.Id.IsNone() || SourceIds.Contains(Source.Id) || Source.Title.IsEmpty() || Source.License.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Quellen-ID: %s"), *Source.Id.ToString()));
		}
		SourceIds.Add(Source.Id);
	}
	TSet<FName> StateIds;
	for (const FMilWorldMapState& State : States)
	{
		if (State.Id.IsNone() || StateIds.Contains(State.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Staats-ID: %s"), *State.Id.ToString()));
		}
		StateIds.Add(State.Id);
		if (!SourceIds.Contains(State.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Staat %s verweist auf unbekannte Quelle"), *State.Id.ToString()));
		}
	}
	TSet<FName> Ids;
	for (const FMilWorldMapRegion& Region : Regions)
	{
		if (Region.Id.IsNone())
		{
			OutErrors.Add(TEXT("Region ohne ID"));
		}
		else if (Ids.Contains(Region.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Doppelte Regions-ID: %s"), *Region.Id.ToString()));
		}
		Ids.Add(Region.Id);
		if (!StateIds.Contains(Region.StateId))
		{
			OutErrors.Add(FString::Printf(TEXT("Region %s verweist auf unbekannten Staat %s"), *Region.Id.ToString(), *Region.StateId.ToString()));
		}
		if (Region.PolygonCount() < 1)
		{
			OutErrors.Add(FString::Printf(TEXT("Region %s hat keine Flaechengeometrie"), *Region.Id.ToString()));
		}
		for (int32 PolygonIndex = 0; PolygonIndex < Region.PolygonCount(); ++PolygonIndex)
		{
			const TArray<FMilGeoCoordinate>* Ring = Region.OuterRing(PolygonIndex);
			if (!Ring || Ring->Num() < 3)
			{
				OutErrors.Add(FString::Printf(TEXT("Region %s hat einen ungueltigen Aussenring"), *Region.Id.ToString()));
				break;
			}
			for (const FMilGeoCoordinate& Coordinate : *Ring)
			{
				if (!Coordinate.IsValid())
				{
					OutErrors.Add(FString::Printf(TEXT("Region %s enthaelt eine ungueltige Koordinate"), *Region.Id.ToString()));
					break;
				}
			}
			if (Region.Polygons.IsValidIndex(PolygonIndex))
			{
				for (const FMilGeoRing& Hole : Region.Polygons[PolygonIndex].Holes)
				{
					if (Hole.Points.Num() < 3)
					{
						OutErrors.Add(FString::Printf(TEXT("Region %s hat einen ungueltigen Innenring"), *Region.Id.ToString()));
					}
					for (const FMilGeoCoordinate& Coordinate : Hole.Points)
					{
						if (!Coordinate.IsValid()) OutErrors.Add(FString::Printf(TEXT("Region %s hat ungueltige Innenringkoordinaten"), *Region.Id.ToString()));
					}
				}
			}
		}
		if (!SourceIds.Contains(Region.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Region %s verweist auf unbekannte Quelle"), *Region.Id.ToString()));
		}
	}
	TSet<FName> SeaIds;
	for (const FMilWorldMapSeaArea& Sea : SeaAreas)
	{
		bool bGeometryValid = !Sea.Polygons.IsEmpty();
		for (const FMilGeoPolygon& Polygon : Sea.Polygons)
		{
			bGeometryValid &= Polygon.Outer.Points.Num() >= 3;
			for (const FMilGeoCoordinate& Coordinate : Polygon.Outer.Points) bGeometryValid &= Coordinate.IsValid();
		}
		if (Sea.Id.IsNone() || SeaIds.Contains(Sea.Id) || !bGeometryValid || !SourceIds.Contains(Sea.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges Seegebiet: %s"), *Sea.Id.ToString()));
		}
		SeaIds.Add(Sea.Id);
	}
	TSet<FName> AliasIds;
	for (const FMilWorldMapIdAlias& Alias : IdAliases)
	{
		if (Alias.LegacyId.IsNone() || Alias.CurrentId.IsNone() || Alias.LegacyId == Alias.CurrentId || AliasIds.Contains(Alias.LegacyId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger ID-Alias: %s"), *Alias.LegacyId.ToString()));
		}
		AliasIds.Add(Alias.LegacyId);
	}
	for (const FMilWorldMapRegion& Region : Regions)
	{
		if (!Region.ParentRegionId.IsNone() && !Ids.Contains(Region.ParentRegionId))
		{
			OutErrors.Add(FString::Printf(TEXT("Region %s verweist auf unbekannte Oberregion %s"),
				*Region.Id.ToString(), *Region.ParentRegionId.ToString()));
		}
		if (!Region.ParentRegionId.IsNone())
		{
			const FMilWorldMapRegion* Parent = FindRegion(Region.ParentRegionId);
			if (Parent && (Parent->StateId != Region.StateId || Parent->AdministrativeLevel >= Region.AdministrativeLevel))
			{
				OutErrors.Add(FString::Printf(TEXT("Region %s hat eine ungueltige Verwaltungshierarchie"), *Region.Id.ToString()));
			}
			TSet<FName> Chain;
			const FMilWorldMapRegion* Cursor = &Region;
			while (Cursor && !Cursor->ParentRegionId.IsNone())
			{
				if (Chain.Contains(Cursor->Id))
				{
					OutErrors.Add(FString::Printf(TEXT("Zyklus in Verwaltungshierarchie bei %s"), *Region.Id.ToString()));
					break;
				}
				Chain.Add(Cursor->Id);
				Cursor = FindRegion(Cursor->ParentRegionId);
			}
		}
	}
	TSet<FName> NodeIds;
	for (const FMilInfrastructureNode& Node : InfrastructureNodes)
	{
		if (Node.Id.IsNone() || NodeIds.Contains(Node.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Infrastruktur-ID: %s"), *Node.Id.ToString()));
		}
		NodeIds.Add(Node.Id);
		if (!Node.Position.IsValid() || Node.RegionId.IsNone() || !Ids.Contains(Node.RegionId)
			|| Node.SourceId.IsNone() || !SourceIds.Contains(Node.SourceId) || Node.SourceFeatureId.IsEmpty()
			|| Node.DataDate.IsEmpty() || Node.Importance < 1 || Node.Importance > 10 || Node.QualityLevel < 0)
		{
			OutErrors.Add(FString::Printf(TEXT("Infrastruktur %s hat ungueltige Lage, Region oder Herkunft"), *Node.Id.ToString()));
		}
	}
	TSet<FName> LinkIds;
	for (const FMilTransportLink& Link : TransportLinks)
	{
		if (Link.Id.IsNone() || LinkIds.Contains(Link.Id) || !NodeIds.Contains(Link.FromNodeId)
			|| !NodeIds.Contains(Link.ToNodeId) || Link.FromNodeId == Link.ToNodeId || Link.LengthKm <= 0.0
			|| Link.Capacity <= 0.0 || Link.SpeedKph <= 0.0 || Link.CapacityClass < 1
			|| (Link.Mode == EMilTransportMode::Rail && Link.GaugeMm <= 0)
			|| (!Link.BottleneckNodeId.IsNone() && !NodeIds.Contains(Link.BottleneckNodeId))
			|| Link.SourceId.IsNone() || !SourceIds.Contains(Link.SourceId) || Link.SourceFeatureId.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Verkehrsverbindung: %s"), *Link.Id.ToString()));
		}
		LinkIds.Add(Link.Id);
	}
	TSet<FName> FrontIds;
	for (const FMilFrontLine& Front : FrontLines)
	{
		bool bCoordinatesValid = Front.Points.Num() >= 2;
		for (const FMilGeoCoordinate& Point : Front.Points) bCoordinatesValid &= Point.IsValid();
		if (Front.Id.IsNone() || FrontIds.Contains(Front.Id) || !StateIds.Contains(Front.SideAStateId)
			|| !StateIds.Contains(Front.SideBStateId) || Front.SideAStateId == Front.SideBStateId
			|| !bCoordinatesValid || Front.ContestedWidthKm < 0.0)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Frontlinie: %s"), *Front.Id.ToString()));
		}
		FrontIds.Add(Front.Id);
	}
	TSet<FName> BoundaryIds;
	for (const FMilRecognizedBoundary& Boundary : RecognizedBoundaries)
	{
		bool bCoordinatesValid = Boundary.Points.Num() >= 2;
		for (const FMilGeoCoordinate& Point : Boundary.Points) bCoordinatesValid &= Point.IsValid();
		if (Boundary.Id.IsNone() || BoundaryIds.Contains(Boundary.Id) || !StateIds.Contains(Boundary.LeftStateId)
			|| !StateIds.Contains(Boundary.RightStateId) || Boundary.LeftStateId == Boundary.RightStateId
			|| !SourceIds.Contains(Boundary.SourceId) || !bCoordinatesValid)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige anerkannte Grenze: %s"), *Boundary.Id.ToString()));
		}
		BoundaryIds.Add(Boundary.Id);
	}
	TSet<FName> ClaimIds;
	for (const FMilTerritorialClaim& Claim : TerritorialClaims)
	{
		if (Claim.Id.IsNone() || ClaimIds.Contains(Claim.Id) || !StateIds.Contains(Claim.ClaimantStateId)
			|| (!Claim.SubjectRegionId.IsNone() && !Ids.Contains(Claim.SubjectRegionId)) || Claim.Polygons.IsEmpty()
			|| !SourceIds.Contains(Claim.SourceId))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiger Gebietsanspruch: %s"), *Claim.Id.ToString()));
		}
		ClaimIds.Add(Claim.Id);
	}
	TSet<FName> ControlIds;
	for (const FMilControlArea& Control : ControlAreas)
	{
		if (Control.Id.IsNone() || ControlIds.Contains(Control.Id) || !StateIds.Contains(Control.ControllerStateId)
			|| Control.Polygons.IsEmpty())
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltiges Kontrollgebiet: %s"), *Control.Id.ToString()));
		}
		ControlIds.Add(Control.Id);
	}
	for (const FMilBoundaryRevision& Revision : BoundaryRevisions)
	{
		if (Revision.ObjectId.IsNone() || Revision.Revision < 0 || Revision.EffectiveAt.GetTicks() <= 0)
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige Grenzrevision: %s"), *Revision.ObjectId.ToString()));
		}
	}
	return OutErrors.IsEmpty();
}

const FMilWorldMapState* FMilWorldMapDocument::FindState(FName Id) const
{
	return States.FindByPredicate([Id](const FMilWorldMapState& State) { return State.Id == Id; });
}

const FMilWorldMapSource* FMilWorldMapDocument::FindSource(FName Id) const
{
	return Sources.FindByPredicate([Id](const FMilWorldMapSource& Source) { return Source.Id == Id; });
}

const FMilWorldMapRegion* FMilWorldMapDocument::FindRegion(FName Id) const
{
	const FName Resolved = ResolveAlias(Id);
	return Regions.FindByPredicate([Resolved](const FMilWorldMapRegion& Region) { return Region.Id == Resolved; });
}

const FMilWorldMapSeaArea* FMilWorldMapDocument::FindSeaArea(FName Id) const
{
	return SeaAreas.FindByPredicate([Id](const FMilWorldMapSeaArea& Area) { return Area.Id == Id; });
}

FName FMilWorldMapDocument::ResolveAlias(FName Id) const
{
	TSet<FName> Visited;
	while (!Id.IsNone() && !Visited.Contains(Id))
	{
		Visited.Add(Id);
		const FMilWorldMapIdAlias* Alias = IdAliases.FindByPredicate([Id](const FMilWorldMapIdAlias& Candidate)
		{
			return Candidate.LegacyId == Id;
		});
		if (!Alias) break;
		Id = Alias->CurrentId;
	}
	return Id;
}

const FMilWorldMapRegion* FMilWorldMapDocument::FindRegionAt(const FMilGeoCoordinate& Coordinate) const
{
	for (int32 Index = Regions.Num() - 1; Index >= 0; --Index)
	{
		if (MilSim::WorldMap::PointInRegion(Coordinate, Regions[Index]))
		{
			return &Regions[Index];
		}
	}
	return nullptr;
}

const FMilWorldMapSeaArea* FMilWorldMapDocument::FindSeaAreaAt(const FMilGeoCoordinate& Coordinate) const
{
	for (const FMilWorldMapSeaArea& Sea : SeaAreas)
	{
		for (const FMilGeoPolygon& Polygon : Sea.Polygons)
		{
			if (!MilSim::WorldMap::PointInRing(Coordinate, Polygon.Outer.Points)) continue;
			bool bHole = false;
			for (const FMilGeoRing& Hole : Polygon.Holes) bHole |= MilSim::WorldMap::PointInRing(Coordinate, Hole.Points);
			if (!bHole) return &Sea;
		}
	}
	return nullptr;
}

const FMilInfrastructureNode* FMilWorldMapDocument::FindNode(FName Id) const
{
	return InfrastructureNodes.FindByPredicate([Id](const FMilInfrastructureNode& Node) { return Node.Id == Id; });
}

const FMilFrontLine* FMilWorldMapDocument::FindFrontLine(FName Id) const
{
	return FrontLines.FindByPredicate([Id](const FMilFrontLine& Front) { return Front.Id == Id; });
}

const FMilTerritorialClaim* FMilWorldMapDocument::FindClaim(FName Id) const
{
	return TerritorialClaims.FindByPredicate([Id](const FMilTerritorialClaim& Claim) { return Claim.Id == Id; });
}

const FMilControlArea* FMilWorldMapDocument::FindControlArea(FName Id) const
{
	return ControlAreas.FindByPredicate([Id](const FMilControlArea& Area) { return Area.Id == Id; });
}

bool FMilWorldMapDocument::MoveFrontPoint(FName FrontId, int32 PointIndex, const FMilGeoCoordinate& NewPosition)
{
	FMilFrontLine* Front = FrontLines.FindByPredicate([FrontId](const FMilFrontLine& Candidate) { return Candidate.Id == FrontId; });
	if (!Front || !Front->Points.IsValidIndex(PointIndex) || !NewPosition.IsValid()) return false;
	Front->Points[PointIndex] = NewPosition;
	++Front->Revision;
	return true;
}

EMilControlSide FMilWorldMapDocument::EvaluateControl(const FMilFrontLine& Front, const FMilGeoCoordinate& Position) const
{
	if (Front.Points.Num() < 2 || !Position.IsValid()) return EMilControlSide::Contested;
	double BestDistanceKm = TNumericLimits<double>::Max();
	double BestCross = 0.0;
	for (int32 Index = 1; Index < Front.Points.Num(); ++Index)
	{
		const FMilGeoCoordinate& AGeo = Front.Points[Index - 1];
		const FMilGeoCoordinate& BGeo = Front.Points[Index];
		const double CosLatitude = FMath::Cos(FMath::DegreesToRadians((AGeo.Latitude + BGeo.Latitude + Position.Latitude) / 3.0));
		const FVector2D A(AGeo.Longitude * CosLatitude, AGeo.Latitude);
		const FVector2D B(BGeo.Longitude * CosLatitude, BGeo.Latitude);
		const FVector2D P(Position.Longitude * CosLatitude, Position.Latitude);
		const FVector2D Segment = B - A;
		const double Denominator = FMath::Max(Segment.SizeSquared(), UE_DOUBLE_SMALL_NUMBER);
		const double T = FMath::Clamp(FVector2D::DotProduct(P - A, Segment) / Denominator, 0.0, 1.0);
		const double DistanceKm = FVector2D::Distance(P, A + Segment * T) * 111.32;
		if (DistanceKm < BestDistanceKm)
		{
			BestDistanceKm = DistanceKm;
			BestCross = Segment.X * (P.Y - A.Y) - Segment.Y * (P.X - A.X);
		}
	}
	if (BestDistanceKm <= Front.ContestedWidthKm * 0.5) return EMilControlSide::Contested;
	return BestCross >= 0.0 ? EMilControlSide::SideA : EMilControlSide::SideB;
}

bool FMilWorldMapDocument::FindRoute(FName FromNodeId, FName ToNodeId, EMilTransportMode Mode,
	TArray<FName>& OutNodeIds, double& OutLengthKm) const
{
	FMilRouteRequest Request;
	Request.FromNodeId = FromNodeId;
	Request.ToNodeId = ToNodeId;
	Request.AllowedModes.Add(Mode);
	Request.bAllowModeChanges = false;
	FMilRouteResult Result;
	const bool bFound = FindRoute(Request, TArray<FMilInfrastructureStatus>(), Result);
	OutNodeIds = MoveTemp(Result.NodeIds);
	OutLengthKm = Result.LengthKm;
	return bFound;
}

bool FMilWorldMapDocument::FindRoute(const FMilRouteRequest& Request,
	const TArray<FMilInfrastructureStatus>& DynamicStates, FMilRouteResult& OutResult) const
{
	OutResult = FMilRouteResult();
	if (!FindNode(Request.FromNodeId) || !FindNode(Request.ToNodeId) || Request.AllowedModes.IsEmpty())
	{
		OutResult.FailureReason = TEXT("Ungueltiger Start, Ziel oder Verkehrsmodus");
		return false;
	}
	TMap<FName, double> Distance;
	TMap<FName, FName> PreviousNode;
	TMap<FName, FName> PreviousLink;
	TSet<FName> Visited;
	for (const FMilInfrastructureNode& Node : InfrastructureNodes) Distance.Add(Node.Id, TNumericLimits<double>::Max());
	Distance[Request.FromNodeId] = 0.0;

	auto IsLexicallyBefore = [](FName A, FName B)
	{
		return B.IsNone() || A.ToString() < B.ToString();
	};
	TArray<const FMilTransportLink*> Candidates;
	for (const FMilTransportLink& Link : TransportLinks) Candidates.Add(&Link);
	Candidates.Sort([](const FMilTransportLink& A, const FMilTransportLink& B)
	{
		return A.Id.ToString() < B.Id.ToString();
	});
	while (Visited.Num() < InfrastructureNodes.Num())
	{
		FName Current = NAME_None;
		double Best = TNumericLimits<double>::Max();
		for (const TPair<FName, double>& Pair : Distance)
		{
			if (Visited.Contains(Pair.Key)) continue;
			if (Pair.Value < Best - UE_DOUBLE_SMALL_NUMBER
				|| (FMath::IsNearlyEqual(Pair.Value, Best) && IsLexicallyBefore(Pair.Key, Current)))
			{
				Current = Pair.Key;
				Best = Pair.Value;
			}
		}
		if (Current.IsNone() || Best == TNumericLimits<double>::Max()) break;
		if (Current == Request.ToNodeId) break;
		Visited.Add(Current);

		for (const FMilTransportLink* Link : Candidates)
		{
			if (!Link || Link->bBlocked || !Request.AllowedModes.Contains(Link->Mode)
				|| (!Request.bAllowModeChanges && Link->Mode != Request.AllowedModes[0])) continue;
			FName Neighbour = NAME_None;
			if (Link->FromNodeId == Current) Neighbour = Link->ToNodeId;
			else if (Link->bBidirectional && Link->ToNodeId == Current) Neighbour = Link->FromNodeId;
			if (Neighbour.IsNone() || Visited.Contains(Neighbour)) continue;
			const FMilInfrastructureStatus* Status = DynamicStates.FindByPredicate([Link](const FMilInfrastructureStatus& Candidate)
			{
				return Candidate.bTransportLink && Candidate.ObjectId == Link->Id;
			});
			if (Status && (Status->Condition == EMilInfrastructureCondition::Blocked
				|| Status->Condition == EMilInfrastructureCondition::Destroyed)) continue;
			const double CapacityFactor = Status ? FMath::Clamp(Status->RemainingCapacityFactor, 0.0, 1.0) : 1.0;
			const double EffectiveCapacity = Link->Capacity * CapacityFactor;
			if (CapacityFactor <= UE_DOUBLE_SMALL_NUMBER || EffectiveCapacity + UE_DOUBLE_SMALL_NUMBER < Request.MinimumCapacity) continue;
			if (Request.RequiredGaugeMm > 0 && Link->Mode == EMilTransportMode::Rail
				&& Link->GaugeMm != Request.RequiredGaugeMm) continue;
			const double ConditionPenalty = Status && Status->Condition != EMilInfrastructureCondition::Intact
				? 1.0 / FMath::Max(CapacityFactor, 0.05) : 1.0;
			const double CandidateCost = Best + Link->LengthKm / Link->SpeedKph * ConditionPenalty;
			const double ExistingCost = Distance.FindRef(Neighbour);
			if (CandidateCost < ExistingCost - UE_DOUBLE_SMALL_NUMBER
				|| (FMath::IsNearlyEqual(CandidateCost, ExistingCost)
					&& IsLexicallyBefore(Link->Id, PreviousLink.FindRef(Neighbour))))
			{
				Distance[Neighbour] = CandidateCost;
				PreviousNode.Add(Neighbour, Current);
				PreviousLink.Add(Neighbour, Link->Id);
			}
		}
	}

	const double* Cost = Distance.Find(Request.ToNodeId);
	if (!Cost || *Cost == TNumericLimits<double>::Max())
	{
		OutResult.FailureReason = TEXT("Keine befahrbare Verbindung fuer die angeforderten Modi und Einschraenkungen");
		return false;
	}
	OutResult.TravelHours = *Cost;
	OutResult.BottleneckCapacity = TNumericLimits<double>::Max();
	FName Step = Request.ToNodeId;
	OutResult.NodeIds.Add(Step);
	while (Step != Request.FromNodeId)
	{
		const FName* Parent = PreviousNode.Find(Step);
		const FName* LinkId = PreviousLink.Find(Step);
		if (!Parent || !LinkId) return false;
		const FMilTransportLink* Link = TransportLinks.FindByPredicate([LinkId](const FMilTransportLink& Candidate)
		{
			return Candidate.Id == *LinkId;
		});
		if (!Link) return false;
		const FMilInfrastructureStatus* Status = DynamicStates.FindByPredicate([Link](const FMilInfrastructureStatus& Candidate)
		{
			return Candidate.bTransportLink && Candidate.ObjectId == Link->Id;
		});
		const double CapacityFactor = Status ? FMath::Clamp(Status->RemainingCapacityFactor, 0.0, 1.0) : 1.0;
		OutResult.LengthKm += Link->LengthKm;
		OutResult.BottleneckCapacity = FMath::Min(OutResult.BottleneckCapacity, Link->Capacity * CapacityFactor);
		OutResult.LinkIds.Insert(*LinkId, 0);
		OutResult.Modes.Insert(Link->Mode, 0);
		Step = *Parent;
		OutResult.NodeIds.Insert(Step, 0);
	}
	if (OutResult.LinkIds.IsEmpty()) OutResult.BottleneckCapacity = 0.0;
	return true;
}

bool FMilWorldMapDocument::MigrateToLatest(FString* OutError)
{
	if (FormatVersion > LatestFormatVersion || FormatVersion < 1)
	{
		if (OutError) *OutError = FString::Printf(TEXT("Nicht unterstuetzte Weltkarten-Paketversion %d"), FormatVersion);
		return false;
	}
	if (FormatVersion == 1)
	{
		if (PackageId.IsNone()) PackageId = TEXT("package:legacy-wk-testregion");
		if (PackageRevision.IsEmpty()) PackageRevision = TEXT("wk1-m9");
		if (ReferenceDate.IsEmpty()) ReferenceDate = TEXT("2022-01-01");
		AddLegacySource(*this);
		const FName LegacySource = Sources[0].Id;
		for (FMilWorldMapState& State : States)
		{
			if (State.SourceId.IsNone()) State.SourceId = LegacySource;
			if (State.SourceFeatureId.IsEmpty()) State.SourceFeatureId = State.Id.ToString();
		}
		for (FMilWorldMapRegion& Region : Regions)
		{
			if (Region.Polygons.IsEmpty() && Region.Boundary.Num() >= 3)
			{
				FMilGeoPolygon& Polygon = Region.Polygons.AddDefaulted_GetRef();
				Polygon.Outer.Points = Region.Boundary;
			}
			if (Region.SourceId.IsNone()) Region.SourceId = LegacySource;
			if (Region.SourceFeatureId.IsEmpty()) Region.SourceFeatureId = Region.Id.ToString();
		}
		for (FMilInfrastructureNode& Node : InfrastructureNodes)
		{
			if (Node.SourceId.IsNone()) Node.SourceId = LegacySource;
			if (Node.SourceFeatureId.IsEmpty()) Node.SourceFeatureId = Node.Id.ToString();
			if (Node.DataDate.IsEmpty()) Node.DataDate = ReferenceDate;
		}
		for (FMilTransportLink& Link : TransportLinks)
		{
			if (Link.SourceId.IsNone()) Link.SourceId = LegacySource;
			if (Link.SourceFeatureId.IsEmpty()) Link.SourceFeatureId = Link.Id.ToString();
			if (Link.Mode == EMilTransportMode::Rail && Link.GaugeMm <= 0) Link.GaugeMm = 1435;
		}
		FormatVersion = LatestFormatVersion;
	}
	return true;
}

bool FMilWorldMapDocument::FromJsonString(const FString& Json, FMilWorldMapDocument& OutDocument, FString* OutError)
{
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError) *OutError = TEXT("JSON konnte nicht gelesen werden");
		return false;
	}
	FMilWorldMapDocument Parsed;
	double Version = 1.0;
	Root->TryGetNumberField(TEXT("formatVersion"), Version);
	Parsed.FormatVersion = static_cast<int32>(Version);
	FString PackageId;
	Root->TryGetStringField(TEXT("packageId"), PackageId);
	Parsed.PackageId = FName(*PackageId);
	Root->TryGetStringField(TEXT("packageRevision"), Parsed.PackageRevision);
	Root->TryGetStringField(TEXT("referenceDate"), Parsed.ReferenceDate);
	Root->TryGetStringField(TEXT("displayName"), Parsed.DisplayName);

	const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
	if (Root->TryGetArrayField(TEXT("sources"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilWorldMapSource& Source = Parsed.Sources.AddDefaulted_GetRef();
			FString Text;
			Object->TryGetStringField(TEXT("id"), Text); Source.Id = FName(*Text);
			Object->TryGetStringField(TEXT("title"), Source.Title);
			Object->TryGetStringField(TEXT("license"), Source.License);
			Object->TryGetStringField(TEXT("url"), Source.SourceUrl);
			Object->TryGetStringField(TEXT("dataDate"), Source.DataDate);
			Object->TryGetStringField(TEXT("sha256"), Source.Sha256);
		}
	}
	if (Root->TryGetArrayField(TEXT("idAliases"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilWorldMapIdAlias& Alias = Parsed.IdAliases.AddDefaulted_GetRef();
			FString Text;
			Object->TryGetStringField(TEXT("legacy"), Text); Alias.LegacyId = FName(*Text);
			Object->TryGetStringField(TEXT("current"), Text); Alias.CurrentId = FName(*Text);
		}
	}
	if (Root->TryGetArrayField(TEXT("states"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilWorldMapState& State = Parsed.States.AddDefaulted_GetRef();
			FString Id; Object->TryGetStringField(TEXT("id"), Id); State.Id = FName(*Id);
			Object->TryGetStringField(TEXT("name"), State.DisplayName);
			Object->TryGetStringField(TEXT("shortName"), State.ShortName);
			State.MapColor = ParseColor(Object, TEXT("color"), FLinearColor::Gray);
			FString SourceText; Object->TryGetStringField(TEXT("source"), SourceText); State.SourceId = FName(*SourceText);
			Object->TryGetStringField(TEXT("sourceFeatureId"), State.SourceFeatureId);
		}
	}
	if (Root->TryGetArrayField(TEXT("regions"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilWorldMapRegion& Region = Parsed.Regions.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Region.Id = FName(*Text);
			Object->TryGetStringField(TEXT("name"), Region.DisplayName);
			Object->TryGetStringField(TEXT("state"), Text); Region.StateId = FName(*Text);
			Text.Reset(); Object->TryGetStringField(TEXT("parent"), Text); Region.ParentRegionId = FName(*Text);
			double Level = 1.0; Object->TryGetNumberField(TEXT("level"), Level); Region.AdministrativeLevel = static_cast<int32>(Level);
			Region.MapColor = ParseColor(Object, TEXT("color"), FLinearColor(0.3f, 0.4f, 0.5f, 1.f));
			FString SourceText; Object->TryGetStringField(TEXT("source"), SourceText); Region.SourceId = FName(*SourceText);
			Object->TryGetStringField(TEXT("sourceFeatureId"), Region.SourceFeatureId);
			double Quality = 1.0; Object->TryGetNumberField(TEXT("qualityLevel"), Quality); Region.QualityLevel = static_cast<int32>(Quality);
			const TArray<TSharedPtr<FJsonValue>>* Boundary = nullptr;
			if (Object->TryGetArrayField(TEXT("boundary"), Boundary) && Boundary)
			{
				for (const TSharedPtr<FJsonValue>& Point : *Boundary)
				{
					FMilGeoCoordinate Coordinate;
					if (ParseCoordinate(Point, Coordinate)) Region.Boundary.Add(Coordinate);
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* Polygons = nullptr;
			if (Object->TryGetArrayField(TEXT("polygons"), Polygons) && Polygons)
			{
				for (const TSharedPtr<FJsonValue>& PolygonValue : *Polygons)
				{
					const TSharedPtr<FJsonObject> PolygonObject = PolygonValue->AsObject();
					if (!PolygonObject) continue;
					const TArray<TSharedPtr<FJsonValue>>* Outer = nullptr;
					if (!PolygonObject->TryGetArrayField(TEXT("outer"), Outer) || !Outer) continue;
					FMilGeoPolygon Polygon;
					if (!ParseRing(*Outer, Polygon.Outer)) continue;
					const TArray<TSharedPtr<FJsonValue>>* Holes = nullptr;
					if (PolygonObject->TryGetArrayField(TEXT("holes"), Holes) && Holes)
					{
						for (const TSharedPtr<FJsonValue>& HoleValue : *Holes)
						{
							const TArray<TSharedPtr<FJsonValue>>* HolePoints = nullptr;
							if (!HoleValue->TryGetArray(HolePoints) || !HolePoints) continue;
							FMilGeoRing Hole;
							if (ParseRing(*HolePoints, Hole)) Polygon.Holes.Add(MoveTemp(Hole));
						}
					}
					Region.Polygons.Add(MoveTemp(Polygon));
				}
			}
		}
	}
	if (Root->TryGetArrayField(TEXT("seaAreas"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilWorldMapSeaArea& Sea = Parsed.SeaAreas.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Sea.Id = FName(*Text);
			Object->TryGetStringField(TEXT("name"), Sea.DisplayName);
			Text.Reset(); Object->TryGetStringField(TEXT("source"), Text); Sea.SourceId = FName(*Text);
			Object->TryGetStringField(TEXT("sourceFeatureId"), Sea.SourceFeatureId);
			const TArray<TSharedPtr<FJsonValue>>* Polygons = nullptr;
			if (Object->TryGetArrayField(TEXT("polygons"), Polygons) && Polygons)
			{
				for (const TSharedPtr<FJsonValue>& PolygonValue : *Polygons)
				{
					const TSharedPtr<FJsonObject> PolygonObject = PolygonValue->AsObject();
					if (!PolygonObject) continue;
					const TArray<TSharedPtr<FJsonValue>>* Outer = nullptr;
					if (!PolygonObject->TryGetArrayField(TEXT("outer"), Outer) || !Outer) continue;
					FMilGeoPolygon Polygon;
					if (!ParseRing(*Outer, Polygon.Outer)) continue;
					const TArray<TSharedPtr<FJsonValue>>* Holes = nullptr;
					if (PolygonObject->TryGetArrayField(TEXT("holes"), Holes) && Holes)
					{
						for (const TSharedPtr<FJsonValue>& HoleValue : *Holes)
						{
							const TArray<TSharedPtr<FJsonValue>>* HolePoints = nullptr;
							if (!HoleValue->TryGetArray(HolePoints) || !HolePoints) continue;
							FMilGeoRing Hole;
							if (ParseRing(*HolePoints, Hole)) Polygon.Holes.Add(MoveTemp(Hole));
						}
					}
					Sea.Polygons.Add(MoveTemp(Polygon));
				}
			}
		}
	}
	if (Root->TryGetArrayField(TEXT("nodes"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilInfrastructureNode& Node = Parsed.InfrastructureNodes.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Node.Id = FName(*Text);
			Object->TryGetStringField(TEXT("name"), Node.DisplayName);
			Object->TryGetStringField(TEXT("type"), Text); Node.Type = ParseInfrastructureType(Text);
			Object->TryGetStringField(TEXT("region"), Text); Node.RegionId = FName(*Text);
			const TSharedPtr<FJsonValue>* Position = Object->Values.Find(TEXT("position"));
			if (Position) ParseCoordinate(*Position, Node.Position);
			Text.Reset(); Object->TryGetStringField(TEXT("source"), Text); Node.SourceId = FName(*Text);
			Object->TryGetStringField(TEXT("sourceFeatureId"), Node.SourceFeatureId);
			Object->TryGetStringField(TEXT("dataDate"), Node.DataDate);
			double Number = 1.0; Object->TryGetNumberField(TEXT("importance"), Number); Node.Importance = static_cast<int32>(Number);
			Number = 1.0; Object->TryGetNumberField(TEXT("qualityLevel"), Number); Node.QualityLevel = static_cast<int32>(Number);
		}
	}
	if (Root->TryGetArrayField(TEXT("links"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilTransportLink& Link = Parsed.TransportLinks.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Link.Id = FName(*Text);
			Object->TryGetStringField(TEXT("from"), Text); Link.FromNodeId = FName(*Text);
			Object->TryGetStringField(TEXT("to"), Text); Link.ToNodeId = FName(*Text);
			Object->TryGetStringField(TEXT("mode"), Text); Link.Mode = ParseTransportMode(Text);
			Object->TryGetNumberField(TEXT("lengthKm"), Link.LengthKm);
			Object->TryGetNumberField(TEXT("capacity"), Link.Capacity);
			Object->TryGetBoolField(TEXT("blocked"), Link.bBlocked);
			Object->TryGetBoolField(TEXT("bidirectional"), Link.bBidirectional);
			Object->TryGetNumberField(TEXT("speedKph"), Link.SpeedKph);
			double Number = 1.0; Object->TryGetNumberField(TEXT("capacityClass"), Number); Link.CapacityClass = static_cast<int32>(Number);
			Number = 0.0; Object->TryGetNumberField(TEXT("gaugeMm"), Number); Link.GaugeMm = static_cast<int32>(Number);
			Text.Reset(); Object->TryGetStringField(TEXT("bottleneckNode"), Text); Link.BottleneckNodeId = FName(*Text);
			Text.Reset(); Object->TryGetStringField(TEXT("source"), Text); Link.SourceId = FName(*Text);
			Object->TryGetStringField(TEXT("sourceFeatureId"), Link.SourceFeatureId);
		}
	}
	if (Root->TryGetArrayField(TEXT("frontLines"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilFrontLine& Front = Parsed.FrontLines.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Front.Id = FName(*Text);
			Object->TryGetStringField(TEXT("sideA"), Text); Front.SideAStateId = FName(*Text);
			Object->TryGetStringField(TEXT("sideB"), Text); Front.SideBStateId = FName(*Text);
			Object->TryGetNumberField(TEXT("contestedWidthKm"), Front.ContestedWidthKm);
			double Revision = 0.0; Object->TryGetNumberField(TEXT("revision"), Revision); Front.Revision = static_cast<int32>(Revision);
			const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
			if (Object->TryGetArrayField(TEXT("points"), Points) && Points)
			{
				for (const TSharedPtr<FJsonValue>& Point : *Points)
				{
					FMilGeoCoordinate Coordinate;
					if (ParseCoordinate(Point, Coordinate)) Front.Points.Add(Coordinate);
				}
			}
		}
	}
	if (Root->TryGetArrayField(TEXT("recognizedBoundaries"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilRecognizedBoundary& Boundary = Parsed.RecognizedBoundaries.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Boundary.Id = FName(*Text);
			Object->TryGetStringField(TEXT("leftState"), Text); Boundary.LeftStateId = FName(*Text);
			Object->TryGetStringField(TEXT("rightState"), Text); Boundary.RightStateId = FName(*Text);
			Object->TryGetStringField(TEXT("status"), Text); Boundary.Status = ParseBoundaryStatus(Text);
			Object->TryGetStringField(TEXT("source"), Text); Boundary.SourceId = FName(*Text);
			Object->TryGetStringField(TEXT("sourceFeatureId"), Boundary.SourceFeatureId);
			const TArray<TSharedPtr<FJsonValue>>* Points = nullptr;
			if (Object->TryGetArrayField(TEXT("points"), Points) && Points)
			{
				for (const TSharedPtr<FJsonValue>& Point : *Points)
				{
					FMilGeoCoordinate Coordinate;
					if (ParseCoordinate(Point, Coordinate)) Boundary.Points.Add(Coordinate);
				}
			}
		}
	}
	if (Root->TryGetArrayField(TEXT("territorialClaims"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilTerritorialClaim& Claim = Parsed.TerritorialClaims.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Claim.Id = FName(*Text);
			Object->TryGetStringField(TEXT("name"), Claim.DisplayName);
			Object->TryGetStringField(TEXT("claimantState"), Text); Claim.ClaimantStateId = FName(*Text);
			Text.Reset(); Object->TryGetStringField(TEXT("subjectRegion"), Text); Claim.SubjectRegionId = FName(*Text);
			Object->TryGetStringField(TEXT("source"), Text); Claim.SourceId = FName(*Text);
			double Revision = 0.0; Object->TryGetNumberField(TEXT("revision"), Revision); Claim.Revision = static_cast<int32>(Revision);
			Object->TryGetBoolField(TEXT("fictionalScenario"), Claim.bFictionalScenario);
			ParsePolygons(Object, Claim.Polygons);
		}
	}
	if (Root->TryGetArrayField(TEXT("controlAreas"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilControlArea& Control = Parsed.ControlAreas.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("id"), Text); Control.Id = FName(*Text);
			Object->TryGetStringField(TEXT("name"), Control.DisplayName);
			Object->TryGetStringField(TEXT("controllerState"), Text); Control.ControllerStateId = FName(*Text);
			double Revision = 0.0; Object->TryGetNumberField(TEXT("revision"), Revision); Control.Revision = static_cast<int32>(Revision);
			Object->TryGetBoolField(TEXT("fictionalScenario"), Control.bFictionalScenario);
			ParsePolygons(Object, Control.Polygons);
		}
	}
	if (Root->TryGetArrayField(TEXT("boundaryRevisions"), Values) && Values)
	{
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			if (!Object) continue;
			FMilBoundaryRevision& Revision = Parsed.BoundaryRevisions.AddDefaulted_GetRef();
			FString Text; Object->TryGetStringField(TEXT("objectId"), Text); Revision.ObjectId = FName(*Text);
			Object->TryGetStringField(TEXT("layer"), Text);
			if (Text == TEXT("RecognizedBoundary")) Revision.Layer = EMilBoundaryLayer::RecognizedBoundary;
			else if (Text == TEXT("TerritorialClaim")) Revision.Layer = EMilBoundaryLayer::TerritorialClaim;
			else if (Text == TEXT("FrontLine")) Revision.Layer = EMilBoundaryLayer::FrontLine;
			else Revision.Layer = EMilBoundaryLayer::ControlArea;
			double Number = 0.0; Object->TryGetNumberField(TEXT("revision"), Number); Revision.Revision = static_cast<int32>(Number);
			Object->TryGetStringField(TEXT("effectiveAt"), Text); FDateTime::ParseIso8601(*Text, Revision.EffectiveAt);
			Object->TryGetStringField(TEXT("reason"), Revision.Reason);
		}
	}
	if (!Parsed.MigrateToLatest(OutError)) return false;
	TArray<FString> Errors;
	if (!Parsed.Validate(Errors))
	{
		if (OutError) *OutError = FString::Join(Errors, TEXT("; "));
		return false;
	}
	OutDocument = MoveTemp(Parsed);
	return true;
}

bool FMilWorldMapDocument::LoadJsonFile(const FString& Filename, FMilWorldMapDocument& OutDocument, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Datei nicht gelesen: %s"), *Filename);
		return false;
	}
	return FromJsonString(Json, OutDocument, OutError);
}

FMilWorldMapDocument FMilWorldMapDocument::MakeMilestoneSample()
{
	FMilWorldMapDocument Result;
	Result.FormatVersion = 1;
	Result.DisplayName = TEXT("WK-Testregion");
	Result.States = {
		MakeState(TEXT("Nordmark"), TEXT("Nordmark"), TEXT("NM"), FLinearColor(0.18f, 0.35f, 0.55f, 1.f)),
		MakeState(TEXT("Mittelbund"), TEXT("Mittelbund"), TEXT("MB"), FLinearColor(0.52f, 0.47f, 0.22f, 1.f)),
		MakeState(TEXT("Suedrepublik"), TEXT("Suedrepublik"), TEXT("SR"), FLinearColor(0.48f, 0.25f, 0.38f, 1.f))
	};
	// Fiktive Bundeslaender mit unregelmaessigen Grenzen. Die Flaechen sind bewusst keine Hexfelder.
	Result.Regions = {
		MakeRegion(TEXT("Nordmark.West"), TEXT("Nordmark - Westland"), TEXT("Nordmark"), FLinearColor(0.18f, 0.35f, 0.55f, 1.f),
			{{53.6, 7.8}, {54.3, 8.4}, {54.1, 10.4}, {52.8, 10.1}, {52.5, 8.5}}),
		MakeRegion(TEXT("Nordmark.Ost"), TEXT("Nordmark - Ostmark"), TEXT("Nordmark"), FLinearColor(0.22f, 0.43f, 0.63f, 1.f),
			{{54.1, 10.4}, {54.0, 12.8}, {52.9, 13.1}, {52.1, 11.7}, {52.8, 10.1}}),
		MakeRegion(TEXT("Mittelbund.Nord"), TEXT("Mittelbund - Nordprovinz"), TEXT("Mittelbund"), FLinearColor(0.42f, 0.38f, 0.18f, 1.f),
			{{52.8, 10.1}, {52.9, 13.1}, {51.2, 13.4}, {50.8, 11.2}, {51.4, 9.5}}),
		MakeRegion(TEXT("Mittelbund.Sued"), TEXT("Mittelbund - Suedprovinz"), TEXT("Mittelbund"), FLinearColor(0.52f, 0.47f, 0.22f, 1.f),
			{{51.4, 9.5}, {50.8, 11.2}, {51.2, 13.4}, {49.2, 13.0}, {48.2, 10.9}, {49.4, 8.7}}),
		MakeRegion(TEXT("Suedrepublik.West"), TEXT("Suedrepublik - Westbezirk"), TEXT("Suedrepublik"), FLinearColor(0.37f, 0.22f, 0.32f, 1.f),
			{{49.4, 8.7}, {48.2, 10.9}, {47.3, 10.2}, {47.6, 7.8}, {48.7, 7.2}}),
		MakeRegion(TEXT("Suedrepublik.Ost"), TEXT("Suedrepublik - Ostbezirk"), TEXT("Suedrepublik"), FLinearColor(0.48f, 0.25f, 0.38f, 1.f),
			{{48.2, 10.9}, {49.2, 13.0}, {48.1, 14.0}, {47.1, 12.8}, {47.3, 10.2}})
	};
	FMilFrontLine& Front = Result.FrontLines.AddDefaulted_GetRef();
	Front.Id = TEXT("Front.Sued");
	Front.SideAStateId = TEXT("Mittelbund");
	Front.SideBStateId = TEXT("Suedrepublik");
	Front.Points = {{49.6, 8.7}, {49.3, 10.8}, {49.4, 12.8}};
	Front.ContestedWidthKm = 18.0;
	Result.MigrateToLatest();
	return Result;
}

FString LexToString(EMilInfrastructureType Type)
{
	switch (Type)
	{
	case EMilInfrastructureType::City: return TEXT("Stadt");
	case EMilInfrastructureType::RoadJunction: return TEXT("Strassenknoten");
	case EMilInfrastructureType::RailJunction: return TEXT("Bahnknoten");
	case EMilInfrastructureType::Port: return TEXT("Hafen");
	case EMilInfrastructureType::Airfield: return TEXT("Flugplatz");
	case EMilInfrastructureType::Depot: return TEXT("Depot");
	case EMilInfrastructureType::Bridge: return TEXT("Bruecke");
	case EMilInfrastructureType::Tunnel: return TEXT("Tunnel");
	case EMilInfrastructureType::MountainPass: return TEXT("Gebirgspass");
	case EMilInfrastructureType::RailwayStation: return TEXT("Bahnhof");
	case EMilInfrastructureType::BorderCrossing: return TEXT("Grenzuebergang");
	case EMilInfrastructureType::TransferHub: return TEXT("Umschlagpunkt");
	default: return TEXT("Infrastruktur");
	}
}

FString LexToString(EMilTransportMode Mode)
{
	switch (Mode)
	{
	case EMilTransportMode::Road: return TEXT("Strasse");
	case EMilTransportMode::Rail: return TEXT("Bahn");
	case EMilTransportMode::Water: return TEXT("Wasserweg");
	case EMilTransportMode::Air: return TEXT("Luftverbindung");
	default: return TEXT("Verbindung");
	}
}

FString LexToString(EMilInfrastructureCondition Condition)
{
	switch (Condition)
	{
	case EMilInfrastructureCondition::Intact: return TEXT("Intakt");
	case EMilInfrastructureCondition::Restricted: return TEXT("Eingeschraenkt");
	case EMilInfrastructureCondition::Blocked: return TEXT("Gesperrt");
	case EMilInfrastructureCondition::Destroyed: return TEXT("Zerstoert");
	case EMilInfrastructureCondition::Repairing: return TEXT("In Reparatur");
	default: return TEXT("Unbekannt");
	}
}

bool MilSim::WorldMap::PointInRing(const FMilGeoCoordinate& Point, const TArray<FMilGeoCoordinate>& Ring)
{
	bool bInside = false;
	const int32 Count = Ring.Num();
	for (int32 I = 0, J = Count - 1; I < Count; J = I++)
	{
		const FMilGeoCoordinate& A = Ring[I];
		const FMilGeoCoordinate& B = Ring[J];
		const bool bCrosses = (A.Latitude > Point.Latitude) != (B.Latitude > Point.Latitude);
		if (bCrosses)
		{
			const double CrossLongitude = (B.Longitude - A.Longitude) * (Point.Latitude - A.Latitude)
				/ (B.Latitude - A.Latitude) + A.Longitude;
			if (Point.Longitude < CrossLongitude)
			{
				bInside = !bInside;
			}
		}
	}
	return bInside;
}

bool MilSim::WorldMap::PointInRegion(const FMilGeoCoordinate& Point, const FMilWorldMapRegion& Region)
{
	for (int32 PolygonIndex = 0; PolygonIndex < Region.PolygonCount(); ++PolygonIndex)
	{
		const TArray<FMilGeoCoordinate>* Outer = Region.OuterRing(PolygonIndex);
		if (!Outer || !PointInRing(Point, *Outer)) continue;
		bool bInsideHole = false;
		if (Region.Polygons.IsValidIndex(PolygonIndex))
		{
			for (const FMilGeoRing& Hole : Region.Polygons[PolygonIndex].Holes)
			{
				if (PointInRing(Point, Hole.Points))
				{
					bInsideHole = true;
					break;
				}
			}
		}
		if (!bInsideHole) return true;
	}
	return false;
}

FVector2D MilSim::WorldMap::FViewTransform::GeoToScreen(const FMilGeoCoordinate& Coordinate, const FVector2D& ViewSize) const
{
	const double CosLatitude = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(CenterDegrees.Y)));
	const double Scale = BasePixelsPerDegree * Zoom;
	return FVector2D(
		ViewSize.X * 0.5 + (Coordinate.Longitude - CenterDegrees.X) * CosLatitude * Scale,
		ViewSize.Y * 0.5 - (Coordinate.Latitude - CenterDegrees.Y) * Scale);
}

FMilGeoCoordinate MilSim::WorldMap::FViewTransform::ScreenToGeo(const FVector2D& Screen, const FVector2D& ViewSize) const
{
	const double CosLatitude = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(CenterDegrees.Y)));
	const double Scale = BasePixelsPerDegree * Zoom;
	return FMilGeoCoordinate(
		CenterDegrees.Y - (Screen.Y - ViewSize.Y * 0.5) / Scale,
		CenterDegrees.X + (Screen.X - ViewSize.X * 0.5) / (CosLatitude * Scale));
}

TArray<FVector2D> MilSim::WorldMap::FViewTransform::ProjectClosedBoundary(
	const TArray<FMilGeoCoordinate>& Boundary, const FVector2D& ViewSize) const
{
	TArray<FVector2D> Points;
	Points.Reserve(Boundary.Num() + 1);
	for (const FMilGeoCoordinate& Coordinate : Boundary)
	{
		Points.Add(GeoToScreen(Coordinate, ViewSize));
	}
	if (!Points.IsEmpty())
	{
		// Nicht Points.Add(Points[0]): UE 5.7 verbietet Aliasing mit einem Element des veraenderten TArray.
		const FVector2D FirstPoint = Points[0];
		Points.Add(FirstPoint);
	}
	return Points;
}

void MilSim::WorldMap::FViewTransform::PanPixels(const FVector2D& PixelDelta)
{
	const double CosLatitude = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(CenterDegrees.Y)));
	const double Scale = BasePixelsPerDegree * Zoom;
	CenterDegrees.X -= PixelDelta.X / (CosLatitude * Scale);
	CenterDegrees.Y += PixelDelta.Y / Scale;
	CenterDegrees.X = FMath::Clamp(CenterDegrees.X, -180.0, 180.0);
	CenterDegrees.Y = FMath::Clamp(CenterDegrees.Y, -85.0, 85.0);
}

void MilSim::WorldMap::FViewTransform::ZoomBy(double Factor)
{
	Zoom = FMath::Clamp(Zoom * Factor, 0.25, 16.0);
}
