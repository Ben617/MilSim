#include "MilWorldDescription.h"

const FPrimaryAssetType UMilWorldDescription::PrimaryAssetType(TEXT("MilWorldDescription"));

// ---------------------------------------------------------------- Hoehenfeld

float FMilWorldHeightField::SampleAt(int32 X, int32 Y) const
{
	if (!IsValid())
	{
		return MinHeight;
	}
	const int32 Cx = FMath::Clamp(X, 0, CountX - 1);
	const int32 Cy = FMath::Clamp(Y, 0, CountY - 1);
	return MinHeight + (Samples[Cy * CountX + Cx] / 65535.f) * HeightRange;
}

void FMilWorldHeightField::SetSample(int32 X, int32 Y, float Height)
{
	if (CountX < 1 || CountY < 1 || Samples.Num() != CountX * CountY)
	{
		return;
	}
	const int32 Cx = FMath::Clamp(X, 0, CountX - 1);
	const int32 Cy = FMath::Clamp(Y, 0, CountY - 1);
	const float Normalized = FMath::Clamp((Height - MinHeight) / FMath::Max(1.f, HeightRange), 0.f, 1.f);
	Samples[Cy * CountX + Cx] = static_cast<uint16>(FMath::RoundToInt(Normalized * 65535.f));
}

float FMilWorldHeightField::HeightAtLocal(float LocalX, float LocalY) const
{
	if (!IsValid())
	{
		return MinHeight;
	}
	const float Gx = FMath::Clamp(LocalX / CellSize, 0.f, static_cast<float>(CountX - 1));
	const float Gy = FMath::Clamp(LocalY / CellSize, 0.f, static_cast<float>(CountY - 1));
	const int32 X0 = FMath::FloorToInt(Gx), Y0 = FMath::FloorToInt(Gy);
	const int32 X1 = FMath::Min(X0 + 1, CountX - 1), Y1 = FMath::Min(Y0 + 1, CountY - 1);
	const float Fx = Gx - X0, Fy = Gy - Y0;
	const float H00 = SampleAt(X0, Y0), H10 = SampleAt(X1, Y0), H01 = SampleAt(X0, Y1), H11 = SampleAt(X1, Y1);
	return FMath::Lerp(FMath::Lerp(H00, H10, Fx), FMath::Lerp(H01, H11, Fx), Fy);
}

FVector FMilWorldHeightField::NormalAtLocal(float LocalX, float LocalY) const
{
	const float D = FMath::Max(1.f, CellSize);
	const float Hx = HeightAtLocal(LocalX + D, LocalY) - HeightAtLocal(LocalX - D, LocalY);
	const float Hy = HeightAtLocal(LocalX, LocalY + D) - HeightAtLocal(LocalX, LocalY - D);
	return FVector(-Hx, -Hy, 2.f * D).GetSafeNormal();
}

float FMilWorldHeightField::SlopeDegreesAtLocal(float LocalX, float LocalY) const
{
	const FVector Normal = NormalAtLocal(LocalX, LocalY);
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Normal.Z, 0.f, 1.f)));
}

// ---------------------------------------------------------------- Flaechenkarte

FGameplayTag FMilWorldSurfaceMap::SurfaceAtLocal(float LocalX, float LocalY) const
{
	if (!IsValid())
	{
		return FGameplayTag();
	}
	const int32 X = FMath::Clamp(FMath::FloorToInt(LocalX / CellSize), 0, CountX - 1);
	const int32 Y = FMath::Clamp(FMath::FloorToInt(LocalY / CellSize), 0, CountY - 1);
	const int32 Index = Cells[Y * CountX + X];
	return Legend.IsValidIndex(Index) ? Legend[Index] : Legend[0];
}

void FMilWorldSurfaceMap::SetCell(int32 X, int32 Y, int32 LegendIndex)
{
	if (X < 0 || Y < 0 || X >= CountX || Y >= CountY || Cells.Num() != CountX * CountY || !Legend.IsValidIndex(LegendIndex))
	{
		return;
	}
	Cells[Y * CountX + X] = static_cast<uint8>(LegendIndex);
}

// ---------------------------------------------------------------- Weltbeschreibung

bool UMilWorldDescription::Contains(const FVector& World) const
{
	const FVector2D Size = HeightField.SizeCm();
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return Local.X >= 0.f && Local.Y >= 0.f && Local.X <= Size.X && Local.Y <= Size.Y;
}

float UMilWorldDescription::HeightAt(const FVector& World) const
{
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return HeightField.HeightAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y));
}

bool UMilWorldDescription::IsTerrainClear(const FVector& From, const FVector& To) const
{
	if (!HeightField.IsValid())
	{
		return true;
	}
	// Schrittweite: das Hoehenraster, hoechstens 256 Proben
	const float Distance = static_cast<float>(FVector::Dist2D(From, To));
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Distance / HeightField.CellSize), 1, 256);
	for (int32 k = 1; k < Steps; ++k)
	{
		const float Alpha = static_cast<float>(k) / Steps;
		const FVector Point = FMath::Lerp(From, To, Alpha);
		if (HeightAt(Point) > Point.Z)
		{
			return false;
		}
	}
	return true;
}

