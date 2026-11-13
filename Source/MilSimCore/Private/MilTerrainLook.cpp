#include "MilTerrainLook.h"
#include "MilWorldDescription.h"

namespace MilSim::TerrainLook
{
	namespace
	{
		uint32 Hash(int32 X, int32 Y, uint32 Seed)
		{
			uint32 H = Seed * 0x9E3779B1u ^ static_cast<uint32>(X) * 0x85EBCA77u ^ static_cast<uint32>(Y) * 0xC2B2AE3Du;
			H ^= H >> 15;
			H *= 0x2C1B3C6Du;
			H ^= H >> 12;
			H *= 0x297A2D39u;
			H ^= H >> 15;
			return H;
		}

		float Hash01(int32 X, int32 Y, uint32 Seed)
		{
			return (Hash(X, Y, Seed) & 0xFFFFFF) / 16777216.f;
		}

		FLinearColor Lin(const FColor& C)
		{
			return FLinearColor(C.R, C.G, C.B, C.A);
		}

		FColor ToColor(const FLinearColor& C, float Alpha)
		{
			return FColor(static_cast<uint8>(FMath::Clamp(C.R, 0.f, 255.f)), static_cast<uint8>(FMath::Clamp(C.G, 0.f, 255.f)),
				static_cast<uint8>(FMath::Clamp(C.B, 0.f, 255.f)), static_cast<uint8>(FMath::Clamp(Alpha, 0.f, 255.f)));
		}

		const FGameplayTag& Tag(const TCHAR* Name)
		{
			// Nur fuer die festen Untergruende unten; die Tags sind im Projekt registriert
			static TMap<FString, FGameplayTag> Cache;
			FGameplayTag& Found = Cache.FindOrAdd(Name);
			if (!Found.IsValid())
			{
				Found = FGameplayTag::RequestGameplayTag(Name, false);
			}
			return Found;
		}
	}

	float Noise(const FVector2D& World, float Scale, uint32 Seed)
	{
		const double X = World.X / FMath::Max(Scale, 1.f), Y = World.Y / FMath::Max(Scale, 1.f);
		const int32 X0 = FMath::FloorToInt(X), Y0 = FMath::FloorToInt(Y);
		const float Fx = static_cast<float>(X - X0), Fy = static_cast<float>(Y - Y0);
		const float Sx = Fx * Fx * (3.f - 2.f * Fx), Sy = Fy * Fy * (3.f - 2.f * Fy);
		const float A = Hash01(X0, Y0, Seed), B = Hash01(X0 + 1, Y0, Seed);
		const float C = Hash01(X0, Y0 + 1, Seed), D = Hash01(X0 + 1, Y0 + 1, Seed);
		return FMath::Lerp(FMath::Lerp(A, B, Sx), FMath::Lerp(C, D, Sx), Sy);
	}

	FFieldParcel FieldParcelAt(const FVector2D& World)
	{
		// Gedrehtes Raster, damit die Schlaege nicht am Kachelraster ausgerichtet sind
		constexpr float Angle = 17.f;
		const float C = FMath::Cos(FMath::DegreesToRadians(Angle)), S = FMath::Sin(FMath::DegreesToRadians(Angle));
		const FVector2D R(World.X * C + World.Y * S, -World.X * S + World.Y * C);
		constexpr float SizeX = 15000.f, SizeY = 9000.f;
		// Jede zweite Reihe versetzt (Schlaege nicht im Schachbrett)
		const int32 Row = FMath::FloorToInt(R.Y / SizeY);
		const double ShiftX = (Row & 1) ? SizeX * 0.45 : 0.0;
		const int32 Col = FMath::FloorToInt((R.X + ShiftX) / SizeX);
		const float Lx = static_cast<float>(R.X + ShiftX - Col * SizeX), Ly = static_cast<float>(R.Y - Row * SizeY);
		FFieldParcel Parcel;
		const float Pick = Hash01(Col, Row, 7u);
		Parcel.Crop = Pick < 0.28f ? 0 : Pick < 0.55f ? 1 : Pick < 0.78f ? 2 : Pick < 0.88f ? 3 : 4;
		Parcel.bRowsAcross = Hash01(Col, Row, 11u) < 0.5f;
		Parcel.RandCm = FMath::Min(FMath::Min(Lx, SizeX - Lx), FMath::Min(Ly, SizeY - Ly));
		Parcel.Along = Parcel.bRowsAcross ? Lx : Ly;
		return Parcel;
	}

