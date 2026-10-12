#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilTestHelpers.h"
#include "MilCommandSubsystem.h"
#include "MilFormationLayout.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilFormationIntegration
{
	static UWorld* World() { return AutomationCommon::GetAnyGameWorld(); }

	// Alle Einheiten des Verbandes stehen (Idle) und keine Befehle sind offen
	static bool IsSettled(FMilOrgId Org)
	{
		UWorld* W = World();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		if (W->GetSubsystem<UMilCommandSubsystem>()->NumActiveCommands() > 0)
		{
			return false;
		}
		TArray<FMilUnitId> Units;
		W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Org, Units);
		for (const FMilUnitId Unit : Units)
		{
			if (Store.FindOrderState(Unit)->State != MilSimTags::UnitState_Idle)
			{
				return false;
			}
		}
		return true;
	}

	// Jede Folger-Einheit steht auf ihrem Sollplatz relativ zu ihrem Anker
	static void CheckSlots(FAutomationTestBase& Test, FMilOrgId Org, const TCHAR* Context)
	{
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		TArray<FMilUnitId> Units;
		World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(Org, Units);
		float WorstError = 0.f;
		for (const FMilUnitId Unit : Units)
		{
			const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
			if (!Slot->Anchor.IsValid())
			{
				continue;
			}
			const FMilUnitTransform* Anchor = Store.FindTransform(Slot->Anchor);
			const FVector Expected = Anchor->Location + MilSim::Formation::RotateOffset(Slot->Offset, Anchor->Yaw);
			WorstError = FMath::Max(WorstError, static_cast<float>(FVector::Dist2D(Expected, Store.FindTransform(Unit)->Location)));
		}
		Test.TestTrue(FString::Printf(TEXT("%s: alle Einheiten auf Sollplatz (max. Abweichung %.1f cm)"), Context, WorstError), WorstError <= 40.f);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilFormationIntegrationTest, "MilSim.Game.Integration.FormationAndTeam",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilFormationIntegrationTest::RunTest(const FString& Parameters)
{
	using namespace MilFormationIntegration;
	static constexpr double TimeoutSeconds = 60.0;

	struct FState
	{
		double PhaseStart = -1.0;
		bool bFailed = false;
		FMilOrgId BlueRoot;
		FMilOrgId NewTeam;
		TArray<FMilUnitId> TeamUnits;
		int32 OrgCountBefore = 0;
	};
	TSharedRef<FState> State = MakeShared<FState>();

	auto Wait = [this, State](const TCHAR* What, TFunction<bool()> Condition)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, What, Condition]()
		{
			if (State->bFailed)
			{
				return true;
			}
			const double Now = FPlatformTime::Seconds();
			if (State->PhaseStart < 0.0)
			{
				State->PhaseStart = Now;
			}
			if (Now - State->PhaseStart > TimeoutSeconds)
			{
				AddError(FString::Printf(TEXT("Zeitueberschreitung: %s"), What));
				State->bFailed = true;
				return true;
			}
			if (!Condition())
			{
				return false;
			}
			State->PhaseStart = -1.0;
			return true;
		}));
	};

	auto Submit = [State](const FGameplayTag& Type, const TArray<FMilUnitId>& Units, const FGameplayTag& Parameter)
	{
		FMilCommandRequest Request;
		Request.IssuerFaction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
		Request.CommandType = Type;
		Request.Units = Units;
		Request.ParameterTag = Parameter;
		return World()->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
	};

	MilTest::SetCombatEnabled(false); // reine Bewegungs-/Formationspruefung ohne Feuergefecht
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase1_Test"))))
	{
		return false;
	}

	// 1) Verbaende erzeugt und in Ausgangsformation aufgestellt
	Wait(TEXT("Ausgangsformation"), [State]()
	{
		UWorld* W = World();
		const UMilOrganizationSubsystem* Orgs = W ? W->GetSubsystem<UMilOrganizationSubsystem>() : nullptr;
		if (!Orgs || Orgs->GetModel().GetRootOrgs().IsEmpty())
		{
			return false;
		}
		for (const FMilOrgId Root : Orgs->GetModel().GetRootOrgs())
		{
			if (Orgs->GetModel().FindOrg(Root)->Faction == GetDefault<UMilSimSettings>()->DefaultPlayerFaction)
			{
				State->BlueRoot = Root;
			}
		}
		if (!State->BlueRoot.IsValid())
		{
			return false;
		}
		// Zuordnung bereits berechnet (mindestens ein Folger hat einen Anker)
		TArray<FMilUnitId> Units;
		Orgs->GetModel().CollectUnitsRecursive(State->BlueRoot, Units);
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const bool bAssigned = Units.ContainsByPredicate([&Store](FMilUnitId U) { return Store.FindFormationSlot(U)->Anchor.IsValid(); });
		return bAssigned && IsSettled(State->BlueRoot);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Submit]()
	{
		if (State->bFailed) { return true; }
		CheckSlots(*this, State->BlueRoot, TEXT("Ausgangsformation"));
		TestEqual(TEXT("Zug startet nebeneinander (Ebenenstandard, Formationskapitel)"),
			World()->GetSubsystem<UMilFormationSubsystem>()->GetEffectiveFormationTag(State->BlueRoot),
			FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.LineOfUnits")));

		// 2) Formationswechsel auf "Kolonne 3 x n" fuer den ganzen Zug (Kolonne 3 x n; Keil ist fuer den Zug nicht mehr erlaubt)
		TArray<FMilUnitId> Units;
		World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().CollectUnitsRecursive(State->BlueRoot, Units);
		const FMilCommandResult Result = Submit(MilSimTags::Command_SetFormation, Units, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.FileBlock")));
		TestTrue(TEXT("Formationsbefehl angenommen"), Result.IsAccepted());
		return true;
	}));

	Wait(TEXT("Kolonne 3 x n eingenommen"), [State]()
	{
		const FMilOrgNode* Root = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel().FindOrg(State->BlueRoot);
		return Root->Formation == FGameplayTag::RequestGameplayTag(TEXT("MilSim.Formation.FileBlock")) && IsSettled(State->BlueRoot);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, Submit]()
	{
		if (State->bFailed) { return true; }
		CheckSlots(*this, State->BlueRoot, TEXT("Kolonne 3 x n"));

		// 3) Truppbildung aus Einheiten zweier verschiedener Trupps derselben Gruppe
		const FMilOrganizationModel& Model = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilOrgNode* Squad = Model.FindOrg(Model.FindOrg(State->BlueRoot)->Children[0]);
		const FMilOrgNode* TeamA = Model.FindOrg(Squad->Children[0]);
		const FMilOrgNode* TeamB = Model.FindOrg(Squad->Children[1]);
		State->TeamUnits = { TeamA->Units[1], TeamA->Units[2], TeamB->Units[1] };
		State->OrgCountBefore = Model.NumOrgs();
		const FMilCommandResult Result = Submit(MilSimTags::Command_FormTeam, State->TeamUnits, FGameplayTag());
		TestTrue(TEXT("Truppbildung angenommen"), Result.IsAccepted());
		return true;
	}));

	Wait(TEXT("Neuer Trupp gebildet und eingenommen"), [State]()
	{
		const FMilOrganizationModel& Model = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		if (Model.NumOrgs() != State->OrgCountBefore + 1)
		{
			return false;
		}
		State->NewTeam = Model.GetOrgOfUnit(State->TeamUnits[0]);
		return IsSettled(State->BlueRoot);
	});

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		if (State->bFailed) { return true; }
		const FMilOrganizationModel& Model = World()->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilOrgNode* Team = Model.FindOrg(State->NewTeam);
		if (!TestNotNull(TEXT("Neuer Trupp vorhanden"), Team)) { return true; }
		TestEqual(TEXT("Neuer Trupp hat 3 Soldaten"), Team->Units.Num(), 3);
		TestEqual(TEXT("Erste Einheit fuehrt"), Team->Commander, State->TeamUnits[0]);
		TestEqual(TEXT("Unter der gemeinsamen Gruppe"), Team->Parent, Model.FindOrg(State->BlueRoot)->Children[0]);
		TestEqual(TEXT("Ebene Trupp"), Team->Echelon, GetDefault<UMilSimSettings>()->TeamEchelon);
		for (const FMilUnitId Unit : State->TeamUnits)
		{
			TestEqual(TEXT("Einheit gehoert zum neuen Trupp"), Model.GetOrgOfUnit(Unit), State->NewTeam);
		}
		CheckSlots(*this, State->BlueRoot, TEXT("Nach Truppbildung"));
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
