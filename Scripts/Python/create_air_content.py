"""Legt die Inhalte des Kapitels C Luftstreitkraefte an (idempotent, PLATZHALTER-Werte, docs/CONCEPT_AIR.md).

C-M1: Reichweite der vorhandenen Waffen nach oben (EMilAirReach), Flugwerte der Luftfahrzeuge (Drehfluegler, Hoehenstufe,
Taeuschkoerper).
C-M2: Luft-Boden-Waffen (DA_AirMunition_*) - Freifall-, Streu-, gelenkte, Gleit- und bunkerbrechende Bomben, ungelenkte Raketen,
      Panzerabwehr-, Anti-Radar- und Marschflugkoerper, Luft-Luft-Flugkoerper - und Beladungen (DA_AirLoadout_*).

Voraussetzung: create_phase5_content.py (DA_Vehicle_TransportHeli), create_land_content.py (Flugabwehr).
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_air_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Asset fehlt: " + path)
    return asset


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


# ---------------------------------------------------------------- C-M1 Waffen gegen Luftziele

R = unreal.MilAirReach
# Wie hoch eine Waffe wirkt: Handwaffen nur im Tiefflug, schwere MG und Maschinenkanonen bis zur normalen Hoehe,
# Flugabwehr in allen Hoehen; Panzerkanone und Steilfeuer gar nicht.
AIR_REACH = {
    "DA_Weapon_Rifle": R.NAP_OF_EARTH,
    "DA_Weapon_LMG": R.NAP_OF_EARTH,
    "DA_Weapon_PrecisionRifle": R.NAP_OF_EARTH,
    "DA_Weapon_VehicleMG": R.NAP_OF_EARTH,
    "DA_Weapon_HMG127": R.LOW,
    "DA_Weapon_GMG40": R.NAP_OF_EARTH,
    "DA_Weapon_Autocannon30": R.LOW,
    "DA_Weapon_SAM": R.HIGH,
}


def set_air_reach():
    for name, reach in AIR_REACH.items():
        weapon = load(DATA_ROOT + "/Weapons/" + name)
        stats = weapon.get_editor_property("stats")
        stats.set_editor_property("air_reach", reach)
        weapon.set_editor_property("stats", stats)
        save(weapon)
        log("Luftziele {}: {}".format(name, reach))


# ---------------------------------------------------------------- C-M1 Flugwerte

B = unreal.MilAltitudeBand
# (Asset, Drehfluegler, Hoehenstufe beim Erzeugen, Taeuschkoerpersaetze, Wirkung je Satz)
AIRCRAFT = [
    ("DA_Vehicle_TransportHeli", True, B.LOW, 4, 0.5),
]


def set_flight():
    for name, rotary, band, counter, chance in AIRCRAFT:
        vehicle = load(DATA_ROOT + "/Vehicles/" + name)
        flight = vehicle.get_editor_property("flight")
        flight.set_editor_property("rotary_wing", rotary)
        flight.set_editor_property("default_band", band)
        flight.set_editor_property("countermeasures", counter)
        flight.set_editor_property("countermeasure_chance", chance)
        vehicle.set_editor_property("flight", flight)
        save(vehicle)
        log("Flugwerte {}: {} Taeuschkoerpersaetze".format(name, counter))


# ---------------------------------------------------------------- C-M2 Luft-Boden-Waffen

MUNITION_FOLDER = DATA_ROOT + "/AirMunitions"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
K = unreal.MilAirMunitionKind
GD = unreal.MilAirGuidance


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return asset_tools.create_asset(name, folder, cls, factory)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def blast(damage, lethal_m, frag_m, suppression=0.9):
    b = unreal.MilGrenadeParams()
    b.set_editor_property("damage", damage)
    b.set_editor_property("lethal_radius", lethal_m * 100.0)
    b.set_editor_property("frag_radius", frag_m * 100.0)
    b.set_editor_property("suppression", suppression)
    return b


# (Asset, Name, Art, Lenkung, Masse kg, Schaden, toedlich m, Splitter m, Durchschlag, Waffenkategorie, Grundstreuung m,
#  Submunition, Submunitionsradius m, Blindgaengeranteil, Geschwindigkeit m/s, Bauwerksfaktor)
MUNITIONS = [
    ("DA_AirMunition_Bomb250", "Freifallbombe 250 kg", K.BOMB, GD.NONE, 250.0, 400.0, 15.0, 45.0, 120.0, "Explosive", 30.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_Bomb500", "Freifallbombe 500 kg", K.BOMB, GD.NONE, 500.0, 700.0, 22.0, 65.0, 180.0, "Explosive", 35.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_Bomb1000", "Freifallbombe 1000 kg", K.BOMB, GD.NONE, 1000.0, 1100.0, 30.0, 90.0, 250.0, "Explosive", 40.0, 0, 0.0, 0.0, 0.0, 1.2),
    ("DA_AirMunition_LGB500", "Gelenkte Bombe 500 kg (Laser)", K.BOMB, GD.LASER, 500.0, 700.0, 22.0, 65.0, 200.0, "Explosive", 5.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_GPS500", "Gelenkte Bombe 500 kg (Koordinate)", K.BOMB, GD.COORDINATE, 500.0, 700.0, 22.0, 65.0, 200.0, "Explosive", 8.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_Glide", "Gleitbombe (Abstandswaffe)", K.BOMB, GD.COORDINATE, 500.0, 700.0, 22.0, 65.0, 200.0, "Explosive", 10.0, 0, 0.0, 0.0, 15000.0, 1.0),
    ("DA_AirMunition_Cluster", "Streubombe", K.CLUSTER_BOMB, GD.NONE, 400.0, 500.0, 8.0, 20.0, 40.0, "Explosive", 35.0, 40, 60.0, 0.1, 0.0, 1.0),
    ("DA_AirMunition_BunkerBuster", "Bunkerbrechende Bombe", K.BUNKER_BUSTER, GD.LASER, 900.0, 900.0, 10.0, 25.0, 900.0, "AntiTank", 6.0, 0, 0.0, 0.0, 0.0, 3.0),
    ("DA_AirMunition_Rocket", "Ungelenkte Rakete (Behaelter)", K.ROCKET, GD.NONE, 10.0, 120.0, 6.0, 18.0, 60.0, "Explosive", 25.0, 0, 0.0, 0.0, 60000.0, 1.0),
    ("DA_AirMunition_ATGM", "Panzerabwehr-Flugkoerper (Luft-Boden)", K.MISSILE, GD.LASER, 50.0, 250.0, 4.0, 10.0, 800.0, "AntiTank", 3.0, 0, 0.0, 0.0, 30000.0, 1.0),
    ("DA_AirMunition_ARM", "Anti-Radar-Flugkoerper", K.MISSILE, GD.ANTI_RADIATION, 300.0, 400.0, 8.0, 25.0, 150.0, "Explosive", 6.0, 0, 0.0, 0.0, 60000.0, 1.0),
    ("DA_AirMunition_Cruise", "Marschflugkoerper", K.CRUISE_MISSILE, GD.COORDINATE, 1200.0, 1200.0, 25.0, 70.0, 400.0, "Explosive", 8.0, 0, 0.0, 0.0, 25000.0, 2.0),
    ("DA_AirMunition_AAMShort", "Luft-Luft-Flugkoerper (kurz, IR)", K.AIR_TO_AIR, GD.INFRARED, 90.0, 300.0, 5.0, 12.0, 100.0, "Explosive", 4.0, 0, 0.0, 0.0, 80000.0, 1.0),
    ("DA_AirMunition_AAMMedium", "Luft-Luft-Flugkoerper (mittel, Radar)", K.AIR_TO_AIR, GD.RADAR, 150.0, 350.0, 6.0, 15.0, 120.0, "Explosive", 5.0, 0, 0.0, 0.0, 100000.0, 1.0),
]


def create_munitions():
    for (name, display, kind, guidance, mass, damage, lethal, frag, pen, weapon_class, dispersion, subs, sub_radius, duds, speed,
         structure) in MUNITIONS:
        asset = get_or_create(MUNITION_FOLDER, name, unreal.MilAirMunitionDefinition)
        asset.set_editor_property("display_name", unreal.Text(display))
        asset.set_editor_property("kind", kind)
        asset.set_editor_property("guidance", guidance)
        asset.set_editor_property("mass_kg", mass)
        asset.set_editor_property("blast", blast(damage, lethal, frag))
        asset.set_editor_property("penetration", pen)
        asset.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass." + weapon_class))
        asset.set_editor_property("base_dispersion", dispersion * 100.0)
        asset.set_editor_property("submunitions", subs)
        asset.set_editor_property("submunition_radius", sub_radius * 100.0)
        asset.set_editor_property("dud_fraction", duds)
        asset.set_editor_property("speed", speed)
        asset.set_editor_property("structure_damage_factor", structure)
        save(asset)
        log("Luftmunition {}".format(display))


# (Asset, Name, Eintraege [(Munition, Anzahl)], Rollen)
LOADOUTS = [
    ("DA_AirLoadout_AntiTank", "Panzerjagd", [("DA_AirMunition_ATGM", 8)], ["AttackHelo", "CAS"]),
    ("DA_AirLoadout_GroundAttack", "Erdkampf", [("DA_AirMunition_Rocket", 14), ("DA_AirMunition_Bomb250", 4)], ["CAS", "AttackHelo"]),
    ("DA_AirLoadout_Interdiction", "Abriegelung", [("DA_AirMunition_LGB500", 4), ("DA_AirMunition_GPS500", 2)], ["TacticalBomber", "Fighter"]),
    ("DA_AirLoadout_SEAD", "Flugabwehrbekaempfung", [("DA_AirMunition_ARM", 2), ("DA_AirMunition_GPS500", 2)], ["TacticalBomber", "ElectronicWarfare"]),
    ("DA_AirLoadout_CarpetBombing", "Bombenteppich", [("DA_AirMunition_Bomb500", 24)], ["StrategicBomber", "Bomber"]),
    ("DA_AirLoadout_Standoff", "Abstandswaffen", [("DA_AirMunition_Cruise", 4), ("DA_AirMunition_Glide", 4)], ["StrategicBomber"]),
    ("DA_AirLoadout_AreaAttack", "Flaechenangriff", [("DA_AirMunition_Cluster", 4)], ["CAS", "TacticalBomber"]),
    ("DA_AirLoadout_Bunker", "Bunkerbekaempfung", [("DA_AirMunition_BunkerBuster", 2)], ["TacticalBomber", "StrategicBomber"]),
]


def create_loadouts():
    for name, display, entries, roles in LOADOUTS:
        asset = get_or_create(MUNITION_FOLDER, name, unreal.MilAirLoadout)
        asset.set_editor_property("display_name", unreal.Text(display))
        items = []
        for munition, count in entries:
            entry = unreal.MilAirLoadoutEntry()
            entry.set_editor_property("munition", load(MUNITION_FOLDER + "/" + munition))
            entry.set_editor_property("count", count)
            items.append(entry)
        asset.set_editor_property("entries", items)
        asset.set_editor_property("roles", [make_tag("MilSim.VehicleRole." + r) for r in roles])
        save(asset)
        log("Beladung {} ({} Waffen)".format(display, sum(c for _, c in entries)))


def main():
    set_air_reach()
    set_flight()
    create_munitions()
    create_loadouts()


main()
