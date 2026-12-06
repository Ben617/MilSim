"""Einfuhr der Realdaten (Block E, docs/CONCEPT_CONTENT.md §4, E-M1).

Liest `Data/Real/*.csv` und legt je Zeile ein Data Asset unter /Game/MilSim/Data/Real/<Gattung>/ an oder aktualisiert
es. Ein reales Modell ERBT von seiner generischen Typvorlage (Spalte `type`): Das Skript kopiert zuerst alle Werte
der Vorlage (`MilRealDataLibrary.copy_from_template`) und ueberschreibt dann nur, was die Zeile nennt. Die
Umrechnung realer Groessen in Spielwerte kommt aus dem C++-Code (`MilRealData.h`, E-M3) - hier wird nichts
nachgebaut. Generische Typen werden nie veraendert.

Idempotent: jeder Lauf ergibt dieselben Assets (Vorlage kopieren, Zeile anwenden). Unbekannte Spalten werden im
Pruefbericht gemeldet, nicht verschluckt. Pruefbericht: Saved/Reports/RealData_<Zeit>.md.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/import_real_data.py" -unattended -nopause -nosplash
"""

import csv
import datetime
import os

import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DATA_DIR = os.path.join(PROJECT, "Data", "Real")
REPORT_DIR = os.path.join(PROJECT, "Saved", "Reports")
DATA_ROOT = "/Game/MilSim/Data"
REAL_ROOT = DATA_ROOT + "/Real"
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
lib = unreal.MilRealDataLibrary

REQUIRED = ["id", "nation", "type", "designation", "year", "source", "note"]

# Fachspalten je Gattung (alles andere ist unbekannt und wird gemeldet)
COLUMNS = {
    # Anstrich (FM-1): Muster T_Camo_<camo_pattern>, Farben "#hex;#hex;..." (Farbe 0 zuerst), Kachel in cm
    "nations": ["short_code", "color_primary", "color_secondary", "language", "camo_pattern", "camo_colors", "camo_scale_cm"],
    "ammo": ["caliber_mm", "projectile_g", "muzzle_velocity_mps", "damage", "penetration_mm_rha", "splash_radius_m"],
    "weapons": ["caliber_mm", "projectile_g", "muzzle_velocity_mps", "damage", "penetration_mm_rha", "rate_per_min",
                "magazine", "reload_s", "effective_range_m", "max_range_m", "guided_speed_mps"],
    "vehicles": ["mass_t", "power_hp", "speed_road_kmh", "speed_terrain_kmh", "range_km", "fuel_l", "gradient_pct",
                 "armor_front_mm_rha", "armor_side_mm_rha", "armor_rear_mm_rha", "armor_top_mm_rha", "sight_range_m",
                 "length_m", "width_m", "height_m", "thermal", "main_weapon", "main_ammo", "sensor_height_m",
                 "thermal_generation", "multispectral_camo", "radar_range_m"],
    "aircraft": ["mass_t", "speed_max_kmh", "range_km", "fuel_l", "sight_range_m", "length_m", "width_m", "height_m",
                 "thermal", "main_weapon", "main_ammo"],
    "ships": ["mass_t", "speed_kn", "range_km", "crew_complement", "sight_range_m", "length_m", "width_m", "height_m",
              "main_weapon", "main_ammo", "draft_m"],
    "soldiers": ["primary_weapon", "secondary_weapon", "magazines", "grenades", "helmet_class", "vest_class",
                 "protection_weight_kg", "night_device", "craft_training", "physical_training"],
    # Gliederung je Nation: generische Gliederung mit ersetzten Typen ("alt=neu;alt=neu"), auch Unterverbaende
    # branch (optional): Truppengattung, wenn die generische Vorlage keine hat (sonst kein vollstaendiger Katalogeintrag)
    "organizations": ["replace", "short_name", "catalog", "branch"],
}

# Reihenfolge: Bezuege (Waffe -> Fahrzeug/Soldat -> Gliederung) muessen vorher stehen
ORDER = ["nations", "ammo", "weapons", "vehicles", "aircraft", "ships", "soldiers", "organizations"]

CLASS = {
    "nations": unreal.MilNationDefinition, "ammo": unreal.MilAmmoDefinition, "weapons": unreal.MilWeaponDefinition,
    "vehicles": unreal.MilVehicleDefinition, "aircraft": unreal.MilVehicleDefinition, "ships": unreal.MilVehicleDefinition,
    "soldiers": unreal.MilUnitDefinition, "organizations": unreal.MilOrgTemplate,
}
FOLDER = {"nations": "Nations", "ammo": "Ammo", "weapons": "Weapons", "vehicles": "Vehicles", "aircraft": "Aircraft",
          "ships": "Ships", "soldiers": "Soldiers", "organizations": "Organizations"}

# Spalten, die bislang keine Wirkung im Spiel haben (werden gefuehrt und im Bericht genannt)
# AU-M3 (2026-11-16): thermal wirkt jetzt (bThermalSight) - keine Spalte mehr ohne Wirkung
NO_EFFECT_YET = {}


def log(msg):
    unreal.log("[MilSim RealData] " + msg)


