#pragma once

#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"

namespace MilTest
{
	// Kampf global ein-/ausschalten (CVar MilSim.Combat.Enabled), z. B. fuer reine Bewegungstests
	inline void SetCombatEnabled(bool bEnabled)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.Combat.Enabled")))
		{
			Var->Set(bEnabled ? 1 : 0, ECVF_SetByCode);
		}
	}

	// Verbands-KI ein-/ausschalten (CVar MilSim.AI.Enabled)
	inline void SetAIEnabled(bool bEnabled)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.AI.Enabled")))
		{
			Var->Set(bEnabled ? 1 : 0, ECVF_SetByCode);
		}
	}
}
