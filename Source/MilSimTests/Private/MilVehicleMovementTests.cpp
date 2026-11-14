#include "Misc/AutomationTest.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovement.h"
#include "MilVehicleStore.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kinematik, Kraftstoff, Laerm, Untergrund (P5-M4)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleKinematicsTest, "MilSim.Core.Vehicle.Kinematics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilVehicleKinematicsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::VehicleMovement;
	FMilVehicleMovementParams Params;
	Params.Acceleration = 300.f;
	Params.Deceleration = 700.f;
	Params.TurnRadius = 750.f;
	const float Dt = 1.f / 64.f;

	// Geradeaus: Beschleunigung begrenzt, Hoechstgeschwindigkeit nie ueberschritten, Ankunft mit Halt
	{
		FMilVehicleTransform T;
		FMilVehicleMotion M;
		M.Waypoints = { FVector(5000.f, 0.f, 0.f) };
		M.DesiredSpeed = 1000.f;
		float MaxSpeed = 0.f;
		bool bArrived = false;
		int32 Steps = 0;
		for (; Steps < 64 * 30 && !bArrived; ++Steps)
		{
			const FStepResult R = Step(T, M, Params, 1.f, true, Dt);
			MaxSpeed = FMath::Max(MaxSpeed, M.Speed);
			bArrived = R.bArrived || (M.Waypoints.IsEmpty() && M.Speed < 1.f);
			if (Steps == 63)
			{
				TestTrue(FString::Printf(TEXT("Nach 1 s ~300 cm/s (%.0f)"), M.Speed), FMath::IsNearlyEqual(M.Speed, 300.f, 6.f));
			}
		}
		TestTrue(TEXT("Angekommen"), bArrived || M.Waypoints.IsEmpty());
		TestTrue(FString::Printf(TEXT("Nie schneller als Soll (%.0f)"), MaxSpeed), MaxSpeed <= 1000.f + 0.1f);
		TestTrue(FString::Printf(TEXT("Am Ziel (%.0f cm)"), FVector::Dist2D(T.Location, FVector(5000, 0, 0))), FVector::Dist2D(T.Location, FVector(5000, 0, 0)) < ArriveRadius + 150.f);
		TestTrue(TEXT("Kein seitliches Gleiten"), FMath::Abs(T.Location.Y) < 1.f);
	}

	// Kurve: Gierrate <= v / Wenderadius
	{
		FMilVehicleTransform T;
		FMilVehicleMotion M;
		M.Waypoints = { FVector(0.f, 4000.f, 0.f) };
		M.DesiredSpeed = 1000.f;
		bool bWithin = true;
		for (int32 i = 0; i < 64 * 20; ++i)
		{
			const float YawBefore = T.Yaw;
			Step(T, M, Params, 1.f, true, Dt);
			const float YawRate = FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore, T.Yaw)) / Dt;
			// Geschwindigkeit nach dem Schritt ist hoechstens Accel*Dt hoeher als die fuer die Drehung verwendete
			bWithin &= YawRate <= FMath::RadiansToDegrees((M.Speed + Params.Acceleration * Dt) / Params.TurnRadius) + 0.01f;
		}
		TestTrue(TEXT("Gierrate begrenzt"), bWithin);
		TestTrue(FString::Printf(TEXT("Ziel seitlich erreicht (%.0f cm)"), FVector::Dist2D(T.Location, FVector(0, 4000, 0))), FVector::Dist2D(T.Location, FVector(0, 4000, 0)) < 600.f);
	}

	// Nicht fahrbereit: bremst und bleibt stehen; Untergrundfaktor begrenzt die Geschwindigkeit
	{
		FMilVehicleTransform T;
		FMilVehicleMotion M;
		M.Waypoints = { FVector(100000.f, 0.f, 0.f) };
		M.DesiredSpeed = 2000.f;
		for (int32 i = 0; i < 64 * 10; ++i) { Step(T, M, Params, 0.5f, true, Dt); }
		TestTrue(FString::Printf(TEXT("Untergrund 0,5: hoechstens 1000 (%.0f)"), M.Speed), M.Speed <= 1000.f + 0.1f && M.Speed > 900.f);
		for (int32 i = 0; i < 64 * 3; ++i) { Step(T, M, Params, 1.f, false, Dt); }
		TestTrue(TEXT("Ohne Fahrer: angehalten"), FMath::IsNearlyZero(M.Speed));
		const FVector Stopped = T.Location;
		Step(T, M, Params, 1.f, false, Dt);
		TestTrue(TEXT("Steht still"), T.Location.Equals(Stopped));
	}

	// Kraftstoff
	FMilVehicleFuelParams Fuel;
	Fuel.ConsumptionPerKm = 0.18f;
	Fuel.IdlePerHour = 2.f;
	FMilVehicleState State;
	State.Fuel = 50.f;
	State.bEngineOn = true;
	ConsumeFuel(State, Fuel, 100000.f, 2.f, 3600.f);
	TestTrue(FString::Printf(TEXT("1 km Schlamm (x2) + 1 h Leerlauf: 50 - 0,36 - 2 (%.3f)"), State.Fuel), FMath::IsNearlyEqual(State.Fuel, 47.64f, 0.001f));
	State.bEngineOn = false;
	ConsumeFuel(State, Fuel, 0.f, 1.f, 3600.f);
	TestTrue(TEXT("Motor aus: kein Leerlauf"), FMath::IsNearlyEqual(State.Fuel, 47.64f, 0.001f));
	ConsumeFuel(State, Fuel, 1.0e9f, 1.f, 0.f);
	TestEqual(TEXT("Leer, nicht negativ"), State.Fuel, 0.f);

	// Laerm
	FMilVehicleNoiseParams Noise;
	Noise.Stationary = 30000.f;
	Noise.Moving = 80000.f;
	TestEqual(TEXT("Motor aus: still"), NoiseRange(Noise, false, true, 1.f), 0.f);
	TestEqual(TEXT("Stand"), NoiseRange(Noise, true, false, 1.f), 30000.f);
	TestTrue(TEXT("Fahrt im Schlamm x1,3"), FMath::IsNearlyEqual(NoiseRange(Noise, true, true, 1.3f), 104000.f));

	// Untergrund
	UMilVehicleDefinition* Jeep = NewObject<UMilVehicleDefinition>();
	FMilSurfaceFactors Mud;
	Mud.Surface = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Mud"));
	Mud.SpeedFactor = 0.25f;
	Jeep->Surfaces = { Mud };
	TestEqual(TEXT("Schlamm 0,25"), FindSurfaceFactors(*Jeep, Mud.Surface).SpeedFactor, 0.25f);
	TestEqual(TEXT("Unbekannt neutral"), FindSurfaceFactors(*Jeep, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"))).SpeedFactor, 1.f);
	return true;
}

// Spieltest 2026-11-14: Ein Rad-Fahrzeug, dessen Ziel im eigenen Wendekreis liegt, kreiste endlos darum. Jetzt haelt es
// an, sobald es dem letzten Wegpunkt einige Sekunden nicht naeher kommt; ein erreichbares Ziel faehrt es weiter an.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleNoCirclingTest, "MilSim.Core.Vehicle.NoCircling",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilVehicleNoCirclingTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::VehicleMovement;
	FMilVehicleMovementParams Params;
	Params.Acceleration = 300.f;
	Params.Deceleration = 700.f;
	Params.TurnRadius = 750.f;
	const float Dt = 1.f / 64.f;
	FMilVehicleTransform T;
	FMilVehicleMotion M;
	M.Waypoints = { FVector(0.f, 400.f, 0.f) };	// 4 m links, mitten im Wendekreis (7,5 m)
	M.DesiredSpeed = 800.f;
	int32 Steps = 0;
	bool bArrived = false;
	for (; Steps < 64 * 60 && !bArrived; ++Steps)
	{
		bArrived = Step(T, M, Params, 1.f, true, Dt).bArrived;
	}
	TestTrue(FString::Printf(TEXT("haelt an statt zu kreisen (%.1f s)"), Steps * Dt), bArrived && Steps * Dt < 30.f);
	TestTrue(TEXT("steht"), FMath::Abs(M.Speed) < 1.f && M.Waypoints.IsEmpty());
	// erreichbares Ziel: wird wie bisher angefahren (keine vorzeitige Ankunft)
	FMilVehicleTransform T2;
	FMilVehicleMotion M2;
	M2.Waypoints = { FVector(6000.f, 3000.f, 0.f) };
	M2.DesiredSpeed = 800.f;
	bArrived = false;
	for (int32 i = 0; i < 64 * 60 && !bArrived; ++i)
	{
		bArrived = Step(T2, M2, Params, 1.f, true, Dt).bArrived || (M2.Waypoints.IsEmpty() && M2.Speed < 1.f);
	}
	TestTrue(FString::Printf(TEXT("erreichbares Ziel erreicht (%.0f cm)"), FVector::Dist2D(T2.Location, FVector(6000.f, 3000.f, 0.f))),
		bArrived && FVector::Dist2D(T2.Location, FVector(6000.f, 3000.f, 0.f)) < ArriveRadius + 150.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
