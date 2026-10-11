#include "MilGameplayTags.h"

namespace MilSimTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Move, "MilSim.Command.Move", "Bewegungsbefehl");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_MoveFast, "MilSim.Command.MoveFast", "Schneller Bewegungsbefehl");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Stop, "MilSim.Command.Stop", "Aktuellen Befehl abbrechen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetFormation, "MilSim.Command.SetFormation", "Formation eines Verbandes setzen (Parameter: Formations-Tag)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_FormTeam, "MilSim.Command.FormTeam", "Aus den Einheiten einen neuen Trupp bilden");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Reload, "MilSim.Command.Reload", "Nachladen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetPosture, "MilSim.Command.SetPosture", "Haltung wechseln (Parameter: Haltungs-Tag)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Attack, "MilSim.Command.Attack", "Ziel bekaempfen (TargetUnit)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetROE, "MilSim.Command.SetROE", "Einsatzregel setzen (Parameter: ROE-Tag)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Assault, "MilSim.Command.Assault", "Angreifen: auf Ziel/Ort vorgehen und bekaempfen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Defend, "MilSim.Command.Defend", "Verteidigen: Ort beziehen und halten (dauerhaft)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Hold, "MilSim.Command.Hold", "Stellung halten: anhalten und Position halten (dauerhaft)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Observe, "MilSim.Command.Observe", "Beobachten: liegen, Feuer halten (dauerhaft)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Withdraw, "MilSim.Command.Withdraw", "Rueckzug: schnell vom Gegner absetzen");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ROE_FireAtWill, "MilSim.ROE.FireAtWill", "Feuer frei bei Sicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ROE_HoldFire, "MilSim.ROE.HoldFire", "Feuer halten (nur auf Befehl)");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Posture_Standing, "MilSim.Posture.Standing", "Stehen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Posture_Kneeling, "MilSim.Posture.Kneeling", "Knien");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Posture_Prone, "MilSim.Posture.Prone", "Liegen");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Healthy, "MilSim.Condition.Healthy", "Unverletzt / leicht verletzt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Wounded, "MilSim.Condition.Wounded", "Verwundet, eingeschraenkt handlungsfaehig");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Incapacitated, "MilSim.Condition.Incapacitated", "Kampfunfaehig");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Dead, "MilSim.Condition.Dead", "Gefallen");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UnitState_Idle, "MilSim.UnitState.Idle", "Einheit ohne aktiven Auftrag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UnitState_Moving, "MilSim.UnitState.Moving", "Einheit bewegt sich");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Completed, "MilSim.OrderResult.Completed", "Auftrag erfuellt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Superseded, "MilSim.OrderResult.Superseded", "durch neuen Befehl abgeloest");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Stopped, "MilSim.OrderResult.Stopped", "gestoppt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_AllUnitsLost, "MilSim.OrderResult.AllUnitsLost", "alle Einheiten ausgefallen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Losses, "MilSim.OrderResult.Losses", "Abbruch: Verlustgrenze erreicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Timeout, "MilSim.OrderResult.Timeout", "Abbruch: Zeitgrenze erreicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Ammo, "MilSim.OrderResult.Ammo", "Abbruch: Munition unter Grenze");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Morale, "MilSim.OrderResult.Morale", "Abbruch: Moral unter Grenze");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Echelon, "MilSim.Echelon", "Wurzel der Hierarchieebenen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Faction, "MilSim.Faction", "Wurzel der Fraktionen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Formation, "MilSim.Formation", "Wurzel der Formationen");
}
