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
	FName ParentId;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	int32 AdministrativeLevel = 1;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilGeoCoordinate> Boundary;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FLinearColor MapColor = FLinearColor(0.2f, 0.35f, 0.45f, 1.f);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapDocument
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	FString DisplayName;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap")
	TArray<FMilWorldMapRegion> Regions;

	bool Validate(TArray<FString>& OutErrors) const;
	const FMilWorldMapRegion* FindRegion(FName Id) const;
	const FMilWorldMapRegion* FindRegionAt(const FMilGeoCoordinate& Coordinate) const;
	static FMilWorldMapDocument MakeMilestoneSample();
};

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
