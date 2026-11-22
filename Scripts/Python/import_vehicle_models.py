"""Kapitel FM, FM-2: Fahrzeugmodelle erzeugen bzw. einlesen und pruefen (idempotent).

Je Zeile in Data/Art/Vehicles/models.csv:
  - Liegt ein Handmodell unter Data/Art/Vehicles/Source/<id>.fbx (z. B. aus Blender), wird es eingelesen
    (klassischer FBX-Importer, Sockets aus Knoten "SOCKET_<Name>", Nanite an) nach /Game/MilSim/Art/Vehicles/Models.
    Dazu (FM-3): Detailkarte <id>_Detail.png (UV 1; R = Verdeckung, G = Kanten) und eine Instanz MI_<kurz> von
    M_MilVehicle mit UseDetailMap = 1; Werkstoffplatz "Lack" -> Instanz, "Glas" -> M_MilOptic.
    Erzeugt z. B. von Scripts/Blender/build_boxer.py.
  - Sonst entsteht der Grundkoerper (Weg C) aus Massen und Definition nach /Game/MilSim/Art/Vehicles/Base.
  - Danach die Einlese-Pruefung (UMilModelEditorLibrary / MilSim::ModelCheck): Masse, Ursprung, Sockets je Definition
    (Stationen und Sitze, Reihenfolge), Texeldichte, Nanite, Rueckfallmodell, Werkstoffplaetze, Lizenz.
Rundlauf: Der Grundkoerper des Pilotfahrzeugs wird als FBX ausgegeben und wieder eingelesen - das prueft den Weg, den
spaeter jedes Handmodell nimmt (Einheiten, Achsen, Sockets).
Bericht: Saved/Reports/ModelCheck_<Zeit>.md

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/import_vehicle_models.py" -unattended -nopause -nosplash
"""

import csv
import datetime
import os

import unreal

PROJECT = "D:/MilSimClaude"
MODELS_CSV = PROJECT + "/Data/Art/Vehicles/models.csv"
SOURCE_DIR = PROJECT + "/Data/Art/Vehicles/Source"
CREDITS = PROJECT + "/Content/MilSim/Credits/CREDITS.md"
BASE_PATH = "/Game/MilSim/Art/Vehicles/Base"
MODEL_PATH = "/Game/MilSim/Art/Vehicles/Models"
# Rundlauf mit einem Fahrzeug mit langem Rohr: vorn und hinten sind verschieden, eine vertauschte Achse faellt auf
ROUNDTRIP_ID = "DA_Vehicle_DEU_Leopard2A7"
ROUNDTRIP_DIR = PROJECT + "/Saved/ModelRoundtrip"
MATERIAL = "/Game/MilSim/Materials/M_MilVehicle"
OPTIC = "/Game/MilSim/Materials/M_MilOptic"
mel = unreal.MaterialEditingLibrary

eal = unreal.EditorAssetLibrary
lib = unreal.MilModelEditorLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

LAYOUT = {"tracked": unreal.MilBaseBodyLayout.TRACKED, "wheeled": unreal.MilBaseBodyLayout.WHEELED,
          "heli": unreal.MilBaseBodyLayout.HELI,
          # Schiffe pruefen wie Bodenfahrzeuge (Ursprung am Kiel), Flugzeuge wie Hubschrauber (ohne Turm-Socket)
          "ship": unreal.MilBaseBodyLayout.WHEELED, "plane": unreal.MilBaseBodyLayout.HELI}
TURRET = {"none": unreal.MilTurretKind.NONE, "station": unreal.MilTurretKind.STATION,
          "small": unreal.MilTurretKind.SMALL, "large": unreal.MilTurretKind.LARGE}


def log(msg):
    unreal.log("[MilSim Modelle] " + msg)


def find_definition(name):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    path = unreal.MilVehicleDefinition.static_class().get_path_name()
    package, cname = path.split(".")
    for d in reg.get_assets_by_class(unreal.TopLevelAssetPath(package, cname)):
        if str(d.asset_name) == name:
            return eal.load_asset(str(d.package_name))
    return None


def short(model_id):
    return model_id.replace("DA_Vehicle_", "")


