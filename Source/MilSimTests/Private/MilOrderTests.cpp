#include "Misc/AutomationTest.h"
#include "MilGameplayTags.h"
#include "MilOrder.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrderLogicTest, "MilSim.Core.Orders.StatusAndAbort",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrderLogicTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Orders;

	// Abbruchbedingungen
	FMilOrderAbortConditions None;
	FMilOrderProgress Progress;
	Progress.InitialUnits = 10;
	Progress.ActiveUnits = 1;
	Progress.ElapsedSeconds = 1000.f;
	Progress.InitialRounds = 100;
	Progress.Rounds = 0;
	TestFalse(TEXT("Ohne Bedingungen nie Abbruch"), EvaluateAbort(None, Progress).IsValid());

	FMilOrderAbortConditions Losses;
	Losses.MaxLossFraction = 0.5f;
	Progress.ActiveUnits = 6;
	TestFalse(TEXT("40 % Verluste < 50 %"), EvaluateAbort(Losses, Progress).IsValid());
	Progress.ActiveUnits = 5;
	TestTrue(TEXT("50 % Verluste -> Abbruch"), EvaluateAbort(Losses, Progress) == MilSimTags::OrderResult_Losses);

	FMilOrderAbortConditions Time;
	Time.TimeLimitSeconds = 30.f;
	Progress.ElapsedSeconds = 29.9f;
	TestFalse(TEXT("vor der Zeitgrenze"), EvaluateAbort(Time, Progress).IsValid());
	Progress.ElapsedSeconds = 30.f;
	TestTrue(TEXT("Zeitgrenze erreicht"), EvaluateAbort(Time, Progress) == MilSimTags::OrderResult_Timeout);

	FMilOrderAbortConditions Ammo;
	Ammo.MinAmmoFraction = 0.25f;
	Progress.Rounds = 30;
	TestFalse(TEXT("30 % Munition >= 25 %"), EvaluateAbort(Ammo, Progress).IsValid());
	Progress.Rounds = 20;
	TestTrue(TEXT("20 % Munition -> Abbruch"), EvaluateAbort(Ammo, Progress) == MilSimTags::OrderResult_Ammo);

	// Reihenfolge: Verluste vor Zeit vor Munition
	FMilOrderAbortConditions All;
	All.MaxLossFraction = 0.5f;
	All.TimeLimitSeconds = 1.f;
	All.MinAmmoFraction = 0.5f;
	TestTrue(TEXT("Verluste haben Vorrang"), EvaluateAbort(All, Progress) == MilSimTags::OrderResult_Losses);

	// Endstatus
	EMilOrderStatus Status;
	FGameplayTag Result;
	ResolveFinalStatus(3, 1, 0, 2, Status, Result);
	TestTrue(TEXT("Mindestens eine angekommen -> erfuellt"), Status == EMilOrderStatus::Succeeded && Result == MilSimTags::OrderResult_Completed);
	ResolveFinalStatus(0, 0, 0, 4, Status, Result);
	TestTrue(TEXT("Alle ausgefallen -> fehlgeschlagen"), Status == EMilOrderStatus::Failed && Result == MilSimTags::OrderResult_AllUnitsLost);
	ResolveFinalStatus(0, 5, 0, 1, Status, Result);
	TestTrue(TEXT("Abgeloest -> abgebrochen (Superseded)"), Status == EMilOrderStatus::Aborted && Result == MilSimTags::OrderResult_Superseded);
	ResolveFinalStatus(0, 1, 3, 0, Status, Result);
	TestTrue(TEXT("Gestoppt -> abgebrochen (Stopped)"), Status == EMilOrderStatus::Aborted && Result == MilSimTags::OrderResult_Stopped);

	// Status aus Kindern
	TestTrue(TEXT("Keine Kinder -> aktiv"), RollUpStatus({}) == EMilOrderStatus::Active);
	TestTrue(TEXT("Ein Kind aktiv -> aktiv"), RollUpStatus({ EMilOrderStatus::Succeeded, EMilOrderStatus::Active }) == EMilOrderStatus::Active);
	TestTrue(TEXT("Eines erfuellt -> erfuellt"), RollUpStatus({ EMilOrderStatus::Failed, EMilOrderStatus::Succeeded }) == EMilOrderStatus::Succeeded);
	TestTrue(TEXT("Abgebrochen und fehlgeschlagen -> abgebrochen"), RollUpStatus({ EMilOrderStatus::Failed, EMilOrderStatus::Aborted }) == EMilOrderStatus::Aborted);
	TestTrue(TEXT("Alle fehlgeschlagen -> fehlgeschlagen"), RollUpStatus({ EMilOrderStatus::Failed }) == EMilOrderStatus::Failed);
	TestEqual(TEXT("Statusname"), FString(LexToString(EMilOrderStatus::Aborted)), FString(TEXT("Aborted")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
