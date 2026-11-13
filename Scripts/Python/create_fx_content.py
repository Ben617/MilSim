"""Kapitel FX (docs/CONCEPT_EFFECTS.md): Effektkatalog, Materialien und Grundformen.

- SM_FxQuad, SM_FxChunk aus Scripts/Blender/build_fx.py (Data/Art/Fx/Source)
- M_MilFxAdditive: unbeleuchtet, additiv, zweiseitig; leuchtet in der Farbe der Instanzdaten (R, G, B, A, Seed, Form),
  geteilt durch die Belichtung (feste Belichtung um EV 14 bei Tag - sonst waere der Blitz unsichtbar):
  weiche Scheibe mit Rauschen bzw. Streifen (Leuchtspur, Funken)
- M_MilFxSmoke: durchscheinend und beleuchtet (Volumenlicht ohne Richtung), weiche Rauchflaeche mit zwei
  Rauschlagen, weicher Uebergang am Boden (DepthFade)
- M_MilFxDebris: undurchsichtig, Grundfarbe aus den Instanzdaten
- DA_FxCatalog: alle Effekte als Daten (Schluessel -> Emitter), Waffenklasse -> Muendungsfeuer/Leuchtspur,
  Untergrund -> Einschlag. Werte frei gestaltet; Einheiten cm, cm/s, s.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_fx_content.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback
"""

import unreal

SOURCE = "D:/MilSimClaude/Data/Art/Fx/Source"
DEST = "/Game/MilSim/Art/Fx"
MATERIALS = "/Game/MilSim/Materials"
NOISE = "/Game/MilSim/Art/Landscape/T_TerrainNoise"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

L = unreal.MilFxLayer
S = unreal.MilFxShape


def log(msg):
    unreal.log("[MilSim Fx] " + msg)


# ------------------------------------------------------------------ Grundformen

def import_mesh(name):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("generate_lightmap_u_vs", False)
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", "{}/{}.fbx".format(SOURCE, name))
    task.set_editor_property("destination_path", DEST)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", True)
    task.set_editor_property("options", options)
    task.set_editor_property("factory", unreal.FbxFactory())
    tools.import_asset_tasks([task])
    mesh = eal.load_asset("{}/{}".format(DEST, name))
    if mesh is None:
        raise RuntimeError("Einlesen fehlgeschlagen: " + name)
    return mesh


# ------------------------------------------------------------------ Materialien

ADDITIVE_HLSL = """
float2 d = UV - 0.5;
float n = Texture2DSample(Tex, TexSampler, UV * 0.45 + float2(Seed * 3.7, Seed * 1.9)).r;
float m;
if (Shape > 0.5)
{
    // Streifen: U laeuft entlang, V quer; heller Kern, weiche Enden
    float across = saturate(1.0 - abs(d.y) * 2.0);
    float along = saturate(1.0 - abs(d.x) * 2.0);
    m = across * across * across * sqrt(along);
}
else
{
    float r = length(d) * 2.0;
    m = saturate(1.0 - r);
    m = m * m * (0.45 + 1.1 * n);
}
// durch die Belichtung teilen: gleiche Helligkeit auf dem Bildschirm bei Tag (EV 14) und bei Nacht
return Col * (A * m * 1.5) / max(Exposure, 1e-8);
"""

SMOKE_HLSL = """
float2 d = UV - 0.5;
float r = length(d) * 2.0;
float n1 = Texture2DSample(Tex, TexSampler, UV * 0.55 + float2(Seed * 3.1, Seed * 1.3)).r;
float n2 = Texture2DSample(Tex, TexSampler, UV * 1.6 + float2(Seed * 5.3, Seed * 0.7)).g;
float puff = n1 * 0.65 + n2 * 0.35;
float edge = saturate((1.0 - r) * 1.8 - (1.0 - puff) * 0.9);
return saturate(edge * edge * A);
"""


