#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilOrganizationSubsystem.h"
#include "MilPlayerController.h"
#include "MilRtsCameraPawn.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Wunsch des Benutzers 2026-11-15: Zu Gefechtsbeginn steht die Kamera mittig ueber den eigenen Einheiten
// (Aufstellungsraum) und schaut Richtung Feind - nicht irgendwo auf der Karte.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCameraStartTest, "MilSim.Game.Integration.CameraStart",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCameraStartTest::RunTest(const FString& Parameters)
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
		Setup.World.Seed = 560;
		Setup.World.SizeMetersX = 2000.f;
		Setup.World.SizeMetersY = 2000.f;
		Setup.World.SettlementsPerSqKm = 0.f;
		Setup.Options.bPlacementPhase = true;
		FMilScenarioForce Force;
		Force.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon");
		Setup.Sides[0].Forces = { Force };
		Setup.Sides[1].Forces = { Force };
		Instance->SetEditedWorld(nullptr);
		FString Error;
		TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), Scenario->BuildScenario(Setup, &Error));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));	// einige Bilder: PlayerTick setzt die Kamera
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		AMilPlayerController* PC = W ? Cast<AMilPlayerController>(W->GetFirstPlayerController()) : nullptr;
		AMilRtsCameraPawn* Camera = PC ? PC->GetPawn<AMilRtsCameraPawn>() : nullptr;
		UMilScenarioSubsystem* Scenario = W->GetSubsystem<UMilScenarioSubsystem>();
		if (!TestNotNull(TEXT("Spieler mit Kamera"), Camera) || !Scenario->IsBuilt())
		{
			return true;
		}
		TArray<FMilUnitId> Units;
		const UMilOrganizationSubsystem* Orgs = W->GetSubsystem<UMilOrganizationSubsystem>();
		for (const FMilOrgId Org : Scenario->GetSideOrgs(0))
		{
			Orgs->GetModel().CollectUnitsRecursive(Org, Units);
		}
		FVector Centroid;
		if (!TestTrue(TEXT("eigene Soldaten"), W->GetSubsystem<UMilUnitSubsystem>()->GetStore().ComputeCentroid(Units, Centroid)))
		{
			return true;
		}
		const double Off = FVector::Dist2D(Camera->GetActorLocation(), Centroid);
		const FMilDeploymentZone* Enemy = Scenario->FindZone(1);
		const FVector2D ToEnemy = Enemy->Center - FVector2D(Centroid);
		const float Wanted = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(ToEnemy.Y, ToEnemy.X)));
		const float YawError = FMath::Abs(FRotator::NormalizeAxis(Camera->GetActorRotation().Yaw - Wanted));
		AddInfo(FString::Printf(TEXT("Kamera %.1f m vom Schwerpunkt der eigenen Soldaten, Blick %.0f Grad (Feind %.0f Grad), Zoom %.0f m"),
			Off / 100.0, Camera->GetActorRotation().Yaw, Wanted, Camera->GetCurrentArmLength() / 100.f));
		TestTrue(TEXT("Kamera mittig ueber den eigenen Soldaten (unter 20 m)"), Off < 2000.0);
		TestTrue(TEXT("Blick Richtung Feind (unter 5 Grad)"), YawError < 5.f);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
