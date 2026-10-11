#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilOrganizationModel.h"

#if WITH_DEV_AUTOMATION_TESTS

// Einzeln befehligter Unterverband: eigene Formations-Wurzel, nicht mehr Teil der Formation des Vorgesetzten.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationIndependenceTest, "MilSim.Core.Formation.IndependentSubOrg",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationIndependenceTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;

	// Zug (Fuehrer U1) -> Gruppe A (U2 Fuehrer, U3), Gruppe B (U4 Fuehrer, U5)
	FMilOrganizationModel Model;
	FMilOrgId Plt, SqA, SqB;
	Model.AddOrg(TEXT("Zug"), FGameplayTag(), FMilOrgId(), Plt);
	Model.AddOrg(TEXT("A"), FGameplayTag(), Plt, SqA);
	Model.AddOrg(TEXT("B"), FGameplayTag(), Plt, SqB);
	Model.AssignUnit(FMilUnitId(1), Plt); Model.SetCommander(Plt, FMilUnitId(1));
	Model.AssignUnit(FMilUnitId(2), SqA); Model.AssignUnit(FMilUnitId(3), SqA); Model.SetCommander(SqA, FMilUnitId(2));
	Model.AssignUnit(FMilUnitId(4), SqB); Model.AssignUnit(FMilUnitId(5), SqB); Model.SetCommander(SqB, FMilUnitId(4));

	FMilFormationParams Line;
	Line.Shape = EMilFormationShape::Line;
	auto Lookup = [&](FMilOrgId) { return Line; };
	auto All = [](FMilUnitId) { return true; };
	auto AnchorOf = [](const TArray<FFollowAssignment>& A, uint32 Unit)
	{
		const FFollowAssignment* Found = A.FindByPredicate([Unit](const FFollowAssignment& X) { return X.Unit == FMilUnitId(Unit); });
		return Found ? Found->Anchor : FMilUnitId(999);
	};

	TArray<FFollowAssignment> Assignments;
	BuildFollowAssignments(Model, Lookup, All, Assignments);
	TestEqual(TEXT("Normal: Gruppenfuehrer A folgt dem Zugfuehrer"), AnchorOf(Assignments, 2), FMilUnitId(1));

	// Gruppe A handelt selbststaendig
	Model.SetIndependent(SqA, true);
	BuildFollowAssignments(Model, Lookup, All, Assignments);
	TestEqual(TEXT("Jede Einheit genau einmal"), Assignments.Num(), 5);
	TestFalse(TEXT("Gruppenfuehrer A ist eigene Wurzel"), AnchorOf(Assignments, 2).IsValid());
	TestEqual(TEXT("Mitglied folgt weiter seinem Gruppenfuehrer"), AnchorOf(Assignments, 3), FMilUnitId(2));
	TestEqual(TEXT("Gruppe B bleibt in der Zugformation"), AnchorOf(Assignments, 4), FMilUnitId(1));

	// Zugformation ohne Gruppe A: Gruppe B rueckt auf den ersten Platz
	const FOrgFormation Formation = ComputeOrgFormation(Model, Plt, Lookup, All);
	TestEqual(TEXT("Zugformation ohne die selbststaendige Gruppe (3 Einheiten)"), Formation.UnitOffsets.Num(), 3);

	// Zugfuehrer ausgefallen und Zug ohne direkte Einheiten: Anker darf nicht aus der selbststaendigen Gruppe kommen
	auto WithoutLeader = [](FMilUnitId U) { return U != FMilUnitId(1); };
	TestEqual(TEXT("Ersatzanker aus nicht-selbststaendiger Gruppe"), FindAnchorUnit(Model, Plt, WithoutLeader), FMilUnitId(4));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