def reuse_material(name):
    path = MATERIALS + "/" + name
    if eal.does_asset_exist(path):
        m = eal.load_asset(path)
        mel.delete_all_material_expressions(m)
        return m
    return tools.create_asset(name, MATERIALS, unreal.Material, unreal.MaterialFactoryNew())


def custom_node(m, code, pins, output_type, description, x=0, y=0):
    node = mel.create_material_expression(m, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", output_type)
    node.set_editor_property("description", description)
    inputs = []
    for pin in pins:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", pin)
        inputs.append(ci)
    node.set_editor_property("inputs", inputs)
    return node


def link(src, dst, pin, out=""):
    if not mel.connect_material_expressions(src, out, dst, pin):
        raise RuntimeError("Verbindung fehlgeschlagen: {} -> {}".format(src.get_name(), pin))


def connect(node, output, prop, label):
    if not mel.connect_material_property(node, output, prop):
        raise RuntimeError("Verbindung fehlgeschlagen: " + label)


def instance_data(m, index, x, y):
    node = mel.create_material_expression(m, unreal.MaterialExpressionPerInstanceCustomData, x, y)
    node.set_editor_property("data_index", index)
    return node


def instance_color(m, x, y):
    """R, G, B der Instanzdaten als float3."""
    rg = mel.create_material_expression(m, unreal.MaterialExpressionAppendVector, x + 200, y)
    link(instance_data(m, 0, x, y), rg, "A")
    link(instance_data(m, 1, x, y + 60), rg, "B")
    rgb = mel.create_material_expression(m, unreal.MaterialExpressionAppendVector, x + 400, y)
    link(rg, rgb, "A")
    link(instance_data(m, 2, x, y + 120), rgb, "B")
    return rgb


def noise_object(m, noise, x, y):
    tex = mel.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, x, y)
    tex.set_editor_property("parameter_name", "FxNoise")
    tex.set_editor_property("texture", noise)
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    return tex


def finish(m, name):
    m.set_editor_property("used_with_instanced_static_meshes", True)
    mel.recompile_material(m)
    if not eal.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError(name + " konnte nicht gespeichert werden")
    log("Material " + name)
    return eal.load_asset(MATERIALS + "/" + name)


def build_additive(noise):
    m = reuse_material("M_MilFxAdditive")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    custom = custom_node(m, ADDITIVE_HLSL, ["UV", "Col", "A", "Seed", "Shape", "Tex", "Exposure"],
                         unreal.CustomMaterialOutputType.CMOT_FLOAT3, "MilFxGlow")
    link(mel.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -700, -200), custom, "UV")
    link(instance_color(m, -1100, -100), custom, "Col")
    link(instance_data(m, 3, -700, 100), custom, "A")
    link(instance_data(m, 4, -700, 160), custom, "Seed")
    link(instance_data(m, 5, -700, 220), custom, "Shape")
    link(noise_object(m, noise, -700, 300), custom, "Tex")
    link(mel.create_material_expression(m, unreal.MaterialExpressionEyeAdaptation, -700, 400), custom, "Exposure")
    connect(custom, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR, "Leuchten")
    return finish(m, "M_MilFxAdditive")


def build_smoke(noise):
    m = reuse_material("M_MilFxSmoke")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    m.set_editor_property("two_sided", True)
    custom = custom_node(m, SMOKE_HLSL, ["UV", "A", "Seed", "Tex"], unreal.CustomMaterialOutputType.CMOT_FLOAT1, "MilFxPuff")
    link(mel.create_material_expression(m, unreal.MaterialExpressionTextureCoordinate, -700, -200), custom, "UV")
    link(instance_data(m, 3, -700, 100), custom, "A")
    link(instance_data(m, 4, -700, 160), custom, "Seed")
    link(noise_object(m, noise, -700, 300), custom, "Tex")
    fade = mel.create_material_expression(m, unreal.MaterialExpressionDepthFade, 250, 100)
    fade.set_editor_property("fade_distance_default", 150.0)
    link(custom, fade, "Opacity")
    connect(fade, "", unreal.MaterialProperty.MP_OPACITY, "Deckkraft")
    connect(instance_color(m, -1100, -500), "", unreal.MaterialProperty.MP_BASE_COLOR, "Rauchfarbe")
    return finish(m, "M_MilFxSmoke")


