#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBallisticShell.h"
#include "MilEngineeringSubsystem.h"
#include "MilSaveGame.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilTestHelpers.h"
#include "MilTrenchMesh.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-14 (K7-4): Grabennetz - an einem 90-Grad-Knick Gehrung (Querschnitt gestreckt), aneinandergesetzte
// Stuecke teilen ihre Grenzpunkte (lueckenlos), die Grube deckt auch die aeussere Ecke der Gehrung.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchMeshTest, "MilSim.Core.Fieldworks.TrenchMesh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilTrenchMeshTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::TrenchMesh;
	FLine Line;
	Line.Points = { FVector(0.f, 0.f, 0.f), FVector(600.f, 0.f, 0.f), FVector(600.f, 600.f, 0.f) };
	Line.FrontSign = 1.f;
	Line.Finish();
	TestEqual(TEXT("Laenge"), Line.Length(), 1200.f, 0.5f);
	FVector2D P, T, F;
	float Scale = 1.f;
	Line.Frame(600.f, P, T, F, Scale);
	TestEqual(TEXT("Gehrung am 90-Grad-Knick: Querschnitt um Wurzel 2 gestreckt"), Scale, UE_SQRT_2, 0.01f);
	TestTrue(TEXT("Gehrung auf der Winkelhalbierenden"), FMath::Abs(FMath::Abs(F.X) - FMath::Abs(F.Y)) < 0.01f);
	TestEqual(TEXT("Projektion"), Line.Project(FVector(600.f, 300.f, 50.f)), 900.f, 0.5f);

	FProfile Profile;
	Profile.bDeep = true;
	auto Flat = [](const FVector2D&) { return 0.f; };
	FMesh A, B;
	BuildSlice(Line, 300.f, 600.f, Profile, {}, true, false, Flat, A);
	BuildSlice(Line, 600.f, 900.f, Profile, {}, false, false, Flat, B);
	TestTrue(FString::Printf(TEXT("Netz erzeugt (%d / %d Dreiecke)"), A.NumTriangles(), B.NumTriangles()), A.NumTriangles() > 50 && B.NumTriangles() > 50);
	// Grenze bei S = 600: beide Stuecke haben dort die Eckpunkte der Wand (Gehrung) - gleiche Lage
	const FVector WallFront(P + F * Profile.PitHalf * Scale, -Profile.Depth);
	auto Has = [](const FMesh& M, const FVector& V) { return M.Positions.ContainsByPredicate([&](const FVector& X) { return X.Equals(V, 0.5); }); };
	TestTrue(TEXT("Stueck A endet an der Gehrung"), Has(A, WallFront));
	TestTrue(TEXT("Stueck B beginnt an der Gehrung"), Has(B, WallFront));
	// Oeffnung: Front-Wand im Bereich ausgespart
	FMesh C;
	FOpening Opening;
	Opening.S = 150.f;
	BuildSlice(Line, 0.f, 300.f, Profile, MakeArrayView(&Opening, 1), false, false, Flat, C);
	FMesh D;
	BuildSlice(Line, 0.f, 300.f, Profile, {}, false, false, Flat, D);
	TestTrue(TEXT("Oeffnung spart Wand und Wall aus"), C.NumTriangles() < D.NumTriangles());
	// Grube: auch die aeussere Ecke der Gehrung (Lateral -PitHalf*Scale zur Rueckseite) liegt in einem Rechteck
	TArray<FRect> Rects;
	PitRects(Line, 450.f, 750.f, Profile.PitHalf, Rects);
	const FVector2D Outer = P - F * (Profile.PitHalf * Scale - 5.f);
	bool bCovered = false;
	for (const FRect& R : Rects)
	{
		const FVector2D L = (Outer - R.Center).GetRotated(-R.Yaw);
		bCovered |= FMath::Abs(L.X) <= R.Half.X && FMath::Abs(L.Y) <= R.Half.Y;
	}
	TestTrue(TEXT("Grube deckt die aeussere Ecke"), bCovered);
	return true;
}

