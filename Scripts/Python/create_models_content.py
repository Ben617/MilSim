"""Kapitel FM (fotorealistische Modelle): Inhalte fuer FM-0 und FM-1 (idempotent).

FM-1:
- Tarnmuster T_Camo_Flecken/Dreifarb/Digital aus Data/Art/Camo (erzeugt von Scripts/generate_camo.py) nach
  /Game/MilSim/Art/Camo, als lineare Masken.
- M_MilVehicle: Vorlagenmaterial der Fahrzeuge (Anstrich, Kantenabrieb, Schmutz, Brand, Naesse aus MPC_MilScene).
  Die Anstriche je Nation setzt danach import_real_data.py (Spalten camo_* in Data/Real/nations.csv).
  FM-3: echte Modelle bringen eine gebackene Detailkarte (UV 1; R = Verdeckung, G = Kanten) mit - Parameter
  DetailMap und UseDetailMap; die Instanz je Modell legt import_vehicle_models.py an. Ohne Karte (Platzhalter)
  gilt der neutrale T_Detail_Neutral und der Abrieb aus der Lage im Grundkoerper.
- M_MilOptic: Glas und Optiken (Werkstoffplatz 1 der Modelle).

FM-0:
- MPC_MilScene: Werte fuer alle Werkstoffe (Naesse, Nacht), gefuellt von UMilSceneLookSubsystem.
- M_StudioGround: matter Boden des Fotostudios (trockene Wiese, Albedo ca. 0,12). PLATZHALTER ohne Textur.
- L_FM_Studio: Abnahmekarte mit Boden, Startposition und AMilStudioActor (Fahrzeugreihe, Graukarte, Blicke,
  Lichtlagen). Licht, Himmel und Dunst stellt das Szenenbild selbst auf.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_models_content.py" -unattended -nopause -nosplash
"""

import os
import struct
import zlib

import unreal

MATERIALS = "/Game/MilSim/Materials"
STUDIO_MAP = "/Game/MilSim/Maps/L_FM_Studio"
# Gross genug, dass aus 300 m Kamerahoehe kein Rand zu sehen ist (der Dunst verdeckt den Horizont)
GROUND_SIZE_M = 30000.0
STUDIO_VEHICLES = [
    "/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_DEU_Boxer",
    "/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_DEU_Leopard2A7",
    "/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_USA_M1A2SEPv3",
    "/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_RUS_T72B3M",
    "/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_RUS_BMP3",
    "/Game/MilSim/Data/Real/Vehicles/DA_Vehicle_USA_M1126",
]
# Werte der Sammlung: Name -> Vorgabe
SCENE_SCALARS = [("Wetness", 0.0), ("Night", 0.0)]

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim] " + msg)


def connect(node, output, prop, label):
    if not mel.connect_material_property(node, output, prop):
        raise RuntimeError("Verbindung fehlgeschlagen: " + label)


def ensure_scene_collection():
    path = MATERIALS + "/MPC_MilScene"
    collection = eal.load_asset(path) if eal.does_asset_exist(path) else None
    if collection is None:
        collection = tools.create_asset("MPC_MilScene", MATERIALS, unreal.MaterialParameterCollection,
                                        unreal.MaterialParameterCollectionFactoryNew())
        if collection is None:
            raise RuntimeError("MPC_MilScene konnte nicht angelegt werden")
    existing = {str(p.get_editor_property("parameter_name")): p for p in collection.get_editor_property("scalar_parameters")}
    params = list(collection.get_editor_property("scalar_parameters"))
    added = 0
    for name, default in SCENE_SCALARS:
        if name in existing:
            continue
        p = unreal.CollectionScalarParameter()
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", default)
        params.append(p)
        added += 1
    if added:
        collection.set_editor_property("scalar_parameters", params)
    if not eal.save_loaded_asset(collection, only_if_is_dirty=False):
        raise RuntimeError("MPC_MilScene konnte nicht gespeichert werden")
    log("MPC_MilScene: {} Werte ({} neu)".format(len(params), added))