	FColor ColorAt(const FGameplayTag& Surface, const FVector2D& World, float WaterDistanceCm, float ForestDistanceCm)
	{
		const float Big = Noise(World, 18000.f, 3u);			// grosse Flaechen (satt/trocken)
		const float Mid = Noise(World, 2500.f, 5u);			// Flecken
		const float Small = Noise(World, 700.f, 9u);			// Unruhe
		FLinearColor Color;
		float Wet = 0.f;
		const bool bWater = Surface == Tag(TEXT("MilSim.Surface.Water"));
		if (bWater)
		{
			// Flussbett unter Wasser: dunkler Schlamm (sichtbar nur am flachen Rand)
			return ToColor(FLinearColor(62.f, 56.f, 42.f) * (0.9f + 0.2f * Small), 255.f);
		}
		if (Surface == Tag(TEXT("MilSim.Surface.Forest")))
		{
			// Waldboden: Nadelstreu und Moos
			Color = FMath::Lerp(FLinearColor(44.f, 62.f, 34.f), FLinearColor(70.f, 62.f, 40.f), Mid * 0.7f);
		}
		else if (Surface == Tag(TEXT("MilSim.Surface.Field")))
		{
			const FFieldParcel Parcel = FieldParcelAt(World);
			static const FLinearColor Crops[5] = {
				FLinearColor(92.f, 72.f, 52.f),		// gepfluegt
				FLinearColor(168.f, 146.f, 86.f),	// Getreide
				FLinearColor(92.f, 118.f, 54.f),	// gruene Saat
				FLinearColor(186.f, 172.f, 62.f),	// Raps
				FLinearColor(150.f, 136.f, 102.f),	// Stoppel
			};
			Color = Crops[Parcel.Crop];
			// Fahrspuren alle 18 m, Reihen als leichter Wechsel alle 6 m (die Feinstruktur kommt aus dem Material)
			const float Row = FMath::Frac(Parcel.Along / 600.f);
			Color *= 0.95f + 0.1f * FMath::Abs(Row - 0.5f);
			if (FMath::Abs(FMath::Fmod(Parcel.Along, 1800.f) - 900.f) < 120.f && Parcel.Crop != 0)
			{
				Color *= 0.86f;
			}
			Color *= 0.92f + 0.16f * Mid;
			// Grasstreifen am Schlagrand
			if (Parcel.RandCm < 300.f)
			{
				Color = FMath::Lerp(FLinearColor(96.f, 114.f, 58.f), Color, Parcel.RandCm / 300.f);
			}
		}
		else if (Surface == Tag(TEXT("MilSim.Surface.Road")))
		{
			Color = FLinearColor(136.f, 130.f, 120.f) * (0.94f + 0.12f * Small);
		}
		else if (Surface == Tag(TEXT("MilSim.Surface.Beach")))
		{
			Color = FLinearColor(214.f, 198.f, 140.f) * (0.92f + 0.12f * Mid);
		}
		else if (Surface == Tag(TEXT("MilSim.Surface.Snow")))
		{
			Color = FLinearColor(226.f, 230.f, 236.f) * (0.96f + 0.06f * Small);
		}
		else if (Surface == Tag(TEXT("MilSim.Surface.Mud")))
		{
			Color = FMath::Lerp(FLinearColor(88.f, 78.f, 54.f), FLinearColor(70.f, 82.f, 48.f), Mid);
			Wet = 120.f;
		}
		else
		{
			// Wiese: satt bis trocken in grossen Flaechen, dazu Flecken (Klee, Bulten) und Unruhe
			const FLinearColor Lush(78.f, 108.f, 46.f), Dry(120.f, 124.f, 68.f), Dark(60.f, 86.f, 40.f);
			Color = FMath::Lerp(Lush, Dry, FMath::SmoothStep(0.5f, 0.92f, Big));
			Color = FMath::Lerp(Color, Dark, FMath::SmoothStep(0.55f, 0.85f, Mid) * 0.6f);
			Color *= 0.93f + 0.14f * Small;
			// Waldrand: schattiger, satter
			if (ForestDistanceCm < 1200.f)
			{
				Color = FMath::Lerp(Dark * 0.9f, Color, FMath::Clamp(ForestDistanceCm / 1200.f, 0.f, 1.f));
			}
		}
		// Uferband: am Wasser Kies und Schlamm, dann feuchter dunkler Boden, der in den Untergrund uebergeht
		const bool bDryShore = Surface == Tag(TEXT("MilSim.Surface.Beach")) || Surface == Tag(TEXT("MilSim.Surface.Road"));
		if (!bDryShore && WaterDistanceCm < ShoreBandCm)
		{
			const float T = FMath::Clamp(WaterDistanceCm / ShoreBandCm, 0.f, 1.f);
			const FLinearColor Gravel = FMath::Lerp(FLinearColor(150.f, 138.f, 110.f), FLinearColor(122.f, 110.f, 84.f), Mid);
			const FLinearColor Damp = Color * 0.86f + FLinearColor(6.f, 4.f, 0.f);
			Color = T < 0.3f ? FMath::Lerp(Gravel, Damp, T / 0.3f) : FMath::Lerp(Damp, Color, FMath::SmoothStep(0.3f, 1.f, T));
			Wet = FMath::Max(Wet, 255.f * (1.f - FMath::SmoothStep(0.f, 0.8f, T)));
		}
		return ToColor(Color, Wet);
	}

