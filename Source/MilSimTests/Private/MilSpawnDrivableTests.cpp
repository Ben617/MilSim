#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilOrganizationSubsystem.h"
#include "MilScenarioSetup.h"
#include "MilScenarioSubsystem.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldDescription.h"
#include "MilWorldSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-16 ("manche Einheiten spawnen an Orten, von denen sie mit Fahrzeugen nicht wegkommen"): Im blauen
// Aufstellungsraum steht ein steiler Huegel. Nach dem Aufbau steht kein Landfahrzeug auf einem Hang, den sein
// Fahrgestell nicht schafft.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilSpawnDrivableTest, "MilSim.Game.Integration.SpawnDrivable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilSpawnDrivableTest::RunTest(const FString& Parameters)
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
		UMilWorldDescription* World = NewObject<UMilWorldDescription>(Instance);
		World->InitGrid(2000.f, 2000.f, 20.f, 40.f, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Terrain"), false));
		const FVector2D BlueAt = World->OriginCm() + World->HeightField.SizeCm() * FVector2D(0.2, 0.5);
		const FVector2D RedAt = World->OriginCm() + World->HeightField.SizeCm() * FVector2D(0.8, 0.5);
		// Steiler Huegel: 60 m hoch auf 80 m Radius - mitten im Raum weit ueber 30 Grad
		World->AddHill(BlueAt, 8000.f, 6000.f);
		World->SetZone(0, BlueAt, FVector2D(10000.f, 10000.f), FText::FromString(TEXT("Blau")));
		World->SetZone(1, RedAt, FVector2D(10000.f, 10000.f), FText::FromString(TEXT("Rot")));
		Instance->SetEditedWorld(World);
		FMilScenarioSetup Setup = FMilScenarioSetup::MakeDefault(GetDefault<UMilSimSettings>()->GeneratedMapInfo.ToString());
		Setup.bGenerateWorld = true;
		FMilScenarioForce Tanks;
		Tanks.Template = TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_PzKp.DA_Org_DEU_PzKp");
		FMilScenarioForce Foe;
		Foe.Template = TEXT("/Game/MilSim/Data/Organizations/DA_Org_Platoon.DA_Org_Platoon");
		Setup.Sides[0].Forces = { Tanks };
		Setup.Sides[1].Forces = { Foe };
		FString Error;
		const bool bBuilt = Scenario->BuildScenario(Setup, &Error);
		Instance->SetEditedWorld(nullptr);
		if (!TestTrue(FString::Printf(TEXT("Gefecht aufgebaut (%s)"), *Error), bBuilt))
		{
			return true;
		}
		const UMilWorldSubsystem* Worlds = W->GetSubsystem<UMilWorldSubsystem>();
		const FMilVehicleStore& Store = W->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		int32 Land = 0, TooSteep = 0;
		float Steepest = 0.f;
		for (int32 v = 0; v < Store.Num(); ++v)
		{
			const UMilVehicleDefinition* Def = Store.GetDefinitions()[v];
			if (!Def || Def->Category != EMilVehicleCategory::Land)
			{
				continue;
			}
			++Land;
			const float Slope = Worlds->GetSlopeDegreesAt(Store.GetTransforms()[v].Location);
			Steepest = FMath::Max(Steepest, Slope);
			TooSteep += Slope > Def->Movement.MaxSlopeDegrees ? 1 : 0;
		}
		AddInfo(FString::Printf(TEXT("%d Landfahrzeuge, steilster Platz %.1f Grad, zu steil: %d; Huegel in der Mitte %.1f Grad"),
			Land, Steepest, TooSteep, Worlds->GetSlopeDegreesAt(FVector(BlueAt + FVector2D(4000.0, 0.0), 0.0))));
		TestTrue(TEXT("Fahrzeuge aufgestellt"), Land > 0);
		TestEqual(TEXT("kein Fahrzeug an einem zu steilen Hang"), TooSteep, 0);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
