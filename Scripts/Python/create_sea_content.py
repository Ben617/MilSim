"""Kapitel B (Seestreitkraefte): Fahrzeuge und Inhalte.

B-M2 Kleinfahrzeuge: Schlauchboot und Sturmboot (uebersetzen, anlanden).
B-M3 Landungsfahrzeuge: Landungsboot (Fahrzeug im Laderaum, Rampe), amphibisches Kettenfahrzeug.
B-M4 Kampfschiffe: Korvette mit Schiffsgeschuetz.
Alles PLATZHALTER: Quader mit Werten, keine Modelle.

Tiefgang (draft_cm) entscheidet, wie dicht ein Boot ans Ufer kommt; der Wendekreis waechst mit der Schiffslaenge.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
    -script="D:/MilSimClaude/Scripts/Python/create_sea_content.py" -unattended -nopause -nosplash
"""

import unreal

DATA_ROOT = "/Game/MilSim/Data"
eal = unreal.EditorAssetLibrary


def log(msg):
    unreal.log("[MilSim] " + msg)


def get_or_create(path, name, cls):
    full = "{}/{}".format(path, name)
    if eal.does_asset_exist(full):
        return eal.load_asset(full)
    return unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, cls, unreal.DataAssetFactory())


def save(asset):
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError("Speichern fehlgeschlagen: " + asset.get_name())


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


def make_tags(names):
    container = unreal.GameplayTagContainer()
    for name in names:
        container = unreal.GameplayTagLibrary.add_gameplay_tag_to_container(container, make_tag(name))
    return container


def seat(name, role, station=-1, exposed=False, exit_offset=(0.0, 0.0), seconds=2.0):
    s = unreal.MilVehicleSeatDef()
    s.set_editor_property("display_name", unreal.Text(name))
    s.set_editor_property("role", make_tag(role))
    s.set_editor_property("weapon_station", station)
    s.set_editor_property("exposed", exposed)
    s.set_editor_property("exit_offset", unreal.Vector2D(*exit_offset))
    s.set_editor_property("mount_seconds", seconds)
    return s


def zone(tag, health, damage_factor):
    z = unreal.MilVehicleZoneDef()
    z.set_editor_property("zone", make_tag(tag))
    z.set_editor_property("max_health", health)
    z.set_editor_property("hit_weight", damage_factor)
    return z


def movement(max_speed, reverse, cruise, accel, decel, turn, draft_cm):
    m = unreal.MilVehicleMovementParams()
    m.set_editor_property("max_speed", max_speed)
    m.set_editor_property("max_reverse_speed", reverse)
    m.set_editor_property("cruise_speed", cruise)
    m.set_editor_property("acceleration", accel)
    m.set_editor_property("deceleration", decel)
    m.set_editor_property("turn_radius", turn)
    m.set_editor_property("max_slope_degrees", 90.0)
    m.set_editor_property("draft_cm", draft_cm)
    return m


def common_vehicle(asset, display, dims, mov, weight_tons, fuel_cap, per_km, idle, noise_stand, noise_move, sight):
    asset.set_editor_property("display_name", unreal.Text(display))
    asset.set_editor_property("category", unreal.MilVehicleCategory.WATER)
    asset.set_editor_property("dimensions", unreal.Vector(*dims))
    asset.set_editor_property("movement", mov)
    asset.set_editor_property("weight_tons", weight_tons)
    fuel = unreal.MilVehicleFuelParams()
    fuel.set_editor_property("capacity", fuel_cap)
    fuel.set_editor_property("consumption_per_km", per_km)
    fuel.set_editor_property("idle_per_hour", idle)
    asset.set_editor_property("fuel", fuel)
    noise = unreal.MilVehicleNoiseParams()
    noise.set_editor_property("stationary", noise_stand)
    noise.set_editor_property("moving", noise_move)
    asset.set_editor_property("noise", noise)
    perception = unreal.MilPerceptionParams()
    perception.set_editor_property("sight_range", sight)
    asset.set_editor_property("perception", perception)
    asset.set_editor_property("surfaces", [])