float UMilWorldDescription::SlopeDegreesAt(const FVector& World) const
{
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return HeightField.SlopeDegreesAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y));
}

FGameplayTag UMilWorldDescription::SurfaceAt(const FVector& World) const
{
	const FVector2D Local = FVector2D(World.X, World.Y) - OriginCm();
	return SurfaceMap.SurfaceAtLocal(static_cast<float>(Local.X), static_cast<float>(Local.Y));
}

bool UMilWorldDescription::Validate(TArray<FString>& OutProblems) const
{
	const int32 Before = OutProblems.Num();
	if (!HeightField.IsValid())
	{
		OutProblems.Add(TEXT("Hoehenfeld fehlt oder ist unvollstaendig"));
		return false;
	}
	const FVector2D Size = HeightField.SizeCm();
	if (SurfaceMap.Legend.IsEmpty() || !SurfaceMap.IsValid())
	{
		OutProblems.Add(TEXT("Flaechenkarte fehlt oder ist unvollstaendig"));
	}
	else if (SurfaceMap.SizeCm().X + SurfaceMap.CellSize < Size.X || SurfaceMap.SizeCm().Y + SurfaceMap.CellSize < Size.Y)
	{
		OutProblems.Add(TEXT("Flaechenkarte deckt die Karte nicht ab"));
	}
	auto Inside = [this](const FVector2D& Point)
	{
		return Contains(FVector(Point.X, Point.Y, 0.f));
	};
	for (int32 r = 0; r < Roads.Num(); ++r)
	{
		if (Roads[r].Points.Num() < 2)
		{
			OutProblems.Add(FString::Printf(TEXT("Strasse %d hat weniger als zwei Punkte"), r));
		}
		for (const FVector2D& Point : Roads[r].Points)
		{
			if (!Inside(Point))
			{
				OutProblems.Add(FString::Printf(TEXT("Strasse %d liegt ausserhalb der Karte"), r));
				break;
			}
		}
	}
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		if (Structures[s].Definition.IsNull())
		{
			OutProblems.Add(FString::Printf(TEXT("Bauwerk %d ohne Definition"), s));
		}
		if (!Inside(Structures[s].Location))
		{
			OutProblems.Add(FString::Printf(TEXT("Bauwerk %d liegt ausserhalb der Karte"), s));
		}
	}
	TSet<int32> Sides;
	for (const FMilWorldZone& Zone : Zones)
	{
		if (!Inside(Zone.Center))
		{
			OutProblems.Add(TEXT("Raum liegt ausserhalb der Karte"));
		}
		if (Zone.IsDeployment() && Sides.Contains(Zone.Side))
		{
			OutProblems.Add(FString::Printf(TEXT("Seite %d hat mehr als einen Aufstellungsraum"), Zone.Side));
		}
		Sides.Add(Zone.Side);
	}
	if (!Sides.Contains(0) || !Sides.Contains(1))
	{
		OutProblems.Add(TEXT("Aufstellungsraum einer Seite fehlt"));
	}
	return OutProblems.Num() == Before;
}

void UMilWorldDescription::InitGrid(float SizeMetersX, float SizeMetersY, float CellSizeMeters, float SurfaceCellSizeMeters, FGameplayTag BaseSurface)
{
	HeightField.CellSize = FMath::Max(100.f, CellSizeMeters * 100.f);
	HeightField.CountX = FMath::Max(2, FMath::RoundToInt(SizeMetersX * 100.f / HeightField.CellSize) + 1);
	HeightField.CountY = FMath::Max(2, FMath::RoundToInt(SizeMetersY * 100.f / HeightField.CellSize) + 1);
	HeightField.Samples.Init(0, HeightField.CountX * HeightField.CountY);
	SurfaceMap.CellSize = FMath::Max(100.f, SurfaceCellSizeMeters * 100.f);
	SurfaceMap.CountX = FMath::Max(1, FMath::CeilToInt(SizeMetersX * 100.f / SurfaceMap.CellSize));
	SurfaceMap.CountY = FMath::Max(1, FMath::CeilToInt(SizeMetersY * 100.f / SurfaceMap.CellSize));
	SurfaceMap.Legend.Reset();
	SurfaceMap.Legend.Add(BaseSurface);
	SurfaceMap.Cells.Init(0, SurfaceMap.CountX * SurfaceMap.CountY);
}

