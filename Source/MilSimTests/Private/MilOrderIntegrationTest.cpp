#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Auftragsmodell im PIE (P4-M1), Schritte werden direkt ausgefuehrt (reproduzierbar, schnell):
// (1) liegender Zug erhaelt Marschbefehl -> steht automatisch auf, Auftrag aktiv -> erfuellt, letzter Auftrag des Zuges;
// (2) Auftrag mit Zeitgrenze 1 s -> abgebrochen (Timeout), Einheiten angehalten;
// (3) zweiter Befehl loest den ersten ab -> erster abgebrochen (Superseded);
// (4) Haltung beibehalten (Policy Keep) -> bleibt liegen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilOrderIntegrationTest, "MilSim.Game.Integration.Orders",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilOrderIntegrationTest::RunTest(const FString& Parameters)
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
		const UMilOrderSubsystem* Orders = World->GetSubsystem<UMilOrderSubsystem>();
		const FMilOrganizationModel& Model = World->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		FMilUnitStore& Store = UnitSys->GetStoreMutable();
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"));

		// Blauer Zug
		FMilOrgId Platoon;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			if (Model.FindOrg(Root)->Faction == Blue)
			{
				Platoon = Root;
			}
		}
		TArray<FMilUnitId> Units;
		Model.CollectUnitsRecursive(Platoon, Units);
		if (!TestTrue(TEXT("Blauer Zug vorhanden"), Platoon.IsValid() && Units.Num() > 0))
		{
			return true;
		}
		FVector Center;
		Store.ComputeCentroid(Units, Center);

		auto Move = [&](const FVector& Offset, const FMilOrderOptions& Options)
		{
			FMilCommandRequest Request;
			Request.IssuerFaction = Blue;
			Request.CommandType = MilSimTags::Command_Move;
			Request.Units = Units;
			Request.TargetLocation = Center + Offset;
			Request.Options = Options;
			return Commands->SubmitRequest(Request).CommandId;
		};
		auto FindInHistory = [Orders](FMilCommandId Id) -> const FMilOrder*
		{
			return Orders->GetHistory().FindByPredicate([Id](const FMilOrder& O) { return O.Id == Id; });
		};

		// (1) Liegend -> Marsch: automatisch aufstehen, Auftrag laeuft und wird erfuellt
		for (const FMilUnitId Unit : Units)
		{
			FMilUnitPosture* Posture = Store.FindPostureMutable(Unit);
			Posture->Current = Posture->Target = MilSimTags::Posture_Prone;
			Posture->TransitionRemaining = 0.f;
		}
		const FMilCommandId First = Move(FVector(1500.f, 0.f, 0.f), FMilOrderOptions());
		Simulation->RunStepsImmediately(1);
		const FMilOrder* Active = Orders->FindOrder(First);
		if (TestNotNull(TEXT("Auftrag aktiv"), Active))
		{
			TestTrue(TEXT("Status aktiv"), Active->Status == EMilOrderStatus::Active);
			TestEqual(TEXT("Alle Einheiten im Auftrag"), Active->Units.Num(), Units.Num());
			TestTrue(TEXT("Zug traegt den Auftrag"), Active->Orgs.Contains(Platoon) && Model.FindOrg(Platoon)->CurrentCommand == First);
		}
		int32 Standing = 0;
		for (const FMilUnitId Unit : Units)
		{
			Standing += Store.FindPosture(Unit)->Target == MilSimTags::Posture_Standing ? 1 : 0;
		}
		TestEqual(TEXT("Haltungs-Policy Auto: alle stehen zum Marsch auf"), Standing, Units.Num());
		for (int32 i = 0; i < 1200 && Orders->FindOrder(First); ++i)
		{
			Simulation->RunStepsImmediately(1);
		}
		const FMilOrder* Done = Orders->FindLastOrderOfOrg(Platoon);
		if (TestNotNull(TEXT("Letzter Auftrag des Zuges"), Done))
		{
			TestEqual(TEXT("Letzter Auftrag ist der erste"), Done->Id, First);
			TestTrue(FString::Printf(TEXT("Erfuellt (%s, %s)"), LexToString(Done->Status), *Done->Result.ToString()),
				Done->Status == EMilOrderStatus::Succeeded && Done->Result == MilSimTags::OrderResult_Completed);
			TestEqual(TEXT("Alle angekommen"), Done->Arrived, Units.Num());
			TestTrue(TEXT("Dauer erfasst"), Done->ElapsedSeconds > 1.f);
		}
		TestFalse(TEXT("Verband ohne laufenden Auftrag"), Model.FindOrg(Platoon)->CurrentCommand.IsValid());

		// (2) Zeitgrenze 1 s -> abgebrochen, angehalten
		Store.ComputeCentroid(Units, Center);
		FMilOrderOptions Timed;
		Timed.Abort.TimeLimitSeconds = 1.f;
		const FMilCommandId Second = Move(FVector(-4000.f, 0.f, 0.f), Timed);
		Simulation->RunStepsImmediately(25); // 1,25 s
		const FMilOrder* TimedOut = FindInHistory(Second);
		if (TestNotNull(TEXT("Zeitbegrenzter Auftrag beendet"), TimedOut))
		{
			TestTrue(FString::Printf(TEXT("Abgebrochen wegen Zeit (%s)"), *TimedOut->Result.ToString()),
				TimedOut->Status == EMilOrderStatus::Aborted && TimedOut->Result == MilSimTags::OrderResult_Timeout);
		}
		int32 StillMoving = 0;
		for (const FMilUnitId Unit : Units)
		{
			// (Folger duerfen ihren Formationsplatz noch einnehmen - aber ohne Auftrag und ohne Befehlspfad)
			const FMilUnitPath* Path = Store.FindPath(Unit);
			StillMoving += Store.FindOrderState(Unit)->CurrentCommand.IsValid() || (Path->HasRemainingWaypoints() && !Path->bFormationRoute) ? 1 : 0;
		}
		TestEqual(TEXT("Nach Abbruch alle angehalten (kein Auftrag, kein Befehlspfad)"), StillMoving, 0);

		// (3) Abloesung
		const FMilCommandId Third = Move(FVector(2000.f, 0.f, 0.f), FMilOrderOptions());
		Simulation->RunStepsImmediately(2);
		const FMilCommandId Fourth = Move(FVector(0.f, 2000.f, 0.f), FMilOrderOptions());
		Simulation->RunStepsImmediately(2);
		const FMilOrder* Replaced = FindInHistory(Third);
		if (TestNotNull(TEXT("Abgeloester Auftrag beendet"), Replaced))
		{
			TestTrue(TEXT("Abgebrochen (Superseded)"), Replaced->Status == EMilOrderStatus::Aborted && Replaced->Result == MilSimTags::OrderResult_Superseded);
		}
		TestNotNull(TEXT("Neuer Auftrag aktiv"), Orders->FindOrder(Fourth));

		// (4) Haltung beibehalten
		for (const FMilUnitId Unit : Units)
		{
			FMilUnitPosture* Posture = Store.FindPostureMutable(Unit);
			Posture->Current = Posture->Target = MilSimTags::Posture_Prone;
			Posture->TransitionRemaining = 0.f;
		}
		FMilOrderOptions Keep;
		Keep.PosturePolicy = EMilPosturePolicy::Keep;
		Move(FVector(-1000.f, 0.f, 0.f), Keep);
		Simulation->RunStepsImmediately(1);
		int32 Prone = 0;
		for (const FMilUnitId Unit : Units)
		{
			Prone += Store.FindPosture(Unit)->Target == MilSimTags::Posture_Prone ? 1 : 0;
		}
		TestEqual(TEXT("Policy Keep: bleiben liegen"), Prone, Units.Num());
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
