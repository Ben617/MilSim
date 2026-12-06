"""Kapitel NE (docs/CONCEPT_NATIONAL_GBR_CHN_FRA.md): Daten fuer Grossbritannien, China und Frankreich.

Reines Python (ohne Unreal). Erzeugt bzw. ersetzt alle Zeilen der drei Staaten in Data/Real/*.csv und die Tags in
Config/DefaultGameplayTags.ini:
  - nations.csv, branches.csv (Rollentabellen nach §2), weapons.csv (drei Handwaffen je Staat),
    soldiers.csv (22 Soldatentypen je Staat), nation_replace.csv (Ersetzung durch alle Ebenen),
  - organizations.csv: Generator aus den US-Gliederungen. Jede US-Gliederung wird je Staat gespiegelt; US-Soldaten
    und -Fahrzeuge werden durch die des Staates ersetzt, fehlt ein nationales Fahrzeug, bleibt das generische.
    Gliederungen, deren Gattung der Staat nicht hat, entfallen.
Fahrzeuge (NE-M2 bis NE-M6) stehen in VEHICLES; das Skript nach jedem Meilenstein erneut ausfuehren, danach
import_real_data.py im Editor.

Aufruf:  python Scripts/make_nation_data.py
"""

import csv
import nation_org_names
import io
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[1]
DATA = ROOT / "Data" / "Real"
SOURCE = "eigene Zusammenstellung nach CONCEPT_NATIONAL_GBR_CHN_FRA.md (Kapitel NE, 2026-11-26; ungeprueft)"
MEMORY = "allgemein veroeffentlichte Angaben - aus dem Gedaechtnis, nicht einzeln belegt (Kapitel NE)"

NATIONS = {
    "GBR": dict(tag="MilSim.Nation.UnitedKingdom", name="Grossbritannien", lang="en", camo="Flecken",
                colors="#5E6347;#7A6A4C;#3E4434;#24251F", primary="#646A4C", secondary="#C8BC96", scale="400",
                comment="Grossbritannien (Realdaten, Stand 2022)"),
    "CHN": dict(tag="MilSim.Nation.China", name="China", lang="zh", camo="Digital",
                colors="#56603F;#7B7552;#3A4231;#232520", primary="#58623F", secondary="#BFB58E", scale="300",
                comment="China (Realdaten, Stand 2022)"),
    "FRA": dict(tag="MilSim.Nation.France", name="Frankreich", lang="fr", camo="Flecken",
                colors="#5A6441;#8A7854;#3C4530;#23241E", primary="#5C6644", secondary="#CDBF98", scale="420",
                comment="Frankreich (Realdaten, Stand 2022)"),
}

# Handwaffen: (Kennung, Vorlage, Bezeichnung, Kaliber, Geschoss g, v0, Kadenz, Magazin, Durchschlag, wirksam, max, Notiz)
WEAPONS = {
    "GBR": [("L85A3", "DA_Weapon_Rifle", "L85A3 (SA80)", "5.56", "4.0", "940", "650", "30", "", "", "", "Schaden aus der Muendungsenergie"),
            ("L7A2", "DA_Weapon_LMG", "L7A2 GPMG", "7.62", "9.5", "840", "750", "200", "", "", "", "Schaden aus der Muendungsenergie"),
            ("NLAW", "DA_Weapon_Panzerfaust", "NLAW", "150", "", "", "", "", "500", "600", "800", "Durchschlag Schaetzung (Spielwert)")],
    "CHN": [("QBZ191", "DA_Weapon_Rifle", "QBZ-191", "5.8", "4.2", "930", "750", "30", "", "", "", "Schaden aus der Muendungsenergie"),
            ("QJB201", "DA_Weapon_LMG", "QJB-201", "5.8", "4.2", "900", "750", "75", "", "", "", "Schaden aus der Muendungsenergie"),
            ("PF98", "DA_Weapon_Panzerfaust", "PF-98", "120", "", "", "", "", "650", "400", "800", "Durchschlag Schaetzung (Spielwert)")],
    "FRA": [("HK416F", "DA_Weapon_Rifle", "HK416F", "5.56", "4.0", "890", "850", "30", "", "", "", "Schaden aus der Muendungsenergie"),
            ("Minimi", "DA_Weapon_LMG", "FN Minimi", "5.56", "4.0", "915", "750", "200", "", "", "", "Schaden aus der Muendungsenergie"),
            ("AT4CS", "DA_Weapon_Panzerfaust", "AT4 CS", "84", "", "", "", "", "420", "300", "500", "Durchschlag Schaetzung (Spielwert)")],
}

# Soldaten: Vorlage -> (Kennung, Bezeichnung, Hauptwaffe, Zusatzwaffe); Waffe "R"/"M"/"A" = Gewehr/MG/Panzerfaust des Staates
ROLES = ["DA_Unit_Leader", "DA_Unit_Rifleman", "DA_Unit_MachineGunner", "DA_Unit_AntiTank", "DA_Unit_Driver",
         "DA_Unit_TankDriver", "DA_Unit_Radio", "DA_Unit_Medic", "DA_Unit_Pioneer", "DA_Unit_Repairer", "DA_Unit_Sniper",
         "DA_Unit_Grenadier", "DA_Unit_MortarCrew", "DA_Unit_MortarLoader", "DA_Unit_Artillery", "DA_Unit_ATGM",
         "DA_Unit_AirDefenseGunner", "DA_Unit_ForwardAirController", "DA_Unit_HeliPilot", "DA_Unit_AircraftPilot",
         "DA_Unit_CounterDroneShooter", "DA_Unit_DroneJammer"]
WEAPON_OF_ROLE = {"DA_Unit_Leader": ("R", ""), "DA_Unit_Rifleman": ("R", ""), "DA_Unit_MachineGunner": ("M", ""),
                  "DA_Unit_AntiTank": ("R", "A"), "DA_Unit_Driver": ("R", ""), "DA_Unit_Radio": ("R", ""),
                  "DA_Unit_Medic": ("R", ""), "DA_Unit_Pioneer": ("R", ""), "DA_Unit_Repairer": ("R", ""),
                  "DA_Unit_ForwardAirController": ("R", ""), "DA_Unit_DroneJammer": ("R", "")}
SOLDIERS = {
    "GBR": ["SectionCommander:Section Commander", "Rifleman:Rifleman", "GPMGGunner:GPMG Gunner", "NLAWRifleman:Rifleman (NLAW)",
            "Driver:Driver", "TankDriver:Tank Driver", "Signaller:Signaller", "CMT:Combat Medical Technician",
            "Sapper:Combat Engineer (Sapper)", "VehicleMechanic:Vehicle Mechanic (REME)", "Sniper:Sniper",
            "Grenadier:Grenadier (UGL)", "MortarNumber:Mortar Number", "MortarAmmo:Mortar Ammunition Number",
            "Gunner:Gunner (Royal Artillery)", "Javelin:Javelin Operator", "AirDefence:Air Defence Gunner (Starstreak)",
            "JTAC:Joint Terminal Attack Controller", "AACPilot:Army Air Corps Pilot", "RAFPilot:RAF Pilot",
            "CounterUAS:Counter-UAS Operator", "EWOperator:EW Operator"],
    "CHN": ["SquadLeader:Squad Leader (Banzhang)", "Rifleman:Rifleman", "MachineGunner:Machine Gunner", "RocketGunner:Rocket Gunner (PF-98)",
            "Driver:Driver", "TankDriver:Tank Driver", "Radio:Radio Operator", "Medic:Medic",
            "Engineer:Combat Engineer", "Mechanic:Mechanic", "Sniper:Sniper",
            "Grenadier:Grenadier", "MortarGunner:Mortar Gunner", "MortarLoader:Mortar Loader",
            "Artillery:Artillery Crewman", "ATGM:ATGM Operator (HJ-12)", "AirDefense:Air Defense Gunner (QW-2)",
            "FAC:Forward Air Controller", "HeliPilot:Helicopter Pilot", "Pilot:Pilot",
            "CounterUAS:Counter-UAS Operator", "EWOperator:EW Operator"],
    "FRA": ["ChefDeGroupe:Chef de groupe", "Voltigeur:Grenadier-voltigeur", "TireurMinimi:Tireur Minimi", "GrenadierAT4:Grenadier AT4",
            "Conducteur:Conducteur", "PiloteDeChar:Pilote de char", "Radio:Radio", "Sanitaire:Auxiliaire sanitaire",
            "Sapeur:Sapeur", "Mecanicien:Mecanicien", "TireurElite:Tireur d'elite",
            "Grenadier:Grenadier (LGI)", "PointeurMortier:Pointeur mortier", "PourvoyeurMortier:Pourvoyeur mortier",
            "Servant:Servant de piece", "TireurMMP:Tireur MMP", "TireurMistral:Tireur Mistral",
            "JTAC:JTAC", "PiloteALAT:Pilote d'helicoptere (ALAT)", "PiloteChasse:Pilote de chasse",
            "AntiDrone:Operateur anti-drone", "OperateurGE:Operateur GE"],
}

# Gattungen: (TSK, Gattung, Name, eigener Name, Groessen, Reihenfolge, Rolle)
F, S, P, C, B, R, BR = "Fireteam", "Squad", "Platoon", "Company", "Battalion", "Regiment", "Brigade"
def e(*levels):
    return ";".join(levels)
