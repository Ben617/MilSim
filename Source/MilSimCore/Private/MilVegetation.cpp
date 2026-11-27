#include "MilVegetation.h"
#include "MilTerrainLook.h"

namespace MilSim::Vegetation
{
	bool MatchesFieldCrop(const FVector2D& Point, int32 Crop)
	{
		const MilSim::TerrainLook::FFieldParcel Parcel = MilSim::TerrainLook::FieldParcelAt(Point);
		if (Crop == 6)
		{
			return Parcel.RandCm < FieldEdgeCm;	// Grasstreifen am Schlagrand
		}
		if (Parcel.RandCm < FieldEdgeCm)
		{
			return false;
		}
		// Mais: jeder dritte Schlag der gruenen Saat (fest aus der Lage des Schlags)
		const bool bMaize = Parcel.Crop == 2 && (FMath::FloorToInt(Point.X / 15000.f) + FMath::FloorToInt(Point.Y / 9000.f)) % 3 == 0;
		return Crop == 5 ? bMaize : (Crop == 2 ? Parcel.Crop == 2 && !bMaize : Parcel.Crop == Crop);
	}

	namespace
	{
		// Mischfunktion (Finalizer von MurmurHash3): kleine Aenderungen am Eingang verteilen sich ueber alle Bits
		uint32 Mix(uint32 H)
		{
			H ^= H >> 16;
			H *= 0x85ebca6bu;
			H ^= H >> 13;
			H *= 0xc2b2ae35u;
			H ^= H >> 16;
			return H;
		}
	}

	float Hash01(uint32 Seed, int32 Rule, int32 CellX, int32 CellY, uint32 Channel)
	{
		uint32 H = Mix(Seed ^ 0x9e3779b9u);
		H = Mix(H ^ static_cast<uint32>(Rule) * 0x27d4eb2du);
		H = Mix(H ^ static_cast<uint32>(CellX) * 0x165667b1u);
		H = Mix(H ^ static_cast<uint32>(CellY) * 0xd3a2646cu);
		H = Mix(H ^ Channel * 0xfd7046c5u);
		return static_cast<float>(H >> 8) / static_cast<float>(1u << 24);	// 24 Bit -> [0, 1)
	}

	float DensityFactor(int32 FoliageQuality)
	{
		// Niedrig zeigt noch Wald als Wald (ein Viertel der Baeume), Hoch die volle Dichte der Regeln
		static constexpr float Factors[] = { 0.25f, 0.5f, 0.75f, 1.f };
		return Factors[FMath::Clamp(FoliageQuality, 0, 3)];
	}

	float CullDistance(int32 ViewDistanceQuality)
	{
		static constexpr float Distances[] = { 100000.f, 150000.f, 250000.f, 400000.f };	// 1 / 1,5 / 2,5 / 4 km
		return Distances[FMath::Clamp(ViewDistanceQuality, 0, 3)];
	}

	float Spacing(float PerHectare, float Density)
	{
		const float PerSquareMeter = PerHectare * Density / 10000.f;
		if (PerSquareMeter <= 0.f)
		{
			return 0.f;
		}
		return FMath::Sqrt(1.f / PerSquareMeter) * 100.f;	// m -> cm
	}

	bool Scatter(const FVector2D& Min, const FVector2D& Max, uint32 Seed, TConstArrayView<FMilVegetationRule> Rules,
		float Density, TFunctionRef<FGameplayTag(const FVector2D&)> SurfaceAt, TArray<FInstance>& OutInstances, int32 MaxInstances)
	{
		OutInstances.Reset();
		for (int32 r = 0; r < Rules.Num(); ++r)
		{
			const FMilVegetationRule& Rule = Rules[r];
			const float Step = Spacing(Rule.PerHectare, Density);
			if (Step <= 0.f || !Rule.Surface.IsValid() || !Rule.Visual.IsValid())
			{
				continue;
			}
			// Gitterzellen, deren Flaeche das Rechteck beruehrt (der Punkt liegt irgendwo in seiner Zelle)
			const int32 X0 = FMath::FloorToInt32(Min.X / Step), X1 = FMath::FloorToInt32(Max.X / Step);
			const int32 Y0 = FMath::FloorToInt32(Min.Y / Step), Y1 = FMath::FloorToInt32(Max.Y / Step);
			const float ScaleSpan = FMath::Max(0.f, Rule.MaxScale - Rule.MinScale);
			for (int32 CY = Y0; CY <= Y1; ++CY)
			{
				for (int32 CX = X0; CX <= X1; ++CX)
				{
					const FVector2D Point((CX + Hash01(Seed, r, CX, CY, 0)) * Step, (CY + Hash01(Seed, r, CX, CY, 1)) * Step);
					if (Point.X < Min.X || Point.X >= Max.X || Point.Y < Min.Y || Point.Y >= Max.Y)
					{
						continue;	// gehoert dem Nachbarn
					}
					if (SurfaceAt(Point) != Rule.Surface)
					{
						continue;
					}
					if (Rule.FieldCrop >= 0 && !MatchesFieldCrop(Point, Rule.FieldCrop))
					{
						continue;	// ZG-M6: falsche Frucht bzw. Grasstreifen am Schlagrand
					}
					if (MaxInstances > 0 && OutInstances.Num() >= MaxInstances)
					{
						return true;
					}
					FInstance& Instance = OutInstances.AddDefaulted_GetRef();
					Instance.Location = Point;
					Instance.Yaw = Hash01(Seed, r, CX, CY, 2) * 360.f;
					Instance.Scale = Rule.MinScale + Hash01(Seed, r, CX, CY, 3) * ScaleSpan;
					Instance.Rule = r;
				}
			}
		}
		return false;
	}
}