def ship_defense(close_in=0.0, decoy=0.0, decoys=0, crew=0, radar=0.0, sonar=0.0, heli_deck=False,
                 generation="MODERN", aircraft=0, mines=0, mine_hunter=False, submarine=False):
    # B-M5/B-M6/B-M7: Nahbereichsabwehr, Taeuschkoerper, Besatzung (zahlenmaessig), Seeradar, Sonar, Hubschrauberdeck
    d = unreal.MilShipDefenseParams()
    d.set_editor_property("close_in_chance", close_in)
    d.set_editor_property("decoy_chance", decoy)
    d.set_editor_property("decoys", decoys)
    d.set_editor_property("crew_complement", crew)
    d.set_editor_property("surface_radar_range", radar)
    d.set_editor_property("sonar_range", sonar)
    d.set_editor_property("helicopter_deck", heli_deck)
    d.set_editor_property("generation", getattr(unreal.MilShipGeneration, generation))
    d.set_editor_property("aircraft_bays", aircraft)
    d.set_editor_property("naval_mines", mines)
    d.set_editor_property("mine_hunter", mine_hunter)
    d.set_editor_property("submarine", submarine)
    return d


def passengers(prefix, count, start=-200.0, step=60.0):
    out = []
    for k in range(count):
        out.append(seat("{} {}".format(prefix, k + 1), "MilSim.SeatRole.Passenger",
                        exit_offset=(start + step * k, 200.0 if k % 2 else -200.0)))
    return out


def weapon_common(name, display, wclass, ammo_tag, damage, penetration, eff, maxr, rpm, mag, reload_s, velocity,
                  dispersion=0.3, noise=400000.0):
    w = get_or_create(DATA_ROOT + "/Weapons", name, unreal.MilWeaponDefinition)
    w.set_editor_property("display_name", unreal.Text(display))
    stats = unreal.MilWeaponStats()
    stats.set_editor_property("ammo_type", make_tag(ammo_tag))
    stats.set_editor_property("weapon_class", make_tag(wclass))
    stats.set_editor_property("effective_range", eff)
    stats.set_editor_property("max_range", maxr)
    stats.set_editor_property("dispersion_degrees", dispersion)
    stats.set_editor_property("rounds_per_minute", rpm)
    stats.set_editor_property("burst_length", 1)
    stats.set_editor_property("burst_pause_seconds", 0.0)
    stats.set_editor_property("damage", damage)
    stats.set_editor_property("penetration", penetration)
    stats.set_editor_property("magazine_capacity", mag)
    stats.set_editor_property("reload_seconds", reload_s)
    stats.set_editor_property("projectile_threshold_distance", 1000000.0)
    stats.set_editor_property("muzzle_velocity", velocity)
    stats.set_editor_property("shot_noise_range", noise)
    return w, stats


def ammo(name, display, tag, damage, penetration, splash=0.0):
    a = get_or_create(DATA_ROOT + "/Ammo", name, unreal.MilAmmoDefinition)
    a.set_editor_property("display_name", unreal.Text(display))
    a.set_editor_property("ammo_type", make_tag(tag))
    a.set_editor_property("damage", damage)
    a.set_editor_property("penetration", penetration)
    a.set_editor_property("splash_radius", splash)
    a.set_editor_property("tracer", False)
    save(a)
    return a


