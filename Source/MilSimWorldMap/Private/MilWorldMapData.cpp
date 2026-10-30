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
		return EMilInfrastructureType::City;
	}

	EMilTransportMode ParseTransportMode(const FString& Text)
	{
		if (Text == TEXT("Rail")) return EMilTransportMode::Rail;
		if (Text == TEXT("Water")) return EMilTransportMode::Water;
		if (Text == TEXT("Air")) return EMilTransportMode::Air;
		return EMilTransportMode::Road;
	}
}

FMilGeoCoordinate FMilWorldMapRegion::LabelPosition() const
{
	if (Boundary.IsEmpty()) return FMilGeoCoordinate();
	double Latitude = 0.0;
	double Longitude = 0.0;
	for (const FMilGeoCoordinate& Coordinate : Boundary)
	{
		Latitude += Coordinate.Latitude;
		Longitude += Coordinate.Longitude;
	}
	return FMilGeoCoordinate(Latitude / Boundary.Num(), Longitude / Boundary.Num());
}

bool FMilWorldMapDocument::Validate(TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	TSet<FName> StateIds;
	for (const FMilWorldMapState& State : States)
	{
		if (State.Id.IsNone() || StateIds.Contains(State.Id))
		{
			OutErrors.Add(FString::Printf(TEXT("Ungueltige oder doppelte Staats-ID: %s"), *State.Id.ToString()));
		}
		StateIds.Add(State.Id);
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
		if (Region.Boundary.Num() < 3)
		{
			OutErrors.Add(FString::Printf(TEXT("Region %s hat weniger als drei Grenzpunkte"), *Region.Id.ToString()));
		}
		for (const FMilGeoCoordinate& Coordinate : Region.Boundary)
		{
			if (!Coordinate.IsValid())
			{
				OutErrors.Add(FString::Printf(TEXT("Region %s enthaelt eine ungueltige Koordinate"), *Region.Id.ToString()));
				break;
			}
		}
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
		if (!Node.Position.IsValid() || (!Node.RegionId.IsNone() && !Ids.Contains(Node.RegionId)))
		{
			OutErrors.Add(FString::Printf(TEXT("Infrastruktur %s hat ungueltige Lage oder Region"), *Node.Id.ToString()));
		}
	}
	TSet<FName> LinkIds;
	for (const FMilTransportLink& Link : TransportLinks)
	{
		if (Link.Id.IsNone() || LinkIds.Contains(Link.Id) || !NodeIds.Contains(Link.FromNodeId)
			|| !NodeIds.Contains(Link.ToNodeId) || Link.LengthKm <= 0.0 || Link.Capacity <= 0.0)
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
	return OutErrors.IsEmpty();
}

const FMilWorldMapState* FMilWorldMapDocument::FindState(FName Id) const
{
	return States.FindByPredicate([Id](const FMilWorldMapState& State) { return State.Id == Id; });
}

const FMilWorldMapRegion* FMilWorldMapDocument::FindRegion(FName Id) const
{
	return Regions.FindByPredicate([Id](const FMilWorldMapRegion& Region) { return Region.Id == Id; });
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

const FMilInfrastructureNode* FMilWorldMapDocument::FindNode(FName Id) const
{
	return InfrastructureNodes.FindByPredicate([Id](const FMilInfrastructureNode& Node) { return Node.Id == Id; });
}

const FMilFrontLine* FMilWorldMapDocument::FindFrontLine(FName Id) const
{
	return FrontLines.FindByPredicate([Id](const FMilFrontLine& Front) { return Front.Id == Id; });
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
	OutNodeIds.Reset();
	OutLengthKm = 0.0;
	if (!FindNode(FromNodeId) || !FindNode(ToNodeId)) return false;

	TMap<FName, double> Distance;
	TMap<FName, FName> Previous;
	TSet<FName> Visited;
	for (const FMilInfrastructureNode& Node : InfrastructureNodes) Distance.Add(Node.Id, TNumericLimits<double>::Max());
	Distance[FromNodeId] = 0.0;

	while (Visited.Num() < InfrastructureNodes.Num())
	{
		FName Current = NAME_None;
		double Best = TNumericLimits<double>::Max();
		for (const TPair<FName, double>& Pair : Distance)
		{
			if (!Visited.Contains(Pair.Key) && Pair.Value < Best) { Current = Pair.Key; Best = Pair.Value; }
		}
		if (Current.IsNone()) break;
		if (Current == ToNodeId) break;
		Visited.Add(Current);
		for (const FMilTransportLink& Link : TransportLinks)
		{
			if (Link.bBlocked || Link.Mode != Mode) continue;
			FName Neighbour = NAME_None;
			if (Link.FromNodeId == Current) Neighbour = Link.ToNodeId;
			else if (Link.ToNodeId == Current) Neighbour = Link.FromNodeId;
			if (Neighbour.IsNone() || Visited.Contains(Neighbour)) continue;
			const double Candidate = Best + Link.LengthKm;
			if (Candidate < Distance.FindRef(Neighbour))
			{
				Distance[Neighbour] = Candidate;
				Previous.Add(Neighbour, Current);
			}
		}
	}

	const double* Length = Distance.Find(ToNodeId);
	if (!Length || *Length == TNumericLimits<double>::Max()) return false;
	OutLengthKm = *Length;
	FName Step = ToNodeId;
	OutNodeIds.Add(Step);
	while (Step != FromNodeId)
	{
		const FName* Parent = Previous.Find(Step);
		if (!Parent) { OutNodeIds.Reset(); OutLengthKm = 0.0; return false; }
		Step = *Parent;
		OutNodeIds.Insert(Step, 0);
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
	Root->TryGetStringField(TEXT("displayName"), Parsed.DisplayName);

	const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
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
			const TArray<TSharedPtr<FJsonValue>>* Boundary = nullptr;
			if (Object->TryGetArrayField(TEXT("boundary"), Boundary) && Boundary)
			{
				for (const TSharedPtr<FJsonValue>& Point : *Boundary)
				{
					FMilGeoCoordinate Coordinate;
					if (ParseCoordinate(Point, Coordinate)) Region.Boundary.Add(Coordinate);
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

bool MilSim::WorldMap::PointInRegion(const FMilGeoCoordinate& Point, const FMilWorldMapRegion& Region)
{
	bool bInside = false;
	const int32 Count = Region.Boundary.Num();
	for (int32 I = 0, J = Count - 1; I < Count; J = I++)
	{
		const FMilGeoCoordinate& A = Region.Boundary[I];
		const FMilGeoCoordinate& B = Region.Boundary[J];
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