def make_spec(row, definition):
    spec = unreal.MilBaseBodySpec()
    spec.set_editor_property("id", row["id"])
    spec.set_editor_property("layout", LAYOUT[row["layout"]])
    spec.set_editor_property("length", float(row["length_m"]) * 100.0)
    spec.set_editor_property("width", float(row["width_m"]) * 100.0)
    spec.set_editor_property("height", float(row["height_m"]) * 100.0)
    spec.set_editor_property("axles", int(row["axles"] or 0))
    spec.set_editor_property("road_wheels", int(row["road_wheels"] or 0))
    spec.set_editor_property("gun_length", float(row["gun_length_m"] or 0) * 100.0)
    spec.set_editor_property("gun_caliber_mm", float(row["gun_caliber_mm"] or 0))
    spec.set_editor_property("turret", TURRET[row["turret"]])
    spec.set_editor_property("stations", len(definition.get_editor_property("weapon_stations")))
    spec.set_editor_property("seats", len(definition.get_editor_property("seats")))
    return spec


def up_to_date(filename, dest_path, dest_name):
    """Spieltest 2026-11-16: Asset ist neuer als die Quelldatei -> nicht neu einlesen. Ein erneutes Einlesen machte die
    abgeleiteten Daten (Nanite, Texturen) ungueltig, und der Editor baute beim naechsten Gefecht jedes Modell neu
    (2-3 s je Modell, ueber eine Minute beim Uebergang ins Gefecht)."""
    asset_file = "{}/Content{}/{}.uasset".format(PROJECT, dest_path[len("/Game"):], dest_name)
    return os.path.exists(asset_file) and os.path.getmtime(asset_file) >= os.path.getmtime(filename)         and eal.does_asset_exist("{}/{}".format(dest_path, dest_name))


# Neu eingelesene Assets dieses Laufs (ND-M6): nur deren Modelle bekommen Werkstoffe neu und werden gespeichert.
# Vorher speicherte jeder Lauf alle Modelle und Instanzen neu - ueber 280 geaenderte Dateien ohne neuen Inhalt.
REIMPORTED = set()