def create_sea_weapons():
    """Seewaffen (B-M4/B-M5/B-M7): Schiffsgeschuetz, Seezielflugkoerper, Torpedo - alles PLATZHALTER."""
    # Schiffsgeschuetz 76 mm: direkt gegen Seeziele, als Steilfeuer gegen Landziele (Splitterwirkung)
    gun, stats = weapon_common("DA_Weapon_NavalGun76", "Schiffsgeschuetz 76 mm (Platzhalter)",
                               "MilSim.WeaponClass.NavalGun", "MilSim.Ammo.NavalGun",
                               damage=450.0, penetration=120.0, eff=800000.0, maxr=1600000.0, rpm=60.0, mag=80,
                               reload_s=20.0, velocity=92500.0, dispersion=0.25)
    gun.set_editor_property("stats", stats)
    sec = unreal.MilSecondaryWeaponParams()
    sec.set_editor_property("effect", unreal.MilSecondaryEffect.FRAGMENTATION)
    sec.set_editor_property("indirect", True)          # Feueranforderung an Land
    sec.set_editor_property("auto_use", False)
    sec.set_editor_property("blast_radius", 1200.0)
    sec.set_editor_property("blast_damage", 380.0)
    gun.set_editor_property("secondary", sec)
    save(gun)

    # Seezielflugkoerper: weit, gelenkt, feuern und vergessen; die Abwehr des Ziels entscheidet (B-M5)
    missile, mstats = weapon_common("DA_Weapon_AntiShipMissile", "Seezielflugkoerper (Platzhalter)",
                                    "MilSim.WeaponClass.AntiShip", "MilSim.Ammo.AntiShip",
                                    damage=2200.0, penetration=600.0, eff=4000000.0, maxr=8000000.0, rpm=4.0, mag=4,
                                    reload_s=120.0, velocity=28000.0, dispersion=0.0)
    mstats.set_editor_property("guided", True)
    mstats.set_editor_property("guided_speed", 28000.0)
    mstats.set_editor_property("fire_and_forget", True)
    mstats.set_editor_property("min_range", 50000.0)
    missile.set_editor_property("stats", mstats)
    save(missile)

    # Torpedo: langsam, unter Wasser, schwerer Rumpfschaden (B-M7, Grundlage fuer B-M13)
    torpedo, tstats = weapon_common("DA_Weapon_Torpedo", "Torpedo (Platzhalter)",
                                    "MilSim.WeaponClass.Torpedo", "MilSim.Ammo.Torpedo",
                                    damage=3000.0, penetration=800.0, eff=600000.0, maxr=1200000.0, rpm=2.0, mag=2,
                                    reload_s=180.0, velocity=4000.0, dispersion=0.0)
    tstats.set_editor_property("guided", True)
    tstats.set_editor_property("guided_speed", 4000.0)
    tstats.set_editor_property("fire_and_forget", True)
    tstats.set_editor_property("min_range", 20000.0)
    torpedo.set_editor_property("stats", tstats)
    save(torpedo)
    shells = ammo("DA_Ammo_NavalGun", "76/127 mm Schiffsgranate (Platzhalter)", "MilSim.Ammo.NavalGun", 450.0, 120.0, splash=1200.0)
    asm = ammo("DA_Ammo_AntiShip", "Seezielflugkoerper (Platzhalter)", "MilSim.Ammo.AntiShip", 2200.0, 600.0, splash=800.0)
    torp = ammo("DA_Ammo_Torpedo", "Torpedo (Platzhalter)", "MilSim.Ammo.Torpedo", 3000.0, 800.0, splash=600.0)
    log("Seewaffen angelegt: Schiffsgeschuetz, Seezielflugkoerper, Torpedo")
    return {"gun": gun, "missile": missile, "torpedo": torpedo,
            "gun_ammo": shells, "missile_ammo": asm, "torpedo_ammo": torp}


def station(name, weapon_asset, ammo_asset, rounds, height, min_yaw=-180.0, max_yaw=180.0, traverse=60.0):
    st = unreal.MilWeaponStationDef()
    st.set_editor_property("display_name", unreal.Text(name))
    st.set_editor_property("weapon", weapon_asset)
    st.set_editor_property("traverse_degrees_per_second", traverse)
    st.set_editor_property("min_yaw", min_yaw)
    st.set_editor_property("max_yaw", max_yaw)
    st.set_editor_property("mount_height", height)
    entry = unreal.MilAmmoLoad()
    entry.set_editor_property("ammo", ammo_asset)
    entry.set_editor_property("rounds", rounds)
    st.set_editor_property("ammo", [entry])
    return st


def create_inflatable():
    # Schlauchboot (B-M2): 1 Bootsfuehrer, 6 Mitfahrer; fast kein Tiefgang, geht bis auf den Strand
    boat = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Inflatable", unreal.MilVehicleDefinition)
    common_vehicle(boat, "Schlauchboot (Platzhalter)", (500.0, 200.0, 90.0),
                   movement(1100.0, 300.0, 700.0, 300.0, 500.0, 400.0, 30.0), 2.0, 60.0, 2.0, 1.0, 20000.0, 50000.0, 60000.0)
    boat.set_editor_property("seats", [seat("Bootsfuehrer", "MilSim.SeatRole.Driver", exit_offset=(100.0, -200.0))]
                             + passengers("Mitfahrer", 6))
    boat.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 40.0, 2.0), zone("MilSim.VehicleZone.Hull", 60.0, 5.0),
        zone("MilSim.VehicleZone.Crew", 40.0, 2.0)])
    boat.set_editor_property("ship", ship_defense(crew=1))
    save(boat)
    log("Schlauchboot angelegt")


