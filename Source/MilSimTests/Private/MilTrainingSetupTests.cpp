#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"
#include "MilTraining.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel AU im Menue (2026-11-26): Handwerks- und Koerperstufe je Kraft in der Aufstellung - Umlauf der Schaltflaeche,
// Beschriftung, Speichern als JSON und Wirkung auf alle Soldaten der Kraft beim Aufbau des Gefechts.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrainingSetupUnitTest, "MilSim.Game.Scenario.TrainingSetup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrainingSetupUnitTest::RunTest(const FString& Parameters)
{
	using namespace MilSim::Scenario;
	// Umlauf: Vorgabe -> 0 .. 4 -> Vorgabe
	TestEqual(TEXT("Vorgabe -> erste Stufe"), NextTrainingLevel(-1, 5), 0);
	TestEqual(TEXT("Stufe 3 -> 4"), NextTrainingLevel(3, 5), 4);
	TestEqual(TEXT("letzte -> Vorgabe"), NextTrainingLevel(4, 5), -1);
	TestEqual(TEXT("ohne Definition bleibt Vorgabe"), NextTrainingLevel(-1, 0), -1);
	TestEqual(TEXT("Stufen der Definition (Handwerk)"), NumTrainingLevels(true), 5);
	TestEqual(TEXT("Stufen der Definition (Koerper)"), NumTrainingLevels(false), 5);
	TestEqual(TEXT("Beschriftung Vorgabe"), TrainingLabel(-1, true), FString(TEXT("Hw: Vorgabe")));
	TestTrue(TEXT("Beschriftung mit Stufenname"), TrainingLabel(4, false).StartsWith(TEXT("Kp: ")) && TrainingLabel(4, false).Len() > 4);
	// JSON: die neuen Felder werden gespeichert und gelesen; alte Aufstellungen ohne Feld behalten die Vorgabe
	FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT("Test"));
	FMilScenarioForce Force;
	Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon");
	Force.CraftLevel = 3;
	Force.PhysicalLevel = 1;
	Setup.Sides[0].Forces = { Force };
	FString Json;
	TestTrue(TEXT("als JSON"), ToJson(Setup, Json));
	FMilScenarioSetup Loaded;
	TestTrue(TEXT("aus JSON"), FromJson(Json, Loaded));
	TestTrue(TEXT("Kraft gelesen"), Loaded.Sides.IsValidIndex(0) && Loaded.Sides[0].Forces.Num() == 1);
	if (Loaded.Sides.IsValidIndex(0) && Loaded.Sides[0].Forces.Num() == 1)
	{
		TestEqual(TEXT("Handwerk gelesen"), Loaded.Sides[0].Forces[0].CraftLevel, 3);
		TestEqual(TEXT("Koerper gelesen"), Loaded.Sides[0].Forces[0].PhysicalLevel, 1);
	}
	const FString Old = Json.Replace(TEXT("\"craftLevel\": 3,"), TEXT("")).Replace(TEXT("\"physicalLevel\": 1"), TEXT("\"bMountedDummy\": true"));
	FMilScenarioSetup OldLoaded;
	if (FromJson(Old, OldLoaded) && OldLoaded.Sides.IsValidIndex(0) && OldLoaded.Sides[0].Forces.Num() == 1 && !Old.Contains(TEXT("craftLevel")))
	{
		TestEqual(TEXT("alte Aufstellung: Handwerk Vorgabe"), OldLoaded.Sides[0].Forces[0].CraftLevel, -1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTrainingSetupTest, "MilSim.Game.Integration.TrainingSetup",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTrainingSetupTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		if (!Scenario || !Instance)
		{
			return false;
		}
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(GetDefault<UMilSimSettings>()->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 561;
		Setup.World.SizeMetersX = 2000.f;
		Setup.World.SizeMetersY = 2000.f;
		Setup.World.SettlementsPerSqKm = 0.f;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon");
		FMilScenarioForce Trained = Force;
		Trained.CraftLevel = 4;
		Trained.PhysicalLevel = 0;
		Setup.Sides[0].Forces = { Trained };
		Setup.Sides[1].Forces = { Force };
		Instance->SetEditedWorld(nullptr);
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error)))
		{
			return true;
		}
		const UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		const UMilUnitSubsystem* Units = W->GetSubsystem<UMilUnitSubsystem>();
		for (int32 Side = 0; Side < 2; ++Side)
		{
			TArray<FMilUnitId> Soldiers;
			for (const FMilOrgId Org : Scenario->GetSideOrgs(Side))
			{
				Orgs->GetModel().CollectUnitsRecursive(Org, Soldiers);
			}
			TestTrue(FString::Printf(TEXT("Seite %d hat Soldaten"), Side), Soldiers.Num() > 0);
			int32 Elite = 0, Weak = 0;
			for (const FMilUnitId Unit : Soldiers)
			{
				if (const FMilUnitTraining* Training = Units->GetStore().FindTraining(Unit))
				{
					Elite += Training->CraftLevel == 4 ? 1 : 0;
					Weak += Training->PhysicalLevel == 0 ? 1 : 0;
				}
			}
			if (Side == 0)
			{
				TestEqual(TEXT("Seite 0: alle Handwerk Stufe 5"), Elite, Soldiers.Num());
				TestEqual(TEXT("Seite 0: alle Koerper Stufe 1"), Weak, Soldiers.Num());
			}
			else
			{
				TestTrue(TEXT("Seite 1: Vorgabe (nicht alle Stufe 5)"), Elite < Soldiers.Num());
				TestEqual(TEXT("Seite 1: Vorgabe Koerper (keiner Stufe 1)"), Weak, 0);
			}
		}
		return true;
	}));
	return true;
}

#endif