// K7-2: Ladung - eine Haubitze (600 m/s) schiesst auf 3 km nicht mit voller Ladung, das Rohr steht sichtbar hoch
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilChargeTest, "MilSim.Core.Ballistics.Charge",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FMilChargeTest::RunTest(const FString& Parameters)
{
	for (const float Distance : { 1000.f, 3000.f, 8000.f, 15000.f })
	{
		const FVector From(0.f), To(Distance * 100.f, 0.f, 0.f);
		const float Speed = MilSim::Shell::ChargeSpeed(From, To, 60000.f);
		FVector Velocity;
		const bool bSolved = MilSim::Shell::VelocityForSpeed(From, To, Speed, false, Velocity);
		const float Elevation = FMath::RadiansToDegrees(FMath::Atan2(Velocity.Z, Velocity.Size2D()));
		TestTrue(FString::Printf(TEXT("%.0f m: erreichbar"), Distance), bSolved);
		TestTrue(FString::Printf(TEXT("%.0f m: Erhoehung %.1f Grad sichtbar (10-35)"), Distance, Elevation), Elevation >= 10.f && Elevation <= 35.f);
		TestTrue(FString::Printf(TEXT("%.0f m: Ladung unter voller Ladung"), Distance), Distance > 30000.f || Speed < 60000.f);
	}
	return true;
}

