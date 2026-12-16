#pragma once

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "NavigationSystem.h"
#include "MilSimulationSubsystem.h"

namespace MilTest
{
	// Auf das Navmesh warten, ohne dass die Simulation mitlaeuft (Korrektur Engstelle 2026-12-09, docs/STATUS.md).
	// Frueher warteten die Tests eine feste Echtzeit, waehrend die Simulation in den Frames mitlief - wie viele
	// Schritte das waren, hing von der Bildrate ab, im vollen Testlauf eine andere als im Teillauf. Der Ausgangszustand
	// danach schwankte (CrossingFormation.Defile fiel nur im Gesamtlauf). Hier steht die Simulation still
	// (Spieltempo 0), die Engine baut das Navmesh in ihren eigenen Ticks, und weiter geht es erst, wenn es
	// StableSeconds lang ohne Aufbau und ohne offene Bereiche war (nach Navmesh um Rufer kommen die Kacheln
	// verzoegert). Die Rufer muessen vorher stehen (RunStepsImmediately nach dem Aufstellen).
	inline void AddNavigationWait(FAutomationTestBase& Test, double MaxSeconds = 60.0, double StableSeconds = 1.0, double MinSeconds = 2.0)
	{
		struct FState
		{
			double Started = 0.0;
			double IdleSince = 0.0;
			float TimeScale = 1.f;
		};
		const TSharedRef<FState> State = MakeShared<FState>();
		ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([&Test, State, MaxSeconds, StableSeconds, MinSeconds]()
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
			const double Now = FPlatformTime::Seconds();
			if (State->Started <= 0.0)
			{
				State->Started = Now;
				if (Simulation)
				{
					State->TimeScale = Simulation->GetTimeScale();
					Simulation->SetTimeScale(0.f);
				}
			}
			UNavigationSystemV1* Navigation = World ? FNavigationSystem::GetCurrent<UNavigationSystemV1>(World) : nullptr;
			const bool bIdle = Navigation && !Navigation->IsNavigationBuildInProgress() && !Navigation->HasDirtyAreasQueued();
			State->IdleSince = bIdle ? (State->IdleSince > 0.0 ? State->IdleSince : Now) : 0.0;
			const double Waited = Now - State->Started;
			const bool bStable = bIdle && Now - State->IdleSince >= StableSeconds;
			if (Waited < MinSeconds || (!bStable && Waited < MaxSeconds))
			{
				return false;
			}
			Test.AddInfo(FString::Printf(TEXT("Navmesh nach %.1f s %s; Simulation stand still"), Waited,
				bStable ? TEXT("fertig") : TEXT("NICHT fertig (Hoechstzeit)")));
			if (Simulation)
			{
				Simulation->SetTimeScale(State->TimeScale > 0.f ? State->TimeScale : 1.f);
			}
			return true;
		}));
	}
}
