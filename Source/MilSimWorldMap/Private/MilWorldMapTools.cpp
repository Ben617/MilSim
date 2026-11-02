#include "MilWorldMapTools.h"

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	FMilGeoBounds BoundsOf(const TArray<FMilGeoCoordinate>& Points)
	{
		FMilGeoBounds Result;
		for (const FMilGeoCoordinate& Point : Points) Result.Include(Point);
		return Result;
	}

	FMilGeoBounds BoundsOf(const TArray<FMilGeoPolygon>& Polygons)
	{
		FMilGeoBounds Result;
		for (const FMilGeoPolygon& Polygon : Polygons)
		{
			for (const FMilGeoCoordinate& Point : Polygon.Outer.Points) Result.Include(Point);
			for (const FMilGeoRing& Hole : Polygon.Holes)
			{
				for (const FMilGeoCoordinate& Point : Hole.Points) Result.Include(Point);
			}
		}
		return Result;
	}

	uint32 HashCoordinate(const FMilGeoCoordinate& Coordinate)
	{
		return HashCombine(GetTypeHash(Coordinate.Latitude), GetTypeHash(Coordinate.Longitude));
	}

	uint32 HashRegionGeometry(const FMilWorldMapRegion& Region)
	{
		uint32 Hash = GetTypeHash(Region.PolygonCount());
		for (int32 Index = 0; Index < Region.PolygonCount(); ++Index)
		{
			const TArray<FMilGeoCoordinate>* Ring = Region.OuterRing(Index);
			if (!Ring) continue;
			for (const FMilGeoCoordinate& Coordinate : *Ring) Hash = HashCombine(Hash, HashCoordinate(Coordinate));
		}
		return Hash;
	}

	uint32 HashBoundaryGeometry(const FMilRecognizedBoundary& Boundary)
	{
		uint32 Hash = 0;
		for (const FMilGeoCoordinate& Coordinate : Boundary.Points) Hash = HashCombine(Hash, HashCoordinate(Coordinate));
		return Hash;
	}

	void AddChange(FMilWorldMapPackageDiff& Diff, EMilWorldMapFeatureKind Kind, FName Id,
		EMilWorldMapChangeType Type, FName NewId = NAME_None)
	{
		FMilWorldMapPackageChange& Change = Diff.Changes.AddDefaulted_GetRef();
		Change.Kind = Kind;
		Change.Id = Id;
		Change.NewId = NewId;
		Change.ChangeType = Type;
		switch (Type)
		{
		case EMilWorldMapChangeType::Added: ++Diff.Added; break;
		case EMilWorldMapChangeType::Removed: ++Diff.Removed; break;
		case EMilWorldMapChangeType::GeometryChanged: ++Diff.GeometryChanged; break;
		case EMilWorldMapChangeType::MetadataChanged: ++Diff.MetadataChanged; break;
		case EMilWorldMapChangeType::IdMigrated: ++Diff.IdMigrated; break;
		default: break;
		}
	}

	FString SearchKey(const FMilWorldMapSearchResult& Result)
	{
		return FString::Printf(TEXT("%02d:%s"), static_cast<int32>(Result.Kind), *Result.Id.ToString());
	}
}

bool FMilGeoBounds::IsValid() const
{
	return MinLatitude <= MaxLatitude && MinLongitude <= MaxLongitude;
}

void FMilGeoBounds::Include(const FMilGeoCoordinate& Coordinate)
{
	if (!Coordinate.IsValid()) return;
	MinLatitude = FMath::Min(MinLatitude, Coordinate.Latitude);
	MinLongitude = FMath::Min(MinLongitude, Coordinate.Longitude);
	MaxLatitude = FMath::Max(MaxLatitude, Coordinate.Latitude);
	MaxLongitude = FMath::Max(MaxLongitude, Coordinate.Longitude);
}

bool FMilGeoBounds::Contains(const FMilGeoCoordinate& Coordinate) const
{
	return IsValid() && Coordinate.Latitude >= MinLatitude && Coordinate.Latitude <= MaxLatitude
		&& Coordinate.Longitude >= MinLongitude && Coordinate.Longitude <= MaxLongitude;
}

