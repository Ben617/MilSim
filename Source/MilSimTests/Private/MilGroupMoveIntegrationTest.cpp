#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "EngineUtils.h"
#include "AI/Navigation/NavigationDataInterface.h"
#include "NavigationData.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilTestHelpers.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Ende-zu-Ende: Testkarte im PIE, Navmesh zur Laufzeit, Gruppenbefehl ueber das Befehlssubsystem,
// gebuendelte Bewegung bis zur Ankunft. Benoetigt die Testkarte aus create_phase1_content.py.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilGroupMoveIntegrationTest, "MilSim.Game.Integration.GroupMove",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilGroupMoveIntegrationTest::RunTest(const FString& Parameters)
{
	static const TCHAR* MapPath = TEXT("/Game/MilSim/Maps/L_Phase1_Test");
	static const FVector Target(500.f, 3000.f, 0.f);
	static constexpr double TimeoutSeconds = 90.0;

	struct FState
	{
		double PhaseStart = -1.0;
		bool bFailed = false;
		FMilOrgId BlueRoot;
		FMilCommandId CommandId;
	};
	TSharedRef<FState> State = MakeShared<FState>();

	auto TimedOut = [State](const TCHAR* What, FAutomationTestBase* Test) -> bool
	{
		const double Now = FPlatformTime::Seconds();
		if (State->PhaseStart < 0.0)
		{
			State->PhaseStart = Now;
		}
		if (Now - State->PhaseStart > TimeoutSeconds)
		{
			Test->AddError(FString::Printf(TEXT("Zeitueberschreitung: %s"), What));
			State->bFailed = true;
			return true;
		}
		return false;
	};

	MilTest::SetCombatEnabled(false); // reine Bewegungs-/Formationspruefung ohne Feuergefecht
	if (!TestTrue(TEXT("Testkarte geoeffnet"), AutomationOpenMap(MapPath)))
	{
		return false;
	}

	// 1) Warten auf Einheiten und nutzbares Navmesh
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, TimedOut]()
	{
		if (TimedOut(TEXT("Einheiten/Navmesh bereit"), this))
		{
			// Diagnose fuer den Fehlerfall
			UWorld* DiagWorld = AutomationCommon::GetAnyGameWorld();
			UNavigationSystemV1* DiagNav = DiagWorld ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(DiagWorld) : nullptr;
			int32 NavDataActors = 0;
			if (DiagWorld)
			{
				for (TActorIterator<ANavigationData> It(DiagWorld); It; ++It) { ++NavDataActors; }
			}
			AddError(FString::Printf(TEXT("Diagnose: Welt=%s NavSys=%d DefaultNavData=%d BuildInProgress=%d NavDataActors=%d"),
				DiagWorld ? *DiagWorld->GetName() : TEXT("-"), DiagNav != nullptr, DiagNav && DiagNav->GetDefaultNavDataInstance() != nullptr,
				DiagNav && DiagNav->IsNavigationBuildInProgress(), NavDataActors));
			return true;
		}
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		const UMilUnitSubsystem* Units = World ? World->GetSubsystem<UMilUnitSubsystem>() : nullptr;
		UNavigationSystemV1* Nav = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
		if (!Units || Units->GetStore().Num() == 0 || !Nav || Nav->IsNavigationBuildInProgress())
		{
			return false;
		}
		const UNavigationPath* Probe = UNavigationSystemV1::FindPathToLocationSynchronously(World, FVector(-1500, 0, 0), Target);
		if (!Probe || !Probe->IsValid() || Probe->IsPartial())
		{
			return false;
		}
		State->PhaseStart = -1.0;
		return true;
	}));

	// 2) Befehl absetzen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State]()
	{
		if (State->bFailed)
		{
			return true;
		}
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		UMilUnitSubsystem* Units = World->GetSubsystem<UMilUnitSubsystem>();

		FMilCommandRequest Request;
		Request.IssuerFaction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
		Request.CommandType = MilSimTags::Command_MoveFast;
		Request.TargetLocation = Target;
		for (const FMilUnitIdentity& Identity : Units->GetStore().GetIdentities())
		{
			Request.Units.Add(Identity.Id); // fremde Einheiten werden von der Validierung herausgefiltert
		}

		const FMilCommandResult Result = World->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request);
		TestTrue(TEXT("Befehl angenommen"), Result.IsAccepted());
		TestEqual(TEXT("Nur eigene Einheiten (blauer Zug: 28)"), Result.NumUnits, 28);
		State->bFailed |= !Result.IsAccepted();

		// Der ganze Zug ist befehligt -> Organisation traegt den Auftrag
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction == Request.IssuerFaction)
			{
				State->BlueRoot = Root;
			}
		}
		TestTrue(TEXT("Blauer Zug gefunden"), State->BlueRoot.IsValid());
		TestTrue(TEXT("Befehl noch nicht ausgefuehrt (Warteschlange)"), !State->BlueRoot.IsValid() || !Model.FindOrg(State->BlueRoot)->CurrentCommand.IsValid());
		State->CommandId = Result.CommandId;
		State->bFailed |= !State->BlueRoot.IsValid();
		return true;
	}));

	// 2b) Befehl wird im naechsten Simulationsschritt wirksam: Zug traegt den Auftrag
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, TimedOut]()
	{
		if (State->bFailed)
		{
			return true;
		}
		if (TimedOut(TEXT("Ausfuehrung des Befehls"), this))
		{
			return true;
		}
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		if (Model.FindOrg(State->BlueRoot)->CurrentCommand != State->CommandId)
		{
			return false;
		}
		State->PhaseStart = -1.0;
		return true;
	}));

	// 3) Warten auf Ankunft und Ergebnis pruefen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, State, TimedOut]()
	{
		if (State->bFailed)
		{
			return true;
		}
		if (TimedOut(TEXT("Ankunft der Gruppe"), this))
		{
			return true;
		}
		UWorld* World = AutomationCommon::GetAnyGameWorld();
		if (World->GetSubsystem<UMilCommandSubsystem>()->NumActiveCommands() > 0)
		{
			return false;
		}

		const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const FGameplayTag Faction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
		const float Spacing = GetDefault<UMilSimSettings>()->FormationSpacing;
		TArray<FVector> Positions;
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			if (Store.GetIdentities()[i].Faction != Faction)
			{
				continue;
			}
			const FVector Location = Store.GetTransforms()[i].Location;
			Positions.Add(Location);
			TestEqual(TEXT("Einheit im Zustand Idle"), Store.GetOrderStates()[i].State, MilSimTags::UnitState_Idle.GetTag());
			TestTrue(TEXT("Einheit auf ihrem Formationsplatz"), FVector::Dist2D(Location, Store.GetOrderStates()[i].TargetLocation) < 50.f);
		}

		FVector Centroid = FVector::ZeroVector;
		float MinDistance = TNumericLimits<float>::Max();
		for (int32 a = 0; a < Positions.Num(); ++a)
		{
			Centroid += Positions[a];
			for (int32 b = a + 1; b < Positions.Num(); ++b)
			{
				MinDistance = FMath::Min(MinDistance, static_cast<float>(FVector::Dist2D(Positions[a], Positions[b])));
			}
		}
		Centroid /= FMath::Max(1, Positions.Num());
		TestEqual(TEXT("28 eigene Einheiten"), Positions.Num(), 28);
		if (FVector::Dist2D(Centroid, Target) >= Spacing)
		{
			for (int32 i = 0; i < Store.Num(); ++i)
			{
				if (Store.GetIdentities()[i].Faction != Faction) { continue; }
				const FMilUnitFormationSlot& Slot = Store.GetFormationSlots()[i];
				const int32 A = Store.IndexOf(Slot.Anchor);
				AddInfo(FString::Printf(TEXT("Diagnose %s@%s Yaw %.0f Anker %s Yaw %.0f Versatz %s"), *Store.GetIdentities()[i].Id.ToString(), *Store.GetTransforms()[i].Location.ToCompactString(),
					Store.GetTransforms()[i].Yaw, *Slot.Anchor.ToString(), A != INDEX_NONE ? Store.GetTransforms()[A].Yaw : -1.f, *Slot.Offset.ToString()));
			}
			AddInfo(FString::Printf(TEXT("Ziel %s, Mitte %s"), *Target.ToCompactString(), *Centroid.ToCompactString()));
		}
		TestTrue(FString::Printf(TEXT("Gruppenmitte am Ziel (Abweichung %.0f cm)"), FVector::Dist2D(Centroid, Target)), FVector::Dist2D(Centroid, Target) < Spacing);
		TestTrue(FString::Printf(TEXT("Mindestabstand eingehalten (%.0f cm)"), MinDistance), MinDistance > Spacing * 0.9f);

		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		if (const FMilOrgNode* Root = Model.FindOrg(State->BlueRoot))
		{
			TestFalse(TEXT("Auftrag nach Ankunft entfernt"), Root->CurrentCommand.IsValid());
		}
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
