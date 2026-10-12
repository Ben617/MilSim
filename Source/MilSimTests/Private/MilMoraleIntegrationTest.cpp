#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMoraleSubsystem.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Moral und Unterdrueckung im PIE (P4-M6), direkte Schritte, KI aus:
// (1) Blau beschiesst die rote Gruppe (Rot haelt das Feuer) -> rote Soldaten werden unterdrueckt und werfen sich hin;
//     nach Feuerpause baut sich die Unterdrueckung ab und sie stehen wieder auf;
// (2) gebrochene Moral: marschierender Soldat mit Moral nahe 0 bricht ab (Auftrag beendet, haelt an, liegt);
// (3) Abbruchbedingung Mindestmoral beendet einen Marschauftrag;
// (4) Fuehrerausfall senkt die Moral des Verbandes; Einsatzbereitschaft sinkt.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilMoraleIntegrationTest, "MilSim.Game.Integration.Morale",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilMoraleIntegrationTest::RunTest(const FString& Parameters)
{
	MilTest::SetCombatEnabled(true);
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
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		const UMilMoraleSubsystem* MoraleSys = World->GetSubsystem<UMilMoraleSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));
		const FGameplayTag Red = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"));
		TArray<FMilUnitId> BlueUnits, RedUnits;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			(Identity.Faction == Blue ? BlueUnits : RedUnits).Add(Identity.Id);
		}
		auto Submit = [&](const FGameplayTag& Faction, const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FGameplayTag& Param,
			const FVector& Target = FVector::ZeroVector, const FMilOrderOptions& Options = FMilOrderOptions())
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Faction;
			Request.CommandType = Type;
			Request.Units = Units;
			Request.ParameterTag = Param;
			Request.TargetLocation = Target;
			Request.Options = Options;
			const FMilCommandId Id = Commands->SubmitRequest(Request).CommandId;
			Simulation->RunStepsImmediately(1);
			return Id;
		};

		// (1) Unterdrueckung: Rot haelt das Feuer und steht, Blau schiesst ohne Schaden (nur Unterdrueckung, keine Ausfaelle)
		Submit(Red, MilSimTags::Command_SetROE, RedUnits, MilSimTags::ROE_HoldFire);
		TMap<FMilUnitId, float> OriginalDamage;
		for (const FMilUnitId U : BlueUnits)
		{
			OriginalDamage.Add(U, Store.FindWeaponStatsMutable(U)->Damage);
			Store.FindWeaponStatsMutable(U)->Damage = 0.f;
		}
		float MaxSuppression = 0.f;
		int32 ProneRed = 0;
		for (int32 Step = 0; Step < 200; ++Step)
		{
			Simulation->RunStepsImmediately(1);
			for (const FMilUnitId U : RedUnits)
			{
				if (Store.CanAct(U))
				{
					MaxSuppression = FMath::Max(MaxSuppression, Store.FindMorale(U)->Suppression);
				}
			}
		}
		for (const FMilUnitId U : RedUnits)
		{
			ProneRed += Store.CanAct(U) && Store.FindMorale(U)->bSuppressedProne && Store.FindPosture(U)->Target == MilSimTags::Posture_Prone ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("Rot wird unterdrueckt (max. %.2f)"), MaxSuppression), MaxSuppression >= 0.6f);
		TestTrue(FString::Printf(TEXT("Unterdrueckte werfen sich hin (%d, gesamt %d)"), ProneRed, MoraleSys->NumWentProne), MoraleSys->NumWentProne > 0);

		// Feuerpause: Unterdrueckung baut sich ab, Hingeworfene stehen auf
		Submit(Blue, MilSimTags::Command_SetROE, BlueUnits, MilSimTags::ROE_HoldFire);
		for (const TPair<FMilUnitId, float>& Pair : OriginalDamage)
		{
			Store.FindWeaponStatsMutable(Pair.Key)->Damage = Pair.Value;
		}
		Simulation->RunStepsImmediately(200);
		int32 StillSuppressed = 0, StillDown = 0;
		for (const FMilUnitId U : RedUnits)
		{
			if (!Store.CanAct(U)) { continue; }
			StillSuppressed += Store.FindMorale(U)->Suppression > 0.25f ? 1 : 0;
			// Gebrochene Soldaten bleiben bewusst liegen (Moral erholt sich langsamer als die Unterdrueckung)
			StillDown += Store.FindMorale(U)->bSuppressedProne && !Store.FindMorale(U)->bBroken ? 1 : 0;
		}
		TestEqual(TEXT("Nach Feuerpause keine Unterdrueckung mehr"), StillSuppressed, 0);
		TestEqual(TEXT("Hingeworfene stehen wieder auf"), StillDown, 0);

		// (2) Gebrochene Moral beendet den Marsch eines Soldaten
		TArray<FMilUnitId> ActiveBlue = BlueUnits;
		ActiveBlue.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
		FVector Center;
		Store.ComputeCentroid(ActiveBlue, Center);
		const FMilUnitId Single = ActiveBlue.Last();
		Submit(Blue, MilSimTags::Command_Move, { Single }, FGameplayTag(), Center + FVector(-3000.f, 0.f, 0.f));
		Simulation->RunStepsImmediately(10);
		Store.FindMoraleMutable(Single)->Morale = 0.05f;
		Simulation->RunStepsImmediately(2);
		TestTrue(TEXT("Gebrochen"), Store.FindMorale(Single)->bBroken);
		TestFalse(TEXT("Gebrochen: kein Auftrag mehr"), Store.FindOrderState(Single)->CurrentCommand.IsValid());
		TestFalse(TEXT("Gebrochen: kein Marschpfad"), Store.FindPath(Single)->HasRemainingWaypoints());
		TestTrue(TEXT("Gebrochen: legt sich hin"), Store.FindPosture(Single)->Target == MilSimTags::Posture_Prone);

		// (3) Abbruchbedingung Mindestmoral
		TArray<FMilUnitId> Marchers = ActiveBlue;
		Marchers.Remove(Single);
		FMilOrderOptions Options;
		Options.Abort.MinMorale = 0.5f;
		const FMilCommandId March = Submit(Blue, MilSimTags::Command_Move, Marchers, FGameplayTag(), Center + FVector(-4000.f, 2000.f, 0.f), Options);
		Simulation->RunStepsImmediately(5);
		for (const FMilUnitId U : Marchers) { Store.FindMoraleMutable(U)->Morale = 0.4f; }
		Simulation->RunStepsImmediately(2);
		const FMilOrder* Aborted = Orders->GetHistory().FindByPredicate([March](const FMilOrder& O) { return O.Id == March; });
		TestTrue(TEXT("Marsch wegen Moral abgebrochen"), Aborted && Aborted->Status == EMilOrderStatus::Aborted && Aborted->Result == MilSimTags::OrderResult_Morale);

		// (4) Fuehrerausfall senkt die Moral; Einsatzbereitschaft sinkt
		for (const FMilUnitId U : RedUnits) { if (Store.CanAct(U)) { Store.FindMoraleMutable(U)->Morale = 1.f; } }
		FMilOrgId RedOrg;
		for (const FMilOrgId Root : Model.GetRootOrgs()) { if (Model.FindOrg(Root)->Faction == Red) { RedOrg = Root; } }
		const float ReadinessBefore = MoraleSys->ComputeReadiness(RedOrg);
		const FMilUnitId RedLeader = Model.FindOrg(RedOrg)->Commander;
		if (TestTrue(TEXT("Roter Fuehrer handlungsfaehig"), RedLeader.IsValid() && Store.CanAct(RedLeader)))
		{
			UnitSys->ApplyDamage(RedLeader, 10000.f);
			float MinMorale = 1.f;
			for (const FMilUnitId U : RedUnits) { if (Store.CanAct(U)) { MinMorale = FMath::Min(MinMorale, Store.FindMorale(U)->Morale); } }
			TestTrue(FString::Printf(TEXT("Fuehrerausfall senkt Moral (%.2f)"), MinMorale), MinMorale <= 0.85f);
			TestTrue(TEXT("Einsatzbereitschaft sinkt"), MoraleSys->ComputeReadiness(RedOrg) < ReadinessBefore);
		}
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
