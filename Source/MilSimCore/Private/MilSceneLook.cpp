#include "MilSceneLook.h"

FMilSceneLookParams::FMilSceneLookParams()
{
	// Belichtung nach Sonnenhoehe aus der waagerechten Beleuchtungsstaerke bei klarem Himmel, EV100 = log2(E / 2,5)
	// (Lichtmesser-Konstante C = 250): 60 Grad ca. 100 000 lx, 30 Grad 60 000, 15 Grad 30 000, buergerliche
	// Daemmerung (-6 Grad) ca. 3,4 lx. Um den Sonnenuntergang (-3..5 Grad) knapp eine Blende knapper als gemessen,
	// wie ein Fotograf es tut: sonst wirkt der Abend wie Mittag in Orange (Abgleich im Fotostudio, Graukarte).
	// Unter -6 Grad weich auf die Nachtbelichtung (die ist fuer die Spielbarkeit heller als fotografisch richtig).
	ExposureTable = {
		{ -8.f, -0.6f },
		{ -6.f, 0.4f },
		{ -3.f, 5.2f },
		{ 0.f, 8.8f },
		{ 5.f, 12.f },
		{ 15.f, 13.6f },
		{ 30.f, 14.5f },
		{ 60.f, 15.3f },
	};
}

namespace MilSim::SceneLook
{
	void SunPosition(float HourOfDay, float LatitudeDeg, int32 DayOfYear, float& OutElevation, float& OutAzimuth)
	{
		// Naeherung nach Cooper (Deklination) und der Stundenwinkel-Formel; genau auf etwa ein Grad, reicht fuers Bild
		const double Declination = FMath::DegreesToRadians(23.44 * FMath::Sin(2.0 * UE_DOUBLE_PI * (284.0 + DayOfYear) / 365.0));
		const double Latitude = FMath::DegreesToRadians(static_cast<double>(LatitudeDeg));
		const double Hour = FMath::Fmod(FMath::Fmod(static_cast<double>(HourOfDay), 24.0) + 24.0, 24.0);
		const double HourAngle = FMath::DegreesToRadians(15.0 * (Hour - 12.0));
		const double SinElevation = FMath::Sin(Latitude) * FMath::Sin(Declination)
			+ FMath::Cos(Latitude) * FMath::Cos(Declination) * FMath::Cos(HourAngle);
		const double Elevation = FMath::Asin(FMath::Clamp(SinElevation, -1.0, 1.0));
		// Richtung von Norden im Uhrzeigersinn: vormittags Osten (Stundenwinkel < 0), mittags Sueden
		const double Azimuth = FMath::Atan2(-FMath::Cos(Declination) * FMath::Sin(HourAngle),
			FMath::Sin(Declination) * FMath::Cos(Latitude) - FMath::Cos(Declination) * FMath::Sin(Latitude) * FMath::Cos(HourAngle));
		OutElevation = static_cast<float>(FMath::RadiansToDegrees(Elevation));
		OutAzimuth = static_cast<float>(FMath::Fmod(FMath::RadiansToDegrees(Azimuth) + 360.0, 360.0));
	}

	FRotator LightRotationFor(float Elevation, float Azimuth, float MapNorthYaw)
	{
		// Das Licht scheint VOM Gestirn weg: Neigung nach unten um die Hoehe, Richtung gegenueber dem Gestirn.
		// Karte: +X = Norden, +Y = Osten - die Richtung von Norden im Uhrzeigersinn ist damit direkt der Gierwinkel.
		return FRotator(-Elevation, FRotator::NormalizeAxis(Azimuth + 180.f + MapNorthYaw), 0.f);
	}

	float ExposureForElevation(TConstArrayView<FMilExposurePoint> Table, float Elevation, float NightEV100)
	{
		if (Table.IsEmpty())
		{
			return NightEV100;
		}
		TArray<FMilExposurePoint> Sorted(Table.GetData(), Table.Num());
		Sorted.Sort([](const FMilExposurePoint& A, const FMilExposurePoint& B) { return A.SunElevation < B.SunElevation; });
		if (Elevation < Sorted[0].SunElevation)
		{
			// Unterhalb der Tabelle: Nacht (Mondlicht)
			return NightEV100;
		}
		for (int32 i = 1; i < Sorted.Num(); ++i)
		{
			if (Elevation <= Sorted[i].SunElevation)
			{
				const float Span = FMath::Max(Sorted[i].SunElevation - Sorted[i - 1].SunElevation, KINDA_SMALL_NUMBER);
				const float Alpha = (Elevation - Sorted[i - 1].SunElevation) / Span;
				return FMath::Lerp(Sorted[i - 1].EV100, Sorted[i].EV100, Alpha);
			}
		}
		return Sorted.Last().EV100;
	}

