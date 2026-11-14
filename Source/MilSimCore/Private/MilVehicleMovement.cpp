#include "MilVehicleMovement.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleStore.h"

namespace MilSim::VehicleMovement
{
	FStepResult Step(FMilVehicleTransform& Transform, FMilVehicleMotion& Motion, const FMilVehicleMovementParams& Params,
		float SpeedFactor, bool bCanDrive, float DeltaSeconds)
	{
		FStepResult Result;
		const bool bHasPath = Motion.Waypoints.IsValidIndex(Motion.NextWaypoint);
		float TargetSpeed = 0.f;
		float DesiredYaw = Transform.Yaw;
		bool bSteering = false;
		if (bCanDrive && bHasPath)
		{
			// Wegpunkte weiterschalten (nicht den letzten)
			while (Motion.NextWaypoint < Motion.Waypoints.Num() - 1
				&& FVector::Dist2D(Transform.Location, Motion.Waypoints[Motion.NextWaypoint]) <= FMath::Max(WaypointRadius, FMath::Abs(Motion.Speed) * 0.5f))
			{
				++Motion.NextWaypoint;
			}
			const FVector Target = Motion.Waypoints[Motion.NextWaypoint];
			const FVector ToTarget = (Target - Transform.Location) * FVector(1.f, 1.f, 0.f);
			const bool bLast = Motion.NextWaypoint == Motion.Waypoints.Num() - 1;
			const float DistanceToTarget = static_cast<float>(ToTarget.Size());
			// Annaeherung an den letzten Wegpunkt beobachten (vorher zuruecksetzen)
			if (!bLast)
			{
				Motion.ClosestToGoal = TNumericLimits<float>::Max();
				Motion.StallSeconds = 0.f;
			}
			else if (DistanceToTarget < Motion.ClosestToGoal - StallProgress)
			{
				Motion.ClosestToGoal = DistanceToTarget;
				Motion.StallSeconds = 0.f;
			}
			else if (FMath::Abs(Motion.Speed) > 50.f && DistanceToTarget <= FMath::Max(3.f * Params.TurnRadius, 1500.f))
			{
				Motion.StallSeconds += DeltaSeconds;	// nur in Fahrt und nahe am Ziel (Wenden, Warten in der Kolonne, Umwege zaehlen nicht)
			}
			const bool bStalled = bLast && Motion.StallSeconds >= StallSeconds;
			if (bLast && (DistanceToTarget <= ArriveRadius || bStalled))
			{
				// erreicht bzw. kommt nicht naeher heran (Ziel im Wendekreis oder hinter einem Hindernis): anhalten
				Motion.Waypoints.Reset();
				Motion.NextWaypoint = 0;
				Motion.ClosestToGoal = TNumericLimits<float>::Max();
				Motion.StallSeconds = 0.f;
				Result.bArrived = FMath::Abs(Motion.Speed) < 50.f || bStalled;
				if (bStalled)
				{
					Motion.Speed = 0.f;
				}
			}
			else
			{
				DesiredYaw = ToTarget.Rotation().Yaw;
				bSteering = true;
				const float HeadingError = FMath::Abs(FMath::FindDeltaAngleDegrees(Transform.Yaw, DesiredYaw));
				// In Kurven langsamer (mindestens 25 %), vor dem Ziel abbremsen (Bremsweg v^2 / 2a)
				const float CurveFactor = FMath::Clamp(FMath::Cos(FMath::DegreesToRadians(FMath::Min(HeadingError, 89.f))), 0.25f, 1.f);
				TargetSpeed = FMath::Max(0.f, Motion.DesiredSpeed) * FMath::Clamp(SpeedFactor, 0.f, 1.f) * CurveFactor;
				// Kette (Z-M3): bei grosser Abweichung zuerst auf der Stelle wenden
				if (Params.bTracked && HeadingError > Params.PivotHeadingDegrees)
				{
					TargetSpeed = 0.f;
				}
				if (bLast)
				{
					const float BrakeSpeed = FMath::Sqrt(2.f * Params.Deceleration * FMath::Max(0.f, DistanceToTarget - ArriveRadius * 0.5f));
					TargetSpeed = FMath::Min(TargetSpeed, FMath::Max(BrakeSpeed, 100.f));
				}
			}
		}
		// Geschwindigkeit anpassen
		const float Rate = TargetSpeed > Motion.Speed ? Params.Acceleration : Params.Deceleration;
		Motion.Speed = FMath::FInterpConstantTo(Motion.Speed, TargetSpeed, DeltaSeconds, Rate);
		if (!bHasPath && !bCanDrive && Motion.Speed < 1.f)
		{
			Motion.Speed = 0.f;
		}
		// Drehen: Gierrate = v / Wenderadius (nur in Fahrt, kein Drehen auf der Stelle)
		float MaxYawRate = FMath::RadiansToDegrees(FMath::Abs(Motion.Speed) / FMath::Max(1.f, Params.TurnRadius));
		if (Params.bTracked && bSteering)
		{
			MaxYawRate = FMath::Max(MaxYawRate, Params.PivotYawRateDegrees); // Kette: Drehen auf der Stelle
		}
		const float Delta = FMath::FindDeltaAngleDegrees(Transform.Yaw, DesiredYaw);
		Transform.Yaw = FRotator::NormalizeAxis(Transform.Yaw + FMath::Clamp(Delta, -MaxYawRate * DeltaSeconds, MaxYawRate * DeltaSeconds));
		// Vorwaerts in Blickrichtung
		const FVector Forward = FRotator(0.f, Transform.Yaw, 0.f).Vector();
		const float Distance = Motion.Speed * DeltaSeconds;
		Transform.Location += Forward * Distance;
		Result.Distance = FMath::Abs(Distance);
		return Result;
	}

	void ConsumeFuel(FMilVehicleState& State, const FMilVehicleFuelParams& Params, float DistanceCm, float FuelFactor, float DeltaSeconds)
	{
		float Liters = DistanceCm / 100000.f * Params.ConsumptionPerKm * FMath::Max(0.f, FuelFactor);
		if (State.bEngineOn)
		{
			Liters += Params.IdlePerHour * DeltaSeconds / 3600.f;
		}
		State.Fuel = FMath::Max(0.f, State.Fuel - Liters);
	}

	float NoiseRange(const FMilVehicleNoiseParams& Params, bool bEngineOn, bool bMoving, float NoiseFactor)
	{
		if (!bEngineOn)
		{
			return 0.f;
		}
		return (bMoving ? Params.Moving : Params.Stationary) * FMath::Max(0.f, NoiseFactor);
	}

	FMilSurfaceFactors FindSurfaceFactors(const UMilVehicleDefinition& Definition, const FGameplayTag& Surface)
	{
		for (const FMilSurfaceFactors& Factors : Definition.Surfaces)
		{
			if (Factors.Surface == Surface)
			{
				return Factors;
			}
		}
		FMilSurfaceFactors Neutral;
		Neutral.Surface = Surface;
		// Schnee (A-M1) ohne eigenen Eintrag: Rad 0,4, Kette 0,7, hoeherer Verbrauch
		static const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"), false);
		if (Snow.IsValid() && Surface == Snow)
		{
			Neutral.SpeedFactor = Definition.Movement.bTracked ? 0.7f : 0.4f;
			Neutral.FuelFactor = 1.5f;
		}
		return Neutral;
	}
}
