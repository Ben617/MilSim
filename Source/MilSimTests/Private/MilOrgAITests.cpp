#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilOrgAI.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgAIDecisionTest, "MilSim.Core.OrgAI.Decisions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgAIDecisionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::OrgAI;
	FMilOrgAIParams Params;
	Params.EngagePosture = MilSimTags::Posture_Prone;
	Params.WithdrawLossFraction = 0.5f;
	Params.WithdrawDistance = 1000.f;
	Params.DisengageSeconds = 3.f;

	FMilOrgAIMemory Memory;
	FMilOrgAIPerception P;
	P.InitialUnits = 10;
	P.ActiveUnits = 10;
	P.OwnCentroid = FVector(0, 0, 0);
	P.EnemyCentroid = FVector(5000, 0, 0);

	// Ohne Kontakt: nichts tun
	TestFalse(TEXT("Halten ohne Kontakt: keine Befehle"), Decide(Memory, P, Params, 1.f).HasAny());
	TestTrue(TEXT("Zustand Halten"), Memory.State == EMilOrgAIState::Hold);

	// Kontakt: Gefecht, Gefechtshaltung, Feuer frei
	P.bContact = true;
	FMilOrgAIActions A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Kontakt -> Gefecht"), Memory.State == EMilOrgAIState::Engage);
	TestTrue(TEXT("Gefechtshaltung"), A.bSetPosture && A.Posture == MilSimTags::Posture_Prone.GetTag());
	TestTrue(TEXT("Feuer frei"), A.bSetROE && A.ROE == MilSimTags::ROE_FireAtWill.GetTag());
	TestFalse(TEXT("Keine Wiederholung im Gefecht"), Decide(Memory, P, Params, 1.f).HasAny());

	// Verluste unter Schwelle: bleiben
	P.ActiveUnits = 6;
	TestFalse(TEXT("40 % Verluste: weiter im Gefecht"), Decide(Memory, P, Params, 1.f).HasAny());

	// Verluste ab Schwelle: ausweichen, vom Gegner weg
	P.ActiveUnits = 5;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("50 % Verluste -> Ausweichen"), Memory.State == EMilOrgAIState::Withdraw);
	TestTrue(TEXT("Schnell bewegen"), A.bMove && A.bMoveFast);
	TestTrue(TEXT("Weg vom Gegner (-X)"), A.MoveTarget.Equals(FVector(-1000, 0, 0), 0.1));
	TestTrue(TEXT("Aufstehen zum Ausweichen"), A.bSetPosture && A.Posture == MilSimTags::Posture_Standing.GetTag());

	// Unterwegs: nichts; angekommen: halten in Gefechtshaltung
	P.bMoving = true;
	TestFalse(TEXT("Waehrend des Ausweichens keine neuen Befehle"), Decide(Memory, P, Params, 1.f).HasAny());
	P.bMoving = false;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Angekommen -> Halten"), Memory.State == EMilOrgAIState::Hold);
	TestTrue(TEXT("Neue Stellung in Gefechtshaltung"), A.bSetPosture && A.Posture == MilSimTags::Posture_Prone.GetTag());

	// Erneuter Kontakt: Gefecht, aber kein zweites Ausweichen
	Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Wieder Gefecht"), Memory.State == EMilOrgAIState::Engage);
	P.ActiveUnits = 2;
	TestFalse(TEXT("Nur einmal ausweichen"), Decide(Memory, P, Params, 1.f).bMove);

	// Kontakt verloren: nach DisengageSeconds zurueck zu Halten
	P.bContact = false;
	TestFalse(TEXT("Kurz ohne Kontakt: noch Gefecht"), Decide(Memory, P, Params, 2.f).HasAny());
	A = Decide(Memory, P, Params, 2.f);
	TestTrue(TEXT("Nach 4 s ohne Kontakt -> Halten"), Memory.State == EMilOrgAIState::Hold);
	TestTrue(TEXT("Aufstehen"), A.bSetPosture && A.Posture == MilSimTags::Posture_Standing.GetTag());

	// Verband vernichtet: keine Entscheidung
	P.ActiveUnits = 0;
	P.bContact = true;
	TestFalse(TEXT("Ohne aktive Einheiten keine Befehle"), Decide(Memory, P, Params, 1.f).HasAny());
	return true;
}

