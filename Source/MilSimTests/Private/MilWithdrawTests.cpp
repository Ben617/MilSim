#include "Misc/AutomationTest.h"
#include "MilWithdraw.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel UT, UT-M9: Varianten des Ausweichens und das Loesen der Schuetzenreihe. Reine Funktionen.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWithdrawVariantTest, "MilSim.Core.WithdrawVariants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilWithdrawVariantTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Withdraw;

	// Verdeckt ist langsamer als schnell - das ist der ganze Unterschied zwischen "ungesehen" und "weg"
	TestTrue(TEXT("verdeckt ist langsamer als schnell"),
		SpeedFactor(EMilWithdrawVariant::Covered) < SpeedFactor(EMilWithdrawVariant::Fast));
	TestTrue(TEXT("verdeckt nutzt Deckung"), UsesCover(EMilWithdrawVariant::Covered));
	TestFalse(TEXT("schnell nutzt keine Deckung"), UsesCover(EMilWithdrawVariant::Fast));
	TestFalse(TEXT("unter Druck auch nicht"), UsesCover(EMilWithdrawVariant::UnderPressure));

	// Nur das gedeckte Ausweichen laesst einen Teil halten
	TestTrue(TEXT("gedeckt laesst einen Teil halten"), CoveringFraction(EMilWithdrawVariant::Shielded) > 0.f);
	TestEqual(TEXT("unter Druck haelt niemand"), CoveringFraction(EMilWithdrawVariant::UnderPressure), 0.f);
	TestEqual(TEXT("und bei schnell auch nicht"), CoveringFraction(EMilWithdrawVariant::Fast), 0.f);

	// Zusammenhalt: unter Druck und beim Durchsickern loest sich der Verband
	TestTrue(TEXT("gedeckt bleibt zusammen"), KeepsFormation(EMilWithdrawVariant::Shielded));
	TestFalse(TEXT("unter Druck nicht"), KeepsFormation(EMilWithdrawVariant::UnderPressure));
	TestFalse(TEXT("beim Durchsickern nicht"), KeepsFormation(EMilWithdrawVariant::Infiltrate));

	// Durchsickern braucht einen Sammelpunkt, sonst finden die Teile nicht wieder zusammen
	TestEqual(TEXT("Durchsickern mit Sammelpunkt sammelt"),
		PatternFor(EMilWithdrawVariant::Infiltrate, true), EMilWithdrawPattern::Rally);
	TestEqual(TEXT("ohne Sammelpunkt loest es sich nach aussen"),
		PatternFor(EMilWithdrawVariant::Infiltrate, false), EMilWithdrawPattern::OutsideFirst);
	TestEqual(TEXT("unter Druck gehen alle zugleich"),
		PatternFor(EMilWithdrawVariant::UnderPressure, false), EMilWithdrawPattern::Pack);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilWithdrawPlanTest, "MilSim.Core.WithdrawPlan",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilWithdrawPlanTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Withdraw;
	// Eine Reihe von sieben Soldaten, 10 m Abstand: ganz links -3000, Mitte 0, ganz rechts +3000
	const TArray<float> Row = { -3000.f, -2000.f, -1000.f, 0.f, 1000.f, 2000.f, 3000.f };

	// Aussen zuerst: die Flanken gehen vor der Mitte
	TArray<FMilWithdrawStep> Outside;
	PlanWithdraw(Row, EMilWithdrawVariant::Covered, EMilWithdrawPattern::OutsideFirst, 8000.f, Outside);
	TestEqual(TEXT("jeder Soldat ist eingeplant"), Outside.Num(), Row.Num());
	TestTrue(TEXT("die linke Flanke geht vor der Mitte"), Outside[0].DelaySeconds < Outside[3].DelaySeconds);
	TestTrue(TEXT("die rechte Flanke auch"), Outside[6].DelaySeconds < Outside[3].DelaySeconds);
	TestTrue(TEXT("und die Wege spreizen sich"), FMath::Abs(Outside[0].LateralOffsetCm) > 3000.f);

	// Trichter: die Mitte zuerst, die Wege laufen zusammen
	TArray<FMilWithdrawStep> Funnel;
	PlanWithdraw(Row, EMilWithdrawVariant::Covered, EMilWithdrawPattern::Funnel, 0.f, Funnel);
	TestTrue(TEXT("die Mitte geht zuerst"), Funnel[3].DelaySeconds < Funnel[0].DelaySeconds);
	TestTrue(TEXT("die Wege laufen zusammen"),
		FMath::Abs(Funnel[0].LateralOffsetCm) < FMath::Abs(Row[0]));

	// Rudel: alle zugleich, Reihe bleibt
	TArray<FMilWithdrawStep> Pack;
	PlanWithdraw(Row, EMilWithdrawVariant::UnderPressure, EMilWithdrawPattern::Pack, 0.f, Pack);
	for (int32 Index = 0; Index < Pack.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("Soldat %d geht sofort"), Index), Pack[Index].DelaySeconds, 0.f);
		TestEqual(FString::Printf(TEXT("Soldat %d behaelt seinen Platz"), Index), Pack[Index].LateralOffsetCm, Row[Index]);
	}

	// Sammeln: alle auf einen Punkt
	TArray<FMilWithdrawStep> Rally;
	PlanWithdraw(Row, EMilWithdrawVariant::Infiltrate, EMilWithdrawPattern::Rally, 0.f, Rally);
	for (const FMilWithdrawStep& Step : Rally)
	{
		TestEqual(TEXT("alle laufen auf den Sammelpunkt"), Step.LateralOffsetCm, 0.f);
	}

	// Gedeckt: ein Teil haelt und feuert, und zwar genau die Haelfte - und er geht als Letzter
	TArray<FMilWithdrawStep> Shielded;
	PlanWithdraw(Row, EMilWithdrawVariant::Shielded, EMilWithdrawPattern::OutsideFirst, 0.f, Shielded);
	int32 Covering = 0;
	float LongestMoving = 0.f, ShortestCovering = TNumericLimits<float>::Max();
	for (const FMilWithdrawStep& Step : Shielded)
	{
		if (Step.bCovers)
		{
			++Covering;
			ShortestCovering = FMath::Min(ShortestCovering, Step.DelaySeconds);
		}
		else
		{
			LongestMoving = FMath::Max(LongestMoving, Step.DelaySeconds);
		}
	}
	TestTrue(FString::Printf(TEXT("etwa die Haelfte gibt Feuerschutz (%d von %d)"), Covering, Row.Num()),
		Covering >= 3 && Covering <= 4);
	TestTrue(TEXT("die Deckenden gehen nach den Uebrigen"), ShortestCovering >= LongestMoving);

	// Ein einzelner Soldat: ein Schritt, sofort, ohne Feuerschutz von sich selbst
	const TArray<float> One = { 0.f };
	TArray<FMilWithdrawStep> Single;
	PlanWithdraw(One, EMilWithdrawVariant::Shielded, EMilWithdrawPattern::OutsideFirst, 0.f, Single);
	TestEqual(TEXT("ein Soldat, ein Schritt"), Single.Num(), 1);

	// Leere Reihe: kein Absturz, kein Schritt
	TArray<FMilWithdrawStep> Empty;
	PlanWithdraw({}, EMilWithdrawVariant::Fast, EMilWithdrawPattern::Pack, 0.f, Empty);
	TestEqual(TEXT("keine Soldaten, keine Schritte"), Empty.Num(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
