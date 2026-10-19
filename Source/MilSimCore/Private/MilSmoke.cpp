#include "MilSmoke.h"

namespace MilSim::Smoke
{
	bool Advance(FCloud& Cloud, float StepSeconds, const FVector& WindVelocity, const FMilSmokeParams& Params)
	{
		Cloud.Age += StepSeconds;
		if (Cloud.Age >= Params.DurationSeconds)
		{
			Cloud.Density = 0.f;
			return false;
		}
		Cloud.Center += FVector(WindVelocity.X, WindVelocity.Y, 0.f) * StepSeconds;
		const float Grow = FMath::Clamp(Cloud.Age / FMath::Max(0.1f, Params.GrowSeconds), 0.f, 1.f);
		Cloud.Radius = Cloud.MaxRadius * FMath::Lerp(0.2f, 1.f, FMath::Sqrt(Grow));
		Cloud.Height = Cloud.Radius * Params.HeightFactor;
		const float Remaining = Params.DurationSeconds - Cloud.Age;
		Cloud.Density = FMath::Min(FMath::Clamp(Grow * 1.5f, 0.f, 1.f), FMath::Clamp(Remaining / FMath::Max(0.1f, Params.FadeSeconds), 0.f, 1.f));
		return true;
	}

	bool BlocksSegment(const FCloud& Cloud, const FVector& From, const FVector& To, const FMilSmokeParams& Params)
	{
		if (Cloud.Density < Params.BlockingDensity || Cloud.Radius <= 0.f)
		{
			return false;
		}
		const FVector2D A(From), B(To), C(Cloud.Center);
		const FVector2D AB = B - A;
		const double LengthSq = AB.SizeSquared();
		const double T = LengthSq > UE_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(C - A, AB) / LengthSq, 0.0, 1.0) : 0.0;
		if (FVector2D::DistSquared(A + AB * T, C) > FMath::Square(static_cast<double>(Cloud.Radius)))
		{
			return false;
		}
		// Hoehe der Sichtlinie an der naechsten Stelle: ueber der Wolke (z. B. aus einem Hubschrauber) frei
		const double Z = FMath::Lerp(From.Z, To.Z, T);
		return Z <= Cloud.Center.Z + Cloud.Height;
	}
}
