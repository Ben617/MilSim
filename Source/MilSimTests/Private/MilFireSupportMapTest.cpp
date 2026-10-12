#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMinimapSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Uebungskarte L_FireSupport_Test (Scripts/Python/create_firesupport_map.py): Verbaende vorhanden; Moerser und Feldgeschuetz
// feuern auf Anforderung; Funker erreicht das Geschuetz ueber jede Entfernung. KI und Kampf zunaechst aus.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFireSupportMapTest, "MilSim.Game.Integration.FireSupportMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFireSupportMapTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Uebungskarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_FireSupport_Test"))))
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
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilCombatSubsystem* Combat = World->GetSubsystem<UMilCombatSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilVehicleStore& VStore = World->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
		const UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>();
		const FMilUnitStore& Store = Units->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));

		// Verbaende: 7 blaue, 4 rote Wurzeln; Moerser, Feldgeschuetz, Jeeps
		int32 BlueRoots = 0, RedRoots = 0;
		FMilOrgId MortarTeam, ArtilleryTeam, SniperTeam, RedOpen;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			const FMilOrgNode* Node = Model.FindOrg(Root);
			(Node->Faction == Blue ? BlueRoots : RedRoots)++;
			if (Node->Name.Contains(TEXT("Moersertrupp"))) { MortarTeam = Root; }
			if (Node->Name.Contains(TEXT("Artillerietrupp"))) { ArtilleryTeam = Root; }
			if (Node->Name.Contains(TEXT("Scharfschuetzentrupp"))) { SniperTeam = Root; }
		}
		TestEqual(TEXT("Sieben blaue Verbaende"), BlueRoots, 7);
		TestEqual(TEXT("Vier rote Verbaende"), RedRoots, 4);
		if (!TestTrue(TEXT("Moerser-, Artillerie- und Scharfschuetzentrupp"), MortarTeam.IsValid() && ArtilleryTeam.IsValid() && SniperTeam.IsValid()))
		{
			return true;
		}
		int32 RedVehicles = 0;
		for (const FMilVehicleIdentity& V : VStore.GetIdentities()) { RedVehicles += V.Faction == Red ? 1 : 0; }
		TestEqual(TEXT("Zwei rote Jeeps"), RedVehicles, 2);
		const TArray<FMilVehicleId> Guns = Model.FindOrg(ArtilleryTeam)->Vehicles;
		if (!TestEqual(TEXT("Feldgeschuetz beim Artillerietrupp"), Guns.Num(), 1))
		{
			return true;
		}

		// Minimap: Ausschnitt = Navmesh-Volumen (1,2 x 0,6 km), Hindernisse (Mauern, Gebaeude, Kisten), nicht der Boden
		if (UMilMinimapSubsystem* Minimap = World->GetSubsystem<UMilMinimapSubsystem>())
		{
			const FBox2D Bounds = Minimap->GetWorldBounds();
			TestTrue(FString::Printf(TEXT("Minimap-Ausschnitt %.0f x %.0f m"), Bounds.GetSize().X / 100.0, Bounds.GetSize().Y / 100.0),
				Bounds.bIsValid && FMath::IsNearlyEqual(Bounds.GetSize().X, 120000.0, 2000.0) && FMath::IsNearlyEqual(Bounds.GetSize().Y, 60000.0, 2000.0));
			TestEqual(TEXT("Minimap-Hindernisse"), Minimap->GetObstacles().Num(), 9);
		}
		auto Submit = [&](const FGameplayTag& Type, const TArray<FMilUnitId>& InUnits, const FVector& Target, const FGameplayTag& Param)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = Type;
			Request.Units = InUnits;
			Request.TargetLocation = Target;
			Request.ParameterTag = Param;
			const FMilCommandResult Result = Commands->SubmitRequest(Request);
			Simulation->RunStepsImmediately(1);
			return Result;
		};
		TArray<FMilUnitId> MortarUnits, ArtilleryUnits, SniperUnits, AllBlue;
		Model.CollectUnitsRecursive(MortarTeam, MortarUnits);
		Model.CollectUnitsRecursive(ArtilleryTeam, ArtilleryUnits);
		Model.CollectUnitsRecursive(SniperTeam, SniperUnits);
		for (const FMilUnitIdentity& Identity : Store.GetIdentities()) { if (Identity.Faction == Blue) { AllBlue.Add(Identity.Id); } }
		Submit(MilSimTags::Command_SetROE, AllBlue, FVector::ZeroVector, MilSimTags::ROE_HoldFire);

		// Artillerietrupp besetzt das Geschuetz
		Submit(MilSimTags::Command_Mount, ArtilleryUnits, FVector::ZeroVector, FGameplayTag());
		const int32 GunnerSeat = VStore.FindDefinition(Guns[0])->FindSeat(MilSimTags::SeatRole_Gunner);
		int32 Steps = 0;
		while (!VStore.FindRuntime(Guns[0])->Seats[GunnerSeat].IsValid() && Steps < 900) { Simulation->RunStepsImmediately(1); ++Steps; }
		TestTrue(TEXT("Geschuetz besetzt"), VStore.FindRuntime(Guns[0])->Seats[GunnerSeat].IsValid());

		// Moerser: Anforderung aus dem Trupp auf die Gruppe hinter der Mauer (x = +150 m); Geschuetz: Funker auf die Gruppe im Offenen
		MilTest::SetCombatEnabled(true);
		const int32 ShotsBefore = Combat->GetFactionStats(Blue).IndirectShots;
		const FString MortarShooter = Combat->RequestFireMission(Blue, MortarUnits, FVector(15000.f, 0.f, 0.f), 1);
		TestTrue(FString::Printf(TEXT("Moerser nimmt an (%s)"), *MortarShooter), MortarShooter.Contains(TEXT("Moerser")));
		const FString GunShooter = Combat->RequestFireMission(Blue, SniperUnits, FVector(45000.f, 0.f, 0.f), 1);
		TestTrue(FString::Printf(TEXT("Funker erreicht das Geschuetz (%s)"), *GunShooter), GunShooter.Contains(TEXT("Feldgeschuetz")));
		TestTrue(FString::Printf(TEXT("Rueckmeldung im HUD (%s)"), *Combat->GetLastFireMissionReport().Text), Combat->GetLastFireMissionReport().Text.Contains(TEXT("uebernimmt")));
		int32 Launches = 0;
		const FDelegateHandle LaunchHandle = Combat->OnShellLaunched.AddLambda([&Launches](const FVector&, const FVector&) { ++Launches; });
		Simulation->RunStepsImmediately(500);
		TestEqual(TEXT("Moerser und Geschuetz haben gefeuert"), Combat->GetFactionStats(Blue).IndirectShots - ShotsBefore, 2);
		Combat->OnShellLaunched.Remove(LaunchHandle);
		TestEqual(TEXT("Abschuss-Ereignisse (gelbe Debug-Markierung)"), Launches, 2);
		const FString NoWeapon = Combat->RequestFireMission(Red, { Store.GetIdentities()[0].Id }, FVector::ZeroVector);
		TestTrue(TEXT("Ohne Waffe: Rueckmeldung 'keine'"), NoWeapon.IsEmpty() && Combat->GetLastFireMissionReport().Text.Contains(TEXT("keine")));
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	return true;
}

#endif