def make_tag(name):
    tag = unreal.GameplayTag()
    tag.import_text('(TagName="{}")'.format(name))
    if not unreal.GameplayTagLibrary.is_gameplay_tag_valid(tag):
        raise RuntimeError("Gameplay Tag nicht gefunden: " + name)
    return tag


_index = {}


def find_asset(name, cls):
    """Sucht ein Asset dieses Namens unter /Game/MilSim/Data (generisch oder real)."""
    key = cls.static_class().get_name()
    if key not in _index:
        reg = unreal.AssetRegistryHelpers.get_asset_registry()
        path = cls.static_class().get_path_name()
        package, cname = path.split(".")
        found = {}
        for d in reg.get_assets_by_class(unreal.TopLevelAssetPath(package, cname)):
            found[str(d.asset_name)] = str(d.package_name)
        _index[key] = found
    package = _index[key].get(name)
    return eal.load_asset(package) if package else None


def remember(asset, cls):
    key = cls.static_class().get_name()
    _index.setdefault(key, {})[asset.get_name()] = asset.get_path_name().split(".")[0]


def get_or_create(folder, name, cls):
    path = "{}/{}".format(folder, name)
    if eal.does_asset_exist(path):
        return eal.load_asset(path), False
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", cls)
    return asset_tools.create_asset(name, folder, cls, factory), True


def num(row, key):
    value = (row.get(key) or "").strip()
    return float(value) if value else None


def text(row, key):
    value = (row.get(key) or "").strip()
    return value or None


def color(hex_value):
    h = hex_value.lstrip("#")
    r, g, b = (int(h[i:i + 2], 16) / 255.0 for i in (0, 2, 4))
    # sRGB -> linear wie FLinearColor::FromSRGBColor (Naeherung Gamma 2,2 genuegt fuer Fraktionsfarben)
    return unreal.LinearColor(r ** 2.2, g ** 2.2, b ** 2.2, 1.0)


class Row:
    """Sammelt fuer den Bericht, was gesetzt wurde."""

    def __init__(self, kind, row):
        self.kind = kind
        self.row = row
        self.set = []
        self.warn = []
        self.values = {}

    def put(self, label, value):
        self.set.append((label, value))


def apply_identity(asset, row, info):
    ident = unreal.MilRealIdentity()
    ident.set_editor_property("nation", make_tag(row["nation"]))
    ident.set_editor_property("designation", unreal.Text(row["designation"]))
    ident.set_editor_property("service_year", int(row["year"]))
    ident.set_editor_property("template", row["type"])
    ident.set_editor_property("source_note", "{} | {}".format(row["source"], row["note"]).strip(" |"))
    asset.set_editor_property("real", ident)


def kinetic_damage(row, info, template_damage):
    damage = num(row, "damage")
    if damage is not None:
        info.put("Schaden (direkt)", damage)
        return damage
    grams, velocity, caliber = num(row, "projectile_g"), num(row, "muzzle_velocity_mps"), num(row, "caliber_mm")
    if grams is None or velocity is None:
        return None
    if caliber is not None and caliber > lib.kinetic_damage_max_caliber_mm():
        info.warn.append("Kaliber {} mm ueber {} mm: Energieformel gilt nicht, Schaden bitte direkt angeben - geerbt"
                         .format(caliber, lib.kinetic_damage_max_caliber_mm()))
        return None
    damage = lib.kinetic_damage(grams, velocity)
    info.put("Schaden aus Muendungsenergie ({} g, {} m/s)".format(grams, velocity), round(damage, 1))
    if template_damage > 0 and not 0.5 <= damage / template_damage <= 2.0:
        info.warn.append("Schaden {:.1f} weicht stark von der Vorlage ({:.1f}) ab".format(damage, template_damage))
    return damage


# ------------------------------------------------------------------ Gattungen

def apply_nation(asset, row, info):
    asset.set_editor_property("nation", make_tag(row["nation"]))
    asset.set_editor_property("display_name", unreal.Text(row["designation"]))
    asset.set_editor_property("service_year", int(row["year"]))
    asset.set_editor_property("source_note", "{} | {}".format(row["source"], row["note"]).strip(" |"))
    for key, prop in (("short_code", "short_code"), ("language", "language")):
        if text(row, key):
            asset.set_editor_property(prop, text(row, key))
            info.put(key, text(row, key))
    for key, prop in (("color_primary", "primary_color"), ("color_secondary", "secondary_color")):
        if text(row, key):
            asset.set_editor_property(prop, color(text(row, key)))
            info.put(key, text(row, key))
    if text(row, "camo_colors"):
        camo = unreal.MilCamouflage()
        colors = [color(c.strip()) for c in text(row, "camo_colors").split(";") if c.strip()]
        camo.set_editor_property("colors", colors)
        if text(row, "camo_pattern"):
            path = "/Game/MilSim/Art/Camo/T_Camo_" + text(row, "camo_pattern")
            pattern = eal.load_asset(path) if eal.does_asset_exist(path) else None
            if pattern is None:
                info.warn.append("Tarnmuster fehlt ({}; create_models_content.py gelaufen?) - einfarbig".format(path))
            else:
                camo.set_editor_property("pattern", pattern)
        if num(row, "camo_scale_cm") is not None:
            camo.set_editor_property("scale", num(row, "camo_scale_cm"))
        asset.set_editor_property("camouflage", camo)
        info.put("Anstrich", "{} in {} Farben, Kachel {} cm".format(text(row, "camo_pattern") or "einfarbig", len(colors),
                                                                    text(row, "camo_scale_cm") or "400"))


