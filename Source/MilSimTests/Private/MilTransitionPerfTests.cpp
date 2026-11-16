#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-16 ("Uebergang Karteneditor -> Gefecht und Gefecht beginnen dauern ueber eine Minute"): Lastfall
// wie beim Benutzer - erzeugte Welt 6,7 x 3,5 km mit vorbereiteten Stellungen, beide Seiten mit KI-Auftrag und
// Strategie, Aufstellungsphase. Gemessen: Aufbau des Gefechts und "Gefecht beginnen" (EndPlacementPhase plus die
// ersten 20 s Simulation, in denen die Befehlsketten ausgegeben werden). Die Abschnitte stehen im Log
// ("Weltbauer: Dauer ...", "Auftrag ... dauerte").
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilTransitionPerfTest, "MilSimPerf.Transition",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilTransitionPerfTest::RunTest(const FString& Parameters)
{
	if (!TestTrue(TEXT("Grundkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_World_Runtime"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilScenarioSubsystem* Scenario = W ? W->GetSubsystem<UMilScenarioSubsystem>() : nullptr;
		UMilGameInstance* Instance = W ? Cast<UMilGameInstance>(W->GetGameInstance()) : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Scenario || !Instance || !Simulation)
		{
			return false;
		}
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(GetDefault<UMilSimSettings>()->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		Setup.World.Seed = 1;
		Setup.World.SizeMetersX = 3536.f;
		Setup.World.SizeMetersY = 6704.f;
		Setup.Options.bPlacementPhase = true;
		auto Force = [](const TCHAR* Path) { FMilScenarioForce F; F.Template = Path; return F; };
		Setup.Sides[0].Forces = {
			Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_PzGrenKp.DA_Org_DEU_PzGrenKp")),
			Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_PzKp.DA_Org_DEU_PzKp")),
			Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_AufklZg.DA_Org_DEU_AufklZg")) };
		Setup.Sides[1].Forces = {
			Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_RUS_MotSchtzKp.DA_Org_RUS_MotSchtzKp")),
			Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_RUS_MotSchtzKp.DA_Org_RUS_MotSchtzKp")),
			Force(TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_RUS_PzKp.DA_Org_RUS_PzKp")) };
		Setup.Sides[0].AIOrder = EMilScenarioAIOrder::Defend;
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Attack;
		Setup.Sides[0].PreparedPositions = EMilPreparedPositions::Strong;
		Setup.Sides[1].PreparedPositions = EMilPreparedPositions::Strong;
		Instance->SetEditedWorld(nullptr);
		FString Error;
		const double BuildStart = FPlatformTime::Seconds();
		const bool bBuilt = Scenario->BuildScenario(Setup, &Error);
		const double BuildSeconds = FPlatformTime::Seconds() - BuildStart;
		TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), bBuilt);
		const double StartBegin = FPlatformTime::Seconds();
		Scenario->EndPlacementPhase();
		const double EndPlacementSeconds = FPlatformTime::Seconds() - StartBegin;
		const double SimStart = FPlatformTime::Seconds();
		Simulation->RunStepsImmediately(400);	// 20 s Spielzeit: Befehlsketten, erste Bewegungen
		const double SimSeconds = FPlatformTime::Seconds() - SimStart;
		AddInfo(FString::Printf(TEXT("Uebergang: Aufbau %.1f s, Gefecht beginnen %.1f s, erste 20 s Simulation %.1f s"),
			BuildSeconds, EndPlacementSeconds, SimSeconds));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
