#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilTestHelpers.h"
#include "MilCommandSubsystem.h"
#include "MilFormationLayout.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Ausfall des Zugfuehrers im PIE: Ersatzanker, Neuordnung der Formation, Gefallener bleibt liegen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilCasualtyIntegrationTest, "MilSim.Game.Integration.LeaderCasualty",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilCasualtyIntegrationTest::RunTest(const FString& Parameters)
{
	static constexpr double TimeoutSeconds = 60.0;

	struct FState
	{
		double PhaseStart = -1.0;
		bool bFailed = false;
		FMilOrgId BlueRoot;
		FMilUnitId Leader;
		FVector LeaderLocation = FVector::ZeroVector;
	};
	TSharedRef<FState> State = MakeShared<FState>();

	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };
	auto BlueUnits = [World, State]()
	{
		TArray<FMilUnitId> Units;
		World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(State->BlueRoot, Units);
		return Units;
	};
	// Alle handlungsfaehigen Einheiten stehen und folgen ihrem Platz
	auto Settled = [World, BlueUnits]()
	{
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		bool bAnyAssigned = false;
		for (const FMilUnitId Unit : BlueUnits())
		{
			bAnyAssigned |= Store.FindFormationSlot(Unit)->Anchor.IsValid();
			if (Store.CanAct(Unit) && Store.FindOrderState(Unit)->State != MilSimTags::UnitState_Idle)
			{
				return false;
			}
		}
		return bAnyAssigned && World()->GetSubsystem<UMilCommandSubsystem>()->NumActiveCommands() == 0;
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

	MilTest::SetCombatEnabled(false); // reine Bewegungs-/Formationspruefung ohne Feuergefecht
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	Wait(TEXT("Ausgangsformation"), [World, State, Settled]()
	{
		UWorld* W = World();
		const UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Orgs) { return false; }
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			if (Orgs->GetModel().FindOrg(Root)->Faction == GetDefault<UMilSimSettings>()->DefaultPlayerFaction)
			{
				State->BlueRoot = Root;
			}
		}
		return State->BlueRoot.IsValid() && Settled();
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State]()
	{
		if (State->bFailed) { return true; }
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		State->Leader = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().FindOrg(State->BlueRoot)->Commander;
		TestTrue(TEXT("Zugfuehrer vorhanden"), State->Leader.IsValid());
		TestFalse(TEXT("Zugfuehrer ist Wurzelanker"), Store.FindFormationSlot(State->Leader)->Anchor.IsValid());
		State->LeaderLocation = Store.FindTransform(State->Leader)->Location;
		World()->GetSubsystem<UMilUnitSubsystem>()->ApplyDamage(State->Leader, 1000.f);
		TestEqual(TEXT("Zugfuehrer gefallen"), Store.FindHealth(State->Leader)->Condition, MilSimTags::Condition_Dead.GetTag());
		return true;
	}));

	// Neuordnung abwarten (Folger bewegen sich zum neuen Anker)
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	Wait(TEXT("Formation neu eingenommen"), Settled);

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, BlueUnits]()
	{
		if (State->bFailed) { return true; }
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		int32 RootAnchors = 0;
		float WorstError = 0.f;
		for (const FMilUnitId Unit : BlueUnits())
		{
			if (!Store.CanAct(Unit))
			{
				continue;
			}
			const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
			TestNotEqual(TEXT("Niemand folgt dem Gefallenen"), Slot->Anchor, State->Leader);
			if (!Slot->Anchor.IsValid())
			{
				++RootAnchors;
				continue;
			}
			const FMilUnitTransform* Anchor = Store.FindTransform(Slot->Anchor);
			const FVector Expected = Anchor->Location + MilSim::Formation::RotateOffset(Slot->Offset, Anchor->Yaw);
			WorstError = FMath::Max(WorstError, static_cast<float>(FVector::Dist2D(Expected, Store.FindTransform(Unit)->Location)));
		}
		TestEqual(TEXT("Genau ein Ersatz-Wurzelanker"), RootAnchors, 1);
		TestTrue(FString::Printf(TEXT("Alle auf neuem Sollplatz (max. %.1f cm)"), WorstError), WorstError <= 40.f);
		TestTrue(TEXT("Gefallener bewegt sich nicht"), Store.FindTransform(State->Leader)->Location.Equals(State->LeaderLocation, 1.f));
		TestFalse(TEXT("Gefallener nicht in der Formation"), Store.FindFormationSlot(State->Leader)->Anchor.IsValid());
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