def ensure_ground_material():
    name = "M_StudioGround"
    full = MATERIALS + "/" + name
    if eal.does_asset_exist(full):
        eal.delete_asset(full)
    material = tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    color = mel.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -400, 0)
    # Trockene Wiese aus der Hoehe: Albedo ca. 0,12, leicht gelbgruen (linear)
    color.set_editor_property("constant", unreal.LinearColor(0.11, 0.115, 0.06, 1.0))
    rough = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 200)
    rough.set_editor_property("r", 0.95)
    spec = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -400, 300)
    spec.set_editor_property("r", 0.3)
    connect(color, "", unreal.MaterialProperty.MP_BASE_COLOR, "Boden Grundfarbe")
    connect(rough, "", unreal.MaterialProperty.MP_ROUGHNESS, "Boden Rauheit")
    connect(spec, "", unreal.MaterialProperty.MP_SPECULAR, "Boden Glanz")
    mel.recompile_material(material)
    if not eal.save_loaded_asset(material, only_if_is_dirty=False):
        raise RuntimeError(name + " konnte nicht gespeichert werden")
    log("Bodenmaterial angelegt: " + full)
    return material


def create_studio_map(ground_material):
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if eal.does_asset_exist(STUDIO_MAP):
        eal.delete_asset(STUDIO_MAP)
    if not les.new_level(STUDIO_MAP):
        raise RuntimeError("Studio-Karte konnte nicht angelegt werden")

    floor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0, 0, 0))
    floor.set_actor_label("Ground")
    floor.static_mesh_component.set_static_mesh(eal.load_asset("/Engine/BasicShapes/Plane"))
    floor.static_mesh_component.set_material(0, ground_material)
    floor.set_actor_scale3d(unreal.Vector(GROUND_SIZE_M, GROUND_SIZE_M, 1.0))

    start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-6000, 0, 200))
    start.set_actor_label("PlayerStart")

    studio = eas.spawn_actor_from_class(unreal.MilStudioActor, unreal.Vector(0, 0, 0))
    studio.set_actor_label("Studio")
    vehicles = []
    for path in STUDIO_VEHICLES:
        asset = eal.load_asset(path)
        if asset is None:
            raise RuntimeError("Fahrzeug fehlt (import_real_data.py gelaufen?): " + path)
        vehicles.append(asset)
    studio.set_editor_property("vehicles", vehicles)

    if not les.save_current_level():
        raise RuntimeError("Studio-Karte konnte nicht gespeichert werden")
    log("Studio-Karte angelegt: {} mit {} Fahrzeugen".format(STUDIO_MAP, len(vehicles)))


# ------------------------------------------------------------------ FM-1: Werkstoffsystem

CAMO_SOURCE = "D:/MilSimClaude/Data/Art/Camo"
CAMO_DEST = "/Game/MilSim/Art/Camo"
CAMO_PATTERNS = ["Flecken", "Dreifarb", "Digital"]

