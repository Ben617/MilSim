#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Ausgebaute Verbands-KI im PIE (P4-M8), Testkarte, direkte Schritte, KI an:
// (1) Patrouille: ohne Kontakt geht der rote Trupp nacheinander mehrere Punkte um den Ausgangsort ab (Marschauftraege);
// (2) Angriff: Blau bis auf einen Soldaten ausgeschaltet (haelt das Feuer) -> Rot ist ueberlegen und erteilt sich einen
//     Angriffsauftrag auf den Gegner, der Abstand schrumpft;
// (3) hohe Verluste im Angriff -> Ausweichen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilEnemyAIP4IntegrationTest, "MilSim.Game.Integration.EnemyAIP4",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilEnemyAIP4IntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(true);
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* UnitSys = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		const UMilOrganizationSubsystem* Orgs = World ? World->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!UnitSys || UnitSys->GetStore().Num() == 0 || !Orgs || Orgs->GetModel().GetRootOrgs().Num() < 2)
		{
			return false;
		}
		UMilSimulationSubsystem* Simulation = World->GetSubsystem<UMilSimulationSubsystem>();
		UMilCommandSubsystem* Commands = World->GetSubsystem<UMilCommandSubsystem>();
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		UMilOrgAISubsystem* AI = World->GetSubsystem<UMilOrgAISubsystem>();
		AI->GetParamsMutable().bUseTactics = false; // Phase-4-Verhalten; KI mit Taktiken: MilSim.Game.Integration.TacticsAI
		const FMilOrganizationModel& Model = Orgs->GetModel();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		FMilOrgId RedRoot;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction != Blue) { RedRoot = Root; }
		}
		TArray<FMilUnitId> BlueUnits, RedUnits;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			(Identity.Faction == Blue ? BlueUnits : RedUnits).Add(Identity.Id);
		}
		auto ActiveRed = [&]()
		{
			TArray<FMilUnitId> Result;
			for (const FMilUnitId U : RedUnits) { if (Store.CanAct(U)) { Result.Add(U); } }
			return Result;
		};
		auto Centroid = [&](const TArray<FMilUnitId>& Units)
		{
			FVector Sum = FVector::ZeroVector;
			Store.ComputeCentroid(Units, Sum);
			return Sum;
		};
		auto State = [&]()
		{
			EMilOrgAIState S = EMilOrgAIState::Hold;
			AI->GetOrgState(RedRoot, S);
			return S;
		};
		// Laufender Auftrag der roten Soldaten (beendete Auftraege: FindLastOrderOfOrg)
		auto CurrentOrderType = [&]()
		{
			for (const FMilUnitId U : RedUnits)
			{
				if (!Store.CanAct(U)) { continue; }
				const FMilOrder* Order = Orders->FindOrder(Store.FindOrderState(U)->CurrentCommand);
				return Order ? Order->Type : FGameplayTag();
			}
			return FGameplayTag();
		};

		FMilOrgAIParams& Params = AI->GetParamsMutable();
		Params.bPatrol = true;
		Params.PatrolRadius = 1500.f;
		Params.bCanSupport = false;
		AI->ResetDecisionTimer();

		// (1) Patrouille (Kampf aus -> kein Kontakt)
		const FVector Home = Centroid(ActiveRed());
		TSet<FMilCommandId> PatrolOrders;
		float MaxDistance = 0.f;
		for (int32 Step = 0; Step < 1200; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			if (const FMilOrder* Order = Orders->FindLastOrderOfOrg(RedRoot))
			{
				PatrolOrders.Add(Order->Id);
			}
			MaxDistance = FMath::Max(MaxDistance, static_cast<float>(FVector::Dist2D(Centroid(ActiveRed()), Home)));
		}
		TestTrue(TEXT("Zustand Patrouille"), State() == EMilOrgAIState::Patrol);
		const FMilOrder* LastFinished = Orders->FindLastOrderOfOrg(RedRoot);
		TestTrue(TEXT("Patrouille ueber Marschauftraege"), LastFinished && LastFinished->Type == MilSimTags::Command_Move);
		TestTrue(FString::Printf(TEXT("Mehrere Patrouillenpunkte (%d)"), PatrolOrders.Num()), PatrolOrders.Num() >= 2);
		TestTrue(FString::Printf(TEXT("Vom Ausgangsort entfernt (%.0f cm)"), MaxDistance), MaxDistance > 800.f);

		// (2) Angriff: Blau haelt das Feuer, nur ein blauer Soldat bleibt; Rot richtet keinen Schaden an (Kontakt bleibt)
		FMilCommandRequest HoldFire;
		HoldFire.IssuerFaction = Blue;
		HoldFire.CommandType = MilSimTags::Command_SetROE;
		HoldFire.ParameterTag = MilSimTags::ROE_HoldFire;
		HoldFire.Units = BlueUnits;
		Commands->SubmitRequest(HoldFire);
		Simulation->RunStepsImmediately(1);
		for (int32 i = 1; i < BlueUnits.Num(); ++i)
		{
			UnitSys->ApplyDamage(BlueUnits[i], 1000.f);
		}
		const FMilUnitId Survivor = BlueUnits[0];
		for (const FMilUnitId U : RedUnits)
		{
			Store.FindWeaponStatsMutable(U)->Damage = 0.f;
		}
		MilTest::SetCombatEnabled(true);
		int32 Steps = 0;
		while (State() != EMilOrgAIState::Attack && Steps < 400)
		{
			Simulation->RunStepsImmediately(1);
			++Steps;
		}
		TestTrue(FString::Printf(TEXT("Ueberlegen -> Angriff (nach %d Schritten)"), Steps), State() == EMilOrgAIState::Attack);
		Simulation->RunStepsImmediately(2); // Befehle der KI werden im naechsten Schritt ausgefuehrt
		TestTrue(TEXT("Angriffsauftrag"), CurrentOrderType() == MilSimTags::Command_Assault.GetTag());
		const float DistanceBefore = FVector::Dist2D(Centroid(ActiveRed()), Store.FindTransform(Survivor)->Location);
		Simulation->RunStepsImmediately(300);
		const float DistanceAfter = FVector::Dist2D(Centroid(ActiveRed()), Store.FindTransform(Survivor)->Location);
		TestTrue(FString::Printf(TEXT("Rot geht auf den Gegner vor (%.0f -> %.0f cm)"), DistanceBefore, DistanceAfter),
			DistanceAfter < DistanceBefore - 800.f || DistanceAfter < 1500.f);

		// (3) Hohe Verluste im Angriff -> Ausweichen
		const TArray<FMilUnitId> Red = ActiveRed();
		for (int32 i = Red.Num() - 1; i >= 0 && ActiveRed().Num() * 2 > RedUnits.Num(); --i)
		{
			UnitSys->ApplyDamage(Red[i], 1000.f);
		}
		Steps = 0;
		while (State() != EMilOrgAIState::Withdraw && Steps < 60)
		{
			Simulation->RunStepsImmediately(1);
			++Steps;
		}
		TestTrue(TEXT("Verluste -> Ausweichen"), State() == EMilOrgAIState::Withdraw);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
