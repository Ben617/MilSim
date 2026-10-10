#pragma once

#include "NativeGameplayTags.h"

// Native Tags nur fuer Werte, die der C++-Code direkt auswertet.
// Datengetriebene Kategorien (Hierarchieebenen, Fraktionen, Einheitenkategorien, Status)
// stehen in Config/DefaultGameplayTags.ini und werden nicht im Code fest verdrahtet.
namespace MilSimTags
{
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Command_Move);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Command_MoveFast);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Command_Stop);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Command_SetFormation);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Command_FormTeam);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Command_Reload);

	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Condition_Healthy);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Condition_Wounded);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Condition_Incapacitated);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Condition_Dead);

	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UnitState_Idle);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(UnitState_Moving);

	// Wurzeln fuer Tag-Filter (meta = (Categories = ...)) und Pruefungen
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Echelon);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Faction);
	MILSIMCORE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Formation);
}
