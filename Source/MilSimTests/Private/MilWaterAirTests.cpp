#include "Misc/AutomationTest.h"
#include "MilFlight.h"
#include "MilGridPath.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleStore.h"

#if WITH_DEV_AUTOMATION_TESTS

// Rasterwegsuche fuer Boote (P5-M6)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGridPathTest, "MilSim.Core.Vehicle.GridPath",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilGridPathTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::GridPath;
	// See 20 x 10, Mauer bei X = 10 von Y = 0..7 (Durchlass oben bei Y = 8, 9)
	auto Passable = [](const FIntPoint& C) { return C.X >= 0 && C.X < 20 && C.Y >= 0 && C.Y < 10 && !(C.X == 10 && C.Y <= 7); };
	TArray<FIntPoint> Cells;
	TestTrue(TEXT("Weg um die Mauer"), FindPath(FIntPoint(2, 2), FIntPoint(17, 2), Passable, 10000, Cells));
	TestTrue(TEXT("Start und Ziel"), Cells.Num() > 2 && Cells[0] == FIntPoint(2, 2) && Cells.Last() == FIntPoint(17, 2));
	bool bAllPassable = true, bThroughGap = false;
	for (const FIntPoint& C : Cells) { bAllPassable &= Passable(C); bThroughGap |= C.X == 10; }
	TestTrue(TEXT("Nur Wasserzellen"), bAllPassable);
	TestTrue(TEXT("Durch den Durchlass"), bThroughGap);
	const int32 Raw = Cells.Num();
	Smooth(Cells, Passable);
	TestTrue(FString::Printf(TEXT("Geglaettet (%d -> %d)"), Raw, Cells.Num()), Cells.Num() < Raw && Cells.Num() >= 3);
	for (int32 k = 1; k < Cells.Num(); ++k)
	{
		TestTrue(TEXT("Teilstrecken frei"), IsLineClear(Cells[k - 1], Cells[k], Passable));
	}
	TestFalse(TEXT("Gerade Linie durch die Mauer"), IsLineClear(FIntPoint(2, 2), FIntPoint(17, 2), Passable));
	TestTrue(TEXT("Gerade Linie frei"), IsLineClear(FIntPoint(2, 2), FIntPoint(8, 6), Passable));
	// Geschlossen: kein Weg
	auto Closed = [](const FIntPoint& C) { return C.X >= 0 && C.X < 20 && C.Y >= 0 && C.Y < 10 && C.X != 10; };
	TestFalse(TEXT("Abgetrennt: kein Weg"), FindPath(FIntPoint(2, 2), FIntPoint(17, 2), Closed, 10000, Cells));
	// Naechste Wasserzelle
	FIntPoint Nearest;
	TestTrue(TEXT("Naechste Wasserzelle"), FindNearestPassable(FIntPoint(-3, 4), 5, Passable, Nearest) && Nearest == FIntPoint(0, 4));
	TestFalse(TEXT("Zu weit"), FindNearestPassable(FIntPoint(-30, 4), 5, Passable, Nearest));
	return true;
}

// Flugmodell (P5-M7)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFlightTest, "MilSim.Core.Vehicle.Flight",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFlightTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Flight;
	FMilVehicleMovementParams Movement;
	Movement.Acceleration = 400.f;
	Movement.Deceleration = 500.f;
	FMilVehicleFlightParams Flight;
	Flight.CruiseAltitude = 3000.f;
	Flight.ClimbRate = 600.f;
	Flight.DescentRate = 400.f;
	Flight.YawRateDegrees = 45.f;
	const float Dt = 1.f / 64.f;

	FMilVehicleTransform T;
	FMilVehicleMotion M;
	M.Waypoints = { FVector(0.f, 20000.f, 0.f) }; // 90 Grad links -> erst drehen
	M.DesiredSpeed = 4000.f;
	bool bMovedLow = false, bTurnedOnSpot = false, bLanded = false;
	float MaxAltitude = 0.f, MaxYawRate = 0.f;
	int32 Steps = 0;
	for (; Steps < 64 * 120 && !bLanded; ++Steps)
	{
		const FVector Before = T.Location;
		const float YawBefore = T.Yaw;
		const FStepResult R = Step(T, M, Movement, Flight, true, 0.f, Dt);
		MaxAltitude = FMath::Max(MaxAltitude, M.Altitude);
		MaxYawRate = FMath::Max(MaxYawRate, FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore, T.Yaw)) / Dt);
		bMovedLow |= M.Altitude < Flight.CruiseAltitude * 0.5f - 1.f && FVector::Dist2D(Before, T.Location) > 0.01f && Steps < 64 * 5;
		bTurnedOnSpot |= FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore, T.Yaw)) > 0.f && FMath::Abs(M.Speed) < 1.f;
		bLanded = R.bLanded && Steps > 64 && M.Waypoints.IsEmpty();
	}
	TestFalse(TEXT("Unter Uebergangshoehe kein Vorwaertsflug"), bMovedLow);
	TestTrue(FString::Printf(TEXT("Reiseflughoehe erreicht (%.0f)"), MaxAltitude), FMath::IsNearlyEqual(MaxAltitude, 3000.f, 1.f));
	TestTrue(TEXT("Dreht auf der Stelle"), bTurnedOnSpot);
	TestTrue(FString::Printf(TEXT("Gierrate begrenzt (%.1f)"), MaxYawRate), MaxYawRate <= 45.01f);
	TestTrue(FString::Printf(TEXT("Gelandet (nach %d Schritten)"), Steps), bLanded);
	TestTrue(FString::Printf(TEXT("Am Ziel (%.0f cm)"), FVector::Dist2D(T.Location, FVector(0, 20000, 0))), FVector::Dist2D(T.Location, FVector(0, 20000, 0)) < 400.f);
	TestTrue(TEXT("Am Boden: Hoehe 0"), M.Altitude == 0.f && !M.bAirborne && FMath::IsNearlyZero(T.Location.Z));

	// Notlandung: kein Pilot in der Luft -> sinkt an Ort und Stelle
	FMilVehicleTransform T2;
	FMilVehicleMotion M2;
	M2.Altitude = 2000.f;
	M2.bAirborne = true;
	M2.Waypoints = { FVector(50000.f, 0.f, 0.f) };
	M2.DesiredSpeed = 4000.f;
	Step(T2, M2, Movement, Flight, false, 0.f, 1.f);
	TestTrue(FString::Printf(TEXT("Notlandung: sinkt schnell (%.0f)"), M2.Altitude), M2.Altitude <= 2000.f - 799.f);
	TestTrue(TEXT("Notlandung: kein Vorwaertsflug"), FVector::Dist2D(T2.Location, FVector::ZeroVector) < 1.f);
	for (int32 i = 0; i < 64 * 10; ++i) { Step(T2, M2, Movement, Flight, false, 0.f, Dt); }
	TestFalse(TEXT("Notlandung: am Boden"), M2.bAirborne);

	// Landeplatz
	TestTrue(TEXT("Eben"), IsLandingZoneValid({ 10.f, 5.f, -20.f, 0.f }, 0.f, 100.f));
	TestFalse(TEXT("Hindernis (Kiste 1,2 m)"), IsLandingZoneValid({ 10.f, 120.f, 0.f }, 0.f, 100.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
