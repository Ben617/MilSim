#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

class FMilSimCoreModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