def create_assault_boat():
    # Sturmboot (B-M2): 2 Besatzung (Bootsfuehrer, MG), 10 Mitfahrer; schnelles Uebersetzen
    boat = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_AssaultBoat", unreal.MilVehicleDefinition)
    common_vehicle(boat, "Sturmboot (Platzhalter)", (800.0, 250.0, 150.0),
                   movement(2000.0, 400.0, 1200.0, 350.0, 600.0, 700.0, 60.0), 6.0, 150.0, 4.0, 2.0, 30000.0, 80000.0, 70000.0)
    boat.set_editor_property("seats", [seat("Bootsfuehrer", "MilSim.SeatRole.Driver", exit_offset=(100.0, -250.0))]
                             + passengers("Mitfahrer", 10))
    boat.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 80.0, 2.0), zone("MilSim.VehicleZone.Hull", 120.0, 5.0),
        zone("MilSim.VehicleZone.Crew", 60.0, 2.0)])
    save(boat)
    log("Sturmboot angelegt")


def create_landing_craft():
    # Landungsboot (B-M3): Bootsfuehrer, MG, 20 Mitfahrer ODER ein Fahrzeug bis 30 t ueber die Bugrampe
    boat = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_LandingCraft", unreal.MilVehicleDefinition)
    common_vehicle(boat, "Landungsboot (Platzhalter)", (2300.0, 650.0, 400.0),
                   movement(1600.0, 400.0, 1000.0, 200.0, 400.0, 2500.0, 120.0), 95.0, 2000.0, 20.0, 8.0, 50000.0, 120000.0, 90000.0)
    boat.set_editor_property("seats", [seat("Bootsfuehrer", "MilSim.SeatRole.Driver", exit_offset=(600.0, -350.0)),
                                       seat("MG-Schuetze", "MilSim.SeatRole.Gunner", exposed=True, exit_offset=(500.0, 350.0))]
                             + passengers("Mitfahrer", 20, start=-700.0, step=70.0))
    boat.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 200.0, 2.0), zone("MilSim.VehicleZone.Hull", 400.0, 5.0),
        zone("MilSim.VehicleZone.Crew", 150.0, 2.0), zone("MilSim.VehicleZone.Fuel", 100.0, 1.0)])
    boat.set_editor_property("ship", ship_defense(crew=6))
    cargo = unreal.MilVehicleCargoParams()
    cargo.set_editor_property("capacity_kg", 30000.0)
    cargo.set_editor_property("vehicle_bays", 1)           # ein Fahrzeug ueber die Bugrampe
    cargo.set_editor_property("max_vehicle_weight_tons", 30.0)
    boat.set_editor_property("cargo", cargo)
    save(boat)
    log("Landungsboot angelegt")


def create_amphibious_carrier():
    # Amphibisches Kettenfahrzeug (B-M3): faehrt an Land und schwimmt; Land-Kategorie mit Schwimmfaehigkeit
    veh = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_AmphibiousAPC", unreal.MilVehicleDefinition)
    veh.set_editor_property("display_name", unreal.Text("Schwimmpanzer (Platzhalter)"))
    veh.set_editor_property("category", unreal.MilVehicleCategory.LAND)
    veh.set_editor_property("dimensions", unreal.Vector(700.0, 300.0, 250.0))
    mov = movement(1800.0, 600.0, 1100.0, 300.0, 600.0, 600.0, 0.0)
    mov.set_editor_property("max_slope_degrees", 35.0)
    mov.set_editor_property("tracked", True)
    mov.set_editor_property("amphibious", True)
    mov.set_editor_property("amphibious_speed_factor", 0.3)
    veh.set_editor_property("movement", mov)
    veh.set_editor_property("weight_tons", 14.0)
    fuel = unreal.MilVehicleFuelParams()
    fuel.set_editor_property("capacity", 400.0)
    fuel.set_editor_property("consumption_per_km", 4.0)
    fuel.set_editor_property("idle_per_hour", 3.0)
    veh.set_editor_property("fuel", fuel)
    noise = unreal.MilVehicleNoiseParams()
    noise.set_editor_property("stationary", 40000.0)
    noise.set_editor_property("moving", 100000.0)
    veh.set_editor_property("noise", noise)
    perception = unreal.MilPerceptionParams()
    perception.set_editor_property("sight_range", 80000.0)
    veh.set_editor_property("perception", perception)
    veh.set_editor_property("seats", [seat("Fahrer", "MilSim.SeatRole.Driver", exit_offset=(200.0, -200.0)),
                                      seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(100.0, 200.0))]
                            + passengers("Absitzer", 8, start=-200.0, step=50.0))
    veh.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 150.0, 2.0), zone("MilSim.VehicleZone.Hull", 300.0, 5.0),
        zone("MilSim.VehicleZone.Crew", 120.0, 2.0)])
    save(veh)
    log("Schwimmpanzer angelegt")


