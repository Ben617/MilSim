#include "Misc/AutomationTest.h"
#include "MilMorale.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMoraleTest, "MilSim.Core.Morale.SuppressionAndMorale",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilMoraleTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Morale;
	FMilMoraleParams P;
	P.NearMissSuppression = 0.2f;
	P.NearMissRadius = 200.f;
	P.SuppressionDecayPerSecond = 0.25f;
	P.SuppressionDecayDelay = 1.f;
	P.MoraleRecoveryPerSecond = 0.1f;
	P.RecoverBelowSuppression = 0.2f;
	P.ProneSuppression = 0.6f;
	P.StandUpSuppression = 0.25f;
	P.BrokenMorale = 0.25f;
	P.RallyMorale = 0.5f;

	// Beinahetreffer: linear mit dem Abstand, ausserhalb des Radius keine Wirkung
	FMilUnitMorale M;
	ApplyNearMiss(M, P, 0.f);
	TestTrue(TEXT("Direkt am Koerper: volle Unterdrueckung"), FMath::IsNearlyEqual(M.Suppression, 0.2f, 0.001f));
	ApplyNearMiss(M, P, 100.f);
	TestTrue(TEXT("Halber Radius: halbe Wirkung"), FMath::IsNearlyEqual(M.Suppression, 0.3f, 0.001f));
	ApplyNearMiss(M, P, 250.f);
	TestTrue(TEXT("Ausserhalb: keine Wirkung"), FMath::IsNearlyEqual(M.Suppression, 0.3f, 0.001f));
	TestEqual(TEXT("Zeit seit Beschuss zurueckgesetzt"), M.TimeSinceSuppressed, 0.f);

	// Abbau erst nach der Verzoegerung
	FTickResult R = Tick(M, P, 0.9f);
	TestTrue(TEXT("Innerhalb der Verzoegerung kein Abbau"), FMath::IsNearlyEqual(M.Suppression, 0.3f, 0.001f));
	R = Tick(M, P, 0.4f); // Verzoegerung ueberschritten: Abbau 0,25/s fuer den ganzen Schritt
	TestTrue(TEXT("Danach Abbau 0,25/s"), FMath::IsNearlyEqual(M.Suppression, 0.2f, 0.001f));

	// Hinwerfen ab 0,6, Aufstehen erst unter 0,25 (Hysterese)
	for (int32 i = 0; i < 3; ++i) { ApplyNearMiss(M, P, 0.f); }
	R = Tick(M, P, 0.05f);
	TestTrue(TEXT("Hinwerfen bei Unterdrueckung >= 0,6"), R.bGoProne && M.bSuppressedProne);
	R = Tick(M, P, 0.05f);
	TestFalse(TEXT("Nur einmal hinwerfen"), R.bGoProne);
	M.Suppression = 0.3f;
	R = Tick(M, P, 0.f);
	TestFalse(TEXT("Bei 0,3 noch liegen bleiben"), R.bStandUp);
	M.Suppression = 0.2f;
	R = Tick(M, P, 0.f);
	TestTrue(TEXT("Unter 0,25 aufstehen"), R.bStandUp && !M.bSuppressedProne);

	// Moral: Verlust, Bruch, Erholung nur ohne Unterdrueckung, Sammeln ab 0,5
	FMilUnitMorale N;
	ApplyMoraleLoss(N, 0.8f);
	R = Tick(N, P, 0.f);
	TestTrue(TEXT("Moral 0,2 < 0,25 -> gebrochen"), R.bBroke && N.bBroken);
	N.Suppression = 0.5f;
	N.TimeSinceSuppressed = 0.f;
	Tick(N, P, 0.5f);
	TestTrue(TEXT("Keine Erholung unter Unterdrueckung"), FMath::IsNearlyEqual(N.Morale, 0.2f, 0.001f));
	N.Suppression = 0.f;
	Tick(N, P, 2.f);
	TestTrue(TEXT("Erholung 0,1/s"), FMath::IsNearlyEqual(N.Morale, 0.4f, 0.001f));
	TestTrue(TEXT("Bei 0,4 noch gebrochen"), N.bBroken);
	R = Tick(N, P, 1.5f);
	TestTrue(TEXT("Ab 0,5 gesammelt"), R.bRallied && !N.bBroken);
	ApplyMoraleLoss(N, 5.f);
	TestEqual(TEXT("Moral nicht unter 0"), N.Morale, 0.f);

	// Wirkungen und Einsatzbereitschaft
	FMilUnitMorale S;
	S.Suppression = 0.5f;
	TestTrue(TEXT("Streuung x2 bei 0,5 (Faktor 2)"), FMath::IsNearlyEqual(DispersionMultiplier(S, P), 2.f));
	TestTrue(TEXT("Tempo x0,75 bei 0,5 (Faktor 0,5)"), FMath::IsNearlyEqual(SpeedMultiplier(S, P), 0.75f));
	TestTrue(TEXT("Einsatzbereitschaft voll"), FMath::IsNearlyEqual(Readiness(1.f, 1.f, 1.f), 1.f));
	TestTrue(TEXT("Einsatzbereitschaft ohne Munition halbiert"), FMath::IsNearlyEqual(Readiness(1.f, 0.f, 1.f), 0.5f));
	TestTrue(TEXT("Einsatzbereitschaft: Staerke x Moral"), FMath::IsNearlyEqual(Readiness(0.5f, 1.f, 0.5f), 0.25f));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