bool FMilGeoBounds::Intersects(const FMilGeoBounds& Other) const
{
	return IsValid() && Other.IsValid() && MinLatitude <= Other.MaxLatitude && MaxLatitude >= Other.MinLatitude
		&& MinLongitude <= Other.MaxLongitude && MaxLongitude >= Other.MinLongitude;
}

FMilGeoBounds FMilGeoBounds::Around(const FMilGeoCoordinate& Coordinate, double HalfExtentDegrees)
{
	FMilGeoBounds Result;
	Result.MinLatitude = Coordinate.Latitude - HalfExtentDegrees;
	Result.MaxLatitude = Coordinate.Latitude + HalfExtentDegrees;
	Result.MinLongitude = Coordinate.Longitude - HalfExtentDegrees;
	Result.MaxLongitude = Coordinate.Longitude + HalfExtentDegrees;
	return Result;
}

FMilWorldMapSpatialIndex::FMilWorldMapSpatialIndex(double InCellSizeDegrees)
	: CellSizeDegrees(FMath::Clamp(InCellSizeDegrees, 0.1, 30.0))
{
}

int64 FMilWorldMapSpatialIndex::CellKey(int32 LatitudeCell, int32 LongitudeCell) const
{
	return static_cast<int64>((static_cast<uint64>(static_cast<uint32>(LatitudeCell)) << 32)
		| static_cast<uint32>(LongitudeCell));
}

void FMilWorldMapSpatialIndex::Add(EMilWorldMapFeatureKind Kind, FName Id, const FMilGeoBounds& Bounds)
{
	if (Id.IsNone() || !Bounds.IsValid()) return;
	const FMilSpatialFeatureRef Ref{Kind, Id};
	FeatureBounds.Add(Ref, Bounds);
	const int32 MinLat = FMath::FloorToInt(Bounds.MinLatitude / CellSizeDegrees);
	const int32 MaxLat = FMath::FloorToInt(Bounds.MaxLatitude / CellSizeDegrees);
	const int32 MinLon = FMath::FloorToInt(Bounds.MinLongitude / CellSizeDegrees);
	const int32 MaxLon = FMath::FloorToInt(Bounds.MaxLongitude / CellSizeDegrees);
	for (int32 Latitude = MinLat; Latitude <= MaxLat; ++Latitude)
	{
		for (int32 Longitude = MinLon; Longitude <= MaxLon; ++Longitude)
		{
			Cells.FindOrAdd(CellKey(Latitude, Longitude)).Add(Ref);
		}
	}
}

void FMilWorldMapSpatialIndex::Build(const FMilWorldMapDocument& Document)
{
	Cells.Reset();
	FeatureBounds.Reset();
	for (const FMilWorldMapRegion& Region : Document.Regions) Add(EMilWorldMapFeatureKind::Region, Region.Id, BoundsOf(Region.Polygons));
	for (const FMilWorldMapSeaArea& Sea : Document.SeaAreas) Add(EMilWorldMapFeatureKind::SeaArea, Sea.Id, BoundsOf(Sea.Polygons));
	for (const FMilInfrastructureNode& Node : Document.InfrastructureNodes)
		Add(EMilWorldMapFeatureKind::InfrastructureNode, Node.Id, FMilGeoBounds::Around(Node.Position));
	for (const FMilTransportLink& Link : Document.TransportLinks)
	{
		FMilGeoBounds Bounds;
		const FMilInfrastructureNode* From = Document.FindNode(Link.FromNodeId);
		const FMilInfrastructureNode* To = Document.FindNode(Link.ToNodeId);
		if (From) Bounds.Include(From->Position);
		if (To) Bounds.Include(To->Position);
		Add(EMilWorldMapFeatureKind::TransportLink, Link.Id, Bounds);
	}
	for (const FMilRecognizedBoundary& Boundary : Document.RecognizedBoundaries)
		Add(EMilWorldMapFeatureKind::RecognizedBoundary, Boundary.Id, BoundsOf(Boundary.Points));
	for (const FMilTerritorialClaim& Claim : Document.TerritorialClaims)
		Add(EMilWorldMapFeatureKind::TerritorialClaim, Claim.Id, BoundsOf(Claim.Polygons));
	for (const FMilControlArea& Control : Document.ControlAreas)
		Add(EMilWorldMapFeatureKind::ControlArea, Control.Id, BoundsOf(Control.Polygons));
	for (const FMilFrontLine& Front : Document.FrontLines)
		Add(EMilWorldMapFeatureKind::FrontLine, Front.Id, BoundsOf(Front.Points));
}

