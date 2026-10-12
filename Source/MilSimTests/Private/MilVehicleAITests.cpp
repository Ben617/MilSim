#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilOrgAI.h"

#if WITH_DEV_AUTOMATION_TESTS

// KI mit Fahrzeugen (P5-M8): Aufsitzen vor weiter Bewegung, Auftrag zurueckhalten, Absitzen bei Kontakt, Ausfall
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilVehicleAIDecisionTest, "MilSim.Core.OrgAI.Vehicles",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilVehicleAIDecisionTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::OrgAI;
	FMilOrgAIParams Params;
	Params.bPatrol = true;
	Params.PatrolRadius = 20000.f;
	Params.MountDistance = 15000.f;
	Params.MountTimeout = 10.f;
	Params.bCanSupport = false;

	FMilOrgAIPerception P;
	P.InitialUnits = 9;
	P.ActiveUnits = 9;
	P.bHasDrivableVehicles = true;

	// Weite Patrouille: erst aufsitzen, Auftrag zurueckhalten
	FMilOrgAIMemory Memory;
	FMilOrgAIActions A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Aufsitzen"), A.bMount && !A.bOrder);
	TestTrue(TEXT("Auftrag zurueckgehalten"), Memory.bAwaitingMount && Memory.PendingOrderType == MilSimTags::Command_Move.GetTag());
	P.BoardingUnits = 9;
	A = Decide(Memory, P, Params, 1.f);
	TestFalse(TEXT("Waehrend des Aufsitzens kein Auftrag"), A.bOrder || A.bMount);
	P.MountedUnits = 5;
	P.BoardingUnits = 4;
	A = Decide(Memory, P, Params, 1.f);
	TestFalse(TEXT("Mehrheit drin, andere steigen noch ein: weiter warten"), A.bOrder);
	P.MountedUnits = 9;
	P.BoardingUnits = 0;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Aufgesessen: Auftrag"), A.bOrder && A.OrderType == MilSimTags::Command_Move.GetTag() && A.OrderTarget.Equals(Memory.PendingOrderTarget));
	TestFalse(TEXT("Nicht mehr wartend"), Memory.bAwaitingMount);

	// Kontakt aufgesessen: absitzen (Besatzung bleibt)
	P.bContact = true;
	P.KnownEnemies = 6;
	P.bMoving = true;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Kontakt: absitzen"), A.bDismountKeepCrew);
	P.bContact = false;
	P.KnownEnemies = 0;

	// Ausgefallenes Fahrzeug verlassen
	P.bVehicleDisabled = true;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Ausfall: Insassen steigen aus"), A.bDismountDisabled);
	P.bVehicleDisabled = false;

	// Zeitgrenze: ohne Aufsitzen nach MountTimeout zu Fuss
	FMilOrgAIMemory M2;
	FMilOrgAIPerception P2 = P;
	P2.MountedUnits = 0;
	P2.bMoving = false;
	Decide(M2, P2, Params, 1.f);
	TestTrue(TEXT("Wartet"), M2.bAwaitingMount);
	A = Decide(M2, P2, Params, 11.f);
	TestTrue(TEXT("Zeitgrenze: Auftrag zu Fuss"), A.bOrder && !M2.bAwaitingMount);

	// Kurze Wege und ohne Fahrzeuge: direkt
	FMilOrgAIParams Short = Params;
	Short.PatrolRadius = 5000.f;
	FMilOrgAIMemory M3;
	A = Decide(M3, P2, Short, 1.f);
	TestTrue(TEXT("Kurzer Weg: zu Fuss"), A.bOrder && !A.bMount);
	FMilOrgAIPerception NoVehicles = P2;
	NoVehicles.bHasDrivableVehicles = false;
	FMilOrgAIMemory M4;
	A = Decide(M4, NoVehicles, Params, 1.f);
	TestTrue(TEXT("Ohne Fahrzeuge: zu Fuss"), A.bOrder && !A.bMount);
	FMilOrgAIParams Off = Params;
	Off.bUseVehicles = false;
	FMilOrgAIMemory M5;
	A = Decide(M5, P2, Off, 1.f);
	TestTrue(TEXT("Fahrzeuge abgeschaltet: zu Fuss"), A.bOrder && !A.bMount);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
