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

#endif // WITH_DEV_AUTOMATION_TESTS