BRANCHES = {
    "GBR": [("Army", "Armor", "Royal Armoured Corps (Challenger 3)", "Royal Armoured Corps", e(P, C, B, R), 10, "Kampftruppen"),
            ("Army", "Mechanized", "Armoured Infantry (Warrior)", "Armoured Infantry", e(S, P, C, B, BR), 20, "Kampftruppen"),
            ("Army", "Infantry", "Infanterie (leicht)", "Light Infantry", e(F, S, P, C, B, BR), 30, "Kampftruppen"),
            ("Army", "Airborne", "Fallschirmjaeger (16 Air Assault)", "Parachute Regiment", e(S, P, C, B, BR), 35, "Kampftruppen"),
            ("Army", "Artillery", "Royal Artillery", "Royal Artillery", e(F, S, P, C, B, R), 40, "Kampfunterstuetzer"),
            ("Army", "Recon", "Aufklaerung (Formation Reconnaissance)", "Formation Reconnaissance", e(F, S, P, C, B, R), 45, "Kampfunterstuetzer"),
            ("Army", "Engineer", "Royal Engineers", "Royal Engineers", e(F, S, P, C, B, R), 60, "Kampfunterstuetzer"),
            ("Army", "AirDefense", "Flugabwehr (Stormer HVM)", "Air Defence", e(F, S, P, C), 70, "Kampfunterstuetzer"),
            ("Army", "Aviation", "Army Air Corps (AH-64E / Wildcat)", "Army Air Corps", e(F, S, P, C), 75, "Kampfunterstuetzer"),
            ("Army", "Signals", "Royal Signals", "Royal Corps of Signals", e(P, C), 90, "Fuehrungsunterstuetzer"),
            ("Army", "Command", "Stab", "Headquarters", e(P, C), 100, "Fuehrungsunterstuetzer"),
            ("Army", "Logistics", "Royal Logistic Corps", "Royal Logistic Corps", e(F, S, P, C, B, R), 110, "Basis"),
            ("Army", "Maintenance", "Instandsetzung (REME)", "REME", e(F, S, P, C), 120, "Basis"),
            ("Army", "Medical", "Sanitaetsdienst", "Royal Army Medical Service", e(F, S, P, C), 130, "Basis"),
            ("Army", "SpecialForces", "Special Forces / Ranger Regiment", "Special Forces / Rangers", e(F, S, P, C), 140, "Spezialkraefte"),
            ("Army", "CBRN", "ABC-Abwehr", "CBRN", e(F, S, P, C), 150, "sonstige"),
            ("Army", "PsyOps", "Info-Operationen (PLATZHALTER)", "Information Operations", e(F, S, P), 160, "sonstige"),
            ("Army", "ElectronicWarfare", "Elektronische Kampffuehrung (PLATZHALTER)", "Electronic Warfare", e(F, S, P), 170, "sonstige"),
            ("Navy", "MarineInfantry", "Royal Marines", "Royal Marines", e(F, S, P, C, B), 10, "Infanterie"),
            ("Navy", "Destroyer", "Zerstoerer (Type 45)", "Destroyers", e(F), 20, "Schiffe"),
            ("Navy", "Frigate", "Fregatten (Type 23)", "Frigates", e(F), 30, "Schiffe"),
            ("Navy", "Flotilla", "Geschwader", "Squadron", e(R), 40, "Strukturen"),
            ("AirForce", "AirBaseDefense", "RAF Regiment", "RAF Regiment", e(F, S, P, C), 10, "Infanterie"),
            ("AirForce", "Fighter", "Kampfflugzeuge (Typhoon / F-35B)", "Fighter", e(F, S, C), 30, "Kampfflugzeuge")],
    "CHN": [("Army", "Armor", "Panzertruppe (ZTZ-99A)", "Zhuangjia bing", e(P, C, B), 10, "Kampftruppen"),
            ("Army", "Mechanized", "schwere Kampfgruppe (ZBD-04A)", "Zhong xing hecheng lü", e(S, P, C, B, BR), 20, "Kampftruppen"),
            ("Army", "Infantry", "mittlere und leichte Infanterie (ZBL-08)", "Zhong/qing xing hecheng lü", e(F, S, P, C, B, BR), 30, "Kampftruppen"),
            ("Army", "Artillery", "Artillerie (PLZ-05 / PHL-03)", "Paobing", e(F, S, P, C, B), 40, "Kampfunterstuetzer"),
            ("Army", "Recon", "Aufklaerung", "Zhencha", e(F, S, P, C, B), 45, "Kampfunterstuetzer"),
            ("Army", "Engineer", "Pioniere", "Gongbing", e(F, S, P, C, B), 60, "Kampfunterstuetzer"),
            ("Army", "AirDefense", "Flugabwehr (PGZ-09 / HQ-17)", "Fangkong bing", e(F, S, P, C), 70, "Kampfunterstuetzer"),
            ("Army", "Aviation", "Heeresflieger (Z-10 / Z-20)", "Lujun hangkong bing", e(F, S, P, C), 75, "Kampfunterstuetzer"),
            ("Army", "Signals", "Fernmelder", "Tongxin bing", e(P, C), 90, "Fuehrungsunterstuetzer"),
            ("Army", "Command", "Stab", "Siling bu", e(P, C), 100, "Fuehrungsunterstuetzer"),
            ("Army", "Logistics", "Logistik", "Houqin", e(F, S, P, C, B), 110, "Basis"),
            ("Army", "Maintenance", "Instandsetzung", "Weixiu", e(F, S, P, C), 120, "Basis"),
            ("Army", "Medical", "Sanitaetsdienst", "Weisheng", e(F, S, P, C), 130, "Basis"),
            ("Army", "SpecialForces", "Spezialkraefte", "Tezhong budui", e(F, S, P, C), 140, "Spezialkraefte"),
            ("Army", "CBRN", "ABC-Abwehr", "Fanghua bing", e(F, S, P, C), 150, "sonstige"),
            ("Army", "PsyOps", "Info-Operationen (PLATZHALTER)", "Xinxi zuozhan", e(F, S, P), 160, "sonstige"),
            ("Army", "ElectronicWarfare", "Elektronische Kampffuehrung (PLATZHALTER)", "Dianzi zhan", e(F, S, P), 170, "sonstige"),
            ("Navy", "MarineInfantry", "Marineinfanterie", "Haijun luzhandui", e(F, S, P, C, B), 10, "Infanterie"),
            ("Navy", "Destroyer", "Zerstoerer (Type 055)", "Quzhujian", e(F), 20, "Schiffe"),
            ("Navy", "Frigate", "Fregatten (Type 054A)", "Huweijian", e(F), 30, "Schiffe"),
            ("Navy", "Flotilla", "Flottille", "Zhidui", e(R), 40, "Strukturen"),
            ("AirForce", "Airborne", "Luftlandetruppen", "Kongjiang bing", e(S, P, C, B, BR), 5, "Kampftruppen"),
            ("AirForce", "AirForceAirDefense", "Flugabwehrraketen (HQ-9)", "Dikong daodan bing", e(F, P, C, B), 10, "Flugabwehr"),
            ("AirForce", "Fighter", "Kampfflugzeuge (J-20 / J-16)", "Jianjiji", e(F, S, C), 30, "Kampfflugzeuge"),
            ("AirForce", "Bomber", "Bomber (H-6K)", "Hongzhaji", e(F, S, C), 40, "Bomber")],
    "FRA": [("Army", "Armor", "Arme blindee (Leclerc)", "Arme blindee cavalerie", e(P, C, B, R), 10, "Kampftruppen"),
            ("Army", "Mechanized", "Infanterie mecanisee (VBCI)", "Infanterie mecanisee", e(S, P, C, B, BR), 20, "Kampftruppen"),
            ("Army", "Infantry", "Infanterie (Griffon / Serval)", "Infanterie motorisee", e(F, S, P, C, B, BR), 30, "Kampftruppen"),
            ("Army", "Airborne", "Fallschirmjaeger (11e BP)", "Troupes aeroportees", e(S, P, C, B, BR), 35, "Kampftruppen"),
            ("Army", "Artillery", "Artillerie (CAESAR / LRU)", "Artillerie", e(F, S, P, C, B, R), 40, "Kampfunterstuetzer"),
            ("Army", "Recon", "Aufklaerung (Jaguar)", "Cavalerie legere", e(F, S, P, C, B, R), 45, "Kampfunterstuetzer"),
            ("Army", "Engineer", "Pioniere (Genie)", "Genie", e(F, S, P, C, B, R), 60, "Kampfunterstuetzer"),
            ("Army", "AirDefense", "Flugabwehr (Mistral)", "Defense sol-air", e(F, S, P, C), 70, "Kampfunterstuetzer"),
            ("Army", "Aviation", "Heeresflieger ALAT (Tigre / Caiman)", "ALAT", e(F, S, P, C), 75, "Kampfunterstuetzer"),
            ("Army", "Signals", "Fernmelder (Transmissions)", "Transmissions", e(P, C), 90, "Fuehrungsunterstuetzer"),
            ("Army", "Command", "Stab", "Etat-major", e(P, C), 100, "Fuehrungsunterstuetzer"),
            ("Army", "Logistics", "Logistik (Train)", "Train", e(F, S, P, C, B, R), 110, "Basis"),
            ("Army", "Maintenance", "Instandsetzung (Materiel)", "Materiel", e(F, S, P, C), 120, "Basis"),
            ("Army", "Medical", "Sanitaetsdienst", "Service de sante", e(F, S, P, C), 130, "Basis"),
            ("Army", "SpecialForces", "Spezialkraefte (COS)", "Forces speciales", e(F, S, P, C), 140, "Spezialkraefte"),
            ("Army", "CBRN", "ABC-Abwehr (2e RD)", "NRBC", e(F, S, P, C), 150, "sonstige"),
            ("Army", "PsyOps", "Info-Operationen (PLATZHALTER)", "Actions sur l'environnement", e(F, S, P), 160, "sonstige"),
            ("Army", "ElectronicWarfare", "Elektronische Kampffuehrung (PLATZHALTER)", "Guerre electronique", e(F, S, P), 170, "sonstige"),
            ("Navy", "MarineInfantry", "Fusiliers marins", "Fusiliers marins", e(F, S, P, C, B), 10, "Infanterie"),
            ("Navy", "Destroyer", "Zerstoerer (Horizon)", "Fregates de defense aerienne", e(F), 20, "Schiffe"),
            ("Navy", "Frigate", "Fregatten (FREMM)", "Fregates multi-missions", e(F), 30, "Schiffe"),
            ("Navy", "Flotilla", "Geschwader", "Escadre", e(R), 40, "Strukturen"),
            ("AirForce", "AirBaseDefense", "Fusiliers commandos de l'air", "Fusiliers commandos de l'air", e(F, S, P, C), 10, "Infanterie"),
            ("AirForce", "AirForceAirDefense", "Flugabwehrraketen (SAMP/T)", "Defense sol-air", e(F, P, C), 20, "Flugabwehr"),
            ("AirForce", "Fighter", "Kampfflugzeuge (Rafale)", "Chasse", e(F, S, C), 30, "Kampfflugzeuge")],
}

# Fahrzeuge je Staat (NE-M2 bis NE-M6). Je Eintrag: Kennung, Vorlage, Bezeichnung, Datei (vehicles/aircraft),
# Kennwerte (Spaltenname -> Wert), Modellmasse (models.csv) und Modellvorlage fuer Blender (Modul, Stil, Abweichungen).
# Werte aus allgemein veroeffentlichten Angaben aus dem Gedaechtnis, nicht einzeln belegt; Panzerung Schaetzung.
def veh(mid, template, name, file, data, model, style, note="", src=None, year="2022"):
    """src: Quelle mit Abrufdatum (Websuche); ohne src gilt MEMORY (aus dem Gedaechtnis, nicht einzeln belegt)."""
    return dict(id=mid, type=template, designation=name, file=file, data=data, model=model, style=style, note=note,
                src=src or MEMORY, model_src=src or MEMORY, year=year)


def mdl(layout, l, w, h, axles=0, wheels=0, gun_l=0.0, gun_cal=0, turret="none"):
    return dict(layout=layout, length_m=l, width_m=w, height_m=h, axles=axles, road_wheels=wheels, gun_length_m=gun_l,
                gun_caliber_mm=gun_cal, turret=turret)


def armor(front, side, rear, top):
    return dict(armor_front_mm_rha=front, armor_side_mm_rha=side, armor_rear_mm_rha=rear, armor_top_mm_rha=top)


