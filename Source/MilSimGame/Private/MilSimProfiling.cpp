#include "MilSimProfiling.h"
#include "Engine/World.h"
#include "MilSimulationSubsystem.h"

DEFINE_STAT(STAT_MilSim_Step);
DEFINE_STAT(STAT_MilSim_Commands);
DEFINE_STAT(STAT_MilSim_FormationAssign);
DEFINE_STAT(STAT_MilSim_SimLOD);
DEFINE_STAT(STAT_MilSim_Aggregation);
DEFINE_STAT(STAT_MilSim_Movement);
DEFINE_STAT(STAT_MilSim_Follow);
DEFINE_STAT(STAT_MilSim_Separation);
DEFINE_STAT(STAT_MilSim_Combat);
DEFINE_STAT(STAT_MilSim_CombatTargets);
DEFINE_STAT(STAT_MilSim_CombatFire);
DEFINE_STAT(STAT_MilSim_CombatProjectiles);
DEFINE_STAT(STAT_MilSim_AI);
DEFINE_STAT(STAT_MilSim_Grid);
DEFINE_STAT(STAT_MilSim_Perception);
DEFINE_STAT(STAT_MilSim_Morale);
DEFINE_STAT(STAT_MilSim_Cover);
DEFINE_STAT(STAT_MilSim_Logistics);
DEFINE_STAT(STAT_MilSim_Engineering);
DEFINE_STAT(STAT_MilSim_CombatStations);
DEFINE_STAT(STAT_MilSim_CombatSecondary);
DEFINE_STAT(STAT_MilSim_FollowTrails);
DEFINE_STAT(STAT_MilSim_FollowRouting);
DEFINE_STAT(STAT_MilSim_FollowValidate);
DEFINE_STAT(STAT_MilSim_Representation);
DEFINE_STAT(STAT_MilSim_Hud);

FMilSimProfiler* MilSim::Profiling::Get(const UWorld* World)
{
	UMilSimulationSubsystem* Simulation = World ? World->GetSubsystem<UMilSimulationSubsystem>() : nullptr;
	return Simulation ? &Simulation->GetProfiler() : nullptr;
}
