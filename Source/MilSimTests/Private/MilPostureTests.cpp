#include "Misc/AutomationTest.h"
#include "MilCommandTypes.h"
#include "MilGameplayTags.h"
#include "MilMovement.h"
#include "MilPosture.h"
#include "MilUnitDefinition.h"
#include "MilUnitStore.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilPostureTest
{
	static FMilUnitStats StatsWithPostures()
	{
		FMilUnitStats Stats;
		FMilPostureModifiers Stand;
		Stand.Posture = MilSimTags::Posture_Standing;
		Stand.TransitionSeconds = 0.8f;
		FMilPostureModifiers Kneel;
		Kneel.Posture = MilSimTags::Posture_Kneeling;
		Kneel.SpeedFactor = 0.5f;
		Kneel.Height = 120.f;
		Kneel.TransitionSeconds = 0.6f;
		FMilPostureModifiers Prone;
		Prone.Posture = MilSimTags::Posture_Prone;
		Prone.SpeedFactor = 0.15f;
		Prone.Height = 45.f;
		Prone.DispersionFactor = 0.45f;
		Prone.TransitionSeconds = 1.2f;
		Stats.Postures = { Stand, Kneel, Prone };
		return Stats;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPostureStateTest, "MilSim.Core.Posture.Transitions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilPostureStateTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Posture;
	const FMilUnitStats Stats = MilPostureTest::StatsWithPostures();

	FMilUnitPosture P = MakeInitial(MilSimTags::Posture_Standing);
	TestFalse(TEXT("Start ohne Wechsel"), P.IsTransitioning());
	TestEqual(TEXT("Stehend volle Geschwindigkeit"), SpeedFactor(P, Stats), 1.f);
	TestFalse(TEXT("Gleiche Haltung: kein Wechsel"), Request(P, MilSimTags::Posture_Standing, Stats));

	TestTrue(TEXT("Wechsel auf Liegen"), Request(P, MilSimTags::Posture_Prone, Stats));
	TestTrue(TEXT("Wechsel laeuft"), P.IsTransitioning());
	TestTrue(TEXT("Dauer der Zielhaltung (1,2 s)"), FMath::IsNearlyEqual(P.TransitionRemaining, 1.2f));
	TestEqual(TEXT("Waehrend des Wechsels keine Bewegung"), SpeedFactor(P, Stats), 0.f);
	TestFalse(TEXT("Doppelte Anforderung ignoriert"), Request(P, MilSimTags::Posture_Prone, Stats));
	TestFalse(TEXT("Nach 1 s noch nicht fertig"), Tick(P, 1.f));
	TestEqual(TEXT("Noch alte Haltung"), P.Current, MilSimTags::Posture_Standing.GetTag());
	TestTrue(TEXT("Nach 1,2 s fertig"), Tick(P, 0.2f));
	TestEqual(TEXT("Jetzt liegend"), P.Current, MilSimTags::Posture_Prone.GetTag());
	TestTrue(TEXT("Liegend 15 % Geschwindigkeit"), FMath::IsNearlyEqual(SpeedFactor(P, Stats), 0.15f));

	// Abbruch eines Wechsels: zurueck zur Ausgangshaltung sofort
	Request(P, MilSimTags::Posture_Kneeling, Stats);
	TestTrue(TEXT("Wechsel zur Ausgangshaltung bricht ab"), Request(P, MilSimTags::Posture_Prone, Stats));
	TestFalse(TEXT("Kein Wechsel mehr"), P.IsTransitioning());
	TestEqual(TEXT("Weiter liegend"), P.Current, MilSimTags::Posture_Prone.GetTag());

	// Modifikatoren und Rueckfall
	TestEqual(TEXT("Hoehe kniend"), FindModifiers(Stats, MilSimTags::Posture_Kneeling).Height, 120.f);
	TestEqual(TEXT("Streuung liegend"), FindModifiers(Stats, MilSimTags::Posture_Prone).DispersionFactor, 0.45f);
	TestEqual(TEXT("Unbekannte Haltung neutral"), FindModifiers(FMilUnitStats(), MilSimTags::Posture_Prone).SpeedFactor, 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPostureMovementTest, "MilSim.Core.Posture.Movement",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilPostureMovementTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Movement;
	TArray<FMilUnitTransform> T; T.SetNum(2);
	TArray<FMilUnitMovement> M; M.SetNum(2);
	TArray<FMilUnitOrderState> O; O.SetNum(2);
	TArray<FMilUnitPath> P; P.SetNum(2);
	TArray<int32> Finished;

	// Pfadbewegung mit Geschwindigkeitsgrenze
	P[0].Waypoints = { FVector(10000, 0, 0) };
	M[0].DesiredSpeed = 150.f;
	const TArray<float> Caps = { 52.5f, 0.f };
	Step(T, M, O, P, 1.f, FStepParams(), Finished, Caps);
	TestTrue(TEXT("Grenze wirkt (liegend 52,5 cm/s)"), T[0].Location.Equals(FVector(52.5, 0, 0), 0.01));
	const TArray<float> NoCap = { 1000.f, 0.f };
	Step(T, M, O, P, 1.f, FStepParams(), Finished, NoCap);
	TestTrue(TEXT("Hohe Grenze: Wunschgeschwindigkeit"), T[0].Location.Equals(FVector(202.5, 0, 0), 0.01));
	const TArray<float> Stopped = { 0.f, 0.f };
	Step(T, M, O, P, 1.f, FStepParams(), Finished, Stopped);
	TestTrue(TEXT("Grenze 0 (Haltungswechsel): Stillstand"), T[0].Location.Equals(FVector(202.5, 0, 0), 0.01));

	// Folger mit Haltungsfaktor 0 bewegt sich nicht
	TArray<FMilUnitStats> S; S.SetNum(2);
	T[1].Location = FVector(0, 1000, 0);
	const TArray<FFollowEntry> Entries = { { 1, 0, FVector2D(-200, 0) } };
	TArray<int32> Settled;
	const TArray<float> Factors = { 1.f, 0.f };
	FollowStep(T, M, O, P, S, Entries, 0.5f, FFollowParams(), Settled, Factors);
	TestTrue(TEXT("Folger im Haltungswechsel bleibt stehen"), T[1].Location.Equals(FVector(0, 1000, 0), 0.01));
	const TArray<float> Slow = { 1.f, 0.15f };
	FollowStep(T, M, O, P, S, Entries, 1.f, FFollowParams(), Settled, Slow);
	const float Moved = FVector::Dist(T[1].Location, FVector(0, 1000, 0));
	TestTrue(FString::Printf(TEXT("Liegender Folger aufholbegrenzt (%.1f cm)"), Moved), Moved <= 350.f * 1.25f * 0.15f + 0.1f && Moved > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilPostureStoreTest, "MilSim.Core.Posture.StoreAndCommand",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilPostureStoreTest::RunTest(const FString& Parameters)
{
	FMilUnitStore Store;
	FMilUnitSpawnParams Params;
	Params.Faction = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
	const FMilUnitId Default = Store.Add(FPrimaryAssetId(), FMilUnitStats(), Params);
	Params.Posture = MilSimTags::Posture_Kneeling;
	const FMilUnitId Kneeling = Store.Add(FPrimaryAssetId(), FMilUnitStats(), Params);
	TestEqual(TEXT("Standard: stehend"), Store.FindPosture(Default)->Current, MilSimTags::Posture_Standing.GetTag());
	TestEqual(TEXT("Anfangshaltung uebernommen"), Store.FindPosture(Kneeling)->Current, MilSimTags::Posture_Kneeling.GetTag());

	FMilCommandRequest Request;
	Request.IssuerFaction = Params.Faction;
	Request.CommandType = MilSimTags::Command_SetPosture;
	Request.Units = { Default };
	TArray<FMilUnitId> Units;
	TestEqual(TEXT("Haltungsbefehl ohne Haltung abgelehnt"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::InvalidTarget);
	Request.ParameterTag = MilSimTags::Posture_Prone;
	TestEqual(TEXT("Mit Haltung gueltig"), MilSim::Commands::Validate(Request, Store, Units), EMilCommandRejectReason::None);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