TArray<FMilSpatialFeatureRef> FMilWorldMapSpatialIndex::Query(const FMilGeoBounds& Bounds,
	TOptional<EMilWorldMapFeatureKind> Kind) const
{
	TSet<FMilSpatialFeatureRef> Unique;
	if (!Bounds.IsValid()) return {};
	const int32 MinLat = FMath::FloorToInt(Bounds.MinLatitude / CellSizeDegrees);
	const int32 MaxLat = FMath::FloorToInt(Bounds.MaxLatitude / CellSizeDegrees);
	const int32 MinLon = FMath::FloorToInt(Bounds.MinLongitude / CellSizeDegrees);
	const int32 MaxLon = FMath::FloorToInt(Bounds.MaxLongitude / CellSizeDegrees);
	for (int32 Latitude = MinLat; Latitude <= MaxLat; ++Latitude)
	{
		for (int32 Longitude = MinLon; Longitude <= MaxLon; ++Longitude)
		{
			const TArray<FMilSpatialFeatureRef>* Bucket = Cells.Find(CellKey(Latitude, Longitude));
			if (!Bucket) continue;
			for (const FMilSpatialFeatureRef& Ref : *Bucket)
			{
				const FMilGeoBounds* Feature = FeatureBounds.Find(Ref);
				if ((!Kind.IsSet() || Ref.Kind == Kind.GetValue()) && Feature && Feature->Intersects(Bounds)) Unique.Add(Ref);
			}
		}
	}
	TArray<FMilSpatialFeatureRef> Result = Unique.Array();
	Result.Sort([](const FMilSpatialFeatureRef& A, const FMilSpatialFeatureRef& B)
	{
		return A.Kind != B.Kind ? static_cast<uint8>(A.Kind) < static_cast<uint8>(B.Kind) : A.Id.ToString() < B.Id.ToString();
	});
	return Result;
}

const FMilWorldMapRegion* FMilWorldMapSpatialIndex::FindRegionAt(const FMilWorldMapDocument& Document,
	const FMilGeoCoordinate& Coordinate) const
{
	const TArray<FMilSpatialFeatureRef> Candidates = Query(FMilGeoBounds::Around(Coordinate), EMilWorldMapFeatureKind::Region);
	const FMilWorldMapRegion* Best = nullptr;
	for (const FMilSpatialFeatureRef& Candidate : Candidates)
	{
		const FMilWorldMapRegion* Region = Document.FindRegion(Candidate.Id);
		if (Region && MilSim::WorldMap::PointInRegion(Coordinate, *Region)
			&& (!Best || Region->AdministrativeLevel > Best->AdministrativeLevel
				|| (Region->AdministrativeLevel == Best->AdministrativeLevel && Region->Id.ToString() < Best->Id.ToString())))
		{
			Best = Region;
		}
	}
	return Best;
}

