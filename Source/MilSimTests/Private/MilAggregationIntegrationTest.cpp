#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilAggregationSubsystem.h"
#include "MilBenchmarkSubsystem.h"
#include "MilCommandSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

#if WITH_DEV_AUTOMATION_TESTS

// Aggregierte Verbaende im PIE (P3-M5): je Seite ein Zug, 1,3 km auseinander -> beide aggregiert. Blau marschiert
// 450 m vor: zunaechst aggregiert (starr mitgefuehrt), unter 1 km Gegnerabstand Disaggregation beider Seiten.
// Prueft: verlustfrei (Gesundheit, Munition, Haltung unveraendert), alle Soldaten auf dem Navmesh, Befehl abgeschlossen.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilAggregationIntegrationTest, "MilSim.Game.Integration.Aggregation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilAggregationIntegrationTest::RunTest(const FString& Parameters)
{
	struct FUnitSnapshot
	{
		float Health = 0.f;
		int32 Rounds = 0;
		FGameplayTag Posture;
	};
	struct FState
	{
		TMap<FMilUnitId, FUnitSnapshot> Before;
		TArray<FMilUnitId> BlueUnits;
		FMilOrgId BlueOrg;
		FMilOrgId RedOrg;
		FVector BlueStart = FVector::ZeroVector;
		int32 Steps = 0;
		int32 StepAggregatedUntil = -1;
		float DistanceWhenDisaggregated = 0.f;
		bool bDone = false;
	};
	TSharedRef<FState> State = MakeShared<FState>();
	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };

	MilTest::SetCombatEnabled(true);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}

	// 1) Erzeugen, aggregieren, Ausgangszustand merken, Blau marschiert 450 m vor
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State]()
	{
		UWorld* W = World();
		UMilBenchmarkSubsystem* Bench = W ? W->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		UMilSimulationSubsystem* Simulation = W ? W->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
		if (!Bench || !Simulation)
		{
			return false;
		}
		Simulation->ResetStepPhase();
		TestTrue(TEXT("Je Seite ein Zug"), Bench->SpawnForces(56, UMilBenchmarkSubsystem::FarFrontDistance) >= 56);
		Simulation->RunStepsImmediately(5);

		const UMilAggregationSubsystem* Aggregation = W->GetSubsystem<UMilAggregationSubsystem>();
		const FMilOrganizationModel& Model = W->GetSubsystem<UMilOrganizationSubsystem>()->GetModel();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		const TArray<FGameplayTag>& Factions = GetDefault<UMilSimSettings>()->BenchmarkFactions;
		for (const FMilOrgId Root : Model.GetRootOrgs())
		{
			const FMilOrgNode* Node = Model.FindOrg(Root);
			(Node->Faction == Factions[0] ? State->BlueOrg : State->RedOrg) = Root;
		}
		TestTrue(TEXT("Blau aggregiert"), Aggregation->IsAggregated(State->BlueOrg));
		TestTrue(TEXT("Rot aggregiert"), Aggregation->IsAggregated(State->RedOrg));
		TestEqual(TEXT("Alle ausser den Ankern starr mitgefuehrt"), Aggregation->NumFrozenUnits(), Store.Num() - 2);
		if (const FMilAggregateRecord* Record = Aggregation->FindRecord(State->BlueOrg))
		{
			TestEqual(TEXT("Datensatz: Staerke"), Record->Strength, 28);
			TestTrue(TEXT("Datensatz: Kampfwert > 0"), Record->CombatValue > 0.f);
		}

		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			FUnitSnapshot& Snapshot = State->Before.Add(Identity.Id);
			Snapshot.Health = Store.FindHealth(Identity.Id)->Health;
			Snapshot.Rounds = MilSim::Weapons::TotalRounds(*Store.FindWeaponState(Identity.Id));
			Snapshot.Posture = Store.FindPosture(Identity.Id)->Current;
		}
		Model.CollectUnitsRecursive(State->BlueOrg, State->BlueUnits);
		State->BlueStart = Store.FindTransform(State->BlueUnits[0])->Location;

		FMilCommandRequest Request;
		Request.IssuerFaction = Factions[0];
		Request.CommandType = MilSimTags::Command_MoveFast;
		Request.Units = State->BlueUnits;
		FVector Centroid;
		Store.ComputeCentroid(State->BlueUnits, Centroid);
		Request.TargetLocation = Centroid + FVector(45000.f, 0.f, 0.f);
		TestTrue(TEXT("Marschbefehl angenommen"), W->GetSubsystem<UMilCommandSubsystem>()->SubmitRequest(Request).IsAccepted());
		return true;
	}));

	// 2) Laufen lassen (je Frame 200 Schritte): Zeitpunkt der Disaggregation, Befehlsabschluss
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State]()
	{
		UWorld* W = World();
		UMilSimulationSubsystem* Simulation = W->GetSubsystem<UMilSimulationSubsystem>();
		const UMilAggregationSubsystem* Aggregation = W->GetSubsystem<UMilAggregationSubsystem>();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		for (int32 i = 0; i < 200; ++i)
		{
			Simulation->RunStepsImmediately(1);
			++State->Steps;
			if (State->StepAggregatedUntil < 0 && !Aggregation->IsAggregated(State->BlueOrg))
			{
				State->StepAggregatedUntil = State->Steps;
				State->DistanceWhenDisaggregated = FVector::Dist2D(State->BlueStart, Store.FindTransform(State->BlueUnits[0])->Location);
			}
		}
		bool bAllDone = true;
		for (const FMilUnitId Unit : State->BlueUnits)
		{
			bAllDone &= !Store.FindOrderState(Unit)->CurrentCommand.IsValid();
		}
		if (bAllDone || State->Steps >= 6000)
		{
			State->bDone = bAllDone;
			return true;
		}
		return false;
	}));

	// 3) Pruefen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State]()
	{
		UWorld* W = World();
		const UMilAggregationSubsystem* Aggregation = W->GetSubsystem<UMilAggregationSubsystem>();
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		TestTrue(FString::Printf(TEXT("Befehl abgeschlossen (%d Schritte)"), State->Steps), State->bDone);
		TestTrue(FString::Printf(TEXT("Blau war waehrend des Marsches aggregiert (Disaggregation nach %.0f m)"), State->DistanceWhenDisaggregated / 100.f),
			State->DistanceWhenDisaggregated > 20000.f);
		TestFalse(TEXT("Blau am Ende disaggregiert"), Aggregation->IsAggregated(State->BlueOrg));
		TestFalse(TEXT("Rot am Ende disaggregiert (Gegner unter 1 km)"), Aggregation->IsAggregated(State->RedOrg));
		TestEqual(TEXT("Keine starr mitgefuehrten Soldaten mehr"), Aggregation->NumFrozenUnits(), 0);

		int32 Changed = 0;
		for (const TPair<FMilUnitId, FUnitSnapshot>& Pair : State->Before)
		{
			const bool bSame = Store.FindHealth(Pair.Key)->Health == Pair.Value.Health
				&& MilSim::Weapons::TotalRounds(*Store.FindWeaponState(Pair.Key)) == Pair.Value.Rounds
				&& Store.FindPosture(Pair.Key)->Current == Pair.Value.Posture;
			Changed += bSame ? 0 : 1;
		}
		TestEqual(TEXT("Verlustfrei: Gesundheit, Munition, Haltung unveraendert"), Changed, 0);

		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(W);
		int32 OffNavmesh = 0;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			FNavLocation Projected;
			const FVector Location = Store.FindTransform(Identity.Id)->Location;
			if (!Navigation->ProjectPointToNavigation(Location, Projected, FVector(30.f, 30.f, 300.f)))
			{
				++OffNavmesh;
				AddInfo(FString::Printf(TEXT("Nicht auf dem Navmesh: %s bei %s"), *Identity.Id.ToString(), *Location.ToString()));
			}
		}
		TestEqual(TEXT("Alle Soldaten auf dem Navmesh"), OffNavmesh, 0);
		TestTrue(TEXT("Blau ist marschiert (> 400 m)"), FVector::Dist2D(State->BlueStart, Store.FindTransform(State->BlueUnits[0])->Location) > 40000.f);
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