def import_fbx(filename, dest_path, dest_name):
    if up_to_date(filename, dest_path, dest_name):
        return eal.load_asset("{}/{}".format(dest_path, dest_name))
    log("neu eingelesen: {}".format(dest_name))
    REIMPORTED.add(dest_name)
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("build_nanite", True)
    data.set_editor_property("auto_generate_collision", False)
    # Normalen aus der Datei (gewichtete Normalen aus Blender); UV 1 traegt die Detailkarte und darf nicht von
    # einer erzeugten Lichtkarten-Abwicklung ueberschrieben werden
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", dest_path)
    task.set_editor_property("destination_name", dest_name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    # Klassischer Importer: der Interchange-Weg stuerzt ohne Oberflaeche ab (siehe create_models_content.py)
    task.set_editor_property("factory", unreal.FbxFactory())
    tools.import_asset_tasks([task])
    return eal.load_asset("{}/{}".format(dest_path, dest_name))


def export_fbx(mesh, filename):
    os.makedirs(os.path.dirname(filename), exist_ok=True)
    task = unreal.AssetExportTask()
    task.set_editor_property("object", mesh)
    task.set_editor_property("filename", filename)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_identical", True)
    task.set_editor_property("prompt", False)
    task.set_editor_property("exporter", unreal.StaticMeshExporterFBX())
    return unreal.Exporter.run_asset_export_task(task)


def import_detail_map(model_id):
    """Gebackene Detailkarte einfuehren (linear, Maske, nicht kachelnd); None, wenn keine vorliegt."""
    filename = "{}/{}_Detail.png".format(SOURCE_DIR, model_id)
    if not os.path.exists(filename):
        return None
    if up_to_date(filename, MODEL_PATH, "T_{}_Detail".format(short(model_id))):
        return eal.load_asset("{}/T_{}_Detail".format(MODEL_PATH, short(model_id)))
    REIMPORTED.add("T_{}_Detail".format(short(model_id)))
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", MODEL_PATH)
    task.set_editor_property("destination_name", "T_{}_Detail".format(short(model_id)))
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("factory", unreal.TextureFactory())
    tools.import_asset_tasks([task])
    tex = eal.load_asset("{}/T_{}_Detail".format(MODEL_PATH, short(model_id)))
    if tex is None:
        return None
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    eal.save_loaded_asset(tex, only_if_is_dirty=False)
    return tex


def assign_model_materials(meshes, model_id, parent):
    """Instanz MI_<kurz> mit Detailkarte fuer alle Teile eines Modells (Wanne und Stationen teilen sich die Karte);
    Werkstoffplaetze nach Namen: Lack -> Instanz, Glas -> Optik."""
    name = "MI_" + short(model_id)
    full = "{}/{}".format(MODEL_PATH, name)
    # Vorhandene Instanz weiterverwenden: Loeschen scheitert, solange Modelle auf sie verweisen - dann schlug auch das
    # Neuanlegen fehl und der Lackplatz blieb leer (gefunden 2026-11-12)
    mi = eal.load_asset(full) if eal.does_asset_exist(full) else None
    if mi is None:
        mi = tools.create_asset(name, MODEL_PATH, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    if mi is None:
        raise RuntimeError("Materialinstanz nicht angelegt: " + full)
    mel.set_material_instance_parent(mi, parent)
    detail = import_detail_map(model_id)
    if detail:
        mel.set_material_instance_texture_parameter_value(mi, "DetailMap", detail)
        mel.set_material_instance_scalar_parameter_value(mi, "UseDetailMap", 1.0)
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi, only_if_is_dirty=False)
    optic = eal.load_asset(OPTIC)
    names = []
    for mesh in meshes:
        slots = mesh.get_editor_property("static_materials")
        for i, slot in enumerate(slots):
            slot_name = str(slot.get_editor_property("material_slot_name"))
            names.append(slot_name)
            mesh.set_material(i, optic if (optic and slot_name.lower().startswith("glas")) else mi)
        eal.save_loaded_asset(mesh, only_if_is_dirty=False)
    return "{} Teile, Werkstoffplaetze {} - Detailkarte {}".format(len(meshes), ", ".join(names), "ja" if detail else "nein")


def import_stations(model_id, count):
    """Stationsteile <id>_Station<i>.fbx (Ursprung im Drehpunkt); Luecken bleiben None."""
    stations = []
    for i in range(count):
        fbx = "{}/{}_Station{}.fbx".format(SOURCE_DIR, model_id, i)
        stations.append(import_fbx(fbx, MODEL_PATH, "SM_{}_Station{}".format(short(model_id), i)) if os.path.exists(fbx) else None)
    return stations


def import_elevations(model_id, count):
    """Hoehenrichtteile <id>_Elevation<i>.fbx (Rohr mit Blende, Ursprung im Schildzapfen); Luecken bleiben None."""
    parts = []
    for i in range(count):
        fbx = "{}/{}_Elevation{}.fbx".format(SOURCE_DIR, model_id, i)
        parts.append(import_fbx(fbx, MODEL_PATH, "SM_{}_Elevation{}".format(short(model_id), i)) if os.path.exists(fbx) else None)
    return parts


def turret_socket(i):
    return "Turret" if i == 0 else "Turret_{}".format(i)


def merge_stations(measure, stations, licensed, elevations=()):
    """Vermessung der Wanne um die Stationen ergaenzen: Grenzen und Sockets, versetzt um den Drehpunkt-Socket.
    So prueft die Einlese-Pruefung das ganze Fahrzeug, obwohl es in Teilen vorliegt."""
    sockets = list(measure.get_editor_property("sockets"))
    pivots = {str(sk.get_editor_property("name")): sk.get_editor_property("location") for sk in sockets}
    bmin, bmax = measure.get_editor_property("bounds_min"), measure.get_editor_property("bounds_max")
    tris = measure.get_editor_property("triangles")
    fallback = measure.get_editor_property("fallback_triangles")
    missing = []
    for i, station in enumerate(stations):
        if station is None:
            continue
        pivot = pivots.get(turret_socket(i))
        if pivot is None:
            missing.append(turret_socket(i))
            continue
        m = lib.inspect_static_mesh(station, licensed)
        # Hoehenrichtteil: Grenzen und Sockets (Muzzle_<i>) versetzt um Drehpunkt + Schildzapfen
        elev = elevations[i] if i < len(elevations) else None
        if elev is not None:
            trunnion = None
            for sk in m.get_editor_property("sockets"):
                if str(sk.get_editor_property("name")) == "Elevation_{}".format(i):
                    trunnion = sk.get_editor_property("location") + pivot
            if trunnion is None:
                missing.append("Elevation_{}".format(i))
            else:
                e = lib.inspect_static_mesh(elev, licensed)
                emin = e.get_editor_property("bounds_min") + trunnion
                emax = e.get_editor_property("bounds_max") + trunnion
                bmin = unreal.Vector(min(bmin.x, emin.x), min(bmin.y, emin.y), min(bmin.z, emin.z))
                bmax = unreal.Vector(max(bmax.x, emax.x), max(bmax.y, emax.y), max(bmax.z, emax.z))
                for sk in e.get_editor_property("sockets"):
                    moved = unreal.MilModelSocket()
                    moved.set_editor_property("name", sk.get_editor_property("name"))
                    moved.set_editor_property("location", sk.get_editor_property("location") + trunnion)
                    sockets.append(moved)
                tris += e.get_editor_property("triangles")
                fallback += e.get_editor_property("fallback_triangles")
        smin = m.get_editor_property("bounds_min") + pivot
        smax = m.get_editor_property("bounds_max") + pivot
        bmin = unreal.Vector(min(bmin.x, smin.x), min(bmin.y, smin.y), min(bmin.z, smin.z))
        bmax = unreal.Vector(max(bmax.x, smax.x), max(bmax.y, smax.y), max(bmax.z, smax.z))
        for sk in m.get_editor_property("sockets"):
            moved = unreal.MilModelSocket()
            moved.set_editor_property("name", sk.get_editor_property("name"))
            moved.set_editor_property("location", sk.get_editor_property("location") + pivot)
            sockets.append(moved)
        tris += m.get_editor_property("triangles")
        fallback += m.get_editor_property("fallback_triangles")
    measure.set_editor_property("bounds_min", bmin)
    measure.set_editor_property("bounds_max", bmax)
    measure.set_editor_property("sockets", sockets)
    measure.set_editor_property("triangles", tris)
    measure.set_editor_property("fallback_triangles", fallback)
    return measure, missing


CATALOG = "/Game/MilSim/Art/Vehicles/DA_VehicleModels"


def write_catalog(entries):
    """Modellkatalog (UMilVehicleModelCatalog) neu fuellen: Definition -> Wanne und Stationen."""
    catalog = eal.load_asset(CATALOG) if eal.does_asset_exist(CATALOG) else None
    if catalog is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.MilVehicleModelCatalog)
        catalog = tools.create_asset("DA_VehicleModels", CATALOG.rsplit("/", 1)[0], unreal.MilVehicleModelCatalog, factory)
    models = {}
    for model_id, hull, stations, rotor, row, elevations in entries:
        entry = unreal.MilVehicleModel()
        # Tiefgang und eigener Anstrich (Schiffe, Flugzeuge) aus models.csv
        if row.get("z_offset_m"):
            entry.set_editor_property("z_offset", float(row["z_offset_m"]) * 100.0)
        if row.get("paint"):
            r, g, b = (float(v) for v in row["paint"].split(";"))
            entry.set_editor_property("paint_color", unreal.LinearColor(r, g, b, 1.0))
        entry.set_editor_property("hull", hull)
        entry.set_editor_property("stations", [st for st in stations])
        entry.set_editor_property("elevations", [e for e in elevations])
        if rotor:
            entry.set_editor_property("rotor", rotor)
        models[model_id] = entry
    catalog.set_editor_property("models", models)
    eal.save_loaded_asset(catalog, only_if_is_dirty=False)
    log("Modellkatalog: {} Modelle".format(len(models)))


