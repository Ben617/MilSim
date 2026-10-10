#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilOrganizationModel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilOrgTest
{
	static FGameplayTag Tag(const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name), true); }
	static FGameplayTag Platoon() { return Tag(TEXT("MilSim.Echelon.Platoon")); }
	static FGameplayTag Squad() { return Tag(TEXT("MilSim.Echelon.Squad")); }
	static FGameplayTag Fireteam() { return Tag(TEXT("MilSim.Echelon.Fireteam")); }

	// Zug -> 2 Gruppen -> je 1 Trupp
	struct FSmallTree
	{
		FMilOrganizationModel Model;
		FMilOrgId Plt, Sq1, Sq2, Ft1, Ft2;

		FSmallTree()
		{
			Model.AddOrg(TEXT("1. Zug"), Platoon(), FMilOrgId(), Plt);
			Model.AddOrg(TEXT("1. Gruppe"), Squad(), Plt, Sq1);
			Model.AddOrg(TEXT("2. Gruppe"), Squad(), Plt, Sq2);
			Model.AddOrg(TEXT("1. Trupp"), Fireteam(), Sq1, Ft1);
			Model.AddOrg(TEXT("2. Trupp"), Fireteam(), Sq2, Ft2);
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgHierarchyTest, "MilSim.Core.Organization.Hierarchy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgHierarchyTest::RunTest(const FString& Parameters)
{
	MilOrgTest::FSmallTree T;
	TestEqual(TEXT("Anzahl Organisationen"), T.Model.NumOrgs(), 5);
	TestEqual(TEXT("Eine Wurzel"), T.Model.GetRootOrgs().Num(), 1);
	TestEqual(TEXT("Wurzel ist der Zug"), T.Model.GetRootOrgs()[0], T.Plt);

	const FMilOrgNode* Plt = T.Model.FindOrg(T.Plt);
	if (!TestNotNull(TEXT("Zug vorhanden"), Plt)) return false;
	TestEqual(TEXT("Zug hat 2 Gruppen"), Plt->Children.Num(), 2);
	TestEqual(TEXT("Reihenfolge stabil"), Plt->Children[0], T.Sq1);
	TestEqual(TEXT("Parent korrekt"), T.Model.FindOrg(T.Ft1)->Parent, T.Sq1);
	TestEqual(TEXT("Tiefe Trupp"), T.Model.GetDepth(T.Ft1), 2);
	TestTrue(TEXT("Trupp im Teilbaum des Zuges"), T.Model.IsInSubtree(T.Plt, T.Ft1));
	TestFalse(TEXT("Trupp 1 nicht im Teilbaum Gruppe 2"), T.Model.IsInSubtree(T.Sq2, T.Ft1));

	FMilOrgId Bad;
	TestEqual(TEXT("Unbekannter Parent"), T.Model.AddOrg(TEXT("X"), MilOrgTest::Squad(), FMilOrgId(999), Bad), EMilOrgResult::NotFound);
	TestFalse(TEXT("Keine ID bei Fehler"), Bad.IsValid());

	// Umhaengen
	TestEqual(TEXT("Trupp 1 zu Gruppe 2"), T.Model.SetParent(T.Ft1, T.Sq2), EMilOrgResult::Ok);
	TestEqual(TEXT("Gruppe 1 ohne Kinder"), T.Model.FindOrg(T.Sq1)->Children.Num(), 0);
	TestEqual(TEXT("Gruppe 2 mit 2 Kindern"), T.Model.FindOrg(T.Sq2)->Children.Num(), 2);
	TestEqual(TEXT("Zur Wurzel machen"), T.Model.SetParent(T.Sq1, FMilOrgId()), EMilOrgResult::Ok);
	TestEqual(TEXT("Zwei Wurzeln"), T.Model.GetRootOrgs().Num(), 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgCycleTest, "MilSim.Core.Organization.CyclePrevention",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgCycleTest::RunTest(const FString& Parameters)
{
	MilOrgTest::FSmallTree T;
	TestEqual(TEXT("Selbst als Parent"), T.Model.SetParent(T.Sq1, T.Sq1), EMilOrgResult::WouldCreateCycle);
	TestEqual(TEXT("Nachfahre als Parent"), T.Model.SetParent(T.Plt, T.Ft1), EMilOrgResult::WouldCreateCycle);
	TestEqual(TEXT("Struktur unveraendert"), T.Model.FindOrg(T.Plt)->Parent, FMilOrgId());
	TestEqual(TEXT("Unbekannte Org"), T.Model.SetParent(FMilOrgId(999), T.Plt), EMilOrgResult::NotFound);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgEchelonRulesTest, "MilSim.Core.Organization.EchelonRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgEchelonRulesTest::RunTest(const FString& Parameters)
{
	FMilEchelonRules Rules;
	Rules.AllowedChildren.Add(MilOrgTest::Platoon(), FGameplayTagContainer(MilOrgTest::Squad()));
	Rules.AllowedChildren.Add(MilOrgTest::Squad(), FGameplayTagContainer(MilOrgTest::Fireteam()));

	FMilOrganizationModel Model;
	Model.SetEchelonRules(Rules);

	FMilOrgId Plt, Sq, Ft, Bad;
	TestEqual(TEXT("Zug als Wurzel"), Model.AddOrg(TEXT("Zug"), MilOrgTest::Platoon(), FMilOrgId(), Plt), EMilOrgResult::Ok);
	TestEqual(TEXT("Gruppe unter Zug erlaubt"), Model.AddOrg(TEXT("Gruppe"), MilOrgTest::Squad(), Plt, Sq), EMilOrgResult::Ok);
	TestEqual(TEXT("Trupp unter Gruppe erlaubt"), Model.AddOrg(TEXT("Trupp"), MilOrgTest::Fireteam(), Sq, Ft), EMilOrgResult::Ok);
	TestEqual(TEXT("Trupp direkt unter Zug verboten"), Model.AddOrg(TEXT("Trupp2"), MilOrgTest::Fireteam(), Plt, Bad), EMilOrgResult::EchelonNotAllowed);
	TestEqual(TEXT("Zug unter Trupp verboten"), Model.AddOrg(TEXT("Zug2"), MilOrgTest::Platoon(), Ft, Bad), EMilOrgResult::EchelonNotAllowed);
	TestEqual(TEXT("Umhaengen Trupp unter Zug verboten"), Model.SetParent(Ft, Plt), EMilOrgResult::EchelonNotAllowed);
	TestEqual(TEXT("Anzahl unveraendert"), Model.NumOrgs(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgUnitsTest, "MilSim.Core.Organization.UnitsAndCommander",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgUnitsTest::RunTest(const FString& Parameters)
{
	MilOrgTest::FSmallTree T;
	const FMilUnitId Leader(1), U2(2), U3(3), U4(4);

	TestEqual(TEXT("Zuordnen"), T.Model.AssignUnit(Leader, T.Ft1), EMilOrgResult::Ok);
	T.Model.AssignUnit(U2, T.Ft1);
	T.Model.AssignUnit(U3, T.Ft2);
	T.Model.AssignUnit(U4, T.Sq2);
	TestEqual(TEXT("Ungueltige Einheit"), T.Model.AssignUnit(FMilUnitId(), T.Ft1), EMilOrgResult::InvalidId);

	TArray<FMilUnitId> All;
	T.Model.CollectUnitsRecursive(T.Plt, All);
	TestEqual(TEXT("Zug enthaelt alle 4"), All.Num(), 4);
	TestEqual(TEXT("Stabile Reihenfolge (Tiefensuche)"), All[0], Leader);

	TArray<FMilUnitId> Sq2Units;
	T.Model.CollectUnitsRecursive(T.Sq2, Sq2Units);
	TestEqual(TEXT("Gruppe 2 enthaelt U3 und U4"), Sq2Units.Num(), 2);

	// Verschieben: Einheit nur in einer Organisation
	T.Model.AssignUnit(U2, T.Ft2);
	TestEqual(TEXT("U2 verschoben"), T.Model.GetOrgOfUnit(U2), T.Ft2);
	TestEqual(TEXT("Trupp 1 hat nur noch Leader"), T.Model.FindOrg(T.Ft1)->Units.Num(), 1);
	TestEqual(TEXT("Zuordnungen gesamt"), T.Model.NumAssignedUnits(), 4);

	// Befehlshaber
	TestEqual(TEXT("Zugfuehrer aus Teilbaum"), T.Model.SetCommander(T.Plt, Leader), EMilOrgResult::Ok);
	TestEqual(TEXT("Gruppe 2 kann Leader nicht fuehren lassen"), T.Model.SetCommander(T.Sq2, Leader), EMilOrgResult::UnitNotInSubtree);
	TestEqual(TEXT("Gruppe 1 Fuehrer"), T.Model.SetCommander(T.Sq1, Leader), EMilOrgResult::Ok);

	// Verschieben innerhalb des Zuges: Zugfuehrer bleibt, Gruppenfuehrer 1 wird entfernt
	T.Model.AssignUnit(Leader, T.Sq2);
	TestEqual(TEXT("Zugfuehrer bleibt"), T.Model.FindOrg(T.Plt)->Commander, Leader);
	TestFalse(TEXT("Gruppe 1 verliert Fuehrer"), T.Model.FindOrg(T.Sq1)->Commander.IsValid());

	// Umhaengen der Gruppe aus dem Zug: Zugfuehrer liegt danach ausserhalb
	T.Model.SetParent(T.Sq2, FMilOrgId());
	TestFalse(TEXT("Zug verliert Fuehrer nach Umhaengen"), T.Model.FindOrg(T.Plt)->Commander.IsValid());

	T.Model.SetCommander(T.Sq2, Leader);
	T.Model.UnassignUnit(Leader);
	TestFalse(TEXT("Freigeben entfernt Befehlshaber"), T.Model.FindOrg(T.Sq2)->Commander.IsValid());
	TestFalse(TEXT("Leader ohne Organisation"), T.Model.GetOrgOfUnit(Leader).IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgRemoveTest, "MilSim.Core.Organization.RemoveSubtree",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgRemoveTest::RunTest(const FString& Parameters)
{
	MilOrgTest::FSmallTree T;
	const FMilUnitId U1(1), U2(2), U3(3);
	T.Model.AssignUnit(U1, T.Ft1);
	T.Model.AssignUnit(U2, T.Sq1);
	T.Model.AssignUnit(U3, T.Ft2);
	T.Model.SetCommander(T.Plt, U1);

	TArray<FMilUnitId> Released;
	TestEqual(TEXT("Gruppe 1 entfernen"), T.Model.RemoveOrg(T.Sq1, &Released), EMilOrgResult::Ok);
	TestEqual(TEXT("Gruppe + Trupp entfernt"), T.Model.NumOrgs(), 3);
	TestEqual(TEXT("Zwei Einheiten freigegeben"), Released.Num(), 2);
	TestFalse(TEXT("U1 ohne Organisation"), T.Model.GetOrgOfUnit(U1).IsValid());
	TestEqual(TEXT("U3 unberuehrt"), T.Model.GetOrgOfUnit(U3), T.Ft2);
	TestEqual(TEXT("Zug hat 1 Gruppe"), T.Model.FindOrg(T.Plt)->Children.Num(), 1);
	TestFalse(TEXT("Zugfuehrer (U1) entfernt"), T.Model.FindOrg(T.Plt)->Commander.IsValid());
	TestNull(TEXT("Trupp 1 weg"), T.Model.FindOrg(T.Ft1));

	FMilOrgId NewId;
	T.Model.AddOrg(TEXT("Neu"), MilOrgTest::Squad(), T.Plt, NewId);
	TestTrue(TEXT("IDs werden nicht wiederverwendet"), NewId.Value > T.Ft2.Value);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
