#pragma once

#include "CoreMinimal.h"
#include "MilWorldMapData.h"
#include "MilWorldMapTools.generated.h"

UENUM(BlueprintType)
enum class EMilWorldMapFeatureKind : uint8
{
	Region,
	SeaArea,
	InfrastructureNode,
	TransportLink,
	RecognizedBoundary,
	TerritorialClaim,
	ControlArea,
	FrontLine
};

UENUM(BlueprintType)
enum class EMilWorldMapDetailLevel : uint8
{
	World,
	Regional,
	Near
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilGeoBounds
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MinLatitude = TNumericLimits<double>::Max();
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MinLongitude = TNumericLimits<double>::Max();
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MaxLatitude = TNumericLimits<double>::Lowest();
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MaxLongitude = TNumericLimits<double>::Lowest();

	bool IsValid() const;
	void Include(const FMilGeoCoordinate& Coordinate);
	bool Contains(const FMilGeoCoordinate& Coordinate) const;
	bool Intersects(const FMilGeoBounds& Other) const;
	static FMilGeoBounds Around(const FMilGeoCoordinate& Coordinate, double HalfExtentDegrees = 0.0001);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilSpatialFeatureRef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilWorldMapFeatureKind Kind = EMilWorldMapFeatureKind::Region;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;

	bool operator==(const FMilSpatialFeatureRef& Other) const { return Kind == Other.Kind && Id == Other.Id; }
};

FORCEINLINE uint32 GetTypeHash(const FMilSpatialFeatureRef& Ref)
{
	return HashCombine(GetTypeHash(static_cast<uint8>(Ref.Kind)), GetTypeHash(Ref.Id));
}

class MILSIMWORLDMAP_API FMilWorldMapSpatialIndex
{
public:
	explicit FMilWorldMapSpatialIndex(double InCellSizeDegrees = 2.0);
	void Build(const FMilWorldMapDocument& Document);
	TArray<FMilSpatialFeatureRef> Query(const FMilGeoBounds& Bounds,
		TOptional<EMilWorldMapFeatureKind> Kind = TOptional<EMilWorldMapFeatureKind>()) const;
	const FMilWorldMapRegion* FindRegionAt(const FMilWorldMapDocument& Document,
		const FMilGeoCoordinate& Coordinate) const;
	int32 GetCellCount() const { return Cells.Num(); }
	double GetCellSizeDegrees() const { return CellSizeDegrees; }

private:
	double CellSizeDegrees;
	TMap<int64, TArray<FMilSpatialFeatureRef>> Cells;
	TMap<FMilSpatialFeatureRef, FMilGeoBounds> FeatureBounds;

	int64 CellKey(int32 LatitudeCell, int32 LongitudeCell) const;
	void Add(EMilWorldMapFeatureKind Kind, FName Id, const FMilGeoBounds& Bounds);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapSearchResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilWorldMapFeatureKind Kind = EMilWorldMapFeatureKind::Region;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

UENUM(BlueprintType)
enum class EMilWorldMapChangeType : uint8
{
	Added,
	Removed,
	GeometryChanged,
	MetadataChanged,
	IdMigrated
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapPackageChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilWorldMapFeatureKind Kind = EMilWorldMapFeatureKind::Region;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName NewId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilWorldMapChangeType ChangeType = EMilWorldMapChangeType::MetadataChanged;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapPackageDiff
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Added = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Removed = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 GeometryChanged = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 MetadataChanged = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 IdMigrated = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapPackageChange> Changes;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapImportReport
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Tool;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString SourceCommit;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TMap<FString, FString> SourceFiles;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TMap<FString, int32> Counts;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> Warnings;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> Errors;

	bool ValidateAgainst(const FMilWorldMapDocument& Document, TArray<FString>& OutErrors) const;
	static bool LoadJsonFile(const FString& Filename, FMilWorldMapImportReport& OutReport, FString* OutError = nullptr);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapViewMetrics
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilWorldMapDetailLevel DetailLevel = EMilWorldMapDetailLevel::World;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RegionCount = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 NodeCount = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 LinkCount = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 LabelCandidateCount = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") uint32 Fingerprint = 0;
};

namespace MilSim::WorldMap::Tools
{
	MILSIMWORLDMAP_API TArray<FMilWorldMapSearchResult> Search(const FMilWorldMapDocument& Document,
		const FString& Query, int32 MaximumResults = 20);
	MILSIMWORLDMAP_API FMilWorldMapPackageDiff ComparePackages(const FMilWorldMapDocument& Before,
		const FMilWorldMapDocument& After);
	MILSIMWORLDMAP_API EMilWorldMapDetailLevel DetailLevelForZoom(double Zoom);
	MILSIMWORLDMAP_API bool ShouldDraw(const FMilWorldMapRegion& Region, EMilWorldMapDetailLevel Level);
	MILSIMWORLDMAP_API bool ShouldDraw(const FMilInfrastructureNode& Node, EMilWorldMapDetailLevel Level);
	MILSIMWORLDMAP_API bool ShouldDraw(const FMilTransportLink& Link, EMilWorldMapDetailLevel Level);
	MILSIMWORLDMAP_API int32 LabelPriority(const FMilWorldMapRegion& Region);
	MILSIMWORLDMAP_API int32 LabelPriority(const FMilInfrastructureNode& Node);
	MILSIMWORLDMAP_API FMilWorldMapViewMetrics MeasureView(const FMilWorldMapDocument& Document,
		const FMilWorldMapSpatialIndex& Index, const FMilGeoBounds& Bounds, double Zoom);
}