def build_debris():
    m = reuse_material("M_MilFxDebris")
    connect(instance_color(m, -900, 0), "", unreal.MaterialProperty.MP_BASE_COLOR, "Truemmerfarbe")
    rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -200, 200)
    rough.set_editor_property("r", 0.9)
    connect(rough, "", unreal.MaterialProperty.MP_ROUGHNESS, "Rauheit")
    return finish(m, "M_MilFxDebris")


# ------------------------------------------------------------------ Effekte als Daten

def color(r, g, b, a):
    return unreal.LinearColor(r, g, b, a)


def em(layer, count, life, size, c0, c1, shape=S.SOFT, speed=(0.0, 0.0), cone=0.0, delay=0.0, radius=0.0, height=0.0,
       gravity=0.0, drag=0.0, wind=0.0, stretch=0.0, fade_in=0.0, jitter=0.25, scales=False, speed_scales=True):
    e = unreal.MilFxEmitter()
    e.set_editor_property("layer", layer)
    e.set_editor_property("shape", shape)
    e.set_editor_property("count_min", count[0])
    e.set_editor_property("count_max", count[1])
    e.set_editor_property("count_scales", scales)
    e.set_editor_property("life_min", life[0])
    e.set_editor_property("life_max", life[1])
    e.set_editor_property("delay", delay)
    e.set_editor_property("speed_min", speed[0])
    e.set_editor_property("speed_max", speed[1])
    e.set_editor_property("speed_scales", speed_scales)
    e.set_editor_property("cone_degrees", cone)
    e.set_editor_property("spawn_radius", radius)
    e.set_editor_property("spawn_height", height)
    e.set_editor_property("size_start", size[0])
    e.set_editor_property("size_end", size[1])
    e.set_editor_property("size_jitter", jitter)
    e.set_editor_property("color_start", color(*c0))
    e.set_editor_property("color_end", color(*c1))
    e.set_editor_property("fade_in", fade_in)
    e.set_editor_property("gravity", gravity)
    e.set_editor_property("drag", drag)
    e.set_editor_property("wind", wind)
    e.set_editor_property("stretch", stretch)
    return e


def fx(key, emitters, chance=1.0, max_distance=0.0, light=(0.0, 0.0, 0.0), light_color=(1.0, 0.6, 0.25)):
    f = unreal.MilFxEffect()
    f.set_editor_property("key", key)
    f.set_editor_property("emitters", emitters)
    f.set_editor_property("chance", chance)
    f.set_editor_property("max_distance", max_distance)
    f.set_editor_property("light_intensity", light[0])
    f.set_editor_property("light_radius", light[1])
    f.set_editor_property("light_seconds", light[2])
    f.set_editor_property("light_color", color(light_color[0], light_color[1], light_color[2], 1.0))
    return f


A, T, D = L.ADDITIVE, L.TRANSLUCENT, L.DEBRIS
FIRE0, FIRE1 = (4.0, 1.5, 0.35, 1.0), (1.4, 0.25, 0.04, 0.0)
GUNSMOKE0, GUNSMOKE1 = (0.62, 0.61, 0.58, 0.35), (0.7, 0.69, 0.66, 0.0)
SPARK0, SPARK1 = (7.0, 3.5, 1.2, 1.0), (2.5, 0.7, 0.1, 0.0)


def dust(c, count=(3, 5), size=(20.0, 130.0), speed=(200.0, 550.0)):
    return em(T, count, (0.6, 1.3), size, (c[0], c[1], c[2], 0.75), (c[0] * 1.1, c[1] * 1.1, c[2] * 1.1, 0.0), speed=speed,
              cone=25.0, gravity=0.25, drag=2.5, wind=0.4, jitter=0.4)