VEHICLE_ROWS = {
    "GBR": [
        veh("DA_Vehicle_GBR_Challenger3", "DA_Vehicle_Tank", "Challenger 3", "vehicles",
            dict(mass_t=66, power_hp=1500, speed_road_kmh=60, range_km=550, gradient_pct=60, **armor(800, 250, 100, 90),
                 thermal=1, main_weapon="DA_Weapon_GBR_L55A1", thermal_generation=3),
            mdl("tracked", 8.30, 3.52, 2.49, 0, 6, 5.30, 120, "large"), ("bv", "DA_Vehicle_DEU_Leopard2A7", {})),
        veh("DA_Vehicle_GBR_Warrior", "DA_Vehicle_IFV", "Warrior FV510", "vehicles",
            dict(mass_t=31, power_hp=550, speed_road_kmh=75, range_km=660, gradient_pct=60, **armor(60, 30, 20, 15),
                 thermal=1, main_weapon="DA_Weapon_GBR_RARDEN"),
            mdl("tracked", 6.34, 3.03, 2.65, 0, 6, 2.40, 30, "small"), ("bv3", "DA_Vehicle_DEU_Marder1A5", {}),
            "Modellhoehe 2,65 m (real bis Turmdach 2,79 m)"),
        veh("DA_Vehicle_GBR_Boxer", "DA_Vehicle_APC", "Boxer (UK)", "vehicles",
            dict(mass_t=38, power_hp=815, speed_road_kmh=103, range_km=1000, gradient_pct=60, **armor(45, 35, 20, 15),
                 thermal=1),
            mdl("wheeled", 7.93, 2.99, 2.62, 4, 0, 0.0, 0, "station"), ("bv", "DA_Vehicle_USA_M1126", {}),
            "Modell nach der 8x8-Familie (Stryker); Hoehe mit Waffenstation 2,62 m (Dach 2,37 m)"),
        veh("DA_Vehicle_GBR_Ajax", "DA_Vehicle_Recon", "Ajax", "vehicles",
            dict(mass_t=38, power_hp=805, speed_road_kmh=70, range_km=500, gradient_pct=60, **armor(80, 40, 25, 20),
                 thermal=1, main_weapon="DA_Weapon_GBR_CT40", thermal_generation=3),
            mdl("tracked", 7.62, 3.35, 3.00, 0, 7, 2.60, 40, "small"), ("bv5", "DA_Vehicle_USA_M3A3", {})),
        veh("DA_Vehicle_GBR_Jackal", "DA_Vehicle_Humvee", "Jackal 2", "vehicles",
            dict(mass_t=7.5, power_hp=185, speed_road_kmh=129, range_km=800, gradient_pct=60, **armor(8, 8, 6, 4)),
            mdl("wheeled", 5.39, 2.00, 1.98, 2, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_USA_M1151", {}),
            "offenes Patrouillenfahrzeug; Waffe von der Vorlage (real HMG/GMG)"),
        veh("DA_Vehicle_GBR_AS90", "DA_Vehicle_SPG", "AS90", "vehicles",
            dict(mass_t=45, power_hp=660, speed_road_kmh=53, range_km=370, gradient_pct=60, **armor(17, 17, 12, 10), thermal=1),
            mdl("tracked", 7.20, 3.40, 3.00, 0, 6, 6.00, 155, "large"), ("bv", "DA_Vehicle_DEU_PzH2000", {})),
        veh("DA_Vehicle_GBR_M270A2", "DA_Vehicle_MLRS", "M270A2 MLRS", "vehicles",
            dict(mass_t=25, power_hp=600, speed_road_kmh=64, range_km=480, gradient_pct=60, **armor(15, 12, 10, 8)),
            mdl("tracked", 6.97, 2.97, 2.62, 0, 6, 0.0, 0, "station"), ("bg", "DA_Vehicle_MLRS", {}),
            "Kettenfahrgestell; Modell aus der allgemeinen Raketenwerfer-Familie"),
        veh("DA_Vehicle_GBR_MANSV", "DA_Vehicle_Truck", "MAN SV 6t", "vehicles",
            dict(mass_t=12.5, power_hp=330, speed_road_kmh=89, range_km=700, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 7.30, 2.50, 3.20, 2, 0, 0.0, 0, "none"), ("bv3", "DA_Vehicle_DEU_HX58", {}),
            "Modell nach dem HX58"),
        veh("DA_Vehicle_GBR_StormerHVM", "DA_Vehicle_AAGun", "Stormer HVM", "vehicles",
            dict(mass_t=13, power_hp=250, speed_road_kmh=80, range_km=650, gradient_pct=60, **armor(15, 12, 10, 8), thermal=1),
            mdl("tracked", 5.93, 2.80, 2.53, 0, 5, 1.50, 20, "small"), ("bv3", "DA_Vehicle_DEU_Marder1A5", {}),
            "Starstreak-Werfer NICHT nachgebildet (Modell: kleiner Turm mit Kanone, 5,93 m lang statt 5,27 m); Waffen der Vorlage (Flakkanone) als PLATZHALTER"),
        veh("DA_Vehicle_GBR_AH64E", "DA_Vehicle_AttackHeli", "AH-64E Apache AH2", "aircraft",
            dict(mass_t=8.0, speed_max_kmh=293, range_km=480, thermal=1),
            mdl("heli", 15.06, 5.23, 3.87, 0, 0, 1.70, 30, "none"), ("bv", "DA_Vehicle_USA_AH64E", {}),
            "Modell wie das US-Muster"),
        veh("DA_Vehicle_GBR_Chinook", "DA_Vehicle_HeavyHeli", "Chinook HC6", "aircraft",
            dict(mass_t=12.0, speed_max_kmh=300, range_km=740),
            mdl("heli", 15.80, 4.50, 5.70, 0, 0, 0.0, 0, "none"),
            ("bg2", "DA_Vehicle_HeavyHeli", dict(
                sections=[(0.0, 0.45, 1.1, 2.0), (1.6, 1.55, 0.55, 3.2), (4.0, 1.85, 0.45, 3.5), (13.5, 1.85, 0.45, 3.5),
                          (15.8, 1.5, 1.5, 3.4)],
                canopy=(0.5, 2.6), canopy_w=1.25, canopy_z=(2.4, 3.05, 3.3), engines=(13.2, 1.9),
                gear=[(3.2, 1.55, 0.45), (11.8, 1.55, 0.45)], mast_x=1.9, hub_z=4.3, rotor_r=9.1, blades=3,
                no_tail=True, tandem=(14.2, 3.0, 1.6), gun=(3.0, 1.9, 2.0), door_mg=True, doors=[(3.2, 1.1, 0.6, 2.4)],
                seats=[(1.2, -0.6, 2.0), (1.2, 0.6, 2.0), (2.6, 0, 1.6)] + [(4.2 + 0.55 * (k // 2), (-1.35 if k % 2 else 1.35), 1.0)
                                                                            for k in range(33)])),
            "Tandemrotoren (Kapitel NR): vorderer Rotor tiefer, hinterer auf dem Pylon; Breite ueber die Triebwerke 4,5 m"),
        veh("DA_Vehicle_GBR_Wildcat", "DA_Vehicle_TransportHeli", "Wildcat AH1", "aircraft",
            dict(mass_t=4.5, speed_max_kmh=291, range_km=780, thermal=1),
            mdl("heli", 13.50, 3.16, 4.01, 0, 0, 0.0, 0, "none"), ("bg", "DA_Vehicle_TransportHeli", {}),
            "leichter Mehrzweckhubschrauber; als Transporthubschrauber gefuehrt; Modellmasse mit Fahrwerk und Rotorkopf"),
        # Kapitel NR: Unterstuetzungsfahrzeuge (Werte per Websuche belegt, Quelle je Zeile)
        veh("DA_Vehicle_GBR_CRARRV", "DA_Vehicle_Recovery", "CRARRV", "vehicles",
            dict(mass_t=61.2, power_hp=1200, speed_road_kmh=59, range_km=500, gradient_pct=60, **armor(500, 150, 60, 50)),
            mdl("tracked", 9.61, 3.62, 3.13, 0, 6, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_Bueffel", {}),
            "Kran und Winden frei gestaltet (Bueffel-Familie)", src="army.mod.uk (CRARRV); en.wikipedia.org/wiki/Challenger_Armoured_Repair_and_Recovery_Vehicle (Abruf 2026-11-26)"),
        veh("DA_Vehicle_GBR_FV432Mortar", "DA_Vehicle_MortarCarrier", "FV432 Bulldog Moerser 81 mm", "vehicles",
            dict(mass_t=15.3, power_hp=240, speed_road_kmh=52, range_km=580, gradient_pct=60, **armor(14, 12, 10, 8)),
            mdl("tracked", 5.25, 2.80, 2.50, 0, 5, 0.0, 0, "station"), ("bv6", "DA_Vehicle_USA_M1064", {}),
            "Modellhoehe der M1064-Familie (real 2,28 m); Moerser 81 mm L16 real; Waffe der Vorlage (120 mm) als PLATZHALTER; Leistung, Geschwindigkeit, Reichweite aus dem Gedaechtnis",
            src="army.mod.uk (Bulldog); en.wikipedia.org/wiki/FV432 (Abruf 2026-11-26)"),
        veh("DA_Vehicle_GBR_SkySabre", "DA_Vehicle_SAMLauncher", "Sky Sabre Startgeraet (MAN SV 8x8)", "vehicles",
            dict(mass_t=26, power_hp=440, speed_road_kmh=90, range_km=750, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 10.00, 2.55, 3.50, 3, 0, 0.0, 0, "station"), ("bv6", "DA_Vehicle_USA_M903", {}),
            "CAMM-Starter (8 Flugkoerper) auf MAN 8x8; Masse geschaetzt (nicht gefunden); Modell nach der Patriot-Familie",
            src="armyrecognition.com (CAMM, Sky Sabre); truck-encyclopedia.com (MAN SX45 Sky Sabre) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_GBR_EPLS", "DA_Vehicle_SupplyTruck", "MAN SV 15t EPLS", "vehicles",
            dict(mass_t=32, power_hp=440, speed_road_kmh=89, range_km=480, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 10.30, 2.55, 3.30, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_HX2Vers", {}),
            "Wechsellader, Nutzlast 16 t, Reichweite 300 mi belegt; Masse, Leistung, Abmessungen wie HX2-Familie (Schaetzung)",
            src="army.mod.uk (Enhanced Pallet Loading System) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_GBR_UST", "DA_Vehicle_FuelTruck", "MAN SV 9t Unit Support Tanker", "vehicles",
            dict(mass_t=26, power_hp=440, speed_road_kmh=89, range_km=650, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 10.30, 2.55, 3.30, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_HX2Tank", {}),
            "real 6x6; Tankinhalt nicht gefunden; Werte und Abmessungen Schaetzung nach der HX2-Familie",
            src="joint-forces.com (MAN Support Vehicle in UK Service) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_GBR_BoxerAmb", "DA_Vehicle_Ambulance", "Boxer Ambulance (UK)", "vehicles",
            dict(mass_t=38.5, power_hp=815, speed_road_kmh=103, range_km=1000, gradient_pct=60, **armor(45, 35, 20, 15)),
            mdl("wheeled", 7.90, 2.99, 2.94, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_BoxerSan", {}),
            "Hochdach real 3,82 m; Modellhoehe der deutschen Sanitaetsausfuehrung",
            src="army.mod.uk (Boxer); forcesnews.com (Abruf 2026-11-26)"),
        # NE-M5 Marine, NE-M6 Luftwaffe
        veh("DA_Vehicle_GBR_Type45", "DA_Vehicle_Destroyer", "Zerstoerer Type 45", "ships",
            dict(mass_t=8500, speed_kn=30, range_km=13000, crew_complement=191, length_m=152.4, width_m=21.2, draft_m=7.4),
            mdl("ship", 152.40, 21.20, 30.00), ("bv8", "DA_Vehicle_USA_DDG51", {}), "Bewaffnung: Stationen der Typvorlage"),
        veh("DA_Vehicle_GBR_Type23", "DA_Vehicle_Frigate", "Fregatte Type 23", "ships",
            dict(mass_t=4900, speed_kn=28, range_km=14500, crew_complement=185, length_m=133.0, width_m=16.1, draft_m=7.3),
            mdl("ship", 133.00, 16.10, 28.00), ("bv8", "DA_Vehicle_USA_FFG62", {}), "Bewaffnung: Stationen der Typvorlage"),
        veh("DA_Vehicle_GBR_Typhoon", "DA_Vehicle_Fighter", "Typhoon FGR4", "aircraft",
            dict(mass_t=11, speed_max_kmh=1530, range_km=1390, length_m=15.96, width_m=10.95, height_m=5.28),
            mdl("plane", 15.96, 10.95, 5.28), ("bn", "DA_Vehicle_DEU_Eurofighter", {}),
            "Modell nach der Eurofighter-Familie; Bewaffnung von der Vorlage"),
        veh("DA_Vehicle_GBR_F35B", "DA_Vehicle_Fighter", "F-35B Lightning", "aircraft",
            dict(mass_t=14.6, speed_max_kmh=1930, range_km=1670, length_m=15.6, width_m=10.7, height_m=4.36),
            mdl("plane", 15.60, 10.70, 4.36), ("bv9", "DA_Vehicle_USA_F35A", {}),
            "Senkrechtstart NICHT abgebildet; Modell wie F-35A"),
    ],
    "CHN": [
        veh("DA_Vehicle_CHN_ZTZ99A", "DA_Vehicle_Tank", "ZTZ-99A", "vehicles",
            dict(mass_t=55, power_hp=1500, speed_road_kmh=70, range_km=450, gradient_pct=60, **armor(750, 220, 80, 80),
                 thermal=1, main_weapon="DA_Weapon_CHN_ZPT98"),
            mdl("tracked", 7.60, 3.50, 2.55, 0, 6, 6.00, 125, "large"), ("bv3", "DA_Vehicle_RUS_T90M", {}),
            "Modellhoehe 2,55 m (real 2,37 m)"),
        veh("DA_Vehicle_CHN_ZBD04A", "DA_Vehicle_IFV", "ZBD-04A", "vehicles",
            dict(mass_t=24.5, power_hp=590, speed_road_kmh=65, range_km=500, gradient_pct=60, **armor(50, 30, 20, 15),
                 thermal=1, main_weapon="DA_Weapon_CHN_ZPT99"),
            mdl("tracked", 7.20, 3.20, 2.50, 0, 6, 2.60, 30, "small"), ("bv", "DA_Vehicle_RUS_BMP3", {}),
            "100-mm-Kanone des Turms NICHT abgebildet (nur 30 mm)"),
        veh("DA_Vehicle_CHN_ZBL08", "DA_Vehicle_APC", "ZBL-08", "vehicles",
            dict(mass_t=21, power_hp=440, speed_road_kmh=100, range_km=800, gradient_pct=60, **armor(40, 25, 15, 10),
                 thermal=1),
            mdl("wheeled", 8.00, 3.00, 2.62, 4, 0, 0.0, 0, "station"), ("bv", "DA_Vehicle_USA_M1126", {}),
            "Modell nach der 8x8-Familie mit Waffenstation (real Turm 30 mm)"),
        veh("DA_Vehicle_CHN_ZTL11", "DA_Vehicle_Recon", "ZTL-11", "vehicles",
            dict(mass_t=22, power_hp=440, speed_road_kmh=100, range_km=800, gradient_pct=60, **armor(40, 25, 15, 10),
                 thermal=1),
            mdl("wheeled", 8.00, 3.00, 2.62, 4, 0, 0.0, 0, "station"), ("bv", "DA_Vehicle_USA_M1126", {}),
            "Radpanzer mit 105 mm; Turm und Kanone NICHT nachgebildet (Waffenstation), Waffe der Vorlage"),
        veh("DA_Vehicle_CHN_CSK131", "DA_Vehicle_Humvee", "CSK-131 Mengshi", "vehicles",
            dict(mass_t=5.5, power_hp=190, speed_road_kmh=120, range_km=600, gradient_pct=60, **armor(8, 8, 6, 4)),
            mdl("wheeled", 4.93, 2.31, 1.99, 2, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_USA_M1151", {}),
            "Masse wie HMMWV-Familie"),
        veh("DA_Vehicle_CHN_PLZ05", "DA_Vehicle_SPG", "PLZ-05", "vehicles",
            dict(mass_t=35, power_hp=1000, speed_road_kmh=56, range_km=450, gradient_pct=60, **armor(20, 17, 12, 10), thermal=1),
            mdl("tracked", 7.50, 3.40, 3.30, 0, 7, 8.06, 155, "large"), ("bv", "DA_Vehicle_DEU_PzH2000", {})),
        veh("DA_Vehicle_CHN_PHL03", "DA_Vehicle_MLRS", "PHL-03", "vehicles",
            dict(mass_t=43, power_hp=520, speed_road_kmh=60, range_km=650, gradient_pct=60, **armor(5, 5, 5, 3)),
            mdl("wheeled", 6.94, 2.44, 3.18, 3, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_USA_M142", {}),
            "real 8x8 und 12 m lang; Modell nach der M142-Familie (Masse des Modells)"),
        veh("DA_Vehicle_CHN_SX2190", "DA_Vehicle_Truck", "Shaanxi SX2190", "vehicles",
            dict(mass_t=13, power_hp=300, speed_road_kmh=90, range_km=1000, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 8.68, 2.55, 3.40, 3, 0, 0.0, 0, "none"), ("bv3", "DA_Vehicle_DEU_HX58", {}),
            "Masse wie HX58-Familie"),
        veh("DA_Vehicle_CHN_PGZ09", "DA_Vehicle_AAGun", "PGZ-09", "vehicles",
            dict(mass_t=35, power_hp=900, speed_road_kmh=60, range_km=450, gradient_pct=60, **armor(30, 20, 15, 10), thermal=1),
            mdl("tracked", 7.68, 3.71, 3.84, 0, 7, 3.15, 35, "small"), ("bv3", "DA_Vehicle_DEU_Gepard1A2", {}),
            "Zwillingsflak 35 mm; Masse wie Gepard-Familie, Hoehe mit Radar"),
        veh("DA_Vehicle_CHN_Z10", "DA_Vehicle_AttackHeli", "Z-10", "aircraft",
            dict(mass_t=5.5, speed_max_kmh=300, range_km=800, thermal=1),
            mdl("heli", 14.08, 4.53, 3.83, 0, 0, 1.70, 30, "none"), ("bv", "DA_Vehicle_DEU_TigerUHT", {}),
            "Modell nach der Tiger-Familie"),
        veh("DA_Vehicle_CHN_Z20", "DA_Vehicle_TransportHeli", "Z-20", "aircraft",
            dict(mass_t=5.5, speed_max_kmh=300, range_km=900),
            mdl("heli", 15.27, 4.20, 3.80, 0, 0, 0.0, 0, "none"), ("bv3", "DA_Vehicle_USA_UH60M", {}),
            "Modell nach der UH-60-Familie"),
        # Kapitel NR: Unterstuetzungsfahrzeuge (Werte per Websuche belegt, Quelle je Zeile)
        veh("DA_Vehicle_CHN_PLL05", "DA_Vehicle_MortarCarrier", "PLL-05 120 mm", "vehicles",
            dict(mass_t=16.5, power_hp=320, speed_road_kmh=85, range_km=800, gradient_pct=60, **armor(20, 15, 10, 8)),
            mdl("wheeled", 6.63, 2.80, 2.50, 3, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_DEU_Fuchs1A8", {}),
            "6x6 (WZ551) mit Turm; Turm NICHT nachgebildet (Fuchs-Familie, Hoehe real 3,2 m); Geschwindigkeit/Reichweite nicht gefunden (Schaetzung)",
            src="en.wikipedia.org/wiki/PLL-05; armyrecognition.com (PLL-05) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_CHN_ZBL08Amb", "DA_Vehicle_Ambulance", "ZBL-08 Sanitaet", "vehicles",
            dict(mass_t=21, power_hp=440, speed_road_kmh=100, range_km=800, gradient_pct=60, **armor(40, 25, 15, 10)),
            mdl("wheeled", 8.00, 3.00, 2.94, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_BoxerSan", {}),
            "Werte der ZBL-08-Familie; Modell nach der Boxer-Sanitaetsfamilie (Hoehe der Familie)",
            src="globalmilitary.net (ZBL-08); armyrecognition.com (PLA armored ambulance, 2021) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_CHN_HQ9", "DA_Vehicle_SAMLauncher", "HQ-9 Startgeraet (TAS5380)", "vehicles",
            dict(mass_t=24, power_hp=517, speed_road_kmh=65, range_km=650, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 11.00, 3.00, 3.50, 3, 0, 0.0, 0, "station"), ("bv6", "DA_Vehicle_USA_M903", {}),
            "4 Flugkoerper; Fahrgestell 18 t leer + 4 x 1,3 t (Gesamtmasse Schaetzung); Leistung/Geschwindigkeit aus dem Gedaechtnis; Modellhoehe der Patriot-Familie",
            src="en.wikipedia.org/wiki/TAS5380; army-technology.com (HQ-9) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_CHN_AFT10", "DA_Vehicle_ATGMCarrier", "AFT-10 (HJ-10)", "vehicles",
            dict(mass_t=24, power_hp=590, speed_road_kmh=60, range_km=500, gradient_pct=60, **armor(50, 30, 20, 15), thermal=1),
            mdl("tracked", 7.20, 3.20, 2.50, 0, 6, 2.60, 30, "small"), ("bv", "DA_Vehicle_RUS_BMP3", {}),
            "ZBD-04A-Fahrgestell mit 8 HJ-10; Starter NICHT nachgebildet (Modell wie ZBD-04A)",
            src="en.wikipedia.org/wiki/HJ-10; armsnet (AFT-10) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_CHN_Type90ARV", "DA_Vehicle_Recovery", "Bergepanzer Type 90-II", "vehicles",
            dict(mass_t=48, power_hp=1200, speed_road_kmh=69, range_km=500, gradient_pct=60, **armor(400, 120, 50, 40)),
            mdl("tracked", 8.82, 3.40, 2.56, 0, 6, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_Bueffel", {}),
            "Modellhoehe der Bueffel-Familie (real 2,4 m); Werte aus einem Liebhaber-Blog ohne Quellen (unbestaetigt); Bezeichnung unsicher",
            src="tanknutdave.com (Type 90-II ARV, unbestaetigt) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_CHN_SX2306", "DA_Vehicle_SupplyTruck", "Shaanxi SX2306 8x8", "vehicles",
            dict(mass_t=25, power_hp=450, speed_road_kmh=100, range_km=800, gradient_pct=60, **armor(5, 5, 5, 3)),
            mdl("wheeled", 10.30, 2.55, 3.30, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_HX2Vers", {}),
            "gepanzertes Fahrerhaus; Nutzlast 10-12 t; Masse und Abmessungen Schaetzung (HX2-Familie)",
            src="en.wikipedia.org/wiki/Shaanxi_HMV3; armsnet (SX2306) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_CHN_SX2306Tank", "DA_Vehicle_FuelTruck", "Shaanxi SX2306 Tankwagen", "vehicles",
            dict(mass_t=25, power_hp=450, speed_road_kmh=100, range_km=800, gradient_pct=60, **armor(5, 5, 5, 3)),
            mdl("wheeled", 10.30, 2.55, 3.30, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_HX2Tank", {}),
            "Tankausfuehrung der Familie genannt, fuer das 8x8 NICHT bestaetigt; Masse Schaetzung",
            src="defence-blog.com (Chinese next generation heavy military trucks); en.wikipedia.org/wiki/Shaanxi_HMV3 (Abruf 2026-11-26)"),
        # NE-M5 Marine, NE-M6 Luftwaffe
        veh("DA_Vehicle_CHN_Type055", "DA_Vehicle_Destroyer", "Zerstoerer Type 055", "ships",
            dict(mass_t=12000, speed_kn=30, range_km=9000, crew_complement=300, length_m=180.0, width_m=20.0, draft_m=6.6),
            mdl("ship", 180.00, 20.00, 30.00), ("bv8", "DA_Vehicle_USA_DDG51", {}), "Bewaffnung: Stationen der Typvorlage"),
        veh("DA_Vehicle_CHN_Type054A", "DA_Vehicle_Frigate", "Fregatte Type 054A", "ships",
            dict(mass_t=4000, speed_kn=27, range_km=7000, crew_complement=165, length_m=134.0, width_m=16.0, draft_m=5.0),
            mdl("ship", 134.00, 16.00, 28.00), ("bv8", "DA_Vehicle_USA_FFG62", {}), "Bewaffnung: Stationen der Typvorlage"),
        veh("DA_Vehicle_CHN_J20", "DA_Vehicle_Fighter", "J-20", "aircraft",
            dict(mass_t=17, speed_max_kmh=2100, range_km=2000, length_m=20.3, width_m=13.0, height_m=4.45),
            mdl("plane", 20.30, 13.00, 4.45), ("bv9", "DA_Vehicle_RUS_Su35S", {}),
            "Entenfluegel NICHT nachgebildet; Modell nach der Su-35-Familie"),
        veh("DA_Vehicle_CHN_J16", "DA_Vehicle_TacticalBomber", "J-16", "aircraft",
            dict(mass_t=17.7, speed_max_kmh=2125, range_km=3000, length_m=21.9, width_m=14.7, height_m=6.4),
            mdl("plane", 21.90, 14.70, 6.40), ("bv9", "DA_Vehicle_RUS_Su35S", {}),
            "Mehrzweckkampfflugzeug, als Jagdbomber gefuehrt; Modell nach der Su-35-Familie"),
        veh("DA_Vehicle_CHN_H6K", "DA_Vehicle_Bomber", "H-6K", "aircraft",
            dict(mass_t=37, speed_max_kmh=1050, range_km=6000, length_m=34.8, width_m=36.2, height_m=10.4),
            mdl("plane", 34.80, 36.20, 10.40), ("bn", "DA_Vehicle_Bomber", {}),
            "Modell der allgemeinen Bomber-Familie"),
        veh("DA_Vehicle_CHN_Z8L", "DA_Vehicle_HeavyHeli", "Z-8L", "aircraft",
            dict(mass_t=15.0, speed_max_kmh=273, range_km=800),
            mdl("heli", 23.00, 4.92, 6.70, 0, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_HeavyHeli", {}),
            "Modellbreite 4,92 m (Familie); 15-t-Klasse belegt; Geschwindigkeit/Reichweite des Z-8A; Abmessungen aus dem Gedaechtnis (Z-8)",
            src="armyrecognition.com (Z-8L 15 ton-class); globalmilitary.net (Z-8) (Abruf 2026-11-26)"),
    ],
    "FRA": [
        veh("DA_Vehicle_FRA_LeclercXLR", "DA_Vehicle_Tank", "Leclerc XLR", "vehicles",
            dict(mass_t=57, power_hp=1500, speed_road_kmh=71, range_km=550, gradient_pct=60, **armor(700, 200, 80, 80),
                 thermal=1, main_weapon="DA_Weapon_FRA_CN120", thermal_generation=3),
            mdl("tracked", 6.88, 3.60, 2.53, 0, 6, 6.20, 120, "large"), ("bv", "DA_Vehicle_DEU_Leopard2A7", {})),
        veh("DA_Vehicle_FRA_VBCI", "DA_Vehicle_IFV", "VBCI", "vehicles",
            dict(mass_t=29, power_hp=550, speed_road_kmh=100, range_km=750, gradient_pct=60, **armor(40, 30, 15, 10),
                 thermal=1, main_weapon="DA_Weapon_FRA_M811"),
            mdl("wheeled", 7.60, 2.98, 2.64, 4, 0, 0.0, 0, "station"), ("bv", "DA_Vehicle_USA_M1126", {}),
            "Radschuetzenpanzer 8x8; Turm 25 mm NICHT nachgebildet (Waffenstation, Koax- und Lenkflugkoerper-Platz nur als Socket); Modellhoehe der Familie (real 3,0 m)"),
        veh("DA_Vehicle_FRA_Griffon", "DA_Vehicle_APC", "VBMR Griffon", "vehicles",
            dict(mass_t=24.5, power_hp=400, speed_road_kmh=90, range_km=800, gradient_pct=60, **armor(35, 25, 15, 10),
                 thermal=1),
            mdl("wheeled", 7.80, 2.98, 2.50, 3, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_DEU_Fuchs1A8", {}),
            "6x6; Modell nach der Fuchs-Familie, Hoehe der Familie (real 3,4 m mit Waffenstation)"),
        veh("DA_Vehicle_FRA_Jaguar", "DA_Vehicle_Recon", "EBRC Jaguar", "vehicles",
            dict(mass_t=25, power_hp=500, speed_road_kmh=90, range_km=800, gradient_pct=60, **armor(40, 25, 15, 10),
                 thermal=1, main_weapon="DA_Weapon_FRA_CTA40", thermal_generation=3),
            mdl("wheeled", 7.80, 2.98, 2.50, 3, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_DEU_Fuchs1A8", {}),
            "6x6 mit Turm 40 mm; Turm NICHT nachgebildet (Modell nach der Fuchs-Familie)"),
        veh("DA_Vehicle_FRA_Serval", "DA_Vehicle_Humvee", "VBMR-L Serval", "vehicles",
            dict(mass_t=17, power_hp=380, speed_road_kmh=110, range_km=800, gradient_pct=60, **armor(20, 15, 10, 6)),
            mdl("wheeled", 6.80, 2.20, 2.40, 2, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_DEU_EagleV", {}),
            "4x4; Modell nach der Eagle-Familie, Breite und Hoehe der Familie"),
        veh("DA_Vehicle_FRA_CAESAR", "DA_Vehicle_SPG", "CAESAR", "vehicles",
            dict(mass_t=17.7, power_hp=215, speed_road_kmh=100, range_km=600, gradient_pct=60, **armor(5, 5, 5, 3)),
            mdl("wheeled", 8.68, 2.55, 3.40, 3, 0, 0.0, 0, "none"), ("bv3", "DA_Vehicle_DEU_HX58", {}),
            "Radhaubitze 155 mm auf Lkw (HX58-Familie); Haubitze in Marschlage mit Erdsporn gattungstypisch (Kapitel NR), schiesst im Spiel nach vorn; Haubitze der Vorlage"),
        veh("DA_Vehicle_FRA_LRU", "DA_Vehicle_MLRS", "LRU", "vehicles",
            dict(mass_t=25, power_hp=600, speed_road_kmh=64, range_km=480, gradient_pct=60, **armor(15, 12, 10, 8)),
            mdl("tracked", 6.97, 2.97, 2.62, 0, 6, 0.0, 0, "station"), ("bg", "DA_Vehicle_MLRS", {}),
            "Kettenfahrgestell (M270-Familie); Modell aus der allgemeinen Raketenwerfer-Familie"),
        veh("DA_Vehicle_FRA_PPT", "DA_Vehicle_Truck", "PPT Kerax 6x6", "vehicles",
            dict(mass_t=16, power_hp=450, speed_road_kmh=90, range_km=900, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 8.68, 2.55, 3.40, 3, 0, 0.0, 0, "none"), ("bv3", "DA_Vehicle_DEU_HX58", {}),
            "Masse wie HX58-Familie"),
        veh("DA_Vehicle_FRA_TigreHAD", "DA_Vehicle_AttackHeli", "Tigre HAD", "aircraft",
            dict(mass_t=6.0, speed_max_kmh=290, range_km=800, thermal=1),
            mdl("heli", 14.08, 4.53, 3.83, 0, 0, 1.70, 30, "none"), ("bv", "DA_Vehicle_DEU_TigerUHT", {}),
            "Modell nach der Tiger-Familie"),
        veh("DA_Vehicle_FRA_Caiman", "DA_Vehicle_TransportHeli", "NH90 Caiman", "aircraft",
            dict(mass_t=11.0, speed_max_kmh=300, range_km=800),
            mdl("heli", 16.13, 3.06, 4.20, 0, 0, 0.0, 0, "none"), ("bv3", "DA_Vehicle_DEU_NH90", {}),
            "Modell nach der NH90-Familie"),
        # Kapitel NR: Unterstuetzungsfahrzeuge (Werte per Websuche belegt, Quelle je Zeile)
        veh("DA_Vehicle_FRA_SDSA", "DA_Vehicle_AAGun", "Serval DSA (Mistral 3)", "vehicles",
            dict(mass_t=17, power_hp=380, speed_road_kmh=100, range_km=600, gradient_pct=60, **armor(20, 15, 10, 6), thermal=1),
            mdl("wheeled", 6.80, 2.20, 2.40, 2, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_DEU_EagleV", {}),
            "Turm mit 2 Mistral 3 NICHT nachgebildet; Waffen der Vorlage (Flakkanone) als PLATZHALTER; Zulauf ab 2024",
            src="en.wikipedia.org/wiki/VBMR-L_Serval; janes.com (France orders air defence systems) (Abruf 2026-11-26)", year="2024"),
        veh("DA_Vehicle_FRA_GriffonSAN", "DA_Vehicle_Ambulance", "Griffon SAN", "vehicles",
            dict(mass_t=24.5, power_hp=400, speed_road_kmh=90, range_km=800, gradient_pct=60, **armor(35, 25, 15, 10)),
            mdl("wheeled", 7.80, 2.98, 2.26, 3, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_DEU_Fuchs1A8", {}),
            "Modell nach der Fuchs-Familie (wie Griffon), Modellhoehe ohne Waffenstation 2,26 m",
            src="armyrecognition.com (Griffon ambulance, Eurosatory 2024); defensenews.com (2022) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_FRA_MEPAC", "DA_Vehicle_MortarCarrier", "Griffon MEPAC 120 mm", "vehicles",
            dict(mass_t=24.5, power_hp=400, speed_road_kmh=90, range_km=800, gradient_pct=60, **armor(35, 25, 15, 10)),
            mdl("wheeled", 7.80, 2.98, 2.50, 3, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_DEU_Fuchs1A8", {}),
            "Moerser 2R2M NICHT nachgebildet (Fuchs-Familie); Zulauf ab 2024",
            src="armyrecognition.com (Griffon MEPAC); en.wikipedia.org/wiki/MEPAC (Abruf 2026-11-26)", year="2024"),
        veh("DA_Vehicle_FRA_DCL", "DA_Vehicle_Recovery", "DCL (Depanneur Leclerc)", "vehicles",
            dict(mass_t=59, power_hp=1500, speed_road_kmh=65, range_km=700, gradient_pct=60, **armor(500, 150, 60, 50)),
            mdl("tracked", 9.15, 3.40, 2.60, 0, 6, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_Bueffel", {}),
            "Quellen 56-59 t, Hoehe 2,6-3,0 m",
            src="en.wikipedia.org/wiki/Char_de_depannage_DNG/DCL; altair.com.pl (Abruf 2026-11-26)"),
        veh("DA_Vehicle_FRA_PPLOG", "DA_Vehicle_SupplyTruck", "PPLOG 8x8", "vehicles",
            dict(mass_t=33, power_hp=450, speed_road_kmh=90, range_km=800, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 9.60, 2.50, 3.70, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_HX2Vers", {}),
            "Gesamtmasse 33 t und Abmessungen belegt; Leistung, Geschwindigkeit, Reichweite Schaetzung",
            src="soframe.com (PPLOG Datenblatt); defense.gouv.fr (Porteur polyvalent logistique) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_FRA_CCP10", "DA_Vehicle_FuelTruck", "Scania CCP10 Tankwagen", "vehicles",
            dict(mass_t=30, power_hp=420, speed_road_kmh=90, range_km=800, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 10.30, 2.55, 3.30, 4, 0, 0.0, 0, "none"), ("bv4", "DA_Vehicle_DEU_HX2Tank", {}),
            "seit 2005 im Dienst, Nachfolger Arquus Armis; Werte und Abmessungen Schaetzung (HX2-Familie)",
            src="armyrecognition.com (Arquus tanker contract 2024) (Abruf 2026-11-26)"),
        veh("DA_Vehicle_FRA_SAMPT", "DA_Vehicle_SAMLauncher", "SAMP/T Startgeraet (Kerax 8x8)", "vehicles",
            dict(mass_t=27.5, power_hp=440, speed_road_kmh=85, range_km=600, gradient_pct=60, **armor(0, 0, 0, 0)),
            mdl("wheeled", 10.00, 3.00, 3.50, 3, 0, 0.0, 0, "station"), ("bv6", "DA_Vehicle_USA_M903", {}),
            "8 Aster 30 belegt; Masse nur aus Spieldaten (unsicher); Leistung/Geschwindigkeit Schaetzung; Modellhoehe der Patriot-Familie",
            src="army-technology.com (SAMP/T); armyrecognition.com (SAMP/T) (Abruf 2026-11-26)"),
        # NE-M5 Marine, NE-M6 Luftwaffe
        veh("DA_Vehicle_FRA_Horizon", "DA_Vehicle_Destroyer", "Fregatte Horizon (Luftverteidigung)", "ships",
            dict(mass_t=7050, speed_kn=29, range_km=13000, crew_complement=195, length_m=153.0, width_m=20.3, draft_m=5.4),
            mdl("ship", 153.00, 20.30, 30.00), ("bv8", "DA_Vehicle_USA_DDG51", {}),
            "in Frankreich Fregatte, hier als Zerstoerer gefuehrt; Bewaffnung: Stationen der Typvorlage"),
        veh("DA_Vehicle_FRA_FREMM", "DA_Vehicle_Frigate", "Fregatte FREMM (Aquitaine)", "ships",
            dict(mass_t=6000, speed_kn=27, range_km=11000, crew_complement=108, length_m=142.0, width_m=20.0, draft_m=5.0),
            mdl("ship", 142.00, 20.00, 28.00), ("bv8", "DA_Vehicle_USA_FFG62", {}), "Bewaffnung: Stationen der Typvorlage"),
        veh("DA_Vehicle_FRA_Rafale", "DA_Vehicle_Fighter", "Rafale", "aircraft",
            dict(mass_t=10.3, speed_max_kmh=1390, range_km=1850, length_m=15.27, width_m=10.8, height_m=5.34),
            mdl("plane", 15.27, 10.80, 5.34), ("bn", "DA_Vehicle_DEU_Eurofighter", {}),
            "Modell nach der Eurofighter-Familie (Delta mit Entenfluegel)"),
    ],
}
VEHICLE_WEAPONS = {
    "GBR": [("L55A1", "DA_Weapon_TankCannon", "L55A1 120 mm", "120", "", "1700", "", "", "700", "", "", "Durchschlag Schaetzung (Spielwert)"),
            ("RARDEN", "DA_Weapon_Autocannon30", "L21A1 RARDEN 30 mm", "30", "", "1070", "90", "", "40", "", "", "Ladestreifen zu drei Schuss; Durchschlag Schaetzung"),
            ("CT40", "DA_Weapon_Autocannon30", "CT40 40 mm", "40", "", "1500", "200", "", "140", "", "", "Teleskopmunition; Durchschlag Schaetzung")],
    "CHN": [("ZPT98", "DA_Weapon_TankCannon", "ZPT-98 125 mm", "125", "", "1780", "", "", "650", "", "", "Durchschlag Schaetzung (Spielwert)"),
            ("ZPT99", "DA_Weapon_Autocannon30", "ZPT-99 30 mm", "30", "", "960", "300", "", "60", "", "", "Durchschlag Schaetzung")],
    "FRA": [("CN120", "DA_Weapon_TankCannon", "CN120-26 120 mm", "120", "", "1790", "", "", "680", "", "", "Durchschlag Schaetzung (Spielwert)"),
            ("M811", "DA_Weapon_Autocannon30", "M811 25 mm", "25", "", "1385", "400", "", "60", "", "", "Durchschlag Schaetzung"),
            ("CTA40", "DA_Weapon_Autocannon30", "CTA 40 mm", "40", "", "1500", "200", "", "140", "", "", "Teleskopmunition; Durchschlag Schaetzung")],
}

# Kapitel NR (2026-11-26): Werte der Fahrzeuge aus Kapitel NE per Websuche geprueft. Je Kennung: Quelle (mit
# Abrufdatum) und berichtigte Kennwerte (nur abweichende). Nicht aufgefuehrte Fahrzeuge bleiben "aus dem Gedaechtnis".
_A = " (Abruf 2026-11-26)"
CHECKED = {
    "DA_Vehicle_GBR_Challenger3": ("army.mod.uk (Challenger 3); calibredefence.co.uk" + _A,
                                   dict(power_hp=1200, range_km=500), "Leistung: CV12-9A genannt, Wert umstritten"),
    "DA_Vehicle_GBR_Warrior": ("globalmilitary.net (FV510 Warrior); en.wikipedia.org/wiki/Warrior_tracked_armoured_vehicle" + _A,
                               dict(mass_t=25.5), ""),
    "DA_Vehicle_GBR_Boxer": ("army.mod.uk (Boxer); forcesnews.com" + _A, dict(mass_t=38.5, power_hp=710, range_km=1100), ""),
    "DA_Vehicle_GBR_Ajax": ("globalmilitary.net (Ajax vs FV510 Warrior)" + _A, dict(power_hp=800), ""),
    "DA_Vehicle_GBR_Jackal": ("en.wikipedia.org/wiki/Jackal_(vehicle); army.mod.uk (Jackal 2)" + _A, dict(mass_t=6.75), ""),
    "DA_Vehicle_GBR_AS90": ("army.mod.uk (AS90); defenseadvancement.com" + _A, dict(), ""),
    "DA_Vehicle_GBR_M270A2": ("armyrecognition.com (M270A2); en.wikipedia.org/wiki/M270" + _A, dict(mass_t=27.5), ""),
    "DA_Vehicle_GBR_MANSV": ("Datenblatt DESA (MAN SV 6t, scribd, inoffiziell)" + _A, dict(range_km=800),
                             "nur Reichweite belegt"),
    "DA_Vehicle_GBR_StormerHVM": ("armyrecognition.com (Stormer HVM); en.wikipedia.org/wiki/Alvis_Stormer" + _A,
                                  dict(mass_t=13.5), ""),
    "DA_Vehicle_GBR_AH64E": ("des.mod.uk (Apache AH-64E); gov.uk" + _A, dict(speed_max_kmh=300, range_km=475), ""),
    "DA_Vehicle_GBR_Chinook": ("boeing.com (CH-47F); army.mil" + _A, dict(mass_t=11.1, speed_max_kmh=302), "Leermasse"),
    "DA_Vehicle_GBR_Wildcat": ("globalmilitary.net (AW159); aerocorner.com" + _A, dict(mass_t=6.0, range_km=777), "Hoechstmasse"),
    "DA_Vehicle_GBR_Type45": ("en.wikipedia.org/wiki/Type_45_destroyer; baesystems.com" + _A, dict(speed_kn=32), ""),
    "DA_Vehicle_GBR_Type23": ("en.wikipedia.org/wiki/Type_23_frigate; ukdefencejournal.org.uk" + _A, dict(range_km=13900), ""),
    "DA_Vehicle_GBR_Typhoon": ("globalmilitary.net (Typhoon); eurofighter.com" + _A, dict(speed_max_kmh=2495), "Reichweite = Einsatzradius"),
    "DA_Vehicle_GBR_F35B": ("thedefensewatch.com (Typhoon FGR4 vs F-35B)" + _A, dict(), "Masse und Abmessungen NICHT belegt"),
    "DA_Vehicle_CHN_ZTZ99A": ("en.wikipedia.org/wiki/Type_99_tank; armyrecognition.com (Type 99A)" + _A,
                              dict(speed_road_kmh=76, range_km=600), ""),
    "DA_Vehicle_CHN_ZBD04A": ("en.wikipedia.org/wiki/ZBD-04" + _A, dict(mass_t=24, power_hp=670), ""),
    "DA_Vehicle_CHN_ZBL08": ("globalmilitary.net (ZBL-08); en.wikipedia.org/wiki/Type_08" + _A, dict(), ""),
    "DA_Vehicle_CHN_ZTL11": ("deagel.com; armyrecognition.com (ZTL-11)" + _A, dict(mass_t=21), ""),
    "DA_Vehicle_CHN_CSK131": ("en.wikipedia.org/wiki/Dongfeng_Mengshi" + _A, dict(mass_t=6.3), "Leistung NICHT belegt"),
    "DA_Vehicle_CHN_PLZ05": ("en.wikipedia.org/wiki/PLZ-05; armyrecognition.com" + _A, dict(power_hp=800, range_km=550), ""),
    "DA_Vehicle_CHN_PHL03": ("globalmilitary.net (PHL-03)" + _A, dict(), ""),
    "DA_Vehicle_CHN_SX2190": ("en.wikipedia.org/wiki/Shaanxi_SX2190; auto-che.com (ziviles Fahrgestell)" + _A,
                              dict(power_hp=349, speed_road_kmh=92), "Masse NICHT belegt"),
    "DA_Vehicle_CHN_PGZ09": ("en.wikipedia.org/wiki/PGZ-09" + _A, dict(power_hp=800, speed_road_kmh=55), "Masse NICHT belegt (rund 35 t abgeleitet)"),
    "DA_Vehicle_CHN_Z10": ("vtol.org (Avicopter); globalmilitary.net (Z-10)" + _A, dict(mass_t=7.0, range_km=1120), ""),
    "DA_Vehicle_CHN_Z20": ("vtol.org (Avicopter); globalmilitary.net (Z-20)" + _A, dict(mass_t=10.0, range_km=560),
                           "Geschwindigkeit NICHT belegt"),
    "DA_Vehicle_CHN_Type055": ("en.wikipedia.org/wiki/Type_055_destroyer; thediplomat.com" + _A,
                               dict(mass_t=13000, range_km=9260), ""),
    "DA_Vehicle_CHN_Type054A": ("globalmilitary.net (Type 054A)" + _A, dict(draft_m=4.5, crew_complement=180), ""),
    "DA_Vehicle_CHN_J20": ("mitchellaerospacepower.org (J-20); globalmilitary.net" + _A, dict(), ""),
    "DA_Vehicle_CHN_J16": ("mitchellaerospacepower.org (J-16); en.wikipedia.org/wiki/Shenyang_J-16" + _A, dict(), ""),
    "DA_Vehicle_CHN_H6K": ("aerocorner.com (Xian H-6)" + _A, dict(), "Werte der H-6-Familie; Einsatzradius H-6K 3500 km"),
    "DA_Vehicle_FRA_LeclercXLR": ("armyrecognition.com (Leclerc XLR)" + _A, dict(speed_road_kmh=72), "Masse der XLR unsicher"),
    "DA_Vehicle_FRA_VBCI": ("globalmilitary.net (Griffon vs VBCI)" + _A, dict(mass_t=32, power_hp=600), "eine Quelle"),
    "DA_Vehicle_FRA_Griffon": ("en.wikipedia.org/wiki/VBMR_Griffon; armyrecognition.com" + _A, dict(), ""),
    "DA_Vehicle_FRA_Jaguar": ("globalmilitary.net (EBRC Jaguar); armyrecognition.com" + _A, dict(), ""),
    "DA_Vehicle_FRA_Serval": ("en.wikipedia.org/wiki/VBMR-L_Serval" + _A, dict(speed_road_kmh=100, range_km=600), ""),
    "DA_Vehicle_FRA_CAESAR": ("knds.com (CAESAR 6x6 Datenblatt)" + _A, dict(speed_road_kmh=80), ""),
    "DA_Vehicle_FRA_LRU": ("armyrecognition.com (LRU); defense.gouv.fr" + _A, dict(mass_t=27.1, power_hp=500, speed_road_kmh=65), ""),
    "DA_Vehicle_FRA_TigreHAD": ("airbus.com (Tiger HAD Datenblatt)" + _A, dict(range_km=740), "Masse NICHT belegt"),
    "DA_Vehicle_FRA_Caiman": ("airbus.com (NH90 technical information); globalmilitary.net" + _A, dict(mass_t=10.6), "Hoechstmasse"),
    "DA_Vehicle_FRA_Horizon": ("seaforces.org (Forbin); shipshub.com" + _A, dict(range_km=11300, crew_complement=190), ""),
    "DA_Vehicle_FRA_FREMM": ("seaforces.org (Aquitaine); globalsecurity.org (DCNS 2010)" + _A, dict(), ""),
    "DA_Vehicle_FRA_Rafale": ("dassault-aviation.com (Rafale specifications)" + _A, dict(speed_max_kmh=1912), ""),
}
for _rows in VEHICLE_ROWS.values():
    for _v in _rows:
        if _v["id"] in CHECKED and _v["src"] == MEMORY:
            _src, _fix, _note = CHECKED[_v["id"]]
            _v["model_note"] = _v["note"]
            _v["src"] = _src
            _v["data"].update(_fix)
            _v["note"] = "; ".join(filter(None, [_v["note"], _note,
                                                 "geprueft (Kapitel NR)" + (": berichtigt " + ", ".join(sorted(_fix)) if _fix else "")]))
_UNCHECKED = [_v["id"] for _r in VEHICLE_ROWS.values() for _v in _r if _v["src"] == MEMORY]


# generischer Typ -> nationale Kennung (erstes Fahrzeug je Typ)
VEHICLES = {code: {} for code in ("GBR", "CHN", "FRA")}
for _code, _rows in VEHICLE_ROWS.items():
    for _v in _rows:
        VEHICLES[_code].setdefault(_v["type"], _v["id"])
# Rollen, die ein Staat mit einem Fahrzeug einer anderen Rolle abdeckt (Kapitel NR, belegt):
# Frankreich - der Jaguar loest den VAB HOT als Panzerabwehrtraeger ab (janes.com, armyrecognition.com, Abruf 2026-11-26)
EXTRA_REPLACE = {"FRA": {"DA_Vehicle_ATGMCarrier": "DA_Vehicle_FRA_Jaguar"}}
for _code, _extra in EXTRA_REPLACE.items():
    for _generic, _national in _extra.items():
        VEHICLES[_code].setdefault(_generic, _national)


def read(name):
    path = DATA / name
    raw = path.read_bytes().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    return path, raw, nl


def rows_of(raw):
    return list(csv.reader(io.StringIO(raw, newline="")))


def to_line(cells):
    out = io.StringIO(newline="")
    csv.writer(out, lineterminator="").writerow(cells)
    return out.getvalue()


def rewrite(name, keep, new_lines, marker):
    """Zeilen behalten, deren Zeile keep() erfuellt; neue Zeilen mit einer Kommentarzeile ans Ende."""
    path, raw, nl = read(name)
    lines = raw.split(nl)
    while lines and lines[-1] == "":
        lines.pop()
    kept = [l for l in lines if keep(l)]
    if marker:
        kept.append(marker)
    kept.extend(new_lines)
    path.write_bytes((nl.join(kept) + nl).encode("utf-8"))


def ours(line):
    tags = [n["tag"] for n in NATIONS.values()]
    # Zeilen aus Kapitel NV (Scripts/make_nv_data.py) gehoeren nicht diesem Generator
    if "Kapitel NV" in line:
        return False
    return any(t in line for t in tags) or "Kapitel NE" in line and line.startswith("#")


def nations():
    lines = []
    for code, n in NATIONS.items():
        lines.append(to_line(["DA_Nation_" + n["tag"].split(".")[-1], n["tag"], "", n["name"], "2022", "eigene Festlegung",
                              "Farben frei gewaehlt; keine Hoheitszeichen", code, n["primary"], n["secondary"], n["lang"],
                              n["camo"], n["colors"], n["scale"]]))
    rewrite("nations.csv", lambda l: not ours(l), lines, None)


def tags():
    path = ROOT / "Config" / "DefaultGameplayTags.ini"
    raw = path.read_bytes().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    anchor = '+GameplayTagList=(Tag="MilSim.Nation.Russia",DevComment="Russland (Realdaten, Stand 2022)")'
    assert anchor in raw
    add = ""
    for n in NATIONS.values():
        line = '+GameplayTagList=(Tag="{}",DevComment="{}")'.format(n["tag"], n["comment"])
        if line not in raw:
            add += nl + line
    if add:
        raw = raw.replace(anchor, anchor + add, 1)
        path.write_bytes(raw.encode("utf-8"))


def branches():
    lines = []
    for code, table in BRANCHES.items():
        for service, branch, name, native, echelons, order, role in table:
            lines.append(to_line([NATIONS[code]["tag"], service, branch, name, native, echelons, str(order), role, SOURCE]))
    rewrite("branches.csv", lambda l: not ours(l), lines, None)


def weapon_id(code, key):
    return "DA_Weapon_{}_{}".format(code, key)


def weapons():
    lines = []
    for code in WEAPONS:
        for key, template, name, cal, g, v0, rate, mag, pen, eff, mx, note in WEAPONS[code] + VEHICLE_WEAPONS[code]:
            lines.append(to_line([weapon_id(code, key), NATIONS[code]["tag"], template, name, "2022", MEMORY, note,
                                  cal, g, v0, "", pen, rate, mag, "", eff, mx]))
    rewrite("weapons.csv", lambda l: not ours(l), lines, None)


def soldier_id(code, key):
    return "DA_Unit_{}_{}".format(code, key)


def soldiers():
    path, raw, nl = read("soldiers.csv")
    header = rows_of(raw)[0]
    lines = []
    for code, entries in SOLDIERS.items():
        rifle, mg, at = (weapon_id(code, WEAPONS[code][i][0]) for i in range(3))
        pick = {"R": rifle, "M": mg, "A": at, "": ""}
        for role, entry in zip(ROLES, entries):
            key, name = entry.split(":", 1)
            primary, secondary = WEAPON_OF_ROLE.get(role, ("", ""))
            row = {h: "" for h in header}
            row.update({"id": soldier_id(code, key), "nation": NATIONS[code]["tag"], "type": role, "designation": name,
                        "year": "2022", "source": "eigene Ableitung (Kapitel NE)", "note": "Schutzklassen Spielwert",
                        "primary_weapon": pick[primary], "secondary_weapon": pick[secondary],
                        "helmet_class": "3", "vest_class": "5"})
            lines.append(to_line([row[h] for h in header]))
    rewrite("soldiers.csv", lambda l: not ours(l), lines, None)


def replacements():
    lines = []
    for code, entries in SOLDIERS.items():
        for role, entry in zip(ROLES, entries):
            lines.append(to_line([NATIONS[code]["tag"], role, soldier_id(code, entry.split(":", 1)[0]), ""]))
        for generic, national in VEHICLES[code].items():
            lines.append(to_line([NATIONS[code]["tag"], generic, national, ""]))
    rewrite("nation_replace.csv", lambda l: not ours(l), lines,
            "# Kapitel NE (NE-M1): Ersetzung durch alle Ebenen fuer Grossbritannien, China und Frankreich")


def designations():
    """Kennung -> Bezeichnung aller realen Fahrzeuge, Flugzeuge und Schiffe."""
    out = {}
    for name in ("vehicles.csv", "aircraft.csv", "ships.csv"):
        _, raw, _ = read(name)
        rows = rows_of(raw)
        idx = rows[0].index("designation")
        for r in rows[1:]:
            if r and not r[0].startswith("#"):
                out[r[0]] = r[idx]
    return out


# US-Bezeichnungen, die in gespiegelten Gliederungsnamen nichts verloren haben
US_TOKENS = {"M1A2", "SEPv3", "Abrams", "M2A3", "HMMWV", "M3A3", "M1127", "M-SHORAD", "F-35A", "F-16C", "B-1B", "A-10C",
             "M109A7", "Stryker", "HIMARS", "Patriot", "M10", "Booker", "M142", "M1126", "AH-64E", "M1151", "UH-60M",
             "M1083", "ABCT", "SBCT", "IBCT", "SGT", "Stout", "M903", "DDG", "51", "FFG", "62", "Arleigh", "Burke",
             "Constellation", "M109A7/HIMARS", "ACV", "DESRON", "BSB", "HHC", "MPF", "ICV", "RV", "CFV"}


# Anzeige fuer Gliederungen, deren Name nur noch die Ebene enthaelt
TYPE_LABEL = {"DA_Org_MLRSCrew": "Rocket Artillery", "DA_Org_RakArtBttr": "Rocket Artillery", "DA_Org_FlaZg": "Air Defense",
              "DA_Org_FlaBttr": "Air Defense", "DA_Org_FlaTrp": "Air Defense Team", "DA_Org_SAMLauncher": "Air Defense Launcher",
              "DA_Org_SAMBttr": "Air Defense"}

# Kampf- und Schuetzenpanzer: ohne nationales Gegenstueck keine Gliederung im Katalog
MAIN_VEHICLES = {"DA_Vehicle_Tank", "DA_Vehicle_IFV"}

# US-Sonderfaelle ohne Gegenstueck in anderen Staaten
US_ONLY = {"DA_Org_USA_M10Crew", "DA_Org_USA_M10Platoon"}


def clean(text, national_name):
    words = [w for w in text.replace("(", " ( ").replace(")", " ) ").split() if w not in US_TOKENS]
    out = " ".join(words).replace("( )", "").replace(" ( ", " (").replace(" ) ", ") ").replace(" )", ")")
    out = " ".join(out.split())
    if national_name and national_name not in out:
        out = (out + " " + national_name).strip()
    return out


def organizations():
    path, raw, nl = read("organizations.csv")
    rows = rows_of(raw)
    header = rows[0]
    col = {h: i for i, h in enumerate(header)}
    names = designations()
    usa = [r for r in rows[1:] if len(r) > col["nation"] and r[col["nation"]] == "MilSim.Nation.USA"
           and "Kapitel NV" not in ",".join(r)]  # Kapitel NV hat eigene Gliederungen je Staat
    us_org_ids = {r[0] for r in usa}
    lines = []
    for code in NATIONS:
        tag = NATIONS[code]["tag"]
        soldier_of = {role: soldier_id(code, e.split(":", 1)[0]) for role, e in zip(ROLES, SOLDIERS[code])}
        has_branch = {"MilSim.Branch." + b[1] for b in BRANCHES[code]}
        branch_name = {"MilSim.Branch." + b[1]: b[2] for b in BRANCHES[code]}
        seen = {}
        alias = {}
        missing_main = set()
        produced = []
        for r in usa:
            r = list(r) + [""] * (len(header) - len(r))
            branch = r[col["branch"]]
            if branch and branch not in has_branch:
                continue
            if r[0] in US_ONLY:
                continue
            own_id = r[0].replace("_USA_", "_{}_".format(code))
            pairs = []
            national_name = ""
            for pair in filter(None, r[col["replace"]].split(";")):
                generic, us = pair.split("=", 1)
                if us in us_org_ids:
                    pairs.append("{}={}".format(generic, us.replace("_USA_", "_{}_".format(code))))
                elif generic.startswith("DA_Unit_"):
                    pairs.append("{}={}".format(generic, soldier_of.get(generic, generic)))
                else:
                    national = VEHICLES[code].get(generic)
                    if not national and generic in MAIN_VEHICLES:
                        missing_main.add(own_id)
                    if national:
                        pairs.append("{}={}".format(generic, national))
                        national_name = national_name or names.get(national, "")
            replace = ";".join(pairs)
            designation = clean(r[col["designation"]], national_name)
            if not designation or designation in ("Platoon", "Battery", "Section", "Company", "Squad", "Team", "Troop",
                                                   "Battalion", "Launching Station", "Launcher Section"):
                # nur noch die Ebene uebrig (z. B. "Battery"): Gattung des Staates davor
                label = TYPE_LABEL.get(r[col["type"]]) or branch_name.get(branch) or r[col["type"]].replace("DA_Org_", "")
                designation = (label + " " + designation).strip()
            # gleicher Name bei anderer Vorlage (z. B. leichte Infanterie und Infanterie mit Transportpanzer): unterscheiden
            if any(k[1] == designation and k[0] != r[col["type"]] for k in seen if len(k) == 3 and isinstance(k[1], str) and not "=" in k[1]):
                light = "Jg" in r[col["type"]] or "Protected" in r[col["type"]]
                designation = "Light " + designation if light else designation + " (" + r[col["type"]].replace("DA_Org_", "") + ")"
            # gleich (Vorlage, Ersetzung) oder gleich benannt (Vorlage, Name): dieselbe Gliederung - auf die erste verweisen
            keys = [(r[col["type"]], replace, branch), (r[col["type"]], designation, branch)]
            known = next((seen[k] for k in keys if k in seen), None)
            if known:
                alias[own_id] = known
                continue
            for k in keys:
                seen[k] = own_id
            out = list(r)
            out[0] = own_id
            out[col["nation"]] = tag
            out[col["designation"]] = designation
            out[col["short_name"]] = clean(r[col["short_name"]], national_name.split(" ")[0] if national_name else "") if r[col["short_name"]] else ""
            out[col["replace"]] = replace
            out[col["source"]] = "Generator aus der US-Gliederung (Kapitel NE, Scripts/make_nation_data.py)"
            out[col["note"]] = "Staerke und Gliederung generisch; Fahrzeuge ohne nationales Gegenstueck generisch"
            produced.append(out)
        # Katalog: Gliederungen, deren US-Vorbild einen Kampf- bzw. Schuetzenpanzer ersetzt, den der Staat (noch) nicht
        # hat, und alle, die sie enthalten, nicht anbieten (sonst stuende ein allgemeiner Panzer in der Auswahl)
        incomplete = {o[0] for o in produced if o[0] in missing_main}
        changed = True
        while changed:
            changed = False
            for o in produced:
                if o[0] not in incomplete and any(p.split("=", 1)[1] in incomplete or alias.get(p.split("=", 1)[1]) in incomplete
                                                  for p in filter(None, o[col["replace"]].split(";"))):
                    incomplete.add(o[0])
                    changed = True
        for o in produced:
            if o[0] in incomplete:
                o[col["catalog"]] = "0"
        # Kapitel NR: Grundname in der Sprache bzw. Begriffswelt des Staates (Scripts/nation_org_names.py)
        vehicle_names = sorted({v["designation"] for v in VEHICLE_ROWS[code]}, key=len, reverse=True)
        used = {}
        for o in produced:
            d = o[col["designation"]]
            base, suffix = d, ""
            for n in vehicle_names:
                if d == n:
                    base, suffix = "", n
                    break
                if d.endswith(" " + n):
                    base, suffix = d[:-len(n) - 1], n
                    break
            t = nation_org_names.native(code, base) if base else None
            if base and not t:
                print("  ohne Landesnamen ({}): {}".format(code, base))
            if t:
                o[col["designation"]] = (t[0] + " " + suffix).strip()
                if o[col["short_name"]]:
                    o[col["short_name"]] = (t[1] + (" " + suffix.split(" ")[0] if suffix else "")).strip()
            assert o[col["designation"]] not in used, (code, o[col["designation"]], used.get(o[col["designation"]]), o[0])
            used[o[col["designation"]]] = o[0]
        # Bezuege: doppelte auf die behaltene Gliederung, entfallene zuruecknehmen (generische Vorlage)
        ids = {o[0] for o in produced}
        for o in produced:
            pairs = []
            for pair in filter(None, o[col["replace"]].split(";")):
                generic, nat = pair.split("=", 1)
                nat = alias.get(nat, nat)
                if nat.startswith("DA_Org_") and nat not in ids:
                    continue
                pairs.append("{}={}".format(generic, nat))
            o[col["replace"]] = ";".join(pairs)
            lines.append(to_line(o))
    rewrite("organizations.csv", lambda l: not ours(l), lines, None)
    return len(lines)


def vehicles():
    for file in ("vehicles", "aircraft", "ships"):
        path, raw, nl = read(file + ".csv")
        header = rows_of(raw)[0]
        lines = []
        for code, rows in VEHICLE_ROWS.items():
            for v in rows:
                if v["file"] != file:
                    continue
                row = {h: "" for h in header}
                note = "; ".join(filter(None, [v["note"], "Panzerung Schaetzung (Spielwert)" if file == "vehicles" else ""]))
                row.update(id=v["id"], nation=NATIONS[code]["tag"], type=v["type"], designation=v["designation"],
                           year=v["year"], source=v["src"], note=note)
                for k, val in v["data"].items():
                    assert k in row, (file, k)
                    row[k] = str(val)
                lines.append(to_line([row[h] for h in header]))
        rewrite(file + ".csv", lambda l: not ours(l), lines, None)
    path = ROOT / "Data" / "Art" / "Vehicles" / "models.csv"
    raw = path.read_bytes().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    lines = raw.split(nl)
    while lines and lines[-1] == "":
        lines.pop()
    header = rows_of(lines[0])[0]
    ids = {v["id"] for rows in VEHICLE_ROWS.values() for v in rows}
    kept = [l for l in lines if not any(l.startswith(i + ",") for i in ids)]
    for code, rows in VEHICLE_ROWS.items():
        for v in rows:
            row = {h: "" for h in header}
            row.update({k: ("{:.2f}".format(val) if isinstance(val, float) else str(val)) for k, val in v["model"].items()})
            first = "Masse aus dem Gedaechtnis (Kapitel NE)" if v["model_src"] == MEMORY else "Masse nach Quelle (Kapitel NR)"
            row.update(id=v["id"], source=v["model_src"], note="; ".join(filter(None, [first, v.get("model_note", v["note"])])))
            kept.append(to_line([row[h] for h in header]))
    path.write_bytes((nl.join(kept) + nl).encode("utf-8"))


if __name__ == "__main__":
    nations()
    tags()
    branches()
    weapons()
    vehicles()
    soldiers()
    replacements()
    count = organizations()
    print("Kapitel NE/NR: Daten erzeugt ({} Gliederungen); ohne Beleg: {}".format(count, ", ".join(_UNCHECKED) or "-"))
