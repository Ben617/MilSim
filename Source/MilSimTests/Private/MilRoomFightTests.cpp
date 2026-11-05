#include "Misc/AutomationTest.h"
#include "MilRoomFight.h"

#if WITH_DEV_AUTOMATION_TESTS

// KA-M9 (C5): Feuerwechsel beim Eintritt in einen besetzten Raum
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRoomFightExchangeTest, "MilSim.Core.RoomFight.Exchange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilRoomFightExchangeTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::RoomFight;
	FMilRoomFightParams P;
	TArray<FHit> DefenderHits, AttackerHits;

	// Grenzfaelle: ohne Angreifer oder ohne Verteidiger fliegt kein Schuss
	FRandomStream Random(1234);
	Exchange(0, 3, P, false, 1.f, 1.f, Random, DefenderHits, AttackerHits);
	TestEqual(TEXT("Keine Angreifer: keine Treffer"), DefenderHits.Num() + AttackerHits.Num(), 0);
	Exchange(3, 0, P, false, 1.f, 1.f, Random, DefenderHits, AttackerHits);
	TestEqual(TEXT("Keine Verteidiger: keine Treffer"), DefenderHits.Num() + AttackerHits.Num(), 0);

	// Sichere Treffer: jeder Verteidiger trifft, also erwidert keiner der Eintretenden
	P.DefenderHitChance = 1.f;
	P.AttackerHitChance = 1.f;
	Exchange(3, 2, P, false, 1.f, 1.f, Random, DefenderHits, AttackerHits);
	TestEqual(TEXT("Zwei Verteidiger treffen zweimal"), DefenderHits.Num(), 2);
	if (DefenderHits.Num() == 2)
	{
		// reihum, damit nicht beide Schuesse auf dem ersten Eintretenden landen
		TestEqual(TEXT("Erster Verteidiger nimmt den ersten Eintretenden"), DefenderHits[0].Victim, 0);
		TestEqual(TEXT("Zweiter Verteidiger nimmt den zweiten"), DefenderHits[1].Victim, 1);
	}
	TestEqual(TEXT("Nur der unverletzte Dritte erwidert"), AttackerHits.Num(), 1);
	if (AttackerHits.Num() == 1)
	{
		TestEqual(TEXT("Erwiderung kommt vom dritten Eintretenden"), AttackerHits[0].Shooter, 2);
	}

	// Verteidiger treffen nie: alle Eintretenden erwidern
	P.DefenderHitChance = 0.f;
	Exchange(3, 2, P, false, 1.f, 1.f, Random, DefenderHits, AttackerHits);
	TestEqual(TEXT("Kein Treffer der Verteidiger"), DefenderHits.Num(), 0);
	TestEqual(TEXT("Alle drei erwidern"), AttackerHits.Num(), 3);

	// Treffsicherheit: Faktor 0 trifft nicht, der Treppenfaktor hebt die Chance des Verteidigers
	P.DefenderHitChance = 0.5f;
	P.StairDefenderFactor = 2.f;
	Exchange(4, 4, P, false, 0.f, 0.f, Random, DefenderHits, AttackerHits);
	TestEqual(TEXT("Treffsicherheit 0: keine Treffer"), DefenderHits.Num() + AttackerHits.Num(), 0);
	int32 Door = 0, Stairs = 0;
	for (int32 Run = 0; Run < 200; ++Run)
	{
		FRandomStream A(Run), B(Run);
		Exchange(4, 4, P, false, 1.f, 1.f, A, DefenderHits, AttackerHits);
		Door += DefenderHits.Num();
		Exchange(4, 4, P, true, 1.f, 1.f, B, DefenderHits, AttackerHits);
		Stairs += DefenderHits.Num();
	}
	TestTrue(FString::Printf(TEXT("Treppe ist teurer als die Tuer (%d > %d Treffer)"), Stairs, Door), Stairs > Door);

	// Reproduzierbar: gleicher Strom, gleiches Ergebnis (Multiplayer-Grundsatz)
	FRandomStream First(99), Second(99);
	TArray<FHit> OtherDefenderHits, OtherAttackerHits;
	Exchange(4, 3, P, false, 1.f, 1.f, First, DefenderHits, AttackerHits);
	Exchange(4, 3, P, false, 1.f, 1.f, Second, OtherDefenderHits, OtherAttackerHits);
	TestEqual(TEXT("Gleicher Zufallsstrom, gleiche Trefferzahl"), OtherDefenderHits.Num(), DefenderHits.Num());
	return true;
}

#endif