def create_corvette(weapons):
    # Korvette (B-M4): Schiffsgeschuetz 76 mm, Besatzung 60 (nur zahlenmaessig gefuehrt), grosser Tiefgang
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Corvette", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Korvette (Platzhalter)", (9000.0, 1300.0, 1800.0),
                   movement(2600.0, 500.0, 1600.0, 120.0, 200.0, 25000.0, 300.0), 700.0, 90000.0, 180.0, 60.0,
                   80000.0, 200000.0, 300000.0)
    # Besatzung: nur Fuehrung und Geschuetz als Plaetze; die uebrige Mannschaft fuehrt das Seesubsystem als Zahl
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -600.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -600.0)),
                                       seat("Geschuetzfuehrer", "MilSim.SeatRole.Gunner", station=0, exit_offset=(400.0, 600.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 600.0, 2.0),   # Antrieb
        zone("MilSim.VehicleZone.Weapons", 400.0, 1.0),
        zone("MilSim.VehicleZone.Hull", 1500.0, 6.0),      # Rumpf: Treffer hier fuehren zu Wassereinbruch
        zone("MilSim.VehicleZone.Crew", 300.0, 1.0),
        zone("MilSim.VehicleZone.Fuel", 200.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.45, decoy=0.35, decoys=8, crew=60, radar=4000000.0))
    ship.set_editor_property("weapon_stations", [station("Geschuetz 76 mm", weapons["gun"], weapons["gun_ammo"], 400, 600.0),
                                                 station("Seezielflugkoerper", weapons["missile"], weapons["missile_ammo"], 4, 500.0)])
    save(ship)
    log("Korvette angelegt")


def create_frigate(weapons):
    # Fregatte (B-M6): Flugabwehr, Bordhubschrauber, Sonar; Besatzung 150 (zahlenmaessig)
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Frigate", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Fregatte (Platzhalter)", (14000.0, 1700.0, 2400.0),
                   movement(2800.0, 500.0, 1700.0, 100.0, 180.0, 45000.0, 450.0), 4500.0, 300000.0, 400.0, 120.0,
                   90000.0, 240000.0, 400000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -800.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -800.0)),
                                       seat("Geschuetzfuehrer", "MilSim.SeatRole.Gunner", station=0, exit_offset=(400.0, 800.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 900.0, 2.0), zone("MilSim.VehicleZone.Weapons", 700.0, 1.0),
        zone("MilSim.VehicleZone.Hull", 2600.0, 6.0), zone("MilSim.VehicleZone.Crew", 500.0, 1.0),
        zone("MilSim.VehicleZone.Fuel", 400.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.6, decoy=0.45, decoys=12, crew=150,
                                                  radar=8000000.0, sonar=600000.0, heli_deck=True))
    ship.set_editor_property("weapon_stations", [station("Geschuetz 127 mm", weapons["gun"], weapons["gun_ammo"], 600, 800.0),
                                                 station("Seezielflugkoerper", weapons["missile"], weapons["missile_ammo"], 8, 700.0),
                                                 station("Torpedorohre", weapons["torpedo"], weapons["torpedo_ammo"], 6, 400.0)])
    save(ship)
    log("Fregatte angelegt")


def create_landing_ship():
    # Landungsschiff (B-M6): nimmt Landungsboote und Fahrzeuge auf, Hubschrauberdeck; Besatzung 120
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_LandingShip", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Landungsschiff (Platzhalter)", (12000.0, 2000.0, 2600.0),
                   movement(1800.0, 400.0, 1200.0, 80.0, 150.0, 40000.0, 500.0), 3500.0, 250000.0, 350.0, 110.0,
                   85000.0, 220000.0, 250000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -900.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -900.0))]
                             + passengers("Landungstruppe", 20, start=-900.0, step=90.0))
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 800.0, 2.0), zone("MilSim.VehicleZone.Hull", 2400.0, 6.0),
        zone("MilSim.VehicleZone.Crew", 450.0, 1.0), zone("MilSim.VehicleZone.Fuel", 350.0, 1.0)])
    cargo = unreal.MilVehicleCargoParams()
    cargo.set_editor_property("capacity_kg", 400000.0)
    cargo.set_editor_property("vehicle_bays", 4)            # Landungsboote bzw. Fahrzeuge
    cargo.set_editor_property("max_vehicle_weight_tons", 100.0)
    ship.set_editor_property("cargo", cargo)
    ship.set_editor_property("ship", ship_defense(close_in=0.3, decoy=0.3, decoys=6, crew=120,
                                                  radar=3000000.0, heli_deck=True))
    save(ship)
    log("Landungsschiff angelegt")



