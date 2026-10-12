#include "Misc/AutomationTest.h"
#include "GameplayTagContainer.h"
#include "MilEchelonDefinition.h"
#include "MilFormationLayout.h"
#include "MilOrganizationModel.h"

#if WITH_DEV_AUTOMATION_TESTS

// Formationskapitel (F-M2/F-M3/F-M4): neue Formen, Blickrichtung je Platz
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationChapterShapesTest, "MilSim.Core.Formation.ChapterShapes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationChapterShapesTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	TArray<FExtent> Nine;
	Nine.SetNum(9);
	TArray<FVector2D> Offsets;
	TArray<float> Facings;
	FMilFormationParams Params;
	Params.Spacing = 500.f;
	Params.DepthSpacing = 500.f;

	// Schuetzenreihe: Fuehrer nach dem ersten Drittel, Zickzack, Sektoren
	Params.Shape = EMilFormationShape::File;
	Params.Jitter = 100.f;
	Params.Facing = EMilFormationFacing::Sectors;
	LayoutElements(Params, Nine, Offsets, &Facings);
	int32 Ahead = 0, Behind = 0;
	bool bZigzag = true;
	for (int32 i = 1; i < Offsets.Num(); ++i)
	{
		Ahead += Offsets[i].X > 1.f ? 1 : 0;
		Behind += Offsets[i].X < -1.f ? 1 : 0;
		bZigzag &= FMath::IsNearlyEqual(FMath::Abs(Offsets[i].Y - Offsets[0].Y), 0.f, 1.f) || FMath::IsNearlyEqual(FMath::Abs(Offsets[i].Y - Offsets[0].Y), 200.f, 1.f);
	}
	TestEqual(TEXT("Schuetzenreihe: 3 vor dem Fuehrer"), Ahead, 3);
	TestEqual(TEXT("Schuetzenreihe: 5 hinter dem Fuehrer"), Behind, 5);
	TestTrue(TEXT("Schuetzenreihe: Zickzack +-1 m"), bZigzag);
	int32 Front = 0, Back = 0;
	for (int32 i = 1; i < Offsets.Num(); ++i)
	{
		Front = Offsets[i].X > Offsets[Front].X ? i : Front;
		Back = Offsets[i].X < Offsets[Back].X ? i : Back;
	}
	TestEqual(TEXT("Schuetzenreihe: Erster blickt nach vorn"), Facings[Front], 0.f);
	TestEqual(TEXT("Schuetzenreihe: Letzter blickt nach hinten"), Facings[Back], 180.f);
	TestTrue(TEXT("Schuetzenreihe: Letzter ist das letzte Element (Stellvertreter)"), Back == Offsets.Num() - 1);
	bool bSides = true;
	for (int32 i = 0; i < Offsets.Num(); ++i)
	{
		if (i != Front && i != Back)
		{
			bSides &= FMath::IsNearlyEqual(FMath::Abs(Facings[i]), 90.f);
		}
	}
	TestTrue(TEXT("Schuetzenreihe: dazwischen seitlich"), bSides);

	// Schuetzenrudel: Fuehrer in der Mitte, zwei Reihen, Aeussere seitlich
	Params.Shape = EMilFormationShape::Cluster;
	Params.Jitter = 0.f;
	Params.Facing = EMilFormationFacing::Flanks;
	LayoutElements(Params, Nine, Offsets, &Facings);
	int32 FrontRow = 0, BackRow = 0;
	float MinY = 0.f, MaxY = 0.f;
	for (int32 i = 1; i < Offsets.Num(); ++i)
	{
		FrontRow += Offsets[i].X > 0.f ? 1 : 0;
		BackRow += Offsets[i].X < 0.f ? 1 : 0;
		MinY = FMath::Min(MinY, static_cast<float>(Offsets[i].Y));
		MaxY = FMath::Max(MaxY, static_cast<float>(Offsets[i].Y));
	}
	TestTrue(TEXT("Schuetzenrudel: 4 vorn, 4 hinten"), FrontRow == 4 && BackRow == 4);
	TestTrue(TEXT("Schuetzenrudel: Fuehrer in der Mitte"), FMath::IsNearlyEqual(MinY + MaxY, 0.f, 300.f));
	int32 Sideways = 0;
	for (const float F : Facings)
	{
		Sideways += FMath::IsNearlyEqual(FMath::Abs(F), 90.f) ? 1 : 0;
	}
	TestEqual(TEXT("Schuetzenrudel: die beiden Aeussersten sichern seitlich"), Sideways, 2);

	// Diamant (Trupp, 4): vorne, rechts, links, hinten; Blick nach aussen
	TArray<FExtent> Four;
	Four.SetNum(4);
	Params.Shape = EMilFormationShape::Diamond;
	Params.Facing = EMilFormationFacing::Outward;
	LayoutElements(Params, Four, Offsets, &Facings);
	TestTrue(TEXT("Diamant: rechts"), Offsets[1].Equals(FVector2D(-500.f, 500.f), 1.f));
	TestTrue(TEXT("Diamant: links"), Offsets[2].Equals(FVector2D(-500.f, -500.f), 1.f));
	TestTrue(TEXT("Diamant: hinten"), Offsets[3].Equals(FVector2D(-1000.f, 0.f), 1.f));
	TestTrue(TEXT("Diamant: Blick vorne/rechts/links/hinten"), FMath::IsNearlyEqual(Facings[0], 0.f, 0.5f) && FMath::IsNearlyEqual(Facings[1], 90.f, 0.5f)
		&& FMath::IsNearlyEqual(Facings[2], -90.f, 0.5f) && FMath::IsNearlyEqual(FMath::Abs(Facings[3]), 180.f, 0.5f));

	// 360 Grad (9): Fuehrer in der Mitte, Ring, Blick nach aussen
	Params.Shape = EMilFormationShape::Perimeter;
	LayoutElements(Params, Nine, Offsets, &Facings);
	const float Radius = Offsets[1].Size();
	bool bRing = Radius >= 500.f;
	bool bOutward = true;
	for (int32 i = 1; i < Offsets.Num(); ++i)
	{
		bRing &= FMath::IsNearlyEqual(static_cast<float>(Offsets[i].Size()), Radius, 1.f);
		bOutward &= FMath::IsNearlyEqual(FMath::FindDeltaAngleDegrees(Facings[i], FMath::RadiansToDegrees(FMath::Atan2(Offsets[i].Y, Offsets[i].X))), 0.f, 1.f);
	}
	TestTrue(TEXT("360 Grad: alle auf einem Ring um den Fuehrer"), bRing);
	TestTrue(TEXT("360 Grad: Blick nach aussen"), bOutward);
	TArray<FExtent> Three;
	Three.SetNum(3);
	LayoutElements(Params, Three, Offsets, &Facings);
	TestTrue(TEXT("360 Grad (3): Fuehrer auf dem Ring"), Offsets[1].Size() > 1.f && Offsets[2].Size() > 1.f && !Offsets[1].Equals(Offsets[2], 1.f));

	// Kolonne 3 x n (Zug): Fuehrer vorne, Reihen zu 3
	TArray<FExtent> Ten;
	Ten.SetNum(10);
	Params.Shape = EMilFormationShape::FileBlock;
	Params.Spacing = 200.f;
	Params.DepthSpacing = 300.f;
	Params.Columns = 3;
	Params.Facing = EMilFormationFacing::Front;
	LayoutElements(Params, Ten, Offsets, &Facings);
	TSet<int32> Rows;
	bool bBehind = true;
	for (int32 i = 1; i < Offsets.Num(); ++i)
	{
		bBehind &= Offsets[i].X < 0.f;
		Rows.Add(FMath::RoundToInt(Offsets[i].X));
	}
	TestTrue(TEXT("Kolonne 3 x n: alle hinter dem Fuehrer"), bBehind);
	TestEqual(TEXT("Kolonne 3 x n: 9 Soldaten in 3 Reihen"), Rows.Num(), 3);
	TestTrue(TEXT("Kolonne 3 x n: Reihe mit 3 nebeneinander"), FMath::IsNearlyEqual(Offsets[1].Y, -200.f) && FMath::IsNearlyEqual(Offsets[3].Y, 200.f));

	// Verteilt: reproduzierbar je Startwert, Mindestabstand
	TArray<FExtent> Six;
	Six.SetNum(6);
	Params.Shape = EMilFormationShape::Dispersed;
	Params.Spacing = 7500.f;
	Params.DepthSpacing = 7500.f;
	Params.Jitter = 1250.f;
	Params.Seed = 42;
	TArray<FVector2D> First, Again, Other;
	LayoutElements(Params, Six, First);
	LayoutElements(Params, Six, Again);
	Params.Seed = 43;
	LayoutElements(Params, Six, Other);
	bool bSame = true, bDifferent = false;
	float MinDistance = TNumericLimits<float>::Max();
	for (int32 i = 0; i < First.Num(); ++i)
	{
		bSame &= First[i].Equals(Again[i], 0.01f);
		bDifferent |= !First[i].Equals(Other[i], 1.f);
		for (int32 j = i + 1; j < First.Num(); ++j)
		{
			MinDistance = FMath::Min(MinDistance, static_cast<float>(FVector2D::Distance(First[i], First[j])));
		}
	}
	TestTrue(TEXT("Verteilt: gleicher Startwert -> gleiche Plaetze"), bSame);
	TestTrue(TEXT("Verteilt: anderer Startwert -> andere Plaetze"), bDifferent);
	TestTrue(FString::Printf(TEXT("Verteilt: Mindestabstand 50 m (%.0f cm)"), MinDistance), MinDistance >= 5000.f);
	return true;
}

