#include "Misc/AutomationTest.h"
#include "MilTraining.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel AU Ausbildung (docs/CONCEPT_TRAINING.md)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrainingLevelsTest, "MilSim.Core.Training.Levels",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilTrainingLevelsTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Training;
	TArray<FMilCraftLevel> Craft;
	const float Thresholds[] = { 0.f, 10.f, 30.f, 80.f, 200.f };
	const float Dispersion[] = { 1.5f, 1.2f, 1.f, 0.85f, 0.7f };
	for (int32 k = 0; k < 5; ++k)
	{
		FMilCraftLevel& Level = Craft.AddDefaulted_GetRef();
		Level.Threshold = Thresholds[k];
		Level.Factors.Dispersion = Dispersion[k];
	}
	TArray<FMilPhysicalLevel> Physical;
	const float Speed[] = { 0.85f, 0.93f, 1.f, 1.05f, 1.1f };
	for (int32 k = 0; k < 5; ++k)
	{
		Physical.AddDefaulted_GetRef().Factors.Speed = Speed[k];
	}
	TestEqual(TEXT("0 Punkte -> unterste Stufe"), CraftLevelForPoints(Craft, 0.f), 0);
	TestEqual(TEXT("80 Punkte -> gut"), CraftLevelForPoints(Craft, 80.f), 3);
	TestEqual(TEXT("ohne Stufen"), CraftLevelForPoints(TArray<FMilCraftLevel>(), 50.f), static_cast<int32>(INDEX_NONE));

	FMilUnitTraining Unit;
	TestTrue(TEXT("ohne Definition neutral"), Unit.Craft.Dispersion == 1.f && Unit.Physical.Speed == 1.f);
	SetCraftLevel(Unit, Craft, 2);
	TestTrue(TEXT("regulaer: Punkte = Schwelle, Faktor 1,0"), Unit.CraftLevel == 2 && Unit.CraftPoints == 30.f && Unit.Craft.Dispersion == 1.f);
	TestFalse(TEXT("+10 Punkte: noch regulaer"), AddCraftPoints(Unit, Craft, 10.f));
	TestTrue(TEXT("+40 Punkte: gut ausgebildet"), AddCraftPoints(Unit, Craft, 40.f) && Unit.CraftLevel == 3 && Unit.Craft.Dispersion == 0.85f);
	TestFalse(TEXT("keine negativen Punkte"), AddCraftPoints(Unit, Craft, -5.f));
	SetPhysicalLevel(Unit, Physical, 9);
	TestTrue(TEXT("Koerper begrenzt auf Elite"), Unit.PhysicalLevel == 4 && Unit.Physical.Speed == 1.1f);
	return true;
}

#endif
