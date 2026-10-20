#include "MilAirMunition.h"

const FPrimaryAssetType UMilAirMunitionDefinition::PrimaryAssetType(TEXT("MilAirMunitionDefinition"));
const FPrimaryAssetType UMilAirLoadout::PrimaryAssetType(TEXT("MilAirLoadout"));

namespace MilSim::AirMunition
{
	float Dispersion(const UMilAirMunitionDefinition& Munition, float ReleaseAltitude, float Speed, bool bMarked)
	{
		// Laserwaffe ohne Markierung: wie ungelenkt (und mindestens UnmarkedLaserDispersion)
		const bool bNeedsMark = Munition.Guidance == EMilAirGuidance::Laser;
		if (Munition.IsGuided() && (!bNeedsMark || bMarked))
		{
			return Munition.BaseDispersion; // Lenkung gleicht Hoehe und Geschwindigkeit aus
		}
		const float Base = bNeedsMark ? FMath::Max(Munition.BaseDispersion, UnmarkedLaserDispersion) : Munition.BaseDispersion;
		const float AltitudeFactor = FMath::Sqrt(FMath::Max(ReleaseAltitude, 0.f) / ReferenceAltitude);
		const float SpeedFactor = 0.5f + 0.5f * FMath::Max(Speed, 0.f) / ReferenceSpeed;
		return Base * FMath::Max(AltitudeFactor, 0.25f) * SpeedFactor;
	}

	FVector ScatterPoint(const FVector& Aim, float Dispersion, FRandomStream& Random)
	{
		if (Dispersion <= 0.f)
		{
			return Aim;
		}
		const float Angle = Random.FRandRange(0.f, 2.f * UE_PI);
		const float Radius = Dispersion * FMath::Sqrt(Random.FRand());
		return Aim + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
	}

	void StickPoints(const FVector& Aim, const FVector& Direction, int32 Count, float Spacing, TArray<FVector>& OutPoints)
	{
		OutPoints.Reset();
		const int32 Num = FMath::Max(1, Count);
		const FVector Axis = Direction.IsNearlyZero() ? FVector(1.f, 0.f, 0.f) : Direction.GetSafeNormal2D();
		for (int32 k = 0; k < Num; ++k)
		{
			OutPoints.Add(Aim + Axis * ((k - (Num - 1) * 0.5f) * Spacing));
		}
	}

	int32 SubmunitionPoints(const UMilAirMunitionDefinition& Munition, const FVector& Center, FRandomStream& Random,
		TArray<FVector>& OutLive, TArray<FVector>& OutDuds)
	{
		OutLive.Reset();
		OutDuds.Reset();
		for (int32 k = 0; k < Munition.Submunitions; ++k)
		{
			const float Angle = Random.FRandRange(0.f, 2.f * UE_PI);
			const float Radius = Munition.SubmunitionRadius * FMath::Sqrt(Random.FRand());
			const FVector Point = Center + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
			(Random.FRand() < Munition.DudFraction ? OutDuds : OutLive).Add(Point);
		}
		return OutLive.Num();
	}
}