TArray<FMilWorldMapSearchResult> MilSim::WorldMap::Tools::Search(const FMilWorldMapDocument& Document,
	const FString& Query, int32 MaximumResults)
{
	const FString Needle = Query.TrimStartAndEnd().ToLower();
	if (Needle.IsEmpty() || MaximumResults <= 0) return {};
	struct FCandidate { int32 Score; FMilWorldMapSearchResult Result; };
	TArray<FCandidate> Candidates;
	auto Add = [&Candidates, &Needle](EMilWorldMapFeatureKind Kind, FName Id, const FString& Name, FName SourceId)
	{
		const FString IdText = Id.ToString().ToLower();
		const FString NameText = Name.ToLower();
		const FString SourceText = SourceId.ToString().ToLower();
		int32 Score = 0;
		if (IdText == Needle || SourceText == Needle) Score = 100;
		else if (NameText == Needle) Score = 90;
		else if (IdText.StartsWith(Needle) || NameText.StartsWith(Needle)) Score = 70;
		else if (IdText.Contains(Needle) || NameText.Contains(Needle) || SourceText.Contains(Needle)) Score = 40;
		if (Score <= 0) return;
		FCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.Score = Score;
		Candidate.Result.Kind = Kind;
		Candidate.Result.Id = Id;
		Candidate.Result.DisplayName = Name;
		Candidate.Result.SourceId = SourceId;
	};
	for (const FMilWorldMapRegion& Region : Document.Regions) Add(EMilWorldMapFeatureKind::Region, Region.Id, Region.DisplayName, Region.SourceId);
	for (const FMilWorldMapSeaArea& Sea : Document.SeaAreas) Add(EMilWorldMapFeatureKind::SeaArea, Sea.Id, Sea.DisplayName, Sea.SourceId);
	for (const FMilInfrastructureNode& Node : Document.InfrastructureNodes) Add(EMilWorldMapFeatureKind::InfrastructureNode, Node.Id, Node.DisplayName, Node.SourceId);
	for (const FMilTransportLink& Link : Document.TransportLinks)
		Add(EMilWorldMapFeatureKind::TransportLink, Link.Id,
			FString::Printf(TEXT("%s - %s"), *Link.FromNodeId.ToString(), *Link.ToNodeId.ToString()), Link.SourceId);
	for (const FMilRecognizedBoundary& Boundary : Document.RecognizedBoundaries)
		Add(EMilWorldMapFeatureKind::RecognizedBoundary, Boundary.Id, Boundary.SourceFeatureId, Boundary.SourceId);
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		return A.Score != B.Score ? A.Score > B.Score : SearchKey(A.Result) < SearchKey(B.Result);
	});
	TArray<FMilWorldMapSearchResult> Result;
	for (int32 Index = 0; Index < FMath::Min(MaximumResults, Candidates.Num()); ++Index) Result.Add(Candidates[Index].Result);
	return Result;
}