def chips(c, count=(3, 6), size=4.0):
    return em(D, count, (0.5, 0.9), (size, size), (c[0], c[1], c[2], 1.0), (c[0], c[1], c[2], 1.0), speed=(300.0, 800.0),
              cone=35.0, gravity=1.0, jitter=0.5)


def sparks(count=(2, 4), speed=(800.0, 1600.0), cone=60.0, size=2.0, life=(0.12, 0.25)):
    return em(A, count, life, (size, size), SPARK0, SPARK1, shape=S.STREAK, speed=speed, cone=cone, gravity=1.0,
              stretch=0.012)


EFFECTS = [
    # ---- Muendungsfeuer (FX-M2); Richtung = Schussrichtung
    fx("Muzzle.Rifle", [
        em(A, (1, 1), (0.04, 0.06), (22.0, 40.0), (5.0, 2.8, 1.0, 1.0), (2.5, 1.0, 0.2, 0.0), jitter=0.3),
        em(A, (1, 2), (0.04, 0.05), (8.0, 8.0), (5.0, 2.8, 1.0, 1.0), (2.0, 0.8, 0.2, 0.0), shape=S.STREAK,
           speed=(3000.0, 4000.0), cone=8.0, stretch=0.012),
        em(T, (1, 1), (0.5, 0.9), (15.0, 70.0), GUNSMOKE0, GUNSMOKE1, speed=(150.0, 250.0), cone=20.0, drag=3.0, wind=0.6)],
        max_distance=45000.0),
    fx("Muzzle.MG", [
        em(A, (1, 1), (0.04, 0.06), (35.0, 60.0), (6.0, 3.0, 1.0, 1.0), (2.5, 1.0, 0.2, 0.0), jitter=0.35),
        em(A, (1, 3), (0.04, 0.05), (10.0, 10.0), (6.0, 3.0, 1.0, 1.0), (2.0, 0.8, 0.2, 0.0), shape=S.STREAK,
           speed=(3500.0, 4500.0), cone=12.0, stretch=0.012),
        em(T, (1, 1), (0.6, 1.0), (20.0, 90.0), GUNSMOKE0, GUNSMOKE1, speed=(150.0, 300.0), cone=25.0, drag=3.0, wind=0.6)],
        max_distance=70000.0),
    fx("Muzzle.Cannon", [
        em(A, (2, 3), (0.06, 0.1), (140.0, 340.0), (7.0, 3.5, 1.2, 1.0), (3.0, 1.0, 0.2, 0.0), speed=(1200.0, 2000.0),
           cone=12.0, drag=8.0),
        em(A, (6, 10), (0.15, 0.3), (3.0, 3.0), SPARK0, SPARK1, shape=S.STREAK, speed=(3000.0, 5000.0), cone=18.0,
           gravity=0.5, stretch=0.008),
        em(T, (5, 8), (1.5, 2.6), (120.0, 650.0), (0.55, 0.53, 0.5, 0.55), (0.65, 0.63, 0.6, 0.0), speed=(300.0, 900.0),
           cone=25.0, drag=1.6, wind=0.8, fade_in=0.05, jitter=0.4),
        em(T, (4, 6), (1.0, 1.8), (150.0, 500.0), (0.42, 0.37, 0.3, 0.45), (0.5, 0.45, 0.38, 0.0), speed=(250.0, 600.0),
           cone=85.0, height=-150.0, drag=2.0, wind=0.5)],
        max_distance=400000.0, light=(60000.0, 1800.0, 0.09)),
    fx("Muzzle.Rocket", [
        em(A, (2, 3), (0.08, 0.15), (80.0, 160.0), (6.0, 3.0, 1.0, 1.0), (2.5, 0.8, 0.2, 0.0), speed=(300.0, 600.0), cone=30.0),
        em(T, (8, 12), (1.5, 3.0), (80.0, 420.0), (0.75, 0.74, 0.72, 0.55), (0.8, 0.79, 0.77, 0.0), speed=(200.0, 700.0),
           cone=180.0, drag=1.8, wind=0.8, fade_in=0.05, jitter=0.4)],
        max_distance=250000.0, light=(20000.0, 1200.0, 0.12)),
    fx("Muzzle.Mortar", [
        em(A, (1, 2), (0.05, 0.08), (60.0, 120.0), (6.0, 3.0, 1.0, 1.0), (2.5, 0.8, 0.2, 0.0)),
        em(T, (3, 5), (1.2, 2.2), (60.0, 300.0), (0.6, 0.59, 0.56, 0.5), (0.7, 0.69, 0.66, 0.0), speed=(300.0, 700.0),
           cone=20.0, drag=1.8, wind=0.8)],
        max_distance=200000.0),
    # ---- Leuchtspur (FX-M2): ein Teilchen mit fester Bahn; Chance = Anteil der Leuchtspurgeschosse
    fx("Tracer.MG", [em(A, (1, 1), (1.0, 1.0), (6.0, 6.0), (6.0, 1.4, 0.35, 1.0), (5.0, 1.1, 0.25, 0.8), shape=S.STREAK,
                        stretch=0.006)], chance=0.25, max_distance=150000.0),
    fx("Tracer.Autocannon", [em(A, (1, 1), (1.0, 1.0), (11.0, 11.0), (7.0, 1.8, 0.4, 1.0), (6.0, 1.4, 0.3, 0.8),
                                shape=S.STREAK, stretch=0.005)], chance=0.5, max_distance=250000.0),
    fx("Tracer.Cannon", [em(A, (1, 1), (1.0, 1.0), (18.0, 18.0), (8.0, 4.0, 1.5, 1.0), (6.0, 2.5, 0.8, 0.9),
                             shape=S.STREAK, stretch=0.004)], max_distance=400000.0),
    # ---- Einschlaege (FX-M3); Richtung = schraeg nach oben gegen den Schuss
    fx("Impact.Dirt", [dust((0.34, 0.28, 0.2)), chips((0.18, 0.14, 0.09))], max_distance=40000.0),
    fx("Impact.Mud", [dust((0.2, 0.16, 0.11), count=(2, 4)), chips((0.1, 0.08, 0.05), count=(4, 8))], max_distance=40000.0),
    fx("Impact.Sand", [dust((0.55, 0.48, 0.34), count=(4, 6))], max_distance=40000.0),
    fx("Impact.Snow", [dust((0.85, 0.87, 0.9), count=(4, 6))], max_distance=40000.0),
    fx("Impact.Forest", [dust((0.3, 0.25, 0.17)), chips((0.25, 0.17, 0.09), count=(3, 5), size=6.0)], max_distance=40000.0),
    fx("Impact.Road", [dust((0.45, 0.44, 0.42), count=(2, 3), size=(15.0, 90.0)), sparks()], max_distance=40000.0),
    fx("Impact.Wall", [dust((0.55, 0.52, 0.47), count=(3, 4)), chips((0.5, 0.47, 0.42), count=(3, 6), size=5.0)],
       max_distance=40000.0),
    fx("Impact.Water", [
        em(T, (4, 7), (0.5, 0.9), (12.0, 55.0), (0.8, 0.85, 0.9, 0.7), (0.85, 0.9, 0.95, 0.0), speed=(300.0, 750.0),
           cone=12.0, gravity=1.0, drag=0.5, jitter=0.4),
        em(T, (1, 1), (0.6, 0.8), (30.0, 140.0), (0.75, 0.8, 0.85, 0.4), (0.8, 0.85, 0.9, 0.0))], max_distance=40000.0),
    fx("Impact.Vehicle", [
        sparks(count=(4, 9), speed=(900.0, 2200.0), cone=70.0),
        em(A, (1, 1), (0.04, 0.06), (25.0, 50.0), (6.0, 4.0, 2.0, 1.0), (2.0, 1.0, 0.3, 0.0)),
        em(T, (1, 2), (0.4, 0.8), (15.0, 70.0), (0.3, 0.29, 0.28, 0.5), (0.35, 0.34, 0.33, 0.0), speed=(80.0, 200.0),
           cone=40.0, drag=2.0, wind=0.5)], max_distance=60000.0),
    fx("Impact.Soldier", [
        em(T, (1, 2), (0.25, 0.4), (8.0, 35.0), (0.3, 0.05, 0.04, 0.5), (0.25, 0.06, 0.05, 0.0), speed=(100.0, 250.0),
           cone=40.0, gravity=0.5, drag=3.0)], max_distance=25000.0),
    # ---- Explosionen (FX-M4); Groesse = Wirkungsradius / 10 m
    fx("Explosion.Ground", [
        em(A, (1, 1), (0.1, 0.14), (350.0, 700.0), (9.0, 6.0, 2.5, 1.0), (4.0, 1.5, 0.3, 0.0), height=80.0),
        em(A, (6, 10), (0.3, 0.6), (140.0, 380.0), FIRE0, FIRE1, speed=(300.0, 800.0), cone=70.0, radius=60.0, height=60.0,
           drag=3.0, gravity=-0.2, scales=True),
        em(A, (10, 18), (0.3, 0.7), (4.0, 4.0), SPARK0, SPARK1, shape=S.STREAK, speed=(2000.0, 4000.0), cone=75.0,
           gravity=1.0, stretch=0.01, scales=True, speed_scales=False),
        em(T, (8, 12), (1.5, 3.0), (150.0, 620.0), (0.27, 0.22, 0.16, 0.85), (0.32, 0.27, 0.21, 0.0), speed=(500.0, 1500.0),
           cone=25.0, gravity=0.5, drag=1.2, wind=0.3, jitter=0.4, scales=True),
        em(T, (6, 9), (4.0, 8.0), (250.0, 1200.0), (0.17, 0.16, 0.15, 0.7), (0.35, 0.34, 0.33, 0.0), speed=(100.0, 300.0),
           cone=40.0, delay=0.15, height=150.0, gravity=-0.05, drag=0.5, wind=1.0, fade_in=0.1, jitter=0.4, scales=True),
        em(D, (8, 16), (1.0, 2.0), (6.0, 6.0), (0.15, 0.12, 0.09, 1.0), (0.15, 0.12, 0.09, 1.0), speed=(800.0, 2000.0),
           cone=50.0, gravity=1.0, jitter=0.6, scales=True, speed_scales=False)],
        light=(80000.0, 2500.0, 0.3)),
    fx("Explosion.Water", [
        em(A, (1, 1), (0.08, 0.12), (250.0, 450.0), (7.0, 5.0, 2.5, 1.0), (3.0, 1.2, 0.3, 0.0)),
        em(T, (10, 15), (1.5, 2.6), (150.0, 520.0), (0.85, 0.88, 0.92, 0.85), (0.9, 0.92, 0.95, 0.0), speed=(1000.0, 2500.0),
           cone=12.0, gravity=1.0, drag=0.5, jitter=0.4, scales=True),
        em(T, (6, 10), (1.0, 2.0), (150.0, 450.0), (0.8, 0.84, 0.88, 0.6), (0.85, 0.88, 0.92, 0.0), speed=(300.0, 700.0),
           cone=85.0, gravity=0.6, drag=1.0, scales=True)],
        light=(30000.0, 2000.0, 0.15)),
    fx("Explosion.Air", [
        em(A, (1, 1), (0.08, 0.12), (250.0, 450.0), (8.0, 5.0, 2.0, 1.0), (3.0, 1.2, 0.3, 0.0)),
        em(A, (6, 10), (0.2, 0.4), (3.0, 3.0), SPARK0, SPARK1, shape=S.STREAK, speed=(2000.0, 3500.0), cone=180.0,
           gravity=0.6, stretch=0.01),
        em(T, (3, 5), (3.0, 5.0), (120.0, 500.0), (0.08, 0.08, 0.08, 0.8), (0.25, 0.25, 0.25, 0.0), speed=(50.0, 200.0),
           cone=180.0, drag=1.0, wind=1.0, scales=True)],
        light=(40000.0, 2500.0, 0.15)),
    # ---- Feuer und Rauch (FX-M5); laufend nachgeloest, Groesse nach Brandstaerke und Grundriss
    fx("Fire.Building", [
        em(A, (2, 4), (0.6, 1.2), (180.0, 60.0), (2.6, 0.8, 0.15, 0.45), (1.2, 0.18, 0.03, 0.0), speed=(150.0, 300.0),
           cone=15.0, radius=250.0, height=60.0, gravity=-0.3, fade_in=0.15, jitter=0.4, scales=True),
        em(T, (1, 2), (5.0, 8.0), (250.0, 1100.0), (0.07, 0.07, 0.07, 0.55), (0.22, 0.22, 0.22, 0.0), speed=(200.0, 400.0),
           cone=10.0, radius=150.0, height=300.0, wind=1.0, fade_in=0.15, jitter=0.4)],
        max_distance=300000.0, light=(15000.0, 2500.0, 0.35)),
    fx("Fire.Vehicle", [
        em(A, (2, 3), (0.5, 1.0), (120.0, 40.0), (2.6, 0.8, 0.15, 0.5), (1.2, 0.18, 0.03, 0.0), speed=(150.0, 300.0),
           cone=15.0, radius=120.0, height=150.0, gravity=-0.3, fade_in=0.15, jitter=0.4),
        em(T, (1, 1), (5.0, 8.0), (150.0, 800.0), (0.04, 0.04, 0.04, 0.7), (0.18, 0.18, 0.18, 0.0), speed=(250.0, 450.0),
           cone=8.0, height=250.0, wind=1.0, fade_in=0.15, jitter=0.4)],
        max_distance=300000.0, light=(10000.0, 1800.0, 0.35)),
    fx("Smoke.Wreck", [
        em(T, (1, 1), (6.0, 10.0), (120.0, 700.0), (0.15, 0.15, 0.15, 0.45), (0.3, 0.3, 0.3, 0.0), speed=(150.0, 300.0),
           cone=8.0, height=200.0, wind=1.0, fade_in=0.2, jitter=0.4)],
        max_distance=300000.0),
    fx("Smoke.Cloud", [
        em(T, (1, 1), (2.5, 3.5), (450.0, 650.0), (0.8, 0.8, 0.78, 0.6), (0.82, 0.82, 0.8, 0.0), speed=(20.0, 60.0),
           cone=180.0, wind=1.0, fade_in=0.3, jitter=0.3, speed_scales=False)],
        max_distance=400000.0),
]


