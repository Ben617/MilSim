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


def ship_defense(close_in=0.0, decoy=0.0, decoys=0, crew=0, radar=0.0, sonar=0.0, heli_deck=False):
    # B-M5/B-M6/B-M7: Nahbereichsabwehr, Taeuschkoerper, Besatzung (zahlenmaessig), Seeradar, Sonar, Hubschrauberdeck
    d = unreal.MilShipDefenseParams()
    d.set_editor_property("close_in_chance", close_in)
    d.set_editor_property("decoy_chance", decoy)
    d.set_editor_property("decoys", decoys)
    d.set_editor_property("crew_complement", crew)
    d.set_editor_property("surface_radar_range", radar)
    d.set_editor_property("sonar_range", sonar)
    d.set_editor_property("helicopter_deck", heli_deck)
    return d


def passengers(prefix, count, start=-200.0, step=60.0):
    out = []
    for k in range(count):
        out.append(seat("{} {}".format(prefix, k + 1), "MilSim.SeatRole.Passenger",
                        exit_offset=(start + step * k, 200.0 if k % 2 else -200.0)))
    return out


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


def create_corvette(mg_path="/Game/MilSim/Data/Weapons/DA_Weapon_MG.DA_Weapon_MG"):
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
    save(ship)
    log("Korvette angelegt")


def create_frigate():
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


def main():
    create_corvette()
    create_frigate()
    create_landing_ship()
    create_inflatable()
    create_assault_boat()
    create_landing_craft()
    create_amphibious_carrier()
    log("Kapitel B: Kleinfahrzeuge, Landungsboot und Schwimmpanzer angelegt")


main()
