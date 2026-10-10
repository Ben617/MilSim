#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "MilSimLog.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSimSmokeModulesLoadedTest, "MilSim.Smoke.ModulesLoaded",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilSimSmokeModulesLoadedTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("MilSimCore geladen"), FModuleManager::Get().IsModuleLoaded(TEXT("MilSimCore")));
	TestTrue(TEXT("MilSimGame geladen"), FModuleManager::Get().IsModuleLoaded(TEXT("MilSimGame")));
	TestEqual(TEXT("Log-Kategorie LogMilSim vorhanden"), LogMilSim.GetCategoryName(), FName(TEXT("LogMilSim")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
