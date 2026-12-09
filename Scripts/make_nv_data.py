"""Kapitel NV (NV-M1 taktische, NV-M2 strategische Luftverteidigung, 2026-12-06): Daten aller sechs Staaten.

Schreibt nach Data/Real (Zeilen mit "Kapitel NV" werden jedes Mal ersetzt):
- weapons.csv: nationale Flugabwehr-Flugkoerper (Typ DA_Weapon_Manpads bzw. DA_Weapon_SAM), Spalte guided_speed_mps
- vehicles.csv: neue Flugabwehrfahrzeuge, Startgeraete und Radare (Spalte radar_range_m), dazu Data/Art/Vehicles/models.csv
- nation_replace.csv: allgemeine Feuerleitung/Startgeraet je Staat
- organizations.csv: nationale Gliederungen Trupp bis Bataillon/Regiment (Ketten ueber die Spalte replace)
Ausserdem PATCH: Zellen vorhandener Zeilen (Hauptwaffe der vorhandenen Startgeraete, Waffe der Flugabwehrschuetzen,
Feuerleitung der vorhandenen Staffeln). Gepatchte Gliederungszeilen wandern ans Dateiende, hinter die NV-Zeilen, damit
ihre Bezuege beim Einlesen schon bestehen.

Reihenfolge: make_nation_data.py (falls benutzt) -> make_nv_data.py -> add_nv_orgs.py (einmal) -> import_real_data.py.
Modelle: Scripts/Blender/build_vehicles11.py.

Werte: Websuche vom 2026-12-06 (Quelle im Feld source); was nicht belegt ist, steht als "Gedaechtnis" bzw.
"Schaetzung" in der Notiz. Fluggeschwindigkeiten und Fahrzeugmassen sind ueberwiegend Schaetzungen.
"""

import csv
import io
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_nation_data as nd  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "Data" / "Real"
MARK = "Kapitel NV"
A = " (Abruf 2026-12-06)"
WEB = "Websuche: armyrecognition.com; en.wikipedia.org; army-technology.com" + A

TAG = {"DEU": "MilSim.Nation.Germany", "USA": "MilSim.Nation.USA", "RUS": "MilSim.Nation.Russia",
       "GBR": "MilSim.Nation.UnitedKingdom", "CHN": "MilSim.Nation.China", "FRA": "MilSim.Nation.France"}

# ------------------------------------------------------------------ Waffen
# (id, Staat, Typ, Bezeichnung, Quelle, Notiz, Einsatzschussweite m, Hoechstschussweite m, Fluggeschwindigkeit m/s oder None)
M, S = "DA_Weapon_Manpads", "DA_Weapon_SAM"
WEAPONS = [
    ("DA_Weapon_DEU_Stinger", "DEU", M, "Fliegerfaust 2 Stinger (FIM-92)", "en.wikipedia.org (FIM-92 Stinger)" + A,
     "Reichweite 4,8 km belegt; Geschwindigkeit Gedaechtnis", 4000, 4800, 700),
    ("DA_Weapon_USA_Stinger", "USA", M, "FIM-92 Stinger", "en.wikipedia.org (FIM-92 Stinger)" + A,
     "Reichweite 4,8 km belegt; Geschwindigkeit Gedaechtnis", 4000, 4800, 700),
    ("DA_Weapon_RUS_Verba", "RUS", M, "9K333 Verba", "armyrecognition.com (Verba)" + A,
     "Reichweite 5-6 km belegt; Geschwindigkeit Gedaechtnis", 5000, 6000, 600),
    ("DA_Weapon_GBR_Starstreak", "GBR", M, "Starstreak HVM", "army-technology.com (Starstreak)" + A,
     "Reichweite 7 km belegt; Pfeilgeschosse vereinfacht als ein Flugkoerper; Geschwindigkeit Gedaechtnis (Mach 3+)", 6000, 7000, 1000),
    ("DA_Weapon_CHN_QW2", "CHN", M, "QW-2", "Gedaechtnis",
     "Reichweite NICHT bestaetigt (Schaetzung); Geschwindigkeit Gedaechtnis", 5000, 6000, 600),
    ("DA_Weapon_FRA_Mistral3", "FRA", M, "Mistral 3", "mbda-systems.com (Mistral); armyrecognition.com" + A,
     "Reichweite 8 km belegt; Geschwindigkeit Gedaechtnis (Mach 2,7)", 6000, 8000, 800),
    # Kurze Reichweite (SHORAD)
    ("DA_Weapon_RUS_9M333", "RUS", S, "9M333 (Strela-10M3)", WEB, "Reichweite rund 5 km (Gedaechtnis)", 4500, 5000, 520),
    ("DA_Weapon_RUS_9M338", "RUS", S, "9M338 (Tor-M2)", "armyrecognition.com (Tor-M2)" + A, "Reichweite 16 km belegt; Geschwindigkeit Gedaechtnis", 15000, 16000, 1000),
    ("DA_Weapon_RUS_57E6", "RUS", S, "57E6 (Pantsir-S1)", "armyrecognition.com (Pantsir-S1)" + A,
     "Reichweite 20 km belegt; Kanonen 2A38M nicht nachgebildet; Geschwindigkeit Gedaechtnis", 18000, 20000, 1300),
    ("DA_Weapon_CHN_HQ17", "CHN", S, "HQ-17", WEB, "Reichweite 15-20 km belegt; Geschwindigkeit Gedaechtnis", 15000, 15000, 900),
    ("DA_Weapon_FRA_MICA", "FRA", S, "VL MICA", "mbda-systems.com (VL MICA); armyrecognition.com" + A,
     "Reichweite 20 km belegt; Geschwindigkeit Gedaechtnis", 18000, 20000, 1000),
    ("DA_Weapon_GBR_CAMM", "GBR", S, "CAMM (Sky Sabre)", "army-technology.com (Sky Sabre); gov.uk" + A,
     "Reichweite 25-28 km belegt; Geschwindigkeit Gedaechtnis", 25000, 25000, 1000),
    ("DA_Weapon_USA_AMRAAM", "USA", S, "AIM-120 AMRAAM (NASAMS)", "kongsberg.com (NASAMS)" + A,
     "Reichweite 25-30 km belegt (bodengestartet); Geschwindigkeit Gedaechtnis", 25000, 30000, 1200),
    # Mittlere Reichweite (MRAD)
    ("DA_Weapon_DEU_IRISTSL", "DEU", S, "IRIS-T SL", "diehl-defence.com (IRIS-T SLM); armyrecognition.com" + A,
     "Reichweite 40 km belegt; Geschwindigkeit Gedaechtnis", 35000, 40000, 1000),
    ("DA_Weapon_RUS_9M317M", "RUS", S, "9M317M (Buk-M3)", "armyrecognition.com (Buk-M3)" + A,
     "Reichweite 2,5-70 km belegt; Geschwindigkeit Gedaechtnis", 60000, 70000, 1500),
    ("DA_Weapon_CHN_HQ16", "CHN", S, "HQ-16", WEB, "Reichweite 40 km belegt; Geschwindigkeit Gedaechtnis", 40000, 40000, 1200),
    # Grosse Reichweite (LRAD, NV-M2)
    ("DA_Weapon_DEU_PAC2", "DEU", S, "Patriot PAC-2 GEM-T", "en.wikipedia.org (MIM-104 Patriot)" + A,
     "Reichweite 96-160 km belegt; Geschwindigkeit Gedaechtnis; ohne PAC-3 (keine ballistischen Ziele)", 100000, 160000, 1700),
    ("DA_Weapon_USA_PAC2", "USA", S, "Patriot PAC-2 GEM-T", "en.wikipedia.org (MIM-104 Patriot)" + A,
     "Reichweite 96-160 km belegt; Geschwindigkeit Gedaechtnis; ohne PAC-3 (keine ballistischen Ziele)", 100000, 160000, 1700),
    ("DA_Weapon_RUS_48N6E3", "RUS", S, "48N6E3 (S-400)", "en.wikipedia.org (S-400); csis.org (Missile Threat)" + A,
     "Reichweite 250 km belegt; 40N6 nicht abgebildet; Geschwindigkeit Gedaechtnis", 200000, 250000, 2000),
    ("DA_Weapon_CHN_HQ9B", "CHN", S, "HQ-9B", "csis.org (Missile Threat, HQ-9)" + A,
     "Reichweite 250 km belegt; Geschwindigkeit Gedaechtnis", 200000, 250000, 1400),
    ("DA_Weapon_FRA_Aster30", "FRA", S, "Aster 30 B1NT (SAMP/T NG)", "mbda-systems.com (SAMP/T NG)" + A,
     "Reichweite 150 km belegt; Geschwindigkeit Gedaechtnis", 120000, 150000, 1400),
]

