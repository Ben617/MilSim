#include "MilWorldMapData.h"

namespace
{
	FMilWorldMapRegion MakeRegion(const TCHAR* Id, const TCHAR* Name, const TCHAR* Parent, FLinearColor Color,
		std::initializer_list<FMilGeoCoordinate> Boundary)
	{
		FMilWorldMapRegion Result;
		Result.Id = Id;
		Result.DisplayName = Name;
		Result.ParentId = Parent;
		Result.MapColor = Color;
		Result.Boundary.Append(Boundary.begin(), static_cast<int32>(Boundary.size()));
		return Result;
	}
}

bool FMilWorldMapDocument::Validate(TArray<FString>& OutErrors) const
{
	OutErrors.Reset();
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
	return OutErrors.IsEmpty();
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

FMilWorldMapDocument FMilWorldMapDocument::MakeMilestoneSample()
{
	FMilWorldMapDocument Result;
	Result.DisplayName = TEXT("WK-Testregion");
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
	return Result;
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
