#include "Misc/AutomationTest.h"
#include "MilIds.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilIdAllocatorTest, "MilSim.Core.Ids.Allocator",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilIdAllocatorTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("Standard-ID ist ungueltig"), FMilUnitId().IsValid());

	FMilIdAllocator Allocator;
	const FMilUnitId A = Allocator.Allocate<FMilUnitId>();
	const FMilUnitId B = Allocator.Allocate<FMilUnitId>();
	TestTrue(TEXT("Erste ID gueltig"), A.IsValid());
	TestNotEqual(TEXT("IDs eindeutig"), A, B);
	TestTrue(TEXT("Fortlaufend"), A < B);

	Allocator.ReserveUpTo(100);
	TestEqual(TEXT("Nach ReserveUpTo(100) folgt 101"), Allocator.Allocate<FMilUnitId>().Value, 101u);
	Allocator.ReserveUpTo(5);
	TestEqual(TEXT("ReserveUpTo verringert nie"), Allocator.PeekNextValue(), 102u);

	TSet<FMilOrgId> Set;
	Set.Add(FMilOrgId(7));
	TestTrue(TEXT("Hash/Gleichheit fuer TSet"), Set.Contains(FMilOrgId(7)));
	TestEqual(TEXT("ToString"), FMilUnitId(3).ToString(), FString(TEXT("U3")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
