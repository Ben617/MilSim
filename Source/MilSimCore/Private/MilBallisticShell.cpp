#include "MilBallisticShell.h"

namespace MilSim::Shell
{
	void Step(FState& State, float DeltaSeconds, float Drag)
	{
		FVector Acceleration(0.f, 0.f, -Gravity);
		if (Drag > 0.f)
		{
			Acceleration -= State.Velocity * (State.Velocity.Size() * Drag);
		}
		State.Velocity += Acceleration * DeltaSeconds;
		State.Position += State.Velocity * DeltaSeconds;
		State.Time += DeltaSeconds;
	}

	bool VelocityForAngle(const FVector& From, const FVector& To, float AngleDegrees, FVector& OutVelocity)
	{
		const FVector Flat = (To - From) * FVector(1.f, 1.f, 0.f);
		const float D = static_cast<float>(Flat.Size());
		const float H = static_cast<float>(To.Z - From.Z);
		const float Theta = FMath::DegreesToRadians(AngleDegrees);
		const float CosT = FMath::Cos(Theta), TanT = FMath::Tan(Theta);
		const float Denominator = 2.f * CosT * CosT * (D * TanT - H);
		if (D < 1.f || Denominator <= 0.f)
		{
			return false;
		}
		const float Speed = FMath::Sqrt(Gravity * D * D / Denominator);
		const FVector Dir = Flat / D;
		OutVelocity = Dir * (Speed * CosT) + FVector(0.f, 0.f, Speed * FMath::Sin(Theta));
		return true;
	}

	bool VelocityForSpeed(const FVector& From, const FVector& To, float Speed, bool bHighArc, FVector& OutVelocity)
	{
		const FVector Flat = (To - From) * FVector(1.f, 1.f, 0.f);
		const float D = static_cast<float>(Flat.Size());
		const float H = static_cast<float>(To.Z - From.Z);
		if (D < 1.f)
		{
			OutVelocity = FVector(0.f, 0.f, bHighArc ? Speed : -Speed);
			return true;
		}
		const float V2 = Speed * Speed;
		const float Root = V2 * V2 - Gravity * (Gravity * D * D + 2.f * H * V2);
		if (Root < 0.f)
		{
			return false; // ausser Reichweite
		}
		const float TanT = (V2 + (bHighArc ? 1.f : -1.f) * FMath::Sqrt(Root)) / (Gravity * D);
		const float Theta = FMath::Atan(TanT);
		const FVector Dir = Flat / D;
		OutVelocity = Dir * (Speed * FMath::Cos(Theta)) + FVector(0.f, 0.f, Speed * FMath::Sin(Theta));
		return true;
	}

	float FlightTime(const FVector& From, const FVector& Velocity, float TargetZ)
	{
		// z(t) = z0 + vz t - g/2 t^2 = TargetZ -> spaetere Loesung (absteigender Ast)
		const float A = -0.5f * Gravity;
		const float B = static_cast<float>(Velocity.Z);
		const float C = static_cast<float>(From.Z - TargetZ);
		const float Discriminant = B * B - 4.f * A * C;
		if (Discriminant < 0.f)
		{
			return -1.f;
		}
		return (-B - FMath::Sqrt(Discriminant)) / (2.f * A);
	}

	float ChargeSpeed(const FVector& From, const FVector& To, float MaxSpeed)
	{
		const float D = static_cast<float>(FVector::Dist2D(From, To)) * 1.15f;
		const float H = static_cast<float>(To.Z - From.Z);
		for (const float Fraction : ChargeFractions)
		{
			const float V2 = FMath::Square(MaxSpeed * Fraction);
			if (V2 * V2 - Gravity * (Gravity * D * D + 2.f * H * V2) >= 0.f)
			{
				return MaxSpeed * Fraction;
			}
		}
		return MaxSpeed;
	}
}