FMilWorldMapPackageDiff MilSim::WorldMap::Tools::ComparePackages(const FMilWorldMapDocument& Before,
	const FMilWorldMapDocument& After)
{
	FMilWorldMapPackageDiff Diff;
	TMap<FName, uint32> BeforeRegions;
	TMap<FName, uint32> AfterRegions;
	for (const FMilWorldMapRegion& Region : Before.Regions) BeforeRegions.Add(Region.Id, HashRegionGeometry(Region));
	for (const FMilWorldMapRegion& Region : After.Regions) AfterRegions.Add(Region.Id, HashRegionGeometry(Region));
	for (const TPair<FName, uint32>& Pair : BeforeRegions)
	{
		const uint32* NewHash = AfterRegions.Find(Pair.Key);
		if (NewHash && *NewHash != Pair.Value) AddChange(Diff, EMilWorldMapFeatureKind::Region, Pair.Key, EMilWorldMapChangeType::GeometryChanged);
		else if (!NewHash)
		{
			const FName Resolved = After.ResolveAlias(Pair.Key);
			if (Resolved != Pair.Key && AfterRegions.Contains(Resolved)) AddChange(Diff, EMilWorldMapFeatureKind::Region, Pair.Key, EMilWorldMapChangeType::IdMigrated, Resolved);
			else AddChange(Diff, EMilWorldMapFeatureKind::Region, Pair.Key, EMilWorldMapChangeType::Removed);
		}
	}
	for (const TPair<FName, uint32>& Pair : AfterRegions) if (!BeforeRegions.Contains(Pair.Key)
		&& !Before.Regions.ContainsByPredicate([&After, &Pair](const FMilWorldMapRegion& Region) { return After.ResolveAlias(Region.Id) == Pair.Key; }))
		AddChange(Diff, EMilWorldMapFeatureKind::Region, Pair.Key, EMilWorldMapChangeType::Added);

	auto NodeSignature = [](const FMilInfrastructureNode& Node)
	{
		return HashCombine(HashCombine(GetTypeHash(Node.RegionId), HashCoordinate(Node.Position)), GetTypeHash(Node.DisplayName));
	};
	TMap<FName, uint32> BeforeNodes;
	TMap<FName, uint32> AfterNodes;
	for (const FMilInfrastructureNode& Node : Before.InfrastructureNodes) BeforeNodes.Add(Node.Id, NodeSignature(Node));
	for (const FMilInfrastructureNode& Node : After.InfrastructureNodes) AfterNodes.Add(Node.Id, NodeSignature(Node));
	for (const TPair<FName, uint32>& Pair : BeforeNodes)
	{
		const uint32* NewHash = AfterNodes.Find(Pair.Key);
		if (!NewHash) AddChange(Diff, EMilWorldMapFeatureKind::InfrastructureNode, Pair.Key, EMilWorldMapChangeType::Removed);
		else if (*NewHash != Pair.Value) AddChange(Diff, EMilWorldMapFeatureKind::InfrastructureNode, Pair.Key, EMilWorldMapChangeType::MetadataChanged);
	}
	for (const TPair<FName, uint32>& Pair : AfterNodes) if (!BeforeNodes.Contains(Pair.Key))
		AddChange(Diff, EMilWorldMapFeatureKind::InfrastructureNode, Pair.Key, EMilWorldMapChangeType::Added);

	auto LinkSignature = [](const FMilTransportLink& Link)
	{
		return HashCombine(HashCombine(GetTypeHash(Link.FromNodeId), GetTypeHash(Link.ToNodeId)),
			HashCombine(GetTypeHash(Link.LengthKm), GetTypeHash(Link.Capacity)));
	};
	TMap<FName, uint32> BeforeLinks;
	TMap<FName, uint32> AfterLinks;
	for (const FMilTransportLink& Link : Before.TransportLinks) BeforeLinks.Add(Link.Id, LinkSignature(Link));
	for (const FMilTransportLink& Link : After.TransportLinks) AfterLinks.Add(Link.Id, LinkSignature(Link));
	for (const TPair<FName, uint32>& Pair : BeforeLinks)
	{
		const uint32* NewHash = AfterLinks.Find(Pair.Key);
		if (!NewHash) AddChange(Diff, EMilWorldMapFeatureKind::TransportLink, Pair.Key, EMilWorldMapChangeType::Removed);
		else if (*NewHash != Pair.Value) AddChange(Diff, EMilWorldMapFeatureKind::TransportLink, Pair.Key, EMilWorldMapChangeType::MetadataChanged);
	}
	for (const TPair<FName, uint32>& Pair : AfterLinks) if (!BeforeLinks.Contains(Pair.Key))
		AddChange(Diff, EMilWorldMapFeatureKind::TransportLink, Pair.Key, EMilWorldMapChangeType::Added);

	TMap<FName, uint32> BeforeBoundaries;
	TMap<FName, uint32> AfterBoundaries;
	for (const FMilRecognizedBoundary& Boundary : Before.RecognizedBoundaries) BeforeBoundaries.Add(Boundary.Id, HashBoundaryGeometry(Boundary));
	for (const FMilRecognizedBoundary& Boundary : After.RecognizedBoundaries) AfterBoundaries.Add(Boundary.Id, HashBoundaryGeometry(Boundary));
	for (const TPair<FName, uint32>& Pair : BeforeBoundaries)
	{
		const uint32* NewHash = AfterBoundaries.Find(Pair.Key);
		if (!NewHash) AddChange(Diff, EMilWorldMapFeatureKind::RecognizedBoundary, Pair.Key, EMilWorldMapChangeType::Removed);
		else if (*NewHash != Pair.Value) AddChange(Diff, EMilWorldMapFeatureKind::RecognizedBoundary, Pair.Key, EMilWorldMapChangeType::GeometryChanged);
	}
	for (const TPair<FName, uint32>& Pair : AfterBoundaries) if (!BeforeBoundaries.Contains(Pair.Key))
		AddChange(Diff, EMilWorldMapFeatureKind::RecognizedBoundary, Pair.Key, EMilWorldMapChangeType::Added);
	Diff.Changes.Sort([](const FMilWorldMapPackageChange& A, const FMilWorldMapPackageChange& B)
	{
		return A.Kind != B.Kind ? static_cast<uint8>(A.Kind) < static_cast<uint8>(B.Kind) : A.Id.ToString() < B.Id.ToString();
	});
	return Diff;
}