def weapon(tag, muzzle="", tracer="", muzzle_scale=1.0, impact=1.0):
    w = unreal.MilFxWeapon()
    t = unreal.GameplayTag()
    t.import_text('(TagName="{}")'.format(tag))
    w.set_editor_property("weapon_class", t)
    w.set_editor_property("muzzle", muzzle)
    w.set_editor_property("tracer", tracer)
    w.set_editor_property("muzzle_scale", muzzle_scale)
    w.set_editor_property("impact_scale", impact)
    return w


C = "MilSim.WeaponClass."
WEAPONS = [
    weapon(C + "Rifle", "Muzzle.Rifle"),
    weapon(C + "Sniper", "Muzzle.Rifle", muzzle_scale=1.3, impact=1.3),
    weapon(C + "Shotgun", "Muzzle.Rifle", muzzle_scale=1.4),
    weapon(C + "MachineGun", "Muzzle.MG", "Tracer.MG"),
    weapon(C + "HeavyMachineGun", "Muzzle.MG", "Tracer.MG", muzzle_scale=1.6, impact=2.0),
    weapon(C + "GrenadeMachineGun", "Muzzle.MG", "", muzzle_scale=1.3, impact=1.5),
    weapon(C + "Autocannon", "Muzzle.Cannon", "Tracer.Autocannon", muzzle_scale=0.35, impact=3.0),
    weapon(C + "AAGun", "Muzzle.Cannon", "Tracer.Autocannon", muzzle_scale=0.3, impact=2.5),
    weapon(C + "CounterUAVGun", "Muzzle.Cannon", "Tracer.Autocannon", muzzle_scale=0.25, impact=2.0),
    weapon(C + "Cannon", "Muzzle.Cannon", "Tracer.Cannon", muzzle_scale=1.0, impact=5.0),
    weapon(C + "NavalGun", "Muzzle.Cannon", "", muzzle_scale=1.3, impact=5.0),
    weapon(C + "Howitzer", "Muzzle.Cannon", "", muzzle_scale=1.5),
    weapon(C + "Artillery", "Muzzle.Cannon", "", muzzle_scale=1.2),
    weapon(C + "Mortar", "Muzzle.Mortar"),
    weapon(C + "GrenadeLauncher", "Muzzle.Mortar", "", muzzle_scale=0.3),
    weapon(C + "AntiTank", "Muzzle.Rocket", "", muzzle_scale=0.6, impact=3.0),
    weapon(C + "ATGM", "Muzzle.Rocket", "", muzzle_scale=0.6, impact=3.0),
    weapon(C + "Manpads", "Muzzle.Rocket", "", muzzle_scale=0.5),
    weapon(C + "SAM", "Muzzle.Rocket", "", muzzle_scale=1.0),
    weapon(C + "RocketArtillery", "Muzzle.Rocket", "", muzzle_scale=1.5),
    weapon(C + "AntiShip", "Muzzle.Rocket", "", muzzle_scale=2.0),
]