	FColor ColorAt(const UMilWorldDescription& World, const FVector2D& At)
	{
		const FGameplayTag Surface = World.SurfaceAt(FVector(At.X, At.Y, 0.f));
		const FGameplayTag& Water = Tag(TEXT("MilSim.Surface.Water"));
		const FGameplayTag& Forest = Tag(TEXT("MilSim.Surface.Forest"));
		float WaterDistance = TNumericLimits<float>::Max();
		float ForestDistance = TNumericLimits<float>::Max();
		const bool bSeaHere = World.HasSea() && World.HeightAt(FVector(At.X, At.Y, 0.f)) < World.SeaLevel;
		if (Surface != Water && !bSeaHere)
		{
			for (int32 Ring = 1; Ring <= 3; ++Ring)
			{
				const float Radius = Ring * 400.f;
				for (int32 Direction = 0; Direction < 8; ++Direction)
				{
					const float Angle = FMath::DegreesToRadians(Direction * 45.f + Ring * 15.f);
					const FVector P(At.X + FMath::Cos(Angle) * Radius, At.Y + FMath::Sin(Angle) * Radius, 0.f);
					if (!World.Contains(P))
					{
						continue;
					}
					const FGameplayTag Other = World.SurfaceAt(P);
					if (WaterDistance > Radius && (Other == Water || (World.HasSea() && World.HeightAt(P) < World.SeaLevel)))
					{
						WaterDistance = Radius;
					}
					if (ForestDistance > Radius && Other == Forest)
					{
						ForestDistance = Radius;
					}
				}
			}
		}
		return ColorAt(bSeaHere ? Water : Surface, At, WaterDistance, ForestDistance);
	}

	FColor WaterColor(float DepthCm, bool bFlowing)
	{
		const float T = FMath::Clamp(DepthCm / 300.f, 0.f, 1.f);
		// Spieltest 2026-11-13: Wasser war kaum zu sehen - heller und blauer (sRGB 0..255)
		const FLinearColor Shallow(104.f, 122.f, 108.f), Deep(44.f, 86.f, 112.f);
		return ToColor(FMath::Lerp(Shallow, Deep, FMath::SmoothStep(0.f, 1.f, T)), bFlowing ? 255.f : 0.f);
	}
}
