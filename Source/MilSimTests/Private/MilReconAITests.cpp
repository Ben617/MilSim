#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel AU (AU-M6): Die angreifende KI-Seite schickt ihre Aufklaerer voraus. Die uebrigen Verbaende halten,
// bis die erste Feindmeldung eingeht (bzw. die Zeitgrenze ablaeuft), und greifen erst dann an.
// Ohne Aufklaerer greift die Seite sofort an (Gegenprobe: Rot verteidigt, haelt also nicht auf Meldungen).
namespace MilReconAITest
{
	FMilScenarioForce Force(const TCHAR* Name, int32 Count)
	{
		FMilScenarioForce F;
		F.Template = FString::Printf(TEXT("/Game/MilSim/Data/Organizations/%s.%s"), Name, Name);
		F.Count = Count;
		F.bMounted = false;
		return F;
	}

	// Testkarte L_Phase1_Test: Blau im Westen, Rot im Osten, 120 m auseinander
	UMilMapInfo* MakeTestMap()
	{
		UMilMapInfo* Map = NewObject<UMilMapInfo>(GetTransientPackage(), NAME_None, RF_Transient);
		Map->DisplayName = FText::FromString(TEXT("Testkarte Aufklaerung"));
		Map->MapPackage = TEXT("/Game/MilSim/Maps/L_Phase1_Test");
		FMilDeploymentZone& Blue = Map->Zones.AddDefaulted_GetRef();
		Blue.Name = TEXT("West"); Blue.Side = 0; Blue.Center = FVector2D(-6000.f, 0.f);
		Blue.HalfExtent = FVector2D(2500.f, 7000.f); Blue.FacingYaw = 0.f;
		FMilDeploymentZone& Red = Map->Zones.AddDefaulted_GetRef();
		Red.Name = TEXT("Ost"); Red.Side = 1; Red.Center = FVector2D(6000.f, 0.f);
		Red.HalfExtent = FVector2D(2500.f, 7000.f); Red.FacingYaw = 180.f;
		return Map;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReconAITest, "MilSim.Game.Integration.ReconBeforeAttack",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReconAITest::RunTest(const FString& Parameters)
{
	using namespace MilReconAITest;
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		if (!W || W->GetSubsystem<UMilUnitSubsystem>()->GetStore().Num() == 0)
		{
			return false;
		}
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		UMilCommandSubsystem* Commands = W->GetSubsystem<UMilCommandSubsystem>();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		const UMilUnitSubsystem* Units = W->GetSubsystem<UMilUnitSubsystem>();
		const UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		UMilMapInfo* Map = MakeTestMap();
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(TEXT(""));
		// Blau greift an: Spaehtrupp und Zug; Rot verteidigt mit einem Zug
		Setup.Sides[0].Forces = { Force(TEXT("DA_Org_TeamRecon"), 1), Force(TEXT("DA_Org_Platoon"), 1) };
		Setup.Sides[0].AIOrder = EMilScenarioAIOrder::Attack;
		Setup.Sides[1].Forces = { Force(TEXT("DA_Org_Platoon"), 1) };
		Setup.Sides[1].AIOrder = EMilScenarioAIOrder::Defend;
		Setup.Options.bPlacementPhase = false;
		FString Error;
		if (!TestTrue(FString::Printf(TEXT("Aufbau (%s)"), *Error), Scenario->BuildScenario(Setup, *Map, &Error)))
		{
			return true;
		}
		TestTrue(TEXT("Blau haelt fuer die Aufklaerung"), Scenario->IsHoldingForRecon(0));
		TestFalse(TEXT("Rot (Verteidiger) haelt nicht"), Scenario->IsHoldingForRecon(1));
		Simulation->RunStepsImmediately(1);	// Befehle werden im Schritt ausgefuehrt
		TestEqual(TEXT("der Spaehtrupp klaert auf"), Commands->GetNumReconRuns(), 1);

		// Zug von Blau: Lage merken, um zu sehen, dass er wartet
		TArray<FMilUnitId> Waiting;
		for (const FMilOrgId Org : Scenario->GetSideOrgs(0))
		{
			const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Org);
			if (Node && !Node->Branch.MatchesTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Branch.Recon"))))
			{
				Orgs->GetModel().CollectUnitsRecursive(Org, Waiting);
			}
		}
		FVector Before = FVector::ZeroVector;
		if (!TestTrue(TEXT("wartender Zug"), !Waiting.IsEmpty() && Units->GetStore().ComputeCentroid(Waiting, Before)))
		{
			return true;
		}
		const FGameplayTag Blue = Setup.Sides[0].Faction;
		Scenario->ReconWaitSeconds = 90.f;
		float Moved = 0.f;
		int32 Seconds = 0;
		for (; Seconds < 120 && Scenario->IsHoldingForRecon(0); ++Seconds)
		{
			Simulation->RunStepsImmediately(20);	// 1 s
			Scenario->UpdateReconPhase();
			FVector Now;
			if (Scenario->IsHoldingForRecon(0) && Units->GetStore().ComputeCentroid(Waiting, Now))
			{
				Moved = FMath::Max(Moved, static_cast<float>(FVector::Dist2D(Now, Before)));
			}
		}
		const int32 Reports = Commands->GetReconContactReports(Blue);
		AddInfo(FString::Printf(TEXT("Angriff nach %d s freigegeben; %d Feindmeldungen; der Zug bewegte sich beim Warten hoechstens %.0f m"),
			Seconds, Reports, Moved / 100.f));
		TestFalse(TEXT("der Angriff ist freigegeben"), Scenario->IsHoldingForRecon(0));
		TestEqual(TEXT("einmal freigegeben"), Scenario->GetReconReleases(), 1);
		TestTrue(TEXT("Freigabe durch Meldung oder Zeitgrenze"), Reports > 0 || Seconds >= 90);
		TestTrue(TEXT("der Zug hat gewartet (unter 15 m bewegt)"), Moved < 1500.f);
		// Nach der Freigabe greift der Zug an: er rueckt Richtung Feind vor
		Simulation->RunStepsImmediately(400);	// 20 s
		FVector After;
		Units->GetStore().ComputeCentroid(Waiting, After);
		AddInfo(FString::Printf(TEXT("Zug nach der Freigabe %.0f m nach Osten"), (After.X - Before.X) / 100.f));
		TestTrue(TEXT("der Zug greift an (mehr als 10 m nach Osten)"), After.X - Before.X > 1000.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