def apply_ammo(asset, row, info):
    asset.set_editor_property("display_name", unreal.Text(row["designation"]))
    damage = kinetic_damage(row, info, asset.get_editor_property("damage"))
    if damage is not None:
        asset.set_editor_property("damage", damage)
    if num(row, "penetration_mm_rha") is not None:
        asset.set_editor_property("penetration", num(row, "penetration_mm_rha"))
        info.put("Durchschlag mm RHA", num(row, "penetration_mm_rha"))
    if num(row, "splash_radius_m") is not None:
        asset.set_editor_property("splash_radius", lib.cm_from_meters(num(row, "splash_radius_m")))
        info.put("Splitterradius cm", lib.cm_from_meters(num(row, "splash_radius_m")))
    info.values["Schaden"] = round(asset.get_editor_property("damage"), 1)
    info.values["Durchschlag"] = round(asset.get_editor_property("penetration"), 1)


def apply_weapon(asset, row, info):
    asset.set_editor_property("display_name", unreal.Text(row["designation"]))
    stats = asset.get_editor_property("stats")
    damage = kinetic_damage(row, info, stats.get_editor_property("damage"))
    if damage is not None:
        stats.set_editor_property("damage", damage)
    simple = (("penetration_mm_rha", "penetration", 1.0, "Durchschlag mm RHA"),
              ("rate_per_min", "rounds_per_minute", 1.0, "Schuss/min"),
              ("reload_s", "reload_seconds", 1.0, "Nachladen s"))
    for key, prop, factor, label in simple:
        if num(row, key) is not None:
            stats.set_editor_property(prop, num(row, key) * factor)
            info.put(label, num(row, key) * factor)
    if num(row, "magazine") is not None:
        stats.set_editor_property("magazine_capacity", int(num(row, "magazine")))
        info.put("Magazin", int(num(row, "magazine")))
    if num(row, "muzzle_velocity_mps") is not None:
        stats.set_editor_property("muzzle_velocity", lib.cm_from_meters(num(row, "muzzle_velocity_mps")))
        info.put("Muendungsgeschwindigkeit cm/s", lib.cm_from_meters(num(row, "muzzle_velocity_mps")))
    for key, prop, label in (("effective_range_m", "effective_range", "Einsatzschussweite cm"),
                             ("max_range_m", "max_range", "Hoechstschussweite cm")):
        if num(row, key) is not None:
            stats.set_editor_property(prop, lib.cm_from_meters(num(row, key)))
            info.put(label, lib.cm_from_meters(num(row, key)))
    # NV-M1: Fluggeschwindigkeit gelenkter Flugkoerper (Flugabwehr)
    if num(row, "guided_speed_mps") is not None:
        stats.set_editor_property("guided_speed", lib.cm_from_meters(num(row, "guided_speed_mps")))
        info.put("Fluggeschwindigkeit cm/s", lib.cm_from_meters(num(row, "guided_speed_mps")))
    asset.set_editor_property("stats", stats)
    info.values["Kampfwert Schuetze"] = round(lib.weapon_combat_value(asset), 2)