def registered(path_text):
    try:
        with open(CREDITS, encoding="utf-8") as f:
            return path_text in f.read()
    except OSError:
        return False


def measure_text(measure):
    size = measure.get_editor_property("bounds_max") - measure.get_editor_property("bounds_min")
    return "{:.0f} x {:.0f} x {:.0f}".format(size.x, size.y, size.z)


STUDIO_MAP = "/Game/MilSim/Maps/L_FM_Studio"


def model_asset(model_id):
    """Handmodell, wenn vorhanden, sonst Grundkoerper."""
    for path in ("{}/SM_{}".format(MODEL_PATH, short(model_id)), "{}/SM_Base_{}".format(BASE_PATH, short(model_id))):
        if eal.does_asset_exist(path):
            return eal.load_asset(path)
    return None


def update_studio():
    """Zweite Reihe im Fotostudio: dieselben Fahrzeuge wie die erste Reihe, als Modell."""
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not eal.does_asset_exist(STUDIO_MAP) or not les.load_level(STUDIO_MAP):
        log("Fotostudio nicht gefunden - zweite Reihe nicht gesetzt (create_models_content.py zuerst)")
        return
    for actor in eas.get_all_level_actors():
        if isinstance(actor, unreal.MilStudioActor):
            models = []
            for vehicle in actor.get_editor_property("vehicles"):
                # weicher Verweis: je nach Python-Abbildung Objekt oder Pfad
                name = vehicle.get_name() if hasattr(vehicle, "get_name") else str(vehicle).rsplit(".", 1)[-1].strip("'\"")
                mesh = model_asset(name)
                if mesh:
                    models.append(mesh)
            if [m.get_path_name() for m in actor.get_editor_property("models")] == [m.get_path_name() for m in models]:
                log("Fotostudio: zweite Reihe unveraendert ({} Modelle)".format(len(models)))
                return
            actor.set_editor_property("models", models)
            les.save_current_level()
            log("Fotostudio: {} Modelle in der zweiten Reihe".format(len(models)))
            return


