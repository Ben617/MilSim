#pragma once

#include "CoreMinimal.h"
#include "MilWorldMapData.generated.h"

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilGeoCoordinate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	double Latitude = 0.0;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	double Longitude = 0.0;

	FMilGeoCoordinate() = default;
	FMilGeoCoordinate(double InLatitude, double InLongitude) : Latitude(InLatitude), Longitude(InLongitude) {}

	bool IsValid() const
	{
		return FMath::IsFinite(Latitude) && FMath::IsFinite(Longitude)
			&& Latitude >= -90.0 && Latitude <= 90.0 && Longitude >= -180.0 && Longitude <= 180.0;
	}
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilGeoRing
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoCoordinate> Points;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilGeoPolygon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilGeoRing Outer;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoRing> Holes;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapSource
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Title;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString License;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString SourceUrl;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DataDate;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Sha256;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapIdAlias
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName LegacyId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CurrentId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ShortName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FLinearColor MapColor = FLinearColor::Gray;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString SourceFeatureId;
};

UENUM(BlueprintType)
enum class EMilInfrastructureType : uint8
{
	City,
	RoadJunction,
	RailJunction,
	Port,
	Airfield,
	Depot,
	Bridge,
	Tunnel,
	MountainPass,
	RailwayStation,
	BorderCrossing,
	TransferHub
};

UENUM(BlueprintType)
enum class EMilTransportMode : uint8
{
	Road,
	Rail,
	Water,
	Air
};

UENUM(BlueprintType)
enum class EMilInfrastructureCondition : uint8
{
	Intact,
	Restricted,
	Blocked,
	Destroyed,
	Repairing
};

UENUM(BlueprintType)
enum class EMilControlSide : uint8
{
	SideA,
	SideB,
	Contested
};

UENUM(BlueprintType)
enum class EMilBoundaryStatus : uint8
{
	Recognized,
	Disputed,
	Ceasefire,
	Scenario
};

UENUM(BlueprintType)
enum class EMilBoundaryLayer : uint8
{
	RecognizedBoundary,
	TerritorialClaim,
	ControlArea,
	FrontLine
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilRecognizedBoundary
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName LeftStateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RightStateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoCoordinate> Points;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilBoundaryStatus Status = EMilBoundaryStatus::Recognized;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString SourceFeatureId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilTerritorialClaim
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ClaimantStateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SubjectRegionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoPolygon> Polygons;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bFictionalScenario = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilControlArea
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ControllerStateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoPolygon> Polygons;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bFictionalScenario = false;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilBoundaryRevision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ObjectId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilBoundaryLayer Layer = EMilBoundaryLayer::ControlArea;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EffectiveAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

// Dynamische militaerische Kontrollgrenze. Sie ist keine Verwaltungsgrenze und darf Regionen durchschneiden.
USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFrontLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideAStateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideBStateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoCoordinate> Points;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double ContestedWidthKm = 10.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 0;
};

