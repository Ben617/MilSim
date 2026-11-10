"""Legt die Fahrzeugtypen des Kapitels A Landstreitkraefte an (idempotent, PLATZHALTER-Werte).

A-M1: Munition und Waffen (Maschinenkanone 30 mm, Granatmaschinenwaffe 40 mm, schweres MG 12,7 mm), Rollen und
Faehigkeiten an den vorhandenen Fahrzeugen, alle neuen Fahrzeugtypen des Katalogs (docs/CONCEPT_LAND.md §1) als Daten:
Bewegung, Schutz, Sitze, einfache Bewaffnung. Sonderwaffen (Lenkflugkoerper, Haubitze, Raketen, Flugabwehr) und
Sondersysteme ergaenzen die folgenden Meilensteine in diesem Skript.

Voraussetzung: create_phase5_content.py, create_logistics_content.py, create_deferred_content.py, create_firesupport_content.py.
Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_land_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def make_tags(names):
    container = unreal.GameplayTagContainer()
    for name in names:
        result = unreal.GameplayTagLibrary.add_gameplay_tag(container, make_tag(name))
        if result is not None:
            container = result
    return container


def load(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Asset fehlt: " + path)
    return asset


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        log("Aktualisiere " + path)
        return eal.load_asset(path)
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    log("Erzeuge " + path)
    return asset_tools.create_asset(name, folder, cls, factory)


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


# ---------------------------------------------------------------- Munition und Waffen

def ammo(name, display, tag, damage, penetration, splash=0.0, tracer=True):
    a = get_or_create(DATA_ROOT + "/Ammo", name, unreal.MilAmmoDefinition)
    a.set_editor_property("display_name", unreal.Text(display))
    a.set_editor_property("ammo_type", make_tag(tag))
    a.set_editor_property("damage", damage)
    a.set_editor_property("penetration", penetration)
    a.set_editor_property("splash_radius", splash)
    a.set_editor_property("tracer", tracer)
    save(a)
    return a


def weapon(name, display, wclass, ammo_tag, damage, penetration, eff, maxr, rpm, burst, pause, mag, reload, velocity, noise, dispersion):
    w = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    w.set_editor_property("display_name", unreal.Text(display))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("ammo_type", make_tag(ammo_tag))
    stats.set_editor_property("weapon_class", make_tag(wclass))
    stats.set_editor_property("effective_range", eff)
    stats.set_editor_property("max_range", maxr)
    stats.set_editor_property("dispersion_degrees", dispersion)
    stats.set_editor_property("rounds_per_minute", rpm)
    stats.set_editor_property("burst_length", burst)
    stats.set_editor_property("burst_pause_seconds", pause)
    stats.set_editor_property("damage", damage)
    stats.set_editor_property("penetration", penetration)
    stats.set_editor_property("magazine_capacity", mag)
    stats.set_editor_property("reload_seconds", reload)
    stats.set_editor_property("projectile_threshold_distance", 20000.0)
    stats.set_editor_property("muzzle_velocity", velocity)
    stats.set_editor_property("shot_noise_range", noise)
    w.set_editor_property("stats", stats)
    save(w)
    return w


def guided(name, display, damage, penetration, eff, maxr, reload, speed, min_range, fire_and_forget=False):
    w = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    w.set_editor_property("display_name", unreal.Text(display))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("ammo_type", make_tag("MilSim.Ammo.ATGM"))
    stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass.ATGM"))
    stats.set_editor_property("effective_range", eff)
    stats.set_editor_property("max_range", maxr)
    stats.set_editor_property("dispersion_degrees", 0.0)
    stats.set_editor_property("rounds_per_minute", 6.0)
    stats.set_editor_property("burst_length", 1)
    stats.set_editor_property("burst_pause_seconds", 0.0)
    stats.set_editor_property("damage", damage)
    stats.set_editor_property("penetration", penetration)
    stats.set_editor_property("magazine_capacity", 1)
    stats.set_editor_property("reload_seconds", reload)
    stats.set_editor_property("projectile_threshold_distance", 1000000.0)
    stats.set_editor_property("muzzle_velocity", speed)
    stats.set_editor_property("shot_noise_range", 150000.0)
    stats.set_editor_property("guided", True)
    stats.set_editor_property("guided_speed", speed)
    stats.set_editor_property("fire_and_forget", fire_and_forget)
    stats.set_editor_property("min_range", min_range)
    w.set_editor_property("stats", stats)
    save(w)
    return w


def indirect(name, display, wclass, ammo_tag, stats_values, secondary_values):
    w = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    w.set_editor_property("display_name", unreal.Text(display))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass." + wclass))
    stats.set_editor_property("ammo_type", make_tag(ammo_tag))
    for key, value in stats_values.items():
        stats.set_editor_property(key, value)
    w.set_editor_property("stats", stats)
    sec = unreal.MilSecondaryWeaponParams()
    sec.set_editor_property("effect", unreal.MilSecondaryEffect.FRAGMENTATION)
    sec.set_editor_property("indirect", True)
    sec.set_editor_property("auto_use", False)
    for key, value in secondary_values.items():
        sec.set_editor_property(key, value)
    w.set_editor_property("secondary", sec)
    save(w)
    return w


def create_weapons():
    w = {}
    w["ap30"] = ammo("DA_Ammo_30_AP", "30 mm Panzerbrand (Platzhalter)", "MilSim.Ammo.Autocannon.AP", 140.0, 90.0)
    w["he30"] = ammo("DA_Ammo_30_HE", "30 mm Spreng (Platzhalter)", "MilSim.Ammo.Autocannon.HE", 70.0, 12.0, splash=250.0)
    w["he40"] = ammo("DA_Ammo_40_HE", "40-mm-Granate (Platzhalter)", "MilSim.Ammo.Grenade40", 60.0, 8.0, splash=400.0, tracer=False)
    w["ball127"] = ammo("DA_Ammo_127_Ball", "12,7 mm (Platzhalter)", "MilSim.Ammo.HeavyBall", 70.0, 22.0)
    # Maschinenkanone: Feuerstoss 3, Panzerbrand gegen Fahrzeuge (leicht/mittel; schwer nur Seite/Heck nah), Spreng gegen Infanterie
    w["autocannon"] = weapon("DA_Weapon_Autocannon30", "Maschinenkanone 30 mm (Platzhalter)", "MilSim.WeaponClass.Autocannon",
                             "MilSim.Ammo.Autocannon.AP", 140.0, 90.0, 150000.0, 250000.0, 200.0, 3, 1.2, 100, 5.0, 110000.0, 150000.0, 0.12)
    w["gmg"] = weapon("DA_Weapon_GMG40", "Granatmaschinenwaffe 40 mm (Platzhalter)", "MilSim.WeaponClass.GrenadeMachineGun",
                      "MilSim.Ammo.Grenade40", 60.0, 8.0, 100000.0, 150000.0, 300.0, 4, 1.5, 32, 6.0, 24000.0, 90000.0, 0.5)
    w["hmg"] = weapon("DA_Weapon_HMG127", "Schweres MG 12,7 mm (Platzhalter)", "MilSim.WeaponClass.HeavyMachineGun",
                      "MilSim.Ammo.HeavyBall", 70.0, 22.0, 120000.0, 180000.0, 550.0, 6, 0.8, 100, 6.0, 89000.0, 120000.0, 0.25)
    # A-M4: Lenkflugkoerper - Drahtlenkung (Fahrzeug 4 km, Trupp 2,5 km), Durchschlag reicht fuer die Kampfpanzer-Front
    w["atgm_ammo"] = ammo("DA_Ammo_ATGM", "Panzerabwehr-Lenkflugkoerper (Platzhalter)", "MilSim.Ammo.ATGM", 900.0, 900.0, splash=300.0, tracer=False)
    w["atgm"] = guided("DA_Weapon_ATGM", "Lenkflugkoerper-Werfer (Platzhalter)", 900.0, 900.0, 380000.0, 400000.0, 12.0, 25000.0, 6500.0)
    w["atgm_inf"] = guided("DA_Weapon_ATGMInfantry", "Lenkflugkoerper tragbar (Platzhalter)", 900.0, 900.0, 240000.0, 250000.0, 20.0, 20000.0, 6500.0)
    # A-M6: Fahrzeugartillerie (Steilfeuer ueber Feueranforderung; Stationen wie das Feldgeschuetz)
    common_stats = {"burst_length": 1, "burst_pause_seconds": 0.0, "damage": 0.0}
    w["mortar120"] = indirect("DA_Weapon_Mortar120", "Moerser 120 mm im Fahrzeug (Platzhalter)", "Mortar", "MilSim.Ammo.Mortar",
                              dict(common_stats, effective_range=550000.0, max_range=600000.0, dispersion_degrees=1.0, muzzle_velocity=25000.0,
                                   rounds_per_minute=12.0, magazine_capacity=60, reload_seconds=5.0, penetration=12.0, shot_noise_range=200000.0),
                              {"high_arc": True, "blast_radius": 2000.0, "lethal_radius": 500.0, "blast_damage": 130.0, "fragment_penetration": 3.5,
                               "fire_mission_rounds": 6, "min_range": 10000.0, "required_crew": 1, "call_range": 30000.0})
    w["howitzer"] = indirect("DA_Weapon_Howitzer155", "Haubitze 155 mm (Platzhalter)", "Howitzer", "MilSim.Ammo.HE",
                             dict(common_stats, effective_range=2000000.0, max_range=2500000.0, dispersion_degrees=0.3, muzzle_velocity=60000.0,
                                  rounds_per_minute=6.0, magazine_capacity=40, reload_seconds=8.0, penetration=25.0, shot_noise_range=400000.0),
                             {"high_arc": False, "blast_radius": 3000.0, "lethal_radius": 800.0, "blast_damage": 180.0, "fragment_penetration": 5.0,
                              "fire_mission_rounds": 3, "min_range": 20000.0, "required_crew": 1, "call_range": 30000.0})
    w["mlrs"] = indirect("DA_Weapon_MLRS", "Raketenwerfer (Platzhalter)", "RocketArtillery", "MilSim.Ammo.HE",
                         dict(common_stats, effective_range=1500000.0, max_range=2000000.0, dispersion_degrees=2.0, muzzle_velocity=50000.0,
                              rounds_per_minute=120.0, magazine_capacity=12, reload_seconds=300.0, penetration=20.0, shot_noise_range=500000.0),
                         {"high_arc": False, "blast_radius": 2200.0, "lethal_radius": 600.0, "blast_damage": 150.0, "fragment_penetration": 4.0,
                          "fire_mission_rounds": 12, "min_range": 30000.0, "required_crew": 1, "call_range": 30000.0})
    # A-M7: Flugabwehr-Flugkoerper (Feuern und Vergessen, nur Luftziele, Feuerleitung durch Radar)
    w["sam_ammo"] = ammo("DA_Ammo_SAM", "Flugabwehr-Flugkoerper (Platzhalter)", "MilSim.Ammo.SAM", 700.0, 200.0, splash=600.0, tracer=False)
    w["sam"] = guided("DA_Weapon_SAM", "Flugabwehr-Flugkoerper (Platzhalter)", 700.0, 200.0, 500000.0, 600000.0, 8.0, 60000.0, 3000.0, fire_and_forget=True)
    sam_stats = w["sam"].get_editor_property("stats")
    sam_stats.set_editor_property("weapon_class", make_tag("MilSim.WeaponClass.SAM"))
    sam_stats.set_editor_property("ammo_type", make_tag("MilSim.Ammo.SAM"))
    w["sam"].set_editor_property("stats", sam_stats)
    save(w["sam"])
    w["he"] = load(DATA_ROOT + "/Ammo/DA_Ammo_HE")
    w["mg"] = load(DATA_ROOT + "/Weapons/DA_Weapon_VehicleMG")
    w["ball762"] = load(DATA_ROOT + "/Ammo/DA_Ammo_762_Ball")
    return w


# ---------------------------------------------------------------- Bausteine Fahrzeug

def seat(name, role, station=-1, exposed=False, exit_offset=(0.0, 0.0), seconds=2.0):
    s = unreal.MilVehicleSeatDef()
    s.set_editor_property("display_name", unreal.Text(name))
    s.set_editor_property("role", make_tag("MilSim.SeatRole." + role))
    s.set_editor_property("weapon_station", station)
    s.set_editor_property("exposed", exposed)
    s.set_editor_property("exit_offset", unreal.Vector2D(exit_offset[0], exit_offset[1]))
    s.set_editor_property("mount_seconds", seconds)
    return s


def zone(tag, health, weight):
    z = unreal.MilVehicleZoneDef()
    z.set_editor_property("zone", make_tag("MilSim.VehicleZone." + tag))
    z.set_editor_property("max_health", health)
    z.set_editor_property("hit_weight", weight)
    return z


def surface(tag, speed, fuel, noise):
    f = unreal.MilSurfaceFactors()
    f.set_editor_property("surface", make_tag("MilSim.Surface." + tag))
    f.set_editor_property("speed_factor", speed)
    f.set_editor_property("fuel_factor", fuel)
    f.set_editor_property("noise_factor", noise)
    return f


def station(name, weapon_asset, loads, height, traverse=60.0, prefer_vehicles=False, gunner_from=-1):
    st = unreal.MilWeaponStationDef()
    st.set_editor_property("display_name", unreal.Text(name))
    st.set_editor_property("weapon", weapon_asset)
    st.set_editor_property("traverse_degrees_per_second", traverse)
    st.set_editor_property("min_yaw", -180.0)
    st.set_editor_property("max_yaw", 180.0)
    st.set_editor_property("mount_height", height)
    entries = []
    for a, rounds in loads:
        e = unreal.MilAmmoLoad()
        e.set_editor_property("ammo", a)
        e.set_editor_property("rounds", rounds)
        entries.append(e)
    st.set_editor_property("ammo", entries)
    st.set_editor_property("prefer_vehicles", prefer_vehicles)
    st.set_editor_property("gunner_from_station", gunner_from)
    return st


ZONES = {  # Mobilitaet, Bewaffnung, Rumpf, Besatzung, Kraftstoff
    "None": (150, 100, 300, 150, 100),
    "Light": (250, 150, 500, 220, 150),
    "Medium": (350, 250, 900, 320, 250),
    "Heavy": (400, 300, 1200, 400, 300),
}
CATASTROPHIC = {"None": 400.0, "Light": 700.0, "Medium": 1200.0, "Heavy": 1500.0}

SURF_WHEEL = [("Road", 1.0, 1.0, 1.0), ("Terrain", 0.6, 1.4, 1.1), ("Forest", 0.3, 1.8, 1.2), ("Mud", 0.3, 2.0, 1.3), ("Snow", 0.4, 1.6, 1.1)]
SURF_TRACK = [("Road", 1.0, 1.0, 1.0), ("Terrain", 0.85, 1.3, 1.1), ("Forest", 0.5, 1.6, 1.2), ("Mud", 0.6, 1.8, 1.2), ("Snow", 0.7, 1.5, 1.1)]


def vehicle(name, display, role, dims, speed, cruise, seats, protection="None", armor=(0, 0, 0, 0), tracked=False, caps=(),
            stations=(), weight=5.0, fuel=(150.0, 0.3), noise=(30000.0, 80000.0), sight=100000.0, smoke=0, setup=0.0,
            mast=0.0, surfaces=None, cargo_kg=0.0, accel=None, turn=None, conceal=1.0,
            cargo_m3=0.0, cargo_allowed=(), cargo_load=()):
    v = get_or_create(DATA_ROOT + "/Vehicles", name, unreal.MilVehicleDefinition)
    v.set_editor_property("display_name", unreal.Text(display + " (Platzhalter)"))
    v.set_editor_property("category", unreal.MilVehicleCategory.LAND)
    v.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole." + role))
    v.set_editor_property("capabilities", make_tags(["MilSim.VehicleCapability." + c for c in caps]))
    v.set_editor_property("setup_seconds", setup)
    v.set_editor_property("mast_height", mast)
    v.set_editor_property("dimensions", unreal.Vector(*dims))
    m = unreal.MilVehicleMovementParams()
    m.set_editor_property("max_speed", speed)
    m.set_editor_property("max_reverse_speed", min(600.0, speed * 0.3))
    m.set_editor_property("cruise_speed", cruise)
    m.set_editor_property("acceleration", accel or (220.0 if tracked else 300.0))
    m.set_editor_property("deceleration", 600.0)
    m.set_editor_property("turn_radius", turn or (900.0 if tracked else max(300.0, dims[0] * 1.4)))
    m.set_editor_property("max_slope_degrees", 35.0 if tracked else 30.0)
    m.set_editor_property("tracked", tracked)
    if tracked:
        m.set_editor_property("pivot_yaw_rate_degrees", 35.0)
        m.set_editor_property("pivot_heading_degrees", 45.0)
    v.set_editor_property("movement", m)
    table = surfaces or (SURF_TRACK if tracked else SURF_WHEEL)
    v.set_editor_property("surfaces", [surface(*row) for row in table])
    f = unreal.MilVehicleFuelParams()
    f.set_editor_property("capacity", fuel[0])
    f.set_editor_property("consumption_per_km", fuel[1])
    f.set_editor_property("idle_per_hour", fuel[1] * 8.0)
    v.set_editor_property("fuel", f)
    n = unreal.MilVehicleNoiseParams()
    n.set_editor_property("stationary", noise[0])
    n.set_editor_property("moving", noise[1])
    v.set_editor_property("noise", n)
    p = unreal.MilPerceptionParams()
    p.set_editor_property("sight_range", sight)
    p.set_editor_property("moving_signature_factor", 1.3)
    p.set_editor_property("firing_signature_factor", 1.5)
    p.set_editor_property("concealment_factor", conceal)  # A-M5: Spaehfahrzeuge werden spaeter erkannt
    v.set_editor_property("perception", p)
    half = dims[1] * 0.5 + 80.0
    seat_defs = []
    for k, (label, seat_role, st, exposed) in enumerate(seats):
        side = half if k % 2 == 0 else -half
        exit_offset = (-dims[0] * 0.25, side)
        if seat_role == P:
            # Absitzende hinten heraus (A-M3: feindabgewandt, wenn das Fahrzeug zum Feind steht)
            exit_offset = (-dims[0] * 0.5 - 150.0, (60.0 + 60.0 * (k // 2)) * (1 if k % 2 == 0 else -1))
        seat_defs.append(seat(label, seat_role, station=st, exposed=exposed, exit_offset=exit_offset, seconds=3.0 if tracked else 2.0))
    v.set_editor_property("seats", seat_defs)
    zh = ZONES[protection]
    v.set_editor_property("zones", [zone("Mobility", zh[0], 3.0), zone("Weapons", zh[1], 2.0), zone("Hull", zh[2], 4.0),
                                    zone("Crew", zh[3], 1.5), zone("Fuel", zh[4], 1.0)])
    a = unreal.MilVehicleArmor()
    a.set_editor_property("front", float(armor[0]))
    a.set_editor_property("side", float(armor[1]))
    a.set_editor_property("rear", float(armor[2]))
    a.set_editor_property("top", float(armor[3]))
    v.set_editor_property("armor", a)
    v.set_editor_property("protection_class", make_tag("MilSim.VehicleProtection." + protection))
    v.set_editor_property("armor_requires_penetration", protection != "None")
    v.set_editor_property("catastrophic_damage", CATASTROPHIC[protection])
    factors = {make_tag("MilSim.WeaponClass.AntiTank"): 2.0, make_tag("MilSim.WeaponClass.Explosive"): 2.0}
    if protection == "None":
        # ungeschuetzt wie der Jeep: Handwaffen wirken abgeschwaecht
        factors[make_tag("MilSim.WeaponClass.Rifle")] = 0.25
        factors[make_tag("MilSim.WeaponClass.MachineGun")] = 0.5
    v.set_editor_property("weapon_class_damage_factors", factors)
    v.set_editor_property("weight_tons", weight)
    v.set_editor_property("smoke_launcher_salvos", smoke)
    v.set_editor_property("weapon_stations", list(stations))
    if cargo_kg > 0.0:
        # Den VORHANDENEN Laderaum weiterverwenden und nur ergaenzen (Lehre vom 2026-11-05: ein neu
        # angelegter Laderaum loescht, was andere Inhaltsskripte dort eingetragen haben).
        c = v.get_editor_property("cargo")
        c.set_editor_property("capacity_kg", cargo_kg)
        if cargo_m3 > 0.0:
            c.set_editor_property("capacity_m3", cargo_m3)
        if cargo_allowed:
            allowed = c.get_editor_property("allowed_supplies")
            for tag_name in cargo_allowed:
                result = unreal.GameplayTagLibrary.add_gameplay_tag(allowed, make_tag(tag_name))
                if result is not None:
                    allowed = result
            c.set_editor_property("allowed_supplies", allowed)
        if cargo_load:
            own = set(t for t, _ in cargo_load)
            items = [i for i in c.get_editor_property("initial_cargo")
                     if str(unreal.GameplayTagLibrary.get_tag_name(i.get_editor_property("supply"))) not in own]
            for tag_name, amount in cargo_load:
                entry = unreal.MilInventoryItem()
                entry.set_editor_property("supply", make_tag(tag_name))
                entry.set_editor_property("amount", float(amount))
                items.append(entry)
            c.set_editor_property("initial_cargo", items)
        v.set_editor_property("cargo", c)
    save(v)
    return v


def set_role(name, role, caps=()):
    v = load(DATA_ROOT + "/Vehicles/" + name)
    v.set_editor_property("vehicle_role", make_tag("MilSim.VehicleRole." + role))
    if caps:
        v.set_editor_property("capabilities", make_tags(["MilSim.VehicleCapability." + c for c in caps]))
    save(v)


D, C, G, P = "Driver", "Commander", "Gunner", "Passenger"


def passengers(n):
    return [("Absitzender {}".format(k + 1), P, -1, False) for k in range(n)]


def create_vehicles(w):
    ac = lambda: station("Maschinenkanone (Turm)", w["autocannon"], [(w["he30"], 200), (w["ap30"], 150)], 260.0, 50.0, prefer_vehicles=True)
    coax = lambda st: station("Koax-MG", w["mg"], [(w["ball762"], 1500)], 260.0, 50.0, gunner_from=st)
    hmg = lambda h: station("Schweres MG (Ringlafette)", w["hmg"], [(w["ball127"], 600)], h, 90.0)
    gmg = lambda h: station("Granatmaschinenwaffe", w["gmg"], [(w["he40"], 160)], h, 90.0)

    def aa_cannon():
        st = ac()
        st.set_editor_property("prefer_air", True)
        st.set_editor_property("display_name", unreal.Text("Zwillings-Maschinenkanone (Flugabwehr)"))
        return st

    def sam_launcher():
        st = station("Startbehaelter", w["sam"], [(w["sam_ammo"], 4)], 300.0, 60.0)
        st.set_editor_property("air_only", True)
        st.set_editor_property("needs_radar", True)
        st.set_editor_property("vehicles_only", True)
        return st

    def artillery(weapon_key, rounds, h):
        return station("Steilfeuer", w[weapon_key], [(w["he"], rounds)], h, 20.0)

    def atgm(rounds, gunner_from=-1, h=250.0):
        st = station("Lenkflugkoerper-Werfer", w["atgm"], [(w["atgm_ammo"], rounds)], h, 40.0, gunner_from=gunner_from)
        st.set_editor_property("vehicles_only", True)
        return st
    mg = lambda h: station("MG", w["mg"], [(w["ball762"], 1000)], h, 90.0)

    # Bestand: Rollen und Faehigkeiten
    set_role("DA_Vehicle_Jeep", "Utility", ["Tow"])
    set_role("DA_Vehicle_Tank", "MBT")
    set_role("DA_Vehicle_SupplyTruck", "Supply", ["Tow"])
    set_role("DA_Vehicle_FuelTruck", "Fuel", ["Tow"])
    set_role("DA_Vehicle_Workshop", "Workshop", ["Tow"])
    set_role("DA_Vehicle_PatrolBoat", "Boat")
    set_role("DA_Vehicle_TransportHeli", "Helicopter")
    set_role("DA_Vehicle_FieldGun", "TowedGun", ["Trailer"])

    # 1.4 Leichte und Sonderfahrzeuge
    vehicle("DA_Vehicle_Humvee", "Leichtes geschuetztes Fahrzeug", "ProtectedUtility", (490, 220, 190), 3000, 1300,
            [("Fahrer", D, -1, False), ("Kommandant", C, -1, False), ("MG-Schuetze", G, 0, True)] + passengers(2),
            protection="Light", armor=(15, 12, 10, 8), caps=["Tow"], stations=[hmg(230.0)], weight=6.5, fuel=(95.0, 0.25))
    vehicle("DA_Vehicle_Motorcycle", "Motorrad", "Motorcycle", (210, 80, 110), 3500, 1500,
            [("Fahrer", D, -1, True), ("Sozius", P, -1, True)], caps=["OpenDriver"], weight=0.25, fuel=(18.0, 0.06),
            noise=(15000.0, 50000.0), sight=80000.0, accel=500.0, turn=250.0,
            surfaces=[("Road", 1.0, 1.0, 1.0), ("Terrain", 0.5, 1.4, 1.1), ("Forest", 0.35, 1.6, 1.1), ("Mud", 0.2, 2.0, 1.2), ("Snow", 0.25, 1.6, 1.1)])
    vehicle("DA_Vehicle_Quad", "Quad", "Quad", (200, 120, 120), 2200, 1100,
            [("Fahrer", D, -1, True), ("Mitfahrer", P, -1, True)], caps=["OpenDriver"], weight=0.4, fuel=(20.0, 0.08),
            noise=(15000.0, 45000.0), sight=80000.0, cargo_kg=200.0, turn=250.0,
            surfaces=[("Road", 1.0, 1.0, 1.0), ("Terrain", 0.8, 1.2, 1.0), ("Forest", 0.5, 1.4, 1.0), ("Mud", 0.5, 1.6, 1.1), ("Snow", 0.6, 1.4, 1.0)])
    vehicle("DA_Vehicle_SpecialForces", "Spezialkraefte-Fahrzeug", "SpecialForces", (520, 220, 200), 3200, 1500,
            [("Fahrer", D, -1, False), ("Kommandant", C, -1, False), ("MG-Schuetze", G, 0, True), ("GMW-Schuetze", G, 1, True), ("Mitfahrer", P, -1, True)],
            stations=[hmg(220.0), gmg(200.0)], weight=4.0, fuel=(200.0, 0.25), noise=(12000.0, 45000.0), sight=120000.0, conceal=0.7,
            surfaces=[("Road", 1.0, 1.0, 1.0), ("Terrain", 0.75, 1.3, 0.9), ("Forest", 0.4, 1.6, 1.0), ("Mud", 0.4, 1.8, 1.1), ("Snow", 0.45, 1.5, 1.0)])
    vehicle("DA_Vehicle_OverSnow", "Ueberschnee-Kettenfahrzeug", "OverSnow", (850, 190, 220), 1800, 1000,
            [("Fahrer", D, -1, False), ("Kommandant", C, -1, False)] + passengers(8), tracked=True, caps=["Amphibious"],
            weight=4.5, fuel=(250.0, 0.5),
            surfaces=[("Road", 1.0, 1.0, 1.0), ("Terrain", 0.9, 1.2, 1.0), ("Forest", 0.5, 1.4, 1.1), ("Mud", 0.9, 1.3, 1.0), ("Snow", 1.0, 1.0, 1.0)])

    # 1.1 Kampf- und Schuetzenfahrzeuge
    vehicle("DA_Vehicle_IFV", "Schuetzenpanzer", "IFV", (740, 340, 300), 1900, 900,
            [("Kommandant", C, -1, False), ("Richtschuetze", G, 0, False), ("Fahrer", D, -1, False)] + passengers(6),
            protection="Medium", armor=(120, 45, 30, 25), tracked=True, caps=["Dismount"], stations=[ac(), coax(0), atgm(2, gunner_from=0, h=300.0)],
            weight=32.0, fuel=(800.0, 2.5), noise=(35000.0, 100000.0), sight=150000.0, smoke=2)
    vehicle("DA_Vehicle_APC", "Gepanzerter Mannschaftstransporter", "APC", (790, 300, 240), 2800, 1300,
            [("Fahrer", D, -1, False), ("Kommandant", C, -1, False), ("Bediener FLW", G, 0, False)] + passengers(8),
            protection="Medium", armor=(45, 30, 25, 15), caps=["Dismount"], stations=[hmg(260.0)], weight=24.0,
            fuel=(500.0, 1.2), noise=(30000.0, 90000.0), sight=120000.0, smoke=1)
    vehicle("DA_Vehicle_Recon", "Spaehpanzer", "Recon", (580, 260, 230), 2800, 1100,
            [("Kommandant", C, -1, False), ("Richtschuetze", G, 0, False), ("Fahrer", D, -1, False), ("Beobachter", P, -1, False)],
            protection="Light", armor=(25, 20, 15, 10), stations=[hmg(250.0)], weight=12.0, fuel=(300.0, 0.6),
            noise=(10000.0, 40000.0), sight=225000.0, mast=300.0, smoke=1, conceal=0.6)
    vehicle("DA_Vehicle_ATGMCarrier", "Raketenjagdpanzer", "ATGM", (600, 260, 240), 2500, 1100,
            [("Kommandant", G, 1, False), ("Richtschuetze", G, 0, False), ("Fahrer", D, -1, False)],
            protection="Light", armor=(30, 20, 15, 10), stations=[atgm(10), mg(240.0)], weight=14.0, fuel=(300.0, 0.7), sight=180000.0, smoke=1)

    # 1.2 Unterstuetzung (Sonderwaffen folgen in A-M6/A-M7)
    vehicle("DA_Vehicle_MortarCarrier", "Panzermoerser", "Mortar", (650, 280, 230), 1900, 900,
            [("Kommandant", G, 1, False), ("Fahrer", D, -1, False), ("Moerserbedienung", G, 0, False), ("Ladeschuetze", P, -1, False)],
            protection="Light", armor=(30, 20, 15, 10), tracked=True, stations=[artillery("mortar120", 60, 230.0), mg(230.0)], weight=18.0, fuel=(400.0, 1.6))
    vehicle("DA_Vehicle_SPG", "Panzerhaubitze", "SPG", (1100, 360, 340), 1700, 800,
            [("Kommandant", G, 1, False), ("Richtschuetze", G, 0, False), ("Fahrer", D, -1, False), ("Ladeschuetze 1", P, -1, False), ("Ladeschuetze 2", P, -1, False)],
            protection="Medium", armor=(60, 30, 20, 15), tracked=True, stations=[artillery("howitzer", 40, 320.0), mg(320.0)], weight=55.0, fuel=(1000.0, 3.5))
    vehicle("DA_Vehicle_MLRS", "Raketenartillerie", "MLRS", (900, 290, 310), 2400, 1100,
            [("Kommandant", C, -1, False), ("Richtschuetze", G, 0, False), ("Fahrer", D, -1, False)],
            protection="Light", armor=(15, 10, 10, 5), stations=[artillery("mlrs", 12, 310.0)], weight=22.0, fuel=(400.0, 1.0))
    vehicle("DA_Vehicle_AAGun", "Flugabwehrkanonenpanzer", "AAGun", (750, 340, 400), 1800, 900,
            [("Kommandant", C, -1, False), ("Richtschuetze", G, 0, False), ("Fahrer", D, -1, False)],
            protection="Medium", armor=(60, 30, 20, 15), tracked=True, caps=["Sensor.Radar"], stations=[aa_cannon()],
            weight=40.0, fuel=(900.0, 3.0), sight=150000.0)
    vehicle("DA_Vehicle_SAMCommand", "Flugabwehr Feuerleitung", "SAM", (800, 260, 320), 2400, 1100,
            [("Fahrer", D, -1, False), ("Feuerleitoffizier", C, -1, False), ("Bediener", P, -1, False)],
            protection="Light", armor=(10, 10, 5, 5), caps=["Sensor.Radar"], weight=16.0, setup=120.0)
    vehicle("DA_Vehicle_SAMLauncher", "Flugabwehr-Starter", "SAMLauncher", (800, 260, 300), 2400, 1100,
            [("Fahrer", D, -1, False), ("Bediener", G, 0, False)], stations=[sam_launcher()], weight=15.0, setup=60.0)
    vehicle("DA_Vehicle_RadarTruck", "Radarfahrzeug", "Radar", (800, 260, 330), 2400, 1100,
            [("Fahrer", D, -1, False), ("Radarbediener", P, -1, False)], caps=["Sensor.Radar", "Sensor.CounterBattery"],
            weight=14.0, setup=180.0)
    vehicle("DA_Vehicle_RadarTrailer", "Radar-Anhaenger", "Radar", (450, 220, 280), 2400, 1100, [],
            caps=["Trailer", "Sensor.Radar"], weight=3.0, fuel=(0.0, 0.0), noise=(0.0, 0.0), setup=60.0)
    vehicle("DA_Vehicle_EngineerTank", "Pionierpanzer", "Engineer", (900, 360, 280), 1700, 800,
            [("Kommandant", C, -1, False), ("Fahrer", D, -1, False), ("Pionier", G, 0, False)],
            protection="Heavy", armor=(300, 150, 100, 60), tracked=True, caps=["ClearObstacles", "Tow"], stations=[mg(270.0)],
            weight=50.0, fuel=(1100.0, 4.0))
    vehicle("DA_Vehicle_MineClearer", "Minenraeumpanzer", "MineClearing", (950, 360, 260), 1500, 700,
            [("Kommandant", C, -1, False), ("Fahrer", D, -1, False)],
            protection="Heavy", armor=(300, 150, 100, 60), tracked=True, caps=["ClearMines"], weight=55.0, fuel=(1100.0, 4.0))
    vehicle("DA_Vehicle_BridgeLayer", "Brueckenlegepanzer", "Bridge", (1100, 400, 400), 1600, 800,
            [("Kommandant", C, -1, False), ("Fahrer", D, -1, False)],
            protection="Medium", armor=(150, 60, 40, 30), tracked=True, caps=["Bridge"], weight=48.0, fuel=(1100.0, 4.0))
    vehicle("DA_Vehicle_Recovery", "Bergepanzer", "Recovery", (900, 360, 270), 1700, 800,
            [("Kommandant", C, -1, False), ("Fahrer", D, -1, False), ("Mechaniker", G, 0, False)],
            protection="Heavy", armor=(300, 150, 100, 60), tracked=True, caps=["Tow"], stations=[mg(260.0)],
            weight=54.0, fuel=(1100.0, 4.0))
    vehicle("DA_Vehicle_Ambulance", "Sanitaetsfahrzeug", "Medical", (650, 250, 280), 2500, 1200,
            [("Fahrer", D, -1, False), ("Sanitaeter", P, -1, False)] + passengers(4),
            protection="Light", armor=(15, 12, 10, 8), caps=["MedicalTransport"], weight=12.0)

    # 1.3 / 1.5 Logistik, Fuehrung, Fernmelde, ELOKA
    vehicle("DA_Vehicle_Truck", "Lkw Truppentransport", "Truck", (850, 250, 320), 2400, 1100,
            [("Fahrer", D, -1, False), ("Beifahrer", C, -1, False)] + passengers(12), caps=["Tow"], weight=10.0,
            fuel=(300.0, 0.4), cargo_kg=2000.0)
    # Pionier-Lkw (Entscheidung des Benutzers 2026-11-09): die Pioniere bringen ihr Baumaterial selbst.
    # Vorher fuhr die Pioniergruppe den Truppentransport-Lkw - 0 m^3, kein zugelassenes Gut. Wer im
    # Menue Pioniere kaufte, konnte nichts bauen, was Material kostet, ohne zusaetzlich eine
    # Logistikkompanie mitzunehmen. Ein EIGENES Fahrzeug und nicht der Truppentransport-Lkw selbst,
    # weil den auch Aufklaerung und Radar fahren - die sollen kein Baumaterial tragen.
    # 60 Einheiten = 1500 kg / 3 m^3 von 2500 kg / 10 m^3: reicht fuer einen Bunker (40) und fuenf
    # Sandsackstellungen. Sprengmittel und Minen sind ZUGELASSEN (am Depot ladbar), aber nicht
    # geladen: geladene Minen wuerden die Pionier-KI ueberall Minenfelder legen lassen.
    vehicle("DA_Vehicle_EngineerTruck", "Pionier-Lkw", "Truck", (850, 250, 320), 2400, 1100,
            [("Fahrer", D, -1, False), ("Beifahrer", C, -1, False)] + passengers(12), caps=["Tow"], weight=10.0,
            fuel=(300.0, 0.4), cargo_kg=2500.0, cargo_m3=10.0,
            cargo_allowed=["MilSim.Supply.BuildMaterial", "MilSim.Supply.Explosives",
                           "MilSim.Supply.Mines.AntiTank", "MilSim.Supply.Mines.AntiPersonnel"],
            cargo_load=[("MilSim.Supply.BuildMaterial", 60)])
    vehicle("DA_Vehicle_CommandTruck", "Kommando-Lkw", "Command", (850, 250, 330), 2400, 1100,
            [("Fahrer", D, -1, False), ("Kommandant", C, -1, False)] + passengers(3),
            protection="Light", armor=(10, 10, 5, 5), caps=["CommandPost", "Tow"], weight=12.0, setup=60.0)
    vehicle("DA_Vehicle_CommsMast", "Fernmeldefahrzeug mit Antennenmast", "Comms", (700, 250, 300), 2400, 1100,
            [("Fahrer", D, -1, False), ("Fernmelder", P, -1, False)], caps=["Comms.Mast"], weight=9.0, setup=120.0, mast=1500.0)
    vehicle("DA_Vehicle_Satcom", "Satellitenfahrzeug", "Satcom", (650, 240, 320), 2400, 1100,
            [("Fahrer", D, -1, False), ("Fernmelder", P, -1, False)], caps=["Comms.Satellite"], weight=8.0, setup=300.0)
    vehicle("DA_Vehicle_EW", "ELOKA-Fahrzeug", "EW", (750, 260, 330), 2400, 1100,
            [("Fahrer", D, -1, False), ("Kommandant", C, -1, False), ("Bediener", P, -1, False)],
            protection="Light", armor=(15, 10, 10, 5), caps=["EW.DirectionFinding", "EW.Jamming"], weight=14.0, setup=120.0)


w = create_weapons()
create_vehicles(w)
log("Kapitel A: Fahrzeugtypen angelegt")


# ---------------------------------------------------------------- A-M2 Verbaende mit leichten Fahrzeugen

def unit_slot(unit_asset, role, count, commander):
    slot = unreal.MilOrgTemplateUnitSlot()
    slot.set_editor_property("unit", unit_asset)
    slot.set_editor_property("role", make_tag(role))
    slot.set_editor_property("count", count)
    slot.set_editor_property("is_commander", commander)
    return slot


def vehicle_slot(vehicle_asset, count):
    slot = unreal.MilOrgTemplateVehicleSlot()
    slot.set_editor_property("vehicle", vehicle_asset)
    slot.set_editor_property("count", count)
    return slot


def template(name, display, echelon_from, units, vehicles, children=None):
    t = get_or_create(DATA_ROOT + "/Organizations", name, unreal.MilOrgTemplate)
    t.set_editor_property("echelon", load(DATA_ROOT + "/Organizations/" + echelon_from).get_editor_property("echelon"))
    t.set_editor_property("display_name", unreal.Text(display))
    t.set_editor_property("units", units)
    t.set_editor_property("children", list(children or []))
    t.set_editor_property("vehicles", vehicles)
    save(t)
    return t


def create_light_templates():
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    V = lambda n: load(DATA_ROOT + "/Vehicles/DA_Vehicle_" + n)
    # Gruppe wie die motorisierte Gruppe: Fahrer als Einheit, Trupps als Unterverbaende
    squad_mot = load(DATA_ROOT + "/Organizations/DA_Org_SquadMot")
    squad_units = list(squad_mot.get_editor_property("units"))
    squad_children = list(squad_mot.get_editor_property("children"))
    template("DA_Org_SquadProtected", "Gruppe (geschuetzt)", "DA_Org_Squad", squad_units, [vehicle_slot(V("Humvee"), 2)], squad_children)
    template("DA_Org_SquadOverSnow", "Gruppe (Ueberschnee)", "DA_Org_Squad", squad_units, [vehicle_slot(V("OverSnow"), 1)], squad_children)
    template("DA_Org_TeamMotorcycle", "Kradtrupp", "DA_Org_Fireteam",
             [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 3, False)],
             [vehicle_slot(V("Motorcycle"), 2)])
    template("DA_Org_TeamQuad", "Quadtrupp", "DA_Org_Fireteam",
             [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 1, False)],
             [vehicle_slot(V("Quad"), 1)])
    template("DA_Org_TeamSpecialForces", "Spezialkraeftetrupp", "DA_Org_Fireteam",
             [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 2, False),
              unit_slot(U("MachineGunner"), "MilSim.Role.MachineGunner", 1, False), unit_slot(U("Grenadier"), "MilSim.Role.Grenadier", 1, False)],
             [vehicle_slot(V("SpecialForces"), 1)])


create_light_templates()
log("Kapitel A: Verbaende mit leichten Fahrzeugen angelegt (A-M2)")


# ---------------------------------------------------------------- A-M3 Panzergrenadiere

def create_ifv_templates():
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    squad = template("DA_Org_SquadIFV", "Panzergrenadiergruppe", "DA_Org_Squad",
                     [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False),
                      unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 5, False), unit_slot(U("MachineGunner"), "MilSim.Role.MachineGunner", 1, False),
                      unit_slot(U("AntiTank"), "MilSim.Role.AntiTank", 1, False)],
                     [vehicle_slot(load(DATA_ROOT + "/Vehicles/DA_Vehicle_IFV"), 1)])
    platoon = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_PlatoonIFV", unreal.MilOrgTemplate)
    platoon.set_editor_property("echelon", load(DATA_ROOT + "/Organizations/DA_Org_Platoon").get_editor_property("echelon"))
    platoon.set_editor_property("display_name", unreal.Text("Panzergrenadierzug"))
    platoon.set_editor_property("units", [])
    child = unreal.MilOrgTemplateChild()
    child.set_editor_property("template", squad)
    child.set_editor_property("count", 4)
    platoon.set_editor_property("children", [child])
    platoon.set_editor_property("vehicles", [])
    save(platoon)


create_ifv_templates()
log("Kapitel A: Panzergrenadiere angelegt (A-M3)")


# ---------------------------------------------------------------- A-M4 Panzerabwehr mit Lenkflugkoerpern

def create_atgm_team():
    weapon_asset = load(DATA_ROOT + "/Weapons/DA_Weapon_ATGMInfantry")
    path = DATA_ROOT + "/Units/DA_Unit_ATGM"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Units/DA_Unit_AntiTank", path)
    unit = load(path)
    unit.set_editor_property("display_name", unreal.Text("Lenkflugkoerper-Schuetze (Platzhalter)"))
    unit.set_editor_property("primary_weapon", weapon_asset)
    unit.set_editor_property("magazine_count", 3)
    unit.set_editor_property("secondary_weapon", None)
    unit.set_editor_property("secondary_ammo", 0)
    save(unit)
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    template("DA_Org_TeamATGM", "Panzerabwehrtrupp (Lenkflugkoerper)", "DA_Org_Fireteam",
             [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(unit, "MilSim.Role.AntiTank", 1, False),
              unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 1, False)], [])
    crew = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_ATGMCarrierCrew", unreal.MilOrgTemplate)
    crew.set_editor_property("echelon", load(DATA_ROOT + "/Organizations/DA_Org_Fireteam").get_editor_property("echelon"))
    crew.set_editor_property("display_name", unreal.Text("Raketenjagdpanzer-Besatzung"))
    crew.set_editor_property("units", [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 1, False),
                                       unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False)])
    crew.set_editor_property("children", [])
    crew.set_editor_property("vehicles", [vehicle_slot(load(DATA_ROOT + "/Vehicles/DA_Vehicle_ATGMCarrier"), 1)])
    save(crew)


create_atgm_team()
log("Kapitel A: Panzerabwehr mit Lenkflugkoerpern angelegt (A-M4)")


# ---------------------------------------------------------------- A-M5 Spaehtrupp und Transportpanzergruppe

def create_recon_templates():
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    template("DA_Org_TeamRecon", "Spaehtrupp", "DA_Org_Fireteam",
             [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False),
              unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 2, False)],
             [vehicle_slot(load(DATA_ROOT + "/Vehicles/DA_Vehicle_Recon"), 1)])
    squad_mot = load(DATA_ROOT + "/Organizations/DA_Org_SquadMot")
    template("DA_Org_SquadAPC", "Gruppe (Transportpanzer)", "DA_Org_Squad", list(squad_mot.get_editor_property("units")),
             [vehicle_slot(load(DATA_ROOT + "/Vehicles/DA_Vehicle_APC"), 1)], list(squad_mot.get_editor_property("children")))
    template("DA_Org_TeamJeep", "Jeeptrupp", "DA_Org_Fireteam",
             [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False),
              unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 2, False)],
             [vehicle_slot(load(DATA_ROOT + "/Vehicles/DA_Vehicle_Jeep"), 1)])


create_recon_templates()
log("Kapitel A: Spaehtrupp und Transportpanzergruppe angelegt (A-M5)")


# ---------------------------------------------------------------- A-M6 Anhaenger und Fahrzeugartillerie

def create_artillery_templates():
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    V = lambda n: load(DATA_ROOT + "/Vehicles/DA_Vehicle_" + n)
    crew3 = [unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True), unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False),
             unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 1, False)]
    template("DA_Org_RadarTowed", "Radartrupp (Anhaenger)", "DA_Org_Fireteam", crew3, [vehicle_slot(V("Truck"), 1), vehicle_slot(V("RadarTrailer"), 1)])
    gun_units = list(load(DATA_ROOT + "/Organizations/DA_Org_TeamArtillery").get_editor_property("units"))
    template("DA_Org_GunTowed", "Geschuetztrupp (gezogen)", "DA_Org_Fireteam", gun_units + [unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False)],
             [vehicle_slot(V("Truck"), 1), vehicle_slot(V("FieldGun"), 1)])
    template("DA_Org_MortarCarrierCrew", "Panzermoerser-Besatzung", "DA_Org_Fireteam",
             crew3 + [unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 1, False)], [vehicle_slot(V("MortarCarrier"), 1)])
    template("DA_Org_SPGCrew", "Panzerhaubitzen-Besatzung", "DA_Org_Fireteam",
             crew3 + [unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", 2, False)], [vehicle_slot(V("SPG"), 1)])
    template("DA_Org_MLRSCrew", "Raketenwerfer-Besatzung", "DA_Org_Fireteam", crew3, [vehicle_slot(V("MLRS"), 1)])


create_artillery_templates()
log("Kapitel A: Anhaenger und Fahrzeugartillerie angelegt (A-M6)")


# ---------------------------------------------------------------- A-M7 Sensoren und Flugabwehr

def create_air_defense_templates():
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    V = lambda n: load(DATA_ROOT + "/Vehicles/DA_Vehicle_" + n)
    lead = unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True)
    drv = unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False)
    rif = lambda n: unit_slot(U("Rifleman"), "MilSim.Role.Rifleman", n, False)
    template("DA_Org_AAGunCrew", "Flugabwehrkanonenpanzer-Besatzung", "DA_Org_Fireteam", [lead, drv, rif(1)], [vehicle_slot(V("AAGun"), 1)])
    template("DA_Org_SAMCommandCrew", "Flugabwehr-Feuerleitung", "DA_Org_Fireteam", [lead, drv, rif(1)], [vehicle_slot(V("SAMCommand"), 1)])
    template("DA_Org_SAMLauncherCrew", "Flugabwehr-Starter", "DA_Org_Fireteam", [lead, drv], [vehicle_slot(V("SAMLauncher"), 1)])
    template("DA_Org_RadarTruckCrew", "Radartrupp (Artillerieortung)", "DA_Org_Fireteam", [lead, drv], [vehicle_slot(V("RadarTruck"), 1)])


create_air_defense_templates()
log("Kapitel A: Sensoren und Flugabwehr angelegt (A-M7)")


# ---------------------------------------------------------------- A-M8 Fernmelde, ELOKA, Kommando-Lkw

def create_comms_templates():
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    V = lambda n: load(DATA_ROOT + "/Vehicles/DA_Vehicle_" + n)
    lead = unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True)
    drv = unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False)
    radio = unit_slot(U("Radio"), "MilSim.Role.Radio", 1, False)
    template("DA_Org_EWCrew", "ELOKA-Trupp", "DA_Org_Fireteam", [lead, drv, radio], [vehicle_slot(V("EW"), 1)])
    template("DA_Org_CommsCrew", "Fernmeldetrupp (Mast)", "DA_Org_Fireteam", [lead, drv], [vehicle_slot(V("CommsMast"), 1)])
    template("DA_Org_SatcomCrew", "Fernmeldetrupp (Satellit)", "DA_Org_Fireteam", [lead, drv], [vehicle_slot(V("Satcom"), 1)])
    template("DA_Org_CommandTeam", "Gefechtsstandtrupp (Kommando-Lkw)", "DA_Org_Fireteam", [lead, drv, radio], [vehicle_slot(V("CommandTruck"), 1)])


create_comms_templates()
log("Kapitel A: Fernmelde, ELOKA und Kommando-Lkw angelegt (A-M8)")


# ---------------------------------------------------------------- A-M9 Pionierfahrzeuge und Bruecken

def create_engineer_vehicle_content():
    path = DATA_ROOT + "/Structures/DA_Terrain_BridgeAVLB"
    if not eal.does_asset_exist(path):
        eal.duplicate_asset(DATA_ROOT + "/Structures/DA_Terrain_Bridge", path)
    bridge = load(path)
    bridge.set_editor_property("structure_type", make_tag("MilSim.Structure.BridgeAVLB"))
    bridge.set_editor_property("display_name", unreal.Text("Faltbruecke (Brueckenlegepanzer, 70 t)"))
    bridge.set_editor_property("half_extent", unreal.Vector2D(1300.0, 220.0))
    bridge.set_editor_property("height", 60.0)
    bridge.set_editor_property("bridge_load_tons", 70.0)
    bridge.set_editor_property("placeholder_color", unreal.LinearColor(0.25, 0.3, 0.2, 1.0))
    save(bridge)
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    V = lambda n: load(DATA_ROOT + "/Vehicles/DA_Vehicle_" + n)
    lead = unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True)
    drv = unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False)
    pio = unit_slot(U("Pioneer"), "MilSim.Role.Pioneer", 1, False)
    template("DA_Org_BridgeLayerCrew", "Brueckenlegepanzer-Besatzung", "DA_Org_Fireteam", [lead, drv], [vehicle_slot(V("BridgeLayer"), 1)])
    template("DA_Org_EngineerTankCrew", "Pionierpanzer-Besatzung", "DA_Org_Fireteam", [lead, drv, pio], [vehicle_slot(V("EngineerTank"), 1)])
    template("DA_Org_MineClearerCrew", "Minenraeumpanzer-Besatzung", "DA_Org_Fireteam", [lead, drv], [vehicle_slot(V("MineClearer"), 1)])


create_engineer_vehicle_content()
log("Kapitel A: Pionierfahrzeuge und Faltbruecke angelegt (A-M9)")


# ---------------------------------------------------------------- A-M10 Bergen und Sanitaet

def create_medical_templates():
    U = lambda n: load(DATA_ROOT + "/Units/DA_Unit_" + n)
    V = lambda n: load(DATA_ROOT + "/Vehicles/DA_Vehicle_" + n)
    lead = unit_slot(U("Leader"), "MilSim.Role.Leader", 1, True)
    drv = unit_slot(U("Driver"), "MilSim.Role.Driver", 1, False)
    template("DA_Org_RecoveryCrew", "Bergepanzer-Besatzung", "DA_Org_Fireteam", [lead, drv, unit_slot(U("Repairer"), "MilSim.Role.Repairer", 1, False)],
             [vehicle_slot(V("Recovery"), 1)])
    template("DA_Org_MedicalTeam", "Sanitaetstrupp", "DA_Org_Fireteam", [lead, drv, unit_slot(U("Medic"), "MilSim.Role.Medic", 1, False)],
             [vehicle_slot(V("Ambulance"), 1)])


create_medical_templates()
log("Kapitel A: Bergepanzer und Sanitaetstrupp angelegt (A-M10)")


# ---------------------------------------------------------------- A-M11 Lastfall Mech2

def create_mech2_platoon():
    platoon = get_or_create(DATA_ROOT + "/Organizations", "DA_Org_PlatoonMech2", unreal.MilOrgTemplate)
    platoon.set_editor_property("echelon", load(DATA_ROOT + "/Organizations/DA_Org_Platoon").get_editor_property("echelon"))
    platoon.set_editor_property("display_name", unreal.Text("Zug (mechanisiert, Lastfall Mech2)"))
    platoon.set_editor_property("units", [])
    squads = unreal.MilOrgTemplateChild()
    squads.set_editor_property("template", load(DATA_ROOT + "/Organizations/DA_Org_SquadIFV"))
    squads.set_editor_property("count", 3)
    tank = unreal.MilOrgTemplateChild()
    tank.set_editor_property("template", load(DATA_ROOT + "/Organizations/DA_Org_TankCrew"))
    tank.set_editor_property("count", 1)
    platoon.set_editor_property("children", [squads, tank])
    platoon.set_editor_property("vehicles", [])
    save(platoon)


create_mech2_platoon()
log("Kapitel A: Lastfall-Zug Mech2 angelegt (A-M11)")
