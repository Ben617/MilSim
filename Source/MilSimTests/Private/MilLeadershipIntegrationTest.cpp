#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilOrgTemplate.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Hierarchie und Fuehrung im PIE (P4-M2), direkte Schritte:
// Zugfuehrer faellt -> ein Gruppenfuehrer fuehrt den Zug; faellt auch dieser -> dessen Nachfolger (Truppfuehrer)
// fuehrt Gruppe und Zug; der Zug marschiert danach weiterhin als Formation und erfuellt den Auftrag.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilLeadershipIntegrationTest, "MilSim.Game.Integration.Leadership",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilLeadershipIntegrationTest::RunTest(const FString& Parameters)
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
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		if (!UnitSys || UnitSys->GetStore().Num() == 0)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilOrganizationSubsystem* OrgSys = World->GetSubsystem<UMilOrganizationSubsystem>();
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		const FMilOrganizationModel& Model = OrgSys->GetModel();
		const FMilUnitStore& Store = UnitSys->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction == Blue)
			{
				Platoon = Root;
			}
		}
		if (!TestTrue(TEXT("Blauer Zug"), Platoon.IsValid()))
		{
			return true;
		}
		auto MoveAndWait = [&](FMilOrgId Org, const FVector& Offset, int32 MaxSteps) -> const FMilOrder*
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			Units.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
			FVector Center;
			Store.ComputeCentroid(Units, Center);
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Move;
			Request.Units = Units;
			Request.TargetLocation = Center + Offset;
			const FMilCommandId Id = Commands->SubmitRequest(Request).CommandId;
			for (int32 i = 0; i < MaxSteps; ++i)
			{
				Simulation->RunStepsImmediately(1);
				if (i > 0 && !Orders->FindOrder(Id))
				{
					break;
				}
			}
			return Orders->GetHistory().FindByPredicate([Id](const FMilOrder& O) { return O.Id == Id; });
		};

		// (1) Nachfolge
		const FMilOrgNode* PlatoonNode = Model.FindOrg(Platoon);
		const FMilUnitId PlatoonLeader = PlatoonNode->Commander;
		const FMilOrgId FirstSquad = PlatoonNode->Children[0];
		const FMilUnitId SquadLeader = Model.FindOrg(FirstSquad)->Commander;
		UnitSys->ApplyDamage(PlatoonLeader, 10000.f);
		TestEqual(TEXT("Gruppenfuehrer der 1. Gruppe fuehrt den Zug"), Model.FindOrg(Platoon)->Commander, SquadLeader);

		UnitSys->ApplyDamage(SquadLeader, 10000.f);
		const FMilUnitId NewSquadLeader = Model.FindOrg(FirstSquad)->Commander;
		TestTrue(TEXT("Gruppe hat neuen, handlungsfaehigen Fuehrer"), NewSquadLeader.IsValid() && Store.CanAct(NewSquadLeader) && NewSquadLeader != SquadLeader);
		TestEqual(TEXT("Neuer Gruppenfuehrer fuehrt auch den Zug"), Model.FindOrg(Platoon)->Commander, NewSquadLeader);
		const FMilUnitIdentity* NewIdentity = Store.FindIdentity(NewSquadLeader);
		TestTrue(TEXT("Nachfolger hat Fuehrerrolle (Truppfuehrer)"), NewIdentity && NewIdentity->Role == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.Leader")));

		const FMilOrder* PlatoonOrder = MoveAndWait(Platoon, FVector(2000.f, 1000.f, 0.f), 1500);
		TestTrue(TEXT("Zug mit Nachfolger erfuellt Marschauftrag"), PlatoonOrder && PlatoonOrder->Status == EMilOrderStatus::Succeeded);

		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

// Kompanie aus dem Template (Kp > 3 Zg > Grp > Trp, 85 Soldaten) auf der Stress-Karte (Platz fuer die Formation):
// marschiert als Formation und erfuellt den Auftrag (P4-M2).
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCompanyMoveIntegrationTest, "MilSim.Game.Integration.CompanyMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCompanyMoveIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!UnitSys || !Simulation)
		{
			return false;
		}
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		UMilOrganizationSubsystem* OrgSys = World->GetSubsystem<UMilOrganizationSubsystem>();
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		const FMilOrganizationModel& Model = OrgSys->GetModel();
		const FMilUnitStore& Store = UnitSys->GetStore();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		auto MoveAndWait = [&](FMilOrgId Org, const FVector& Offset, int32 MaxSteps) -> const FMilOrder*
		{
			TArray<FMilUnitId> Units;
			Model.CollectUnitsRecursive(Org, Units);
			FVector Center;
			Store.ComputeCentroid(Units, Center);
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Move;
			Request.Units = Units;
			Request.TargetLocation = Center + Offset;
			const FMilCommandId Id = Commands->SubmitRequest(Request).CommandId;
			for (int32 i = 0; i < MaxSteps; ++i)
			{
				Simulation->RunStepsImmediately(1);
				if (i > 0 && !Orders->FindOrder(Id))
				{
					break;
				}
			}
			return Orders->GetHistory().FindByPredicate([Id](const FMilOrder& O) { return O.Id == Id; });
		};

		// (2) Kompanie
		const UMilOrgTemplate* CompanyTemplate = LoadObject<UMilOrgTemplate>(nullptr, TEXT("/Game/MilSim/Data/Organizations/DA_Org_Company.DA_Org_Company"));
		if (!TestNotNull(TEXT("Kompanie-Template (create_phase4_content.py)"), CompanyTemplate))
		{
			return true;
		}
		const FTransform Origin(FRotator::ZeroRotator, FVector(-50000.f, 0.f, 0.f));
		const FMilOrgId Company = OrgSys->SpawnFromTemplate(*CompanyTemplate, Blue, Origin, 250.f);
		World->GetSubsystem<UMilFormationSubsystem>()->SnapOrgToFormation(Company, Origin);
		TArray<FMilUnitId> CompanyUnits;
		Model.CollectUnitsRecursive(Company, CompanyUnits);
		TestEqual(TEXT("Kompanie: 1 + 3 x 28 Soldaten"), CompanyUnits.Num(), 85);
		TestEqual(TEXT("Kompanie hat 3 Zuege"), Model.FindOrg(Company)->Children.Num(), 3);
		TestEqual(TEXT("Hierarchietiefe Kompanie > Zug > Gruppe > Trupp"), Model.GetDepth(Model.GetOrgOfUnit(CompanyUnits.Last())), 3);
		const FMilOrder* CompanyOrder = MoveAndWait(Company, FVector(5000.f, 0.f, 0.f), 3000);
		if (!CompanyOrder)
		{
			// Diagnose: noch laufender Auftrag, verbliebene Einheiten
			const FMilOrgNode* CompanyNode = Model.FindOrg(Company);
			if (const FMilOrder* Running = CompanyNode ? Orders->FindOrder(CompanyNode->CurrentCommand) : nullptr)
			{
				FString Report;
				for (int32 i = 0; i < Running->RemainingUnits.Num() && i < 8; ++i)
				{
					const FMilUnitId U = Running->RemainingUnits[i];
					const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(U);
					Report += FString::Printf(TEXT(" %s@%s state=%s anchor=%s path=%d;"), *U.ToString(), *Store.FindTransform(U)->Location.ToCompactString(),
						*Store.FindOrderState(U)->State.ToString(), Slot ? *Slot->Anchor.ToString() : TEXT("-"), Store.FindPath(U)->Waypoints.Num() - Store.FindPath(U)->NextWaypoint);
				}
				AddInfo(FString::Printf(TEXT("Diagnose Kompanie: %d von %d verblieben:%s"), Running->RemainingUnits.Num(), Running->Units.Num(), *Report));
			}
		}
		TestTrue(FString::Printf(TEXT("Kompanie erfuellt Marschauftrag (%s)"), CompanyOrder ? LexToString(CompanyOrder->Status) : TEXT("-")),
			CompanyOrder && CompanyOrder->Status == EMilOrderStatus::Succeeded && CompanyOrder->Arrived == 85);
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
