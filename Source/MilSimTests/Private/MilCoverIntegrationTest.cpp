#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCombatSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Sandbox im PIE: das Gebaeude verdeckt die Sicht -> kein Feuer; nach einem Flankenmarsch um das Gebaeude
// entsteht Sichtkontakt und es wird geschossen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCoverIntegrationTest, "MilSim.Game.Integration.CoverBlocksSight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCoverIntegrationTest::RunTest(const FString& Parameters)
{
	static constexpr double TimeoutSeconds = 90.0;

	struct FState
	{
		double PhaseStart = -1.0;
		bool bFailed = false;
		double WaitUntil = 0.0;
		FMilOrgId BlueRoot;
	};
	TSharedRef<FState> State = MakeShared<FState>();

	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };
	auto Blue = []() { return FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue")); };
	auto Red = []() { return FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red")); };
	auto TotalShots = [World, Blue, Red]()
	{
		const UMilCombatSubsystem* Combat = World()->GetSubsystem<UMilCombatSubsystem>();
		return Combat->GetFactionStats(Blue()).ShotsFired + Combat->GetFactionStats(Red()).ShotsFired;
	};
	auto Wait = [this, State](const TCHAR* What, TFunction<bool()> Condition)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, What, Condition]()
		{
			if (State->bFailed) { return true; }
			const double Now = FPlatformTime::Seconds();
			if (State->PhaseStart < 0.0) { State->PhaseStart = Now; }
			if (Now - State->PhaseStart > TimeoutSeconds)
			{
				AddError(FString::Printf(TEXT("Zeitueberschreitung: %s"), What));
				State->bFailed = true;
				return true;
			}
			if (!Condition()) { return false; }
			State->PhaseStart = -1.0;
			return true;
		}));
	};

	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Sandbox geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase2_Sandbox"))))
	{
		return false;
	}

	// 1) Beide Seiten erzeugt; 5 s abwarten
	Wait(TEXT("Verbaende erzeugt"), [World, State, Blue]()
	{
		UWorld* W = World();
		const UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Orgs || Orgs->GetModel().GetRootOrgs().Num() < 2) { return false; }
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			if (Orgs->GetModel().FindOrg(Root)->Faction == Blue()) { State->BlueRoot = Root; }
		}
		State->WaitUntil = FPlatformTime::Seconds() + 5.0;
		return State->BlueRoot.IsValid();
	});
	Wait(TEXT("5 s ohne Sicht"), [State]() { return FPlatformTime::Seconds() >= State->WaitUntil; });

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, TotalShots, Blue]()
	{
		if (State->bFailed) { return true; }
		TestEqual(TEXT("Gebaeude verdeckt die Sicht: kein Schuss"), TotalShots(), 0);

		// 2) Erste blaue Gruppe flankiert nordoestlich um das Gebaeude
		const FMilOrganizationModel& Model = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		TArray<FMilUnitId> Squad;
		Model.CollectUnitsRecursive(Model.FindOrg(State->BlueRoot)->Children[0], Squad);
		FMilCommandRequest Move;
		Move.IssuerFaction = Blue();
		Move.CommandType = MilSimTags::Command_MoveFast;
		Move.Units = Squad;
		Move.TargetLocation = FVector(6500.f, 5500.f, 0.f); // oestlich der Gebaeudekante: freie Sicht auf die rote Gruppe
		TestTrue(TEXT("Flankenmarsch angenommen"), World()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Move).IsAccepted());
		return true;
	}));

	// 3) Sichtkontakt um die Ecke -> Feuergefecht
	Wait(TEXT("Feuergefecht nach dem Flankieren"), [TotalShots]() { return TotalShots() > 0; });

	// Diagnose im Fehlerfall: Positionen, Ziele, Sichtlinie
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, Blue]()
	{
		if (!State->bFailed) { return true; }
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const FMilOrganizationModel& Model = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		TArray<FMilUnitId> Squad, RedUnits;
		Model.CollectUnitsRecursive(Model.FindOrg(State->BlueRoot)->Children[0], Squad);
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			if (Identity.Faction != Blue()) { RedUnits.Add(Identity.Id); }
		}
		FVector BlueCenter, RedCenter;
		Store.ComputeCentroid(Squad, BlueCenter);
		Store.ComputeCentroid(RedUnits, RedCenter);
		int32 WithTarget = 0, Moving = 0;
		for (const FMilUnitId Unit : Squad)
		{
			WithTarget += Store.FindCombat(Unit)->Target.IsValid() ? 1 : 0;
			Moving += Store.FindOrderState(Unit)->State == MilSimTags::UnitState_Moving ? 1 : 0;
		}
		FHitResult Hit;
		const bool bBlocked = World()->LineTraceSingleByChannel(Hit, BlueCenter + FVector(0, 0, 160), RedCenter + FVector(0, 0, 100), ECC_WorldStatic);
		AddError(FString::Printf(TEXT("Diagnose: Gruppe bei %s (in Bewegung %d), Rot bei %s, mit Ziel %d, Sichtlinie %s%s"),
			*BlueCenter.ToCompactString(), Moving, *RedCenter.ToCompactString(), WithTarget,
			bBlocked ? TEXT("blockiert durch ") : TEXT("frei"), bBlocked && Hit.GetActor() ? *Hit.GetActor()->GetActorLabel() : TEXT("")));
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
