#include "Misc/AutomationTest.h"
#include "MilCloseCombat.h"
#include "MilExperience.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel Nahkampf und Erfahrung (N-M1 ... N-M5): Erfahrungsstufen, Handgranatenwirkung, Nahkampfaufloesung
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCloseCombatCoreTest, "MilSim.Core.CloseCombat.Basics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilCloseCombatCoreTest::RunTest(const FString& Parameters)
{
	// Erfahrung: Stufe aus Punkten, Aufstieg, Faktoren
	TArray<FMilExperienceLevel> Levels;
	const float Thresholds[] = { 0.f, 10.f, 30.f, 70.f, 150.f };
	const float Dispersion[] = { 1.4f, 1.f, 0.85f, 0.7f, 0.6f };
	for (int32 k = 0; k < 5; ++k)
	{
		FMilExperienceLevel& Level = Levels.AddDefaulted_GetRef();
		Level.Threshold = Thresholds[k];
		Level.Factors.Dispersion = Dispersion[k];
	}
	TestEqual(TEXT("0 Punkte -> Rekrut"), MilSim::Experience::LevelForPoints(Levels, 0.f), 0);
	TestEqual(TEXT("29 Punkte -> Regulaer"), MilSim::Experience::LevelForPoints(Levels, 29.f), 1);
	TestEqual(TEXT("150 Punkte -> Elite"), MilSim::Experience::LevelForPoints(Levels, 500.f), 4);
	FMilUnitExperience Unit;
	MilSim::Experience::SetLevel(Unit, Levels, 1);
	TestTrue(TEXT("Regulaer: Punkte = Schwelle, Faktor 1,0"), Unit.Level == 1 && Unit.Points == 10.f && Unit.Factors.Dispersion == 1.f);
	TestFalse(TEXT("+15 Punkte: kein Aufstieg"), MilSim::Experience::AddPoints(Unit, Levels, 15.f));
	TestTrue(TEXT("+5 Punkte: Aufstieg auf Erfahren"), MilSim::Experience::AddPoints(Unit, Levels, 5.f) && Unit.Level == 2 && Unit.Factors.Dispersion == 0.85f);
	FMilUnitExperience NoDefinition;
	MilSim::Experience::SetLevel(NoDefinition, {}, 3);
	TestTrue(TEXT("Ohne Stufen: Faktoren 1,0"), NoDefinition.Level == INDEX_NONE && NoDefinition.Factors.Reaction == 1.f);

	// Handgranate: voll bis 3 m, linear bis 10 m, Deckung/liegend halbieren
	FMilGrenadeParams Grenade;
	TestEqual(TEXT("2 m: voller Schaden"), MilSim::CloseCombat::GrenadeDamage(Grenade, 200.f, false, false), Grenade.Damage);
	TestTrue(TEXT("6,5 m: halber Schaden"), FMath::IsNearlyEqual(MilSim::CloseCombat::GrenadeDamage(Grenade, 650.f, false, false), Grenade.Damage * 0.5f, 0.1f));
	TestEqual(TEXT("11 m: kein Schaden"), MilSim::CloseCombat::GrenadeDamage(Grenade, 1100.f, false, false), 0.f);
	TestTrue(TEXT("Deckung und liegend: ein Viertel"), FMath::IsNearlyEqual(MilSim::CloseCombat::GrenadeDamage(Grenade, 200.f, true, true), Grenade.Damage * 0.25f, 0.1f));
	TestTrue(TEXT("Unterdrueckung nimmt ab"), MilSim::CloseCombat::GrenadeSuppression(Grenade, 100.f) > MilSim::CloseCombat::GrenadeSuppression(Grenade, 900.f));

	// Nahkampf: Staerke, Flanke, reproduzierbare Aufloesung, Staerkere gewinnen meist
	FMilCloseCombatParams Close;
	const float Veteran = MilSim::CloseCombat::Strength(1.3f, 1.f, 0.f, 1.f);
	const float Suppressed = MilSim::CloseCombat::Strength(0.7f, 0.8f, 0.8f, Close.ProneFactor);
	TestTrue(TEXT("Veteran staerker als unterdrueckter liegender Rekrut"), Veteran > 3.f * Suppressed);
	TestTrue(TEXT("Flanke: Angriff von hinten"), MilSim::CloseCombat::IsFlank(Close, 0.f, FVector::ZeroVector, FVector(-300.f, 0.f, 0.f)));
	TestFalse(TEXT("Keine Flanke: Angriff von vorn"), MilSim::CloseCombat::IsFlank(Close, 0.f, FVector::ZeroVector, FVector(300.f, 50.f, 0.f)));
	TestEqual(TEXT("Flanke und Ueberzahl"), MilSim::CloseCombat::AttackerStrength(Close, 1.f, true, 3), 1.5f * 2.f);
	FRandomStream A(1234), B(1234);
	TestTrue(TEXT("Gleicher Startwert -> gleicher Ausgang"), MilSim::CloseCombat::Resolve(1.f, 1.f, A) == MilSim::CloseCombat::Resolve(1.f, 1.f, B));
	FRandomStream Random(42);
	int32 Wins = 0, Losses = 0;
	for (int32 k = 0; k < 1000; ++k)
	{
		const EMilCloseCombatOutcome Outcome = MilSim::CloseCombat::Resolve(Veteran, Suppressed, Random);
		Wins += Outcome == EMilCloseCombatOutcome::DefenderDown || Outcome == EMilCloseCombatOutcome::BothWounded ? 1 : 0;
		Losses += Outcome == EMilCloseCombatOutcome::AttackerDown ? 1 : 0;
	}
	TestTrue(FString::Printf(TEXT("Veteran gewinnt ueberwiegend (%d von 1000, %d verloren)"), Wins, Losses), Wins > 750 && Losses < 150);
	return true;
}

#endif
