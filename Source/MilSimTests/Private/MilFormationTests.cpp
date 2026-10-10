#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilGameplayTags.h"
#include "MilMovement.h"
#include "MilOrganizationModel.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilFormationTest
{
	static FMilFormationParams Params(EMilFormationShape Shape, float S = 400.f, float D = 300.f)
	{
		FMilFormationParams P;
		P.Shape = Shape;
		P.Spacing = S;
		P.DepthSpacing = D;
		return P;
	}

	static float MinPairDistance(const TArray<FVector2D>& Points)
	{
		float Min = TNumericLimits<float>::Max();
		for (int32 a = 0; a < Points.Num(); ++a)
			for (int32 b = a + 1; b < Points.Num(); ++b)
				Min = FMath::Min(Min, static_cast<float>(FVector2D::Distance(Points[a], Points[b])));
		return Min;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationShapesTest, "MilSim.Core.Formation.Shapes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationShapesTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	using namespace MilFormationTest;
	TArray<FExtent> Points;
	Points.SetNum(5); // 5 Einzeleinheiten
	TArray<FVector2D> Offsets;

	LayoutElements(Params(EMilFormationShape::Line), Points, Offsets);
	TestEqual(TEXT("Linie: Fuehrer am Ursprung"), Offsets[0], FVector2D::ZeroVector);
	TestEqual(TEXT("Linie: 1. rechts"), Offsets[1], FVector2D(0, 400));
	TestEqual(TEXT("Linie: 2. links"), Offsets[2], FVector2D(0, -400));
	TestEqual(TEXT("Linie: 3. weiter rechts"), Offsets[3], FVector2D(0, 800));

	LayoutElements(Params(EMilFormationShape::Column), Points, Offsets);
	TestEqual(TEXT("Kolonne: hintereinander"), Offsets[4], FVector2D(-1200, 0));

	LayoutElements(Params(EMilFormationShape::Wedge), Points, Offsets);
	TestEqual(TEXT("Keil: 1. rechts hinten"), Offsets[1], FVector2D(-300, 400));
	TestEqual(TEXT("Keil: 2. links hinten"), Offsets[2], FVector2D(-300, -400));
	TestEqual(TEXT("Keil: 3. zweite Staffel rechts"), Offsets[3], FVector2D(-600, 800));
	TestTrue(TEXT("Keil: Mindestabstand"), MinPairDistance(Offsets) >= 400.f);

	LayoutElements(Params(EMilFormationShape::Block, 350, 350), Points, Offsets);
	TestEqual(TEXT("Block: Fuehrer am Ursprung"), Offsets[0], FVector2D::ZeroVector);
	TestTrue(TEXT("Block: Mindestabstand"), MinPairDistance(Offsets) >= 349.f);
	bool bAllBehindOrBeside = true;
	for (const FVector2D& O : Offsets) { bAllBehindOrBeside &= O.X <= 0.1; }
	TestTrue(TEXT("Block: Fuehrer in der vordersten Reihe"), bAllBehindOrBeside);

	// Elemente mit Ausdehnung: Raender halten Abstand
	TArray<FExtent> Wide;
	Wide.SetNum(3);
	Wide[1].MinY = -500.f; Wide[1].MaxY = 500.f;
	Wide[2].MinY = -200.f; Wide[2].MaxY = 300.f; Wide[2].MinX = -900.f;
	LayoutElements(Params(EMilFormationShape::Line, 400), Wide, Offsets);
	TestEqual(TEXT("Breites Element rechts: Rand 400 cm vom Fuehrer"), Offsets[1].Y + Wide[1].MinY, 400.0);
	TestEqual(TEXT("Element links: Rand 400 cm vom Fuehrer"), Offsets[2].Y + Wide[2].MaxY, -400.0);
	LayoutElements(Params(EMilFormationShape::Column, 400, 400), Wide, Offsets);
	TestEqual(TEXT("Kolonne mit Tiefe: Abstand zum Hinterrand des Vorgaengers"), Offsets[2].X + Wide[2].MaxX, Offsets[1].X + Wide[1].MinX - 400.0);

	TestTrue(TEXT("Drehung 90 Grad: vorne -> +Y"), RotateOffset(FVector2D(100, 0), 90.f).Equals(FVector(0, 100, 0), 0.01));
	TestTrue(TEXT("Drehung 90 Grad: rechts -> -X"), RotateOffset(FVector2D(0, 100), 90.f).Equals(FVector(-100, 0, 0), 0.01));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationHierarchyTest, "MilSim.Core.Formation.Hierarchy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationHierarchyTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	using namespace MilFormationTest;

	// Gruppe (Fuehrer U1) -> Trupp A (U2 Fuehrer, U3, U4), Trupp B (U5 Fuehrer, U6)
	FMilOrganizationModel Model;
	FMilOrgId Sq, TeamA, TeamB;
	Model.AddOrg(TEXT("Gruppe"), FGameplayTag(), FMilOrgId(), Sq);
	Model.AddOrg(TEXT("A"), FGameplayTag(), Sq, TeamA);
	Model.AddOrg(TEXT("B"), FGameplayTag(), Sq, TeamB);
	Model.AssignUnit(FMilUnitId(1), Sq); Model.SetCommander(Sq, FMilUnitId(1));
	for (uint32 U : { 2u, 3u, 4u }) { Model.AssignUnit(FMilUnitId(U), TeamA); }
	Model.SetCommander(TeamA, FMilUnitId(2));
	Model.AssignUnit(FMilUnitId(6), TeamB); Model.AssignUnit(FMilUnitId(5), TeamB);
	Model.SetCommander(TeamB, FMilUnitId(5));

	auto Lookup = [&](FMilOrgId Org) { return Org == Sq ? Params(EMilFormationShape::Column, 400, 400) : Params(EMilFormationShape::Wedge, 400, 300); };
	auto All = [](FMilUnitId) { return true; };

	TestEqual(TEXT("Anker der Gruppe = Befehlshaber"), FindAnchorUnit(Model, Sq, All), FMilUnitId(1));
	TestEqual(TEXT("Anker Trupp B = Befehlshaber (nicht erste Einheit)"), FindAnchorUnit(Model, TeamB, All), FMilUnitId(5));

	TArray<FFollowAssignment> Assignments;
	BuildFollowAssignments(Model, Lookup, All, Assignments);
	TestEqual(TEXT("Jede Einheit genau einmal"), Assignments.Num(), 6);
	TestEqual(TEXT("Wurzelanker zuerst"), Assignments[0].Unit, FMilUnitId(1));
	TestFalse(TEXT("Wurzelanker folgt niemandem"), Assignments[0].Anchor.IsValid());

	TMap<FMilUnitId, int32> Order;
	for (int32 i = 0; i < Assignments.Num(); ++i) { Order.Add(Assignments[i].Unit, i); }
	for (const FFollowAssignment& A : Assignments)
	{
		if (A.Anchor.IsValid())
		{
			TestTrue(TEXT("Anker steht vor seinem Folger"), Order[A.Anchor] < Order[A.Unit]);
		}
	}
	const FFollowAssignment* U3 = Assignments.FindByPredicate([](const FFollowAssignment& A) { return A.Unit == FMilUnitId(3); });
	const FFollowAssignment* U2 = Assignments.FindByPredicate([](const FFollowAssignment& A) { return A.Unit == FMilUnitId(2); });
	TestEqual(TEXT("Truppmitglied folgt Truppfuehrer"), U3->Anchor, FMilUnitId(2));
	TestEqual(TEXT("Truppfuehrer folgt Gruppenfuehrer"), U2->Anchor, FMilUnitId(1));
	TestTrue(TEXT("Trupp A hinter dem Gruppenfuehrer (Kolonne)"), U2->Offset.X < 0.0);

	// Gesamtformation: keine Ueberlappung zwischen den Trupps
	const FOrgFormation Formation = ComputeOrgFormation(Model, Sq, Lookup, All);
	TestEqual(TEXT("Alle 6 Einheiten mit Sollversatz"), Formation.UnitOffsets.Num(), 6);
	TArray<FVector2D> Points;
	for (const auto& Pair : Formation.UnitOffsets) { Points.Add(Pair.Value); }
	TestTrue(FString::Printf(TEXT("Mindestabstand in verschachtelter Formation (%.0f)"), MinPairDistance(Points)), MinPairDistance(Points) >= 399.f);
	TestTrue(TEXT("Mittelpunkt hinter dem Fuehrer"), Formation.Center.X < 0.0);

	// Abgekoppelter Befehlshaber: naechste Einheit wird Anker, er selbst faellt heraus
	auto WithoutU2 = [](FMilUnitId U) { return U != FMilUnitId(2); };
	TestEqual(TEXT("Ersatzanker"), FindAnchorUnit(Model, TeamA, WithoutU2), FMilUnitId(3));
	BuildFollowAssignments(Model, Lookup, WithoutU2, Assignments);
	TestEqual(TEXT("Abgekoppelte Einheit nicht enthalten"), Assignments.Num(), 5);

	// Verband ohne direkte Einheiten: Anker kommt aus der ersten Untereinheit
	FMilOrganizationModel Model2;
	FMilOrgId Plt, Sub;
	Model2.AddOrg(TEXT("Zug"), FGameplayTag(), FMilOrgId(), Plt);
	Model2.AddOrg(TEXT("Sub"), FGameplayTag(), Plt, Sub);
	Model2.AssignUnit(FMilUnitId(9), Sub);
	TestEqual(TEXT("Anker aus Untereinheit"), FindAnchorUnit(Model2, Plt, All), FMilUnitId(9));
	BuildFollowAssignments(Model2, Lookup, All, Assignments);
	TestEqual(TEXT("Nur ein Eintrag (Wurzelanker)"), Assignments.Num(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFollowStepTest, "MilSim.Core.Formation.FollowStep",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFollowStepTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Movement;
	TArray<FMilUnitTransform> T; T.SetNum(2);
	TArray<FMilUnitMovement> M; M.SetNum(2);
	TArray<FMilUnitOrderState> O; O.SetNum(2);
	TArray<FMilUnitPath> P; P.SetNum(2);
	TArray<FMilUnitStats> S; S.SetNum(2);
	for (FMilUnitOrderState& State : O) { State.State = MilSimTags::UnitState_Idle; }

	// Anker 0 steht bei (0,0) mit Blick +Y; Folger 1 soll 300 cm hinter ihm stehen -> (0,-300)
	T[0].Yaw = 90.f;
	T[1].Location = FVector(1000, 0, 0);
	const TArray<FFollowEntry> Entries = { { 1, 0, FVector2D(-300, 0) } };
	const FFollowParams Params;
	TArray<int32> Settled;

	FollowStep(T, M, O, P, S, Entries, 0.05f, Params, Settled);
	TestEqual(TEXT("Folger wechselt auf Bewegung"), O[1].State, MilSimTags::UnitState_Moving.GetTag());
	TestTrue(TEXT("Aufholgeschwindigkeit begrenzt"), M[1].Velocity.Size() <= S[1].FastMoveSpeed * Params.MaxSpeedFactor + 0.1f);

	for (int32 i = 0; i < 400 && Settled.IsEmpty(); ++i)
	{
		FollowStep(T, M, O, P, S, Entries, 0.05f, Params, Settled);
	}
	TestEqual(TEXT("Platz eingenommen und gemeldet"), Settled.Num(), 1);
	TestTrue(FString::Printf(TEXT("Am Sollplatz (%s)"), *T[1].Location.ToCompactString()), FVector::Dist2D(T[1].Location, FVector(0, -300, 0)) <= Params.SettleTolerance);
	TestEqual(TEXT("Idle nach Ankunft"), O[1].State, MilSimTags::UnitState_Idle.GetTag());

	// Anker bewegt sich: Folger bleibt in Bewegung, auch wenn er auf dem Platz ist
	Settled.Reset();
	P[0].Waypoints = { FVector(0, 5000, 0) };
	O[0].State = MilSimTags::UnitState_Moving;
	FollowStep(T, M, O, P, S, Entries, 0.05f, Params, Settled);
	TestEqual(TEXT("Mit fahrendem Anker in Bewegung"), O[1].State, MilSimTags::UnitState_Moving.GetTag());
	TestTrue(TEXT("Keine Meldung waehrend der Anker faehrt"), Settled.IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrgFormTeamModelTest, "MilSim.Core.Organization.CommonAncestorAndFormation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilOrgFormTeamModelTest::RunTest(const FString& Parameters)
{
	FMilOrganizationModel Model;
	FMilOrgId Plt, Sq1, Sq2, Ft1;
	Model.AddOrg(TEXT("Zug"), FGameplayTag(), FMilOrgId(), Plt);
	Model.AddOrg(TEXT("G1"), FGameplayTag(), Plt, Sq1);
	Model.AddOrg(TEXT("G2"), FGameplayTag(), Plt, Sq2);
	Model.AddOrg(TEXT("T1"), FGameplayTag(), Sq1, Ft1);
	Model.AssignUnit(FMilUnitId(1), Ft1);
	Model.AssignUnit(FMilUnitId(2), Ft1);
	Model.AssignUnit(FMilUnitId(3), Sq1);
	Model.AssignUnit(FMilUnitId(4), Sq2);

	TestEqual(TEXT("Gleicher Trupp"), Model.FindLowestCommonAncestor({ FMilUnitId(1), FMilUnitId(2) }), Ft1);
	TestEqual(TEXT("Trupp + Gruppe"), Model.FindLowestCommonAncestor({ FMilUnitId(1), FMilUnitId(3) }), Sq1);
	TestEqual(TEXT("Verschiedene Gruppen"), Model.FindLowestCommonAncestor({ FMilUnitId(2), FMilUnitId(4) }), Plt);
	TestFalse(TEXT("Unbekannte Einheit"), Model.FindLowestCommonAncestor({ FMilUnitId(1), FMilUnitId(99) }).IsValid());

	TArray<FMilOrgId> Top;
	Model.FindTopOrgsFullyCovered({ FMilUnitId(1), FMilUnitId(2), FMilUnitId(3) }, Top);
	TestEqual(TEXT("Oberster abgedeckter Verband ist G1"), Top, TArray<FMilOrgId>({ Sq1 }));

	const FGameplayTag Wedge = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.Wedge"));
	TestEqual(TEXT("Formation setzen"), Model.SetFormation(Sq1, Wedge), EMilOrgResult::Ok);
	TestEqual(TEXT("Formation gespeichert"), Model.FindOrg(Sq1)->Formation, Wedge);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
