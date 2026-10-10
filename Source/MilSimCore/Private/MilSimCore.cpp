#include "MilSimCore.h"
#include "MilSimLog.h"
#include "Modules/ModuleManager.h"

void FMilSimCoreModule::StartupModule()
{
	UE_LOG(LogMilSim, Log, TEXT("MilSimCore gestartet."));
}

void FMilSimCoreModule::ShutdownModule()
{
}

IMPLEMENT_MODULE(FMilSimCoreModule, MilSimCore);
