#include "Misc/AutomationTest.h"
#include "MilCommandTypes.h"
#include "MilGameplayTags.h"
#include "MilOrder.h"
#include "MilTactic.h"
#include "MilUnitStore.h"

#if WITH_DEV_AUTOMATION_TESTS

// Taktikkapitel (T-M1): Wechselbedingungen, Aufteilung, Sprungziele, Stellungsfolge, Abschnitte; Feuerarten (T-M2)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticCoreTest, "MilSim.Core.Tactics.Phases",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilTacticCoreTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Tactics;
	// Bedingungen
	FMilTacticPhase Phase;
	Phase.Transitions.Add({ EMilTacticCondition::EnemyCloserThan, 30000.f, 1 });
	Phase.Transitions.Add({ EMilTacticCondition::PhaseComplete, 0.f, 3 });
	FMilTacticSnapshot Snapshot;
	TestEqual(TEXT("Keine Bedingung erfuellt"), FindTransition(Phase, Snapshot), INDEX_NONE);
	Snapshot.bPhaseComplete = true;
	TestEqual(TEXT("Phase fertig -> zweite Bedingung"), FindTransition(Phase, Snapshot), 1);
	Snapshot.NearestEnemyDistance = 25000.f;
	TestEqual(TEXT("Gegner nah hat Vorrang (Reihenfolge)"), FindTransition(Phase, Snapshot), 0);
	TestTrue(TEXT("Verluste"), IsConditionMet({ EMilTacticCondition::LossesAtLeast, 0.25f, 0 }, FMilTacticSnapshot{ false, 1e9f, 0.25f, 0.f }));
	TestFalse(TEXT("Verluste zu gering"), IsConditionMet({ EMilTacticCondition::LossesAtLeast, 0.25f, 0 }, FMilTacticSnapshot{ false, 1e9f, 0.2f, 0.f }));
	TestTrue(TEXT("Zeit"), IsConditionMet({ EMilTacticCondition::TimeInPhase, 10.f, 0 }, FMilTacticSnapshot{ false, 1e9f, 0.f, 10.f }));

	// Aufteilung nach Seitenlage (Richtung +X: rechts = +Y), abwechselnd
	const FMilTacticElement Elements[] = { { 0, FVector(0, 200, 0) }, { 1, FVector(0, -200, 0) }, { 2, FVector(0, 0, 0) }, { 3, FVector(0, 400, 0) } };
	TArray<int32> A, B;
	SplitInTwo(Elements, FVector::ForwardVector, A, B);
	TestTrue(TEXT("Aufteilung: links beginnt mit A, abwechselnd"), A == TArray<int32>({ 1, 0 }) && B == TArray<int32>({ 2, 3 }));

	// Sprungziel: am ueberwachenden Teil vorbei plus Sprunglaenge, hoechstens bis zur Ziellinie
	TestEqual(TEXT("Erster Sprung: Sprunglaenge"), ComputeBoundStep(FVector::ZeroVector, FVector::ZeroVector, FVector(10000, 0, 0), FVector::ForwardVector, 4000.f), 4000.f);
	TestEqual(TEXT("Ueberschlagend: 40 m am Vorderen vorbei"), ComputeBoundStep(FVector::ZeroVector, FVector(4000, 300, 0), FVector(20000, 0, 0), FVector::ForwardVector, 4000.f), 8000.f);
	TestEqual(TEXT("Hoechstens bis zur Ziellinie"), ComputeBoundStep(FVector(8000, 0, 0), FVector(9000, 0, 0), FVector(10000, 500, 0), FVector::ForwardVector, 4000.f), 2000.f);
	TestEqual(TEXT("Ueber das Ziel hinaus: 0"), ComputeBoundStep(FVector(11000, 0, 0), FVector(9000, 0, 0), FVector(10000, 0, 0), FVector::ForwardVector, 4000.f), 0.f);

	// Stellungsfolge: alle ~150 m, Ziel zuletzt
	TArray<FVector> Positions;
	ComputeDelayPositions(FVector::ZeroVector, FVector(-45000, 0, 0), 15000.f, Positions);
	TestEqual(TEXT("Verzoegern: 3 Stellungen auf 450 m"), Positions.Num(), 3);
	TestTrue(TEXT("Verzoegern: gleichmaessig, Ziel zuletzt"), Positions[0].Equals(FVector(-15000, 0, 0), 1.f) && Positions.Last().Equals(FVector(-45000, 0, 0), 1.f));
	ComputeDelayPositions(FVector::ZeroVector, FVector(-5000, 0, 0), 15000.f, Positions);
	TestEqual(TEXT("Verzoegern: kurze Strecke -> nur das Ziel"), Positions.Num(), 1);

	// Abschnitte quer zur Front, links -> rechts
	ComputeSectorPositions(FVector::ZeroVector, FVector::ForwardVector, 3, 3000.f, Positions);
	TestTrue(TEXT("Abschnitte: links, Mitte, rechts"), Positions.Num() == 3 && Positions[0].Equals(FVector(0, -3000, 0), 1.f)
		&& Positions[1].IsNearlyZero(1.f) && Positions[2].Equals(FVector(0, 3000, 0), 1.f));

	// Feuerarten als Auftraege
	const FMilOrderTypeTraits Suppress = MilSim::Orders::GetTraits(MilSimTags::Command_Suppress);
	TestTrue(TEXT("Niederhalten: Auftrag, dauerhaft, haelt an, Zieleinheit"), Suppress.bIsOrder && Suppress.bPersistent && Suppress.bStopsMovement && Suppress.bFocusTargetUnit);
	const FMilOrderTypeTraits Neutralize = MilSim::Orders::GetTraits(MilSimTags::Command_Neutralize);
	TestTrue(TEXT("Unterdruecken: Auftrag, nicht dauerhaft"), Neutralize.bIsOrder && !Neutralize.bPersistent && Neutralize.bFocusTargetUnit);
	TestTrue(TEXT("Taktik braucht Ziel und Taktik-Tag"), MilSim::Commands::RequiresTarget(MilSimTags::Command_Tactic) && MilSim::Commands::RequiresParameterTag(MilSimTags::Command_Tactic));
	FMilUnitStore Store;
	FMilCommandRequest Request;
	Request.CommandType = MilSimTags::Command_Neutralize;
	TArray<FMilUnitId> Valid;
	TestEqual(TEXT("Unterdruecken ohne Ziel abgelehnt"), MilSim::Commands::Validate(Request, Store, Valid), EMilCommandRejectReason::InvalidTarget);
	return true;
}

