#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Graben nach Zeichnung (Korrektur 2026-11-13): Ein Baubefehl mit gezeichneter Linie (L-Form) legt Abschnitte entlang
// der Linie an - Laengsachse entlang der Linie, Front vom Bautrupp weg -, der Pioniertrupp baut sie der Reihe nach.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchLineTest, "MilSim.Game.Integration.TrenchLine",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchLineTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		UMilOrganizationSubsystem* Orgs = World->GetSubsystem<UMilOrganizationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const UMilStructureDefinition* TrenchDef = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Trench")));
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamPioneer.DA_Org_TeamPioneer"));
		if (!TestNotNull(TEXT("Graben-Definition"), TrenchDef) || !TestNotNull(TEXT("Pioniertrupp"), Template))
		{
			return true;
		}
		TestTrue(TEXT("Graben gilt als Linienbauwerk"), UMilEngineeringSubsystem::IsLineStructure(*TrenchDef));
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*Template, Blue, FTransform(FRotator::ZeroRotator, FVector(-3000.f, 5000.f, 0.f)), 250.f);
		Simulation->RunStepsImmediately(2);
		TArray<FMilUnitId> Pioneers;
		Orgs->GetModel().CollectUnitsRecursive(Team, Pioneers);

		// L-Form: 4 Stuecke nach Osten, dann 3 nach Norden (Stuecklaenge aus der Definition)
		const float Piece = 2.f * TrenchDef->HalfExtent.Y;
		const FVector Start(-1000.f, 7000.f, 0.f);
		const FVector Corner = Start + FVector(4.f * Piece, 0.f, 0.f);
		const FVector End = Corner + FVector(0.f, 3.f * Piece, 0.f);
		TArray<FVector> Points = { Start, Corner, End };

		// Planung: 7 Abschnitte, Laengsachse (Y) entlang der Linie. Front (FW-M1, Spieltest 2026-11-13): eine Seite der
		// Zeichnung fuer die ganze Linie - die, die ueberwiegend vom Trupp weg zeigt. Der Trupp steht suedwestlich: der
		// Ostschenkel (4 Stuecke) zeigt nach Norden (weg), der Nordschenkel (3) nach Westen (dieselbe Seite, links)
		TArray<FMilLineSegment> Plan;
		FVector From;
		Units->GetStore().ComputeCentroid(Pioneers, From);
		Engineering->PlanStructureLine(*TrenchDef, Points, From, false, Plan);
		TestEqual(TEXT("sieben Abschnitte"), Plan.Num(), 7);
		for (int32 k = 0; k < Plan.Num(); ++k)
		{
			const FVector AxisY = FRotator(0.f, Plan[k].Yaw, 0.f).RotateVector(FVector(0.f, 1.f, 0.f));
			const FVector Along = k < 4 ? FVector(1.f, 0.f, 0.f) : FVector(0.f, 1.f, 0.f);
			TestTrue(FString::Printf(TEXT("Abschnitt %d entlang der Linie"), k), FMath::Abs(FVector::DotProduct(AxisY, Along)) > 0.99f);
			const FVector Front = FRotator(0.f, Plan[k].Yaw, 0.f).Vector();
			const FVector Left = k < 4 ? FVector(0.f, 1.f, 0.f) : FVector(-1.f, 0.f, 0.f);
			TestTrue(FString::Printf(TEXT("Abschnitt %d: Front links der Zeichnung (einheitlich)"), k), FVector::DotProduct(Front, Left) > 0.99f);
		}
		TArray<FMilLineSegment> Flipped;
		Engineering->PlanStructureLine(*TrenchDef, Points, From, true, Flipped);
		TestTrue(TEXT("Front umgedreht"), Flipped.Num() == Plan.Num()
			&& FMath::Abs(FRotator::NormalizeAxis(Flipped[0].Yaw - Plan[0].Yaw)) > 179.f);

		// Befehl mit Linie: alle Abschnitte als Baustellen, gebaut wird der Reihe nach
		const int32 Before = Engineering->GetStructures().Num();
		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Build;
		Request.ParameterTag = TrenchDef->StructureType;
		Request.Units = Pioneers;
		Request.TargetLocation = Start;
		Request.PathPoints = Points;
		TestTrue(TEXT("Bauen entlang Linie angenommen"), Commands->SubmitRequest(Request).IsAccepted());
		Simulation->RunStepsImmediately(2);
		// Ungueltige Abschnitte (z. B. ausserhalb des Navmesh auf der Testkarte) werden ausgelassen
		int32 ValidPlan = 0;
		for (const FMilLineSegment& Segment : Plan) { ValidPlan += Segment.bValid ? 1 : 0; }
		const int32 Created = Engineering->GetStructures().Num() - Before;
		TestTrue(FString::Printf(TEXT("mindestens fuenf gueltige Abschnitte (%d)"), ValidPlan), ValidPlan >= 5);
		TestEqual(TEXT("je gueltigem Abschnitt eine Baustelle"), Created, ValidPlan);
		TestEqual(TEXT("eine Bau-Linie laeuft"), Engineering->NumBuildLines(), 1);
		if (Created != ValidPlan || Created == 0)
		{
			return true;
		}
		// Reihenfolge: der erste Abschnitt ist zuerst fertig, keiner hinter ihm vorher
		int32 FirstDone = -1, LastDone = -1;
		bool bOrderKept = true;
		for (int32 Step = 0; Step < 12000 && Engineering->NumBuildLines() > 0; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			for (int32 k = 0; k < Created; ++k)
			{
				const bool bDone = Engineering->GetStructures()[Before + k].BuildProgress >= 1.f;
				if (bDone && k > 0 && Engineering->GetStructures()[Before + k - 1].BuildProgress < 1.f)
				{
					bOrderKept = false;
				}
			}
			if (FirstDone < 0 && Engineering->GetStructures()[Before].BuildProgress >= 1.f) { FirstDone = Step; }
			if (LastDone < 0 && Engineering->GetStructures()[Before + Created - 1].BuildProgress >= 1.f) { LastDone = Step; }
		}
		int32 Finished = 0;
		for (int32 k = 0; k < Created; ++k)
		{
			Finished += Engineering->GetStructures()[Before + k].BuildProgress >= 1.f ? 1 : 0;
		}
		TestEqual(FString::Printf(TEXT("alle Abschnitte fertig (erster nach %d, letzter nach %d Schritten)"), FirstDone, LastDone), Finished, Created);
		TestTrue(TEXT("der Reihe nach gebaut"), bOrderKept);
		TestEqual(TEXT("Linie abgeschlossen"), Engineering->NumBuildLines(), 0);
		return true;
	}));
	return true;
}