def apply_vehicle(asset, row, info, kind):
    asset.set_editor_property("display_name", unreal.Text(row["designation"]))
    move = asset.get_editor_property("movement")
    template_max = move.get_editor_property("max_speed")
    template_cruise = move.get_editor_property("cruise_speed")

    mass = num(row, "mass_t")
    if mass is not None:
        asset.set_editor_property("weight_tons", mass)
        info.put("Gewicht t", mass)
    power = num(row, "power_hp")
    if power is not None and mass:
        tracked = move.get_editor_property("tracked")
        accel = lib.acceleration_from_power_to_weight(power / mass, tracked)
        move.set_editor_property("acceleration", accel)
        info.put("Beschleunigung aus {:.1f} PS/t ({})".format(power / mass, "Kette" if tracked else "Rad"), round(accel, 1))

    speed = None
    if num(row, "speed_road_kmh") is not None:
        speed = lib.speed_from_kmh(num(row, "speed_road_kmh"))
    elif num(row, "speed_max_kmh") is not None:
        speed = lib.speed_from_kmh(num(row, "speed_max_kmh"))
    elif num(row, "speed_kn") is not None:
        speed = lib.speed_from_kmh(num(row, "speed_kn") * 1.852)
    if speed is not None:
        move.set_editor_property("max_speed", speed)
        cruise = lib.cruise_speed(speed, template_max, template_cruise)
        move.set_editor_property("cruise_speed", cruise)
        info.put("Hoechstgeschwindigkeit cm/s", round(speed, 1))
        info.put("Marschgeschwindigkeit cm/s (Verhaeltnis der Vorlage)", round(cruise, 1))
        if template_max > 0 and not 0.5 <= speed / template_max <= 2.0:
            info.warn.append("Hoechstgeschwindigkeit {:.0f} cm/s weicht stark von der Vorlage ({:.0f}) ab"
                             .format(speed, template_max))
    if num(row, "gradient_pct") is not None:
        slope = lib.slope_degrees_from_gradient(num(row, "gradient_pct"))
        move.set_editor_property("max_slope_degrees", slope)
        info.put("Hangneigung Grad", round(slope, 1))
    asset.set_editor_property("movement", move)

    if num(row, "speed_terrain_kmh") is not None and num(row, "speed_road_kmh"):
        factor = lib.terrain_speed_factor(num(row, "speed_road_kmh"), num(row, "speed_terrain_kmh"))
        surfaces = list(asset.get_editor_property("surfaces"))
        hit = False
        for s in surfaces:
            if str(unreal.GameplayTagLibrary.get_tag_name(s.get_editor_property("surface"))) == "MilSim.Surface.Terrain":
                s.set_editor_property("speed_factor", factor)
                hit = True
        if hit:
            asset.set_editor_property("surfaces", surfaces)
            info.put("Gelaendefaktor", round(factor, 3))
        else:
            info.warn.append("Vorlage hat keinen Gelaendeeintrag - Gelaendegeschwindigkeit ohne Wirkung")

    fuel = asset.get_editor_property("fuel")
    tank = num(row, "fuel_l")
    if tank is not None:
        fuel.set_editor_property("capacity", tank)
        info.put("Tank l", tank)
    if num(row, "range_km") is not None:
        per_km = lib.fuel_per_km(fuel.get_editor_property("capacity"), num(row, "range_km"))
        fuel.set_editor_property("consumption_per_km", per_km)
        info.put("Verbrauch l/km", round(per_km, 3))
    asset.set_editor_property("fuel", fuel)

    armor = asset.get_editor_property("armor")
    armor_set = False
    for side in ("front", "side", "rear", "top"):
        value = num(row, "armor_{}_mm_rha".format(side))
        if value is not None:
            armor.set_editor_property(side, value)
            info.put("Panzerung {} mm RHA".format(side), value)
            armor_set = True
    if armor_set:
        asset.set_editor_property("armor", armor)

    if num(row, "sight_range_m") is not None:
        perception = asset.get_editor_property("perception")
        perception.set_editor_property("sight_range", lib.cm_from_meters(num(row, "sight_range_m")))
        asset.set_editor_property("perception", perception)
        info.put("Sichtweite cm", lib.cm_from_meters(num(row, "sight_range_m")))

    # AU-M3: Waermebild und Sensorhoehe (Kopf des Mastes ueber Grund; Masthoehe = Rest ueber dem Fahrzeug)
    if text(row, "thermal"):
        thermal = text(row, "thermal").strip().lower() in ("1", "ja", "yes", "true")
        asset.set_editor_property("thermal_sight", thermal)
        info.put("Waermebild", "ja" if thermal else "nein")
    # Kapitel NA (Rest): Generation des Waermebilds (1..3, leer = 2) und Mehrspektral-Tarnnetz - PLATZHALTER
    if num(row, "thermal_generation") is not None:
        perception = asset.get_editor_property("perception")
        perception.set_editor_property("thermal_generation", int(max(1, min(3, num(row, "thermal_generation")))))
        asset.set_editor_property("perception", perception)
        info.put("Waermebild-Generation", int(num(row, "thermal_generation")))
    if text(row, "multispectral_camo"):
        multi = text(row, "multispectral_camo").strip().lower() in ("1", "ja", "yes", "true")
        asset.set_editor_property("multispectral_camo", multi)
        info.put("Mehrspektral-Netz", "ja" if multi else "nein")

    # Kapitel NV: eigene Reichweite des Luftraumradars (Fruehwarn- und Feuerleitradar der Flugabwehr); leer = Projektwert
    if num(row, "radar_range_m") is not None:
        asset.set_editor_property("sensor_range_override", lib.cm_from_meters(num(row, "radar_range_m")))
        info.put("Radarreichweite cm", lib.cm_from_meters(num(row, "radar_range_m")))

    dims = asset.get_editor_property("dimensions")
    dims_set = False
    for key, axis in (("length_m", "x"), ("width_m", "y"), ("height_m", "z")):
        if num(row, key) is not None:
            setattr(dims, axis, lib.cm_from_meters(num(row, key)))
            dims_set = True
    if dims_set:
        asset.set_editor_property("dimensions", dims)
        info.put("Abmessungen cm", "{:.0f} x {:.0f} x {:.0f}".format(dims.x, dims.y, dims.z))
    if num(row, "sensor_height_m") is not None:
        mast = max(0.0, lib.cm_from_meters(num(row, "sensor_height_m")) - asset.get_editor_property("dimensions").z)
        asset.set_editor_property("mast_height", mast)
        info.put("Masthoehe ueber dem Fahrzeug cm", round(mast))

    if num(row, "crew_complement") is not None:
        ship = asset.get_editor_property("ship")
        ship.set_editor_property("crew_complement", int(num(row, "crew_complement")))
        asset.set_editor_property("ship", ship)
        info.put("Besatzung", int(num(row, "crew_complement")))
    # ND-M6: Tiefgang - bestimmt, wo ein Schiff fahren und beim Aufstellen liegen kann
    if num(row, "draft_m") is not None:
        movement = asset.get_editor_property("movement")
        movement.set_editor_property("draft_cm", lib.cm_from_meters(num(row, "draft_m")))
        asset.set_editor_property("movement", movement)
        info.put("Tiefgang cm", lib.cm_from_meters(num(row, "draft_m")))

    if text(row, "main_weapon"):
        weapon = find_asset(text(row, "main_weapon"), unreal.MilWeaponDefinition)
        stations = list(asset.get_editor_property("weapon_stations"))
        if weapon is None:
            info.warn.append("Hauptwaffe {} nicht gefunden - geerbt".format(text(row, "main_weapon")))
        elif not stations:
            info.warn.append("Vorlage hat keine Waffenstation - Hauptwaffe ohne Wirkung")
        else:
            stations[0].set_editor_property("weapon", weapon)
            asset.set_editor_property("weapon_stations", stations)
            info.put("Hauptwaffe", weapon.get_name())

    if text(row, "main_ammo"):
        stations = list(asset.get_editor_property("weapon_stations"))
        loads = []
        for part in text(row, "main_ammo").split(";"):
            name, _, rounds = part.strip().partition(":")
            ammo = find_asset(name.strip(), unreal.MilAmmoDefinition)
            if ammo is None or not rounds.strip().isdigit():
                info.warn.append("Munition {} nicht gefunden oder ohne Anzahl - Beladung geerbt".format(part))
                loads = None
                break
            load = unreal.MilAmmoLoad()
            load.set_editor_property("ammo", ammo)
            load.set_editor_property("rounds", int(rounds))
            loads.append(load)
        if loads and stations:
            stations[0].set_editor_property("ammo", loads)
            asset.set_editor_property("weapon_stations", stations)
            info.put("Munition Hauptwaffe", text(row, "main_ammo"))
        elif loads is not None and not stations:
            info.warn.append("Vorlage hat keine Waffenstation - Munition ohne Wirkung")

    info.values["Kampfwert"] = round(lib.vehicle_combat_value(asset), 2)