# Ein HLSL-Knoten rechnet Anstrich, Abrieb, Schmutz, Brand und Naesse; Ausgabe: RGB = Grundfarbe, A = Rauheit.
# Lage am Fahrzeug: Weltposition minus Actor-Ursprung, gedreht in die Achsen des Teils (so bleibt das Muster beim
# Fahren am Fahrzeug und dreht mit dem Turm). Muster dreiseitig projiziert, Kachel = CamoScale cm.
VEHICLE_HLSL = r"""
float3 ax = normalize(AX); float3 ay = normalize(AY); float3 az = normalize(AZ);
float3 p = float3(dot(Offset, ax), dot(Offset, ay), dot(Offset, az));
float3 n = float3(dot(N, ax), dot(N, ay), dot(N, az));
float3 w = pow(abs(n), 4.0); w /= max(w.x + w.y + w.z, 1e-4);
float s = 1.0 / max(CamoScale, 1.0);
float4 m = Texture2DSample(Tex, TexSampler, p.yz * s) * w.x
         + Texture2DSample(Tex, TexSampler, p.xz * s) * w.y
         + Texture2DSample(Tex, TexSampler, p.xy * s) * w.z;
float3 camo = C0.rgb;
camo = lerp(camo, C1.rgb, m.r);
camo = lerp(camo, C2.rgb, m.g);
camo = lerp(camo, C3.rgb, m.b);
float3 col = lerp(Base.rgb, camo, saturate(CamoAmount));
float grain = m.a - 0.5;
// Kantenabrieb. Platzhalter: aus der Lage im 100-cm-Grundkoerper. Echte Modelle (UseDetail = 1): gebackene
// Kantenkarte (G), nur an offenen Kanten (gut belichtet, R hoch), vom Rauschen aufgebrochen
float useD = saturate(UseDetail);
float3 e = saturate((abs(LP) - 43.0) / 7.0);
float edgeBox = saturate(e.x * e.y + e.y * e.z + e.x * e.z + grain * 0.6);
float edgeMap = saturate((Detail.g - 0.25 + grain * 0.5) * 2.5) * saturate((Detail.r - 0.55) * 3.0);
float edge = lerp(edgeBox, edgeMap, useD) * Wear;
float cavity = 1.0 - lerp(1.0, Detail.r, useD);
col = lerp(col, float3(0.20, 0.19, 0.17), edge);
// Staub und Schlamm: von unten nach oben, Dirt schiebt die Grenze hoch; Staub auch auf waagerechten Flaechen
float h = saturate(p.z / max(Height, 1.0));
float mud = saturate((Dirt * 1.1 - h + grain * 0.25) * 5.0) * saturate(Dirt * 4.0);
float dust = saturate(n.z) * Dirt * 0.45 + cavity * Dirt * 0.8;
float dirtMask = saturate(max(mud, dust));
col = lerp(col, DirtColor.rgb, dirtMask);
// Brand: Russ, verbrannter Lack mit wenig Rest
float burnt = saturate(Burn * (0.85 + grain * 0.4));
col = lerp(col, float3(0.022, 0.02, 0.018), burnt);
float rough = lerp(0.55, 0.9, dirtMask);
rough = lerp(rough, 0.4, edge);
rough = lerp(rough, 0.95, burnt);
// Naesse: dunkler (Schlamm staerker) und glaenzender
float wet = saturate(Wet) * (1.0 - burnt * 0.5);
col *= lerp(1.0, lerp(0.72, 0.5, dirtMask), wet);
rough = lerp(rough, 0.18, wet * 0.85);
return float4(col, rough);
"""


def import_camo_textures():
    tasks = []
    for name in CAMO_PATTERNS:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", "{}/T_Camo_{}.png".format(CAMO_SOURCE, name))
        task.set_editor_property("destination_path", CAMO_DEST)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        # Klassischer Importer: der Interchange-Weg greift im unbeaufsichtigten Lauf auf den Inhaltsbrowser zu und
        # stuerzt ohne Oberflaeche ab (Assertion CurrentApplication.IsValid)
        task.set_editor_property("factory", unreal.TextureFactory())
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    textures = {}
    for name in CAMO_PATTERNS:
        path = "{}/T_Camo_{}".format(CAMO_DEST, name)
        tex = eal.load_asset(path)
        if tex is None:
            raise RuntimeError("Tarnmuster nicht eingefuehrt: " + path)
        # Masken: linear (kein sRGB), Kompression fuer Masken; Kachelung in beide Richtungen
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
        tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
        if not eal.save_loaded_asset(tex, only_if_is_dirty=False):
            raise RuntimeError("Tarnmuster nicht gespeichert: " + path)
        textures[name] = tex
    log("Tarnmuster eingefuehrt: " + ", ".join(CAMO_PATTERNS))
    return textures


