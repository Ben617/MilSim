#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilOrganizationModel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationShapesP4Test, "MilSim.Core.Formation.ShapesP4",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationShapesP4Test::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	TArray<FExtent> Points;
	Points.SetNum(5); // Einzelsoldaten (Ausdehnung 0)
	TArray<FVector2D> Offsets;

	FMilFormationParams Params;
	Params.Spacing = 400.f;
	Params.DepthSpacing = 300.f;

	Params.Shape = EMilFormationShape::EchelonRight;
	LayoutElements(Params, Points, Offsets);
	bool bDiagonal = true;
	for (int32 i = 1; i < Offsets.Num(); ++i)
	{
		bDiagonal &= FMath::IsNearlyEqual(Offsets[i].Y, 400.f * i) && FMath::IsNearlyEqual(Offsets[i].X, -300.f * i);
	}
	TestTrue(TEXT("Staffel rechts: je Element 4 m rechts, 3 m hinten"), bDiagonal);

	Params.Shape = EMilFormationShape::EchelonLeft;
	LayoutElements(Params, Points, Offsets);
	TestTrue(TEXT("Staffel links gespiegelt"), FMath::IsNearlyEqual(Offsets[2].Y, -800.f) && FMath::IsNearlyEqual(Offsets[2].X, -600.f));

	Params.Shape = EMilFormationShape::DoubleColumn;
	LayoutElements(Params, Points, Offsets);
	TestTrue(TEXT("Doppelkolonne: Fuehrer vorne"), Offsets[0].IsNearlyZero());
	TestTrue(TEXT("Doppelkolonne: erstes Paar links/rechts auf gleicher Hoehe"),
		Offsets[1].Y < 0.f && Offsets[2].Y > 0.f && FMath::IsNearlyEqual(Offsets[1].X, Offsets[2].X) && Offsets[1].X < 0.f);
	TestTrue(TEXT("Doppelkolonne: zweites Paar weiter hinten"), Offsets[3].X < Offsets[1].X && FMath::IsNearlyEqual(Offsets[3].Y, Offsets[1].Y));

	// Elemente mit Ausdehnung halten Randabstand auch in der Staffel
	TArray<FExtent> Wide;
	Wide.SetNum(2);
	Wide[1].MinY = -200.f; Wide[1].MaxY = 200.f; Wide[1].MinX = -500.f;
	Params.Shape = EMilFormationShape::EchelonRight;
	LayoutElements(Params, Wide, Offsets);
	TestTrue(TEXT("Staffel: Rand des breiten Elements 4 m neben dem Fuehrer"), FMath::IsNearlyEqual(Offsets[1].Y + Wide[1].MinY, 400.f));

	// Gierige Platzzuordnung
	const FVector2D Positions[] = { FVector2D(0.f, 100.f), FVector2D(0.f, -100.f), FVector2D(-500.f, 0.f) };
	const FVector2D Slots[] = { FVector2D(0.f, -90.f), FVector2D(-480.f, 10.f), FVector2D(0.f, 90.f) };
	TArray<int32> SlotOf;
	AssignNearestSlots(Positions, Slots, SlotOf);
	TestEqual(TEXT("Element 0 -> naechster Platz 2"), SlotOf[0], 2);
	TestEqual(TEXT("Element 1 -> Platz 0"), SlotOf[1], 0);
	TestEqual(TEXT("Element 2 -> Platz 1"), SlotOf[2], 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationPoseAssignmentTest, "MilSim.Core.Formation.PoseAssignment",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationPoseAssignmentTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	auto Tag = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); };

	// Gruppe (Fuehrer) mit zwei gleich grossen Trupps (je 2 Soldaten)
	FMilOrganizationModel Model;
	FMilOrgId Squad, TeamA, TeamB;
	Model.AddOrg(TEXT("Gruppe"), Tag(TEXT("MilSim.Echelon.Squad")), FMilOrgId(), Squad);
	Model.AddOrg(TEXT("Trupp A"), Tag(TEXT("MilSim.Echelon.Fireteam")), Squad, TeamA);
	Model.AddOrg(TEXT("Trupp B"), Tag(TEXT("MilSim.Echelon.Fireteam")), Squad, TeamB);
	const FMilUnitId Leader(1), A1(2), A2(3), B1(4), B2(5);
	Model.AssignUnit(Leader, Squad);
	Model.SetCommander(Squad, Leader);
	Model.AssignUnit(A1, TeamA); Model.AssignUnit(A2, TeamA); Model.SetCommander(TeamA, A1);
	Model.AssignUnit(B1, TeamB); Model.AssignUnit(B2, TeamB); Model.SetCommander(TeamB, B1);

	FMilFormationParams LineParams;
	LineParams.Shape = EMilFormationShape::Line;
	LineParams.Spacing = 400.f;
	auto Params = [&LineParams](FMilOrgId) { return LineParams; };
	auto All = [](FMilUnitId) { return true; };

	// Ohne Lage: Trupp A rechts (erstes Element), Trupp B links
	TArray<FFollowAssignment> Plain;
	BuildFollowAssignments(Model, Params, All, Plain);
	auto OffsetOf = [](const TArray<FFollowAssignment>& List, FMilUnitId Unit)
	{
		const FFollowAssignment* Found = List.FindByPredicate([Unit](const FFollowAssignment& F) { return F.Unit == Unit; });
		return Found ? Found->Offset : FVector2D(NAN, NAN);
	};
	TestTrue(TEXT("Ohne Lage: Trupp A rechts"), OffsetOf(Plain, A1).Y > 0.f);
	TestTrue(TEXT("Ohne Lage: Trupp B links"), OffsetOf(Plain, B1).Y < 0.f);

	// Mit Lage: Trupp A steht links, Trupp B rechts (Fuehrer bei 0,0 mit Blick +X) -> Plaetze getauscht
	TMap<FMilUnitId, FVector2D> Locations;
	Locations.Add(Leader, FVector2D(0.f, 0.f));
	Locations.Add(A1, FVector2D(0.f, -800.f)); Locations.Add(A2, FVector2D(-100.f, -900.f));
	Locations.Add(B1, FVector2D(0.f, 800.f)); Locations.Add(B2, FVector2D(-100.f, 900.f));
	TArray<FFollowAssignment> Posed;
	BuildFollowAssignments(Model, Params, All, [&Locations](FMilUnitId Unit, FVector2D& OutLocation, float& OutYaw)
	{
		const FVector2D* Found = Locations.Find(Unit);
		if (!Found) { return false; }
		OutLocation = *Found;
		OutYaw = 0.f;
		return true;
	}, Posed);
	TestTrue(TEXT("Mit Lage: Trupp A links"), OffsetOf(Posed, A1).Y < 0.f);
	TestTrue(TEXT("Mit Lage: Trupp B rechts"), OffsetOf(Posed, B1).Y > 0.f);
	TestEqual(TEXT("Gleiche Zahl Zuordnungen"), Posed.Num(), Plain.Num());
	TestTrue(TEXT("Gleiche Platzmenge (getauscht)"), OffsetOf(Posed, A1).Equals(OffsetOf(Plain, B1)) && OffsetOf(Posed, B1).Equals(OffsetOf(Plain, A1)));
	return true;
}


