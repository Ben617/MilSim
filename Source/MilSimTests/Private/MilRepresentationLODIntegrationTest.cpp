#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBenchmarkSubsystem.h"
#include "MilRepresentationSubsystem.h"
#include "MilSimSettings.h"
#include "MilTestHelpers.h"
#include "MilUnitRepresentationActor.h"
#include "MilUnitSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

// Darstellungs-LOD im PIE (P3-M3): 1 000 Soldaten auf der Stress-Karte, Betrachter per Override.
// Prueft Stufenverteilung, Actor-Obergrenze, Wechsel Actor <-> Instanz <-> verborgen ohne Zustandsverlust
// (Position, Zustand "gefallen" wird beim erneuten Annaehern korrekt dargestellt) und Wiederverwendung aus dem Pool.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilRepresentationLODIntegrationTest, "MilSim.Game.Integration.RepresentationLOD",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilRepresentationLODIntegrationTest::RunTest(const FString& Parameters)
{
	struct FState
	{
		FMilUnitId Probe;
		int32 Frames = 0;
	};
	TSharedRef<FState> State = MakeShared<FState>();
	auto World = []() { return AutomationCommon::GetAnyGameWorld(); };
	auto Representation = [World]() { return World()->GetSubsystem<UMilRepresentationSubsystem>(); };
	// Einige Frames abwarten, damit die Darstellung aktualisiert ist
	auto WaitFrames = [this, State](int32 Count)
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([State, Count]()
		{
			return ++State->Frames >= Count ? (State->Frames = 0, true) : false;
		}));
	};

	MilTest::SetCombatEnabled(false);
	MilTest::SetAIEnabled(false);
	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(TEXT("/Game/MilSim/Maps/L_Phase3_Stress"))))
	{
		return false;
	}

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, Representation]()
	{
		UWorld* W = World();
		UMilBenchmarkSubsystem* Bench = W ? W->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
		if (!Bench || !Representation())
		{
			return false;
		}
		TestTrue(TEXT("Verbaende erzeugt"), Bench->SpawnForces(1000) >= 1000);
		const FMilUnitStore& Store = W->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		State->Probe = Store.GetIdentities()[0].Id;
		// Betrachter 20 m ueber der Probe-Einheit
		Representation()->SetViewerOverride({ Store.FindTransform(State->Probe)->Location + FVector(0.f, 0.f, 2000.f) });
		return true;
	}));
	WaitFrames(3);

	// 1) Verteilung: nah Actors (hoechstens Obergrenze), Rest Instanzen; Probe ist Actor an ihrer Simulationsposition
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, Representation]()
	{
		const UMilRepresentationSubsystem::FStats& Stats = Representation()->GetStats();
		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		TestEqual(TEXT("Jede Einheit hat genau eine Stufe"), Stats.Actors + Stats.Instances + Stats.Hidden, Store.Num());
		TestTrue(FString::Printf(TEXT("Actors > 0 und <= Obergrenze (%d)"), Stats.Actors),
			Stats.Actors > 0 && Stats.Actors <= GetDefault<UMilSimSettings>()->MaxRepresentationActors);
		TestTrue(FString::Printf(TEXT("Instanzen > 0 (%d)"), Stats.Instances), Stats.Instances > 0);
		TestEqual(TEXT("ISM-Instanzen = Einheiten der Stufe Instanz"), Representation()->GetInstanceCount(), Stats.Instances);
		const AMilUnitRepresentationActor* Actor = Representation()->FindRepresentation(State->Probe);
		if (TestNotNull(TEXT("Probe hat einen Actor"), Actor))
		{
			TestTrue(TEXT("Actor steht an der Simulationsposition"),
				FVector::Dist2D(Actor->GetActorLocation(), Store.FindTransform(State->Probe)->Location) < 1.f);
			TestEqual(TEXT("Actor gehoert zur Probe"), Actor->GetUnitId(), State->Probe);
		}

		// Probe faellt, waehrend der Betrachter weit weg ist
		Representation()->SetViewerOverride({ FVector(0.f, 0.f, 1000000.f) }); // 10 km ueber der Karte
		return true;
	}));
	WaitFrames(3);

	// 2) Sehr fern: alles verborgen, keine Actors/Instanzen
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, Representation]()
	{
		const UMilRepresentationSubsystem::FStats& Stats = Representation()->GetStats();
		TestEqual(TEXT("Fern: keine Actors"), Stats.Actors, 0);
		TestEqual(TEXT("Fern: keine Instanzen"), Representation()->GetInstanceCount(), 0);
		TestTrue(TEXT("Fern: Actors im Pool"), Stats.PooledActors > 0);
		TestTrue(TEXT("Fern: Probe verborgen"), Representation()->GetLevel(State->Probe) == EMilRepresentationLevel::Hidden);
		World()->GetSubsystem<UMilUnitSubsystem>()->ApplyDamage(State->Probe, 10000.f);

		const FMilUnitStore& Store = World()->GetSubsystem<UMilUnitSubsystem>()->GetStore();
		Representation()->SetViewerOverride({ Store.FindTransform(State->Probe)->Location + FVector(0.f, 0.f, 2000.f) });
		return true;
	}));
	WaitFrames(3);

	// 3) Wieder nah: Actor aus dem Pool, Zustand aus der Simulation (gefallen = liegend)
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, World, State, Representation]()
	{
		const AMilUnitRepresentationActor* Actor = Representation()->FindRepresentation(State->Probe);
		if (TestNotNull(TEXT("Probe wieder als Actor"), Actor))
		{
			TestEqual(TEXT("Wiederverwendeter Actor gehoert zur Probe"), Actor->GetUnitId(), State->Probe);
			TestFalse(TEXT("Actor sichtbar"), Actor->IsHidden());
		}
		TestFalse(TEXT("Probe ist gefallen"), World()->GetSubsystem<UMilUnitSubsystem>()->GetStore().CanAct(State->Probe));
		Representation()->ClearViewerOverride();
		return true;
	}));

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([]() { MilTest::SetCombatEnabled(true); MilTest::SetAIEnabled(true); return true; }));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