// Ausbau P4-M8: Angriff bei Ueberlegenheit, Abbruch bei Unterlegenheit, Unterstuetzung, Patrouille
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgAIDecisionP4Test, "MilSim.Core.OrgAI.DecisionsP4",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgAIDecisionP4Test::RunTest(const FString& Parameters)
{
	using namespace MilSim::OrgAI;
	FMilOrgAIParams Params;
	Params.AttackStrengthRatio = 2.f;
	Params.WithdrawLossFraction = 0.5f;
	Params.DisengageSeconds = 3.f;
	Params.bPatrol = true;
	Params.PatrolRadius = 1000.f;

	FMilOrgAIPerception P;
	P.InitialUnits = 10;
	P.ActiveUnits = 10;
	P.OwnCentroid = FVector(100, 200, 0);
	P.EnemyCentroid = FVector(5000, 0, 0);

	// Patrouille: ohne Kontakt reihum vier Punkte um den Ausgangsort, nur wenn nicht unterwegs
	{
		FMilOrgAIMemory Memory;
		FMilOrgAIActions A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Patrouille"), Memory.State == EMilOrgAIState::Patrol);
		TestTrue(TEXT("Marschauftrag"), A.bOrder && A.OrderType == MilSimTags::Command_Move.GetTag());
		TestTrue(TEXT("Erster Punkt Nord"), A.OrderTarget.Equals(FVector(1100, 200, 0), 0.1));
		P.bMoving = true;
		TestFalse(TEXT("Unterwegs: keine neuen Befehle"), Decide(Memory, P, Params, 1.f).HasAny());
		P.bMoving = false;
		P.OwnCentroid = FVector(1100, 200, 0); // Ausgangsort bleibt der erste Ort
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Zweiter Punkt Ost"), A.bOrder && A.OrderTarget.Equals(FVector(100, 1200, 0), 0.1));
		Decide(Memory, P, Params, 1.f);
		Decide(Memory, P, Params, 1.f);
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Nach vier Punkten wieder Nord"), A.bOrder && A.OrderTarget.Equals(FVector(1100, 200, 0), 0.1));
		P.OwnCentroid = FVector(100, 200, 0);

		// Kontakt mit ueberlegenem Gegner (10 eigene, 6 erkannt): Gefecht aus der Stellung
		P.bContact = true;
		P.KnownEnemies = 6;
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Unterlegen -> Gefecht (Verteidigung)"), Memory.State == EMilOrgAIState::Engage);
		TestFalse(TEXT("Kein Angriffsauftrag"), A.bOrder);
		TestTrue(TEXT("Gefechtshaltung"), A.bSetPosture);

		// Gegner geschwaecht (3 erkannt): Angriff
		P.KnownEnemies = 3;
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Ueberlegen -> Angriff"), Memory.State == EMilOrgAIState::Attack);
		TestTrue(TEXT("Angriffsauftrag auf den Gegner"), A.bOrder && A.OrderType == MilSimTags::Command_Assault.GetTag()
			&& A.OrderTarget.Equals(P.EnemyCentroid, 0.1));
		TestFalse(TEXT("Im Angriff keine Wiederholung"), Decide(Memory, P, Params, 1.f).HasAny());

		// Gegnerverstaerkung (12 erkannt): Angriff einstellen, halten, Gefechtshaltung
		P.KnownEnemies = 12;
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Unterlegen im Angriff -> Gefecht"), Memory.State == EMilOrgAIState::Engage);
		TestTrue(TEXT("Halteauftrag"), A.bOrder && A.OrderType == MilSimTags::Command_Hold.GetTag() && A.bSetPosture);

		// Wieder ueberlegen, dann hohe Verluste im Angriff: ausweichen
		P.KnownEnemies = 2;
		Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Erneut Angriff"), Memory.State == EMilOrgAIState::Attack);
		P.ActiveUnits = 5;
		P.KnownEnemies = 1;
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Verluste im Angriff -> Ausweichen"), Memory.State == EMilOrgAIState::Withdraw);
		TestTrue(TEXT("Schnell absetzen"), A.bMove && A.bMoveFast);

		// Nach dem Ausweichen: keine Unterstuetzung mehr
		P.bContact = false;
		P.KnownEnemies = 0;
		Decide(Memory, P, Params, 1.f);
		P.bThreatNearby = true;
		P.ThreatCenter = FVector(0, 8000, 0);
		Params.bPatrol = false;
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Nach Ausweichen keine Unterstuetzung"), Memory.State == EMilOrgAIState::Hold && !A.bOrder);
		Params.bPatrol = true;
		P.ActiveUnits = 10;
		P.bThreatNearby = false;
	}

	// Unterstuetzung: ohne eigenen Kontakt auf die bekannte Bedrohung vorgehen; Kontakt -> Gefecht/Angriff
	{
		FMilOrgAIMemory Memory;
		P.bThreatNearby = true;
		P.ThreatCenter = FVector(0, 8000, 0);
		FMilOrgAIActions A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Unterstuetzung"), Memory.State == EMilOrgAIState::Support);
		TestTrue(TEXT("Angriffsauftrag auf die Bedrohung"), A.bOrder && A.OrderType == MilSimTags::Command_Assault.GetTag()
			&& A.OrderTarget.Equals(P.ThreatCenter, 0.1));
		TestTrue(TEXT("Feuer frei"), A.bSetROE && A.ROE == MilSimTags::ROE_FireAtWill.GetTag());
		P.bMoving = true;
		TestFalse(TEXT("Unterwegs: keine neuen Befehle"), Decide(Memory, P, Params, 1.f).HasAny());
		P.bContact = true;
		P.KnownEnemies = 2;
		A = Decide(Memory, P, Params, 1.f);
		TestTrue(TEXT("Kontakt, ueberlegen -> Angriff"), Memory.State == EMilOrgAIState::Attack && A.bOrder);

		// Ohne Bedrohung und am Ziel: zurueck zu Halten
		FMilOrgAIMemory Memory2;
		P.bContact = false;
		P.KnownEnemies = 0;
		Decide(Memory2, P, Params, 1.f);
		P.bThreatNearby = false;
		P.bMoving = false;
		Params.bPatrol = false;
		Decide(Memory2, P, Params, 1.f);
		TestTrue(TEXT("Unterstuetzung beendet -> Halten"), Memory2.State == EMilOrgAIState::Hold);

		// Abgeschaltet: kein Angriff, keine Unterstuetzung
		FMilOrgAIParams Passive = Params;
		Passive.bCanAttack = false;
		Passive.bCanSupport = false;
		FMilOrgAIMemory Memory3;
		P.bThreatNearby = true;
		TestFalse(TEXT("Unterstuetzung abgeschaltet"), Decide(Memory3, P, Passive, 1.f).HasAny());
		P.bContact = true;
		P.KnownEnemies = 1;
		A = Decide(Memory3, P, Passive, 1.f);
		TestTrue(TEXT("Angriff abgeschaltet -> Gefecht"), Memory3.State == EMilOrgAIState::Engage && !A.bOrder);
	}
	return true;
}