#endif

#include "MilOrgAI.h"

#if WITH_DEV_AUTOMATION_TESTS

// T-M8: Verbands-KI mit Taktiken (ueberlegen -> ueberschlagend angreifen, unterlegen -> verteidigen, Verluste -> ueberschlagend
// ausweichen, Unterstuetzung in Reichweite -> niederhalten); ohne Schalter unveraendert
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTacticAITest, "MilSim.Core.Tactics.AI",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilTacticAITest::RunTest(const FString& Parameters)
{
	using namespace MilSim::OrgAI;
	auto Tag = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); };
	FMilOrgAIParams Params;
	Params.WithdrawLossFraction = 0.5f;
	Params.bUseTactics = true;
	Params.AttackTactic = Tag(TEXT("MilSim.Tactic.BoundingAttack"));
	Params.WithdrawTactic = Tag(TEXT("MilSim.Tactic.BoundingWithdraw"));
	Params.DefendTactic = Tag(TEXT("MilSim.Tactic.Defend"));
	Params.bUseVehicles = false;

	// Ueberlegen -> ueberschlagend angreifen
	FMilOrgAIMemory Memory;
	FMilOrgAIPerception P;
	P.InitialUnits = P.ActiveUnits = 10;
	P.bContact = true;
	P.KnownEnemies = 3;
	P.EnemyCentroid = FVector(10000, 0, 0);
	FMilOrgAIActions A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Ueberlegen: Taktik ueberschlagend angreifen"), A.bOrder && A.OrderType == MilSimTags::Command_Tactic.GetTag()
		&& A.OrderParameter == Params.AttackTactic && A.OrderTarget.Equals(P.EnemyCentroid));

	// Unterlegen bei Kontakt -> verteidigen
	Memory = FMilOrgAIMemory();
	P.KnownEnemies = 20;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Unterlegen: Taktik verteidigen"), A.bOrder && A.OrderParameter == Params.DefendTactic && Memory.State == EMilOrgAIState::Engage);

	// Verluste -> ueberschlagend ausweichen
	P.ActiveUnits = 4;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Verluste: Taktik ueberschlagend ausweichen"), Memory.State == EMilOrgAIState::Withdraw && A.bOrder
		&& A.OrderParameter == Params.WithdrawTactic && !A.bMove);

	// Unterstuetzung in Reichweite -> niederhalten
	Memory = FMilOrgAIMemory();
	P = FMilOrgAIPerception();
	P.InitialUnits = P.ActiveUnits = 10;
	P.bThreatNearby = true;
	P.ThreatCenter = FVector(20000, 0, 0);
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Unterstuetzung in 200 m: niederhalten"), A.bOrder && A.OrderType == MilSimTags::Command_Suppress.GetTag());
	Memory = FMilOrgAIMemory();
	P.ThreatCenter = FVector(29000, 0, 0);
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Unterstuetzung weiter weg: vorgehen"), A.bOrder && A.OrderType == MilSimTags::Command_Assault.GetTag());

	// Ohne Schalter: bisheriges Verhalten
	Params.bUseTactics = false;
	Memory = FMilOrgAIMemory();
	P = FMilOrgAIPerception();
	P.InitialUnits = P.ActiveUnits = 10;
	P.bContact = true;
	P.KnownEnemies = 3;
	A = Decide(Memory, P, Params, 1.f);
	TestTrue(TEXT("Ohne Taktiken: Angriffsauftrag"), A.bOrder && A.OrderType == MilSimTags::Command_Assault.GetTag() && !A.OrderParameter.IsValid());
	return true;
}

#endif
