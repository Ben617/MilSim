#pragma once

#include "CoreMinimal.h"
#include "Stats/Stats.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "MilSimProfiler.h"

class UWorld;

// Stat-Gruppe "stat MilSim" (Konsole) und Unreal-Insights-Bereiche fuer die Simulationsabschnitte.
DECLARE_STATS_GROUP(TEXT("MilSim"), STATGROUP_MilSim, STATCAT_Advanced);

DECLARE_CYCLE_STAT_EXTERN(TEXT("Step"), STAT_MilSim_Step, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Commands"), STAT_MilSim_Commands, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("FormationAssign"), STAT_MilSim_FormationAssign, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("SimLOD"), STAT_MilSim_SimLOD, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Aggregation"), STAT_MilSim_Aggregation, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Movement"), STAT_MilSim_Movement, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Follow"), STAT_MilSim_Follow, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Separation"), STAT_MilSim_Separation, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Combat"), STAT_MilSim_Combat, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("CombatTargets"), STAT_MilSim_CombatTargets, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("CombatFire"), STAT_MilSim_CombatFire, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("CombatProjectiles"), STAT_MilSim_CombatProjectiles, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("AI"), STAT_MilSim_AI, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Grid"), STAT_MilSim_Grid, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Perception"), STAT_MilSim_Perception, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Morale"), STAT_MilSim_Morale, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Cover"), STAT_MilSim_Cover, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Logistics"), STAT_MilSim_Logistics, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Engineering"), STAT_MilSim_Engineering, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("CombatStations"), STAT_MilSim_CombatStations, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("CombatSecondary"), STAT_MilSim_CombatSecondary, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("FollowTrails"), STAT_MilSim_FollowTrails, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("FollowRouting"), STAT_MilSim_FollowRouting, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("FollowValidate"), STAT_MilSim_FollowValidate, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Representation"), STAT_MilSim_Representation, STATGROUP_MilSim, MILSIMGAME_API);
DECLARE_CYCLE_STAT_EXTERN(TEXT("Hud"), STAT_MilSim_Hud, STATGROUP_MilSim, MILSIMGAME_API);

namespace MilSim::Profiling
{
	// Messstatistik der Welt (gehalten vom Simulations-Subsystem); nullptr ohne Simulation (z. B. Editor-Welt)
	MILSIMGAME_API FMilSimProfiler* Get(const UWorld* World);
}

// Misst einen Abschnitt gleichzeitig fuer die eigene Statistik, "stat MilSim" und Unreal Insights.
// Name = Eintrag aus EMilSimSegment (ohne Praefix), Profiler darf nullptr sein.
#define MILSIM_PROFILE_SCOPE(Profiler, Name) \
	TRACE_CPUPROFILER_EVENT_SCOPE(MilSim_##Name); \
	SCOPE_CYCLE_COUNTER(STAT_MilSim_##Name); \
	FMilSimProfiler::FScope PREPROCESSOR_JOIN(MilSimProfileScope_, __LINE__)(Profiler, EMilSimSegment::Name)

// Zaehler erhoehen (Profiler darf nullptr sein)
#define MILSIM_PROFILE_COUNT(Profiler, Name, Amount) \
	do { if (FMilSimProfiler* MilSimProfilerPtr_ = (Profiler)) { MilSimProfilerPtr_->AddCount(EMilSimCounter::Name, (Amount)); } } while (0)
