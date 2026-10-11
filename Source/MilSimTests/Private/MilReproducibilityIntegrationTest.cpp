#include "Misc/AutomationTest.h"
#include "Engine/World.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "MilBenchmarkSubsystem.h"
#include "MilCombatData.h"
#include "MilSimulationSubsystem.h"
#include "MilTestHelpers.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace MilReproducibility
{
	// Pruefsumme ueber den Simulationszustand (Position, Blickrichtung, Gesundheit, Munition, Haltung) in Speicherreihenfolge
	uint32 ComputeChecksum(const FMilUnitStore& Store)
	{
		uint32 Crc = 0;
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			const FMilUnitTransform& Transform = Store.GetTransforms()[i];
			const FMilUnitHealth& Health = Store.GetHealth()[i];
			const int32 Rounds = MilSim::Weapons::TotalRounds(Store.GetWeaponStates()[i]);
			const uint32 PostureHash = GetTypeHash(Store.GetPostures()[i].Current);
			const uint32 IdHash = GetTypeHash(Store.GetIdentities()[i].Id);
			Crc = FCrc::MemCrc32(&IdHash, sizeof(IdHash), Crc);
			Crc = FCrc::MemCrc32(&Transform.Location, sizeof(FVector), Crc);
			Crc = FCrc::MemCrc32(&Transform.Yaw, sizeof(float), Crc);
			Crc = FCrc::MemCrc32(&Health.Health, sizeof(Health.Health), Crc);
			Crc = FCrc::MemCrc32(&Rounds, sizeof(Rounds), Crc);
			Crc = FCrc::MemCrc32(&PostureHash, sizeof(PostureHash), Crc);
		}
		return Crc;
	}
}

// Reproduzierbarkeit (P3-M4/M6): derselbe Gefechtsablauf (500 Soldaten, Kampf, KI, Simulations-LOD, 300 Schritte)
// zweimal in frisch geladener Karte ergibt bitgleichen Endzustand.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMilReproducibilityIntegrationTest, "MilSim.Game.Integration.Reproducibility",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMilReproducibilityIntegrationTest::RunTest(const FString& Parameters)
{
	static const TCHAR* MapPath = TEXT("/Game/MilSim/Maps/L_Phase3_Stress");
	TSharedRef<TArray<uint32>> Checksums = MakeShared<TArray<uint32>>();
	TSharedRef<TArray<int32>> Shots = MakeShared<TArray<int32>>();

	auto RunOnce = [this, Checksums, Shots]()
	{
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Checksums, Shots]()
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UMilBenchmarkSubsystem* Bench = World ? World->GetSubsystem<UMilBenchmarkSubsystem>() : nullptr;
			UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
			if (!Bench || !Simulation)
			{
				return false;
			}
			MilTest::SetCombatEnabled(true);
			MilTest::SetAIEnabled(true);
			// Ablauf wie MilSim.Bench.Run Fight, mit Zwischen-Pruefsummen (Diagnose, ab wann Laeufe auseinanderlaufen)
			const FMilUnitStore& Store = World->GetSubsystem<UMilUnitSubsystem>()->GetStore();
			Simulation->ResetStepPhase();
			TestTrue(TEXT("Verbaende erzeugt"), Bench->SpawnForces(500) >= 500);
			FString Trace = FString::Printf(TEXT("Spawn %08x"), MilReproducibility::ComputeChecksum(Store));
			Simulation->RunStepsImmediately(10);
			Trace += FString::Printf(TEXT(" | Warmup %08x"), MilReproducibility::ComputeChecksum(Store));
			Bench->IssueScenarioOrders(EMilBenchmarkScenario::Fight);
			for (int32 Block = 0; Block < 6; ++Block)
			{
				Simulation->RunStepsImmediately(50);
				Trace += FString::Printf(TEXT(" | %d %08x"), (Block + 1) * 50, MilReproducibility::ComputeChecksum(Store));
			}
			AddInfo(Trace);
			Checksums->Add(MilReproducibility::ComputeChecksum(Store));
			int32 Fired = 0;
			for (const FMilUnitWeaponState& Weapon : Store.GetWeaponStates())
			{
				Fired += Weapon.Magazines.Num() * 30 - MilSim::Weapons::TotalRounds(Weapon);
			}
			Shots->Add(Fired);
			return true;
		}));
		ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	};

	if (!TestTrue(TEXT("Stress-Karte geoeffnet"), AutomationOpenMap(MapPath)))
	{
		return false;
	}
	RunOnce();
	// Zweiter Lauf in neu gestarteter Spielwelt
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		TestTrue(TEXT("Stress-Karte erneut geoeffnet"), AutomationOpenMap(MapPath, true));
		return true;
	}));
	RunOnce();

	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, Checksums, Shots]()
	{
		if (TestEqual(TEXT("Zwei Laeufe"), Checksums->Num(), 2))
		{
			TestTrue(FString::Printf(TEXT("Gefecht hat stattgefunden (%d Schuesse)"), (*Shots)[0]), (*Shots)[0] > 0);
			TestEqual(TEXT("Gleiche Schusszahl"), (*Shots)[1], (*Shots)[0]);
			TestEqual(FString::Printf(TEXT("Bitgleicher Endzustand (%08x / %08x)"), (*Checksums)[0], (*Checksums)[1]), (*Checksums)[1], (*Checksums)[0]);
		}
		return true;
	}));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
