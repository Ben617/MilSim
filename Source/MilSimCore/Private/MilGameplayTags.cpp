#include "MilGameplayTags.h"

namespace MilSimTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Move, "MilSim.Command.Move", "Bewegungsbefehl");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_MoveFast, "MilSim.Command.MoveFast", "Schneller Bewegungsbefehl");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_MoveSlow, "MilSim.Command.MoveSlow", "Langsamer Bewegungsbefehl (gedeckt, UT-M4)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Stop, "MilSim.Command.Stop", "Aktuellen Befehl abbrechen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetFormation, "MilSim.Command.SetFormation", "Formation eines Verbandes setzen (Parameter: Formations-Tag)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetAltitude, "MilSim.Command.SetAltitude", "Hoehenstufe der Luftfahrzeuge (Parameter: MilSim.Altitude.*, C-M1)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_FormTeam, "MilSim.Command.FormTeam", "Aus den Einheiten einen neuen Trupp bilden");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Reload, "MilSim.Command.Reload", "Nachladen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetPosture, "MilSim.Command.SetPosture", "Haltung wechseln (Parameter: Haltungs-Tag)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Attack, "MilSim.Command.Attack", "Ziel bekaempfen (TargetUnit)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SetROE, "MilSim.Command.SetROE", "Einsatzregel setzen (Parameter: ROE-Tag)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Load, "MilSim.Command.Load", "Nachschubfahrzeug im Depot beladen (P6-M3)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Unload, "MilSim.Command.Unload", "Nachschubfahrzeug im Depot entladen (P6-M3)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Defuse, "MilSim.Command.Defuse", "Bekannte Sprengfalle entschaerfen (ENG-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Extinguish, "MilSim.Command.Extinguish", "Brennendes Gebaeude loeschen (Pioniere, KA-M10)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_ClearLane, "MilSim.Command.ClearLane", "Gasse durch ein Minenfeld raeumen (ENG-M5)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_LayMines, "MilSim.Command.LayMines", "Minenfeld verlegen, Parameter = Gut (Panzer-/Schuetzenminen) (Z-M5)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_PlaceIED, "MilSim.Command.PlaceIED", "Sprengfalle legen, Parameter = Ausloeser (Z-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Detonate, "MilSim.Command.Detonate", "Eigene ferngezuendete Sprengfalle zuenden (Sicht oder Funker) (Z-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Occupy, "MilSim.Command.Occupy", "Gebaeude besetzen: Verband verteilt sich auf Fenster/Dach/Innenplaetze (H-M2)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_ClearBuilding, "MilSim.Command.ClearBuilding", "Gebaeude raeumen: geschossweise mit Handgranaten und Nahkampf (H-M3)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_DrawMeasure, "MilSim.Command.DrawMeasure", "Steuerungsmittel zeichnen (Bedienung, D-M1)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Assembly, "MilSim.Command.Assembly", "Bereitstellen im Verfuegungsraum (D-M3)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_AttachOrg, "MilSim.Command.AttachOrg", "Verband unterstellen: Ziel = Einheit des aufnehmenden Verbandes (D-M5)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_FormTaskForce, "MilSim.Command.FormTaskForce", "Kampfgruppe aus den gewaehlten Verbaenden bilden (D-M5)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_RestoreOrg, "MilSim.Command.RestoreOrg", "Unterstellung aufheben bzw. Kampfgruppe aufloesen (D-M5)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Secure, "MilSim.Command.Secure", "Sichern: Posten beziehen, beobachten, Feuer frei (D-M3)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Delay, "MilSim.Command.Delay", "Verzoegern: Linie halten, bei Verlusten hinter die naechste Linie ausweichen (D-M3)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Tow, "MilSim.Command.Tow", "Anhaengen: Zugfahrzeug koppelt den Anhaenger (Ziel) an (A-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Unhitch, "MilSim.Command.Unhitch", "Abkoppeln: Anhaenger abstellen, Geraet baut auf (A-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_ToggleRelocate, "MilSim.Command.ToggleRelocate", "Stellungswechsel der Fahrzeugartillerie an/aus (A-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_LayBridge, "MilSim.Command.LayBridge", "Brueckenlegepanzer legt die Bruecke am Zielort (A-M9)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_RecoverBridge, "MilSim.Command.RecoverBridge", "Brueckenlegepanzer nimmt seine Bruecke auf (A-M9)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_DeleteMeasure, "MilSim.Command.DeleteMeasure", "Steuerungsmittel loeschen (Bedienung, D-M1)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Measure_PhaseLine, "MilSim.ControlMeasure.PhaseLine", "Phasenlinie");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Measure_Boundary, "MilSim.ControlMeasure.Boundary", "Angriffs-/Verteidigungsstreifen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Measure_Objective, "MilSim.ControlMeasure.Objective", "Ziel");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Measure_Assembly, "MilSim.ControlMeasure.Assembly", "Verfuegungsraum");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Measure_Rally, "MilSim.ControlMeasure.Rally", "Sammelpunkt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(IEDTrigger_Pressure, "MilSim.IEDTrigger.Pressure", "Sprengfalle: Druckplatte (nur Fahrzeuge)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(IEDTrigger_Proximity, "MilSim.IEDTrigger.Proximity", "Sprengfalle: Annaeherung (Soldaten und Fahrzeuge)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(IEDTrigger_Remote, "MilSim.IEDTrigger.Remote", "Sprengfalle: Fernzuendung auf Befehl");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Build, "MilSim.Command.Build", "Bauwerk errichten (Parameter: MilSim.Structure.*, ENG-M2)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Fortify, "MilSim.Command.Fortify", "Stellung ausbauen: die Gruppe graebt sich als Ganzes ein (UT-M8)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Recon, "MilSim.Command.Recon", "Aufklaeren: in Spruengen vorgehen, beobachten, Kampf meiden (UT-M11)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Rally, "MilSim.Command.Rally", "Sammeln: am Punkt sammeln und wieder eingliedern (UT-M11)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Reserve, "MilSim.Command.Reserve", "Reserve: zurueckhalten und bei Ausloeser eingreifen (UT-M11)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Repair, "MilSim.Command.Repair", "Eigenes Fahrzeug instand setzen (P6-M5)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Resupply, "MilSim.Command.Resupply", "Logistiktrupp versorgt einen eigenen Verband (P6-M4)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Assault, "MilSim.Command.Assault", "Angreifen: auf Ziel/Ort vorgehen und bekaempfen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Defend, "MilSim.Command.Defend", "Verteidigen: Ort beziehen und halten (dauerhaft)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Hold, "MilSim.Command.Hold", "Stellung halten: anhalten und Position halten (dauerhaft)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Observe, "MilSim.Command.Observe", "Beobachten: liegen, Feuer halten (dauerhaft)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Withdraw, "MilSim.Command.Withdraw", "Rueckzug: schnell vom Gegner absetzen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Mount, "MilSim.Command.Mount", "Einsteigen/Aufsitzen (P5-M3): Zielfahrzeug oder Fahrzeuge der eigenen Gruppe");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Dismount, "MilSim.Command.Dismount", "Aussteigen/Absitzen (P5-M3)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Beach, "MilSim.Command.Beach", "Anlanden: Boot faehrt ans Ufer und setzt ab (B-M2)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Tactic, "MilSim.Command.Tactic", "Taktik ausfuehren (Parameter: MilSim.Tactic.*, Ziel: Ort)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Suppress, "MilSim.Command.Suppress", "Niederhalten: anhaltendes Feuer auf Einheit oder Ort (dauerhaft)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Neutralize, "MilSim.Command.Neutralize", "Unterdruecken: kurzer Feuerschlag auf ein erkanntes Ziel");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_SwitchSeat, "MilSim.Command.SwitchSeat", "Sitz wechseln (P5-M3): Rolle als Parameter oder naechster freier Sitz");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ROE_FireAtWill, "MilSim.ROE.FireAtWill", "Feuer frei bei Sicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ROE_HoldFire, "MilSim.ROE.HoldFire", "Feuer halten (nur auf Befehl)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ROE_Aimed, "MilSim.ROE.Aimed", "Nur sichere Ziele: gesehen und in wirksamer Schussweite (UT-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(ROE_Inherit, "MilSim.ROE.Inherit", "Einsatzregel vom Vorgesetzten uebernehmen (K-M3)");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Posture_Standing, "MilSim.Posture.Standing", "Stehen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Posture_Kneeling, "MilSim.Posture.Kneeling", "Knien");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Posture_Prone, "MilSim.Posture.Prone", "Liegen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SeatRole_Driver, "MilSim.SeatRole.Driver", "Fahrer/Pilot: ohne ihn bewegt sich das Fahrzeug nicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SeatRole_Commander, "MilSim.SeatRole.Commander", "Kommandant: bessere Sicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SeatRole_Gunner, "MilSim.SeatRole.Gunner", "Waffenbediener einer Waffenstation");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SeatRole_Passenger, "MilSim.SeatRole.Passenger", "Mitfahrer");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(SeatRole_Loader, "MilSim.SeatRole.Loader", "Ladeschuetze: ohne ihn laedt die Kanone langsamer (Z-M4)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(VehicleZone_Mobility, "MilSim.VehicleZone.Mobility", "Antrieb/Fahrwerk");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(VehicleZone_Weapons, "MilSim.VehicleZone.Weapons", "Bewaffnung");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(VehicleZone_Hull, "MilSim.VehicleZone.Hull", "Rumpf/Struktur");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(VehicleZone_Crew, "MilSim.VehicleZone.Crew", "Besatzungsraum");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(VehicleZone_Fuel, "MilSim.VehicleZone.Fuel", "Kraftstoffanlage");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo_Ball, "MilSim.Ammo.Ball", "Vollmantel");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo_ArmorPiercing, "MilSim.Ammo.ArmorPiercing", "Panzerbrechend");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo_HighExplosive, "MilSim.Ammo.HighExplosive", "Sprengmunition");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo_Smoke, "MilSim.Ammo.Smoke", "Nebel (Z-M2: Feueranforderung mit Nebelgeschossen)");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Healthy, "MilSim.Condition.Healthy", "Unverletzt / leicht verletzt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Wounded, "MilSim.Condition.Wounded", "Verwundet, eingeschraenkt handlungsfaehig");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Incapacitated, "MilSim.Condition.Incapacitated", "Kampfunfaehig");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Dead, "MilSim.Condition.Dead", "Gefallen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Condition_Captured, "MilSim.Condition.Captured", "Gefangen (hat sich ergeben, N-M6)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Grenade, "MilSim.Command.Grenade", "Handgranate auf einen Ort werfen (N-M4)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Smoke, "MilSim.Command.Smoke", "Nebelhandgranate auf einen Ort werfen (Z-M2)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_CloseCombat, "MilSim.Command.CloseCombat", "Nahkampf gegen einen Gegner (N-M5)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_FireMission, "MilSim.Command.FireMission", "Feueranforderung Moerser/Geschuetz auf einen Ort (E-M8)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Command_Secondary, "MilSim.Command.Secondary", "Zusatzwaffe auf Ort bzw. Fahrzeug einsetzen; Parameter = Waffenkategorie (E-M6)");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UnitState_Idle, "MilSim.UnitState.Idle", "Einheit ohne aktiven Auftrag");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(UnitState_Moving, "MilSim.UnitState.Moving", "Einheit bewegt sich");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Completed, "MilSim.OrderResult.Completed", "Auftrag erfuellt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Superseded, "MilSim.OrderResult.Superseded", "durch neuen Befehl abgeloest");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Stopped, "MilSim.OrderResult.Stopped", "gestoppt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_AllUnitsLost, "MilSim.OrderResult.AllUnitsLost", "alle Einheiten ausgefallen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Losses, "MilSim.OrderResult.Losses", "Abbruch: Verlustgrenze erreicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Timeout, "MilSim.OrderResult.Timeout", "Abbruch: Zeitgrenze erreicht");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Ammo, "MilSim.OrderResult.Ammo", "Abbruch: Munition unter Grenze");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_PositionReleased, "MilSim.OrderResult.PositionReleased", "Stellung nach Haltebedingung aufgegeben (UT-M8)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(OrderResult_Morale, "MilSim.OrderResult.Morale", "Abbruch: Moral unter Grenze");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Echelon, "MilSim.Echelon", "Wurzel der Hierarchieebenen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Faction, "MilSim.Faction", "Wurzel der Fraktionen");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Formation, "MilSim.Formation", "Wurzel der Formationen");
}