// Administrative Flaeche, keine Spielkachel. Spaetere Kontrollgrenzen sind davon unabhaengig.
USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapRegion
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FName Id;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FString DisplayName;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FName StateId;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FName ParentRegionId;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	int32 AdministrativeLevel = 1;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilGeoCoordinate> Boundary;

	// WK2-Datenmodell. Boundary bleibt nur fuer die Migration alter WK-M1-bis-M9-Pakete erhalten.
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilGeoPolygon> Polygons;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString SourceFeatureId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 QualityLevel = 1;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FLinearColor MapColor = FLinearColor(0.2f, 0.35f, 0.45f, 1.f);

	FMilGeoCoordinate LabelPosition() const;
	int32 PolygonCount() const { return Polygons.IsEmpty() ? (Boundary.IsEmpty() ? 0 : 1) : Polygons.Num(); }
	const TArray<FMilGeoCoordinate>* OuterRing(int32 PolygonIndex) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapSeaArea
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoPolygon> Polygons;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString SourceFeatureId;

	FMilGeoCoordinate LabelPosition() const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilInfrastructureNode
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilInfrastructureType Type = EMilInfrastructureType::City;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RegionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilGeoCoordinate Position;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString SourceFeatureId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DataDate;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Importance = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 QualityLevel = 1;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilTransportLink
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FromNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ToNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilTransportMode Mode = EMilTransportMode::Road;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double LengthKm = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Capacity = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bBlocked = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bBidirectional = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SpeedKph = 50.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 CapacityClass = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 GaugeMm = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName BottleneckNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString SourceFeatureId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilInfrastructureStatus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ObjectId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bTransportLink = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilInfrastructureCondition Condition = EMilInfrastructureCondition::Intact;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ControllerStateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double RemainingCapacityFactor = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double RestorationHours = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilRouteRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FromNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ToNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilTransportMode> AllowedModes;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MinimumCapacity = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RequiredGaugeMm = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bAllowModeChanges = true;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilRouteResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> NodeIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> LinkIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilTransportMode> Modes;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double LengthKm = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double TravelHours = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double BottleneckCapacity = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString FailureReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapDocument
{
	GENERATED_BODY()

	static constexpr int32 LatestFormatVersion = 2;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 FormatVersion = LatestFormatVersion;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString PackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ReferenceDate;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilWorldMapIdAlias> IdAliases;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FString DisplayName;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilWorldMapState> States;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilWorldMapRegion> Regions;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilWorldMapSeaArea> SeaAreas;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilInfrastructureNode> InfrastructureNodes;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilTransportLink> TransportLinks;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilFrontLine> FrontLines;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilRecognizedBoundary> RecognizedBoundaries;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilTerritorialClaim> TerritorialClaims;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilControlArea> ControlAreas;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilBoundaryRevision> BoundaryRevisions;

	bool Validate(TArray<FString>& OutErrors) const;
	const FMilWorldMapState* FindState(FName Id) const;
	const FMilWorldMapSource* FindSource(FName Id) const;
	const FMilWorldMapRegion* FindRegion(FName Id) const;
	const FMilWorldMapSeaArea* FindSeaArea(FName Id) const;
	FName ResolveAlias(FName Id) const;
	const FMilWorldMapRegion* FindRegionAt(const FMilGeoCoordinate& Coordinate) const;
	const FMilWorldMapSeaArea* FindSeaAreaAt(const FMilGeoCoordinate& Coordinate) const;
	const FMilInfrastructureNode* FindNode(FName Id) const;
	const FMilFrontLine* FindFrontLine(FName Id) const;
	const FMilTerritorialClaim* FindClaim(FName Id) const;
	const FMilControlArea* FindControlArea(FName Id) const;
	bool MoveFrontPoint(FName FrontId, int32 PointIndex, const FMilGeoCoordinate& NewPosition);
	EMilControlSide EvaluateControl(const FMilFrontLine& Front, const FMilGeoCoordinate& Position) const;
	bool FindRoute(FName FromNodeId, FName ToNodeId, EMilTransportMode Mode,
		TArray<FName>& OutNodeIds, double& OutLengthKm) const;
	bool FindRoute(const FMilRouteRequest& Request, const TArray<FMilInfrastructureStatus>& DynamicStates,
		FMilRouteResult& OutResult) const;
	bool MigrateToLatest(FString* OutError = nullptr);

	static bool FromJsonString(const FString& Json, FMilWorldMapDocument& OutDocument, FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, FMilWorldMapDocument& OutDocument, FString* OutError = nullptr);
	static FMilWorldMapDocument MakeMilestoneSample();
};

MILSIMWORLDMAP_API FString LexToString(EMilInfrastructureType Type);
MILSIMWORLDMAP_API FString LexToString(EMilTransportMode Mode);
MILSIMWORLDMAP_API FString LexToString(EMilInfrastructureCondition Condition);

namespace MilSim::WorldMap
{
	MILSIMWORLDMAP_API bool PointInRegion(const FMilGeoCoordinate& Point, const FMilWorldMapRegion& Region);
	MILSIMWORLDMAP_API bool PointInRing(const FMilGeoCoordinate& Point, const TArray<FMilGeoCoordinate>& Ring);

	// Equirektangulaere Projektion fuer den ersten vertikalen Schnitt. Gespeichert werden weiter Geokoordinaten.
	struct MILSIMWORLDMAP_API FViewTransform
	{
		FVector2D CenterDegrees = FVector2D(11.0, 51.0); // X = Laenge, Y = Breite
		double Zoom = 1.0;
		double BasePixelsPerDegree = 72.0;

		FVector2D GeoToScreen(const FMilGeoCoordinate& Coordinate, const FVector2D& ViewSize) const;
		FMilGeoCoordinate ScreenToGeo(const FVector2D& Screen, const FVector2D& ViewSize) const;
		TArray<FVector2D> ProjectClosedBoundary(const TArray<FMilGeoCoordinate>& Boundary, const FVector2D& ViewSize) const;
		void PanPixels(const FVector2D& PixelDelta);
		void ZoomBy(double Factor);
	};
}
