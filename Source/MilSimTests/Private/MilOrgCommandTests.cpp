#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilOrganizationModel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgCoverageTest, "MilSim.Core.Organization.CommandCoverage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgCoverageTest::RunTest(const FString& Parameters)
{
	// Zug(U1) -> Gruppe1(U2) -> Trupp1(U3,U4), Trupp2(U5); Gruppe2 (leer) ; separater Zug2(U6)
	FMilOrganizationModel Model;
	FMilOrgId Plt, Sq1, Sq2, Ft1, Ft2, Plt2;
	const FGameplayTag NoTag;
	Model.AddOrg(TEXT("Zug"), NoTag, FMilOrgId(), Plt);
	Model.AddOrg(TEXT("Gruppe1"), NoTag, Plt, Sq1);
	Model.AddOrg(TEXT("Gruppe2"), NoTag, Plt, Sq2);
	Model.AddOrg(TEXT("Trupp1"), NoTag, Sq1, Ft1);
	Model.AddOrg(TEXT("Trupp2"), NoTag, Sq1, Ft2);
	Model.AddOrg(TEXT("Zug2"), NoTag, FMilOrgId(), Plt2);
	Model.AssignUnit(FMilUnitId(1), Plt);
	Model.AssignUnit(FMilUnitId(2), Sq1);
	Model.AssignUnit(FMilUnitId(3), Ft1);
	Model.AssignUnit(FMilUnitId(4), Ft1);
	Model.AssignUnit(FMilUnitId(5), Ft2);
	Model.AssignUnit(FMilUnitId(6), Plt2);

	TArray<FMilOrgId> Covered;
	Model.FindOrgsFullyCovered({ FMilUnitId(3), FMilUnitId(4) }, Covered);
	TestEqual(TEXT("Nur Trupp1 vollstaendig"), Covered.Num(), 1);
	TestEqual(TEXT("Trupp1"), Covered.IsEmpty() ? FMilOrgId() : Covered[0], Ft1);

	Covered.Reset();
	Model.FindOrgsFullyCovered({ FMilUnitId(2), FMilUnitId(3), FMilUnitId(4), FMilUnitId(5) }, Covered);
	TestEqual(TEXT("Gruppe1 + beide Trupps"), Covered.Num(), 3);
	TestEqual(TEXT("Vorordnung: Gruppe zuerst"), Covered[0], Sq1);
	TestFalse(TEXT("Leere Gruppe2 nicht enthalten"), Covered.Contains(Sq2));
	TestFalse(TEXT("Zug nicht (U1 fehlt)"), Covered.Contains(Plt));

	Covered.Reset();
	Model.FindOrgsFullyCovered({ FMilUnitId(1), FMilUnitId(2), FMilUnitId(3), FMilUnitId(4), FMilUnitId(5) }, Covered);
	TestEqual(TEXT("Zug, Gruppe1, Trupp1, Trupp2 (leere Gruppe2 stoert nicht)"), Covered.Num(), 4);
	TestEqual(TEXT("Zug zuerst"), Covered[0], Plt);
	TestFalse(TEXT("Zug2 nicht"), Covered.Contains(Plt2));

	// Auftrag setzen und loeschen
	const FMilCommandId Cmd(7), Other(8);
	for (const FMilOrgId Org : Covered) { Model.SetCurrentCommand(Org, Cmd); }
	Model.SetCurrentCommand(Plt2, Other);
	Model.ClearCommand(Cmd);
	TestFalse(TEXT("Auftrag geloescht"), Model.FindOrg(Plt)->CurrentCommand.IsValid());
	TestFalse(TEXT("Auftrag geloescht (Trupp)"), Model.FindOrg(Ft2)->CurrentCommand.IsValid());
	TestEqual(TEXT("Anderer Auftrag bleibt"), Model.FindOrg(Plt2)->CurrentCommand, Other);
	TestEqual(TEXT("Unbekannte Org"), Model.SetCurrentCommand(FMilOrgId(999), Cmd), EMilOrgResult::NotFound);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
