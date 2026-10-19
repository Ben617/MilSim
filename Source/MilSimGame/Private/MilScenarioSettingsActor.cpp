#include "MilScenarioSettingsActor.h"
#include "EngineUtils.h"

const AMilScenarioSettingsActor* AMilScenarioSettingsActor::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AMilScenarioSettingsActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		return *It;
	}
	return nullptr;
}