// K7-4/K7-5: Ein tiefer Graben nach Zeichnung wird als Grabennetz gezeichnet (jedes Stueck zeigt sein Stueck der Linie);
// ein Kampfstand "hinein" bekommt die Einbau-Variante, das ueberbaute Stueck bleibt ausserhalb des Kampfstands Graben
// (Netz und Sohle); nach Speichern und Laden ist alles wieder da.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchNetTest, "MilSim.Game.Integration.TrenchNet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchNetTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Talkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Valley"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilWorldSubsystem* WorldSubsystem = World ? World->GetSubsystem<UMilWorldSubsystem>() : nullptr;
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
		if (!Description || !WorldSubsystem->GetTerrain() || !Engineering)
		{
			return false;
		}
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
		};
		const UMilStructureDefinition* Deep = Def(TEXT("TrenchDeep"));
		const UMilStructureDefinition* Rifle = Def(TEXT("FightPosRifleWood"));
		if (!TestTrue(TEXT("Definitionen"), Deep && Rifle))
		{
			return true;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FVector2D C = Description->Center + FVector2D(-3000.f, -7500.f);	// frei: TrenchAttach baut bei (-3000, -2500)
		const FVector Focus(C.X, C.Y, Description->HeightAt(FVector(C, 0.f)));
		const TArray<FVector> Points = { Focus + FVector(-1500.f, 0.f, 0.f), Focus, Focus + FVector(0.f, 1200.f, 0.f) };
		TArray<FMilLineSegment> Plan;
		Engineering->PlanStructureLine(*Deep, Points, Focus - FVector(0.f, 3000.f, 0.f), false, Plan);
		const int32 LinesBefore = Engineering->GetTrenchLines().Num();	// die Karte bleibt zwischen Tests offen
		Engineering->PlaceFinishedLine(*Deep, Points, Focus - FVector(0.f, 3000.f, 0.f), false, Blue);
		if (!TestEqual(TEXT("eine Grabenlinie dazu"), Engineering->GetTrenchLines().Num(), LinesBefore + 1))
		{
			return true;
		}
		const FMilTrenchLineState& Line = Engineering->GetTrenchLines().Last();
		TestEqual(TEXT("alle Stuecke der Planung in der Linie"), Line.Pieces.Num(), Plan.Num());
		int32 Shown = 0;
		float Covered = 0.f;
		for (const int32 s : Line.Pieces)
		{
			const FMilStructureState& Piece = Engineering->GetStructures()[s];
			const AMilStructureActor* Actor = Cast<AMilStructureActor>(Piece.Actor.Get());
			Shown += Actor && Actor->HasTrenchSlice() && Actor->IsSliceShown() ? 1 : 0;
			Covered += Piece.LineS1 - Piece.LineS0;
		}
		TestEqual(TEXT("jedes Stueck zeigt sein Netz"), Shown, Line.Pieces.Num());
		TestTrue(FString::Printf(TEXT("Stuecke decken die Linie (%.0f von %.0f cm)"), Covered, Line.Line->Length()),
			Covered >= Line.Line->Length() - 5.f);

		// Kampfstand hinein in einen Abschnitt der langen Strecke
		const FMilLineSegment* Piece = Plan.FindByPredicate([](const FMilLineSegment& S) { return !S.bCorner && !S.bEnd; });
		if (!TestNotNull(TEXT("Abschnitt"), Piece))
		{
			return true;
		}
		FMilTrenchSnap Snap;
		const int32 Fp = Engineering->PlaceFinishedAttached(*Rifle, Piece->Location, false, Blue, &Snap);
		TestTrue(TEXT("hinein"), Snap.Mode == EMilTrenchAttach::Into && Engineering->GetStructures().IsValidIndex(Fp));
		TestEqual(TEXT("Einbau-Variante hinein tief"), static_cast<int32>(Engineering->GetStructures()[Fp].AttachVariant), 2);
		const AMilStructureActor* FpActor = Cast<AMilStructureActor>(Engineering->GetStructures()[Fp].Actor.Get());
		TestTrue(TEXT("Kampfstand zeigt die Einbau-Variante"), FpActor && FpActor->GetAttachVariant() == 2);
		const FMilStructureState& Under = Engineering->GetStructures()[Snap.Trench];
		TestEqual(TEXT("ueberbaut: Bauwerk darueber gemerkt"), Under.CoveredBy, Fp);
		const AMilStructureActor* UnderActor = Cast<AMilStructureActor>(Under.Actor.Get());
		TestTrue(TEXT("ueberbaut: ausserhalb des Kampfstands weiter Graben (Netz)"), UnderActor && UnderActor->IsSliceShown());
		TestEqual(TEXT("im Kampfstand dessen Sohle"), Engineering->GetFloorDropAt(Snap.Location), Rifle->DigDepth, 1.f);
		// knapp ausserhalb des Kampfstands auf der Grabenachse, noch im ueberbauten Stueck
		const FVector Along = FRotator(0.f, Under.Yaw, 0.f).RotateVector(FVector(0.f, 1.f, 0.f));
		const FVector Outside = Snap.Location + Along * (Rifle->HalfExtent.Y + 15.f);
		TestEqual(TEXT("daneben die Sohle des Grabens"), Engineering->GetFloorDropAt(Outside), Deep->DigDepth, 1.f);

		// Speichern und Laden
		TArray<FMilSavedStructure> Saved;
		TArray<FMilSavedMinefield> Fields;
		TArray<FMilSavedIED> IEDs;
		Engineering->CaptureState(Saved, Fields, IEDs);
		Engineering->RestoreState(Saved, Fields, IEDs);
		TestEqual(TEXT("geladen: alle Grabenlinien"), Engineering->GetTrenchLines().Num(), LinesBefore + 1);
		TestEqual(TEXT("geladen: Einbau-Variante"), static_cast<int32>(Engineering->GetStructures()[Fp].AttachVariant), 2);
		TestEqual(TEXT("geladen: ueberbaut"), Engineering->GetStructures()[Snap.Trench].CoveredBy, Fp);
		TestEqual(TEXT("geladen: daneben die Sohle des Grabens"), Engineering->GetFloorDropAt(Outside), Deep->DigDepth, 1.f);
		return true;
	}));
	return true;
}

#endif
