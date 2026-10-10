#pragma once

#include "CoreMinimal.h"

// Reine Kamera-Mathematik (ohne Welt), damit sie automatisiert testbar ist.
namespace MilSim::Camera
{
	// Schwenkgeschwindigkeit waechst linear mit dem Zoomabstand
	inline float PanSpeedForArmLength(float ArmLength, float MinArm, float MaxArm, float SpeedAtMin, float SpeedAtMax)
	{
		const float Alpha = MaxArm > MinArm ? FMath::Clamp((ArmLength - MinArm) / (MaxArm - MinArm), 0.f, 1.f) : 0.f;
		return FMath::Lerp(SpeedAtMin, SpeedAtMax, Alpha);
	}

	// Positive Notches = hineinzoomen. Multiplikativ, damit sich der Zoom auf allen Hoehen gleich anfuehlt.
	inline float ZoomTarget(float CurrentTarget, float Notches, float StepFraction, float MinArm, float MaxArm)
	{
		const float Factor = FMath::Pow(1.f - FMath::Clamp(StepFraction, 0.f, 0.9f), Notches);
		return FMath::Clamp(CurrentTarget * Factor, MinArm, MaxArm);
	}

	// Input.X = rechts, Input.Y = vorwaerts, relativ zur Kamerablickrichtung (Yaw in Grad)
	inline FVector PanDelta(const FVector2D& Input, float YawDegrees, float Speed, float DeltaSeconds)
	{
		FVector2D Clamped = Input;
		if (Clamped.SizeSquared() > 1.f)
		{
			Clamped.Normalize();
		}
		const float YawRad = FMath::DegreesToRadians(YawDegrees);
		const FVector Forward(FMath::Cos(YawRad), FMath::Sin(YawRad), 0.f);
		const FVector Right(-FMath::Sin(YawRad), FMath::Cos(YawRad), 0.f);
		return (Forward * Clamped.Y + Right * Clamped.X) * Speed * DeltaSeconds;
	}

	// Kartenrand-Scrollen: liefert -1/0/+1 je Achse, wenn der Mauszeiger im Randbereich liegt
	inline FVector2D EdgeScrollInput(const FVector2D& MousePos, const FVector2D& ViewportSize, float MarginPixels)
	{
		FVector2D Result = FVector2D::ZeroVector;
		if (ViewportSize.X <= 0.f || ViewportSize.Y <= 0.f)
		{
			return Result;
		}
		if (MousePos.X <= MarginPixels) { Result.X = -1.f; }
		else if (MousePos.X >= ViewportSize.X - MarginPixels) { Result.X = 1.f; }
		// Bildschirm-Y waechst nach unten -> oben = vorwaerts
		if (MousePos.Y <= MarginPixels) { Result.Y = 1.f; }
		else if (MousePos.Y >= ViewportSize.Y - MarginPixels) { Result.Y = -1.f; }
		return Result;
	}

	inline FVector ClampToBounds(const FVector& Location, const FBox2D& Bounds)
	{
		if (!Bounds.bIsValid)
		{
			return Location;
		}
		return FVector(FMath::Clamp(Location.X, Bounds.Min.X, Bounds.Max.X), FMath::Clamp(Location.Y, Bounds.Min.Y, Bounds.Max.Y), Location.Z);
	}
}
