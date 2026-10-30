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
struct MILSIMWORLDMAP_API FMilWorldMapState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ShortName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FLinearColor MapColor = FLinearColor::Gray;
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
	Tunnel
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
enum class EMilControlSide : uint8
{
	SideA,
	SideB,
	Contested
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

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FLinearColor MapColor = FLinearColor(0.2f, 0.35f, 0.45f, 1.f);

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
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapDocument
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FString DisplayName;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilWorldMapState> States;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilWorldMapRegion> Regions;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilInfrastructureNode> InfrastructureNodes;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilTransportLink> TransportLinks;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilFrontLine> FrontLines;

	bool Validate(TArray<FString>& OutErrors) const;
	const FMilWorldMapState* FindState(FName Id) const;
	const FMilWorldMapRegion* FindRegion(FName Id) const;
	const FMilWorldMapRegion* FindRegionAt(const FMilGeoCoordinate& Coordinate) const;
	const FMilInfrastructureNode* FindNode(FName Id) const;
	const FMilFrontLine* FindFrontLine(FName Id) const;
	bool MoveFrontPoint(FName FrontId, int32 PointIndex, const FMilGeoCoordinate& NewPosition);
	EMilControlSide EvaluateControl(const FMilFrontLine& Front, const FMilGeoCoordinate& Position) const;
	bool FindRoute(FName FromNodeId, FName ToNodeId, EMilTransportMode Mode,
		TArray<FName>& OutNodeIds, double& OutLengthKm) const;

	static bool FromJsonString(const FString& Json, FMilWorldMapDocument& OutDocument, FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, FMilWorldMapDocument& OutDocument, FString* OutError = nullptr);
	static FMilWorldMapDocument MakeMilestoneSample();
};

MILSIMWORLDMAP_API FString LexToString(EMilInfrastructureType Type);
MILSIMWORLDMAP_API FString LexToString(EMilTransportMode Mode);

namespace MilSim::WorldMap
{
	MILSIMWORLDMAP_API bool PointInRegion(const FMilGeoCoordinate& Point, const FMilWorldMapRegion& Region);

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
