#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Spieltest 2026-11-16 ("Fahrzeuge bewegen sich nach einem Kampf nicht mehr, kaempfen aber"): Faellt der Panzerfahrer,
// uebernimmt der Kommandant das Steuer (Notfall, Landfahrzeug) - der Richtschuetze bleibt an der Waffe.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEmergencyDriverTest, "MilSim.Game.Integration.EmergencyDriver",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilEmergencyDriverTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* W = AutomationCommon::GetAnyGameWorld();
		UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilCrewSubsystem* Crew = W ? W->GetSubsystem<UMilCrewSubsystem>() : nullptr;
		UMilVehicleSubsystem* Vehicles = W ? W->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		UMilVehicleMovementSubsystem* Movement = W ? W->GetSubsystem<UMilVehicleMovementSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Orgs || !Units || !Crew || !Vehicles || !Movement || !Simulation)
		{
			return false;
		}
		const UMilOrgTemplate* Template = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_TankCrew.DA_Org_TankCrew"));
		if (!TestNotNull(TEXT("Panzerbesatzung"), Template))
		{
			return true;
		}
		const FMilOrgId Org = Orgs->SpawnFromTemplate(*Template, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")),
			FTransform(FVector(-3000.f, 5000.f, 0.f)), 300.f);
		Crew->MountImmediately(Org);
		Simulation->RunStepsImmediately(5);
		TArray<FMilVehicleId> OrgVehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Org, OrgVehicles);
		if (!TestEqual(TEXT("ein Panzer"), OrgVehicles.Num(), 1))
		{
			return true;
		}
		const FMilVehicleId Tank = OrgVehicles[0];
		TestTrue(TEXT("faehrt mit Fahrer"), Movement->CanDrive(Tank));
		const UMilVehicleDefinition* Definition = Vehicles->GetStore().FindDefinition(Tank);
		const FMilVehicleRuntime* Runtime = Vehicles->GetStore().FindRuntime(Tank);
		FMilUnitId Driver, Gunner;
		for (int32 s = 0; s < Runtime->Seats.Num() && s < Definition->Seats.Num(); ++s)
		{
			Driver = Definition->Seats[s].Role == MilSimTags::SeatRole_Driver ? Runtime->Seats[s] : Driver;
			Gunner = Definition->Seats[s].Role == MilSimTags::SeatRole_Gunner ? Runtime->Seats[s] : Gunner;
		}
		if (!TestTrue(TEXT("Fahrer und Richtschuetze sitzen"), Driver.IsValid() && Gunner.IsValid()))
		{
			return true;
		}
		Units->ApplyDamage(Driver, 100000.f);
		Simulation->RunStepsImmediately(40);
		TestTrue(TEXT("nach dem Ausfall des Fahrers faehrt der Panzer wieder (Notfahrer)"), Movement->CanDrive(Tank));
		const FMilVehicleRuntime* After = Vehicles->GetStore().FindRuntime(Tank);
		bool bGunnerStays = false;
		for (int32 s = 0; s < After->Seats.Num() && s < Definition->Seats.Num(); ++s)
		{
			bGunnerStays |= Definition->Seats[s].Role == MilSimTags::SeatRole_Gunner && After->Seats[s] == Gunner;
		}
		TestTrue(TEXT("der Richtschuetze bleibt an der Waffe"), bGunnerStays);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