def apply_soldier(asset, row, info):
    asset.set_editor_property("display_name", unreal.Text(row["designation"]))
    for key, prop, label in (("primary_weapon", "primary_weapon", "Hauptwaffe"),
                             ("secondary_weapon", "secondary_weapon", "Zweitwaffe")):
        if text(row, key):
            weapon = find_asset(text(row, key), unreal.MilWeaponDefinition)
            if weapon is None:
                info.warn.append("{} {} nicht gefunden - geerbt".format(label, text(row, key)))
            else:
                asset.set_editor_property(prop, weapon)
                info.put(label, weapon.get_name())
    if num(row, "magazines") is not None:
        asset.set_editor_property("magazine_count", int(num(row, "magazines")))
        info.put("Magazine", int(num(row, "magazines")))
    if num(row, "grenades") is not None:
        asset.set_editor_property("grenade_count", int(num(row, "grenades")))
        info.put("Handgranaten", int(num(row, "grenades")))
    # Ausruestungssatz (E-M5): Schutzklassen im Massstab des Durchschlags (Gewehr 5) und Gewicht
    stats = asset.get_editor_property("stats")
    protection = stats.get_editor_property("protection")
    protection_set = False
    for key, prop, label in (("helmet_class", "helmet", "Helm (Schutzklasse)"), ("vest_class", "vest", "Weste (Schutzklasse)"),
                             ("protection_weight_kg", "weight_kg", "Schutzausruestung kg")):
        if num(row, key) is not None:
            protection.set_editor_property(prop, num(row, key))
            info.put(label, num(row, key))
            protection_set = True
    if protection_set:
        stats.set_editor_property("protection", protection)
        asset.set_editor_property("stats", stats)
    # Kapitel AU: Ausbildungsstufen 0..4 (Handwerk, Koerper); leer = von der Typvorlage geerbt
    for key, prop, label in (("craft_training", "start_craft_level", "Handwerk"), ("physical_training", "start_physical_level", "Koerper")):
        if num(row, key) is not None:
            asset.set_editor_property(prop, int(max(0, min(4, num(row, key)))))
            info.put(label, int(num(row, key)))
    # NA-M1: Nachtsichtgeraet (none / intensifier / thermal); leer = von der Typvorlage geerbt
    if text(row, "night_device"):
        devices = {"none": unreal.MilNightDevice.NONE, "intensifier": unreal.MilNightDevice.INTENSIFIER,
                   "thermal": unreal.MilNightDevice.THERMAL}
        device = devices.get(text(row, "night_device").strip().lower())
        if device is None:
            info.warn.append("night_device {} unbekannt - geerbt".format(text(row, "night_device")))
        else:
            stats = asset.get_editor_property("stats")
            perception = stats.get_editor_property("perception")
            perception.set_editor_property("night_device", device)
            stats.set_editor_property("perception", perception)
            asset.set_editor_property("stats", stats)
    info.put("Nachtsicht", asset.get_editor_property("stats").get_editor_property("perception").get_editor_property("night_device").name)
    weapon = asset.get_editor_property("primary_weapon")
    info.values["Kampfwert Hauptwaffe"] = round(lib.weapon_combat_value(weapon), 2) if weapon else 0.0