def surface(tag, impact):
    s = unreal.MilFxSurface()
    t = unreal.GameplayTag()
    t.import_text('(TagName="{}")'.format(tag))
    s.set_editor_property("surface", t)
    s.set_editor_property("impact", impact)
    return s


SU = "MilSim.Surface."
SURFACES = [surface(SU + "Terrain", "Impact.Dirt"), surface(SU + "Field", "Impact.Dirt"), surface(SU + "Mud", "Impact.Mud"),
            surface(SU + "Beach", "Impact.Sand"), surface(SU + "Snow", "Impact.Snow"), surface(SU + "Forest", "Impact.Forest"),
            surface(SU + "Road", "Impact.Road"), surface(SU + "Water", "Impact.Water")]


def main():
    noise = eal.load_asset(NOISE)
    if noise is None:
        raise RuntimeError("T_TerrainNoise fehlt (create_landscape_content.py)")
    quad = import_mesh("SM_FxQuad")
    chunk = import_mesh("SM_FxChunk")
    additive = build_additive(noise)
    smoke = build_smoke(noise)
    debris = build_debris()
    path = DEST + "/DA_FxCatalog"
    catalog = eal.load_asset(path) if eal.does_asset_exist(path) else None
    if catalog is None:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.MilFxCatalog)
        catalog = tools.create_asset("DA_FxCatalog", DEST, unreal.MilFxCatalog, factory)
    catalog.set_editor_property("quad_mesh", quad)
    catalog.set_editor_property("debris_mesh", chunk)
    catalog.set_editor_property("additive_material", additive)
    catalog.set_editor_property("translucent_material", smoke)
    catalog.set_editor_property("debris_material", debris)
    catalog.set_editor_property("effects", EFFECTS)
    catalog.set_editor_property("weapons", WEAPONS)
    catalog.set_editor_property("surfaces", SURFACES)
    catalog.set_editor_property("default_weapon", weapon(C + "Rifle", "Muzzle.Rifle"))
    catalog.set_editor_property("default_impact", "Impact.Dirt")
    catalog.set_editor_property("max_particles", 6000)
    if not eal.save_loaded_asset(catalog, only_if_is_dirty=False):
        raise RuntimeError("DA_FxCatalog nicht gespeichert")
    log("DA_FxCatalog: {} Effekte, {} Waffenklassen, {} Untergruende".format(len(EFFECTS), len(WEAPONS), len(SURFACES)))


main()