// FW-M1: kurzer Graben (Abschnitt 3 m) mit Eckstueck an jedem Knick; alle Abschnitte auf derselben Seite
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrenchCornerTest, "MilSim.Game.Integration.TrenchCorners",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrenchCornerTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!Units || Units->GetStore().Num() == 0)
		{
			return false;
		}
		UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>();
		for (const TCHAR* Tag : { TEXT("MilSim.Structure.TrenchShallow"), TEXT("MilSim.Structure.TrenchDeep") })
		{
			const UMilStructureDefinition* Def = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(Tag, false));
			if (!TestNotNull(FString::Printf(TEXT("Definition %s"), Tag), Def) || !TestNotNull(TEXT("Eckstueck"), Def->LineCorner.Get()))
			{
				continue;
			}
			TestTrue(TEXT("Linienbauwerk"), UMilEngineeringSubsystem::IsLineStructure(*Def));
			TestTrue(TEXT("eingegraben"), Def->DigDepth >= 80.f);
			TestTrue(TEXT("Abschnitt etwa 3 m"), FMath::IsNearlyEqual(Def->GetLineSegmentLength(), 300.f, 1.f));
			// Zickzack wie im Bild des Benutzers: Ost 15 m, Nordost 12 m, Ost 15 m
			const FVector A(-1000.f, 6000.f, 0.f), B = A + FVector(1500.f, 0.f, 0.f), C = B + FVector(850.f, 850.f, 0.f), D = C + FVector(1500.f, 0.f, 0.f);
			TArray<FVector> Points = { A, B, C, D };
			TArray<FMilLineSegment> Plan;
			Engineering->PlanStructureLine(*Def, Points, FVector(500.f, 4000.f, 0.f), false, Plan);
			int32 Corners = 0, Pieces = 0, Ends = 0;
			for (const FMilLineSegment& Segment : Plan)
			{
				if (Segment.bEnd)
				{
					// FW-M4: Stirnwand an beiden Enden, eigene Definition, geschlossene Seite (+Y) nach aussen
					++Ends;
					TestTrue(TEXT("Stirnwand mit eigener Definition"), Segment.Definition == Def->LineEnd.Get());
					const FVector Outward = FRotator(0.f, Segment.Yaw, 0.f).RotateVector(FVector(0.f, 1.f, 0.f));
					const FVector Middle = (A + D) * 0.5;
					TestTrue(TEXT("Stirnwand zeigt nach aussen"), FVector::DotProduct(Outward, (Segment.Location - Middle).GetSafeNormal2D()) > 0.5);
					continue;
				}
				Corners += Segment.bCorner ? 1 : 0;
				Pieces += Segment.bCorner ? 0 : 1;
				TestTrue(TEXT("Eckstueck mit eigener Definition"), !Segment.bCorner || Segment.Definition == Def->LineCorner.Get());
				// einheitlich: alle Fronten auf der Nordseite (Trupp steht suedlich)
				TestTrue(FString::Printf(TEXT("Front nach Norden (Yaw %.0f)"), Segment.Yaw), FRotator(0.f, Segment.Yaw, 0.f).Vector().Y > 0.3f);
			}
			TestEqual(TEXT("zwei Eckstuecke"), Corners, 2);
			TestEqual(TEXT("zwei Stirnwaende"), Ends, Def->LineEnd ? 2 : 0);
			TestTrue(FString::Printf(TEXT("etwa 3-m-Abschnitte (%d)"), Pieces), Pieces >= 12 && Pieces <= 16);
			// Abstand benachbarter Abschnitte derselben Strecke = Abschnittslaenge (keine Luecke, keine Doppelung)
			for (int32 k = 1; k < Plan.Num(); ++k)
			{
				if (!Plan[k].bCorner && !Plan[k - 1].bCorner && !Plan[k].bEnd && !Plan[k - 1].bEnd)
				{
					const double Gap = FVector::Dist2D(Plan[k].Location, Plan[k - 1].Location);
					TestTrue(FString::Printf(TEXT("Abschnittsabstand %.0f cm"), Gap), Gap > 240.0 && Gap < 360.0);
				}
			}
		}
		return true;
	}));
	return true;
}

#endif
