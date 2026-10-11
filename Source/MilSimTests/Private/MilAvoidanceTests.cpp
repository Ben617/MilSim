#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilMovement.h"
#include "MilSpatialGrid.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationRouteTest, "MilSim.Core.Avoidance.FormationRoute",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationRouteTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Movement;
	TArray<FMilUnitTransform> T; T.SetNum(2);
	TArray<FMilUnitMovement> M; M.SetNum(2);
	TArray<FMilUnitOrderState> O; O.SetNum(2);
	TArray<FMilUnitPath> P; P.SetNum(2);
	TArray<FMilUnitStats> S; S.SetNum(2);
	TArray<int32> Finished, Settled;

	// Folger (1) laeuft einen Umweg: Pfadschritt bewegt ihn, das Ende ist keine "Ankunft"
	O[1].State = MilSimTags::UnitState_Moving;
	P[1].Waypoints = { FVector(0, 100, 0) };
	P[1].bFormationRoute = true;
	M[1].DesiredSpeed = 1000.f;
	T[1].Location = FVector(0, 0, 0);

	// Waehrend des Umwegs: Formationsfolge ueberspringt ihn
	const TArray<FFollowEntry> Entries = { { 1, 0, FVector2D(-300, 0) } };
	FollowStep(T, M, O, P, S, Entries, 0.05f, FFollowParams(), Settled);
	TestTrue(TEXT("Folgeschritt laesst Einheit auf Umweg in Ruhe"), T[1].Location.Equals(FVector::ZeroVector));

	Step(T, M, O, P, 1.f, FStepParams(), Finished);
	TestTrue(TEXT("Umweg abgelaufen"), T[1].Location.Equals(FVector(0, 100, 0), 0.01));
	TestEqual(TEXT("Umweg-Ende nicht als Ankunft gemeldet"), Finished.Num(), 0);
	TestEqual(TEXT("Zustand bleibt in Bewegung"), O[1].State, MilSimTags::UnitState_Moving.GetTag());
	TestFalse(TEXT("Kennzeichen zurueckgesetzt"), P[1].bFormationRoute);

	// Platzkorrektur: Sollplatz um 200 cm verschoben (z. B. aus einer Mauer)
	T[1].Location = FVector(-300, 200, 0);
	const TArray<FVector> Corrections = { FVector(0, 200, 0) };
	O[1].State = MilSimTags::UnitState_Moving;
	FollowStep(T, M, O, P, S, Entries, 0.05f, FFollowParams(), Settled, {}, Corrections);
	TestEqual(TEXT("Korrigierter Platz gilt als eingenommen"), Settled.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSeparationTest, "MilSim.Core.Avoidance.Separation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSeparationTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Movement;
	TArray<FMilUnitTransform> T; T.SetNum(4);
	T[0].Location = FVector(0, 0, 0);
	T[1].Location = FVector(50, 0, 0);		// ueberlappt mit 0 (Radien 40+40)
	T[2].Location = FVector(1000, 0, 0);
	T[3].Location = FVector(1030, 0, 0);	// ueberlappt mit 2; 2 ist fest (gefallen)
	const TArray<float> Radii = { 40, 40, 40, 40 };
	const TArray<uint8> Mobile = { 1, 1, 0, 1 };
	TArray<FVector> Positions;
	for (const FMilUnitTransform& X : T) { Positions.Add(X.Location); }
	FMilSpatialGrid Grid(500.f);
	Grid.Rebuild(Positions);

	TArray<int32> Moved;
	ResolveSeparation(T, Radii, Mobile, Grid, 50.f, Moved);
	TestTrue(FString::Printf(TEXT("Beide beweglichen getrennt (%.1f cm)"), FVector::Dist(T[0].Location, T[1].Location)),
		FMath::IsNearlyEqual(FVector::Dist(T[0].Location, T[1].Location), 80.0, 0.01));
	TestTrue(TEXT("Je halbe Ueberlappung"), T[0].Location.Equals(FVector(-15, 0, 0), 0.01) && T[1].Location.Equals(FVector(65, 0, 0), 0.01));
	TestTrue(TEXT("Feste Einheit bleibt"), T[2].Location.Equals(FVector(1000, 0, 0)));
	TestTrue(TEXT("Bewegliche weicht der festen voll aus"), T[3].Location.Equals(FVector(1080, 0, 0), 0.01));
	TestEqual(TEXT("Bewegte Einheiten gemeldet"), Moved, TArray<int32>({ 0, 1, 3 }));

	// Ohne feste Hindernisse: Gefallene werden ignoriert
	TArray<FMilUnitTransform> C; C.SetNum(2);
	C[0].Location = FVector(0, 0, 0);
	C[1].Location = FVector(30, 0, 0);
	FMilSpatialGrid Grid3(500.f);
	Grid3.Rebuild({ C[0].Location, C[1].Location });
	TArray<int32> MovedC;
	ResolveSeparation(C, { 40, 40 }, { 0, 1 }, Grid3, 50.f, MovedC, false);
	TestTrue(TEXT("Gefallener blockiert nicht"), MovedC.IsEmpty() && C[1].Location.Equals(FVector(30, 0, 0)));

	// Laufende Einheit weicht einer stehenden seitlich aus (statt im Pulk festzustecken)
	TArray<FMilUnitTransform> D; D.SetNum(2);
	D[0].Location = FVector(0, 0, 0);		// steht
	D[1].Location = FVector(-50, 0, 0);		// laeuft nach +X direkt auf 0 zu
	FMilSpatialGrid Grid4(500.f);
	Grid4.Rebuild({ D[0].Location, D[1].Location });
	TArray<int32> MovedD;
	ResolveSeparation(D, { 40, 40 }, { 1, 1 }, Grid4, 50.f, MovedD, true, { FVector::ZeroVector, FVector(300, 0, 0) });
	TestTrue(TEXT("Stehende Einheit bleibt"), D[0].Location.Equals(FVector::ZeroVector));
	TestTrue(FString::Printf(TEXT("Laufende weicht quer aus (%s)"), *D[1].Location.ToCompactString()), FMath::IsNearlyEqual(D[1].Location.X, -50.0, 0.01) && FMath::Abs(D[1].Location.Y) > 1.0);

	// Identische Position: deterministische Trennrichtung
	TArray<FMilUnitTransform> A; A.SetNum(2);
	TArray<FMilUnitTransform> B; B.SetNum(2);
	FMilSpatialGrid Grid2(500.f);
	Grid2.Rebuild({ FVector::ZeroVector, FVector::ZeroVector });
	TArray<int32> MovedA, MovedB;
	ResolveSeparation(A, { 40, 40 }, { 1, 1 }, Grid2, 50.f, MovedA);
	ResolveSeparation(B, { 40, 40 }, { 1, 1 }, Grid2, 50.f, MovedB);
	TestTrue(TEXT("Gleiche Lage wird getrennt"), FVector::Dist(A[0].Location, A[1].Location) > 79.f);
	TestTrue(TEXT("Reproduzierbar"), A[0].Location.Equals(B[0].Location, 0.f) && A[1].Location.Equals(B[1].Location, 0.f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