# ---------------------------------------------------------------- zweite Stufe (B-M9 bis B-M13)

def create_destroyer(weapons):
    # Zerstoerer (B-M9): Flottenluftverteidigung, Senkrechtstartanlage (als Flugkoerperstation), zwei Bordhubschrauber
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Destroyer", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Zerstoerer (Platzhalter)", (16000.0, 1900.0, 2800.0),
                   movement(3000.0, 500.0, 1800.0, 90.0, 160.0, 55000.0, 550.0), 8000.0, 500000.0, 600.0, 180.0,
                   95000.0, 260000.0, 500000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -900.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -900.0)),
                                       seat("Geschuetzfuehrer", "MilSim.SeatRole.Gunner", station=0, exit_offset=(400.0, 900.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 1200.0, 2.0), zone("MilSim.VehicleZone.Weapons", 900.0, 1.0),
        zone("MilSim.VehicleZone.Hull", 3200.0, 6.0), zone("MilSim.VehicleZone.Crew", 700.0, 1.0),
        zone("MilSim.VehicleZone.Fuel", 500.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.7, decoy=0.5, decoys=16, crew=250,
                                                  radar=12000000.0, sonar=900000.0, heli_deck=True, aircraft=2))
    ship.set_editor_property("weapon_stations", [station("Geschuetz 127 mm", weapons["gun"], weapons["gun_ammo"], 800, 900.0),
                                                 station("Senkrechtstartanlage", weapons["missile"], weapons["missile_ammo"], 32, 800.0),
                                                 station("Torpedorohre", weapons["torpedo"], weapons["torpedo_ammo"], 8, 400.0)])
    save(ship)
    log("Zerstoerer angelegt")


def create_cruiser(weapons):
    # Kreuzer (B-M9): mehr Startzellen, schwimmender Flugabwehrschirm
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Cruiser", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Kreuzer (Platzhalter)", (18000.0, 2100.0, 3200.0),
                   movement(2900.0, 500.0, 1700.0, 80.0, 150.0, 65000.0, 650.0), 12000.0, 700000.0, 800.0, 240.0,
                   100000.0, 280000.0, 600000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -1000.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -1000.0)),
                                       seat("Geschuetzfuehrer", "MilSim.SeatRole.Gunner", station=0, exit_offset=(400.0, 1000.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 1500.0, 2.0), zone("MilSim.VehicleZone.Weapons", 1200.0, 1.0),
        zone("MilSim.VehicleZone.Hull", 4000.0, 6.0), zone("MilSim.VehicleZone.Crew", 900.0, 1.0),
        zone("MilSim.VehicleZone.Fuel", 600.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.8, decoy=0.55, decoys=24, crew=400,
                                                  radar=18000000.0, sonar=800000.0, heli_deck=True, aircraft=2))
    ship.set_editor_property("weapon_stations", [station("Geschuetz 127 mm", weapons["gun"], weapons["gun_ammo"], 900, 1000.0),
                                                 station("Senkrechtstartanlage", weapons["missile"], weapons["missile_ammo"], 64, 900.0)])
    save(ship)
    log("Kreuzer angelegt")


def create_veteran_battleship(weapons):
    # Reaktiviertes Grosskampfschiff (B-M9, Entscheidung Paragraph 9 Nr. 7): alte Klasse im Dienst, schwere
    # Geschuetze fuer die Feuerunterstuetzung, dafuer kurze Sensorreichweite und sehr grosse Besatzung
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_VeteranBattleship", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Grosskampfschiff, reaktiviert (Platzhalter)", (27000.0, 3300.0, 4000.0),
                   movement(2400.0, 400.0, 1500.0, 50.0, 100.0, 90000.0, 1100.0), 45000.0, 2000000.0, 2500.0, 600.0,
                   120000.0, 320000.0, 400000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -1400.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -1400.0)),
                                       seat("Geschuetzfuehrer", "MilSim.SeatRole.Gunner", station=0, exit_offset=(400.0, 1400.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 2500.0, 2.0), zone("MilSim.VehicleZone.Weapons", 2000.0, 1.0),
        zone("MilSim.VehicleZone.Hull", 9000.0, 6.0), zone("MilSim.VehicleZone.Crew", 1800.0, 1.0),
        zone("MilSim.VehicleZone.Fuel", 900.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.35, decoy=0.25, decoys=8, crew=1500,
                                                  radar=3000000.0, heli_deck=True, generation="VETERAN"))
    # Drei schwere Tuerme: dreifache Munition, dieselbe Platzhalterwaffe
    ship.set_editor_property("weapon_stations", [station("Schwerer Turm I", weapons["gun"], weapons["gun_ammo"], 400, 1200.0),
                                                 station("Schwerer Turm II", weapons["gun"], weapons["gun_ammo"], 400, 1200.0),
                                                 station("Schwerer Turm III", weapons["gun"], weapons["gun_ammo"], 400, 1200.0)])
    save(ship)
    log("Reaktiviertes Grosskampfschiff angelegt")