// P6-M6: Munitionsmangel im Gefecht -> Ausweichen; mit wenig Munition kein Angriff trotz Ueberlegenheit
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgAILowAmmoTest, "MilSim.Core.OrgAI.LowAmmo",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgAILowAmmoTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::OrgAI;
	FMilOrgAIParams Params;
	Params.EngagePosture = MilSimTags::Posture_Prone;
	Params.WithdrawDistance = 1000.f;
	FMilOrgAIMemory Memory;
	FMilOrgAIPerception P;
	P.InitialUnits = 10;
	P.ActiveUnits = 10;
	P.EnemyCentroid = FVector(5000, 0, 0);
	P.bContact = true;
	P.KnownEnemies = 2; // klar ueberlegen
	P.AmmoFraction = 0.1f;
	Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Wenig Munition: kein Angriff trotz Ueberlegenheit"), Memory.State != EMilOrgAIState::Attack);
	const FMilOrgAIActions A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Munitionsmangel im Gefecht -> Ausweichen"), Memory.State == EMilOrgAIState::Withdraw);
	TestTrue(TEXT("Ausweichen vom Gegner weg"), A.bMove && A.MoveTarget.X < 0.f);
	// Genug Munition: Angriff
	FMilOrgAIMemory Fresh;
	P.AmmoFraction = 0.8f;
	Decide(Fresh, P, Params, 1.f);
	TestTrue(TEXT("Genug Munition: Angriff"), Fresh.State == EMilOrgAIState::Attack);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