bool FMilWorldMapImportReport::LoadJsonFile(const FString& Filename, FMilWorldMapImportReport& OutReport, FString* OutError)
{
	FString Json;
	if (!FFileHelper::LoadFileToString(Json, *Filename))
	{
		if (OutError) *OutError = FString::Printf(TEXT("Importbericht nicht gelesen: %s"), *Filename);
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		if (OutError) *OutError = TEXT("Importbericht ist kein gueltiges JSON");
		return false;
	}
	FMilWorldMapImportReport Parsed;
	Root->TryGetStringField(TEXT("tool"), Parsed.Tool);
	Root->TryGetStringField(TEXT("sourceCommit"), Parsed.SourceCommit);
	const TSharedPtr<FJsonObject>* Sources = nullptr;
	if (Root->TryGetObjectField(TEXT("sourceFiles"), Sources) && Sources && Sources->IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*Sources)->Values) Parsed.SourceFiles.Add(Pair.Key, Pair.Value->AsString());
	}
	const TSharedPtr<FJsonObject>* CountObject = nullptr;
	if (Root->TryGetObjectField(TEXT("counts"), CountObject) && CountObject && CountObject->IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*CountObject)->Values) Parsed.Counts.Add(Pair.Key, static_cast<int32>(Pair.Value->AsNumber()));
	}
	auto ReadStrings = [Root](const TCHAR* Field, TArray<FString>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (Root->TryGetArrayField(Field, Values) && Values) for (const TSharedPtr<FJsonValue>& Value : *Values) Out.Add(Value->AsString());
	};
	ReadStrings(TEXT("warnings"), Parsed.Warnings);
	ReadStrings(TEXT("errors"), Parsed.Errors);
	OutReport = MoveTemp(Parsed);
	return true;
}

bool FMilWorldMapImportReport::ValidateAgainst(const FMilWorldMapDocument& Document, TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
	if (Tool.IsEmpty() || SourceCommit.IsEmpty()) OutErrors.Add(TEXT("Importbericht ohne Werkzeug oder Quellenrevision"));
	for (const FString& Error : Errors) OutErrors.Add(FString::Printf(TEXT("Importfehler: %s"), *Error));
	if (Counts.FindRef(TEXT("states")) != Document.States.Num()) OutErrors.Add(TEXT("Staatszahl weicht vom Paket ab"));
	if (Counts.FindRef(TEXT("seaAreas")) != Document.SeaAreas.Num()) OutErrors.Add(TEXT("Seegebietszahl weicht vom Paket ab"));
	if (Counts.FindRef(TEXT("recognizedBoundaries")) != Document.RecognizedBoundaries.Num()) OutErrors.Add(TEXT("Grenzzahl weicht vom Paket ab"));
	if (Counts.FindRef(TEXT("infrastructureNodes")) != Document.InfrastructureNodes.Num()) OutErrors.Add(TEXT("Infrastrukturzahl weicht vom Paket ab"));
	if (Counts.FindRef(TEXT("transportLinks")) != Document.TransportLinks.Num()) OutErrors.Add(TEXT("Verbindungszahl weicht vom Paket ab"));
	for (const FMilWorldMapSource& Source : Document.Sources)
	{
		if (Source.Sha256.IsEmpty()) continue;
		bool bFound = false;
		for (const TPair<FString, FString>& Pair : SourceFiles)
		{
			if (Source.Title.Contains(Pair.Key) && Source.Sha256.Equals(Pair.Value, ESearchCase::IgnoreCase)) { bFound = true; break; }
		}
		if (!bFound) OutErrors.Add(FString::Printf(TEXT("Quellenpruefsumme fehlt oder weicht ab: %s"), *Source.Id.ToString()));
	}
	return OutErrors.IsEmpty();
}