def apply_org(asset, row, info):
    asset.set_editor_property("display_name", unreal.Text(row["designation"]))
    if text(row, "short_name"):
        asset.set_editor_property("short_name", text(row, "short_name"))
    # Im Kraeftekatalog nur bei Spalte catalog = 1; die Liste der realen Eintraege fuellt update_catalog (E-M6)
    asset.set_editor_property("catalog", (text(row, "catalog") or "0") == "1")
    if text(row, "branch"):
        branch = unreal.GameplayTag()
        branch.import_text('(TagName="{}")'.format(text(row, "branch")))
        asset.set_editor_property("branch", branch)
        info.values["Gattung"] = text(row, "branch")
    mapping = {}
    for part in (text(row, "replace") or "").split(";"):
        old, _, new = part.strip().partition("=")
        if old.strip() and new.strip():
            mapping[old.strip()] = new.strip()
    used = set()

    def swap(slots, prop, cls):
        changed = False
        for slot in slots:
            current = slot.get_editor_property(prop)
            name = current.get_name() if current else None
            if name in mapping:
                target = find_asset(mapping[name], cls)
                if target is None:
                    info.warn.append("Ersatz {} nicht gefunden - {} bleibt".format(mapping[name], name))
                    continue
                slot.set_editor_property(prop, target)
                used.add(name)
                changed = True
        return changed

    for list_prop, prop, cls in (("units", "unit", unreal.MilUnitDefinition),
                                 ("vehicles", "vehicle", unreal.MilVehicleDefinition),
                                 ("children", "template", unreal.MilOrgTemplate)):
        slots = list(asset.get_editor_property(list_prop))
        if swap(slots, prop, cls):
            asset.set_editor_property(list_prop, slots)
    for old in sorted(mapping):
        if old in used:
            info.put("ersetzt", "{} -> {}".format(old, mapping[old]))
        else:
            info.warn.append("{} kommt in der Vorlage nicht vor - Ersatz ohne Wirkung".format(old))
    # ND-M2: Staatsersatz auf allen Ebenen (Soldaten, Fahrzeuge, allgemeine Untergliederungen)
    code = row["id"].split("_")[2] if row["id"].count("_") >= 3 else "X"
    apply_nation_defaults(asset, row["nation"], code, info, 0, row["year"])
    # Uebrig gebliebene generische Fahrzeuge melden (eine Nation soll nur eigene Modelle fahren)
    for slot in asset.get_editor_property("vehicles"):
        v = slot.get_editor_property("vehicle")
        if v and not unreal.GameplayTagLibrary.is_gameplay_tag_valid(v.get_editor_property("real").get_editor_property("nation")):
            info.warn.append("generisches Fahrzeug {} bleibt in der Gliederung".format(v.get_name()))


# ------------------------------------------------------------------ Ersetzung durch alle Ebenen (ND-M2)

# Staat -> {allgemeines Asset: nationales Asset} aus Data/Real/nation_replace.csv. Gilt in jeder Gliederung des Staates
# fuer alle Ebenen: eigene Plaetze nach der ausdruecklichen Ersetzung (replace geht vor), allgemeine Untergliederungen
# bekommen eine automatische nationale Kopie (Real/Organizations/Auto, nicht im Katalog).
NATION_DEFAULTS = {}
AUTO_ORGS = {}


def load_nation_defaults(problems):
    path = os.path.join(DATA_DIR, "nation_replace.csv")
    if not os.path.exists(path):
        return
    with open(path, encoding="utf-8-sig", newline="") as f:
        for line, row in enumerate(csv.DictReader(f), start=2):
            row = {k.strip(): (v or "").strip() for k, v in row.items() if k}
            if row.get("nation", "").startswith("#"):
                continue
            if not row.get("nation") or not row.get("generic") or not row.get("national"):
                problems.append("nation_replace.csv Zeile {}: nation, generic, national noetig".format(line))
                continue
            NATION_DEFAULTS.setdefault(row["nation"], {})[row["generic"]] = row["national"]


def is_real(asset):
    return unreal.GameplayTagLibrary.is_gameplay_tag_valid(asset.get_editor_property("real").get_editor_property("nation"))


