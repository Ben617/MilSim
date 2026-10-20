#include "MilFlight.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleStore.h"

namespace MilSim::Flight
{
	FStepResult Step(FMilVehicleTransform& Transform, FMilVehicleMotion& Motion, const FMilVehicleMovementParams& Movement,
		const FMilVehicleFlightParams& Flight, bool bCanFly, float GroundZ, float DeltaSeconds, float CruiseOverride)
	{
		FStepResult Result;
		const float Cruise = CruiseOverride > 0.f ? CruiseOverride : Flight.CruiseAltitude; // Hoehenstufe (C-M1)
		const bool bHasPath = Motion.Waypoints.IsValidIndex(Motion.NextWaypoint);
		float TargetAltitude = 0.f;
		float TargetSpeed = 0.f;
		float DesiredYaw = Transform.Yaw;
		if (bCanFly && bHasPath)
		{
			const FVector Target = Motion.Waypoints[Motion.NextWaypoint];
			const FVector ToTarget = (Target - Transform.Location) * FVector(1.f, 1.f, 0.f);
			const float Distance = static_cast<float>(ToTarget.Size());
			const bool bLast = Motion.NextWaypoint == Motion.Waypoints.Num() - 1;
			if (Distance <= ArriveRadius && FMath::Abs(Motion.Speed) < 100.f)
			{
				if (!bLast)
				{
					++Motion.NextWaypoint;
				}
				else
				{
					// Ueber dem Ziel: senkrecht landen; am Boden ist der Auftrag erfuellt
					TargetAltitude = 0.f;
					if (Motion.Altitude <= 1.f)
					{
						Motion.Waypoints.Reset();
						Motion.NextWaypoint = 0;
					}
				}
			}
			else
			{
				TargetAltitude = Cruise;
				DesiredYaw = Distance > 1.f ? ToTarget.Rotation().Yaw : Transform.Yaw;
				// Erst ab Uebergangshoehe vorwaerts, in Kurven langsamer, vor dem Ziel abbremsen
				if (Motion.Altitude >= Cruise * 0.5f)
				{
					const float HeadingError = FMath::Abs(FMath::FindDeltaAngleDegrees(Transform.Yaw, DesiredYaw));
					const float CurveFactor = FMath::Clamp(FMath::Cos(FMath::DegreesToRadians(FMath::Min(HeadingError, 89.f))), 0.f, 1.f);
					TargetSpeed = FMath::Max(0.f, Motion.DesiredSpeed) * CurveFactor;
					if (bLast)
					{
						TargetSpeed = FMath::Min(TargetSpeed, FMath::Sqrt(2.f * Movement.Deceleration * FMath::Max(0.f, Distance - ArriveRadius * 0.5f)));
					}
				}
			}
		}
		else if (!bCanFly)
		{
			TargetAltitude = 0.f; // Notlandung
		}
		else
		{
			// ohne Auftrag: auf der befohlenen Hoehenstufe schweben (C-M1) bzw. am Boden bleiben
			TargetAltitude = Motion.bAirborne ? (CruiseOverride > 0.f ? CruiseOverride : Motion.Altitude) : 0.f;
		}

		// Gieren (auf der Stelle moeglich, nur in der Luft)
		if (Motion.Altitude > 50.f)
		{
			const float Delta = FMath::FindDeltaAngleDegrees(Transform.Yaw, DesiredYaw);
			const float MaxTurn = Flight.YawRateDegrees * DeltaSeconds;
			Transform.Yaw = FRotator::NormalizeAxis(Transform.Yaw + FMath::Clamp(Delta, -MaxTurn, MaxTurn));
		}
		// Horizontal
		const float Rate = TargetSpeed > Motion.Speed ? Movement.Acceleration : Movement.Deceleration;
		Motion.Speed = FMath::FInterpConstantTo(Motion.Speed, TargetSpeed, DeltaSeconds, Rate);
		const float Distance = Motion.Speed * DeltaSeconds;
		Transform.Location += FRotator(0.f, Transform.Yaw, 0.f).Vector() * Distance;
		Result.Distance = FMath::Abs(Distance);
		// Vertikal (Notlandung doppelt so schnell)
		const float Down = Flight.DescentRate * (bCanFly ? 1.f : 2.f);
		if (TargetAltitude > Motion.Altitude)
		{
			Motion.Altitude = FMath::Min(TargetAltitude, Motion.Altitude + Flight.ClimbRate * DeltaSeconds);
		}
		else
		{
			// Langsamer Aufsetzen: nicht schneller sinken, als die Hoehe in 1 s erlaubt (mind. 50 cm/s)
			Motion.Altitude = FMath::Max(TargetAltitude, Motion.Altitude - FMath::Min(Down, FMath::Max(50.f, Motion.Altitude)) * DeltaSeconds);
		}
		Motion.bAirborne = Motion.Altitude > 1.f;
		if (!Motion.bAirborne)
		{
			Motion.Altitude = 0.f;
			Motion.Speed = 0.f;
		}
		Transform.Location.Z = GroundZ + Motion.Altitude;
		Result.bLanded = !Motion.bAirborne;
		return Result;
	}