def main():
    material = eal.load_asset(MATERIAL)
    rows = list(csv.DictReader(open(MODELS_CSV, encoding="utf-8")))
    lines = []
    problems = []
    passed = 0
    roundtrip = None
    catalog_entries = []
    for row in rows:
        definition = find_definition(row["id"])
        if definition is None:
            problems.append("{}: Definition nicht gefunden".format(row["id"]))
            continue
        spec = make_spec(row, definition)
        fbx = "{}/{}.fbx".format(SOURCE_DIR, row["id"])
        if os.path.exists(fbx):
            origin = "Handmodell (FBX)"
            mesh = import_fbx(fbx, MODEL_PATH, "SM_" + short(row["id"]))
            licensed = registered("Data/Art/Vehicles/Source/{}.fbx".format(row["id"]))
            stations = import_stations(row["id"], spec.stations) if mesh is not None else []
            elevations = import_elevations(row["id"], spec.stations) if mesh is not None else []
            rotor_fbx = "{}/{}_Rotor.fbx".format(SOURCE_DIR, row["id"])
            rotor = import_fbx(rotor_fbx, MODEL_PATH, "SM_{}_Rotor".format(short(row["id"])))                 if mesh is not None and os.path.exists(rotor_fbx) else None
            if mesh is not None:
                parts = [mesh] + [st for st in stations if st is not None] + [e for e in elevations if e is not None] + ([rotor] if rotor else [])
                detail = "{}/{}_Detail.png".format(SOURCE_DIR, row["id"])
                fresh = any(p.get_name() in REIMPORTED for p in parts)                     or not eal.does_asset_exist("{}/MI_{}".format(MODEL_PATH, short(row["id"])))                     or (os.path.exists(detail) and not up_to_date(detail, MODEL_PATH, "T_{}_Detail".format(short(row["id"]))))
                if fresh:
                    problems.append("{} (Hinweis): {}".format(row["id"], assign_model_materials(parts, row["id"], material)))
                catalog_entries.append((row["id"], mesh, stations, rotor, row, elevations))
        else:
            origin = "Grundkoerper"
            stations = []
            elevations = []
            mesh = lib.build_base_body_asset(spec, "{}/SM_Base_{}".format(BASE_PATH, short(row["id"])), material)
            licensed = True  # eigene Erzeugung aus Skript und Massen
        if mesh is None:
            problems.append("{}: kein Mesh".format(row["id"]))
            continue
        measure = lib.inspect_static_mesh(mesh, licensed)
        if origin.startswith("Handmodell") and any(st is not None for st in stations):
            measure, missing = merge_stations(measure, stations, licensed, elevations)
            for name in missing:
                problems.append("{}: Drehpunkt-Socket {} fehlt in der Wanne".format(row["id"], name))
        result = lib.check_model(measure, spec)
        ok = lib.passed(result)
        passed += 1 if ok else 0
        sim = definition.get_editor_property("dimensions")
        lines.append("| {} | {} | {:.0f} x {:.0f} x {:.0f} | {} | {:.0f} x {:.0f} x {:.0f} | {} | {} | {:.0f} | {} | {} |".format(
            row["id"], origin, spec.length, spec.width, spec.height, measure_text(measure), sim.x, sim.y, sim.z,
            len(measure.get_editor_property("sockets")), "{} ({})".format(measure.get_editor_property("triangles"), measure.get_editor_property("fallback_triangles")),
            measure.get_editor_property("texel_density"), "an" if measure.get_editor_property("nanite") else "aus",
            "bestanden" if ok else "**Fehler**"))
        for e in result.get_editor_property("errors"):
            problems.append("{}: {}".format(row["id"], e))
        for w in result.get_editor_property("warnings"):
            problems.append("{} (Hinweis): {}".format(row["id"], w))
        if row["id"] == ROUNDTRIP_ID and origin == "Grundkoerper":
            roundtrip = (row, spec, mesh)

    # Rundlauf FBX: ausgeben, wieder einlesen, erneut pruefen
    rt_lines = []
    if roundtrip:
        row, spec, mesh = roundtrip
        filename = "{}/{}.fbx".format(ROUNDTRIP_DIR, row["id"])
        if export_fbx(mesh, filename):
            back = import_fbx(filename, MODEL_PATH, "SM_Roundtrip_" + short(row["id"]))
            if back is None:
                rt_lines.append("- Rundlauf: Einlesen fehlgeschlagen")
            else:
                m2 = lib.inspect_static_mesh(back, True)
                r2 = lib.check_model(m2, spec)
                before = lib.inspect_static_mesh(mesh, True)
                # Der FBX-Exporter von Unreal schreibt keine Sockets (der Importer liest sie aus Knoten "SOCKET_<Name>",
                # wie Blender sie ausgibt) - fehlende Sockets sind hier kein Fehler des Einlesewegs
                errors = [e for e in r2.get_editor_property("errors") if not e.startswith("Socket fehlt")]
                missing = len(r2.get_editor_property("errors")) - len(errors)
                bmin, bmax = m2.get_editor_property("bounds_min"), m2.get_editor_property("bounds_max")
                omin, omax = before.get_editor_property("bounds_min"), before.get_editor_property("bounds_max")
                same = all(abs(a - b) < 1.0 for a, b in ((bmin.x, omin.x), (bmax.x, omax.x), (bmin.y, omin.y),
                                                          (bmax.y, omax.y), (bmin.z, omin.z), (bmax.z, omax.z)))
                if not same:
                    errors.append("Grenzen nach dem Rundlauf verschoben: x {:.0f}..{:.0f} statt {:.0f}..{:.0f}".format(
                        bmin.x, bmax.x, omin.x, omax.x))
                rt_lines.append("- Rundlauf {}: Grenzen x {:.0f}..{:.0f}, y {:.0f}..{:.0f}, z {:.0f}..{:.0f} ({}), Texeldichte {:.0f}, "
                                "Nanite {} - Masse, Ursprung, Achsen: {}".format(
                                    row["id"], bmin.x, bmax.x, bmin.y, bmax.y, bmin.z, bmax.z,
                                    "unveraendert" if same else "VERAENDERT", m2.get_editor_property("texel_density"),
                                    "an" if m2.get_editor_property("nanite") else "aus",
                                    "bestanden" if not errors else "**Fehler**"))
                rt_lines.append("  - Sockets: {} von {} (der Unreal-Exporter schreibt keine; Blender-Knoten SOCKET_<Name> liest der Importer)".format(
                    len(m2.get_editor_property("sockets")), len(before.get_editor_property("sockets"))) if missing else
                                "  - Sockets: alle {} erhalten".format(len(m2.get_editor_property("sockets"))))
                for e in errors:
                    rt_lines.append("  - Fehler: {}".format(e))
                for w in r2.get_editor_property("warnings"):
                    rt_lines.append("  - Hinweis: {}".format(w))
                # Das Rundlauf-Asset ist nur ein Pruefling
                eal.delete_asset("{}/SM_Roundtrip_{}".format(MODEL_PATH, short(row["id"])))
        else:
            rt_lines.append("- Rundlauf: Ausgabe als FBX fehlgeschlagen")

    write_catalog(catalog_entries)
    update_studio()
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    report = ["# Fahrzeugmodelle (FM-2) {}".format(stamp), "",
              "{} von {} Modellen bestanden. Masse in cm (L x B x H; Laenge ohne Rohr bzw. Rotor). Simulation = "
              "`Dimensions` der Definition (Trefferflaechen) - nur zum Vergleich, die Pruefung nutzt models.csv.".format(passed, len(rows)), "",
              "| Fahrzeug | Herkunft | Soll | Ist (mit Rohr) | Simulation | Sockets | Dreiecke (Rueckfall) | Texel px/m | Nanite | Ergebnis |",
              "|---|---|---|---|---|---|---|---|---|---|"] + lines + ["", "## Rundlauf FBX (Weg der Handmodelle)", ""] + (rt_lines or ["- entfaellt: alle Modelle kommen aus Blender; Einheiten, Achsen und Sockets des Einlesewegs prueft jedes Modell oben"]) + \
             ["", "## Fehler und Hinweise", ""] + (["- " + p for p in problems] or ["- keine"])
    out = "{}/Saved/Reports/ModelCheck_{}.md".format(PROJECT, stamp)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        f.write("\n".join(report) + "\n")
    log("{} von {} bestanden, Bericht: {}".format(passed, len(rows), out))


main()