def create_minelayer():
    # Minenleger (B-M10): Minenschacht mit 100 Seeminen
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Minelayer", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Minenleger (Platzhalter)", (7000.0, 1200.0, 1500.0),
                   movement(1800.0, 400.0, 1200.0, 100.0, 180.0, 20000.0, 280.0), 500.0, 70000.0, 150.0, 50.0,
                   70000.0, 180000.0, 200000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -500.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -500.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 400.0, 2.0), zone("MilSim.VehicleZone.Hull", 1000.0, 6.0),
        zone("MilSim.VehicleZone.Crew", 250.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.15, decoy=0.2, decoys=4, crew=40,
                                                  radar=2000000.0, mines=100))
    save(ship)
    log("Minenleger angelegt")


def create_minehunter():
    # Minenjagdboot (B-M10): Sonar und Raeumgeraet
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_MineHunter", unreal.MilVehicleDefinition)
    common_vehicle(ship, "Minenjagdboot (Platzhalter)", (5000.0, 1000.0, 1200.0),
                   movement(1500.0, 400.0, 900.0, 120.0, 200.0, 12000.0, 250.0), 350.0, 50000.0, 110.0, 40.0,
                   60000.0, 150000.0, 180000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -400.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -400.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 300.0, 2.0), zone("MilSim.VehicleZone.Hull", 800.0, 6.0),
        zone("MilSim.VehicleZone.Crew", 200.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.1, decoy=0.2, decoys=4, crew=30,
                                                  radar=1500000.0, sonar=800000.0, mine_hunter=True))
    save(ship)
    log("Minenjagdboot angelegt")


def create_carriers():
    # Traeger (B-M11): Hubschrauber-, Drohnen- und leichter Flugzeugtraeger - Schiffe mit Flugdeck
    data = [("DA_Vehicle_HelicopterCarrier", "Hubschraubertraeger (Platzhalter)", 6, 300, 20000.0, 700.0),
            ("DA_Vehicle_DroneCarrier", "Drohnentraeger (Platzhalter)", 12, 200, 15000.0, 600.0),
            ("DA_Vehicle_LightCarrier", "Leichter Flugzeugtraeger (Platzhalter)", 10, 600, 30000.0, 850.0)]
    for name, display, bays, crew, weight, draft in data:
        ship = get_or_create(DATA_ROOT + "/Vehicles", name, unreal.MilVehicleDefinition)
        common_vehicle(ship, display, (22000.0, 3000.0, 3600.0),
                       movement(2400.0, 400.0, 1500.0, 70.0, 130.0, 70000.0, draft), weight, 900000.0, 1200.0, 300.0,
                       110000.0, 300000.0, 400000.0)
        ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -1200.0)),
                                           seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -1200.0))])
        ship.set_editor_property("zones", [
            zone("MilSim.VehicleZone.Mobility", 1400.0, 2.0), zone("MilSim.VehicleZone.Hull", 4500.0, 6.0),
            zone("MilSim.VehicleZone.Crew", 1000.0, 1.0), zone("MilSim.VehicleZone.Fuel", 700.0, 1.0)])
        ship.set_editor_property("ship", ship_defense(close_in=0.4, decoy=0.4, decoys=12, crew=crew,
                                                      radar=6000000.0, heli_deck=True, aircraft=bays))
        save(ship)
    log("Traeger angelegt (Hubschrauber, Drohnen, leicht)")