	FStepResult StepFixedWing(FMilVehicleTransform& Transform, FMilVehicleMotion& Motion, const FMilVehicleMovementParams& Movement,
		const FMilVehicleFlightParams& Flight, bool bCanFly, float GroundZ, float DeltaSeconds, float CruiseAltitude)
	{
		FStepResult Result;
		// Kurs: auf den naechsten Wegpunkt; erreichte Wegpunkte ueberspringen (ein Starrfluegler kann nicht stehen bleiben)
		float DesiredYaw = Transform.Yaw;
		if (Motion.Waypoints.IsValidIndex(Motion.NextWaypoint))
		{
			const FVector ToTarget = (Motion.Waypoints[Motion.NextWaypoint] - Transform.Location) * FVector(1.f, 1.f, 0.f);
			if (ToTarget.Size() <= ArriveRadius * 5.f && Motion.NextWaypoint + 1 < Motion.Waypoints.Num())
			{
				++Motion.NextWaypoint;
			}
			else if (!ToTarget.IsNearlyZero())
			{
				DesiredYaw = ToTarget.Rotation().Yaw;
			}
		}
		// Drehrate aus dem Kurvenradius: v / r (Bogenmass) -> Grad je Sekunde
		const float Speed = FMath::Max(Movement.CruiseSpeed, 1.f);
		const float TurnRate = FMath::RadiansToDegrees(Speed / FMath::Max(Movement.TurnRadius, 1.f));
		const float Delta = FMath::FindDeltaAngleDegrees(Transform.Yaw, DesiredYaw);
		Transform.Yaw = FRotator::NormalizeAxis(Transform.Yaw + FMath::Clamp(Delta, -TurnRate * DeltaSeconds, TurnRate * DeltaSeconds));
		// Geschwindigkeit: nie unter der Mindestgeschwindigkeit (hier: halbe Reisegeschwindigkeit)
		const float TargetSpeed = bCanFly ? Speed : Speed * 0.5f;
		Motion.Speed = FMath::FInterpConstantTo(Motion.Speed, TargetSpeed, DeltaSeconds, Movement.Acceleration);
		const float Distance = Motion.Speed * DeltaSeconds;
		Transform.Location += FRotator(0.f, Transform.Yaw, 0.f).Vector() * Distance;
		Result.Distance = FMath::Abs(Distance);
		// Hoehe: Stufe halten bzw. ohne Flugfaehigkeit sinken
		const float TargetAltitude = bCanFly ? CruiseAltitude : 0.f;
		if (TargetAltitude > Motion.Altitude)
		{
			Motion.Altitude = FMath::Min(TargetAltitude, Motion.Altitude + Flight.ClimbRate * DeltaSeconds);
		}
		else
		{
			Motion.Altitude = FMath::Max(TargetAltitude, Motion.Altitude - Flight.DescentRate * (bCanFly ? 1.f : 2.f) * DeltaSeconds);
		}
		Motion.bAirborne = Motion.Altitude > 1.f;
		Transform.Location.Z = GroundZ + Motion.Altitude;
		Result.bLanded = !Motion.bAirborne;
		return Result;
	}

	bool IsLandingZoneValid(TConstArrayView<float> GroundHeights, float CenterHeight, float MaxDeviation)
	{
		for (const float Height : GroundHeights)
		{
			if (FMath::Abs(Height - CenterHeight) > MaxDeviation)
			{
				return false;
			}
		}
		return true;
	}
}