void UMilWorldDescription::FillPlaceholderRelief(int32 Seed, float AmplitudeMeters, float WavelengthMeters)
{
	if (!HeightField.IsValid())
	{
		return;
	}
	// PLATZHALTER: Summe aus drei Sinuswellen mit Phasen aus dem Startwert - reproduzierbar, ohne Erosion und ohne
	// Fluesse. Der richtige Generator folgt in W-M5.
	FRandomStream Random(Seed);
	const float Amplitude = AmplitudeMeters * 100.f;
	const float Wavelength = FMath::Max(1000.f, WavelengthMeters * 100.f);
	const float PhaseA = Random.FRandRange(0.f, 6.283f), PhaseB = Random.FRandRange(0.f, 6.283f), PhaseC = Random.FRandRange(0.f, 6.283f);
	HeightField.MinHeight = 0.f;
	HeightField.HeightRange = FMath::Max(1.f, Amplitude * 2.f);
	for (int32 Y = 0; Y < HeightField.CountY; ++Y)
	{
		for (int32 X = 0; X < HeightField.CountX; ++X)
		{
			const float Lx = X * HeightField.CellSize, Ly = Y * HeightField.CellSize;
			const float H = 0.5f * Amplitude * FMath::Sin(2.f * PI * Lx / Wavelength + PhaseA)
				+ 0.35f * Amplitude * FMath::Sin(2.f * PI * Ly / (Wavelength * 1.3f) + PhaseB)
				+ 0.15f * Amplitude * FMath::Sin(2.f * PI * (Lx + Ly) / (Wavelength * 0.6f) + PhaseC);
			HeightField.SetSample(X, Y, Amplitude + H);
		}
	}
}

void UMilWorldDescription::AddHill(FVector2D WorldCenter, float Radius, float Height)
{
	if (!HeightField.IsValid() || Radius <= 0.f)
	{
		return;
	}
	HeightField.HeightRange = FMath::Max(HeightField.HeightRange, Height * 1.5f);
	const FVector2D Local = WorldCenter - OriginCm();
	const int32 Range = FMath::CeilToInt(Radius / HeightField.CellSize);
	const int32 Cx = FMath::RoundToInt(Local.X / HeightField.CellSize);
	const int32 Cy = FMath::RoundToInt(Local.Y / HeightField.CellSize);
	for (int32 Y = Cy - Range; Y <= Cy + Range; ++Y)
	{
		for (int32 X = Cx - Range; X <= Cx + Range; ++X)
		{
			if (X < 0 || Y < 0 || X >= HeightField.CountX || Y >= HeightField.CountY)
			{
				continue;
			}
			const float Distance = FVector2D(X * HeightField.CellSize - Local.X, Y * HeightField.CellSize - Local.Y).Size();
			if (Distance > Radius)
			{
				continue;
			}
			// Glocke: in der Mitte volle Hoehe, am Rand null
			const float Rise = Height * 0.5f * (1.f + FMath::Cos(PI * Distance / Radius));
			HeightField.SetSample(X, Y, HeightField.SampleAt(X, Y) + Rise);
		}
	}
}

void UMilWorldDescription::PaintSurfaceRect(FGameplayTag Surface, FVector2D WorldCenter, FVector2D Extent)
{
	if (!SurfaceMap.IsValid() || !Surface.IsValid())
	{
		return;
	}
	int32 Index = SurfaceMap.Legend.IndexOfByKey(Surface);
	if (Index == INDEX_NONE)
	{
		Index = SurfaceMap.Legend.Add(Surface);
	}
	const FVector2D Local = WorldCenter - OriginCm();
	const int32 X0 = FMath::FloorToInt((Local.X - Extent.X) / SurfaceMap.CellSize);
	const int32 X1 = FMath::FloorToInt((Local.X + Extent.X) / SurfaceMap.CellSize);
	const int32 Y0 = FMath::FloorToInt((Local.Y - Extent.Y) / SurfaceMap.CellSize);
	const int32 Y1 = FMath::FloorToInt((Local.Y + Extent.Y) / SurfaceMap.CellSize);
	for (int32 Y = Y0; Y <= Y1; ++Y)
	{
		for (int32 X = X0; X <= X1; ++X)
		{
			SurfaceMap.SetCell(X, Y, Index);
		}
	}
}

FPrimaryAssetId UMilWorldDescription::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::World
{
	float TravelCost(float SlopeDegrees, bool bRoad, bool bWater, bool bForest, bool bMud, float MaxSlopeDegrees)
	{
		if (bWater)
		{
			return 0.f;		// ohne Bruecke unpassierbar (Bruecken kennt die Feinplanung ueber das Navmesh)
		}
		const float Slope = FMath::Abs(SlopeDegrees);
		if (Slope > MaxSlopeDegrees)
		{
			return 0.f;
		}
		if (bRoad)
		{
			return RoadCost;	// Strassen sind billig, auch am Hang
		}
		float Cost = 1.f + 2.f * Slope / FMath::Max(1.f, MaxSlopeDegrees);
		if (bForest)
		{
			Cost *= 2.f;
		}
		if (bMud)
		{
			Cost *= 1.8f;
		}
		return Cost;
	}

	float SlopeSpeedFactor(float SlopeDegrees, float MaxSlopeDegrees, bool bTracked)
	{
		const float Slope = FMath::Abs(SlopeDegrees);
		const float Max = FMath::Max(FlatSlopeDegrees + 1.f, MaxSlopeDegrees);
		if (Slope <= FlatSlopeDegrees)
		{
			return 1.f;
		}
		if (Slope > Max)
		{
			return 0.f;	// zu steil
		}
		const float Steep = bTracked ? SteepSpeedFactorTracked : SteepSpeedFactorWheeled;
		return FMath::Lerp(1.f, Steep, (Slope - FlatSlopeDegrees) / (Max - FlatSlopeDegrees));
	}
}
