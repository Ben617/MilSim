#include "Misc/AutomationTest.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilDroneSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrgTemplate.h"
#include "MilOrganizationSubsystem.h"
#include "MilReportSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Kapitel AU (AU-M5): Drohnentrupp der Aufklaerung. Der Gegner steht hinter einer Mauer, die dem Trupp am Boden die
// Sicht nimmt. Mit dem Befehl "Aufklaeren" startet die Kleindrohne beim Trupp, kreist vor ihm Richtung Ziel und meldet
// den Gegner von oben. Ein anderer Befehl beendet die Aufklaerung - die Drohne kehrt zurueck und landet beim Trupp.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReconDroneTest, "MilSim.Game.Integration.ReconDrone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReconDroneTest::RunTest(const FString& Parameters)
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
		UMilCommandSubsystem* Commands = W ? W->GetSubsystem<UMilCommandSubsystem>() : nullptr;
		UMilUnitSubsystem* Units = W ? W->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		UMilDroneSubsystem* Drones = W ? W->GetSubsystem<UMilDroneSubsystem>() : nullptr;
		UMilVehicleSubsystem* Vehicles = W ? W->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
		if (!Orgs || !Commands || !Units || !Simulation || !Drones || !Vehicles)
		{
			return false;
		}
		const UMilOrgTemplate* DroneTeam = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_TeamReconUAV.DA_Org_TeamReconUAV"));
		const UMilOrgTemplate* Enemy = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Organizations/DA_Org_Fireteam.DA_Org_Fireteam"));
		const UMilOrgTemplate* Platoon = LoadObject<UMilOrgTemplate>(nullptr,
			TEXT("/Game/MilSim/Data/Real/Organizations/DA_Org_DEU_AufklZg.DA_Org_DEU_AufklZg"));
		if (!TestNotNull(TEXT("Drohnentrupp"), DroneTeam) || !TestNotNull(TEXT("Gegner"), Enemy) || !TestNotNull(TEXT("deutscher Spaehzug"), Platoon))
		{
			return true;
		}
		// Daten: der deutsche Spaehzug fuehrt den Drohnentrupp
		// ND-M2: im deutschen Spaehzug steht die nationale Kopie des Drohnentrupps (DA_Org_DEU_A_TeamReconUAV)
		const bool bInPlatoon = Platoon->Children.ContainsByPredicate([DroneTeam](const FMilOrgTemplateChild& C)
		{
			return C.Template && (C.Template == DroneTeam || C.Template->GetName().EndsWith(TEXT("_TeamReconUAV")));
		});
		TestTrue(TEXT("Spaehzug (DEU) mit Drohnentrupp"), bInPlatoon);

		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		const FVector Start(-3000.f, 5000.f, 0.f);
		const FVector EnemyAt = Start + FVector(35000.f, 0.f, 0.f);	// 350 m voraus
		// Die gegnerischen Soldaten der Karte fallen aus - sonst entdecken sie den Trupp, und er weicht aus (wie ReconJumps)
		TArray<FMilUnitId> MapFoes;
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			if (Identity.Faction != Blue)
			{
				MapFoes.Add(Identity.Id);
			}
		}
		for (const FMilUnitId MapFoe : MapFoes)
		{
			Units->ApplyDamage(MapFoe, 100000.f);
		}
		const FMilOrgId Team = Orgs->SpawnFromTemplate(*DroneTeam, Blue, FTransform(FRotator::ZeroRotator, Start), 300.f);
		const FMilOrgId Foe = Orgs->SpawnFromTemplate(*Enemy, Red, FTransform(FRotator(0.f, 180.f, 0.f), EnemyAt), 300.f);
		// Deckung: Mauer 100 m vor dem Gegner, 40 m breit, 6 m hoch
		if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AStaticMeshActor* Wall = W->SpawnActor<AStaticMeshActor>(EnemyAt - FVector(10000.f, 0.f, 0.f), FRotator::ZeroRotator, Params))
			{
				Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Wall->GetStaticMeshComponent()->SetStaticMesh(Cube);
				Wall->SetActorScale3D(FVector(1.f, 40.f, 12.f));	// 1 x 40 x 12 m (halb im Boden)
				Wall->GetStaticMeshComponent()->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			}
		}
		Simulation->RunStepsImmediately(40);
		TArray<FMilUnitId> TeamUnits;
		TArray<FMilVehicleId> TeamVehicles;
		Orgs->GetModel().CollectUnitsRecursive(Team, TeamUnits);
		Orgs->GetModel().CollectVehiclesRecursive(Team, TeamVehicles);
		if (!TestTrue(TEXT("Trupp mit Drohne"), TeamUnits.Num() == 2 && TeamVehicles.Num() == 1))
		{
			AddInfo(FString::Printf(TEXT("Soldaten %d, Fahrzeuge %d"), TeamUnits.Num(), TeamVehicles.Num()));
			return true;
		}
		const FMilVehicleId Drone = TeamVehicles[0];
		const int32 D = Vehicles->GetStore().IndexOf(Drone);
		TestFalse(TEXT("vor dem Befehl am Boden"), Vehicles->GetStore().GetMotions()[D].bAirborne);

		FMilCommandRequest Request;
		Request.IssuerFaction = Blue;
		Request.CommandType = MilSimTags::Command_Recon;
		Request.Units = TeamUnits;
		Request.TargetLocation = EnemyAt;
		Request.bImmediate = true;
		if (!TestTrue(TEXT("Aufklaerungsbefehl angenommen"), Commands->SubmitRequest(Request).IsAccepted()))
		{
			return true;
		}
		Simulation->RunStepsImmediately(5);
		TestEqual(TEXT("Drohne gestartet"), Drones->NumLaunches(), 1);
		float MaxAltitude = 0.f;
		for (int32 Step = 0; Step < 1800 && (Drones->NumContactsReported() == 0 || Commands->GetReconContactReports() == 0); ++Step)
		{
			Simulation->RunStepsImmediately(1);
			MaxAltitude = FMath::Max(MaxAltitude, Vehicles->GetStore().GetMotions()[Vehicles->GetStore().IndexOf(Drone)].Altitude);
		}
		FVector TeamAt;
		Units->GetStore().ComputeCentroid(TeamUnits, TeamAt);
		AddInfo(FString::Printf(TEXT("Drohne: hoechstens %.0f m Hoehe, %d Kontakte gemeldet; Trupp %.0f m vor dem Gegner"),
			MaxAltitude / 100.f, Drones->NumContactsReported(), FVector::Dist2D(TeamAt, EnemyAt) / 100.0));
		TestTrue(TEXT("die Drohne ist aufgestiegen"), MaxAltitude > 2000.f);
		TestTrue(TEXT("die Drohne sieht den Gegner hinter der Mauer"), Drones->NumContactsReported() > 0);
		TestTrue(TEXT("die Aufklaerung meldet den Feind"), Commands->GetReconContactReports() > 0);
		TArray<FMilReport> Recent;
		W->GetSubsystem<UMilReportSubsystem>()->GetRecent(Blue, 600.f, Recent);
		for (const FMilReport& R : Recent)
		{
			AddInfo(FString::Printf(TEXT("Meldung: %s"), *R.Text));
		}

		// Anderer Befehl: die Aufklaerung endet, die Drohne landet beim Trupp
		FMilCommandRequest Back;
		Back.IssuerFaction = Blue;
		Back.CommandType = MilSimTags::Command_Move;
		Back.Units = TeamUnits;
		Back.TargetLocation = Start;
		Back.bImmediate = true;
		TestTrue(TEXT("Rueckmarsch angenommen"), Commands->SubmitRequest(Back).IsAccepted());
		for (int32 Step = 0; Step < 2400 && Drones->NumLandings() == 0; ++Step)
		{
			Simulation->RunStepsImmediately(1);
		}
		const int32 After = Vehicles->GetStore().IndexOf(Drone);
		TestEqual(TEXT("Drohne gelandet"), Drones->NumLandings(), 1);
		TestEqual(TEXT("ausser Betrieb"), Drones->NumActive(), 0);
		if (After != INDEX_NONE)
		{
			FVector Operator;
			Units->GetStore().ComputeCentroid(TeamUnits, Operator);
			const double Gap = FVector::Dist2D(Vehicles->GetStore().GetTransforms()[After].Location, Operator);
			AddInfo(FString::Printf(TEXT("gelandet %.0f m vom Trupp"), Gap / 100.0));
			TestFalse(TEXT("am Boden"), Vehicles->GetStore().GetMotions()[After].bAirborne);
			TestTrue(TEXT("beim Trupp (unter 30 m)"), Gap < 3000.0);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