# ------------------------------------------------------------------ Fahrzeuge
V, mdl, arm = nd.veh, nd.mdl, nd.armor
AAG, SAML, SAMC = "DA_Vehicle_AAGun", "DA_Vehicle_SAMLauncher", "DA_Vehicle_SAMCommand"
EST = "Masse/Fahrwerte ueberwiegend Gedaechtnis bzw. Schaetzung"
VEHICLES = {
    "DEU": [
        V("DA_Vehicle_DEU_Ozelot", AAG, "Ozelot (Wiesel 2 LeFlaSys)", "vehicles",
          dict(mass_t=4.1, power_hp=110, speed_road_kmh=70, range_km=550, gradient_pct=60, **arm(10, 8, 6, 5), thermal=1,
               main_weapon="DA_Weapon_DEU_Stinger", radar_range_m=10000),
          mdl("tracked", 4.80, 1.90, 2.20, 0, 4, 0.0, 0, "station"), ("bv4", "DA_Vehicle_DEU_Wiesel1TOW", {}),
          "Waffentraeger mit 4 Stinger; Zielzuweisung real ueber Wiesel 2 BUER - hier eigenes kleines Radar (Vorlage); Abmessungen Gedaechtnis",
          src="armyrecognition.com (Ozelot)" + A),
        V("DA_Vehicle_DEU_TRML4D", SAMC, "Radar TRML-4D (Feuerleitung IRIS-T SLM)", "vehicles",
          dict(mass_t=20, power_hp=440, speed_road_kmh=90, range_km=800, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=250000),
          mdl("wheeled", 9.00, 2.55, 3.80, 3, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Reichweite 250 km (instrumentiert) belegt; Fahrzeug " + EST, src="hensoldt.net (TRML-4D)" + A),
        V("DA_Vehicle_DEU_PatriotRS", SAMC, "Radar Patriot (AN/MPQ-65) mit Feuerleitstand", "vehicles",
          dict(mass_t=30, power_hp=500, speed_road_kmh=85, range_km=500, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=150000),
          mdl("wheeled", 10.00, 2.55, 3.60, 3, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Radarreichweite 100-170 km belegt; Feuerleitstand im selben Fahrzeug zusammengefasst; Fahrzeug " + EST,
          src="en.wikipedia.org (AN/MPQ-53/65)" + A),
    ],
    "USA": [
        V("DA_Vehicle_USA_Avenger", AAG, "AN/TWQ-1 Avenger", "vehicles",
          dict(mass_t=3.9, power_hp=190, speed_road_kmh=105, range_km=440, gradient_pct=60, **arm(0, 0, 0, 0), thermal=1,
               main_weapon="DA_Weapon_USA_Stinger", radar_range_m=10000),
          mdl("wheeled", 4.95, 2.20, 2.15, 2, 0, 0.0, 0, "station"), ("bv3", "DA_Vehicle_USA_M1151", {}),
          "8 Stinger auf HMMWV belegt; Zielzuweisung real ueber Sentinel - hier eigenes kleines Radar (Vorlage); Leistung/Reichweite Gedaechtnis",
          src="armyrecognition.com (Avenger)" + A),
        V("DA_Vehicle_USA_NASAMS", SAML, "NASAMS Startgeraet (FMTV)", "vehicles",
          dict(mass_t=15, power_hp=330, speed_road_kmh=95, range_km=650, gradient_pct=60, **arm(0, 0, 0, 0),
               main_weapon="DA_Weapon_USA_AMRAAM"),
          mdl("wheeled", 7.50, 2.50, 3.20, 2, 0, 0.0, 0, "station"), ("bv6", "DA_Vehicle_USA_M903", {}),
          "6 AMRAAM je Startgeraet belegt; Fahrzeug " + EST, src="kongsberg.com (NASAMS)" + A),
        V("DA_Vehicle_USA_Sentinel", SAMC, "AN/MPQ-64 Sentinel mit Feuerleitung", "vehicles",
          dict(mass_t=8, power_hp=190, speed_road_kmh=100, range_km=440, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=75000),
          mdl("wheeled", 6.60, 2.30, 3.00, 2, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Radar real als Anhaenger am HMMWV, hier ein Fahrzeug; Reichweite 75 km Gedaechtnis"),
        V("DA_Vehicle_USA_MPQ65", SAMC, "AN/MPQ-65 Radar mit ECS (Patriot)", "vehicles",
          dict(mass_t=30, power_hp=500, speed_road_kmh=85, range_km=500, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=150000),
          mdl("wheeled", 10.00, 2.55, 3.60, 3, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Radarreichweite 100-170 km belegt; Feuerleitstand (ECS) zusammengefasst; Fahrzeug " + EST,
          src="en.wikipedia.org (AN/MPQ-53/65)" + A),
    ],
    "RUS": [
        V("DA_Vehicle_RUS_Strela10M3", AAG, "9K35M3 Strela-10M3", "vehicles",
          dict(mass_t=12.3, power_hp=240, speed_road_kmh=61, range_km=500, gradient_pct=60, **arm(10, 7, 7, 5), thermal=1,
               main_weapon="DA_Weapon_RUS_9M333", radar_range_m=8000),
          mdl("tracked", 6.60, 2.85, 2.40, 0, 6, 1.50, 30, "station"), ("bv5", "DA_Vehicle_RUS_BRM3K", {}),
          "MT-LB-Fahrgestell, 12,3 t belegt; Entfernungsmesser als kleines Radar (Vorlage); Leistung/Geschwindigkeit Gedaechtnis",
          src="armyrecognition.com (Strela-10M3)" + A),
        V("DA_Vehicle_RUS_PantsirS1", AAG, "Pantsir-S1 (KamAZ-6560)", "vehicles",
          dict(mass_t=30, power_hp=400, speed_road_kmh=90, range_km=500, gradient_pct=60, **arm(5, 5, 5, 0), thermal=1,
               main_weapon="DA_Weapon_RUS_57E6", radar_range_m=36000),
          mdl("wheeled", 11.00, 2.55, 3.60, 4, 0, 0.0, 0, "station"), ("bv7", "DA_Vehicle_RUS_TorM2K", {}),
          "KamAZ-6560 400 PS belegt; Masse und Radarreichweite (36 km) Gedaechtnis; Kanonen nicht nachgebildet",
          src="armyrecognition.com (Pantsir-S1)" + A),
        V("DA_Vehicle_RUS_BukM3", AAG, "Buk-M3 Selbstfahrlafette 9A317M (TELAR)", "vehicles",
          dict(mass_t=35, power_hp=710, speed_road_kmh=65, range_km=500, gradient_pct=60, **arm(15, 10, 10, 6), thermal=1,
               main_weapon="DA_Weapon_RUS_9M317M", radar_range_m=70000),
          mdl("tracked", 9.30, 3.25, 4.00, 0, 6, 1.50, 30, "station"), ("bv3", "DA_Vehicle_RUS_2S6M1", {}),
          "Startfahrzeug mit eigenem Feuerleitradar; Masse/Leistung/Radarreichweite Gedaechtnis",
          src="armyrecognition.com (Buk-M3)" + A),
        V("DA_Vehicle_RUS_Kupol", SAMC, "Suchradar 9S18M1 Kupol mit Gefechtsstand", "vehicles",
          dict(mass_t=35, power_hp=710, speed_road_kmh=65, range_km=500, gradient_pct=60, **arm(10, 8, 8, 5), radar_range_m=160000),
          mdl("wheeled", 9.60, 3.00, 3.80, 4, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Gefechtsstand 9S510 zusammengefasst; Modell auf Radfahrgestell (real Kette GM-567); Werte Gedaechtnis"),
        V("DA_Vehicle_RUS_S400TEL", SAML, "S-400 Startgeraet 5P85SM2-01", "vehicles",
          dict(mass_t=43, power_hp=470, speed_road_kmh=60, range_km=500, gradient_pct=60, **arm(0, 0, 0, 0),
               main_weapon="DA_Weapon_RUS_48N6E3"),
          mdl("wheeled", 13.00, 3.10, 4.00, 3, 0, 0.0, 0, "station"), ("bg2", "DA_Vehicle_DEU_Patriot", {}),
          "4 Behaelter auf Sattelzug belegt; fuer das Startgeraet selbst keine Daten gefunden - Masse/Fahrwerte Schaetzung",
          src="en.wikipedia.org (S-400)" + A),
        V("DA_Vehicle_RUS_92N6E", SAMC, "Feuerleitradar 92N6E mit Gefechtsstand (S-400)", "vehicles",
          dict(mass_t=30, power_hp=470, speed_road_kmh=60, range_km=500, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=250000),
          mdl("wheeled", 12.00, 3.10, 4.00, 4, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Reichweite 250-340 km belegt (hier 250 km); Gefechtsstand 55K6E zusammengefasst; Fahrzeug Schaetzung",
          src="en.wikipedia.org (S-400); csis.org" + A),
        V("DA_Vehicle_RUS_96L6E", SAMC, "Zielsuchradar 96L6E (S-400)", "vehicles",
          dict(mass_t=30, power_hp=470, speed_road_kmh=60, range_km=500, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=300000),
          mdl("wheeled", 12.00, 3.10, 4.00, 4, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Reichweite 300 km belegt; Fahrzeug Schaetzung", src="en.wikipedia.org (96L6)" + A),
    ],
    "GBR": [
        V("DA_Vehicle_GBR_GiraffeAMB", SAMC, "Giraffe AMB mit Feuerleitung (Sky Sabre)", "vehicles",
          dict(mass_t=18, power_hp=330, speed_road_kmh=89, range_km=700, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=120000),
          mdl("wheeled", 8.50, 2.50, 3.60, 3, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Reichweite 120 km belegt; Fahrzeug (MAN SV) Schaetzung", src="army-technology.com (Sky Sabre); saab.com" + A),
    ],
    "CHN": [
        V("DA_Vehicle_CHN_HQ17", AAG, "HQ-17", "vehicles",
          dict(mass_t=32, power_hp=780, speed_road_kmh=65, range_km=500, gradient_pct=60, **arm(15, 10, 10, 6), thermal=1,
               main_weapon="DA_Weapon_CHN_HQ17", radar_range_m=25000),
          mdl("tracked", 7.50, 3.30, 4.20, 0, 6, 1.50, 30, "station"), ("bv3", "DA_Vehicle_RUS_2S6M1", {}),
          "32 t und 8 Flugkoerper belegt (Kettenausfuehrung; HQ-17A auf Rad nicht abgebildet); Leistung/Radar Gedaechtnis",
          src=WEB),
        V("DA_Vehicle_CHN_HQ16", SAML, "HQ-16 Startgeraet (TA5350)", "vehicles",
          dict(mass_t=30, power_hp=430, speed_road_kmh=70, range_km=600, gradient_pct=60, **arm(0, 0, 0, 0),
               main_weapon="DA_Weapon_CHN_HQ16"),
          mdl("wheeled", 10.00, 2.90, 3.60, 3, 0, 0.0, 0, "station"), ("bv6", "DA_Vehicle_USA_M903", {}),
          "TA5350 6x6 belegt; Masse/Leistung Schaetzung", src=WEB),
        V("DA_Vehicle_CHN_HQ16Radar", SAMC, "Feuerleitradar HQ-16 mit Gefechtsstand", "vehicles",
          dict(mass_t=25, power_hp=430, speed_road_kmh=70, range_km=600, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=85000),
          mdl("wheeled", 10.00, 2.90, 3.80, 3, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Werte Gedaechtnis"),
        V("DA_Vehicle_CHN_HT233", SAMC, "Feuerleitradar HT-233 (HQ-9B)", "vehicles",
          dict(mass_t=30, power_hp=517, speed_road_kmh=65, range_km=650, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=120000),
          mdl("wheeled", 11.00, 3.00, 4.00, 4, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Erfassung 120 km belegt; Fahrzeug Schaetzung", src="csis.org (Missile Threat, HQ-9)" + A),
    ],
    "FRA": [
        V("DA_Vehicle_FRA_VLMICA", SAML, "VL MICA Startgeraet", "vehicles",
          dict(mass_t=18, power_hp=380, speed_road_kmh=90, range_km=700, gradient_pct=60, **arm(0, 0, 0, 0),
               main_weapon="DA_Weapon_FRA_MICA"),
          mdl("wheeled", 8.00, 2.50, 3.30, 2, 0, 0.0, 0, "station"), ("bv6", "DA_Vehicle_USA_M903", {}),
          "4 Flugkoerper je Startgeraet belegt; Fahrzeug Schaetzung", src="mbda-systems.com (VL MICA)" + A),
        V("DA_Vehicle_FRA_GM200", SAMC, "Radar Ground Master 200 mit Feuerleitung (VL MICA)", "vehicles",
          dict(mass_t=16, power_hp=380, speed_road_kmh=90, range_km=700, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=250000),
          mdl("wheeled", 8.00, 2.50, 3.60, 2, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Reichweite 250 km (instrumentiert) Gedaechtnis; Fahrzeug Schaetzung"),
        V("DA_Vehicle_FRA_GF300", SAMC, "Radar Ground Fire 300 mit Feuerleitung (SAMP/T NG)", "vehicles",
          dict(mass_t=28, power_hp=440, speed_road_kmh=85, range_km=600, gradient_pct=60, **arm(0, 0, 0, 0), radar_range_m=300000),
          mdl("wheeled", 10.00, 3.00, 4.00, 3, 0, 0.0, 0, "none"), ("bg2", "DA_Vehicle_SAMCommand", {}),
          "Reichweite (bis 400 km genannt) Gedaechtnis, hier 300 km; Fahrzeug Schaetzung"),
    ],
}

# ------------------------------------------------------------------ NV-M3 Fuehrung, Fernmelde, EloKa, Kleindrohnen (2026-12-07)
A3 = " (Abruf 2026-12-07)"
CT, CM, SC, EWT, UAV = "DA_Vehicle_CommandTruck", "DA_Vehicle_CommsMast", "DA_Vehicle_Satcom", "DA_Vehicle_EW", "DA_Vehicle_SmallUAV"
EST3 = "Fahrgestellwerte nach dem nationalen Lkw (Gedaechtnis); Aufbau gattungstypisch"
# Fahrgestell je Staat: (Bezeichnung, Masse t, PS, km/h, Reichweite km, Formwerte des nationalen Lkw fuer das Modell, L, B, H)
CHASSIS = {
    "DEU": ("HX 2", 15.0, 440, 90, 700, dict(wheel_r=0.62, axles=(3.10, -1.50, -3.00), cab=2.2, cab_h=3.0), 8.70, 2.55, 3.50),
    "USA": ("FMTV M1087", 13.0, 330, 94, 640, dict(axles=(2.50, -1.30, -2.65), cab=1.9, cab_h=2.75), 9.10, 2.44, 3.40),
    "RUS": ("KamAZ-43118", 12.0, 260, 90, 900, dict(wheel_r=0.60, axles=(2.85, -1.35, -2.75), cab=2.0), 8.40, 2.50, 3.40),
    "GBR": ("MAN SV 6x6", 12.5, 330, 90, 800, dict(wheel_r=0.62, axles=(3.10, -1.50, -3.00), cab=2.2, cab_h=3.0), 8.70, 2.55, 3.40),
    "CHN": ("Shaanxi SX2190", 12.0, 300, 85, 700, dict(wheel_r=0.62, axles=(3.10, -1.50, -3.00), cab=2.1, cab_h=2.9), 8.70, 2.55, 3.40),
    "FRA": ("Kerax 6x6", 13.0, 380, 90, 800, dict(wheel_r=0.62, axles=(3.10, -1.50, -3.00), cab=2.1, cab_h=2.9), 8.70, 2.55, 3.40),
}
ROLE3 = {  # Rolle -> (Vorlage, Modellmodul, Kennung, Aufbau)
    "CT": (CT, "bg", "Gefechtsstand", "mit Gefechtsstandkabine"),
    "CM": (CM, "bg2", "Richtfunk", "mit Richtfunkmast"),
    "SC": (SC, "bg2", "Satcom", "mit Satellitenfunkstelle"),
    "EW": (EWT, "bg2", "EloKa", "mit EloKa-Kabine"),
}
NAMES3 = {  # (Staat, Rolle) -> (Kennung im id, Bezeichnung, Quelle/Notiz)
    ("USA", "CT"): ("CPTruck", "M1087 FMTV Gefechtsstand (Expansible Van)", ""),
    ("RUS", "CT"): ("R142", "R-142NSA Kommandostelle (KamAZ)", ""),
    ("GBR", "CT"): ("MANSVCP", "MAN SV Gefechtsstand", ""),
    ("CHN", "CT"): ("CPTruck", "Shaanxi Fuehrungsfahrzeug", ""),
    ("FRA", "CT"): ("PCTruck", "Kerax Poste de commandement", ""),
    ("DEU", "CM"): ("HXRiFu", "HX 2 Richtfunk (Mobiles Kommunikationssystem)", ""),
    ("USA", "CM"): ("WINT_TCN", "WIN-T Tactical Communications Node (FMTV)", ""),
    ("RUS", "CM"): ("R419", "R-419L1 Richtfunkstation (KamAZ)", ""),
    ("GBR", "CM"): ("Falcon", "Falcon Richtfunk (MAN SV)", ""),
    ("CHN", "CM"): ("RelayTruck", "Richtfunk Shaanxi", ""),
    ("FRA", "CM"): ("Rita", "Richtfunk ASTRIDE (Kerax)", ""),
    ("DEU", "SC"): ("SATCOMBw", "HX 2 SATCOMBw-Bodenstation", ""),
    ("USA", "SC"): ("WINT_STT", "WIN-T Satellite Transportable Terminal", ""),
    ("RUS", "SC"): ("R441", "R-441 Satellitenstation (KamAZ)", ""),
    ("GBR", "SC"): ("Reacher", "Reacher Satellitenstelle (MAN SV)", ""),
    ("CHN", "SC"): ("SatTruck", "Satellitenstation Shaanxi", ""),
    ("FRA", "SC"): ("Syracuse", "Syracuse-Station (Kerax)", ""),
    ("RUS", "EW"): ("Leer3", "RB-341V Leer-3 (KamAZ)", ""),
    ("GBR", "EW"): ("Landseer", "Landseer EloKa (MAN SV)", ""),
    ("CHN", "EW"): ("EWTruck", "EloKa-Fahrzeug Shaanxi", ""),
    ("FRA", "EW"): ("EWTruck", "EloKa-Fahrzeug Kerax (Nachfolge VAB ELOKA)", ""),
}


def _m3_vehicles():
    out = {c: [] for c in TAG}
    for (code, role), (key, name, _) in NAMES3.items():
        template, module, _, _ = ROLE3[role]
        ch, mass, hp, kmh, rng, form, l, w, h = CHASSIS[code]
        style_base = {"CT": CT, "CM": CM, "SC": SC, "EW": EWT}[role]
        out[code].append(V("DA_Vehicle_{}_{}".format(code, key), template, name, "vehicles",
                           dict(mass_t=mass, power_hp=hp, speed_road_kmh=kmh, range_km=rng, gradient_pct=60, **arm(0, 0, 0, 0)),
                           mdl("wheeled", l, w, h, 3, 0, 0.0, 0, "none"), (module, style_base, dict(form)),
                           "Fahrgestell " + ch + "; " + EST3 + "; NV-M3"))
    # EloKa auf Radpanzern (DEU Fuchs, USA Stryker)
    out["DEU"].append(V("DA_Vehicle_DEU_FuchsEloKa", EWT, "Fuchs 1A8 EloKa", "vehicles",
                        dict(mass_t=19.0, power_hp=320, speed_road_kmh=96, range_km=800, gradient_pct=70, **arm(20, 15, 10, 8)),
                        mdl("wheeled", 6.83, 2.98, 2.26, 3, 0, 0.0, 0, "none"), ("bv3", "DA_Vehicle_DEU_Fuchs1A8", {}),
                        "Fuchs-Familie (EloKa-Varianten Hummel/KAI); Werte des Fuchs 1A8 (Gedaechtnis); NV-M3"))
    out["USA"].append(V("DA_Vehicle_USA_TLS", EWT, "Terrestrial Layer System (Stryker)", "vehicles",
                        dict(mass_t=18.0, power_hp=350, speed_road_kmh=97, range_km=500, gradient_pct=60, **arm(20, 15, 10, 8)),
                        mdl("wheeled", 6.95, 2.72, 2.64, 4, 0, 0.0, 0, "none"), ("bv5", "DA_Vehicle_USA_M1127", {}),
                        "TLS-BCT auf Stryker (Einfuehrung ab 2023); Werte des Stryker (Gedaechtnis); NV-M3"))
    # Kleindrohnen (aircraft.csv, Vorlage SmallUAV: Zielgroesse und Flugverhalten bleiben)
    uav = [
        ("DEU", "Aladin", "EMT Aladin", 0.0035, 90, 15, 1.53, 1.46, 0.36, "en.wikipedia.org (EMT Aladin); bundeswehr.de (Drohne Aladin)" + A3,
         "Spannweite 1,46 m, Laenge 1,53 m, rund 3,5 kg belegt; Nachfolger Twister ab 2026"),
        ("USA", "Puma", "RQ-20B Puma AE", 0.0063, 83, 20, 1.40, 2.80, 0.30, "avinc.com (Puma AE Datenblatt)" + A3,
         "Spannweite 2,8 m, Laenge 1,4 m, 6,3 kg belegt; Hoehe Schaetzung"),
        ("RUS", "Orlan10", "Orlan-10", 0.0165, 150, 110, 1.80, 3.10, 0.40, "airforce-technology.com; en.wikipedia.org (Orlan-10)" + A3,
         "Spannweite 3,1 m, 16,5 kg Hoechstmasse, 150 km/h belegt; Laenge 1,8-2,0 m je Quelle"),
        ("GBR", "DesertHawk", "Desert Hawk III", 0.0037, 92, 15, 0.86, 1.50, 0.30, "gov.uk (TIQUILA, Nachfolger erst ab 2024)" + A3,
         "2022 noch im Dienst (Nachfolger Indago 4/Stalker ab 2024 belegt); Masse/Abmessungen Gedaechtnis"),
        ("CHN", "CH802", "CH-802", 0.0065, 80, 40, 1.80, 3.00, 0.35, "armsnet (CH-802)" + A3,
         "Spannweite 3 m, Laenge 1,8 m, 6,5 kg belegt (Datenbank, nicht amtlich)"),
        ("FRA", "SpyRanger", "Spy'Ranger 330 (SMDR)", 0.014, 90, 30, 1.80, 4.00, 0.40, "thalesgroup.com (Spy'Ranger 330); shephardmedia.com" + A3,
         "Spannweite 4 m, Reichweite 30 km belegt; Masse 14 kg aelterer Stand; Laenge Schaetzung"),
    ]
    for code, key, name, mass, kmh, rng, l, w, h, src, note in uav:
        out[code].append(V("DA_Vehicle_{}_{}".format(code, key), UAV, name, "aircraft",
                           dict(mass_t=mass, speed_max_kmh=kmh, range_km=rng),
                           mdl("plane", l, w, h, 0, 0, 0.0, 0, "none"),
                           ("bn", "DA_Vehicle_ReconUAV", dict(root_chord=round(w * 0.12, 2), tip_chord=round(w * 0.07, 2), radius=round(l * 0.04, 2))),
                           note + "; NV-M3", src=src))
    return out


for _code, _rows in _m3_vehicles().items():
    VEHICLES[_code].extend(_rows)
REPLACE_M3 = [(c, ROLE3[r][0], "DA_Vehicle_{}_{}".format(c, k)) for (c, r), (k, _, _) in NAMES3.items()]
REPLACE_M3 += [("DEU", EWT, "DA_Vehicle_DEU_FuchsEloKa"), ("USA", EWT, "DA_Vehicle_USA_TLS")]
REPLACE_M3 += [(c, UAV, "DA_Vehicle_{}_{}".format(c, k)) for c, k in
               (("DEU", "Aladin"), ("USA", "Puma"), ("RUS", "Orlan10"), ("GBR", "DesertHawk"), ("CHN", "CH802"), ("FRA", "SpyRanger"))]


# ------------------------------------------------------------------ NV-M4 Pioniere (2026-12-07)
BL, ET, MC, ETR = "DA_Vehicle_BridgeLayer", "DA_Vehicle_EngineerTank", "DA_Vehicle_MineClearer", "DA_Vehicle_EngineerTruck"
_R4 = {"BL": (BL, "bg2"), "ET": (ET, "bg2"), "MC": (MC, "bg2")}
# (Staat, Rolle, Kennung, Bezeichnung, t, PS, km/h, km, L, B, H, Laufrollen, Panzerung front/seite/heck/dach, Quelle, Notiz)
ENG4 = [
    ("DEU", "BL", "Leguan", "Panzerschnellbruecke Leguan (Leopard 2)", 62, 1500, 68, 450, 11.40, 4.00, 4.00, 7, (300, 80, 40, 30),
     "bundeswehr.de (Superlative Landfahrzeuge)" + A3, "Hoehe 4 m belegt; Masse 62-72 t je Quelle, hier 62 t; Laenge Gedaechtnis"),
    ("DEU", "ET", "Kodiak", "Pionierpanzer 3 Kodiak", 62, 1500, 68, 450, 10.20, 3.50, 2.60, 7, (300, 80, 40, 30),
     "rheinmetall.com (Kodiak); esut.de" + A3, "10,2 x 3,5 x 2,6 m, MTU MB 873 (1100 kW), 68 km/h belegt; Masse Schaetzung"),
    ("DEU", "MC", "Keiler", "Minenraeumpanzer Keiler", 54.6, 1100, 48, 350, 8.70, 3.76, 3.80, 6, (200, 60, 40, 25),
     "bundeswehr.de (Minenraeumpanzer Keiler)" + A3, "54,6 t, rund 1100 PS, 8,7 m, 3,8 m belegt; Breite Gedaechtnis"),
    ("USA", "BL", "JABS", "M1074 Joint Assault Bridge", 62.3, 1500, 68, 400, 9.83, 3.66, 4.00, 7, (300, 80, 40, 30),
     "en.wikipedia.org (M1074 Joint Assault Bridge)" + A3, "62,3 t, 9,83 x 3,66 m belegt; Hoehe Schaetzung"),
    ("USA", "ET", "M9ACE", "M9 Armored Combat Earthmover", 24.4, 295, 48, 320, 7.80, 3.20, 2.70, 6, (30, 20, 15, 10),
     "en.wikipedia.org (M9 ACE)" + A3, "24,4 t, 6,25 x 3,2 x 2,7 m belegt (Laenge hier 7,8 m mit Planierschild); Leistung/Fahrwerte Gedaechtnis"),
    ("USA", "MC", "M1150", "M1150 Assault Breacher Vehicle", 50, 1500, 68, 400, 7.90, 3.60, 2.40, 7, (300, 80, 40, 30),
     "army-technology.com (M1150 ABV); armsnet" + A3, "7,9 x 3,6 x 2,4 m und 50 t laut Datenbank; Pflug nicht mitgerechnet"),
    ("RUS", "BL", "MTU72", "MTU-72 Brueckenleger", 40, 840, 60, 500, 11.64, 3.46, 3.38, 6, (200, 70, 40, 20),
     "armsnet (MTU-72)" + A3, "40 t, 11,64 x 3,46 x 3,38 m, V-84 840 PS belegt (Datenbank)"),
    ("RUS", "ET", "IMR3M", "IMR-3M Pionierpanzer", 44.3, 840, 60, 500, 9.55, 4.35, 3.68, 6, (200, 70, 40, 20),
     "roe.ru (IMR-3M); armsnet" + A3, "44,3 t, 9,55 x 4,35 x 3,68 m, 60 km/h, 500 km belegt"),
    ("RUS", "MC", "BMR3M", "BMR-3M Minenraeumpanzer (T-90)", 48, 1130, 60, 500, 7.20, 3.78, 2.60, 6, (300, 80, 40, 20),
     nd.MEMORY, "Muster Gedaechtnis (die UR-77 mit 15,5 t waere als Minenraeumer ein Drittel so stark); Werte Schaetzung"),
    ("GBR", "BL", "Titan", "Titan Armoured Bridge Launcher", 62.5, 1200, 59, 450, 13.00, 4.00, 3.90, 6, (300, 80, 40, 30),
     "army.mod.uk (Titan)" + A3, "62,5 t, 59 km/h belegt; Abmessungen Schaetzung"),
    ("GBR", "ET", "Terrier", "Terrier Armoured Digger", 32, 700, 70, 600, 8.10, 3.60, 2.90, 5, (40, 25, 15, 10),
     "army.mod.uk (Terrier)" + A3, "Masse, Leistung und Abmessungen Gedaechtnis"),
    ("GBR", "MC", "Trojan", "Trojan Armoured Engineer Vehicle", 62.5, 1200, 59, 450, 8.30, 3.50, 2.50, 6, (300, 80, 40, 30),
     "army.mod.uk (Trojan); army-technology.com" + A3, "62,5 t, 8,3 x 3,5 x 2,5 m belegt; Minenpflug"),
    ("CHN", "BL", "Type84", "Typ 84 Panzerschnellbruecke", 38, 580, 50, 400, 10.30, 3.50, 3.70, 5, (150, 50, 30, 20),
     nd.MEMORY, "Muster und Werte Gedaechtnis (die GQL-111 ist ein 8x8-Lkw)"),
    ("CHN", "ET", "EngTank", "Pionierpanzer (ZTZ-96-Fahrgestell)", 42, 1000, 60, 400, 9.00, 3.50, 2.80, 6, (250, 70, 40, 20),
     nd.MEMORY, "Typenbezeichnung nicht belegt; Werte Schaetzung"),
    ("CHN", "MC", "MineTank", "Minenraeumpanzer (ZTZ-96-Fahrgestell)", 45, 1000, 60, 400, 8.80, 3.50, 2.70, 6, (250, 70, 40, 20),
     nd.MEMORY, "Typenbezeichnung nicht belegt; Werte Schaetzung"),
    ("FRA", "BL", "PTA", "PTA Panzerschnellbruecke (Leclerc)", 55, 1500, 71, 450, 11.00, 4.00, 3.90, 6, (300, 80, 40, 30),
     "cnim-systemes-industriels.com (PTA)" + A3, "Muster belegt; Werte Schaetzung (Leclerc-Fahrgestell)"),
    ("FRA", "ET", "EBGVAL", "EBG VAL Pionierpanzer", 38, 700, 65, 500, 7.90, 3.50, 2.90, 5, (80, 40, 25, 15),
     "defense.gouv.fr (EBG)" + A3, "AMX-30-Fahrgestell belegt; Werte Gedaechtnis"),
    ("FRA", "MC", "AMX30DT", "AMX-30 B2 DT Minenraeumpanzer", 36, 700, 65, 500, 7.40, 3.50, 2.90, 5, (80, 40, 25, 15),
     nd.MEMORY, "Muster und Werte Gedaechtnis"),
]
TRUCK4 = {"DEU": ("HX2Pionier", "HX 2 Pionier-Lkw mit Kran"), "USA": ("M1157", "M1157 FMTV Pionier-Kipper"),
          "RUS": ("KamAZPi", "KamAZ-43118 Pionier-Lkw mit Kran"), "GBR": ("MANSVPi", "MAN SV Pionier-Lkw mit Kran"),
          "CHN": ("SXPionier", "Shaanxi Pionier-Lkw mit Kran"), "FRA": ("KeraxPi", "Kerax Pionier-Lkw mit Kran")}


MODEL4 = {}  # Kennung -> (Modelllaenge, Modellbreite), falls abweichend


def _m4_vehicles():
    out = {c: [] for c in TAG}
    for code, role, key, name, mass, hp, kmh, rng, l, w, h, wheels, ar, src, note in ENG4:
        template, module = _R4[role]
        # Modellmasse: die Pionierfamilie ist mindestens 3,74 m breit, das Planierschild verlaengert sie um rund 1,5 m;
        # die Simulation behaelt die echten Masse
        ml, mw = MODEL4.get(key, (l, max(w, 3.74) if role == "BL" else w))
        out[code].append(V("DA_Vehicle_{}_{}".format(code, key), template, name, "vehicles",
                           dict(mass_t=mass, power_hp=hp, speed_road_kmh=kmh, range_km=rng, gradient_pct=60, **arm(*ar),
                                length_m=l, width_m=w, height_m=h),
                           mdl("tracked", ml, mw, h, 0, wheels, 0.0, 0, "none"), (module, template, {}), note + "; NV-M4",
                           src=None if src == nd.MEMORY else src))
    for code, (key, name) in TRUCK4.items():
        ch, mass, hp, kmh, rng, form, l, w, h = CHASSIS[code]
        out[code].append(V("DA_Vehicle_{}_{}".format(code, key), ETR, name, "vehicles",
                           dict(mass_t=mass, power_hp=hp, speed_road_kmh=kmh, range_km=rng, gradient_pct=60, **arm(0, 0, 0, 0)),
                           mdl("wheeled", l, w, h, 3, 0, 0.0, 0, "none"), ("bg", ETR, dict(form)),
                           "Fahrgestell " + ch + "; " + EST3 + "; NV-M4"))
    return out


for _code, _rows in _m4_vehicles().items():
    VEHICLES[_code].extend(_rows)
REPLACE_M4 = [(c, _R4[r][0], "DA_Vehicle_{}_{}".format(c, k)) for c, r, k, *_ in ENG4]
REPLACE_M4 += [(c, ETR, "DA_Vehicle_{}_{}".format(c, k)) for c, (k, _) in TRUCK4.items()]


# ------------------------------------------------------------------ NV-M5 Artillerieortung, Werkstatt, Geschuetze, leichte Fahrzeuge, DEU-Luecken (2026-12-07)
RT, WS, FG, JP, SF = "DA_Vehicle_RadarTruck", "DA_Vehicle_Workshop", "DA_Vehicle_FieldGun", "DA_Vehicle_Jeep", "DA_Vehicle_SpecialForces"
TW = "Waffe von der Vorlage"
A5 = " (Abruf 2026-12-09)"
# Belege der Websuche vom 2026-12-09 (Nachtrag NV-M5); Kennung -> Quelle
SRC5 = {
    "COBRA": "en.wikipedia.org (COBRA (radar)); hensoldt.net; occar.int" + A5,
    "TPQ53": "en.wikipedia.org (AN/TPQ-53); globalsecurity.org" + A5,
    "Zoopark1M": "en.wikipedia.org (MT-LBu); tanks-encyclopedia.com" + A5,
    "MAMBA": "en.wikipedia.org (MAMBA); defenseadvancement.com" + A5,
    "M777": "en.wikipedia.org (M777 howitzer); armyrecognition.com" + A5,
    "2A65": "en.wikipedia.org (2A65 Msta-B); army-guide.com" + A5,
    "L118": "army.mod.uk (L118 Light Gun); paradata.org.uk" + A5,
    "PL96": "militaryperiscope.com (Type 96); en.wikipedia.org (2A18 D-30)" + A5,
    "TRF1": "en.wikipedia.org (TRF1); weaponsystems.net; army-guide.com" + A5,
    "JLTV": "en.wikipedia.org (Joint Light Tactical Vehicle); militaryvehiclesdata.com" + A5,
    "UAZ469": "en.wikipedia.org (UAZ-469); auto-data.net" + A5,
    "LRWolf": "en.wikipedia.org (Land Rover Wolf)" + A5,
    "BJ2022": "en.wikipedia.org (BJ2022)" + A5,
    "VLTPNP": "assemblee-nationale.fr (Frage 80772); armyrecognition.com; theatrum-belli.com" + A5,
    "RWMIK": "army.mod.uk (RWMIK Land Rover); eliteukforces.info" + A5,
    "MengshiSF": "military-history.fandom.com (Dongfeng EQ2050); dongfeng.su" + A5,
    "VPS2": "armyrecognition.com (VPS 2, 2019); joint-forces.com" + A5,
    "MARS2": "knds.com (MARS II); bundeswehr.de; en.wikipedia.org (M270)" + A5,
    "Wiesel2Mrs": "army-technology.com (Wiesel 2); bundeswehr.de; armyrecognition.com" + A5,
    "PantherCLV": "en.wikipedia.org (Iveco LMV); thinkdefence.co.uk" + A5,
}
# Lkw-Aufbauten auf dem nationalen Fahrgestell: (Staat, Vorlage, Kennung, Bezeichnung, Notiz)
TRUCK5 = [
    ("DEU", RT, "COBRA", "COBRA Artillerieortungsradar", "Muster belegt (Deutschland, Frankreich, Grossbritannien; seit 2005); real auf MAN-Lkw, hier HX 2"),
    ("USA", RT, "TPQ53", "AN/TPQ-53 Artillerieortungsradar (FMTV)", "Muster belegt; real auf zwei M1083 FMTV (Antenne/Generator und Bedienkabine), hier ein Fahrzeug"),
    ("RUS", RT, "Zoopark1M", "1L219M Zoopark-1M", "Muster belegt; real auf MT-LBu (Ketten), hier Lkw-Familie"),
    ("GBR", RT, "MAMBA", "MAMBA Artillerieortungsradar", "Muster belegt (ARTHUR); real auf Bv206 (Ketten, Fahrgestell nicht einzeln bestaetigt), hier Lkw-Familie"),
    ("CHN", RT, "SLC2", "SLC-2 Artillerieortungsradar", "Muster nicht belegt (Websuche 2026-12-09 ohne Treffer)"),
    ("FRA", RT, "COBRA", "COBRA Artillerieortungsradar", "Muster belegt (gemeinsam mit Deutschland und Grossbritannien entwickelt); Fahrgestell hier Kerax"),
    ("USA", WS, "FMTVWerk", "FMTV Werkstattwagen", "Muster Gedaechtnis"),
    ("RUS", WS, "MTOAT", "MTO-AT-M1 Werkstattwagen (KamAZ)", "Muster Gedaechtnis"),
    ("GBR", WS, "MANSVWerk", "MAN SV Werkstattwagen (REME)", "Muster Gedaechtnis"),
    ("CHN", WS, "SXWerk", "Shaanxi Werkstattwagen", "Typenbezeichnung nicht belegt"),
    ("FRA", WS, "KeraxWerk", "Kerax Werkstattwagen", "Typenbezeichnung nicht belegt"),
]
# Einzelmuster: (Staat, Vorlage, Kennung, Bezeichnung, t, PS, km/h, km, Modell, Stil, Panzerung, Notiz)
ONE5 = [
    ("USA", FG, "M777", "M777A2 155 mm", 4.2, 0, 0, 0, mdl("wheeled", 9.50, 2.77, 2.26, 1, 0, 5.10, 155, "none"), ("bg2", FG, {}),
     (5, 5, 5, 0), "Masse 4,2 t und Marschlaenge 9,5 m belegt (Quellen 4,1-4,57 t); Rohr 5,08 m; " + TW + " (Kaliber im Modell)"),
    ("RUS", FG, "2A65", "2A65 Msta-B 152 mm", 7.0, 0, 0, 0, mdl("wheeled", 12.70, 2.34, 2.52, 1, 0, 7.20, 152, "none"), ("bg2", FG, {}),
     (5, 5, 5, 0), "Masse 7,0 t (Marsch; Gefecht 6,8 t), Laenge 12,7 m und Rohr 7,2 m belegt; " + TW),
    ("GBR", FG, "L118", "L118 Light Gun 105 mm", 1.86, 0, 0, 0, mdl("wheeled", 6.10, 1.78, 2.13, 1, 0, 3.20, 105, "none"), ("bg2", FG, {}),
     (5, 5, 5, 0), "1858 kg, Breite 1,78 m, Hoehe 2,13 m belegt (MoD); Modelllaenge gekuerzt; " + TW),
    ("CHN", FG, "PL96", "PL-96 122 mm", 3.2, 0, 0, 0, mdl("wheeled", 5.40, 1.95, 1.66, 1, 0, 4.90, 122, "none"), ("bg2", FG, {}),
     (5, 5, 5, 0), "Nachbau der D-30 belegt; Masse nach der D-30 (3,15-3,2 t); " + TW),
    ("FRA", FG, "TRF1", "TR-F1 155 mm", 10.75, 0, 0, 0, mdl("wheeled", 10.00, 3.10, 2.10, 1, 0, 6.20, 155, "none"), ("bg2", FG, {}),
     (5, 5, 5, 0), "10,75 t, Laenge 10 m (Feuerstellung), Rohr 6,2 m belegt; Hilfsantrieb nicht nachgebildet; " + TW),
    ("USA", JP, "JLTV", "M1278A1 JLTV (Waffentraeger)", 6.4, 340, 110, 480, mdl("wheeled", 6.20, 2.50, 2.60, 2, 0, 0.0, 0, "station"),
     ("bg", JP, {"roof": 2.20}), (25, 20, 15, 10), "110 km/h und 480 km belegt; Leergewicht rund 6,1 t, Gesamt 10,2 t; Leistung 340-365 PS (Quellen uneinig); " + TW),
    ("RUS", JP, "UAZ469", "UAZ-469", 2.3, 75, 100, 650, mdl("wheeled", 4.03, 1.79, 2.05, 2, 0, 0.0, 0, "station"),
     ("bg", JP, {"roof": 1.65}), (0, 0, 0, 0), "75 PS, 100 km/h, Gesamtmasse 2,29 t belegt; Reichweite aus 78 l und 12 l/100 km abgeleitet; " + TW),
    ("GBR", JP, "LRWolf", "Land Rover Wolf", 3.0, 111, 120, 510, mdl("wheeled", 4.60, 1.80, 2.00, 2, 0, 0.0, 0, "station"),
     ("bg", JP, {}), (0, 0, 0, 0), "300Tdi 111 PS und 510 km belegt; Masse beladen (leer 1,6 t); Hoechstgeschwindigkeit Gedaechtnis (Quelle 160 km/h unplausibel); " + TW),
    ("CHN", JP, "BJ2022", "BJ2022 Yongshi", 2.3, 140, 140, 600, mdl("wheeled", 4.75, 1.92, 1.95, 2, 0, 0.0, 0, "station"),
     ("bg", JP, {}), (0, 0, 0, 0), "3,0-l-Diesel 140 PS belegt (seit 2007 bei der PLA); Masse/Geschwindigkeit Gedaechtnis; " + TW),
    ("FRA", JP, "VLTPNP", "VLTP-NP (Ford Everest, ACMAT)", 3.5, 150, 150, 800, mdl("wheeled", 5.36, 1.85, 1.82, 2, 0, 0.0, 0, "station"),
     ("bg", JP, {}), (0, 0, 0, 0), "Nachfolger des P4: Ford Everest von ACMAT (3700 Stueck), davor 1000 Ford Ranger; 150 PS und 3,5 t belegt; Geschwindigkeit/Reichweite Gedaechtnis; " + TW),
    ("GBR", SF, "RWMIK", "Land Rover RWMIK (Waffentraeger)", 4.7, 111, 110, 500, mdl("wheeled", 4.70, 1.85, 2.10, 2, 0, 0.0, 0, "station"),
     ("bg2", SF, {}), (5, 5, 5, 0), "Gefechtsmasse 4,7 t und 300Tdi 111 PS belegt; " + TW),
    ("CHN", SF, "MengshiSF", "Mengshi EQ2050 (Spezialkraefte)", 4.5, 190, 125, 600, mdl("wheeled", 4.90, 2.20, 2.00, 2, 0, 0.0, 0, "station"),
     ("bg2", SF, {}), (5, 5, 5, 0), "Leergewicht 3,25 t, 115-135 km/h, rund 200 PS belegt; Masse beladen; Typenzuordnung Spezialkraefte Gedaechtnis; " + TW),
    ("FRA", SF, "VPS2", "VPS 2 (Vehicule Patrouille Speciale 2)", 6.0, 215, 110, 800, mdl("wheeled", 5.20, 2.20, 2.00, 2, 0, 0.0, 0, "station"),
     ("bg2", SF, {}), (5, 5, 5, 0), "Muster belegt (seit 2019, bis 6 Soldaten, Ersatz des VPS auf Mercedes G); Hersteller und Werte nicht belegt (Schaetzung); " + TW),
    ("DEU", "DA_Vehicle_MLRS", "MARS2", "Mittleres Artillerieraketensystem MARS II", 26, 500, 64, 480,
     mdl("tracked", 6.97, 2.97, 2.62, 0, 6, 0.0, 0, "station"), ("bg", "DA_Vehicle_MLRS", {}), (15, 12, 10, 8),
     "M270-Fahrgestell; Motor 368 kW (500 PS) und 3 Mann belegt (KNDS); Masse 26 t, 64 km/h, 480 km nach M270A1; " + TW),
    ("DEU", "DA_Vehicle_MortarCarrier", "Wiesel2Mrs", "Wiesel 2 leichter Panzermoerser 120 mm", 4.8, 110, 70, 550,
     mdl("tracked", 4.80, 1.90, 2.20, 0, 4, 1.6, 120, "station"), ("bv4", "DA_Vehicle_DEU_Wiesel1TOW", {"seats": 4}), (10, 8, 6, 5),
     "Wiesel 2 rund 4,8 t, 70 km/h, 3 Mann, Moerser 6 km belegt; Leistung 86-109 PS (Quellen uneinig); Reichweite Gedaechtnis; " + TW),
    ("GBR", "DA_Vehicle_ATGMCarrier", "PantherCLV", "Panther CLV (Waffentraeger)", 7.0, 190, 130, 500,
     mdl("wheeled", 5.50, 2.20, 2.00, 2, 0, 0.0, 0, "station"), ("bg", "DA_Vehicle_ATGMCarrier", {"roof": 1.50}), (20, 15, 10, 8),
     "Iveco LMV; 185-190 PS, 130 km/h, 500 km, 6,5-7 t belegt; " + TW),
]


def _m5_vehicles():
    out = {c: [] for c in TAG}
    for code, template, key, name, note in TRUCK5:
        ch, mass, hp, kmh, rng, form, l, w, h = CHASSIS[code]
        module = "bg2"
        out[code].append(V("DA_Vehicle_{}_{}".format(code, key), template, name, "vehicles",
                           dict(mass_t=mass, power_hp=hp, speed_road_kmh=kmh, range_km=rng, gradient_pct=60, **arm(0, 0, 0, 0)),
                           mdl("wheeled", l, w, h, 3, 0, 0.0, 0, "none"), (module, template, dict(form)),
                           "Fahrgestell " + ch + "; " + note + "; " + EST3 + "; NV-M5", src=SRC5.get(key)))
    for code, template, key, name, mass, hp, kmh, rng, model, style, ar, note in ONE5:
        data = dict(mass_t=mass, **arm(*ar))
        if hp:
            data.update(power_hp=hp, speed_road_kmh=kmh, range_km=rng, gradient_pct=60)
        out[code].append(V("DA_Vehicle_{}_{}".format(code, key), template, name, "vehicles", data, model, style, note + "; NV-M5",
                           src=SRC5.get(key)))
    return out


for _code, _rows in _m5_vehicles().items():
    VEHICLES[_code].extend(_rows)
REPLACE_M5 = [(c, t, "DA_Vehicle_{}_{}".format(c, k)) for c, t, k, *_ in TRUCK5] + [(c, t, "DA_Vehicle_{}_{}".format(c, k)) for c, t, k, *_ in ONE5]


# ------------------------------------------------------------------ Ersetzung allgemein -> national (alle Ebenen)
REPLACE = [
    ("DEU", "DA_Vehicle_SAMCommand", "DA_Vehicle_DEU_TRML4D"),
    ("DEU", "DA_Vehicle_SAMLauncher", "DA_Vehicle_DEU_IRIST_SLM"),
    ("USA", "DA_Vehicle_SAMCommand", "DA_Vehicle_USA_Sentinel"),
    ("RUS", "DA_Vehicle_SAMCommand", "DA_Vehicle_RUS_Kupol"),
    ("GBR", "DA_Vehicle_SAMCommand", "DA_Vehicle_GBR_GiraffeAMB"),
    ("CHN", "DA_Vehicle_SAMCommand", "DA_Vehicle_CHN_HQ16Radar"),
    ("FRA", "DA_Vehicle_SAMCommand", "DA_Vehicle_FRA_GM200"),
]
REPLACE += REPLACE_M3 + REPLACE_M4 + REPLACE_M5  # NV-M3 bis NV-M5
# Vorhandene Staatsersatz-Zeilen umstellen: allgemeines Startgeraet = System mittlerer Reichweite (das strategische
# System steht ausdruecklich in seinen Gliederungen) - (Staat, allgemein) -> national
REPLACE_PATCH = {
    ("USA", "DA_Vehicle_SAMLauncher"): "DA_Vehicle_USA_NASAMS",
    ("CHN", "DA_Vehicle_SAMLauncher"): "DA_Vehicle_CHN_HQ16",
    ("FRA", "DA_Vehicle_SAMLauncher"): "DA_Vehicle_FRA_VLMICA",
}

# ------------------------------------------------------------------ Zellen vorhandener Zeilen
NOTE_ADD = "Waffe national (NV-M1)"
PATCH = {
    "vehicles.csv": {
        "DA_Vehicle_DEU_Patriot": dict(main_weapon="DA_Weapon_DEU_PAC2"),
        "DA_Vehicle_DEU_IRIST_SLM": dict(main_weapon="DA_Weapon_DEU_IRISTSL"),
        "DA_Vehicle_USA_M903": dict(main_weapon="DA_Weapon_USA_PAC2"),
        "DA_Vehicle_RUS_TorM2K": dict(main_weapon="DA_Weapon_RUS_9M338"),
        "DA_Vehicle_GBR_SkySabre": dict(main_weapon="DA_Weapon_GBR_CAMM"),
        "DA_Vehicle_GBR_StormerHVM": dict(main_weapon="DA_Weapon_GBR_Starstreak"),
        "DA_Vehicle_CHN_HQ9": dict(main_weapon="DA_Weapon_CHN_HQ9B"),
        "DA_Vehicle_FRA_SAMPT": dict(main_weapon="DA_Weapon_FRA_Aster30"),
        "DA_Vehicle_FRA_SDSA": dict(main_weapon="DA_Weapon_FRA_Mistral3"),
    },
    "soldiers.csv": {
        "DA_Unit_DEU_Flugabwehrschuetze": dict(primary_weapon="DA_Weapon_DEU_Stinger"),
        "DA_Unit_USA_AirDefense": dict(primary_weapon="DA_Weapon_USA_Stinger"),
        "DA_Unit_RUS_Zenitchik": dict(primary_weapon="DA_Weapon_RUS_Verba"),
        "DA_Unit_GBR_AirDefence": dict(primary_weapon="DA_Weapon_GBR_Starstreak"),
        "DA_Unit_CHN_AirDefense": dict(primary_weapon="DA_Weapon_CHN_QW2"),
        "DA_Unit_FRA_TireurMistral": dict(primary_weapon="DA_Weapon_FRA_Mistral3"),
    },
}
# Gliederungen: zusaetzliche Ersetzungen (werden an replace angehaengt; die Zeile wandert ans Dateiende)
ORG_PATCH = {
    "DA_Org_DEU_PatriotStff": "DA_Org_LwSAMCommandCrew=DA_Org_DEU_PatriotFeLt",
    "DA_Org_DEU_IRISTFeEh": "DA_Org_LwSAMCommandCrew=DA_Org_DEU_IRISTFeLt",
    "DA_Org_USA_PatriotBtry": "DA_Org_LwSAMCommandCrew=DA_Org_USA_PatriotECS",
    "DA_Org_GBR_PatriotBtry": "DA_Org_LwSAMCommandCrew=DA_Org_GBR_SkySabreFCC",
    "DA_Org_CHN_PatriotBtry": "DA_Org_LwSAMCommandCrew=DA_Org_CHN_HT233Crew",
    "DA_Org_FRA_PatriotBtry": "DA_Org_LwSAMCommandCrew=DA_Org_FRA_GF300Crew",
}

# ------------------------------------------------------------------ Gliederungen
# (id, Staat, allgemeine Vorlage, Bezeichnung, Kurzname, Katalog, replace "alt=neu;...")
# Reihenfolge = Bezugsreihenfolge (Trupp vor Zug vor Batterie vor Bataillon).
AD, LW = "MilSim.Branch.AirDefense", "MilSim.Branch.AirForceAirDefense"
ORGS = [
    # --- DEU
    ("DA_Org_DEU_FlgFstTrp", "DEU", "DA_Org_TeamManpads", "Fliegerfausttrupp Stinger", "FlgFstTrp", 1, ""),
    ("DA_Org_DEU_FlgFstZg", "DEU", "DA_Org_ManpadsZg", "Fliegerfaustzug Stinger", "FlgFstZg", 1,
     "DA_Org_TeamManpads=DA_Org_DEU_FlgFstTrp"),
    ("DA_Org_DEU_OzelotTrp", "DEU", "DA_Org_AAGunCrew", "Waffentraeger Ozelot", "Ozelot", 1, "DA_Vehicle_AAGun=DA_Vehicle_DEU_Ozelot"),
    ("DA_Org_DEU_OzelotZg", "DEU", "DA_Org_FlaZg", "Flugabwehrzug Ozelot", "FlaZg Ozelot", 1, "DA_Org_AAGunCrew=DA_Org_DEU_OzelotTrp"),
    ("DA_Org_DEU_TRMLTrp", "DEU", "DA_Org_SAMCommandCrew", "Radartrupp TRML-4D", "TRML-4D", 1, ""),
    ("DA_Org_DEU_OzelotBttr", "DEU", "DA_Org_FlaRakBttr", "Leichte Flugabwehrbatterie Ozelot", "lFlaBttr", 1,
     "DA_Org_FlaZg=DA_Org_DEU_OzelotZg"),
    ("DA_Org_DEU_FlaBtl", "DEU", "DA_Org_FlaBtl", "Heeresflugabwehrbataillon (Skyranger 30)", "HFlaBtl", 1,
     "DA_Org_FlaRakBttr=DA_Org_DEU_FlaBttr;DA_Org_ManpadsZg=DA_Org_DEU_FlgFstZg"),
    ("DA_Org_DEU_IRISTFeLt", "DEU", "DA_Org_LwSAMCommandCrew", "Feuerleitung IRIS-T SLM (TRML-4D)", "FeLt IRIS-T", 1, ""),
    ("DA_Org_DEU_PatriotFeLt", "DEU", "DA_Org_LwSAMCommandCrew", "Feuerleitstand und Radar Patriot", "FeLt Patriot", 1,
     "DA_Vehicle_SAMCommand=DA_Vehicle_DEU_PatriotRS"),
    # --- USA
    ("DA_Org_USA_StingerTm", "USA", "DA_Org_TeamManpads", "Stinger Team", "Stinger Tm", 1, ""),
    ("DA_Org_USA_StingerPlt", "USA", "DA_Org_ManpadsZg", "MANPADS Platoon", "MANPADS Plt", 1, "DA_Org_TeamManpads=DA_Org_USA_StingerTm"),
    ("DA_Org_USA_AvengerTm", "USA", "DA_Org_AAGunCrew", "Avenger Team", "Avenger", 1, "DA_Vehicle_AAGun=DA_Vehicle_USA_Avenger"),
    ("DA_Org_USA_AvengerPlt", "USA", "DA_Org_FlaZg", "Avenger Platoon", "Avenger Plt", 1, "DA_Org_AAGunCrew=DA_Org_USA_AvengerTm"),
    ("DA_Org_USA_SentinelTm", "USA", "DA_Org_SAMCommandCrew", "Sentinel Radar Team", "Sentinel", 1, ""),
    ("DA_Org_USA_AvengerBtry", "USA", "DA_Org_FlaRakBttr", "Avenger Battery", "Avenger Btry", 1, "DA_Org_FlaZg=DA_Org_USA_AvengerPlt"),
    ("DA_Org_USA_NASAMSLnch", "USA", "DA_Org_SAMLauncherCrew", "NASAMS Launcher Crew", "NASAMS LCHR", 1, ""),
    ("DA_Org_USA_NASAMSFU", "USA", "DA_Org_SAMFireUnit", "NASAMS Fire Unit", "NASAMS FU", 1, "DA_Org_SAMLauncherCrew=DA_Org_USA_NASAMSLnch"),
    ("DA_Org_USA_NASAMSBtry", "USA", "DA_Org_SAMBttr", "NASAMS Battery", "NASAMS Btry", 1, "DA_Org_SAMFireUnit=DA_Org_USA_NASAMSFU"),
    ("DA_Org_USA_SHORADBn", "USA", "DA_Org_FlaBtl", "M-SHORAD Battalion", "SHORAD Bn", 1,
     "DA_Org_FlaRakBttr=DA_Org_USA_MSHORADBtry;DA_Org_ManpadsZg=DA_Org_USA_StingerPlt"),
    ("DA_Org_USA_PatriotECS", "USA", "DA_Org_LwSAMCommandCrew", "Patriot Radar and Engagement Control Station", "Patriot ECS", 1,
     "DA_Vehicle_SAMCommand=DA_Vehicle_USA_MPQ65"),
    # --- RUS
    ("DA_Org_RUS_VerbaOtd", "RUS", "DA_Org_TeamManpads", "Otdelenie PZRK Verba", "PZRK", 1, ""),
    ("DA_Org_RUS_VerbaVzv", "RUS", "DA_Org_ManpadsZg", "Vzvod PZRK Verba", "Vzv PZRK", 1, "DA_Org_TeamManpads=DA_Org_RUS_VerbaOtd"),
    ("DA_Org_RUS_StrelaTrp", "RUS", "DA_Org_AAGunCrew", "Boevaya mashina Strela-10M3", "Strela-10", 1,
     "DA_Vehicle_AAGun=DA_Vehicle_RUS_Strela10M3"),
    ("DA_Org_RUS_StrelaVzv", "RUS", "DA_Org_FlaZg", "Vzvod Strela-10M3", "Vzv Strela", 1, "DA_Org_AAGunCrew=DA_Org_RUS_StrelaTrp"),
    ("DA_Org_RUS_KupolTrp", "RUS", "DA_Org_SAMCommandCrew", "Radar 9S18M1 Kupol", "Kupol", 1, ""),
    ("DA_Org_RUS_StrelaBttr", "RUS", "DA_Org_FlaRakBttr", "Zenitnaya raketnaya batareya Strela-10M3", "ZRBatr Strela", 1,
     "DA_Org_FlaZg=DA_Org_RUS_StrelaVzv"),
    ("DA_Org_RUS_PantsirTrp", "RUS", "DA_Org_AAGunCrew", "Boevaya mashina Pantsir-S1", "Pantsir", 1,
     "DA_Vehicle_AAGun=DA_Vehicle_RUS_PantsirS1"),
    ("DA_Org_RUS_PantsirVzv", "RUS", "DA_Org_FlaZg", "Vzvod Pantsir-S1", "Vzv Pantsir", 1, "DA_Org_AAGunCrew=DA_Org_RUS_PantsirTrp"),
    ("DA_Org_RUS_PantsirBttr", "RUS", "DA_Org_FlaRakBttr", "Batareya Pantsir-S1", "Batr Pantsir", 1, "DA_Org_FlaZg=DA_Org_RUS_PantsirVzv"),
    ("DA_Org_RUS_BukTrp", "RUS", "DA_Org_AAGunCrew", "Samokhodnaya ognevaya ustanovka Buk-M3", "SOU Buk", 1,
     "DA_Vehicle_AAGun=DA_Vehicle_RUS_BukM3"),
    ("DA_Org_RUS_BukVzv", "RUS", "DA_Org_FlaZg", "Vzvod Buk-M3", "Vzv Buk", 1, "DA_Org_AAGunCrew=DA_Org_RUS_BukTrp"),
    ("DA_Org_RUS_BukBttr", "RUS", "DA_Org_FlaRakBttr", "Zenitnaya raketnaya batareya Buk-M3", "ZRBatr Buk", 1,
     "DA_Org_FlaZg=DA_Org_RUS_BukVzv"),
    ("DA_Org_RUS_BukDiv", "RUS", "DA_Org_FlaBtl", "Zenitny raketny divizion Buk-M3", "ZRDN Buk", 1,
     "DA_Org_FlaRakBttr=DA_Org_RUS_BukBttr;DA_Org_ManpadsZg=DA_Org_RUS_VerbaVzv"),
    ("DA_Org_RUS_S400PU", "RUS", "DA_Org_LwSAMLauncherCrew", "Puskovaya ustanovka S-400", "PU S-400", 1,
     "DA_Vehicle_SAMLauncher=DA_Vehicle_RUS_S400TEL"),
    ("DA_Org_RUS_S400RPN", "RUS", "DA_Org_LwSAMCommandCrew", "Radar 92N6E i KP (S-400)", "RPN S-400", 1,
     "DA_Vehicle_SAMCommand=DA_Vehicle_RUS_92N6E"),
    ("DA_Org_RUS_S400RLO", "RUS", "DA_Org_LwSAMCommandCrew", "Radar obnaruzheniya 96L6E (S-400)", "RLO S-400", 1,
     "DA_Vehicle_SAMCommand=DA_Vehicle_RUS_96L6E"),
    ("DA_Org_RUS_S400Div", "RUS", "DA_Org_LwSAMSquadron", "Zenitny raketny divizion S-400", "ZRDN S-400", 1,
     "DA_Org_LwSAMCommandCrew=DA_Org_RUS_S400RPN;DA_Org_LwSAMLauncherCrew=DA_Org_RUS_S400PU"),
    ("DA_Org_RUS_S400Polk", "RUS", "DA_Org_LwSAMBtl", "Zenitny raketny polk S-400", "ZRP S-400", 1,
     "DA_Org_LwSAMCommandCrew=DA_Org_RUS_S400RLO;DA_Org_LwSAMSquadron=DA_Org_RUS_S400Div"),
    # --- GBR
    ("DA_Org_GBR_HVMDet", "GBR", "DA_Org_TeamManpads", "Starstreak LML Detachment", "HVM Det", 1, ""),
    ("DA_Org_GBR_HVMTp", "GBR", "DA_Org_ManpadsZg", "Starstreak Troop", "HVM Tp", 1, "DA_Org_TeamManpads=DA_Org_GBR_HVMDet"),
    ("DA_Org_GBR_GiraffeDet", "GBR", "DA_Org_SAMCommandCrew", "Giraffe AMB Detachment", "Giraffe", 1, ""),
    ("DA_Org_GBR_ADRegt", "GBR", "DA_Org_FlaBtl", "Air Defence Regiment (Stormer)", "AD Regt", 1,
     "DA_Org_FlaRakBttr=DA_Org_GBR_MSHORADBtry;DA_Org_ManpadsZg=DA_Org_GBR_HVMTp"),
    ("DA_Org_GBR_SkySabreFCC", "GBR", "DA_Org_LwSAMCommandCrew", "Sky Sabre Fire Control (Giraffe AMB)", "Sky Sabre FCC", 1, ""),
    # --- CHN
    ("DA_Org_CHN_QW2Team", "CHN", "DA_Org_TeamManpads", "QW-2 Team", "QW-2", 1, ""),
    ("DA_Org_CHN_QW2Plt", "CHN", "DA_Org_ManpadsZg", "MANPADS Platoon QW-2", "QW-2 Plt", 1, "DA_Org_TeamManpads=DA_Org_CHN_QW2Team"),
    ("DA_Org_CHN_HQ17Crew", "CHN", "DA_Org_AAGunCrew", "HQ-17", "HQ-17", 1, "DA_Vehicle_AAGun=DA_Vehicle_CHN_HQ17"),
    ("DA_Org_CHN_HQ17Plt", "CHN", "DA_Org_FlaZg", "HQ-17 Platoon", "HQ-17 Plt", 1, "DA_Org_AAGunCrew=DA_Org_CHN_HQ17Crew"),
    ("DA_Org_CHN_HQ16RadarCrew", "CHN", "DA_Org_SAMCommandCrew", "HQ-16 Fire Control Radar", "HQ-16 FCR", 1, ""),
    ("DA_Org_CHN_HQ17Btry", "CHN", "DA_Org_FlaRakBttr", "HQ-17 Battery", "HQ-17 Btry", 1, "DA_Org_FlaZg=DA_Org_CHN_HQ17Plt"),
    ("DA_Org_CHN_HQ16Lnch", "CHN", "DA_Org_SAMLauncherCrew", "HQ-16 Launcher", "HQ-16 LCHR", 1, ""),
    ("DA_Org_CHN_HQ16FU", "CHN", "DA_Org_SAMFireUnit", "HQ-16 Fire Unit", "HQ-16 FU", 1,
     "DA_Org_SAMLauncherCrew=DA_Org_CHN_HQ16Lnch"),
    ("DA_Org_CHN_HQ16Btry", "CHN", "DA_Org_SAMBttr", "HQ-16 Battery", "HQ-16 Btry", 1, "DA_Org_SAMFireUnit=DA_Org_CHN_HQ16FU"),
    ("DA_Org_CHN_ADBn", "CHN", "DA_Org_FlaBtl", "Air Defense Battalion (HQ-17)", "AD Bn", 1,
     "DA_Org_FlaRakBttr=DA_Org_CHN_HQ17Btry;DA_Org_ManpadsZg=DA_Org_CHN_QW2Plt"),
    ("DA_Org_CHN_HT233Crew", "CHN", "DA_Org_LwSAMCommandCrew", "HT-233 Fire Control Radar (HQ-9B)", "HT-233", 1,
     "DA_Vehicle_SAMCommand=DA_Vehicle_CHN_HT233"),
    # --- FRA
    ("DA_Org_FRA_MistralEquipe", "FRA", "DA_Org_TeamManpads", "Equipe Mistral", "Eq Mistral", 1, ""),
    ("DA_Org_FRA_MistralSection", "FRA", "DA_Org_ManpadsZg", "Section Mistral", "Sec Mistral", 1,
     "DA_Org_TeamManpads=DA_Org_FRA_MistralEquipe"),
    ("DA_Org_FRA_GM200Crew", "FRA", "DA_Org_SAMCommandCrew", "Radar Ground Master 200", "GM200", 1, ""),
    ("DA_Org_FRA_MICALnch", "FRA", "DA_Org_SAMLauncherCrew", "Lanceur VL MICA", "Lnc MICA", 1, ""),
    ("DA_Org_FRA_MICAFU", "FRA", "DA_Org_SAMFireUnit", "Unite de tir VL MICA", "UT MICA", 1,
     "DA_Org_SAMLauncherCrew=DA_Org_FRA_MICALnch"),
    ("DA_Org_FRA_MICABtry", "FRA", "DA_Org_SAMBttr", "Batterie VL MICA", "Bie MICA", 1, "DA_Org_SAMFireUnit=DA_Org_FRA_MICAFU"),
    ("DA_Org_FRA_ADRegt", "FRA", "DA_Org_FlaBtl", "Regiment d'artillerie sol-air", "RASA", 1,
     "DA_Org_FlaRakBttr=DA_Org_FRA_MSHORADBtry;DA_Org_ManpadsZg=DA_Org_FRA_MistralSection"),
    ("DA_Org_FRA_GF300Crew", "FRA", "DA_Org_LwSAMCommandCrew", "Radar Ground Fire 300 (SAMP/T NG)", "GF300", 1,
     "DA_Vehicle_SAMCommand=DA_Vehicle_FRA_GF300"),
]
# Strategische Verbaende: nach den gepatchten Staffeln (ORG_PATCH), die ans Dateiende wandern
ORGS_LATE = [
    ("DA_Org_DEU_PatriotGrp", "DEU", "DA_Org_LwSAMBtl", "Flugabwehrraketengruppe Patriot", "FlaRakGrp Patriot", 1,
     "DA_Org_LwSAMCommandCrew=DA_Org_DEU_IRISTFeLt;DA_Org_LwSAMSquadron=DA_Org_DEU_PatriotStff"),
    ("DA_Org_USA_PatriotBn", "USA", "DA_Org_LwSAMBtl", "Patriot Battalion", "Patriot Bn", 1,
     "DA_Org_LwSAMCommandCrew=DA_Org_USA_PatriotECS;DA_Org_LwSAMSquadron=DA_Org_USA_PatriotBtry"),
    ("DA_Org_GBR_SkySabreRegt", "GBR", "DA_Org_LwSAMBtl", "Sky Sabre Regiment", "Sky Sabre Regt", 1,
     "DA_Org_LwSAMCommandCrew=DA_Org_GBR_SkySabreFCC;DA_Org_LwSAMSquadron=DA_Org_GBR_PatriotBtry"),
    ("DA_Org_CHN_HQ9Bn", "CHN", "DA_Org_LwSAMBtl", "HQ-9B Battalion", "HQ-9B Bn", 1,
     "DA_Org_LwSAMCommandCrew=DA_Org_CHN_HT233Crew;DA_Org_LwSAMSquadron=DA_Org_CHN_PatriotBtry"),
    ("DA_Org_FRA_SAMPTGrp", "FRA", "DA_Org_LwSAMBtl", "Escadron de defense sol-air SAMP/T NG", "EDSA SAMP/T", 1,
     "DA_Org_LwSAMCommandCrew=DA_Org_FRA_GF300Crew;DA_Org_LwSAMSquadron=DA_Org_FRA_PatriotBtry"),
]

# NV-M6 (2026-12-07): fehlende Gliederungen - Panzerbrigade, Luftlande, Panzerregiment, Kampfhubschrauberverbaende.
# Achtes Feld = Gattung ("" = die der allgemeinen Vorlage). Allgemeine Vorlagen aus Scripts/Python/add_nv6_orgs.py.
AV, AFAV = "MilSim.Branch.Aviation", "MilSim.Branch.AirForceAviation"
PZBRIG6 = {  # Staat: (Bezeichnung, Kurzname, Kampfpanzer im Namen)
    "USA": ("Armored Brigade Combat Team (panzerlastig, vereinfacht)", "ABCT (Tank)"),
    "GBR": ("Armoured Brigade (Challenger 3, vereinfacht)", "Armd Bde"),
    "CHN": ("Schwere kombinierte Brigade (ZTZ-99A, vereinfacht)", "Heavy CA Bde"),
    "FRA": ("Brigade blindee (Leclerc, vereinfacht)", "BB"),
}
ABN6 = {  # Staat: (Bataillon, Kurz, Brigade, Kurz)
    "USA": ("Airborne Infantry Battalion", "Abn Bn", "Airborne Brigade Combat Team (vereinfacht)", "Abn BCT"),
    "GBR": ("Parachute Battalion", "Para Bn", "16 Air Assault Brigade (vereinfacht)", "16 AA Bde"),
    "CHN": ("Luftlandebataillon", "LL Btl", "Luftlandebrigade (vereinfacht)", "LL Brig"),
    "FRA": ("Regiment parachutiste d'infanterie (Bataillonsstaerke)", "RPIMa", "11e brigade parachutiste (vereinfacht)", "11e BP"),
}
HELI6 = {  # Staat: (Zug, Kurz, Staffel, Kurz, Gattung)
    "DEU": ("Kampfhubschrauberzug Tiger", "KHubZg Tiger", "Kampfhubschrauberstaffel Tiger", "KHubStff Tiger", AV),
    "USA": ("Attack Platoon AH-64E", "Atk Plt", "Attack Company AH-64E", "Atk Co", AV),
    "RUS": ("Zveno Ka-52 (4)", "Zveno Ka-52", "Eskadrilya Ka-52", "VE Ka-52", AFAV),
    "GBR": ("Apache Flight", "AH Flt", "Apache Squadron", "AH Sqn", AV),
    "CHN": ("Z-10 Zug", "Z-10 Zg", "Z-10 Staffel", "Z-10 Stff", AV),
    "FRA": ("Patrouille Tigre", "Ptl Tigre", "Escadrille d'helicopteres d'attaque Tigre", "EHA Tigre", AV),
}


def _m6_orgs():
    out = []
    for c, (name, short) in PZBRIG6.items():
        recon = "DA_Org_{}_AufklKpM3A3".format(c)
        out.append(("DA_Org_{}_PzBrig".format(c), c, "DA_Org_PzBrig", name, short, 1,
                    ";".join("DA_Org_{0}=DA_Org_{1}_{2}".format(g, c, n) for g, n in
                             (("PzBtl", "PzBtl"), ("PzGrenBtl", "PzGrenBtl"), ("PiKp", "PiKp"), ("ArtBtl", "ArtBtl"),
                              ("FlaBttr", "MSHORADBtry"), ("StabsKp", "HHC"), ("VersBtl", "BSB")))
                    + ";DA_Org_AufklKp=" + recon, ""))
    for c, (bn, bns, br, brs) in ABN6.items():
        out.append(("DA_Org_{}_AbnBn".format(c), c, "DA_Org_FschJgBtl", bn, bns, 1,
                    "DA_Org_FschJgKp=DA_Org_{0}_AbnCo;DA_Org_StabsKp=DA_Org_{0}_HHC".format(c), ""))
        out.append(("DA_Org_{}_AbnBde".format(c), c, "DA_Org_FschJgBrig", br, brs, 1,
                    "DA_Org_FschJgBtl=DA_Org_{0}_AbnBn;DA_Org_StabsKp=DA_Org_{0}_HHC;DA_Org_PiKp=DA_Org_{0}_PiKp;"
                    "DA_Org_AufklKp=DA_Org_{0}_AufklKpM3A3;DA_Org_VersBtl=DA_Org_{0}_BSB".format(c), ""))
    out.append(("DA_Org_RUS_VDVBtl", "RUS", "DA_Org_FschJgBtl", "Parashyutno-desantny batalon (VDV)", "PDB", 1,
                "DA_Org_FschJgKp=DA_Org_RUS_VDVKp;DA_Org_StabsKp=DA_Org_RUS_StabsKp", ""))
    out.append(("DA_Org_RUS_TankPolk", "RUS", "DA_Org_PzRgt", "Tankovy polk (T-72B3M/T-90M, vereinfacht)", "TP", 1,
                "DA_Org_RedPzBtl=DA_Org_RUS_PzBtl;DA_Org_RedMotSchtzBtl=DA_Org_RUS_MotSchtzBtl;DA_Org_RedArtBtl=DA_Org_RUS_ArtBtl;"
                "DA_Org_FlaBttr=DA_Org_RUS_StrelaBttr;DA_Org_AufklKp=DA_Org_RUS_AufklKpBRM3K;DA_Org_PiKp=DA_Org_RUS_PiKp;"
                "DA_Org_StabsKp=DA_Org_RUS_StabsKp;DA_Org_VersBtl=DA_Org_RUS_MTOBtl", ""))
    for c, (zg, zgs, st, sts, br) in HELI6.items():
        out.append(("DA_Org_{}_KHubZg".format(c), c, "DA_Org_KHubZg", zg, zgs, 1,
                    "DA_Org_AttackHeliCrew=DA_Org_{}_AttackHeliCrew".format(c), br))
        out.append(("DA_Org_{}_KHubStaffel".format(c), c, "DA_Org_KHubStaffel", st, sts, 1,
                    "DA_Org_KHubZg=DA_Org_{}_KHubZg".format(c), br))
    return out


ORGS6 = _m6_orgs()

BRANCH = {"DA_Org_LwSAMCommandCrew": LW, "DA_Org_LwSAMLauncherCrew": LW, "DA_Org_LwSAMSquadron": LW, "DA_Org_LwSAMBtl": LW}


# ------------------------------------------------------------------ Schreiben

def ensure_column(name, column):
    path, raw, nl = nd.read(name)
    rows = nd.rows_of(raw)
    if column in rows[0]:
        return
    lines = raw.split(nl)
    while lines and lines[-1] == "":
        lines.pop()
    out = [lines[0] + "," + column] + [l if (not l or l.startswith("#")) else l + "," for l in lines[1:]]
    path.write_bytes((nl.join(out) + nl).encode("utf-8"))


def header_of(name):
    return nd.rows_of(nd.read(name)[1])[0]


def keep_not_nv(line):
    return MARK not in line


def weapons():
    ensure_column("weapons.csv", "guided_speed_mps")
    header = header_of("weapons.csv")
    lines = []
    for wid, code, wtype, name, src, note, eff, mx, speed in WEAPONS:
        row = {h: "" for h in header}
        row.update(id=wid, nation=TAG[code], type=wtype, designation=name, year="2022", source=src,
                   note="; ".join([note, "Schaden/Durchschlag/Magazin von der Vorlage", MARK]),
                   effective_range_m=str(eff), max_range_m=str(mx), guided_speed_mps=str(speed) if speed else "")
        lines.append(nd.to_line([row[h] for h in header]))
    nd.rewrite("weapons.csv", keep_not_nv, lines, None)


def vehicles():
    ensure_column("vehicles.csv", "radar_range_m")
    for file in ("vehicles", "aircraft"):  # NV-M3: Kleindrohnen stehen in aircraft.csv
        header = header_of(file + ".csv")
        lines = []
        for code, rows in VEHICLES.items():
            for v in rows:
                if v["file"] != file:
                    continue
                row = {h: "" for h in header}
                row.update(id=v["id"], nation=TAG[code], type=v["type"], designation=v["designation"], year=v["year"],
                           source=v["src"] if v["src"] != nd.MEMORY else "Gedaechtnis (Kapitel NV)",
                           note="; ".join(filter(None, [v["note"], "Panzerung Schaetzung (Spielwert)" if file == "vehicles" else "", MARK])))
                for k, val in v["data"].items():
                    assert k in row, k
                    row[k] = str(val)
                for k in ("length_m", "width_m", "height_m"):  # Abmessungen der Simulation = Modellmasse
                    row[k] = row[k] or "{:.2f}".format(v["model"][k])
                lines.append(nd.to_line([row[h] for h in header]))
        nd.rewrite(file + ".csv", keep_not_nv, lines, None)
    # Modellmasse
    path = ROOT / "Data" / "Art" / "Vehicles" / "models.csv"
    raw = path.read_bytes().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    lines = raw.split(nl)
    while lines and lines[-1] == "":
        lines.pop()
    header = nd.rows_of(lines[0])[0]
    ids = {v["id"] for rows in VEHICLES.values() for v in rows}
    kept = [l for l in lines if not any(l.startswith(i + ",") for i in ids)]
    for rows in VEHICLES.values():
        for v in rows:
            row = {h: "" for h in header}
            row.update({k: ("{:.2f}".format(val) if isinstance(val, float) else str(val)) for k, val in v["model"].items()})
            row.update(id=v["id"], source=v["src"] if v["src"] != nd.MEMORY else "Gedaechtnis (Kapitel NV)",
                       note="Masse Schaetzung bzw. Gedaechtnis (Kapitel NV); gattungstypisch frei gestaltet")
            kept.append(nd.to_line([row[h] for h in header]))
    path.write_bytes((nl.join(kept) + nl).encode("utf-8"))


def patch_cells():
    for name, table in PATCH.items():
        path, raw, nl = nd.read(name)
        lines = raw.split(nl)
        header = nd.rows_of(lines[0])[0]
        done = set()
        for i, line in enumerate(lines):
            if not line or line.startswith("#"):
                continue
            cells = nd.rows_of(line)[0]
            if cells[0] in table:
                cells += [""] * (len(header) - len(cells))
                for k, val in table[cells[0]].items():
                    cells[header.index(k)] = val
                note = cells[header.index("note")]
                if NOTE_ADD not in note:
                    cells[header.index("note")] = "; ".join(filter(None, [note, NOTE_ADD]))
                lines[i] = nd.to_line(cells)
                done.add(cells[0])
        missing = set(table) - done
        assert not missing, (name, missing)
        path.write_bytes(nl.join(lines).encode("utf-8"))


def replacements():
    path, raw, nl = nd.read("nation_replace.csv")
    lines = raw.split(nl)
    for i, line in enumerate(lines):
        if not line or line.startswith("#"):
            continue
        cells = nd.rows_of(line)[0]
        for (code, generic), national in REPLACE_PATCH.items():
            if cells[0] == TAG[code] and cells[1] == generic:
                cells[2] = national
                if len(cells) > 3 and "NV-M1" not in cells[3]:
                    cells[3] = "; ".join(filter(None, [cells[3], "umgestellt NV-M1"]))
                lines[i] = nd.to_line(cells)
    path.write_bytes(nl.join(lines).encode("utf-8"))
    new = ["# " + MARK + " (NV-M1/NV-M3): Feuerleitung/Radar, Startgeraet mittlerer Reichweite, Fuehrung/Fernmelde/EloKa/Kleindrohne, Pioniere, Artillerieortung/Werkstatt/Geschuetze/leichte Fahrzeuge je Staat"]
    new += [nd.to_line([TAG[c], g, n, MARK]) for c, g, n in REPLACE]
    nd.rewrite("nation_replace.csv", keep_not_nv, new, None)


# Staaten, deren Langstreckenflugabwehr beim Heer steht (USA Air Defense Artillery, GBR Royal Artillery)
ARMY_LRAD = {"USA", "GBR"}

# Gattungstabelle (branches.csv): Bataillon fuer die Flugabwehr - (Staat, Gattung)
BRANCH_ECHELONS = [(c, "AirDefense") for c in TAG] + [("DEU", "AirForceAirDefense"), ("FRA", "AirForceAirDefense")]
# NV-M6: weitere Ebenen (Staat, Gattung, Ebene) - Panzerbrigade fuer GBR, CHN, FRA
BRANCH_ECHELONS6 = [("GBR", "Armor", "Brigade"), ("CHN", "Armor", "Brigade"), ("FRA", "Armor", "Brigade")]


def branches():
    path, raw, nl = nd.read("branches.csv")
    lines = raw.split(nl)
    header = nd.rows_of(lines[0])[0]
    col = header.index("echelons")
    wanted = {}
    for c, b in BRANCH_ECHELONS:
        wanted.setdefault((TAG[c], b), []).append("Battalion")
    for c, b, e in BRANCH_ECHELONS6:
        wanted.setdefault((TAG[c], b), []).append(e)
    found = set()
    for i, line in enumerate(lines):
        if not line or line.startswith("#"):
            continue
        cells = nd.rows_of(line)[0]
        if (cells[0], cells[2]) in wanted:
            found.add((cells[0], cells[2]))
            parts = cells[col].split(";")
            for e in wanted[(cells[0], cells[2])]:
                if e not in parts:
                    parts.append(e)
            if ";".join(parts) != cells[col]:
                cells[col] = ";".join(parts)
                lines[i] = nd.to_line(cells)
    assert {(TAG[c], b) for c, b, e in BRANCH_ECHELONS6} <= found
    path.write_bytes(nl.join(lines).encode("utf-8"))


def org_line(header, entry):
    oid, code, template, name, short, catalog, replace = entry[:7]
    row = {h: "" for h in header}
    row.update(id=oid, nation=TAG[code], type=template, designation=name, year="2022",
               source="eigene Ableitung aus der allgemeinen Gliederung (" + MARK + ")",
               note="Staerke und Gliederung allgemein - ungeprueft; " + MARK, replace=replace, short_name=short,
               catalog=str(catalog), branch=AD if code in ARMY_LRAD else BRANCH.get(template, AD))
    if len(entry) > 7:  # NV-M6: Gattung ausdruecklich ("" = Gattung der Vorlage)
        row["branch"] = entry[7]
    return nd.to_line([row[h] for h in header])


def organizations():
    path, raw, nl = nd.read("organizations.csv")
    lines = raw.split(nl)
    while lines and lines[-1] == "":
        lines.pop()
    header = nd.rows_of(lines[0])[0]
    kept, moved = [], {}
    for line in lines:
        if MARK in line:
            continue
        cells = nd.rows_of(line)[0] if line and not line.startswith("#") else [""]
        if cells[0] in ORG_PATCH:
            cells += [""] * (len(header) - len(cells))
            col = header.index("replace")
            parts = [p for p in cells[col].split(";") if p]
            if ORG_PATCH[cells[0]] not in parts:
                parts.append(ORG_PATCH[cells[0]])
            cells[col] = ";".join(parts)
            moved[cells[0]] = nd.to_line(cells)
            continue
        kept.append(line)
    assert set(moved) == set(ORG_PATCH), set(ORG_PATCH) - set(moved)
    # keine Kommentarzeilen: import_real_data.py kennt sie nur in nation_replace.csv
    kept += [org_line(header, e) for e in ORGS]
    kept += [moved[k] for k in ORG_PATCH]  # Staffeln mit nationaler Feuerleitung (ohne Kennzeichen NV: Zeilen gehoeren den Staaten)
    kept += [org_line(header, e) for e in ORGS_LATE]
    kept += [org_line(header, e) for e in ORGS6]
    path.write_bytes((nl.join(kept) + nl).encode("utf-8"))
    return len(ORGS) + len(ORGS_LATE) + len(ORGS6)


def credits():
    """Lizenzregister: eine Zeile je Modell (eigenes Werk aus build_vehicles11.py), nach den Zeilen von build_vehicles10.py."""
    path = ROOT / "Content" / "MilSim" / "Credits" / "CREDITS.md"
    raw = path.read_bytes().decode("utf-8")
    nl = "\r\n" if "\r\n" in raw else "\n"
    lines = [l for l in raw.split(nl) if "build_vehicles11.py" not in l]
    last = max(i for i, l in enumerate(lines) if "build_vehicles10.py" in l)
    new = []
    for rows in VEHICLES.values():
        for v in rows:
            station = "; mit Stationsteil" if v["model"]["turret"] != "none" else ""
            new.append("| Fahrzeugmodell {} (gattungstypisch, frei gestaltet{}) | Data/Art/Vehicles/Source/{}.fbx | eigene Erzeugung: "
                       "Scripts/Blender/build_vehicles11.py (Blender 4.2) | Projektlizenz (eigenes Werk) | MilSim-Projekt | nein |".format(
                           v["designation"], station, v["id"]))
    lines[last + 1:last + 1] = new
    path.write_bytes(nl.join(lines).encode("utf-8"))


ROWS = VEHICLES  # fuer build_vehicles11.py

if __name__ == "__main__":
    weapons()
    vehicles()
    patch_cells()
    replacements()
    n = organizations()
    credits()
    branches()
    print("Kapitel NV: {} Waffen, {} Fahrzeuge, {} Gliederungen".format(
        len(WEAPONS), sum(len(r) for r in VEHICLES.values()), n))
