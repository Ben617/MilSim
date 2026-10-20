"""Legt die Inhalte des Kapitels C Luftstreitkraefte an (idempotent, PLATZHALTER-Werte, docs/CONCEPT_AIR.md).

C-M1: Reichweite der vorhandenen Waffen nach oben (EMilAirReach), Flugwerte der Luftfahrzeuge (Drehfluegler, Hoehenstufe,
Taeuschkoerper).
C-M2: Luft-Boden-Waffen (DA_AirMunition_*) - Freifall-, Streu-, gelenkte, Gleit- und bunkerbrechende Bomben, ungelenkte Raketen,
      Panzerabwehr-, Anti-Radar- und Marschflugkoerper, Luft-Luft-Flugkoerper - und Beladungen (DA_AirLoadout_*).
C-M3: Kampfhubschrauber (DA_Vehicle_AttackHeli) mit Bordkanone und Panzerabwehr-Flugkoerpern, Deckungsflug und Pop-up-Angriff;
      Besatzung als Gliederung (DA_Org_AttackHeliCrew).
C-M4: Erdkampfflugzeug (DA_Vehicle_CAS, Starrfluegler) und Fliegerleittrupp (DA_Unit_ForwardAirController, DA_Org_TeamFAC).
C-M5: Drohnen (Kleindrohne, Aufklaerungs- und Kampfdrohne, Loitering Munition, FPV) und der Drohnentrupp (DA_Org_TeamUAV).
C-M6: Bomber (taktisch, mittel, strategisch) und Abstandswaffen (Loeseweite der Gleitbombe und des Marschflugkoerpers).
C-M7: schwerer Transporthubschrauber (Chinook-Klasse) mit Lasthaken, Spezialkraeftehubschrauber, Transportflugzeug.
C-M8: Radarflugzeug, Fuehrungsflugzeug, Aufklaerungsflugzeug, Seeaufklaerer und Tankflugzeug (wirken ueber Faehigkeiten und
      Reichweiten, nicht ueber Waffen).
C-M9: Kampfflugzeug (Jagdschutz) mit Luft-Luft-Flugkoerpern und die Beladung dafuer.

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
# Abstandsweiten (C-M6): ab dieser Entfernung wird geloest, der Traeger bleibt ausserhalb der Flugabwehr
STANDOFF = {"DA_AirMunition_Glide": 1200000.0, "DA_AirMunition_Cruise": 2500000.0, "DA_AirMunition_ARM": 600000.0}
MUNITIONS = [
    ("DA_AirMunition_Bomb250", "Freifallbombe 250 kg", K.BOMB, GD.NONE, 250.0, 400.0, 15.0, 45.0, 120.0, "Explosive", 30.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_Bomb500", "Freifallbombe 500 kg", K.BOMB, GD.NONE, 500.0, 700.0, 22.0, 65.0, 180.0, "Explosive", 35.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_Bomb1000", "Freifallbombe 1000 kg", K.BOMB, GD.NONE, 1000.0, 1100.0, 30.0, 90.0, 250.0, "Explosive", 40.0, 0, 0.0, 0.0, 0.0, 1.2),
    ("DA_AirMunition_LGB500", "Gelenkte Bombe 500 kg (Laser)", K.BOMB, GD.LASER, 500.0, 700.0, 22.0, 65.0, 200.0, "Explosive", 5.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_GPS500", "Gelenkte Bombe 500 kg (Koordinate)", K.BOMB, GD.COORDINATE, 500.0, 700.0, 22.0, 65.0, 200.0, "Explosive", 8.0, 0, 0.0, 0.0, 0.0, 1.0),
    ("DA_AirMunition_Glide", "Gleitbombe (Abstandswaffe)", K.BOMB, GD.COORDINATE, 500.0, 700.0, 22.0, 65.0, 200.0, "Explosive", 10.0, 0, 0.0, 0.0, 15000.0, 1.0),
    ("DA_AirMunition_Cluster", "Streubombe", K.CLUSTER_BOMB, GD.NONE, 400.0, 500.0, 8.0, 20.0, 40.0, "Explosive", 35.0, 40, 60.0, 0.1, 0.0, 1.0),
    ("DA_AirMunition_BunkerBuster", "Bunkerbrechende Bombe", K.BUNKER_BUSTER, GD.LASER, 900.0, 900.0, 10.0, 25.0, 900.0, "AntiTank", 6.0, 0, 0.0, 0.0, 0.0, 3.0),
    ("DA_AirMunition_Rocket", "Ungelenkte Rakete (Behaelter)", K.ROCKET, GD.NONE, 10.0, 120.0, 8.0, 25.0, 60.0, "Explosive", 12.0, 0, 0.0, 0.0, 60000.0, 1.0),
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
        asset.set_editor_property("standoff_range", STANDOFF.get(name, 0.0))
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
    ("DA_AirLoadout_AirPatrol", "Jagdschutz", [("DA_AirMunition_AAMMedium", 4), ("DA_AirMunition_AAMShort", 2)], ["Fighter"]),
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


# ---------------------------------------------------------------- C-M3 Kampfhubschrauber

def seat(name, role, station=-1, exposed=False, exit_offset=(0.0, 0.0), seconds=2.0, abilities=None):
    s = unreal.MilVehicleSeatDef()
    s.set_editor_property("display_name", unreal.Text(name))
    s.set_editor_property("role", make_tag(role))
    s.set_editor_property("weapon_station", station)
    s.set_editor_property("exposed", exposed)
    s.set_editor_property("exit_offset", unreal.Vector2D(exit_offset[0], exit_offset[1]))
    s.set_editor_property("mount_seconds", seconds)
    if abilities:
        container = unreal.GameplayTagContainer()
        for a in abilities:
            result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(a))
            if result is not None:
                container = result
        s.set_editor_property("required_abilities", container)
    return s


def zone(tag, health, weight):
    z = unreal.MilVehicleZoneDef()
    z.set_editor_property("zone", make_tag(tag))
    z.set_editor_property("max_health", health)
    z.set_editor_property("hit_weight", weight)
    return z


def station_def(name, weapon, ammo, rounds, height, min_yaw=-180.0, max_yaw=180.0, prefer_vehicles=False, prefer_air=False):
    station = unreal.MilWeaponStationDef()
    station.set_editor_property("display_name", unreal.Text(name))
    station.set_editor_property("weapon", weapon)
    station.set_editor_property("traverse_degrees_per_second", 90.0)
    station.set_editor_property("min_yaw", min_yaw)
    station.set_editor_property("max_yaw", max_yaw)
    station.set_editor_property("mount_height", height)
    station.set_editor_property("prefer_vehicles", prefer_vehicles)
    station.set_editor_property("prefer_air", prefer_air)
    entry = unreal.MilAmmoLoad()
    entry.set_editor_property("ammo", ammo)
    entry.set_editor_property("rounds", rounds)
    station.set_editor_property("ammo", [entry])
    return station


def create_attack_helo():
    V = DATA_ROOT + "/Vehicles"
    heli = load(V + "/DA_Vehicle_TransportHeli")  # Vorlage fuer gemeinsame Werte
    path = V + "/DA_Vehicle_AttackHeli"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(V + "/DA_Vehicle_TransportHeli", path)
    attack = load(path)
    attack.set_editor_property("display_name", unreal.Text("Kampfhubschrauber (Platzhalter)"))
    attack.set_editor_property("dimensions", unreal.Vector(1600.0, 300.0, 380.0))
    attack.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole.AttackHelo"))
    movement = attack.get_editor_property("movement")
    movement.set_editor_property("max_speed", 8000.0)
    movement.set_editor_property("cruise_speed", 6000.0)
    attack.set_editor_property("movement", movement)
    flight = attack.get_editor_property("flight")
    flight.set_editor_property("rotary_wing", True)
    flight.set_editor_property("default_band", unreal.MilAltitudeBand.NAP_OF_EARTH)
    flight.set_editor_property("countermeasures", 8)
    flight.set_editor_property("countermeasure_chance", 0.6)
    flight.set_editor_property("pop_up_attack", True)
    flight.set_editor_property("pop_up_seconds", 10.0)
    flight.set_editor_property("pop_up_range", 400000.0)
    flight.set_editor_property("climb_rate", 900.0)
    flight.set_editor_property("descent_rate", 900.0)
    attack.set_editor_property("flight", flight)
    # Besatzung: Pilot (Faehigkeit Hubschrauberpilot) und Waffensystemoffizier an zwei Stationen
    attack.set_editor_property("seats", [
        seat("Pilot", "MilSim.SeatRole.Driver", exit_offset=(300.0, -250.0), abilities=["MilSim.Ability.HeliPilot"]),
        seat("Waffensystemoffizier", "MilSim.SeatRole.Gunner", station=0, exit_offset=(300.0, 250.0)),
        seat("Bordschuetze", "MilSim.SeatRole.Gunner", station=1, exit_offset=(100.0, 250.0))])
    attack.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 200.0, 3.0), zone("MilSim.VehicleZone.Weapons", 120.0, 2.0),
        zone("MilSim.VehicleZone.Hull", 400.0, 4.0), zone("MilSim.VehicleZone.Crew", 150.0, 2.0),
        zone("MilSim.VehicleZone.Fuel", 100.0, 1.0)])
    cannon = load(DATA_ROOT + "/Weapons/DA_Weapon_Autocannon30")
    atgm = load(DATA_ROOT + "/Weapons/DA_Weapon_ATGM")
    ammo_he = load(DATA_ROOT + "/Ammo/DA_Ammo_30_HE") if eal.does_asset_exist(DATA_ROOT + "/Ammo/DA_Ammo_30_HE") else None
    ammo_atgm = load(DATA_ROOT + "/Ammo/DA_Ammo_ATGM") if eal.does_asset_exist(DATA_ROOT + "/Ammo/DA_Ammo_ATGM") else None
    attack.set_editor_property("weapon_stations", [
        station_def("Bordkanone 30 mm", cannon, ammo_he, 500, 150.0, -60.0, 60.0, prefer_vehicles=True),
        station_def("Panzerabwehr-Flugkoerper", atgm, ammo_atgm, 8, 180.0, -45.0, 45.0, prefer_vehicles=True)])
    cargo = unreal.MilVehicleCargoParams()
    cargo.set_editor_property("capacity_kg", 0.0)
    attack.set_editor_property("cargo", cargo)
    save(attack)
    log("Kampfhubschrauber angelegt")
    # Besatzung als Gliederung
    crew_path = DATA_ROOT + "/Organizations/DA_Org_AttackHeliCrew"
    if not eal.does_asset_exist(crew_path):
        eal.duplicate_asset(DATA_ROOT + "/Organizations/DA_Org_SquadAir", crew_path)
    crew = load(crew_path)
    crew.set_editor_property("display_name", unreal.Text("Kampfhubschrauberbesatzung"))
    crew.set_editor_property("short_name", "KpfHubschr")
    crew.set_editor_property("branch", make_tag("MilSim.Branch.Armor"))
    crew.set_editor_property("echelon", load(DATA_ROOT + "/Organizations/DA_Org_Fireteam").get_editor_property("echelon"))
    pilot = unreal.MilOrgTemplateUnitSlot()
    pilot.set_editor_property("unit", load(DATA_ROOT + "/Units/DA_Unit_HeliPilot"))
    pilot.set_editor_property("role", make_tag("MilSim.Role.Leader"))
    pilot.set_editor_property("count", 1)
    pilot.set_editor_property("is_commander", True)
    gunner = unreal.MilOrgTemplateUnitSlot()
    gunner.set_editor_property("unit", load(DATA_ROOT + "/Units/DA_Unit_HeliPilot"))
    gunner.set_editor_property("role", make_tag("MilSim.Role.Rifleman"))
    gunner.set_editor_property("count", 2)
    crew.set_editor_property("units", [pilot, gunner])
    crew.set_editor_property("children", [])
    slot = unreal.MilOrgTemplateVehicleSlot()
    slot.set_editor_property("vehicle", attack)
    slot.set_editor_property("count", 1)
    crew.set_editor_property("vehicles", [slot])
    save(crew)
    log("Kampfhubschrauberbesatzung angelegt")


# ---------------------------------------------------------------- C-M4 Erdkampfflugzeug und Fliegerleittrupp

def create_cas_aircraft():
    V = DATA_ROOT + "/Vehicles"
    path = V + "/DA_Vehicle_CAS"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(V + "/DA_Vehicle_AttackHeli", path)
    cas = load(path)
    cas.set_editor_property("display_name", unreal.Text("Erdkampfflugzeug (Platzhalter)"))
    cas.set_editor_property("dimensions", unreal.Vector(1700.0, 1700.0, 450.0))
    cas.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole.CAS"))
    movement = cas.get_editor_property("movement")
    movement.set_editor_property("max_speed", 25000.0)      # 250 m/s
    movement.set_editor_property("cruise_speed", 18000.0)   # 180 m/s
    movement.set_editor_property("acceleration", 1500.0)
    movement.set_editor_property("deceleration", 1500.0)
    movement.set_editor_property("turn_radius", 60000.0)    # 600 m Kurvenradius
    cas.set_editor_property("movement", movement)
    flight = cas.get_editor_property("flight")
    flight.set_editor_property("rotary_wing", False)
    flight.set_editor_property("default_band", unreal.MilAltitudeBand.HIGH)
    flight.set_editor_property("pop_up_attack", False)
    flight.set_editor_property("countermeasures", 12)
    flight.set_editor_property("countermeasure_chance", 0.5)
    flight.set_editor_property("climb_rate", 3000.0)
    flight.set_editor_property("descent_rate", 3000.0)
    cas.set_editor_property("flight", flight)
    cas.set_editor_property("seats", [seat("Pilot", "MilSim.SeatRole.Driver", exit_offset=(300.0, 0.0),
                                           abilities=["MilSim.Ability.AircraftPilot"])])
    cas.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 250.0, 3.0), zone("MilSim.VehicleZone.Weapons", 150.0, 2.0),
        zone("MilSim.VehicleZone.Hull", 500.0, 4.0), zone("MilSim.VehicleZone.Crew", 150.0, 1.0),
        zone("MilSim.VehicleZone.Fuel", 150.0, 2.0)])
    cannon = load(DATA_ROOT + "/Weapons/DA_Weapon_Autocannon30")
    ammo_he = load(DATA_ROOT + "/Ammo/DA_Ammo_30_HE")
    cas.set_editor_property("weapon_stations", [station_def("Bordkanone", cannon, ammo_he, 1200, 150.0, -10.0, 10.0, prefer_vehicles=True)])
    save(cas)
    log("Erdkampfflugzeug angelegt")


def create_fac():
    # Fliegerleittrupp: markiert Ziele mit Laser und fordert Luftunterstuetzung an
    U = DATA_ROOT + "/Units"
    path = U + "/DA_Unit_ForwardAirController"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(U + "/DA_Unit_Leader", path)
    fac = load(path)
    fac.set_editor_property("display_name", unreal.Text("Fliegerleitoffizier"))
    container = unreal.GameplayTagContainer()
    for a in ("MilSim.Ability.ForwardAirControl", "MilSim.Ability.Radio"):
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(a))
        if result is not None:
            container = result
    fac.set_editor_property("abilities", container)
    save(fac)
    team_path = DATA_ROOT + "/Organizations/DA_Org_TeamFAC"
    if not eal.does_asset_exist(team_path):
        eal.duplicate_asset(DATA_ROOT + "/Organizations/DA_Org_Fireteam", team_path)
    team = load(team_path)
    team.set_editor_property("display_name", unreal.Text("Fliegerleittrupp"))
    team.set_editor_property("short_name", "FltLtTrp")
    team.set_editor_property("branch", make_tag("MilSim.Branch.Command"))
    leader = unreal.MilOrgTemplateUnitSlot()
    leader.set_editor_property("unit", fac)
    leader.set_editor_property("role", make_tag("MilSim.Role.Leader"))
    leader.set_editor_property("count", 1)
    leader.set_editor_property("is_commander", True)
    rifleman = unreal.MilOrgTemplateUnitSlot()
    rifleman.set_editor_property("unit", load(U + "/DA_Unit_Rifleman"))
    rifleman.set_editor_property("role", make_tag("MilSim.Role.Rifleman"))
    rifleman.set_editor_property("count", 2)
    team.set_editor_property("units", [leader, rifleman])
    team.set_editor_property("children", [])
    team.set_editor_property("vehicles", [])
    save(team)
    log("Fliegerleittrupp angelegt")


# ---------------------------------------------------------------- C-M5 Drohnen

# (Asset, Name, Rolle, Laenge/Breite/Hoehe cm, Reisegeschwindigkeit cm/s, Sichtweite cm, Verbindung cm, Dauer min, Munition,
#  Waffen, verbraucht sich, Geraeusch stehend/fahrend)
DRONES = [
    ("DA_Vehicle_SmallUAV", "Kleindrohne (Trupp)", "SmallUAV", (40.0, 40.0, 20.0), 1200.0, 60000.0, 30000.0, 30.0, None, 0, False, 2000.0),
    ("DA_Vehicle_ReconUAV", "Aufklaerungsdrohne", "ReconUAV", (600.0, 1000.0, 150.0), 3000.0, 250000.0, 0.0, 240.0, None, 0, False, 6000.0),
    ("DA_Vehicle_CombatUAV", "Kampfdrohne", "CombatUAV", (900.0, 1600.0, 250.0), 3500.0, 250000.0, 0.0, 360.0, "DA_AirMunition_ATGM", 4, False, 8000.0),
    ("DA_Vehicle_LoiteringMunition", "Loitering Munition", "LoiteringMunition", (120.0, 150.0, 30.0), 2500.0, 80000.0, 1000000.0, 30.0, "DA_AirMunition_ATGM", 1, True, 3000.0),
    ("DA_Vehicle_FPV", "FPV-Drohne", "FPV", (40.0, 40.0, 20.0), 3000.0, 40000.0, 300000.0, 10.0, "DA_AirMunition_ATGM", 1, True, 1500.0),
]


def create_drones():
    V = DATA_ROOT + "/Vehicles"
    for name, display, role, dims, speed, sight, control, endurance, munition, rounds, expendable, noise in DRONES:
        path = V + "/" + name
        if not eal.does_asset_exist(path):
            eal.duplicate_asset(V + "/DA_Vehicle_TransportHeli", path)
        drone = load(path)
        drone.set_editor_property("display_name", unreal.Text(display + " (Platzhalter)"))
        drone.set_editor_property("dimensions", unreal.Vector(*dims))
        drone.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole." + role))
        movement = drone.get_editor_property("movement")
        movement.set_editor_property("max_speed", speed * 1.3)
        movement.set_editor_property("cruise_speed", speed)
        movement.set_editor_property("turn_radius", 500.0)
        drone.set_editor_property("movement", movement)
        flight = drone.get_editor_property("flight")
        flight.set_editor_property("rotary_wing", True)   # Drohnen koennen stehen bleiben (Kreisbahn)
        flight.set_editor_property("default_band", unreal.MilAltitudeBand.LOW)
        flight.set_editor_property("pop_up_attack", False)
        flight.set_editor_property("countermeasures", 0)
        flight.set_editor_property("climb_rate", 600.0)
        flight.set_editor_property("descent_rate", 600.0)
        drone.set_editor_property("flight", flight)
        perception = drone.get_editor_property("perception")
        perception.set_editor_property("sight_range", sight)
        drone.set_editor_property("perception", perception)
        params = unreal.MilDroneParams()
        params.set_editor_property("is_drone", True)
        params.set_editor_property("control_range", control)
        params.set_editor_property("endurance_minutes", endurance)
        if munition:
            params.set_editor_property("munition", load(DATA_ROOT + "/AirMunitions/" + munition))
        params.set_editor_property("rounds", rounds)
        params.set_editor_property("expendable", expendable)
        drone.set_editor_property("drone", params)
        drone.set_editor_property("seats", [])
        drone.set_editor_property("weapon_stations", [])
        drone.set_editor_property("zones", [
            zone("MilSim.VehicleZone.Mobility", 20.0, 3.0), zone("MilSim.VehicleZone.Hull", 30.0, 4.0)])
        noise_params = unreal.MilVehicleNoiseParams()
        noise_params.set_editor_property("stationary", noise * 0.5)
        noise_params.set_editor_property("moving", noise)
        drone.set_editor_property("noise", noise_params)
        cargo = unreal.MilVehicleCargoParams()
        cargo.set_editor_property("capacity_kg", 0.0)
        drone.set_editor_property("cargo", cargo)
        save(drone)
        log("Drohne {}".format(display))
    # Drohnentrupp: Bediener mit Kleindrohne und FPV-Drohne
    team_path = DATA_ROOT + "/Organizations/DA_Org_TeamUAV"
    if not eal.does_asset_exist(team_path):
        eal.duplicate_asset(DATA_ROOT + "/Organizations/DA_Org_Fireteam", team_path)
    team = load(team_path)
    team.set_editor_property("display_name", unreal.Text("Drohnentrupp"))
    team.set_editor_property("short_name", "DrohnTrp")
    team.set_editor_property("branch", make_tag("MilSim.Branch.Recon"))
    leader = unreal.MilOrgTemplateUnitSlot()
    leader.set_editor_property("unit", load(DATA_ROOT + "/Units/DA_Unit_Leader"))
    leader.set_editor_property("role", make_tag("MilSim.Role.Leader"))
    leader.set_editor_property("count", 1)
    leader.set_editor_property("is_commander", True)
    rifleman = unreal.MilOrgTemplateUnitSlot()
    rifleman.set_editor_property("unit", load(DATA_ROOT + "/Units/DA_Unit_Rifleman"))
    rifleman.set_editor_property("role", make_tag("MilSim.Role.Rifleman"))
    rifleman.set_editor_property("count", 2)
    team.set_editor_property("units", [leader, rifleman])
    team.set_editor_property("children", [])
    small = unreal.MilOrgTemplateVehicleSlot()
    small.set_editor_property("vehicle", load(DATA_ROOT + "/Vehicles/DA_Vehicle_SmallUAV"))
    small.set_editor_property("count", 1)
    fpv = unreal.MilOrgTemplateVehicleSlot()
    fpv.set_editor_property("vehicle", load(DATA_ROOT + "/Vehicles/DA_Vehicle_FPV"))
    fpv.set_editor_property("count", 2)
    team.set_editor_property("vehicles", [small, fpv])
    save(team)
    log("Drohnentrupp angelegt")


# ---------------------------------------------------------------- C-M6 Bomber

# (Asset, Name, Rolle, Laenge/Breite/Hoehe cm, Reise cm/s, Kurvenradius cm, Taeuschkoerper, Sichtweite cm)
BOMBERS = [
    ("DA_Vehicle_TacticalBomber", "Taktischer Bomber", "TacticalBomber", (2200.0, 1400.0, 500.0), 22000.0, 90000.0, 16, 300000.0),
    ("DA_Vehicle_Bomber", "Bomber (mittel)", "Bomber", (3500.0, 3500.0, 900.0), 20000.0, 150000.0, 12, 300000.0),
    ("DA_Vehicle_StrategicBomber", "Strategischer Bomber", "StrategicBomber", (5000.0, 5600.0, 1400.0), 24000.0, 300000.0, 20, 400000.0),
]


def create_bombers():
    V = DATA_ROOT + "/Vehicles"
    for name, display, role, dims, speed, turn, counter, sight in BOMBERS:
        path = V + "/" + name
        if not eal.does_asset_exist(path):
            eal.duplicate_asset(V + "/DA_Vehicle_CAS", path)
        bomber = load(path)
        bomber.set_editor_property("display_name", unreal.Text(display + " (Platzhalter)"))
        bomber.set_editor_property("dimensions", unreal.Vector(*dims))
        bomber.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole." + role))
        movement = bomber.get_editor_property("movement")
        movement.set_editor_property("max_speed", speed * 1.2)
        movement.set_editor_property("cruise_speed", speed)
        movement.set_editor_property("turn_radius", turn)
        bomber.set_editor_property("movement", movement)
        flight = bomber.get_editor_property("flight")
        flight.set_editor_property("rotary_wing", False)
        flight.set_editor_property("default_band", unreal.MilAltitudeBand.HIGH)
        flight.set_editor_property("countermeasures", counter)
        bomber.set_editor_property("flight", flight)
        perception = bomber.get_editor_property("perception")
        perception.set_editor_property("sight_range", sight)
        bomber.set_editor_property("perception", perception)
        bomber.set_editor_property("weapon_stations", [])   # Bomber tragen nur die Beladung
        save(bomber)
        log("Bomber {}".format(display))


# ---------------------------------------------------------------- C-M7 Lasten und Fallschirm

def passenger_seats(count, start=0):
    seats = []
    for k in range(count):
        seats.append(seat("Mitfahrer {}".format(start + k + 1), "MilSim.SeatRole.Passenger",
                          exit_offset=(-200.0 + 40.0 * (k % 10), -350.0 if k % 2 else 350.0)))
    return seats


def create_transport_aircraft():
    V = DATA_ROOT + "/Vehicles"
    mg = load(DATA_ROOT + "/Weapons/DA_Weapon_VehicleMG")
    ammo = load(DATA_ROOT + "/Ammo/DA_Ammo_762_Ball") if eal.does_asset_exist(DATA_ROOT + "/Ammo/DA_Ammo_762_Ball") else None
    # Schwerer Transporthubschrauber (Chinook-Klasse): 30 Mitfahrer oder 10 t am Haken
    path = V + "/DA_Vehicle_HeavyHeli"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(V + "/DA_Vehicle_TransportHeli", path)
    heavy = load(path)
    heavy.set_editor_property("display_name", unreal.Text("Schwerer Transporthubschrauber (Platzhalter)"))
    heavy.set_editor_property("dimensions", unreal.Vector(3000.0, 500.0, 570.0))
    heavy.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole.HeavyHelo"))
    heavy.set_editor_property("sling_load_capacity_kg", 10000.0)
    flight = heavy.get_editor_property("flight")
    flight.set_editor_property("rotary_wing", True)
    flight.set_editor_property("default_band", unreal.MilAltitudeBand.LOW)
    flight.set_editor_property("countermeasures", 6)
    heavy.set_editor_property("flight", flight)
    heavy.set_editor_property("seats", [
        seat("Pilot", "MilSim.SeatRole.Driver", exit_offset=(700.0, -350.0), abilities=["MilSim.Ability.HeliPilot"]),
        seat("Kopilot", "MilSim.SeatRole.Commander", exit_offset=(700.0, 350.0)),
        seat("Bordschuetze", "MilSim.SeatRole.Gunner", station=0, exposed=True, exit_offset=(300.0, 350.0))] + passenger_seats(30))
    heavy.set_editor_property("weapon_stations", [station_def("Tuer-MG", mg, ammo, 1500, 250.0, 20.0, 160.0)])
    cargo = unreal.MilVehicleCargoParams()
    cargo.set_editor_property("capacity_kg", 8000.0)
    heavy.set_editor_property("cargo", cargo)
    save(heavy)
    log("Schwerer Transporthubschrauber angelegt")
    # Spezialkraeftehubschrauber: klein, schnell, 8 Mitfahrer
    path = V + "/DA_Vehicle_SpecOpsHeli"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(V + "/DA_Vehicle_TransportHeli", path)
    spec = load(path)
    spec.set_editor_property("display_name", unreal.Text("Spezialkraeftehubschrauber (Platzhalter)"))
    spec.set_editor_property("dimensions", unreal.Vector(1000.0, 250.0, 300.0))
    spec.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole.SpecOpsHelo"))
    movement = spec.get_editor_property("movement")
    movement.set_editor_property("max_speed", 7500.0)
    movement.set_editor_property("cruise_speed", 6500.0)
    spec.set_editor_property("movement", movement)
    flight = spec.get_editor_property("flight")
    flight.set_editor_property("default_band", unreal.MilAltitudeBand.NAP_OF_EARTH)
    flight.set_editor_property("countermeasures", 4)
    spec.set_editor_property("flight", flight)
    spec.set_editor_property("seats", [
        seat("Pilot", "MilSim.SeatRole.Driver", exit_offset=(300.0, -200.0), abilities=["MilSim.Ability.HeliPilot"]),
        seat("Bordschuetze links", "MilSim.SeatRole.Gunner", station=0, exposed=True, exit_offset=(150.0, -200.0))] + passenger_seats(8))
    spec.set_editor_property("weapon_stations", [station_def("Minigun", mg, ammo, 2000, 200.0, 30.0, 150.0)])
    save(spec)
    log("Spezialkraeftehubschrauber angelegt")
    # Transportflugzeug: Fallschirmjaeger und Lastenabwurf
    path = V + "/DA_Vehicle_TransportPlane"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(V + "/DA_Vehicle_CAS", path)
    plane = load(path)
    plane.set_editor_property("display_name", unreal.Text("Transportflugzeug (Platzhalter)"))
    plane.set_editor_property("dimensions", unreal.Vector(3000.0, 4000.0, 1200.0))
    plane.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole.TransportPlane"))
    movement = plane.get_editor_property("movement")
    movement.set_editor_property("max_speed", 16000.0)
    movement.set_editor_property("cruise_speed", 12000.0)
    movement.set_editor_property("turn_radius", 120000.0)
    plane.set_editor_property("movement", movement)
    flight = plane.get_editor_property("flight")
    flight.set_editor_property("rotary_wing", False)
    flight.set_editor_property("default_band", unreal.MilAltitudeBand.LOW)
    flight.set_editor_property("countermeasures", 8)
    plane.set_editor_property("flight", flight)
    plane.set_editor_property("seats", [
        seat("Pilot", "MilSim.SeatRole.Driver", exit_offset=(500.0, 0.0), abilities=["MilSim.Ability.AircraftPilot"]),
        seat("Ladungsmeister", "MilSim.SeatRole.Commander", exit_offset=(400.0, 200.0))] + passenger_seats(60))
    plane.set_editor_property("weapon_stations", [])
    cargo = unreal.MilVehicleCargoParams()
    cargo.set_editor_property("capacity_kg", 20000.0)
    plane.set_editor_property("cargo", cargo)
    save(plane)
    log("Transportflugzeug angelegt")


# ---------------------------------------------------------------- C-M8 Radar, Fuehrung, Aufklaerung, Tanker

def capabilities(asset, tags):
    container = unreal.GameplayTagContainer()
    for t in tags:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(t))
        if result is not None:
            container = result
    asset.set_editor_property("capabilities", container)


# (Asset, Name, Rolle, Laenge/Breite/Hoehe cm, Reise cm/s, Kurvenradius cm, Sichtweite cm, Faehigkeiten, Radarreichweite cm,
#  Relaisreichweite cm, Taeuschkoerper)
SUPPORT_AIRCRAFT = [
    ("DA_Vehicle_AEW", "Radarflugzeug", "AEW", (4600.0, 4500.0, 1200.0), 20000.0, 250000.0, 400000.0,
     ["MilSim.VehicleCapability.Sensor.Radar"], 4000000.0, 0.0, 12),
    ("DA_Vehicle_AirborneCommand", "Fuehrungsflugzeug", "AirborneCommand", (4600.0, 4500.0, 1200.0), 20000.0, 250000.0, 300000.0,
     ["MilSim.VehicleCapability.Comms.Mast", "MilSim.VehicleCapability.CommandPost"], 0.0, 3000000.0, 12),
    ("DA_Vehicle_ReconPlane", "Aufklaerungsflugzeug", "ReconPlane", (2000.0, 1700.0, 500.0), 22000.0, 120000.0, 500000.0,
     [], 0.0, 0.0, 10),
    ("DA_Vehicle_MaritimePatrol", "Seeaufklaerer", "MaritimePatrol", (3600.0, 3200.0, 1100.0), 18000.0, 200000.0, 600000.0,
     ["MilSim.VehicleCapability.Sensor.Radar"], 2000000.0, 0.0, 8),
    ("DA_Vehicle_Tanker", "Tankflugzeug", "Tanker", (4800.0, 4800.0, 1300.0), 19000.0, 300000.0, 200000.0,
     [], 0.0, 0.0, 6),
]


def create_fighter():
    V = DATA_ROOT + "/Vehicles"
    path = V + "/DA_Vehicle_Fighter"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(V + "/DA_Vehicle_CAS", path)
    fighter = load(path)
    fighter.set_editor_property("display_name", unreal.Text("Kampfflugzeug (Platzhalter)"))
    fighter.set_editor_property("dimensions", unreal.Vector(1900.0, 1100.0, 450.0))
    fighter.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole.Fighter"))
    movement = fighter.get_editor_property("movement")
    movement.set_editor_property("max_speed", 60000.0)   # 600 m/s
    movement.set_editor_property("cruise_speed", 35000.0)
    movement.set_editor_property("turn_radius", 80000.0)
    fighter.set_editor_property("movement", movement)
    flight = fighter.get_editor_property("flight")
    flight.set_editor_property("rotary_wing", False)
    flight.set_editor_property("default_band", unreal.MilAltitudeBand.HIGH)
    flight.set_editor_property("countermeasures", 16)
    flight.set_editor_property("countermeasure_chance", 0.6)
    fighter.set_editor_property("flight", flight)
    cannon = load(DATA_ROOT + "/Weapons/DA_Weapon_Autocannon30")
    ammo_he = load(DATA_ROOT + "/Ammo/DA_Ammo_30_HE")
    fighter.set_editor_property("weapon_stations", [station_def("Bordkanone", cannon, ammo_he, 500, 150.0, -8.0, 8.0, prefer_air=True)])
    fighter.set_editor_property("seats", [seat("Pilot", "MilSim.SeatRole.Driver", exit_offset=(400.0, 0.0),
                                               abilities=["MilSim.Ability.AircraftPilot"])])
    save(fighter)
    log("Kampfflugzeug angelegt")


def create_support_aircraft():
    V = DATA_ROOT + "/Vehicles"
    for name, display, role, dims, speed, turn, sight, caps, radar, relay, counter in SUPPORT_AIRCRAFT:
        path = V + "/" + name
        if not eal.does_asset_exist(path):
            eal.duplicate_asset(V + "/DA_Vehicle_CAS", path)
        plane = load(path)
        plane.set_editor_property("display_name", unreal.Text(display + " (Platzhalter)"))
        plane.set_editor_property("dimensions", unreal.Vector(*dims))
        plane.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole." + role))
        movement = plane.get_editor_property("movement")
        movement.set_editor_property("max_speed", speed * 1.2)
        movement.set_editor_property("cruise_speed", speed)
        movement.set_editor_property("turn_radius", turn)
        plane.set_editor_property("movement", movement)
        flight = plane.get_editor_property("flight")
        flight.set_editor_property("rotary_wing", False)
        flight.set_editor_property("default_band", unreal.MilAltitudeBand.HIGH)
        flight.set_editor_property("countermeasures", counter)
        plane.set_editor_property("flight", flight)
        perception = plane.get_editor_property("perception")
        perception.set_editor_property("sight_range", sight)
        plane.set_editor_property("perception", perception)
        capabilities(plane, caps)
        plane.set_editor_property("sensor_range_override", radar)
        plane.set_editor_property("relay_range_override", relay)
        plane.set_editor_property("weapon_stations", [])
        plane.set_editor_property("seats", [seat("Pilot", "MilSim.SeatRole.Driver", exit_offset=(500.0, 0.0),
                                                 abilities=["MilSim.Ability.AircraftPilot"])])
        save(plane)
        log("Unterstuetzungsflugzeug {}".format(display))


def main():
    set_air_reach()
    set_flight()
    create_munitions()
    create_loadouts()
    create_attack_helo()
    create_cas_aircraft()
    create_fac()
    create_drones()
    create_bombers()
    create_transport_aircraft()
    create_support_aircraft()
    create_fighter()


main()
