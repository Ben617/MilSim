#include "Misc/AutomationTest.h"
#include "MilSimLOD.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSimLODTest, "MilSim.Core.SimLOD.LevelsAndScheduling",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSimLODTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::SimLOD;
	FMilSimLODParams Params;
	Params.HighDistance = 1000.f;
	Params.MediumDistance = 5000.f;
	Params.Hysteresis = 0.1f;
	Params.MediumInterval = 4;
	Params.LowInterval = 20;

	// Gegnerabstand Rand zu Rand, nur andere Fraktionen, ungueltige ignoriert
	const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
	const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
	FMilOrgRelevanceInput Orgs[4];
	Orgs[0] = { FVector2D(0.f, 0.f), 100.f, Blue, false, true };
	Orgs[1] = { FVector2D(300.f, 0.f), 100.f, Blue, false, true };   // eigene Seite, nah
	Orgs[2] = { FVector2D(2000.f, 0.f), 200.f, Red, false, true };
	Orgs[3] = { FVector2D(500.f, 0.f), 100.f, Red, false, false };   // ohne handlungsfaehige Soldaten
	float Distances[4];
	ComputeEnemyDistances(Orgs, Distances);
	TestEqual(TEXT("Blau 0 -> Rot 2: 2000 - 100 - 200"), Distances[0], 1700.f);
	TestEqual(TEXT("Blau 1 -> Rot 2: 1700 - 300"), Distances[1], 1400.f);
	TestEqual(TEXT("Rot 2 -> naechster Blauer (1)"), Distances[2], 1400.f);
	TestEqual(TEXT("Ungueltiger Verband: kein Abstand"), Distances[3], TNumericLimits<float>::Max());
	Orgs[2].Center = FVector2D(150.f, 0.f);
	ComputeEnemyDistances(Orgs, Distances);
	TestEqual(TEXT("Ueberlappung -> 0"), Distances[0], 0.f);

	// Stufen mit Hysterese
	TestTrue(TEXT("nah -> High"), ComputeLevel(500.f, false, EMilSimLOD::Low, Params) == EMilSimLOD::High);
	TestTrue(TEXT("Kontakt -> High trotz Abstand"), ComputeLevel(100000.f, true, EMilSimLOD::Low, Params) == EMilSimLOD::High);
	TestTrue(TEXT("High haelt bis 1100"), ComputeLevel(1050.f, false, EMilSimLOD::High, Params) == EMilSimLOD::High);
	TestTrue(TEXT("Medium steigt erst unter 900 auf"), ComputeLevel(950.f, false, EMilSimLOD::Medium, Params) == EMilSimLOD::Medium);
	TestTrue(TEXT("Medium haelt bis 5500"), ComputeLevel(5200.f, false, EMilSimLOD::Medium, Params) == EMilSimLOD::Medium);
	TestTrue(TEXT("Low steigt erst unter 4500 auf"), ComputeLevel(4800.f, false, EMilSimLOD::Low, Params) == EMilSimLOD::Low);
	TestTrue(TEXT("kein Gegner -> Low"), ComputeLevel(TNumericLimits<float>::Max(), false, EMilSimLOD::High, Params) == EMilSimLOD::Low);

	// Takt: High jeden Schritt; Medium/Low genau einmal je Intervall, gestaffelt nach Schluessel
	TestEqual(TEXT("Intervall High"), IntervalFor(EMilSimLOD::High, Params), 1);
	TestEqual(TEXT("Intervall Medium"), IntervalFor(EMilSimLOD::Medium, Params), 4);
	TestEqual(TEXT("Intervall Low"), IntervalFor(EMilSimLOD::Low, Params), 20);
	for (uint32 Key = 0; Key < 50; ++Key)
	{
		int32 DueMedium = 0, DueLow = 0, DueHigh = 0;
		for (int64 Step = 1000; Step < 1020; ++Step)
		{
			DueHigh += IsDue(EMilSimLOD::High, Key, Step, Params) ? 1 : 0;
			DueMedium += IsDue(EMilSimLOD::Medium, Key, Step, Params) ? 1 : 0;
			DueLow += IsDue(EMilSimLOD::Low, Key, Step, Params) ? 1 : 0;
		}
		if (DueHigh != 20 || DueMedium != 5 || DueLow != 1)
		{
			AddError(FString::Printf(TEXT("Schluessel %u: High %d, Medium %d, Low %d in 20 Schritten"), Key, DueHigh, DueMedium, DueLow));
		}
	}
	// Staffelung: in einem Schritt ist nur ein Viertel der Medium-Schluessel faellig
	int32 DueInStep = 0;
	for (uint32 Key = 0; Key < 400; ++Key)
	{
		DueInStep += IsDue(EMilSimLOD::Medium, Key, 7, Params) ? 1 : 0;
	}
	TestEqual(TEXT("Gleichmaessige Staffelung"), DueInStep, 100);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
