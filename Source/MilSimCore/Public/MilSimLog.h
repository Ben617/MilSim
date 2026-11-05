#pragma once

#include "CoreMinimal.h"

// Projektweite Log-Kategorien. Filtern z. B. per "Log LogMilSimOrg Verbose" in der Konsole.
MILSIMCORE_API DECLARE_LOG_CATEGORY_EXTERN(LogMilSim, Log, All);
MILSIMCORE_API DECLARE_LOG_CATEGORY_EXTERN(LogMilSimOrg, Log, All);
MILSIMCORE_API DECLARE_LOG_CATEGORY_EXTERN(LogMilSimCommand, Log, All);
MILSIMCORE_API DECLARE_LOG_CATEGORY_EXTERN(LogMilSimMovement, Log, All);
MILSIMCORE_API DECLARE_LOG_CATEGORY_EXTERN(LogMilSimSelection, Log, All);
// Darstellung (GR-M1): fehlende Inhalte und Platzhalter-Rueckfaelle
MILSIMCORE_API DECLARE_LOG_CATEGORY_EXTERN(LogMilSimVisual, Log, All);
