#include "MilGameplayTags.h"

namespace MilSimTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Move, "MilSim.Command.Move", "Bewegungsbefehl");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_MoveFast, "MilSim.Command.MoveFast", "Schneller Bewegungsbefehl");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Stop, "MilSim.Command.Stop", "Aktuellen Befehl abbrechen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetFormation, "MilSim.Command.SetFormation", "Formation eines Verbandes setzen (Parameter: Formations-Tag)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_FormTeam, "MilSim.Command.FormTeam", "Aus den Einheiten einen neuen Trupp bilden");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UnitState_Idle, "MilSim.UnitState.Idle", "Einheit ohne aktiven Auftrag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UnitState_Moving, "MilSim.UnitState.Moving", "Einheit bewegt sich");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Echelon, "MilSim.Echelon", "Wurzel der Hierarchieebenen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Faction, "MilSim.Faction", "Wurzel der Fraktionen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Formation, "MilSim.Formation", "Wurzel der Formationen");
}