def ensure_vehicle_material(textures, neutral):
    name = "M_MilVehicle"
    full = MATERIALS + "/" + name
    if eal.does_asset_exist(full):
        eal.delete_asset(full)
    m = tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    if m is None:
        raise RuntimeError(name + " konnte nicht angelegt werden")

    def node(cls, x, y, **props):
        e = mel.create_material_expression(m, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def vparam(pname, color, x, y):
        return node(unreal.MaterialExpressionVectorParameter, x, y, parameter_name=pname, default_value=color)

    def sparam(pname, value, x, y):
        return node(unreal.MaterialExpressionScalarParameter, x, y, parameter_name=pname, default_value=value)

    def link(src, dst, pin, out=""):
        if not mel.connect_material_expressions(src, out, dst, pin):
            raise RuntimeError("Verbindung fehlgeschlagen: {} -> {}".format(src.get_name(), pin))

    custom = node(unreal.MaterialExpressionCustom, 0, 0, code=VEHICLE_HLSL,
                  output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4, description="MilVehicleLook")
    pins = ["Offset", "AX", "AY", "AZ", "N", "LP", "Tex", "CamoScale", "C0", "C1", "C2", "C3", "Base", "CamoAmount",
            "Wear", "Dirt", "DirtColor", "Height", "Burn", "Wet", "Detail", "UseDetail"]
    inputs = []
    for pin in pins:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", pin)
        inputs.append(ci)
    custom.set_editor_property("inputs", inputs)

    # Lage relativ zum Actor
    world = node(unreal.MaterialExpressionWorldPosition, -1400, -400)
    actor = node(unreal.MaterialExpressionActorPositionWS, -1400, -300)
    offset = node(unreal.MaterialExpressionSubtract, -1200, -350)
    link(world, offset, "A")
    link(actor, offset, "B")
    link(offset, custom, "Offset")
    # Achsen des Teils in der Welt
    for i, (pin, vec) in enumerate((("AX", (1, 0, 0)), ("AY", (0, 1, 0)), ("AZ", (0, 0, 1)))):
        const = node(unreal.MaterialExpressionConstant3Vector, -1400, -200 + i * 90,
                     constant=unreal.LinearColor(vec[0], vec[1], vec[2], 0))
        tr = node(unreal.MaterialExpressionTransform, -1200, -200 + i * 90,
                  transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
        link(const, tr, "")
        link(tr, custom, pin)
    link(node(unreal.MaterialExpressionVertexNormalWS, -1200, 80), custom, "N")
    link(node(unreal.MaterialExpressionLocalPosition, -1200, 160), custom, "LP")
    tex = node(unreal.MaterialExpressionTextureObjectParameter, -1200, 240, parameter_name="CamoPattern",
               texture=textures["Flecken"], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(tex, custom, "Tex")
    link(sparam("CamoScale", 400.0, -900, 300), custom, "CamoScale")
    olive = unreal.LinearColor(0.055, 0.065, 0.04, 1)
    for i in range(4):
        link(vparam("CamoColor{}".format(i), olive, -900, 380 + i * 90), custom, "C{}".format(i))
    link(vparam("Color", olive, -900, 760), custom, "Base")
    link(sparam("CamoAmount", 0.0, -900, 850), custom, "CamoAmount")
    link(sparam("EdgeWear", 0.35, -900, 920), custom, "Wear")
    link(sparam("Dirt", 0.2, -900, 990), custom, "Dirt")
    link(vparam("DirtColor", unreal.LinearColor(0.12, 0.095, 0.065, 1), -900, 1060), custom, "DirtColor")
    link(sparam("VehicleHeight", 250.0, -900, 1150), custom, "Height")
    link(sparam("Burn", 0.0, -900, 1220), custom, "Burn")
    collection = eal.load_asset(MATERIALS + "/MPC_MilScene")
    wet = node(unreal.MaterialExpressionCollectionParameter, -900, 1290, collection=collection, parameter_name="Wetness")
    link(wet, custom, "Wet")
    # FM-3: Detailkarte auf UV 1 (Platzhalter ohne Karte: neutral, UseDetailMap = 0)
    uv1 = node(unreal.MaterialExpressionTextureCoordinate, -1200, 1380, coordinate_index=1)
    detail = node(unreal.MaterialExpressionTextureSampleParameter2D, -900, 1380, parameter_name="DetailMap",
                  texture=neutral, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(uv1, detail, "UVs")
    link(detail, custom, "Detail", "RGBA")
    use_detail = sparam("UseDetailMap", 0.0, -900, 1560)
    link(use_detail, custom, "UseDetail")
    # Verdeckung auch an den Werkstoff (wirkt auf das indirekte Licht)
    ao = node(unreal.MaterialExpressionLinearInterpolate, 300, 200, const_a=1.0)
    link(detail, ao, "B", "R")
    link(use_detail, ao, "Alpha")
    connect(ao, "", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, "Fahrzeug Verdeckung")

    rgb = node(unreal.MaterialExpressionComponentMask, 300, -60, r=True, g=True, b=True, a=False)
    alpha = node(unreal.MaterialExpressionComponentMask, 300, 60, r=False, g=False, b=False, a=True)
    link(custom, rgb, "")
    link(custom, alpha, "")
    connect(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR, "Fahrzeug Grundfarbe")
    connect(alpha, "", unreal.MaterialProperty.MP_ROUGHNESS, "Fahrzeug Rauheit")
    # Instanzen (Platzhalterkoerper) muessen das Material benutzen duerfen
    m.set_editor_property("used_with_instanced_static_meshes", True)
    mel.recompile_material(m)
    if not eal.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError(name + " konnte nicht gespeichert werden")
    reloaded = eal.load_asset(full)
    if mel.get_material_property_input_node(reloaded, unreal.MaterialProperty.MP_BASE_COLOR) is None:
        raise RuntimeError("M_MilVehicle: Grundfarbe nach dem Speichern nicht verbunden")
    log("Fahrzeugmaterial angelegt: {} ({} Eingaenge)".format(full, len(pins)))


NEUTRAL_PNG = "D:/MilSimClaude/Data/Art/Vehicles/T_Detail_Neutral.png"
VEHICLE_ART = "/Game/MilSim/Art/Vehicles"


def write_png(path, width, height, rgb):
    raw = b"".join(b"\x00" + bytes(rgb) * width for _ in range(height))

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def import_mask_texture(filename, dest_path, address=unreal.TextureAddress.TA_CLAMP):
    """Masken-Textur einfuehren (linear, TC_MASKS); klassischer Importer wie bei den Tarnmustern."""
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", dest_path)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("factory", unreal.TextureFactory())
    tools.import_asset_tasks([task])
    path = "{}/{}".format(dest_path, os.path.splitext(os.path.basename(filename))[0])
    tex = eal.load_asset(path)
    if tex is None:
        raise RuntimeError("Textur nicht eingefuehrt: " + path)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property("address_x", address)
    tex.set_editor_property("address_y", address)
    if not eal.save_loaded_asset(tex, only_if_is_dirty=False):
        raise RuntimeError("Textur nicht gespeichert: " + path)
    return tex


def import_neutral_detail():
    """Neutrale Detailkarte: keine Verdeckung (R = 1), keine Kante (G = 0)."""
    write_png(NEUTRAL_PNG, 4, 4, (255, 0, 0))
    tex = import_mask_texture(NEUTRAL_PNG, VEHICLE_ART)
    log("Neutrale Detailkarte: " + tex.get_path_name())
    return tex


def ensure_optic_material():
    """Glas und Optiken: fast schwarz, glatt (Werkstoffplatz 1 der Modelle). PLATZHALTER ohne Beschichtungsfarbe."""
    name = "M_MilOptic"
    full = MATERIALS + "/" + name
    if eal.does_asset_exist(full):
        eal.delete_asset(full)
    m = tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())
    color = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0)
    color.set_editor_property("constant", unreal.LinearColor(0.008, 0.01, 0.012, 1.0))
    rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200)
    rough.set_editor_property("r", 0.06)
    connect(color, "", unreal.MaterialProperty.MP_BASE_COLOR, "Optik Grundfarbe")
    connect(rough, "", unreal.MaterialProperty.MP_ROUGHNESS, "Optik Rauheit")
    mel.recompile_material(m)
    if not eal.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError(name + " konnte nicht gespeichert werden")
    log("Optikmaterial angelegt: " + full)


def main():
    ensure_scene_collection()
    ground = ensure_ground_material()
    create_studio_map(ground)
    textures = import_camo_textures()
    neutral = import_neutral_detail()
    ensure_vehicle_material(textures, neutral)
    ensure_optic_material()


main()