EMilWorldMapDetailLevel MilSim::WorldMap::Tools::DetailLevelForZoom(double Zoom)
{
	if (Zoom < 0.75) return EMilWorldMapDetailLevel::World;
	if (Zoom < 2.0) return EMilWorldMapDetailLevel::Regional;
	return EMilWorldMapDetailLevel::Near;
}

bool MilSim::WorldMap::Tools::ShouldDraw(const FMilWorldMapRegion& Region, EMilWorldMapDetailLevel Level)
{
	return Level == EMilWorldMapDetailLevel::Near || (Level == EMilWorldMapDetailLevel::Regional && Region.AdministrativeLevel <= 1)
		|| (Level == EMilWorldMapDetailLevel::World && Region.AdministrativeLevel == 0);
}

bool MilSim::WorldMap::Tools::ShouldDraw(const FMilInfrastructureNode& Node, EMilWorldMapDetailLevel Level)
{
	return Level == EMilWorldMapDetailLevel::Near || Node.Importance >= (Level == EMilWorldMapDetailLevel::World ? 8 : 6);
}

bool MilSim::WorldMap::Tools::ShouldDraw(const FMilTransportLink& Link, EMilWorldMapDetailLevel Level)
{
	return Level == EMilWorldMapDetailLevel::Near
		|| (Level == EMilWorldMapDetailLevel::World && Link.CapacityClass >= 4 && Link.LengthKm >= 100.0)
		|| (Level == EMilWorldMapDetailLevel::Regional && Link.CapacityClass >= 3 && Link.LengthKm >= 20.0);
}

int32 MilSim::WorldMap::Tools::LabelPriority(const FMilWorldMapRegion& Region)
{
	return 2000 - Region.AdministrativeLevel * 250;
}

int32 MilSim::WorldMap::Tools::LabelPriority(const FMilInfrastructureNode& Node)
{
	const int32 TypeBonus = Node.Type == EMilInfrastructureType::City ? 80
		: Node.Type == EMilInfrastructureType::Port || Node.Type == EMilInfrastructureType::Airfield ? 40 : 0;
	return Node.Importance * 100 + TypeBonus;
}

FMilWorldMapViewMetrics MilSim::WorldMap::Tools::MeasureView(const FMilWorldMapDocument& Document,
	const FMilWorldMapSpatialIndex& Index, const FMilGeoBounds& Bounds, double Zoom)
{
	FMilWorldMapViewMetrics Result;
	Result.DetailLevel = DetailLevelForZoom(Zoom);
	const TArray<FMilSpatialFeatureRef> Features = Index.Query(Bounds);
	for (const FMilSpatialFeatureRef& Ref : Features)
	{
		switch (Ref.Kind)
		{
		case EMilWorldMapFeatureKind::Region:
			if (const FMilWorldMapRegion* Region = Document.FindRegion(Ref.Id); Region && ShouldDraw(*Region, Result.DetailLevel))
			{
				++Result.RegionCount; ++Result.LabelCandidateCount; Result.Fingerprint = HashCombine(Result.Fingerprint, GetTypeHash(Ref));
			}
			break;
		case EMilWorldMapFeatureKind::InfrastructureNode:
			if (const FMilInfrastructureNode* Node = Document.FindNode(Ref.Id); Node && ShouldDraw(*Node, Result.DetailLevel))
			{
				++Result.NodeCount; ++Result.LabelCandidateCount; Result.Fingerprint = HashCombine(Result.Fingerprint, GetTypeHash(Ref));
			}
			break;
		case EMilWorldMapFeatureKind::TransportLink:
			if (const FMilTransportLink* Link = Document.TransportLinks.FindByPredicate([&Ref](const FMilTransportLink& Candidate) { return Candidate.Id == Ref.Id; });
				Link && ShouldDraw(*Link, Result.DetailLevel))
			{
				++Result.LinkCount; Result.Fingerprint = HashCombine(Result.Fingerprint, GetTypeHash(Ref));
			}
			break;
		default: break;
		}
	}
	return Result;
}