// P5-M0: Teil-Neuberechnung je oberstem Verband liefert fuer diese Verbaende dasselbe wie der Gesamtaufbau
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationPartialRebuildTest, "MilSim.Core.Formation.PartialRebuild",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationPartialRebuildTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	FMilOrganizationModel Model;
	TArray<FMilOrgId> Roots;
	uint32 NextUnit = 1;
	for (int32 r = 0; r < 3; ++r)
	{
		FMilOrgId Root, Team;
		Model.AddOrg(FString::Printf(TEXT("Gruppe %d"), r), FGameplayTag(), FMilOrgId(), Root);
		Model.AddOrg(TEXT("Trupp"), FGameplayTag(), Root, Team);
		const FMilUnitId Leader(NextUnit++);
		Model.AssignUnit(Leader, Root);
		Model.SetCommander(Root, Leader);
		for (int32 i = 0; i < 3; ++i) { Model.AssignUnit(FMilUnitId(NextUnit++), Team); }
		Roots.Add(Root);
	}
	FMilFormationParams LineParams;
	LineParams.Shape = EMilFormationShape::Line;
	LineParams.Spacing = 400.f;
	auto Params = [&LineParams](FMilOrgId) { return LineParams; };
	auto All = [](FMilUnitId) { return true; };
	auto Pose = [](FMilUnitId Unit, FVector2D& OutLocation, float& OutYaw)
	{
		OutLocation = FVector2D(Unit.Value * 100.0, (Unit.Value % 3) * 250.0);
		OutYaw = 0.f;
		return true;
	};
	TArray<FFollowAssignment> Full, Partial;
	BuildFollowAssignments(Model, Params, All, Pose, Full);
	BuildFollowAssignmentsForRoots(Model, Params, All, Pose, { Roots[1] }, Partial);
	TArray<FMilUnitId> RootUnits;
	Model.CollectUnitsRecursive(Roots[1], RootUnits);
	TestEqual(TEXT("Nur Einheiten des Verbandes"), Partial.Num(), RootUnits.Num());
	for (const FFollowAssignment& P : Partial)
	{
		TestTrue(TEXT("Einheit gehoert zum Verband"), RootUnits.Contains(P.Unit));
		const FFollowAssignment* F = Full.FindByPredicate([&P](const FFollowAssignment& A) { return A.Unit == P.Unit; });
		TestTrue(TEXT("Gleich wie Gesamtaufbau"), F && F->Anchor == P.Anchor && F->Offset.Equals(P.Offset, 0.01));
	}
	BuildFollowAssignmentsForRoots(Model, Params, All, Pose, { Roots[0], Roots[2] }, Partial);
	TestEqual(TEXT("Zwei Verbaende"), Partial.Num(), 8);
	TestEqual(TEXT("Erster Wurzelanker zuerst (Modellreihenfolge)"), Partial[0].Unit, FMilUnitId(1));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
