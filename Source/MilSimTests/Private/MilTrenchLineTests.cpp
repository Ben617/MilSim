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

		// Planung: 7 Abschnitte, Laengsachse (Y) entlang der Linie, Front (+X) vom Trupp weg (der steht suedlich)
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
			TestTrue(FString::Printf(TEXT("Abschnitt %d: Front vom Trupp weg"), k), FVector::DotProduct(Front, Plan[k].Location - From) > 0.f);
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

#endif