// F-M1: Untereinheiten aufloesen (Gruppe), Stellvertreter hinten, Blickrichtung in den Zuordnungen, Formationskatalog
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationFlattenTest, "MilSim.Core.Formation.Flatten",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMilFormationFlattenTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Formation;
	auto Tag = [](const TCHAR* Name) { return FGameplayTag::RequestGameplayTag(FName(Name)); };
	FMilOrganizationModel Model;
	FMilOrgId Squad, TeamA, TeamB;
	Model.AddOrg(TEXT("Gruppe"), Tag(TEXT("MilSim.Echelon.Squad")), FMilOrgId(), Squad);
	Model.AddOrg(TEXT("Trupp A"), Tag(TEXT("MilSim.Echelon.Fireteam")), Squad, TeamA);
	Model.AddOrg(TEXT("Trupp B"), Tag(TEXT("MilSim.Echelon.Fireteam")), Squad, TeamB);
	const FMilUnitId Leader(1);
	Model.AssignUnit(Leader, Squad);
	Model.SetCommander(Squad, Leader);
	for (uint32 u = 2; u <= 5; ++u) { Model.AssignUnit(FMilUnitId(u), TeamA); }
	for (uint32 u = 6; u <= 9; ++u) { Model.AssignUnit(FMilUnitId(u), TeamB); }
	Model.SetCommander(TeamA, FMilUnitId(2));
	Model.SetCommander(TeamB, FMilUnitId(6)); // Stellvertreter

	FMilFormationParams File;
	File.Shape = EMilFormationShape::File;
	File.Spacing = 500.f;
	File.DepthSpacing = 500.f;
	File.Facing = EMilFormationFacing::Sectors;
	File.bFlattenSubunits = true;
	FMilFormationParams Team;
	Team.Shape = EMilFormationShape::Wedge;
	Team.Spacing = 500.f;
	Team.DepthSpacing = 400.f;
	auto Params = [&](FMilOrgId Org) { return Org == Squad ? File : Team; };
	auto All = [](FMilUnitId) { return true; };
	// Lage: alle hintereinander in der Reihenfolge ihrer ID (Stellvertreter absichtlich vorn)
	auto Pose = [](FMilUnitId Unit, FVector2D& OutLocation, float& OutYaw)
	{
		OutLocation = FVector2D(Unit.Value == 6 ? 3000.f : -500.f * Unit.Value, 0.f);
		OutYaw = 0.f;
		return true;
	};
	TArray<FFollowAssignment> Assignments;
	BuildFollowAssignments(Model, Params, All, Pose, Assignments);
	TestEqual(TEXT("9 Zuordnungen"), Assignments.Num(), 9);
	bool bDirect = true;
	const FFollowAssignment* Deputy = nullptr;
	float MinX = 0.f;
	for (const FFollowAssignment& A : Assignments)
	{
		if (A.Unit == Leader)
		{
			continue;
		}
		bDirect &= A.Anchor == Leader;
		MinX = FMath::Min(MinX, static_cast<float>(A.Offset.X));
		if (A.Unit == FMilUnitId(6))
		{
			Deputy = &A;
		}
	}
	TestTrue(TEXT("Aufgeloest: alle folgen direkt dem Gruppenfuehrer"), bDirect);
	TestTrue(TEXT("Stellvertreter (Fuehrer Trupp B) ganz hinten, obwohl er vorn stand"), Deputy && FMath::IsNearlyEqual(static_cast<float>(Deputy->Offset.X), MinX));
	TestTrue(TEXT("Stellvertreter blickt nach hinten"), Deputy && FMath::IsNearlyEqual(Deputy->FacingOffset, 180.f));
	int32 Sideways = 0;
	for (const FFollowAssignment& A : Assignments)
	{
		Sideways += FMath::IsNearlyEqual(FMath::Abs(A.FacingOffset), 90.f) ? 1 : 0;
	}
	TestEqual(TEXT("6 Soldaten sichern seitlich (ohne Fuehrer, Ersten, Letzten)"), Sideways, 6);

	// Ohne Aufloesen: Trupps bleiben Bloecke (Trupp-Anker folgen dem Gruppenfuehrer, Truppmitglieder ihrem Truppfuehrer)
	File.bFlattenSubunits = false;
	BuildFollowAssignments(Model, Params, All, Assignments);
	const FFollowAssignment* Member = Assignments.FindByPredicate([](const FFollowAssignment& A) { return A.Unit == FMilUnitId(3); });
	TestTrue(TEXT("Ohne Aufloesen: Truppmitglied folgt dem Truppfuehrer"), Member && Member->Anchor == FMilUnitId(2));

	// Formationskatalog der Ebene
	UMilEchelonDefinition* Echelon = NewObject<UMilEchelonDefinition>();
	TestTrue(TEXT("Leerer Katalog erlaubt alles"), Echelon->AllowsFormation(Tag(TEXT("MilSim.Formation.Block")), false));
	Echelon->AllowedFormations = { Tag(TEXT("MilSim.Formation.File")), Tag(TEXT("MilSim.Formation.Line")) };
	TestTrue(TEXT("Katalog erlaubt Schuetzenreihe"), Echelon->AllowsFormation(Tag(TEXT("MilSim.Formation.File")), false));
	TestFalse(TEXT("Katalog verbietet Block"), Echelon->AllowsFormation(Tag(TEXT("MilSim.Formation.Block")), false));
	TestTrue(TEXT("Fahrzeugkatalog leer -> erlaubt"), Echelon->AllowsFormation(Tag(TEXT("MilSim.Formation.Vehicle.Column")), true));
	return true;
}

#endif
