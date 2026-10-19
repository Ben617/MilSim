#include "Misc/AutomationTest.h"
#include "MilSimulationSubsystem.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilTestHelpers.h"
#include "MilCommandSubsystem.h"
#include "MilFormationSubsystem.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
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

	// Neuordnung abwarten (Folger bewegen sich zum neuen Anker): feste Zahl Simulationsschritte statt Echtzeit (nach schweren Karten
	// vergingen in 0,5 s zu wenige Schritte, die Formation galt als eingenommen, bevor die Neuordnung begann)
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([World]()
	{
		World()->GetSubsystem<UMilSimulationSubsystem>()->RunStepsImmediately(10);
		return true;
	}));
	Wait(TEXT("Formation neu eingenommen"), Settled);

	// Diagnose im Fehlerfall: welche Einheiten kommen nicht zur Ruhe?
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, BlueUnits]()
	{
		if (!State->bFailed) { return true; }
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		FString Report;
		int32 Listed = 0;
		for (const FMilUnitId Unit : BlueUnits())
		{
			if (!Store.CanAct(Unit) || Store.FindOrderState(Unit)->State == MilSimTags::UnitState_Idle || Listed >= 6)
			{
				continue;
			}
			++Listed;
			const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
			float SlotError = -1.f;
			if (const FMilUnitTransform* Anchor = Store.FindTransform(Slot->Anchor))
			{
				SlotError = FVector::Dist2D(Anchor->Location + MilSim::Formation::RotateOffset(Slot->Offset, Anchor->Yaw), Store.FindTransform(Unit)->Location);
			}
			Report += FString::Printf(TEXT(" [%s Anker %s Fehler %.0f Pfad %d Umweg %d Cmd %s"), *Unit.ToString(), *Slot->Anchor.ToString(), SlotError,
				Store.FindPath(Unit)->Waypoints.Num() - Store.FindPath(Unit)->NextWaypoint, Store.FindPath(Unit)->bFormationRoute,
				*Store.FindOrderState(Unit)->CurrentCommand.ToString());
			// Navmesh-Befunde fuer stark abweichende Einheiten
			if (SlotError > 100.f)
			{
				const FMilUnitTransform* Anchor = Store.FindTransform(Slot->Anchor);
				const FVector From = Store.FindTransform(Unit)->Location;
				const FVector To = Anchor->Location + MilSim::Formation::RotateOffset(Slot->Offset, Anchor->Yaw);
				UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World());
				FVector Hit;
				const bool bRayBlocked = UNavigationSystemV1::NavigationRaycast(World(), From, To, Hit);
				const UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(World(), From, To);
				FNavLocation PFrom, PTo;
				const bool bFromOnNav = Nav && Nav->ProjectPointToNavigation(From, PFrom, FVector(300, 300, 300));
				const bool bToOnNav = Nav && Nav->ProjectPointToNavigation(To, PTo, FVector(300, 300, 300));
				Report += FString::Printf(TEXT(" von %s nach %s: Strahl blockiert %d (Treffer %s), Pfad gueltig %d, Start auf Navmesh %d, Ziel auf Navmesh %d"),
					*From.ToCompactString(), *To.ToCompactString(), bRayBlocked, *Hit.ToCompactString(), Path && Path->IsValid(), bFromOnNav, bToOnNav);
			}
			Report += TEXT(" | ") + World()->GetSubsystem<UMilFormationSubsystem>()->DescribeFollower(Unit) + TEXT("]");
		}
		AddError(FString::Printf(TEXT("Diagnose: aktive Befehle %d;%s"), World()->GetSubsystem<UMilCommandSubsystem>()->NumActiveCommands(), *Report));
		return true;
	}));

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
			const float Error = static_cast<float>(FVector::Dist2D(Expected, Store.FindTransform(Unit)->Location));
			if (Error > 40.f)
			{
				AddInfo(FString::Printf(TEXT("Diagnose %s@%s erwartet %s, Anker %s@%s Yaw %.0f, Versatz %s | %s"), *Unit.ToString(), *Store.FindTransform(Unit)->Location.ToCompactString(),
					*Expected.ToCompactString(), *Slot->Anchor.ToString(), *Anchor->Location.ToCompactString(), Anchor->Yaw, *Slot->Offset.ToString(),
					*World()->GetSubsystem<UMilFormationSubsystem>()->DescribeFollower(Unit)));
			}
			WorstError = FMath::Max(WorstError, Error);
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