def apply_nation_defaults(asset, nation, code, info, depth=0, year=2022):
    mapping = NATION_DEFAULTS.get(nation, {})
    if not mapping:
        return
    for list_prop, prop, cls in (("units", "unit", unreal.MilUnitDefinition),
                                 ("vehicles", "vehicle", unreal.MilVehicleDefinition)):
        slots = list(asset.get_editor_property(list_prop))
        changed = False
        for slot in slots:
            current = slot.get_editor_property(prop)
            if current and not is_real(current) and current.get_name() in mapping:
                target = find_asset(mapping[current.get_name()], cls)
                if target is None:
                    info.warn.append("Staatsersatz {} nicht gefunden".format(mapping[current.get_name()]))
                    continue
                slot.set_editor_property(prop, target)
                changed = True
        if changed:
            asset.set_editor_property(list_prop, slots)
    if depth > 8:
        return
    children = list(asset.get_editor_property("children"))
    changed = False
    for child in children:
        template = child.get_editor_property("template")
        if template is None or is_real(template):
            continue
        auto = auto_org(template, nation, code, info, depth + 1, year)
        if auto is not None:
            child.set_editor_property("template", auto)
            changed = True
    if changed:
        asset.set_editor_property("children", children)


def auto_org(template, nation, code, info, depth, year=2022):
    key = (nation, template.get_name())
    if key in AUTO_ORGS:
        return AUTO_ORGS[key]
    name = "DA_Org_{}_A_{}".format(code, template.get_name()[len("DA_Org_"):])
    asset, created = get_or_create(REAL_ROOT + "/Organizations/Auto", name, unreal.MilOrgTemplate)
    if not lib.copy_from_template(asset, template):
        info.warn.append("automatische Kopie {} fehlgeschlagen".format(name))
        return None
    ident = unreal.MilRealIdentity()
    ident.set_editor_property("nation", make_tag(nation))
    ident.set_editor_property("designation", template.get_editor_property("display_name"))
    ident.set_editor_property("template", template.get_name())
    ident.set_editor_property("service_year", int(year))
    ident.set_editor_property("source_note", "automatische nationale Kopie (Ersetzung durch alle Ebenen, ND-M2); Gliederung allgemein, ungeprueft")
    asset.set_editor_property("real", ident)
    asset.set_editor_property("catalog", False)
    AUTO_ORGS[key] = asset
    apply_nation_defaults(asset, nation, code, info, depth, year)
    if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
        info.warn.append("{}: Speichern fehlgeschlagen".format(name))
    remember(asset, unreal.MilOrgTemplate)
    return asset


# ------------------------------------------------------------------ Ablauf

no_effect = {}


def import_kind(kind, results, problems):
    path = os.path.join(DATA_DIR, kind + ".csv")
    if not os.path.exists(path):
        problems.append("{}.csv fehlt".format(kind))
        return
    with open(path, encoding="utf-8-sig", newline="") as f:
        reader = csv.DictReader(f)
        header = [h.strip() for h in (reader.fieldnames or [])]
        missing = [c for c in REQUIRED if c not in header]
        if missing:
            problems.append("{}.csv: Pflichtspalten fehlen: {}".format(kind, ", ".join(missing)))
            return
        unknown = [c for c in header if c not in REQUIRED and c not in COLUMNS[kind]]
        if unknown:
            problems.append("{}.csv: unbekannte Spalten (ohne Wirkung): {}".format(kind, ", ".join(unknown)))
        cls = CLASS[kind]
        seen = set()
        for line, row in enumerate(reader, start=2):
            row = {k.strip(): (v or "").strip() for k, v in row.items() if k}
            info = Row(kind, row)
            name = row.get("id", "")
            empty = [c for c in REQUIRED if not row.get(c) and not (kind == "nations" and c == "type")]
            if empty:
                problems.append("{}.csv Zeile {}: Pflichtwerte leer: {}".format(kind, line, ", ".join(empty)))
                continue
            key = (row["nation"], row["designation"], row["year"])
            if name in seen or key in seen:
                problems.append("{}.csv Zeile {}: doppelt ({} / {})".format(kind, line, name, key))
                continue
            seen.add(name)
            seen.add(key)
            template = None
            if kind != "nations":
                template = find_asset(row["type"], cls)
                if template is None:
                    problems.append("{}.csv Zeile {}: Typvorlage {} nicht gefunden".format(kind, line, row["type"]))
                    continue
                if unreal.GameplayTagLibrary.is_gameplay_tag_valid(template.get_editor_property("real").get_editor_property("nation")):
                    problems.append("{}.csv Zeile {}: Vorlage {} ist selbst ein reales Modell".format(kind, line, row["type"]))
                    continue
            asset, created = get_or_create(REAL_ROOT + "/" + FOLDER[kind], name, cls)
            if template is not None:
                if not lib.copy_from_template(asset, template):
                    problems.append("{}: Erben von {} fehlgeschlagen".format(name, row["type"]))
                    continue
                apply_identity(asset, row, info)
            for col in NO_EFFECT_YET:
                if text(row, col) and col in COLUMNS[kind]:
                    no_effect[col] = no_effect.get(col, 0) + 1
            if kind == "nations":
                apply_nation(asset, row, info)
            elif kind == "ammo":
                apply_ammo(asset, row, info)
            elif kind == "weapons":
                apply_weapon(asset, row, info)
            elif kind in ("vehicles", "aircraft", "ships"):
                apply_vehicle(asset, row, info, kind)
                if template is not None:
                    info.values["Kampfwert Vorlage"] = round(lib.vehicle_combat_value(template), 2)
            elif kind == "soldiers":
                apply_soldier(asset, row, info)
            elif kind == "organizations":
                apply_org(asset, row, info)
            if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
                problems.append("{}: Speichern fehlgeschlagen".format(name))
                continue
            remember(asset, cls)
            info.created = created
            results.append(info)
            log("{} {}".format("Erzeugt" if created else "Aktualisiert", name))