	float FogDensityForVisibility(float VisibilityKm)
	{
		// Extinktion sigma = 3,912 / V (Kontrast 2 % an der Sichtgrenze). Die Engine teilt FogDensity durch 1000 und
		// rechnet in cm: FogDensity = sigma[1/cm] * 1000 = 3,912 * 1000 / (V[km] * 100 000)
		const float Km = FMath::Max(VisibilityKm, 0.01f);
		return 3.912f * 1000.f / (Km * 100000.f);
	}

	float VisibilityKm(const FMilSceneLookParams& Params, float Precipitation, float Fog)
	{
		const float Clear = FMath::Max(Params.ClearVisibilityKm, 0.05f);
		const float Dense = FMath::Clamp(Params.FogVisibilityKm, 0.02f, Clear);
		// Geometrisch: Nebel 0,5 liegt in der Mitte der Groessenordnungen, nicht bei der halben Kilometerzahl
		const float FogVisibility = Clear * FMath::Pow(Dense / Clear, FMath::Clamp(Fog, 0.f, 1.f));
		return FogVisibility * (1.f - FMath::Clamp(Params.RainVisibilityLoss, 0.f, 0.95f) * FMath::Clamp(Precipitation, 0.f, 1.f));
	}

	FMilSceneLookState Evaluate(const FMilSceneLookParams& Params, float HourOfDay, float Precipitation, float Fog)
	{
		const float Rain = FMath::Clamp(Precipitation, 0.f, 1.f);
		const float Mist = FMath::Clamp(Fog, 0.f, 1.f);

		FMilSceneLookState State;
		SunPosition(HourOfDay, Params.Latitude, Params.DayOfYear, State.SunElevation, State.SunAzimuth);

		// Gerichtetes Licht: Sonne bis zur Daemmerungsgrenze, darunter der Mond gegenueber der Sonne
		State.bMoon = State.SunElevation < Params.MoonBelowSunElevation;
		if (State.bMoon)
		{
			// NA-M6: Mondhoehe folgt der Nacht (gegenueber der Sonne): an der Daemmerungsgrenze MoonMinElevation, je Grad
			// tieferer Sonne zwei Grad hoeher, hoechstens MoonElevation (auch in kurzen Sommernaechten hoch genug)
			const float MoonElevation = FMath::Clamp(Params.MoonMinElevation + 2.f * (Params.MoonBelowSunElevation - State.SunElevation),
				FMath::Min(Params.MoonMinElevation, Params.MoonElevation), Params.MoonElevation);
			State.LightRotation = LightRotationFor(MoonElevation, FMath::Fmod(State.SunAzimuth + 180.f, 360.f), Params.MapNorthYaw);
			State.LightLux = Params.MoonLux;
		}
		else
		{
			State.LightRotation = LightRotationFor(State.SunElevation, State.SunAzimuth, Params.MapNorthYaw);
			State.LightLux = Params.SunLux;
		}
		// Bedeckter Himmel: weniger gerichtetes Licht (die Wolken uebernehmen das Streulicht)
		State.LightLux *= FMath::Lerp(1.f, Params.OvercastSunFactor, Rain);

		// Belichtung: Tabelle, dann Wetter, dann die allgemeine Korrektur. Bias der Engine im festen Modus = -EV100.
		State.EV100 = ExposureForElevation(Params.ExposureTable, State.SunElevation, Params.NightEV100);
		if (!State.bMoon)
		{
			State.EV100 -= Params.OvercastEVDrop * Rain + Params.FogEVDrop * Mist;
		}
		State.EV100 = FMath::Max(State.EV100, Params.NightEV100);
		State.ExposureBias = -State.EV100 + Params.ExposureCompensation;

		State.VisibilityKm = VisibilityKm(Params, Rain, Mist);
		State.FogDensity = FogDensityForVisibility(State.VisibilityKm);
		State.FogHeightFalloff = FMath::Lerp(Params.HazeHeightFalloff, Params.FogHeightFalloff, Mist);

		State.CloudCoverage = FMath::Lerp(Params.ClearCloudCoverage, Params.RainCloudCoverage, Rain);
		State.Wetness = Rain;

		const float Grey = FMath::Max(Rain, Mist);
		State.Saturation = State.bMoon ? Params.NightSaturation : FMath::Lerp(Params.DaySaturation, Params.GreySaturation, Grey);
		State.WhiteBalance = State.bMoon ? Params.NightWhiteBalance : Params.DayWhiteBalance;
		return State;
	}

	FString Describe(const FMilSceneLookState& State)
	{
		return FString::Printf(TEXT("Sonne %.1f Grad hoch, %.0f Grad; %s %.3g lx; EV100 %.2f; Sicht %.2f km (Dichte %.4f, Abfall %.3f); Wolken %.2f; Naesse %.2f; Saettigung %.2f; Weissabgleich %.0f K"),
			State.SunElevation, State.SunAzimuth, State.bMoon ? TEXT("Mond") : TEXT("Sonne"), State.LightLux, State.EV100,
			State.VisibilityKm, State.FogDensity, State.FogHeightFalloff, State.CloudCoverage, State.Wetness, State.Saturation, State.WhiteBalance);
	}
}
