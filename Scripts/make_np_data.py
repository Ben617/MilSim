"""Kapitel NP (docs/CONCEPT_NATIONAL_UKR_POL.md): Ukraine und Polen vollstaendig - Daten fuer alle Ebenen.

Reines Python (ohne Unreal). Nutzt die Bausteine von Kapitel NE (make_nation_data.py) mit eigenen Tabellen und schreibt
alle Zeilen der beiden Staaten in Data/Real/*.csv, Data/Art/Vehicles/models.csv und die Tags. Zeilen anderer Staaten
bleiben unberuehrt (erkannt am Staats-Tag); dieser Generator darf jederzeit erneut laufen.

  - nations.csv, branches.csv, weapons.csv (Handwaffen, Fahrzeugwaffen, Flugabwehrflugkoerper), soldiers.csv,
    vehicles.csv / aircraft.csv / ships.csv, nation_replace.csv (Ersetzung durch alle Ebenen),
  - organizations.csv: Spiegel ALLER US-Gliederungen (auch der aus Kapitel NV) mit den Soldaten und Fahrzeugen des
    Staates, deutsche Namen mit der Gliederungslogik des Staates; dazu eigene Flugabwehrgliederungen je System.

Werte: allgemein veroeffentlichte Angaben aus dem Gedaechtnis (MEMORY), bis sie per Websuche belegt sind (Tabelle
CHECKED, Feld source mit Abrufdatum). Panzerung und Durchschlag sind Spielwerte (Schaetzung).

Aufruf:  python Scripts/make_np_data.py      danach (einmal) Blender build_vehicles12.py, dann import_real_data.py
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_nation_data as nd  # noqa: E402
import nation_org_names  # noqa: E402

MARK = "Kapitel NP"
MEMORY = "allgemein veroeffentlichte Angaben - aus dem Gedaechtnis, nicht einzeln belegt (Kapitel NP)"
SOURCE = "eigene Zusammenstellung nach CONCEPT_NATIONAL_UKR_POL.md (Kapitel NP, 2026-12-09; ungeprueft)"

NATIONS = {
    "UKR": dict(tag="MilSim.Nation.Ukraine", name="Ukraine", lang="uk", camo="Digital",
                colors="#5B6440;#7C7450;#3C4430;#24261F", primary="#5D6642", secondary="#C9BE93", scale="320",
                comment="Ukraine (Realdaten, Stand Ende 2022)"),
    "POL": dict(tag="MilSim.Nation.Poland", name="Polen", lang="pl", camo="Flecken",
                colors="#55603D;#73684A;#38402D;#22231D", primary="#59633F", secondary="#C4BA94", scale="400",
                comment="Polen (Realdaten, Stand 2022)"),
}
TAG = {c: n["tag"] for c, n in NATIONS.items()}

# Handwaffen: (Kennung, Vorlage, Bezeichnung, Kaliber, Geschoss g, v0, Kadenz, Magazin, Durchschlag, wirksam, max, Notiz)
WEAPONS = {
    "UKR": [("AK74", "DA_Weapon_Rifle", "AK-74", "5.45", "3.4", "900", "650", "30", "", "", "", "Schaden aus der Muendungsenergie"),
            ("PKM", "DA_Weapon_LMG", "PKM", "7.62", "9.6", "825", "650", "100", "", "", "", "Schaden aus der Muendungsenergie"),
            ("RPG7", "DA_Weapon_Panzerfaust", "RPG-7V", "85", "", "", "", "", "500", "200", "500", "Durchschlag Schaetzung (Spielwert, PG-7VL)")],
    "POL": [("Grot", "DA_Weapon_Rifle", "MSBS Grot C16 FB-A2", "5.56", "4.0", "910", "700", "30", "", "", "", "Schaden aus der Muendungsenergie"),
            ("UKM2000", "DA_Weapon_LMG", "UKM-2000P", "7.62", "9.5", "830", "750", "200", "", "", "", "Schaden aus der Muendungsenergie"),
            ("RPG7", "DA_Weapon_Panzerfaust", "RPG-7 (PL)", "85", "", "", "", "", "500", "200", "500", "Durchschlag Schaetzung (Spielwert)")],
}
VEHICLE_WEAPONS = {
    "UKR": [("KBA3", "DA_Weapon_TankCannon", "KBA-3 125 mm", "125", "", "1750", "", "", "550", "", "", "Durchschlag Schaetzung (Spielwert)"),
            ("2A42", "DA_Weapon_Autocannon30", "2A42 30 mm", "30", "", "960", "550", "", "50", "", "", "Durchschlag Schaetzung")],
    "POL": [("2A46MS", "DA_Weapon_TankCannon", "2A46MS 125 mm (PT-91)", "125", "", "1750", "", "", "550", "", "", "Durchschlag Schaetzung (Spielwert)"),
            ("Rh120L44", "DA_Weapon_TankCannon", "Rh-120 L/44 (Leopard 2PL)", "120", "", "1650", "", "", "620", "", "", "Durchschlag Schaetzung (Spielwert)"),
            ("Mk44", "DA_Weapon_Autocannon30", "Mk 44 Bushmaster II 30 mm (Hitfist-30P)", "30", "", "1080", "200", "", "60", "", "", "Durchschlag Schaetzung")],
}
# Flugabwehrflugkoerper wie Kapitel NV: (Kennung, Staat, Typ, Bezeichnung, Notiz, wirksam m, max m, m/s)
M, S = "DA_Weapon_Manpads", "DA_Weapon_SAM"
AD_WEAPONS = [
    ("DA_Weapon_UKR_Igla", "UKR", M, "9K38 Igla", "Reichweite 5,2 km", 4500, 5200, 600),
    ("DA_Weapon_UKR_9M37", "UKR", S, "9M37M (Strela-10M)", "Reichweite 5 km", 4500, 5000, 520),
    ("DA_Weapon_UKR_9M33", "UKR", S, "9M33M3 (Osa-AKM)", "Reichweite 10 km", 9000, 10000, 500),
    ("DA_Weapon_UKR_9M38M1", "UKR", S, "9M38M1 (Buk-M1)", "Reichweite 32-35 km", 30000, 35000, 850),
    ("DA_Weapon_UKR_IRISTSL", "UKR", S, "IRIS-T SL (aus deutscher Lieferung 2022)", "Reichweite 40 km", 35000, 40000, 1000),
    ("DA_Weapon_UKR_5V55", "UKR", S, "5V55R (S-300PS)", "Reichweite 75-90 km", 75000, 90000, 1700),
    ("DA_Weapon_POL_Piorun", "POL", M, "Piorun", "Reichweite 6,5 km", 5500, 6500, 650),
    ("DA_Weapon_POL_9M33", "POL", S, "9M33M3 (Osa-AKM-P1 Zadlo)", "Reichweite 10 km", 9000, 10000, 500),
    ("DA_Weapon_POL_3M9", "POL", S, "3M9 (2K12 Kub)", "Reichweite 22 km", 20000, 22000, 600),
    ("DA_Weapon_POL_5V27", "POL", S, "5W27D (S-125 Newa-SC)", "Reichweite 25 km", 22000, 25000, 900),
    ("DA_Weapon_POL_PAC3", "POL", S, "PAC-3 MSE (Wisla)", "Reichweite rund 60 km; Abwehr ballistischer Ziele nicht nachgebildet", 50000, 60000, 1500),
]
MANPADS = {"UKR": "DA_Weapon_UKR_Igla", "POL": "DA_Weapon_POL_Piorun"}

SOLDIERS = {
    "UKR": ["KomandyrViddilennia:Komandyr viddilennia", "Strilets:Strilets", "Kulemetnyk:Kulemetnyk (PKM)", "Hranatometnyk:Hranatometnyk (RPG-7)",
            "Vodii:Vodii", "MekhanikVodii:Mekhanik-vodii", "Radyst:Radyst", "BoiovyiMedyk:Boiovyi medyk",
            "Saper:Saper", "Remontnyk:Remontnyk", "Snaiper:Snaiper",
            "Hranatometnykpidstvolnyi:Strilets z pidstvolnym hranatometom", "NavidnykMinometa:Navidnyk minometa", "ZariadzhaiuchyiMinometa:Zariadzhaiuchyi minometa",
            "Harmatnyk:Harmatnyk", "OperatorPTRK:Operator PTRK (Stuhna-P)", "ZenitnykPZRK:Zenitnyk PZRK (Igla)",
            "AvianavidnykNPA:Avianavidnyk", "PilotVertolota:Pilot vertolota", "Lotchyk:Lotchyk",
            "OperatorProtydron:Operator protydronovoi borotby", "OperatorREB:Operator REB"],
    "POL": ["DowodcaDruzyny:Dowodca druzyny", "Strzelec:Strzelec", "CelowniczyKM:Celowniczy km (UKM-2000P)", "Granatnik:Granatnik (RPG-7)",
            "Kierowca:Kierowca", "KierowcaMechanik:Kierowca-mechanik", "Radiooperator:Radiooperator", "Ratownik:Ratownik medyczny",
            "Saper:Saper", "Mechanik:Mechanik", "StrzelecWyborowy:Strzelec wyborowy",
            "Grenadier:Strzelec-grenadier (GPBO-40)", "CelowniczyMozdzierza:Celowniczy mozdzierza", "AmunicyjnyMozdzierza:Amunicyjny mozdzierza",
            "Kanonier:Kanonier", "OperatorPPK:Operator PPK (Spike)", "OperatorPPZR:Operator PPZR (Piorun)",
            "JTAC:Nawigator naprowadzania (JTAC)", "PilotSmiglowca:Pilot smiglowca", "Pilot:Pilot",
            "OperatorAntydron:Operator antydronowy", "OperatorWRE:Operator WRE"],
}

F, Sq, P, C, B, R, BR = "Fireteam", "Squad", "Platoon", "Company", "Battalion", "Regiment", "Brigade"
e = nd.e
BRANCHES = {
    "UKR": [("Army", "Armor", "Panzertruppen (T-64BV)", "Tankovi viiska", e(P, C, B, BR), 10, "Kampftruppen"),
            ("Army", "Mechanized", "Mechanisierte Truppen (BMP-2)", "Mekhanizovani viiska", e(Sq, P, C, B, BR), 20, "Kampftruppen"),
            ("Army", "Infantry", "Motorisierte Infanterie (BTR-4E)", "Motopikhota", e(F, Sq, P, C, B, BR), 30, "Kampftruppen"),
            ("Army", "Airborne", "Luftsturmtruppen (DShV)", "Desantno-shturmovi viiska", e(Sq, P, C, B, BR), 35, "Kampftruppen"),
            ("Army", "Artillery", "Raketentruppen und Artillerie", "RViA", e(F, Sq, P, C, B, BR), 40, "Kampfunterstuetzer"),
            ("Army", "Recon", "Aufklaerung", "Rozvidka", e(F, Sq, P, C, B), 45, "Kampfunterstuetzer"),
            ("Army", "Engineer", "Pioniere", "Inzhenerni viiska", e(F, Sq, P, C, B), 60, "Kampfunterstuetzer"),
            ("Army", "AirDefense", "Truppenluftabwehr (Strela-10 / Osa / Buk)", "PPO SV", e(F, Sq, P, C, B), 70, "Kampfunterstuetzer"),
            ("Army", "Aviation", "Heeresflieger (Mi-24 / Mi-8)", "Armiiska aviatsiia", e(F, Sq, P, C), 75, "Kampfunterstuetzer"),
            ("Army", "Signals", "Fernmelder", "Viiska zviazku", e(P, C), 90, "Fuehrungsunterstuetzer"),
            ("Army", "Command", "Stab", "Shtab", e(P, C), 100, "Fuehrungsunterstuetzer"),
            ("Army", "Logistics", "Logistik", "Lohistyka", e(F, Sq, P, C, B), 110, "Basis"),
            ("Army", "Maintenance", "Instandsetzung", "Remont", e(F, Sq, P, C), 120, "Basis"),
            ("Army", "Medical", "Sanitaetsdienst", "Medychna sluzhba", e(F, Sq, P, C), 130, "Basis"),
            ("Army", "SpecialForces", "Spezialkraefte (SSO)", "Syly spetsialnykh operatsii", e(F, Sq, P, C), 140, "Spezialkraefte"),
            ("Army", "CBRN", "ABC-Abwehr (RKhBZ)", "RKhBZ", e(F, Sq, P, C), 150, "sonstige"),
            ("Army", "PsyOps", "Info-Operationen (PLATZHALTER)", "Informatsiino-psykholohichni operatsii", e(F, Sq, P), 160, "sonstige"),
            ("Army", "ElectronicWarfare", "Elektronische Kampffuehrung (PLATZHALTER)", "REB", e(F, Sq, P), 170, "sonstige"),
            ("Navy", "MarineInfantry", "Marineinfanterie", "Morska pikhota", e(F, Sq, P, C, B, BR), 10, "Infanterie"),
            ("AirForce", "AirForceAirDefense", "Flugabwehrraketen (S-300PS / Buk-M1)", "Zenitni raketni viiska", e(F, P, C, B), 10, "Flugabwehr"),
            ("AirForce", "Fighter", "Kampfflugzeuge (Su-27 / MiG-29)", "Vynyshuvalna aviatsiia", e(F, Sq, C), 30, "Kampfflugzeuge"),
            ("AirForce", "Bomber", "Frontbomber (Su-24M)", "Bombarduvalna aviatsiia", e(F, Sq, C), 40, "Bomber"),
            ("AirForce", "GroundAttack", "Erdkampf (Su-25)", "Shturmova aviatsiia", e(F, Sq, C), 50, "Erdkampfflugzeuge")],
    "POL": [("Army", "Armor", "Panzertruppe (Leopard 2PL / PT-91)", "Wojska pancerne", e(P, C, B, BR), 10, "Kampftruppen"),
            ("Army", "Mechanized", "Mechanisierte Infanterie (BWP-1)", "Wojska zmechanizowane", e(Sq, P, C, B, BR), 20, "Kampftruppen"),
            ("Army", "Infantry", "Infanterie (KTO Rosomak)", "Piechota zmotoryzowana", e(F, Sq, P, C, B, BR), 30, "Kampftruppen"),
            ("Army", "Airborne", "Luftlande (6. Luftlandebrigade)", "Wojska powietrznodesantowe", e(Sq, P, C, B, BR), 35, "Kampftruppen"),
            ("Army", "Artillery", "Raketentruppen und Artillerie (Krab / Homar)", "Wojska rakietowe i artyleria", e(F, Sq, P, C, B, R), 40, "Kampfunterstuetzer"),
            ("Army", "Recon", "Aufklaerung", "Rozpoznanie", e(F, Sq, P, C, B, R), 45, "Kampfunterstuetzer"),
            ("Army", "Engineer", "Pioniere", "Wojska inzynieryjne", e(F, Sq, P, C, B, R), 60, "Kampfunterstuetzer"),
            ("Army", "AirDefense", "Flugabwehr (Poprad / Osa / Kub)", "Wojska obrony przeciwlotniczej", e(F, Sq, P, C, B, R), 70, "Kampfunterstuetzer"),
            ("Army", "Aviation", "Heeresflieger (Mi-24 / W-3 Sokol)", "Lotnictwo Wojsk Ladowych", e(F, Sq, P, C), 75, "Kampfunterstuetzer"),
            ("Army", "Signals", "Fernmelder", "Wojska lacznosci", e(P, C), 90, "Fuehrungsunterstuetzer"),
            ("Army", "Command", "Stab", "Dowodztwo", e(P, C), 100, "Fuehrungsunterstuetzer"),
            ("Army", "Logistics", "Logistik", "Logistyka", e(F, Sq, P, C, B, R), 110, "Basis"),
            ("Army", "Maintenance", "Instandsetzung", "Remont", e(F, Sq, P, C), 120, "Basis"),
            ("Army", "Medical", "Sanitaetsdienst", "Sluzba medyczna", e(F, Sq, P, C), 130, "Basis"),
            ("Army", "SpecialForces", "Spezialkraefte (GROM / JWK)", "Wojska specjalne", e(F, Sq, P, C), 140, "Spezialkraefte"),
            ("Army", "CBRN", "ABC-Abwehr", "Obrona przed bronia masowego razenia", e(F, Sq, P, C), 150, "sonstige"),
            ("Army", "PsyOps", "Info-Operationen (PLATZHALTER)", "Operacje psychologiczne", e(F, Sq, P), 160, "sonstige"),
            ("Army", "ElectronicWarfare", "Elektronische Kampffuehrung (PLATZHALTER)", "Walka elektroniczna", e(F, Sq, P), 170, "sonstige"),
            ("Navy", "Frigate", "Fregatten (Gen. K. Pulaski)", "Fregaty", e(F), 30, "Schiffe"),
            ("Navy", "Flotilla", "Flottille", "Flotylla", e(R), 40, "Strukturen"),
            ("AirForce", "AirForceAirDefense", "Flugabwehrraketen (Wisla / Newa-SC)", "Wojska rakietowe OP", e(F, P, C, B), 10, "Flugabwehr"),
            ("AirForce", "Fighter", "Kampfflugzeuge (F-16C / MiG-29)", "Lotnictwo mysliwskie", e(F, Sq, C), 30, "Kampfflugzeuge"),
            ("AirForce", "GroundAttack", "Jagdbomber (Su-22M4)", "Lotnictwo mysliwsko-bombowe", e(F, Sq, C), 50, "Erdkampfflugzeuge")],
}

# ------------------------------------------------------------------ Fahrzeuge
V, mdl = nd.veh, nd.mdl


def arm(*ar):
    # None: Panzerung von der Vorlage erben (wie BM-21 RUS)
    return nd.armor(*ar) if ar and ar[0] is not None else {}


def veh(code, key, template, name, file, data, model, style, note=""):
    for k in ("length_m", "width_m", "height_m"):  # Abmessungen der Simulation = Modellmasse (wie Kapitel NV)
        data.setdefault(k, round(model[k], 2))
    v = V("DA_Vehicle_{}_{}".format(code, key), template, name, file, data, model, style, "; ".join(filter(None, [note, MARK])))
    v["src"] = v["model_src"] = MEMORY
    return v


def land(code, key, template, name, t, hp, kmh, km, ar, model, style, note="", **extra):
    return veh(code, key, template, name, "vehicles",
               dict(mass_t=t, power_hp=hp, speed_road_kmh=kmh, range_km=km, gradient_pct=60, **arm(*ar), **extra), model, style, note)


def air(code, key, template, name, t, kmh, km, model, style, note="", **extra):
    return veh(code, key, template, name, "aircraft", dict(mass_t=t, speed_max_kmh=kmh, range_km=km, **extra), model, style, note)


W, T = "wheeled", "tracked"
TANK, IFV, APC, REC, HMV = "DA_Vehicle_Tank", "DA_Vehicle_IFV", "DA_Vehicle_APC", "DA_Vehicle_Recon", "DA_Vehicle_Humvee"
SPG, MLRS, TRK, SUP, FUEL, AMB, RCV = ("DA_Vehicle_SPG", "DA_Vehicle_MLRS", "DA_Vehicle_Truck", "DA_Vehicle_SupplyTruck",
                                      "DA_Vehicle_FuelTruck", "DA_Vehicle_Ambulance", "DA_Vehicle_Recovery")
AAG, SAML, SAMC = "DA_Vehicle_AAGun", "DA_Vehicle_SAMLauncher", "DA_Vehicle_SAMCommand"
MORT, ATGM, FG, JP, SF = ("DA_Vehicle_MortarCarrier", "DA_Vehicle_ATGMCarrier", "DA_Vehicle_FieldGun", "DA_Vehicle_Jeep",
                          "DA_Vehicle_SpecialForces")
CT, CM, SC, EWT, UAV = "DA_Vehicle_CommandTruck", "DA_Vehicle_CommsMast", "DA_Vehicle_Satcom", "DA_Vehicle_EW", "DA_Vehicle_SmallUAV"
BL, ET, MC, ETR, RT, WS = ("DA_Vehicle_BridgeLayer", "DA_Vehicle_EngineerTank", "DA_Vehicle_MineClearer", "DA_Vehicle_EngineerTruck",
                           "DA_Vehicle_RadarTruck", "DA_Vehicle_Workshop")
TW = "Waffe von der Vorlage"
# Lkw-Fahrgestell je Staat fuer Aufbauten: (Bezeichnung, t, PS, km/h, km, Formwerte, L, B, H)
CHASSIS = {
    "UKR": ("KrAZ-6322", 11.6, 330, 80, 1000, dict(wheel_r=0.66, axles=(3.20, -1.40, -2.80), cab=2.2, cab_h=3.0), 9.00, 2.50, 3.20),
    "POL": ("Jelcz 662D", 14.0, 440, 85, 800, dict(wheel_r=0.62, axles=(3.10, -1.50, -3.00), cab=2.1, cab_h=3.0), 8.90, 2.55, 3.40),
}


def body(code, key, template, name, module, note=""):
    """Aufbau auf dem nationalen Lkw (Fuehrung, Fernmelde, EloKa, Pionier, Ortung, Werkstatt, Versorgung)."""
    ch, t, hp, kmh, km, form, l, w, h = CHASSIS[code]
    return land(code, key, template, name, t, hp, kmh, km, (0, 0, 0, 0), mdl(W, l, w, h, 3, 0, 0.0, 0, "none"),
                (module, template, dict(form)), "Fahrgestell " + ch + "; Aufbau gattungstypisch" + ("; " + note if note else ""))


VEHICLE_ROWS = {
    "UKR": [
        land("UKR", "T64BV", TANK, "T-64BV", 42.4, 700, 60, 500, (550, 180, 70, 50), mdl(T, 7.40, 3.42, 2.17, 0, 6, 6.00, 125, "large"),
             ("bv", "DA_Vehicle_RUS_T72B3M", {}), "Hauptkampfpanzer der ukrainischen Panzerbrigaden 2022; Kontakt-1",
             thermal=0, main_weapon="DA_Weapon_UKR_KBA3"),
        land("UKR", "BMP2", IFV, "BMP-2", 14.0, 300, 65, 600, (23, 15, 10, 8), mdl(T, 6.72, 3.15, 2.45, 0, 6, 2.40, 30, "small"),
             ("bv", "DA_Vehicle_RUS_BMP3", {}), "Konkurs-Werfer nicht nachgebildet", main_weapon="DA_Weapon_UKR_2A42"),
        land("UKR", "BTR4E", APC, "BTR-4E Bucephalus", 21.0, 500, 110, 690, (30, 20, 15, 10), mdl(W, 7.76, 2.93, 2.86, 4, 0, 2.20, 30, "station"),
             ("bv", "DA_Vehicle_RUS_BTR82A", {}), "Waffenstation BM-7 Parus (30 mm) - " + TW),
        land("UKR", "BRDM2", REC, "BRDM-2 (UKR)", 7.0, 140, 95, 750, (10, 7, 7, 5), mdl(W, 5.75, 2.35, 2.31, 2, 0, 1.35, 14.5, "small"),
             ("bv5", "DA_Vehicle_RUS_BRDM2", {})),
        land("UKR", "Kozak2", HMV, "Kozak-2M1", 11.5, 250, 120, 600, (15, 10, 8, 6), mdl(W, 5.60, 2.50, 2.50, 2, 0, 0.0, 0, "station"),
             ("bv3", "DA_Vehicle_USA_M1151", dict(roof=2.10, hood=1.80, belt=1.40)), "geschuetztes Radfahrzeug (Praktika); " + TW),
        land("UKR", "2S3", SPG, "2S3M Akatsiya 152 mm", 27.5, 520, 60, 500, (15, 15, 10, 10), mdl(T, 7.77, 3.25, 3.05, 0, 6, 5.40, 152, "large"),
             ("bv", "DA_Vehicle_RUS_2S19M2", {})),
        land("UKR", "BM21", MLRS, "BM-21 Grad (UKR)", 13.7, 180, 75, 405, (None,), mdl(W, 7.35, 2.40, 3.09, 3, 0, 0.0, 0, "none"),
             ("bv3", "DA_Vehicle_RUS_BM21", {})),
        land("UKR", "KrAZ6322", TRK, "KrAZ-6322", 11.6, 330, 80, 1000, (0, 0, 0, 0), mdl(W, 9.00, 2.50, 3.20, 3, 0, 0.0, 0, "none"),
             ("bv3", "DA_Vehicle_RUS_KamAZ5350", {})),
        land("UKR", "KrAZVers", SUP, "KrAZ-6322 Versorgung", 11.6, 330, 80, 1000, (0, 0, 0, 0), mdl(W, 9.00, 2.50, 3.20, 3, 0, 0.0, 0, "none"),
             ("bv7", "DA_Vehicle_RUS_Ural4320", {})),
        land("UKR", "KrAZTank", FUEL, "KrAZ-6322 Tankwagen", 12.5, 330, 80, 1000, (0, 0, 0, 0), mdl(W, 9.00, 2.50, 3.20, 3, 0, 0.0, 0, "none"),
             ("bv7", "DA_Vehicle_RUS_ATZ5", {})),
        land("UKR", "BogdanSan", AMB, "Bogdan 2251 Sanitaet", 3.0, 120, 110, 600, (0, 0, 0, 0), mdl(W, 4.60, 2.00, 2.30, 2, 0, 0.0, 0, "none"),
             ("bv7", "DA_Vehicle_RUS_UAZ452A", {})),
        land("UKR", "BREM64", RCV, "BREM-64 Bergepanzer", 38.0, 700, 60, 500, (100, 60, 40, 20), mdl(T, 6.80, 3.42, 2.40, 0, 6, 0.0, 0, "none"),
             ("bv7", "DA_Vehicle_RUS_BREM1", {})),
        land("UKR", "BTR3M2", MORT, "BTR-3M2 Moerser 120 mm", 16.5, 326, 85, 600, (20, 12, 10, 8), mdl(W, 7.65, 2.90, 2.70, 4, 0, 1.6, 120, "station"),
             ("bv", "DA_Vehicle_RUS_BTR82A", {}), "Moerser verdeckt im Kampfraum; " + TW),
        land("UKR", "StugnaNovator", ATGM, "Novator mit Stuhna-P", 13.0, 300, 110, 700, (15, 10, 8, 6), mdl(W, 6.20, 2.50, 2.60, 2, 0, 0.0, 0, "station"),
             ("bv3", "DA_Vehicle_USA_M1151", dict(roof=2.20, hood=1.80, belt=1.40)), TW + " (real Stuhna-P aus der Ukraine)"),
        land("UKR", "D30", FG, "D-30 (2A18) 122 mm", 3.2, 0, 0, 0, (5, 5, 5, 0), mdl(W, 5.40, 1.95, 1.66, 1, 0, 4.90, 122, "none"),
             ("bg2", FG, {}), TW),
        land("UKR", "UAZ469", JP, "UAZ-469 (UKR)", 2.3, 75, 100, 650, (0, 0, 0, 0), mdl(W, 4.03, 1.79, 2.05, 2, 0, 0.0, 0, "station"),
             ("bg", JP, {"roof": 1.65}), TW),
        land("UKR", "HiluxSSO", SF, "Toyota Hilux (Spezialkraefte)", 2.8, 150, 160, 800, (0, 0, 0, 0), mdl(W, 5.33, 1.86, 1.82, 2, 0, 0.0, 0, "station"),
             ("bg2", SF, dict(roof=1.47, hood=1.25, belt=0.92)), TW),
        # Flugabwehr (wie Kapitel NV)
        land("UKR", "Strela10", AAG, "9K35M Strela-10M", 12.3, 240, 61, 500, (10, 7, 7, 5), mdl(T, 6.60, 2.85, 2.40, 0, 6, 1.50, 30, "station"),
             ("bv5", "DA_Vehicle_RUS_BRM3K", {}), "MT-LB-Fahrgestell; Entfernungsmesser als kleines Radar (Vorlage)", thermal=1,
             main_weapon="DA_Weapon_UKR_9M37", radar_range_m=8000),
        land("UKR", "OsaAKM", AAG, "9K33M3 Osa-AKM", 17.5, 300, 80, 500, (10, 7, 7, 5), mdl(W, 9.14, 2.80, 4.20, 3, 0, 1.50, 30, "station"),
             ("bv", "DA_Vehicle_RUS_BTR82A", {}), "schwimmfaehiges 6x6-Fahrgestell mit Such- und Feuerleitradar", thermal=1,
             main_weapon="DA_Weapon_UKR_9M33", radar_range_m=30000),
        land("UKR", "Gepard", AAG, "Flakpanzer Gepard (aus deutscher Lieferung 2022)", 47.5, 830, 65, 550, (40, 25, 20, 10),
             mdl(T, 7.68, 3.71, 3.30, 0, 7, 3.00, 35, "large"), ("bv3", "DA_Vehicle_DEU_Gepard1A2", {}), "Kanonen 35 mm von der Vorlage",
             thermal=1, radar_range_m=15000),
        land("UKR", "BukM1", AAG, "Buk-M1 Selbstfahrlafette 9A310M1", 32.4, 710, 65, 500, (15, 10, 10, 6), mdl(T, 9.30, 3.25, 3.80, 0, 6, 1.50, 30, "station"),
             ("bv3", "DA_Vehicle_RUS_2S6M1", {}), "Startfahrzeug mit eigenem Feuerleitradar", thermal=1,
             main_weapon="DA_Weapon_UKR_9M38M1", radar_range_m=40000),
        land("UKR", "IRIST_SLM", SAML, "IRIS-T SLM Startgeraet (aus deutscher Lieferung 2022)", 26.0, 440, 90, 700, (0, 0, 0, 0),
             mdl(W, 9.80, 2.55, 3.80, 4, 0, 0.0, 0, "station"), ("bg2", "DA_Vehicle_DEU_IRIST_SLM", {}),
             main_weapon="DA_Weapon_UKR_IRISTSL"),
        land("UKR", "S300PS", SAML, "S-300PS Startgeraet 5P85S", 40.0, 525, 60, 650, (0, 0, 0, 0), mdl(W, 13.00, 3.10, 4.00, 3, 0, 0.0, 0, "station"),
             ("bg2", "DA_Vehicle_DEU_Patriot", {}), "4 Behaelter auf MAZ-543", main_weapon="DA_Weapon_UKR_5V55"),
        land("UKR", "Kupol", SAMC, "Suchradar 9S18M1 Kupol (Buk-M1)", 35.0, 710, 65, 500, (10, 8, 8, 5), mdl(W, 9.60, 3.00, 3.80, 4, 0, 0.0, 0, "none"),
             ("bg2", SAMC, {}), "Gefechtsstand 9S470 zusammengefasst; Modell auf Radfahrgestell (real Kette)", radar_range_m=120000),
        land("UKR", "30N6", SAMC, "Feuerleitradar 30N6 mit Gefechtsstand (S-300PS)", 30.0, 525, 60, 650, (0, 0, 0, 0),
             mdl(W, 12.00, 3.10, 4.00, 4, 0, 0.0, 0, "none"), ("bg2", SAMC, {}), radar_range_m=150000),
        land("UKR", "TRML4D", SAMC, "Radar TRML-4D (IRIS-T SLM, aus deutscher Lieferung 2022)", 20.0, 440, 90, 800, (0, 0, 0, 0),
             mdl(W, 9.00, 2.55, 3.80, 3, 0, 0.0, 0, "none"), ("bg2", SAMC, {}), radar_range_m=250000),
        # Fuehrung, Fernmelde, EloKa, Pioniere, Ortung, Werkstatt (wie Kapitel NV)
        body("UKR", "KShM", CT, "KrAZ Gefechtsstand (KShM)", "bg"),
        body("UKR", "Richtfunk", CM, "KrAZ Richtfunkstation", "bg2"),
        body("UKR", "Satcom", SC, "KrAZ Satellitenstation", "bg2", "2022 ueberwiegend Starlink-Endgeraete (nicht nachgebildet)"),
        body("UKR", "Bukovel", EWT, "Bukovel-AD EloKa (KrAZ)", "bg2", "Drohnenabwehr-EloKa aus der Ukraine"),
        body("UKR", "PiLkw", ETR, "KrAZ Pionier-Lkw", "bg2"),
        body("UKR", "Zoopark1", RT, "1L219 Zoopark-1 (UKR)", "bg2", "real auf MT-LBu (Ketten), hier Lkw-Familie"),
        body("UKR", "Werkstatt", WS, "KrAZ Werkstattwagen", "bg2"),
        land("UKR", "MTU20", BL, "MTU-20 Brueckenleger", 37.0, 580, 50, 500, (60, 40, 30, 15), mdl(T, 11.60, 3.74, 3.40, 0, 6, 0.0, 0, "none"),
             ("bg2", BL, {})),
        land("UKR", "IMR2", ET, "IMR-2 Pionierpanzer", 44.5, 840, 60, 500, (100, 60, 40, 20), mdl(T, 8.55, 3.74, 3.68, 0, 6, 0.0, 0, "none"),
             ("bg2", ET, {})),
        land("UKR", "T64KMT", MC, "T-64 mit Minenraeumpflug KMT-6", 42.0, 700, 60, 500, (300, 80, 40, 20), mdl(T, 8.00, 3.74, 2.20, 0, 6, 0.0, 0, "none"),
             ("bg2", MC, {})),
        air("UKR", "Leleka100", UAV, "Leleka-100", 0.0055, 120, 45, mdl("plane", 1.20, 2.00, 0.30, 0, 0, 0.0, 0, "none"),
            ("bn", "DA_Vehicle_ReconUAV", dict(root_chord=0.24, tip_chord=0.14, radius=0.05))),
        # Luftfahrzeuge
        air("UKR", "Mi24P", "DA_Vehicle_AttackHeli", "Mi-24P", 8.5, 320, 450, mdl("heli", 17.50, 6.50, 6.50, 0, 0, 1.50, 30, "none"),
            ("bv", "DA_Vehicle_RUS_Ka52", {}), "Modell nach der Familie Kampfhubschrauber (Ka-52); Koaxialrotor statt Heckrotor", thermal=0),
        air("UKR", "Mi8MTV", "DA_Vehicle_TransportHeli", "Mi-8MTV-2", 7.5, 250, 500, mdl("heli", 18.20, 4.66, 4.80, 0, 0, 0.0, 0, "none"),
            ("bv3", "DA_Vehicle_RUS_Mi8AMTSh", {})),
        air("UKR", "Su27", "DA_Vehicle_Fighter", "Su-27S", 16.4, 2500, 1340, mdl("plane", 21.90, 14.70, 5.93, 0, 0, 0.0, 0, "none"),
            ("bv9", "DA_Vehicle_RUS_Su35S", {}), "Reichweite = Einsatzradius"),
        air("UKR", "Su25", "DA_Vehicle_CAS", "Su-25M1", 9.5, 950, 750, mdl("plane", 15.50, 14.40, 4.80, 0, 0, 0.0, 0, "none"),
            ("bv9", "DA_Vehicle_RUS_Su25SM", {})),
        air("UKR", "Su24M", "DA_Vehicle_TacticalBomber", "Su-24M", 22.3, 1550, 615, mdl("plane", 22.70, 17.60, 6.19, 0, 0, 0.0, 0, "none"),
            ("bv9", "DA_Vehicle_RUS_Su34", {}), "Schwenkfluegel nicht nachgebildet (Modell der Su-34-Familie)"),
    ],
    "POL": [
        land("POL", "Leopard2PL", TANK, "Leopard 2PL", 59.0, 1500, 68, 450, (650, 250, 100, 80), mdl(T, 7.70, 3.75, 3.00, 0, 7, 5.30, 120, "large"),
             ("bv", "DA_Vehicle_DEU_Leopard2A7", {}), "modernisierter Leopard 2A4", thermal=1, main_weapon="DA_Weapon_POL_Rh120L44"),
        land("POL", "PT91", TANK, "PT-91 Twardy", 45.3, 850, 60, 650, (550, 180, 70, 50), mdl(T, 6.95, 3.59, 2.19, 0, 6, 6.00, 125, "large"),
             ("bv", "DA_Vehicle_RUS_T72B3M", {}), "polnische Weiterentwicklung des T-72M1; ERAWA", thermal=0, main_weapon="DA_Weapon_POL_2A46MS"),
        land("POL", "BWP1", IFV, "BWP-1", 13.3, 300, 65, 550, (20, 15, 10, 6), mdl(T, 6.74, 2.94, 2.15, 0, 6, 1.20, 73, "small"),
             ("bv", "DA_Vehicle_RUS_BMP3", {}), "Kanone 2A28 73 mm nicht nachgebildet - " + TW),
        land("POL", "Rosomak", APC, "KTO Rosomak (Hitfist-30P)", 22.0, 490, 100, 800, (30, 20, 15, 10), mdl(W, 7.70, 2.80, 2.90, 4, 0, 2.40, 30, "small"),
             ("bv", "DA_Vehicle_USA_M1126", dict(station="turret", turret_x=0.3)), "Lizenzbau der Patria AMV; Modell nach der 8x8-Familie", main_weapon="DA_Weapon_POL_Mk44"),
        land("POL", "BRDM2R5", REC, "BRDM-2 R5 (PL)", 7.2, 140, 95, 750, (10, 7, 7, 5), mdl(W, 5.75, 2.35, 2.31, 2, 0, 1.35, 14.5, "small"),
             ("bv5", "DA_Vehicle_RUS_BRDM2", {})),
        land("POL", "HMMWV", HMV, "HMMWV M1043A2 (WP)", 4.0, 190, 105, 440, (8, 8, 6, 4), mdl(W, 4.95, 2.20, 1.90, 2, 0, 0.0, 0, "station"),
             ("bv3", "DA_Vehicle_USA_M1151", dict(roof=1.53, hood=1.38, belt=1.02)), TW),
        land("POL", "Krab", SPG, "AHS Krab 155 mm", 48.0, 1000, 60, 400, (20, 15, 10, 10), mdl(T, 7.10, 3.40, 3.10, 0, 7, 8.06, 155, "large"),
             ("bv", "DA_Vehicle_DEU_PzH2000", {}), "Fahrgestell aus Polen, Turm nach AS90"),
        land("POL", "Langusta", MLRS, "WR-40 Langusta", 17.0, 330, 85, 500, (None,), mdl(W, 7.50, 2.50, 3.00, 3, 0, 0.0, 0, "none"),
             ("bv3", "DA_Vehicle_RUS_BM21", {}), "122 mm auf Jelcz; Homar-A/K erst ab 2023"),
        land("POL", "Jelcz662", TRK, "Jelcz 662D.43", 14.0, 440, 85, 800, (0, 0, 0, 0), mdl(W, 8.90, 2.55, 3.40, 3, 0, 0.0, 0, "none"),
             ("bv3", "DA_Vehicle_DEU_HX58", {})),
        land("POL", "JelczVers", SUP, "Jelcz 662D Versorgung", 14.0, 440, 85, 800, (0, 0, 0, 0), mdl(W, 8.90, 2.55, 3.40, 3, 0, 0.0, 0, "none"),
             ("bv7", "DA_Vehicle_RUS_Ural4320", {})),
        land("POL", "JelczTank", FUEL, "Jelcz 662D Tankwagen", 15.0, 440, 85, 800, (0, 0, 0, 0), mdl(W, 8.90, 2.55, 3.40, 3, 0, 0.0, 0, "none"),
             ("bv7", "DA_Vehicle_RUS_ATZ5", {})),
        land("POL", "RosomakSan", AMB, "KTO Rosomak-M (Sanitaet)", 22.0, 490, 100, 800, (30, 20, 15, 10), mdl(W, 7.70, 2.80, 2.50, 4, 0, 0.0, 0, "none"),
             ("bv", "DA_Vehicle_USA_M1126", {})),
        land("POL", "WZT3M", RCV, "WZT-3M Bergepanzer", 42.0, 850, 60, 500, (100, 60, 40, 20), mdl(T, 6.90, 3.46, 2.50, 0, 6, 0.0, 0, "none"),
             ("bv7", "DA_Vehicle_RUS_BREM1", {})),
        land("POL", "RakM120", MORT, "M120K Rak 120 mm (Rosomak)", 23.0, 490, 100, 800, (30, 20, 15, 10), mdl(W, 7.70, 2.80, 2.70, 4, 0, 3.00, 120, "small"),
             ("bv", "DA_Vehicle_USA_M1126", {}), "Moerserturm; " + TW),
        land("POL", "HMMWVSpike", ATGM, "HMMWV mit Spike-LR (WP)", 4.2, 190, 105, 440, (8, 8, 6, 4), mdl(W, 4.95, 2.20, 2.20, 2, 0, 0.0, 0, "station"),
             ("bv3", "DA_Vehicle_USA_M1151", {}), TW + " (real Spike-LR)"),
        land("POL", "D30", FG, "D-30 122 mm (Reserve)", 3.2, 0, 0, 0, (5, 5, 5, 0), mdl(W, 5.40, 1.95, 1.66, 1, 0, 4.90, 122, "none"),
             ("bg2", FG, {}), "Bestand 2022 unsicher (Gedaechtnis); " + TW),
        land("POL", "Honker", JP, "Honker 2000", 2.6, 116, 120, 600, (0, 0, 0, 0), mdl(W, 4.79, 1.87, 2.20, 2, 0, 0.0, 0, "station"),
             ("bg", JP, dict(roof=1.80, hood=1.50, belt=1.05)), TW),
        land("POL", "TurV", SF, "AMZ Tur V (Spezialkraefte)", 8.0, 300, 110, 600, (5, 5, 5, 0), mdl(W, 5.70, 2.40, 2.20, 2, 0, 0.0, 0, "station"),
             ("bg2", SF, dict(roof=1.80, hood=1.55, belt=1.10)), TW),
        # Flugabwehr
        land("POL", "Poprad", AAG, "Poprad (Piorun auf AMZ Zubr)", 9.0, 250, 100, 700, (10, 8, 6, 5), mdl(W, 6.20, 2.50, 3.00, 2, 0, 0.0, 0, "station"),
             ("bv3", "DA_Vehicle_USA_M1151", dict(roof=2.60, hood=2.00, belt=1.55)), "4 Piorun; Zielzuweisung real ueber Radar Sola - hier eigenes kleines Radar (Vorlage)", thermal=1,
             main_weapon="DA_Weapon_POL_Piorun", radar_range_m=10000),
        land("POL", "OsaP1", AAG, "Osa-AKM-P1 Zadlo", 17.5, 300, 80, 500, (10, 7, 7, 5), mdl(W, 9.14, 2.80, 4.20, 3, 0, 1.50, 30, "station"),
             ("bv", "DA_Vehicle_RUS_BTR82A", {}), "polnische Modernisierung der Osa-AKM", thermal=1,
             main_weapon="DA_Weapon_POL_9M33", radar_range_m=30000),
        land("POL", "Kub", AAG, "2K12 Kub Startfahrzeug 2P25", 19.5, 280, 45, 300, (15, 10, 10, 6), mdl(T, 7.39, 3.18, 3.60, 0, 6, 1.50, 30, "station"),
             ("bv3", "DA_Vehicle_RUS_2S6M1", {}), "Feuerleitradar 1S91 real eigenes Fahrzeug - hier im Startfahrzeug", thermal=0,
             main_weapon="DA_Weapon_POL_3M9", radar_range_m=60000),
        land("POL", "Biala", AAG, "ZSU-23-4MP Biala", 21.0, 280, 50, 450, (15, 10, 10, 6), mdl(T, 6.54, 3.13, 3.80, 0, 6, 2.00, 23, "small"),
             ("bv3", "DA_Vehicle_RUS_2S6M1", {}), "Kanonen 23 mm von der Vorlage; Grom-Werfer nicht nachgebildet", thermal=1, radar_range_m=20000),
        land("POL", "NewaSC", SAML, "S-125 Newa-SC Startgeraet (T-55)", 38.0, 580, 50, 400, (60, 40, 30, 15), mdl(T, 6.45, 3.27, 3.50, 0, 5, 1.50, 30, "station"),
             ("bv3", "DA_Vehicle_RUS_2S6M1", dict(roof_items=[("hatch", (-0.3, 0.45), 0.27)], roof_extra=0.10)), "polnische Modernisierung auf Kettenfahrgestell; Modell der Flugabwehrpanzer-Familie",
             main_weapon="DA_Weapon_POL_5V27"),
        land("POL", "WislaM903", SAML, "Wisla Startgeraet M903 (Patriot)", 30.0, 500, 85, 500, (0, 0, 0, 0), mdl(W, 10.50, 2.55, 3.90, 3, 0, 0.0, 0, "station"),
             ("bg2", "DA_Vehicle_DEU_Patriot", {}), "erste Batterie 2022 uebergeben", main_weapon="DA_Weapon_POL_PAC3"),
        land("POL", "Sola", SAMC, "Radar Sola (Poprad / Pilica)", 9.0, 250, 100, 700, (0, 0, 0, 0), mdl(W, 6.50, 2.50, 3.20, 2, 0, 0.0, 0, "none"),
             ("bg2", SAMC, {}), "3D-Radar aus Polen", radar_range_m=40000),
        land("POL", "LTAMDS", SAMC, "Radar AN/MPQ-65 mit Feuerleitstand (Wisla)", 30.0, 500, 85, 500, (0, 0, 0, 0),
             mdl(W, 10.00, 2.55, 3.60, 3, 0, 0.0, 0, "none"), ("bg2", SAMC, {}), "LTAMDS ab 2024 - 2022 MPQ-65", radar_range_m=150000),
        land("POL", "P18PL", SAMC, "Radar P-18PL (Newa-SC / Kub)", 25.0, 440, 85, 800, (0, 0, 0, 0), mdl(W, 9.00, 2.55, 3.80, 3, 0, 0.0, 0, "none"),
             ("bg2", SAMC, {}), "polnisches Suchradar auf Jelcz", radar_range_m=180000),
        # Fuehrung, Fernmelde, EloKa, Pioniere, Ortung, Werkstatt
        body("POL", "WD", CT, "Jelcz Gefechtsstand (Wozy dowodzenia)", "bg"),
        body("POL", "Radiolinia", CM, "Jelcz Richtfunkstation", "bg2"),
        body("POL", "Satcom", SC, "Jelcz Satellitenstation", "bg2"),
        body("POL", "Przebisnieg", EWT, "Przebisnieg EloKa (Jelcz)", "bg2", "Stoersystem aus Polen"),
        body("POL", "PiLkw", ETR, "Jelcz Pionier-Lkw", "bg2"),
        body("POL", "Liwiec", RT, "Liwiec Artillerieortungsradar (Jelcz)", "bg2"),
        body("POL", "Warsztat", WS, "Jelcz Werkstattwagen", "bg2"),
        land("POL", "Daglezja", BL, "MS-20 Daglezja Brueckenleger", 50.0, 440, 80, 800, (0, 0, 0, 0), mdl(T, 12.00, 3.74, 4.00, 0, 6, 0.0, 0, "none"),
             ("bg2", BL, {}), "Radfahrgestell Jelcz; Modell der Brueckenleger-Familie (Ketten)"),
        land("POL", "MID", ET, "MID Pionierpanzer (PT-91)", 45.0, 850, 60, 500, (100, 60, 40, 20), mdl(T, 8.00, 3.74, 3.20, 0, 6, 0.0, 0, "none"),
             ("bg2", ET, {})),
        land("POL", "PT91KMT", MC, "PT-91 mit Minenraeumpflug", 46.0, 850, 60, 500, (300, 80, 40, 20), mdl(T, 8.00, 3.74, 2.20, 0, 6, 0.0, 0, "none"),
             ("bg2", MC, {}), "Typenbezeichnung nicht belegt"),
        air("POL", "FlyEye", UAV, "FlyEye", 0.011, 90, 30, mdl("plane", 1.90, 3.60, 0.40, 0, 0, 0.0, 0, "none"),
            ("bn", "DA_Vehicle_ReconUAV", dict(root_chord=0.43, tip_chord=0.25, radius=0.08))),
        # Luftfahrzeuge und Schiffe
        air("POL", "Mi24V", "DA_Vehicle_AttackHeli", "Mi-24V", 8.5, 320, 450, mdl("heli", 17.50, 6.50, 6.50, 0, 0, 1.50, 12, "none"),
            ("bv", "DA_Vehicle_RUS_Ka52", {}), "Modell nach der Familie Kampfhubschrauber (Ka-52)"),
        air("POL", "W3Sokol", "DA_Vehicle_TransportHeli", "W-3WA Sokol", 3.9, 260, 750, mdl("heli", 14.20, 4.00, 4.20, 0, 0, 0.0, 0, "none"),
            ("bv3", "DA_Vehicle_USA_UH60M", {})),
        air("POL", "F16C", "DA_Vehicle_Fighter", "F-16C Block 52+ Jastrzab", 9.0, 2120, 550, mdl("plane", 15.06, 9.96, 4.88, 0, 0, 0.0, 0, "none"),
            ("bv9", "DA_Vehicle_USA_F16C", {}), "Reichweite = Einsatzradius"),
        air("POL", "Su22", "DA_Vehicle_CAS", "Su-22M4", 10.6, 1860, 600, mdl("plane", 19.00, 13.70, 5.13, 0, 0, 0.0, 0, "none"),
            ("bv9", "DA_Vehicle_RUS_Su25SM", {}), "Schwenkfluegel nicht nachgebildet (Modell der Su-25-Familie)"),
        veh("POL", "Pulaski", "DA_Vehicle_Frigate", "ORP Gen. K. Pulaski (Oliver Hazard Perry)", "ships",
            dict(mass_t=4100, speed_kn=29, range_km=8300, draft_m=6.7, crew_complement=200),
            mdl("ship", 138.0, 13.7, 25.0, 0, 0, 0.0, 0, "none"), ("bv8", "DA_Vehicle_USA_FFG62", {})),
    ],
}

# generischer Typ -> nationale Kennung (erstes Fahrzeug je Typ); dazu Rollen, die ein anderes Muster abdeckt
VEHICLES = {code: {} for code in NATIONS}
for _code, _rows in VEHICLE_ROWS.items():
    for _v in _rows:
        VEHICLES[_code].setdefault(_v["type"], _v["id"])
EXTRA_REPLACE = {
    "UKR": {"DA_Vehicle_Bomber": "DA_Vehicle_UKR_Su24M"},
}
for _code, _extra in EXTRA_REPLACE.items():
    VEHICLES[_code].update(_extra)

# ------------------------------------------------------------------ Flugabwehrgliederungen je System (Muster Kapitel NV)
# (id, Staat, allgemeine Vorlage, Bezeichnung, Kurzname, replace, Gattung oder "")
AD, LW = "MilSim.Branch.AirDefense", "MilSim.Branch.AirForceAirDefense"
AD_ORGS = [
    ("DA_Org_UKR_OsaTrp", "UKR", "DA_Org_AAGunCrew", "Flugabwehrfahrzeug Osa-AKM", "Osa", "DA_Vehicle_AAGun=DA_Vehicle_UKR_OsaAKM", AD),
    ("DA_Org_UKR_OsaZg", "UKR", "DA_Org_FlaZg", "Flugabwehrzug Osa-AKM", "FlaZg Osa", "DA_Org_AAGunCrew=DA_Org_UKR_OsaTrp", AD),
    ("DA_Org_UKR_OsaBttr", "UKR", "DA_Org_FlaRakBttr", "Flugabwehrraketenbatterie Osa-AKM", "FlaRakBttr Osa", "DA_Org_FlaZg=DA_Org_UKR_OsaZg", AD),
    ("DA_Org_UKR_GepardTrp", "UKR", "DA_Org_AAGunCrew", "Flakpanzer Gepard", "Gepard", "DA_Vehicle_AAGun=DA_Vehicle_UKR_Gepard", AD),
    ("DA_Org_UKR_GepardZg", "UKR", "DA_Org_FlaZg", "Flakzug Gepard", "FlakZg Gepard", "DA_Org_AAGunCrew=DA_Org_UKR_GepardTrp", AD),
    ("DA_Org_UKR_BukTrp", "UKR", "DA_Org_AAGunCrew", "Selbstfahrlafette Buk-M1", "SFL Buk", "DA_Vehicle_AAGun=DA_Vehicle_UKR_BukM1", AD),
    ("DA_Org_UKR_BukZg", "UKR", "DA_Org_FlaZg", "Startzug Buk-M1", "StZg Buk", "DA_Org_AAGunCrew=DA_Org_UKR_BukTrp", AD),
    ("DA_Org_UKR_BukBttr", "UKR", "DA_Org_FlaRakBttr", "Flugabwehrraketenbatterie Buk-M1", "FlaRakBttr Buk", "DA_Org_FlaZg=DA_Org_UKR_BukZg", AD),
    ("DA_Org_UKR_BukDiv", "UKR", "DA_Org_FlaBtl", "Flugabwehrraketenabteilung Buk-M1", "FlaRakAbt Buk",
     "DA_Org_FlaRakBttr=DA_Org_UKR_BukBttr", AD),
    ("DA_Org_UKR_IRISTFeLt", "UKR", "DA_Org_LwSAMCommandCrew", "Feuerleitung IRIS-T SLM (TRML-4D)", "FeLt IRIS-T",
     "DA_Vehicle_SAMCommand=DA_Vehicle_UKR_TRML4D", LW),
    ("DA_Org_UKR_IRISTStart", "UKR", "DA_Org_LwSAMLauncherCrew", "Startgeraet IRIS-T SLM", "Start IRIS-T",
     "DA_Vehicle_SAMLauncher=DA_Vehicle_UKR_IRIST_SLM", LW),
    ("DA_Org_UKR_IRISTFeEh", "UKR", "DA_Org_LwSAMSquadron", "Feuereinheit IRIS-T SLM", "FeEh IRIS-T",
     "DA_Org_LwSAMCommandCrew=DA_Org_UKR_IRISTFeLt;DA_Org_LwSAMLauncherCrew=DA_Org_UKR_IRISTStart", LW),
    ("DA_Org_UKR_S300FeLt", "UKR", "DA_Org_LwSAMCommandCrew", "Feuerleitradar 30N6 (S-300PS)", "FeLt S-300",
     "DA_Vehicle_SAMCommand=DA_Vehicle_UKR_30N6", LW),
    ("DA_Org_UKR_S300Start", "UKR", "DA_Org_LwSAMLauncherCrew", "Startgeraet S-300PS", "Start S-300",
     "DA_Vehicle_SAMLauncher=DA_Vehicle_UKR_S300PS", LW),
    ("DA_Org_UKR_S300Div", "UKR", "DA_Org_LwSAMSquadron", "Flugabwehrraketenabteilung S-300PS", "FlaRakAbt S-300",
     "DA_Org_LwSAMCommandCrew=DA_Org_UKR_S300FeLt;DA_Org_LwSAMLauncherCrew=DA_Org_UKR_S300Start", LW),
    ("DA_Org_UKR_S300Rgt", "UKR", "DA_Org_LwSAMBtl", "Flugabwehrraketenbrigade S-300PS (vereinfacht)", "FlaRakBrig S-300",
     "DA_Org_LwSAMCommandCrew=DA_Org_UKR_S300FeLt;DA_Org_LwSAMSquadron=DA_Org_UKR_S300Div", LW),
    ("DA_Org_POL_OsaTrp", "POL", "DA_Org_AAGunCrew", "Flugabwehrfahrzeug Osa-AKM-P1", "Osa", "DA_Vehicle_AAGun=DA_Vehicle_POL_OsaP1", AD),
    ("DA_Org_POL_OsaZg", "POL", "DA_Org_FlaZg", "Flugabwehrzug Osa-AKM-P1", "FlaZg Osa", "DA_Org_AAGunCrew=DA_Org_POL_OsaTrp", AD),
    ("DA_Org_POL_OsaBttr", "POL", "DA_Org_FlaRakBttr", "Flugabwehrraketenbatterie Osa-AKM-P1", "FlaRakBttr Osa", "DA_Org_FlaZg=DA_Org_POL_OsaZg", AD),
    ("DA_Org_POL_KubTrp", "POL", "DA_Org_AAGunCrew", "Startfahrzeug 2K12 Kub", "Kub", "DA_Vehicle_AAGun=DA_Vehicle_POL_Kub", AD),
    ("DA_Org_POL_KubZg", "POL", "DA_Org_FlaZg", "Startzug 2K12 Kub", "StZg Kub", "DA_Org_AAGunCrew=DA_Org_POL_KubTrp", AD),
    ("DA_Org_POL_KubBttr", "POL", "DA_Org_FlaRakBttr", "Flugabwehrraketenbatterie Kub", "FlaRakBttr Kub", "DA_Org_FlaZg=DA_Org_POL_KubZg", AD),
    ("DA_Org_POL_KubRgt", "POL", "DA_Org_FlaBtl", "Flugabwehrraketenregiment Kub (vereinfacht)", "FlaRakRgt Kub",
     "DA_Org_FlaRakBttr=DA_Org_POL_KubBttr", AD),
    ("DA_Org_POL_BialaTrp", "POL", "DA_Org_AAGunCrew", "Flakpanzer ZSU-23-4MP Biala", "Biala", "DA_Vehicle_AAGun=DA_Vehicle_POL_Biala", AD),
    ("DA_Org_POL_BialaZg", "POL", "DA_Org_FlaZg", "Flakzug Biala", "FlakZg Biala", "DA_Org_AAGunCrew=DA_Org_POL_BialaTrp", AD),
    ("DA_Org_POL_NewaFeLt", "POL", "DA_Org_LwSAMCommandCrew", "Suchradar P-18PL (Newa-SC)", "Radar Newa",
     "DA_Vehicle_SAMCommand=DA_Vehicle_POL_P18PL", LW),
    ("DA_Org_POL_NewaStart", "POL", "DA_Org_LwSAMLauncherCrew", "Startgeraet Newa-SC", "Start Newa",
     "DA_Vehicle_SAMLauncher=DA_Vehicle_POL_NewaSC", LW),
    ("DA_Org_POL_NewaDiv", "POL", "DA_Org_LwSAMSquadron", "Flugabwehrraketenabteilung Newa-SC", "FlaRakAbt Newa",
     "DA_Org_LwSAMCommandCrew=DA_Org_POL_NewaFeLt;DA_Org_LwSAMLauncherCrew=DA_Org_POL_NewaStart", LW),
    ("DA_Org_POL_WislaFeLt", "POL", "DA_Org_LwSAMCommandCrew", "Radar und Feuerleitstand Wisla", "FeLt Wisla",
     "DA_Vehicle_SAMCommand=DA_Vehicle_POL_LTAMDS", LW),
    ("DA_Org_POL_WislaStart", "POL", "DA_Org_LwSAMLauncherCrew", "Startgeraet Wisla", "Start Wisla",
     "DA_Vehicle_SAMLauncher=DA_Vehicle_POL_WislaM903", LW),
    ("DA_Org_POL_WislaBttr", "POL", "DA_Org_LwSAMSquadron", "Feuereinheit Wisla", "FeEh Wisla",
     "DA_Org_LwSAMCommandCrew=DA_Org_POL_WislaFeLt;DA_Org_LwSAMLauncherCrew=DA_Org_POL_WislaStart", LW),
    ("DA_Org_POL_WislaRgt", "POL", "DA_Org_LwSAMBtl", "Flugabwehrraketenregiment Wisla (vereinfacht)", "FlaRakRgt Wisla",
     "DA_Org_LwSAMCommandCrew=DA_Org_POL_WislaFeLt;DA_Org_LwSAMSquadron=DA_Org_POL_WislaBttr", LW),
]

# US-Gliederungen, die nicht gespiegelt werden: die Langstreckenflugabwehr steht je System in AD_ORGS
NOT_MIRRORED = {"DA_Org_USA_PatriotLS", "DA_Org_USA_PatriotECS", "DA_Org_USA_PatriotBtry", "DA_Org_USA_PatriotBn"}

# ------------------------------------------------------------------ Gliederungsnamen (deutsch, Logik des Staates)
# Grundlage: die deutsche Spalte von nation_org_names (China); Abweichungen je Staat hier.
OWN_NAMES = {
    "UKR": {"Mechanized Infantry Squad": ("Mechanisierte Gruppe", "MechGrp"),
            "Mechanized Infantry Platoon": ("Mechanisierter Zug", "MechZg"),
            "Mechanized Infantry Company": ("Mechanisierte Kompanie", "MechKp"),
            "Mechanized Infantry Battalion": ("Mechanisiertes Bataillon", "MechBtl")},
    "POL": {"Mechanized Infantry Squad": ("Mechanisierte Gruppe", "MechGrp"),
            "Mechanized Infantry Platoon": ("Mechanisierter Zug", "MechZg"),
            "Mechanized Infantry Company": ("Mechanisierte Kompanie", "MechKp"),
            "Mechanized Infantry Battalion": ("Mechanisiertes Bataillon", "MechBtl")},
}


COMMON_NAMES = {
    "Armored Brigade Combat Team (panzerlastig, vereinfacht)": ("Panzerbrigade (vereinfacht)", "PzBrig"),
    "Attack Company": ("Kampfhubschrauberstaffel", "KHSStff"),
    "Attack Platoon": ("Kampfhubschrauberzug", "KHSZg"),
    "Avenger Battery": ("Leichte Flugabwehrbatterie", "lFlaBttr"),
    "Avenger Platoon": ("Leichter Flugabwehrzug", "lFlaZg"),
    "Fighter Squadron (ErdkStaffel)": ("Erdkampfstaffel", "ErdkStff"),
    "Schwarm (ErdkSchwarm)": ("Erdkampfschwarm", "ErdkSchw"),
    "MANPADS Platoon": ("Fliegerfaustzug", "FlgFstZg"),
    "Stinger Team": ("Fliegerfausttrupp", "FlgFstTrp"),
    "NASAMS Battery": ("Flugabwehrraketenbatterie (mittlere Reichweite)", "FlaRakBttr MR"),
    "NASAMS Fire Unit": ("Feuereinheit (mittlere Reichweite)", "FeEh MR"),
    "NASAMS Launcher Crew": ("Startgeraetebesatzung (mittlere Reichweite)", "Start MR"),
    "Radar and Engagement Control Station": ("Radar mit Feuerleitstand (grosse Reichweite)", "FeLt GR"),
    "Sentinel Radar Team": ("Radartrupp", "RadTrp"),
    "Armored Brigade Combat Team (vereinfacht)": ("Mechanisierte Brigade (vereinfacht)", "MechBrig"),
    "Fighter Squadron": ("Jagdfliegerstaffel", "JagdStff"),
    "Bomb Squadron": ("Bomberstaffel", "BombStff"),
    "Zerstoerergeschwader": ("Fregattengeschwader", "FregGeschw"),
    "Destroyer Squadron": ("Flottille", "Flt"),
}
OWN_NAMES["UKR"].update({
    "Infantry Brigade Combat Team (vereinfacht)": ("Motorisierte Infanteriebrigade (vereinfacht)", "MotInfBrig"),
    "Airborne Brigade Combat Team (vereinfacht)": ("Luftsturmbrigade (vereinfacht)", "LStBrig"),
    "Airborne Infantry Battalion": ("Luftsturmbataillon", "LStBtl"),
    "Truppenluftabwehr (Strela-10 / Osa / Buk) Battalion": ("Flugabwehrbataillon", "FlaBtl"),
    "Truppenluftabwehr (Strela-10 / Osa / Buk) Battalion (LwSAMBtl)": ("Flugabwehrraketenbataillon (grosse Reichweite)", "FlaRakBtl GR"),
    "Truppenluftabwehr (Strela-10 / Osa / Buk) Battery": ("Flugabwehrraketenbatterie", "FlaRakBttr"),
})
OWN_NAMES["POL"].update({
    "Infantry Brigade Combat Team (vereinfacht)": ("Motorisierte Brigade (vereinfacht)", "MotBrig"),
    "Airborne Brigade Combat Team (vereinfacht)": ("Luftlandebrigade (vereinfacht)", "LLBrig"),
    "Airborne Infantry Battalion": ("Luftlandebataillon", "LLBtl"),
    "Flugabwehr (Poprad / Osa / Kub) Battalion": ("Flugabwehrbataillon", "FlaBtl"),
    "Flugabwehr (Poprad / Osa / Kub) Battalion (LwSAMBtl)": ("Flugabwehrraketenbataillon (grosse Reichweite)", "FlaRakBtl GR"),
})


def native(code, base):
    if base in COMMON_NAMES:
        return COMMON_NAMES[base]
    if base in OWN_NAMES.get(code, {}):
        return OWN_NAMES[code][base]
    if base in nation_org_names.NAMES:
        return nation_org_names.NAMES[base][1]
    if base.startswith("Flugabwehr (") and base.endswith(") Battery"):
        return nation_org_names.AA_BATTERY[1]
    return None


# ------------------------------------------------------------------ Schreiben (Bausteine aus Kapitel NE)
def _install():
    """Bausteine von make_nation_data.py auf die Tabellen dieses Kapitels umstellen."""
    nd.NATIONS = NATIONS
    nd.WEAPONS = WEAPONS
    nd.VEHICLE_WEAPONS = VEHICLE_WEAPONS
    nd.SOLDIERS = SOLDIERS
    nd.BRANCHES = BRANCHES
    nd.VEHICLE_ROWS = VEHICLE_ROWS
    nd.VEHICLES = VEHICLES
    nd.SOURCE = SOURCE
    nd.MEMORY = MEMORY
    nd.nation_org_names = type("Names", (), {"native": staticmethod(native)})
    nd.ours = ours


def ours(line):
    return any(t in line for t in TAG.values()) or (line.startswith("#") and MARK in line)


def weapons():
    path, raw, nl = nd.read("weapons.csv")
    header = nd.rows_of(raw)[0]
    lines = []
    for code in WEAPONS:
        for key, template, name, cal, g, v0, rate, mag, pen, eff, mx, note in WEAPONS[code] + VEHICLE_WEAPONS[code]:
            row = {h: "" for h in header}
            row.update(id=nd.weapon_id(code, key), nation=TAG[code], type=template, designation=name, year="2022", source=MEMORY,
                       note="; ".join([note, MARK]), caliber_mm=cal, projectile_g=g, muzzle_velocity_mps=v0,
                       penetration_mm_rha=pen, rate_per_min=rate, magazine=mag, effective_range_m=eff, max_range_m=mx)
            lines.append(nd.to_line([row.get(h, "") for h in header]))
    for wid, code, wtype, name, note, eff, mx, speed in AD_WEAPONS:
        row = {h: "" for h in header}
        row.update(id=wid, nation=TAG[code], type=wtype, designation=name, year="2022", source=MEMORY,
                   note="; ".join([note, "Schaden/Durchschlag/Magazin von der Vorlage", MARK]),
                   effective_range_m=str(eff), max_range_m=str(mx), guided_speed_mps=str(speed))
        lines.append(nd.to_line([row.get(h, "") for h in header]))
    nd.rewrite("weapons.csv", lambda l: not ours(l), lines, None)


def soldiers():
    nd.soldiers()
    # Flugabwehrsoldat mit der nationalen Fliegerfaust (wie Kapitel NV)
    path, raw, nl = nd.read("soldiers.csv")
    lines = raw.split(nl)
    header = nd.rows_of(lines[0])[0]
    for i, line in enumerate(lines):
        if not line or line.startswith("#"):
            continue
        cells = nd.rows_of(line)[0]
        for code in NATIONS:
            if cells[1] == TAG[code] and cells[header.index("type")] == "DA_Unit_AirDefenseGunner":
                cells[header.index("primary_weapon")] = MANPADS[code]
                cells[header.index("source")] = "eigene Ableitung (" + MARK + ")"
                lines[i] = nd.to_line(cells)
            elif cells[1] == TAG[code]:
                cells[header.index("source")] = "eigene Ableitung (" + MARK + ")"
                lines[i] = nd.to_line(cells)
    path.write_bytes(nl.join(lines).encode("utf-8"))


def replacements():
    lines = []
    for code, entries in SOLDIERS.items():
        for role, entry in zip(nd.ROLES, entries):
            lines.append(nd.to_line([TAG[code], role, nd.soldier_id(code, entry.split(":", 1)[0]), MARK]))
        for generic, national in VEHICLES[code].items():
            lines.append(nd.to_line([TAG[code], generic, national, MARK]))
    nd.rewrite("nation_replace.csv", lambda l: not ours(l), lines,
               "# " + MARK + ": Ersetzung durch alle Ebenen fuer die Ukraine und Polen (Scripts/make_np_data.py)")


def organizations():
    """Spiegel aller US-Gliederungen (wie Kapitel NE, aber einschliesslich Kapitel NV) und eigene Flugabwehrgliederungen."""
    path, raw, nl = nd.read("organizations.csv")
    rows = nd.rows_of(raw)
    header = rows[0]
    col = {h: i for i, h in enumerate(header)}
    names = nd.designations()
    usa = [r for r in rows[1:] if len(r) > col["nation"] and r[col["nation"]] == "MilSim.Nation.USA"]
    us_org_ids = {r[0] for r in usa}
    lines = []
    for code in NATIONS:
        tag = TAG[code]
        soldier_of = {role: nd.soldier_id(code, e_.split(":", 1)[0]) for role, e_ in zip(nd.ROLES, SOLDIERS[code])}
        has_branch = {"MilSim.Branch." + b[1] for b in BRANCHES[code]}
        branch_name = {"MilSim.Branch." + b[1]: b[2] for b in BRANCHES[code]}
        seen, alias, missing_main, produced = {}, {}, set(), []
        for r in usa:
            r = list(r) + [""] * (len(header) - len(r))
            branch = r[col["branch"]]
            if branch and branch not in has_branch:
                continue
            if r[0] in nd.US_ONLY or r[0] in NOT_MIRRORED:
                continue
            own_id = r[0].replace("_USA_", "_{}_".format(code))
            pairs, national_name = [], ""
            for pair in filter(None, r[col["replace"]].split(";")):
                generic, us = pair.split("=", 1)
                if us in us_org_ids:
                    pairs.append("{}={}".format(generic, us.replace("_USA_", "_{}_".format(code))))
                elif generic.startswith("DA_Unit_"):
                    pairs.append("{}={}".format(generic, soldier_of.get(generic, generic)))
                else:
                    national = VEHICLES[code].get(generic)
                    if not national and generic in nd.MAIN_VEHICLES:
                        missing_main.add(own_id)
                    if national:
                        pairs.append("{}={}".format(generic, national))
                        national_name = national_name or names.get(national, "")
            replace = ";".join(pairs)
            designation = nd.clean(r[col["designation"]], national_name)
            if not designation or designation in ("Platoon", "Battery", "Section", "Company", "Squad", "Team", "Troop",
                                                   "Battalion", "Launching Station", "Launcher Section", "Radar Team",
                                                   "Launcher Crew", "Fire Unit"):
                label = nd.TYPE_LABEL.get(r[col["type"]]) or branch_name.get(branch) or r[col["type"]].replace("DA_Org_", "")
                designation = (label + " " + designation).strip()
            if any(k[1] == designation and k[0] != r[col["type"]] for k in seen if isinstance(k[1], str) and "=" not in k[1]):
                light = "Jg" in r[col["type"]] or "Protected" in r[col["type"]]
                designation = "Light " + designation if light else designation + " (" + r[col["type"]].replace("DA_Org_", "") + ")"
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
            out[col["short_name"]] = nd.clean(r[col["short_name"]], national_name.split(" ")[0] if national_name else "") if r[col["short_name"]] else ""
            out[col["replace"]] = replace
            out[col["source"]] = "Generator aus der US-Gliederung (" + MARK + ", Scripts/make_np_data.py)"
            out[col["note"]] = "Staerke und Gliederung generisch; " + MARK
            produced.append(out)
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
        vehicle_names = sorted({v["designation"] for v in VEHICLE_ROWS[code]}, key=len, reverse=True)
        used, unnamed = {}, set()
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
            t = native(code, base) if base else None
            if base and not t:
                unnamed.add(base)
            if t:
                o[col["designation"]] = (t[0] + " " + suffix).strip()
                if o[col["short_name"]]:
                    o[col["short_name"]] = (t[1] + (" " + suffix.split(" ")[0] if suffix else "")).strip()
            if o[col["designation"]] in used:  # zwei US-Vorbilder mit demselben deutschen Namen: Vorlage anhaengen
                o[col["designation"]] += " (" + o[col["type"]].replace("DA_Org_", "") + ")"
            assert o[col["designation"]] not in used, (code, o[col["designation"]], o[0])
            used[o[col["designation"]]] = o[0]
        if unnamed:
            print("  {} ohne deutschen Namen (englisch belassen): {}".format(code, "; ".join(sorted(unnamed))))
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
            lines.append(nd.to_line(o))
        for oid, c, template, name, short, replace, branch in AD_ORGS:
            if c != code:
                continue
            row = {h: "" for h in header}
            row.update(id=oid, nation=tag, type=template, designation=name, year="2022",
                       source="eigene Ableitung aus der allgemeinen Gliederung (" + MARK + ")",
                       note="Staerke und Gliederung allgemein - ungeprueft; " + MARK, replace=replace, short_name=short,
                       catalog="1", branch=branch)
            lines.append(nd.to_line([row[h] for h in header]))
    nd.rewrite("organizations.csv", lambda l: not ours(l), lines, None)
    return len(lines)


def vehicles():
    nd.vehicles()
    # Modellmasse: Kennzeichnung dieses Kapitels statt "Kapitel NE"
    path = nd.ROOT / "Data" / "Art" / "Vehicles" / "models.csv"
    raw = path.read_bytes().decode("utf-8")
    ids = tuple(v["id"] + "," for rows in VEHICLE_ROWS.values() for v in rows)
    nl = "\r\n" if "\r\n" in raw else "\n"
    lines = [l.replace("(Kapitel NE)", "(" + MARK + ")") if l.startswith(ids) else l for l in raw.split(nl)]
    path.write_bytes(nl.join(lines).encode("utf-8"))


def credits():
    """Lizenzregister: eine Zeile je Modell (eigenes Werk aus build_vehicles12.py), nach den Zeilen von build_vehicles11.py."""
    path = nd.ROOT / "Content" / "MilSim" / "Credits" / "CREDITS.md"
    raw = path.read_bytes().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    lines = [l for l in raw.split(nl) if "build_vehicles12.py" not in l]
    last = max(i for i, l in enumerate(lines) if "build_vehicles11.py" in l)
    new = []
    for rows in VEHICLE_ROWS.values():
        for v in rows:
            station = "; mit Stationsteil" if v["model"]["turret"] != "none" else ""
            new.append("| Fahrzeugmodell {} (gattungstypisch, frei gestaltet{}) | Data/Art/Vehicles/Source/{}.fbx | eigene Erzeugung: "
                       "Scripts/Blender/build_vehicles12.py (Blender 4.2) | Projektlizenz (eigenes Werk) | MilSim-Projekt | nein |".format(
                           v["designation"], station, v["id"]))
    lines[last + 1:last + 1] = new
    path.write_bytes(nl.join(lines).encode("utf-8"))


if __name__ == "__main__":
    _install()
    nd.nations()
    nd.tags()
    nd.branches()
    weapons()
    vehicles()
    soldiers()
    replacements()
    count = organizations()
    credits()
    n = sum(len(r) for r in VEHICLE_ROWS.values())
    print("Kapitel NP: {} Fahrzeuge, {} Gliederungen, {} Flugabwehrwaffen".format(n, count, len(AD_WEAPONS)))