def compare_values(results, problems):
    """Kampfwertvergleich je Vorlage (CONCEPT_CONTENT §4.4): reale Modelle desselben Typs gegeneinander."""
    groups = {}
    for r in results:
        if r.kind in ("vehicles", "aircraft", "ships") and "Kampfwert" in r.values:
            groups.setdefault(r.row["type"], []).append(r)
    lines = []
    if not groups:
        return lines
    lines += ["## Kampfwertvergleich je Vorlage", "",
              "Kampfwert: staerkste Waffenstation (Schaden x Schuss/min, Reichweite, Durchschlag - gedeckelt) und mittlere "
              "Panzerung. Indirektes Feuer zaehlt nicht (Haubitzen gleichen deshalb ihrer Vorlage).", "", "| Vorlage | Kampfwert Vorlage | Modell | Nation | Kampfwert |",
              "|---|---|---|---|---|"]
    for template in sorted(groups):
        rows = sorted(groups[template], key=lambda r: -r.values["Kampfwert"])
        for r in rows:
            lines.append("| `{}` | {} | {} | {} | {} |".format(template, r.values.get("Kampfwert Vorlage", ""),
                                                           r.row["designation"], r.row["nation"].split(".")[-1],
                                                           r.values["Kampfwert"]))
        values = [r.values["Kampfwert"] for r in rows]
        if len(values) > 1 and min(values) > 0 and max(values) / min(values) > 3.0:
            problems.append("Kampfwerte unter `{}` liegen mehr als Faktor 3 auseinander".format(template))
    lines.append("")
    return lines


def update_catalog(results, problems):
    """Reale Gliederungen mit catalog = 1 in die eigene Liste des Kraeftekatalogs (RealEntries); die generischen
    Eintraege (Entries) bleibt Sache von create_organizations_content.py. Jeder Lauf schreibt die Liste neu."""
    catalog = eal.load_asset(DATA_ROOT + "/DA_ForceCatalog")
    if catalog is None:
        problems.append("DA_ForceCatalog fehlt - reale Gliederungen nicht im Katalog")
        return
    entries = []
    for r in results:
        if r.kind == "organizations" and (text(r.row, "catalog") or "0") == "1":
            entries.append(find_asset(r.row["id"], unreal.MilOrgTemplate))
    entries = sorted([e for e in entries if e], key=lambda e: e.get_name())
    catalog.set_editor_property("real_entries", entries)
    if not eal.save_loaded_asset(catalog, only_if_is_dirty=False):
        problems.append("DA_ForceCatalog: Speichern fehlgeschlagen")


def write_report(results, problems):
    comparison = compare_values(results, problems)
    os.makedirs(REPORT_DIR, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    path = os.path.join(REPORT_DIR, "RealData_{}.md".format(stamp))
    out = ["# Pruefbericht Realdaten {}".format(stamp), "",
           "Werte sind Spielwerte aus offenen Angaben. Alles, was eine Zeile nicht nennt, ist von der Typvorlage geerbt.", ""]
    out.append("## Probleme")
    out.extend(["- " + p for p in problems] or ["- keine"])
    out.append("")
    out.extend(comparison)
    for kind in ORDER:
        rows = [r for r in results if r.kind == kind]
        if not rows:
            continue
        out.append("## {}".format(FOLDER[kind]))
        for r in rows:
            row = r.row
            head = "### {} - {} ({}, {})".format(row["id"], row["designation"], row["nation"].split(".")[-1], row["year"])
            out.append(head)
            if row.get("type"):
                out.append("- Vorlage: `{}` - alles Uebrige geerbt".format(row["type"]))
            out.append("- Herkunft: {}".format(row["source"]))
            if row.get("note"):
                out.append("- Bemerkung: {}".format(row["note"]))
            for label, value in r.set:
                out.append("- gesetzt: {} = {}".format(label, value))
            for label, value in r.values.items():
                out.append("- {}: {}".format(label, value))
            for w in r.warn:
                out.append("- **auffaellig:** {}".format(w))
            out.append("")
    with open(path, "w", encoding="utf-8") as f:
        f.write("\n".join(out) + "\n")
    return path


def main():
    results, problems = [], []
    load_nation_defaults(problems)
    for kind in ORDER:
        import_kind(kind, results, problems)
    update_catalog(results, problems)
    for col in sorted(no_effect):
        problems.append("Spalte `{}` in {} Zeilen gefuehrt, noch ohne Wirkung: {}".format(col, no_effect[col], NO_EFFECT_YET[col]))
    path = write_report(results, problems)
    log("{} Zeilen eingefuehrt, {} Probleme; Bericht: {}".format(len(results), len(problems), path))


main()
