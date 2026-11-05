#include "Misc/AutomationTest.h"
#include "MilBattery.h"

#if WITH_DEV_AUTOMATION_TESTS

// KA-M8 (C1): Verteilung eines Feuerauftrags auf die Rohre einer Batterie
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilBatterySalvoTest, "MilSim.Core.Battery.Salvo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilBatterySalvoTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Battery;
	FMilBatteryParams P;
	P.MaxTubes = 4;
	P.SpotRounds = 2;
	P.SpotSeconds = 10.f;
	P.SalvoSpacingSeconds = 0.5f;
	const float MinAdjust = 0.35f;

	// Ein Rohr: genau der alte Zustand - kein Zuschlag, keine Wartezeit
	TArray<FTubeOrder> Orders;
	PlanSalvo(1, 4, P, MinAdjust, Orders);
	if (TestEqual(TEXT("Ein Rohr: ein Auftrag"), Orders.Num(), 1))
	{
		TestEqual(TEXT("Ein Rohr: Auftragsumfang unveraendert"), Orders[0].Rounds, 4);
		TestEqual(TEXT("Ein Rohr: keine Wartezeit"), Orders[0].Delay, 0.f);
		TestEqual(TEXT("Ein Rohr: unkorrigiert"), Orders[0].InitialAdjust, 1.f);
	}

	// Drei Rohre: das erste schiesst sich ein, die anderen warten und fallen mit Versatz ein
	PlanSalvo(3, 4, P, MinAdjust, Orders);
	if (TestEqual(TEXT("Drei Rohre: drei Auftraege"), Orders.Num(), 3))
	{
		TestEqual(TEXT("Rohr 0 schiesst sich ein (4 + 2)"), Orders[0].Rounds, 6);
		TestEqual(TEXT("Rohr 0 beginnt sofort"), Orders[0].Delay, 0.f);
		TestEqual(TEXT("Rohr 0 unkorrigiert"), Orders[0].InitialAdjust, 1.f);
		TestEqual(TEXT("Rohr 1: voller Auftrag"), Orders[1].Rounds, 4);
		TestEqual(TEXT("Rohr 1 wartet das Einschiessen ab"), Orders[1].Delay, 10.f);
		TestEqual(TEXT("Rohr 1 uebernimmt die Korrektur"), Orders[1].InitialAdjust, MinAdjust);
		TestEqual(TEXT("Rohr 2 faellt mit Versatz ein"), Orders[2].Delay, 10.5f);
		TestTrue(TEXT("Wartezeiten steigen"), Orders[2].Delay > Orders[1].Delay);
	}
	// Gesamtzahl der Schuss: je Rohr der Auftrag, dazu das Einschiessen
	int32 Total = 0;
	for (const FTubeOrder& Order : Orders) { Total += Order.Rounds; }
	TestEqual(TEXT("Drei Rohre geben 3 x 4 + 2 Schuss ab"), Total, 14);

	// Deckel: mehr Rohre als MaxTubes
	PlanSalvo(9, 4, P, MinAdjust, Orders);
	TestEqual(TEXT("Hoechstens MaxTubes Rohre"), Orders.Num(), 4);

	// Abgeschaltet: wie vorher nur ein Rohr
	P.bEnabled = false;
	PlanSalvo(5, 4, P, MinAdjust, Orders);
	if (TestEqual(TEXT("Abgeschaltet: ein Rohr"), Orders.Num(), 1))
	{
		TestEqual(TEXT("Abgeschaltet: Auftragsumfang unveraendert"), Orders[0].Rounds, 4);
	}

	// Grenzfaelle
	P.bEnabled = true;
	PlanSalvo(0, 4, P, MinAdjust, Orders);
	TestEqual(TEXT("Keine Rohre: kein Auftrag"), Orders.Num(), 0);
	PlanSalvo(3, 0, P, MinAdjust, Orders);
	TestEqual(TEXT("Kein Schuss: kein Auftrag"), Orders.Num(), 0);
	return true;
}

#endif