def create_auxiliaries():
    # Hilfsschiffe (B-M12): Versorger, Werkstatt-, Hospital-, Bergungs- und Aufklaerungsschiff.
    # Sie docken an die Logistik aus Phase 6 an: Ladung, Instandsetzung, Verwundetentransport.
    data = [("DA_Vehicle_SupplyShip", "Versorger (Platzhalter)", 2000000.0, 120, [], 600.0),
            ("DA_Vehicle_RepairShip", "Werkstattschiff (Platzhalter)", 400000.0, 150,
             ["MilSim.Ability.Repair"], 550.0),
            ("DA_Vehicle_HospitalShip", "Hospitalschiff (Platzhalter)", 200000.0, 200,
             ["MilSim.VehicleCapability.MedicalTransport"], 600.0),
            ("DA_Vehicle_SalvageShip", "Bergungsschiff (Platzhalter)", 300000.0, 80,
             ["MilSim.VehicleCapability.Tow"], 500.0),
            ("DA_Vehicle_ReconShip", "Aufklaerungsschiff (Platzhalter)", 100000.0, 90,
             ["MilSim.VehicleCapability.Sensor.Radar"], 450.0)]
    for name, display, cargo_kg, crew, abilities, draft in data:
        ship = get_or_create(DATA_ROOT + "/Vehicles", name, unreal.MilVehicleDefinition)
        common_vehicle(ship, display, (13000.0, 1800.0, 2200.0),
                       movement(1700.0, 400.0, 1100.0, 70.0, 130.0, 35000.0, draft), 6000.0, 400000.0, 500.0, 150.0,
                       80000.0, 200000.0, 250000.0)
        ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -800.0)),
                                           seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(200.0, -800.0))])
        ship.set_editor_property("zones", [
            zone("MilSim.VehicleZone.Mobility", 700.0, 2.0), zone("MilSim.VehicleZone.Hull", 2000.0, 6.0),
            zone("MilSim.VehicleZone.Crew", 400.0, 1.0), zone("MilSim.VehicleZone.Fuel", 300.0, 1.0)])
        cargo = unreal.MilVehicleCargoParams()
        cargo.set_editor_property("capacity_kg", cargo_kg)
        ship.set_editor_property("cargo", cargo)
        radar = 6000000.0 if name.endswith("ReconShip") else 2500000.0
        ship.set_editor_property("ship", ship_defense(close_in=0.1, decoy=0.25, decoys=6, crew=crew, radar=radar))
        if abilities:
            ship.set_editor_property("capabilities", make_tags(abilities))
        save(ship)
    log("Hilfsschiffe angelegt (Versorger, Werkstatt, Hospital, Bergung, Aufklaerung)")


def create_submarine(weapons):
    # U-Boot (B-M13): taucht, nur mit Sonar zu finden, Torpedos als Hauptwaffe
    ship = get_or_create(DATA_ROOT + "/Vehicles", "DA_Vehicle_Submarine", unreal.MilVehicleDefinition)
    common_vehicle(ship, "U-Boot (Platzhalter)", (7000.0, 800.0, 900.0),
                   movement(1400.0, 400.0, 900.0, 60.0, 120.0, 30000.0, 700.0), 2500.0, 200000.0, 250.0, 60.0,
                   30000.0, 90000.0, 150000.0)
    ship.set_editor_property("seats", [seat("Kommandant", "MilSim.SeatRole.Commander", exit_offset=(0.0, -300.0)),
                                       seat("Rudergaenger", "MilSim.SeatRole.Driver", exit_offset=(150.0, -300.0)),
                                       seat("Waffenleitstand", "MilSim.SeatRole.Gunner", station=0, exit_offset=(300.0, 300.0))])
    ship.set_editor_property("zones", [
        zone("MilSim.VehicleZone.Mobility", 500.0, 2.0), zone("MilSim.VehicleZone.Weapons", 400.0, 1.0),
        zone("MilSim.VehicleZone.Hull", 1400.0, 6.0), zone("MilSim.VehicleZone.Crew", 300.0, 1.0)])
    ship.set_editor_property("ship", ship_defense(close_in=0.0, decoy=0.3, decoys=6, crew=55,
                                                  radar=600000.0, sonar=1500000.0, submarine=True))
    ship.set_editor_property("weapon_stations", [station("Torpedorohre", weapons["torpedo"], weapons["torpedo_ammo"], 18, 100.0)])
    save(ship)
    log("U-Boot angelegt")


def main():
    weapons = create_sea_weapons()
    create_corvette(weapons)
    create_frigate(weapons)
    # zweite Stufe (B-M9 bis B-M13)
    create_destroyer(weapons)
    create_cruiser(weapons)
    create_veteran_battleship(weapons)
    create_minelayer()
    create_minehunter()
    create_carriers()
    create_auxiliaries()
    create_submarine(weapons)
    create_landing_ship()
    create_inflatable()
    create_assault_boat()
    create_landing_craft()
    create_amphibious_carrier()
    log("Kapitel B: Kleinfahrzeuge, Landungsboot und Schwimmpanzer angelegt")


main()
