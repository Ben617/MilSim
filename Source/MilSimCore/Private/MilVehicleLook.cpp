#include "MilVehicleLook.h"

FMilVehicleLookParams::FMilVehicleLookParams() = default;

namespace MilSim::VehicleLook
{
	TConstArrayView<FMilSurfaceDirt> DefaultDirtRates()
	{
		// Erst beim ersten Aufruf gebaut (nicht im Konstruktor: der laeuft fuer die Einstellungen schon beim Laden des
		// Moduls, wenn die Tags evtl. noch nicht gelesen sind).
		// PLATZHALTERWERTE (Sichtabgleich im Fotostudio): Schlamm deckt nach gut einer Minute voller Fahrt, Acker nach
		// zwei, offenes Gelaende nach vier. Strasse und Wasser machen langsam bzw. schnell sauber.
		static const TArray<FMilSurfaceDirt> Rates = []()
		{
			TArray<FMilSurfaceDirt> Out;
			auto Add = [&Out](const TCHAR* Tag, float Rate)
			{
				FMilSurfaceDirt Entry;
				Entry.Surface = FGameplayTag::RequestGameplayTag(Tag, false);
				Entry.RatePerSecond = Rate;
				if (Entry.Surface.IsValid())
				{
					Out.Add(Entry);
				}
			};
			Add(TEXT("MilSim.Surface.Mud"), 0.015f);
			Add(TEXT("MilSim.Surface.Field"), 0.008f);
			Add(TEXT("MilSim.Surface.Terrain"), 0.004f);
			Add(TEXT("MilSim.Surface.Forest"), 0.004f);
			Add(TEXT("MilSim.Surface.Beach"), 0.003f);
			Add(TEXT("MilSim.Surface.Snow"), -0.001f);
			Add(TEXT("MilSim.Surface.Road"), -0.002f);
			Add(TEXT("MilSim.Surface.Water"), -0.02f);
			return Out;
		}();
		return Rates;
	}

	float RateFor(const FMilVehicleLookParams& Params, const FGameplayTag& Surface)
	{
		const TConstArrayView<FMilSurfaceDirt> Rates = Params.DirtRates.IsEmpty() ? DefaultDirtRates() : TConstArrayView<FMilSurfaceDirt>(Params.DirtRates);
		for (const FMilSurfaceDirt& Entry : Rates)
		{
			if (Entry.Surface == Surface)
			{
				return Entry.RatePerSecond;
			}
		}
		return Params.DefaultRatePerSecond;
	}

	float UpdateDirt(const FMilVehicleLookParams& Params, float Dirt, const FGameplayTag& Surface, float Speed, float Wetness,
		float DeltaSeconds)
	{
		const float Wet = FMath::Clamp(Wetness, 0.f, 1.f);
		const float FullSpeed = FMath::Max(Params.FullDirtSpeedKmh, 1.f) * 100000.f / 3600.f;
		const float Driving = FMath::Clamp(FMath::Abs(Speed) / FullSpeed, 0.f, 1.f);
		float Rate = RateFor(Params, Surface);
		if (Rate > 0.f)
		{
			Rate *= FMath::Lerp(1.f, Params.WetGroundFactor, Wet);
		}
		const float Change = Rate * Driving - Params.RainWashPerSecond * Wet;
		return FMath::Clamp(Dirt + Change * FMath::Max(DeltaSeconds, 0.f), 0.f, 1.f);
	}

	FLinearColor CamoColor(const FMilCamouflage& Camouflage, int32 Index, const FLinearColor& Fallback)
	{
		if (Camouflage.Colors.IsEmpty())
		{
			return Fallback;
		}
		return Camouflage.Colors[FMath::Clamp(Index, 0, Camouflage.Colors.Num() - 1)];
	}
}
