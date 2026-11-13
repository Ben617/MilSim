"""Kapitel LA (Landschaftsgrafik, docs/CONCEPT_LANDSCAPE.md): Gelaende- und Wassermaterial mit erzeugten Texturen.

- T_TerrainNoise (512 px, kachelbar): drei Kanaele Wertrauschen (R fein, G mittel, B sehr fein) - bricht die glatten
  Eckpunktfarben des Gelaendes auf. Erzeugt, keine fremden Inhalte.
- T_WaterNormal (512 px, kachelbar): Normalenkarte aus fraktalem Rauschen fuer die Wasseroberflaeche.
- M_MilTerrain (LA-M2): Eckpunktfarbe (sRGB-Werte, hier nach linear umgerechnet) x Feinrauschen in drei Massstaeben
  ueber Weltkoordinaten; Eckpunkt-Alpha = Naesse -> dunkler und glatter (Ufer).
- M_MilWater (LA-M3): deckend, Grundfarbe aus der Eckpunktfarbe (nach Tiefe), zwei gegeneinander laufende
  Normalenlagen in Weltkoordinaten, Fluss (Alpha 1) schneller; Rauheit 0,05.

Bestehende Materialien werden wiederverwendet (Ausdruecke neu aufgebaut) - Loeschen schlaegt fehl, solange etwas
darauf verweist.

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_landscape_content.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback
"""

import math
import os
import random
import struct
import zlib

import unreal

MATERIALS = "/Game/MilSim/Materials"
TEXTURES = "/Game/MilSim/Art/Landscape"
SOURCE = "D:/MilSimClaude/Data/Art/Landscape"
SIZE = 512

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(msg):
    unreal.log("[MilSim Landschaft] " + msg)


# ------------------------------------------------------------------ Texturen erzeugen

def lattice(period, seed):
    rnd = random.Random(seed)
    return [[rnd.random() for _ in range(period)] for _ in range(period)]


def value_noise(size, period, seed):
    """Kachelbares Wertrauschen: Gitter mit period Punkten je Kante, umlaufend, Hermite-Interpolation."""
    grid = lattice(period, seed)
    out = [0.0] * (size * size)
    step = period / size
    for y in range(size):
        gy = y * step
        y0 = int(gy) % period
        y1 = (y0 + 1) % period
        fy = gy - int(gy)
        sy = fy * fy * (3 - 2 * fy)
        row0, row1 = grid[y0], grid[y1]
        base = y * size
        for x in range(size):
            gx = x * step
            x0 = int(gx) % period
            x1 = (x0 + 1) % period
            fx = gx - int(gx)
            sx = fx * fx * (3 - 2 * fx)
            a = row0[x0] + (row0[x1] - row0[x0]) * sx
            b = row1[x0] + (row1[x1] - row1[x0]) * sx
            out[base + x] = a + (b - a) * sy
    return out


def fbm(size, periods, seed):
    total = [0.0] * (size * size)
    weight_sum = 0.0
    weight = 1.0
    for i, period in enumerate(periods):
        layer = value_noise(size, period, seed + i * 101)
        for k in range(len(total)):
            total[k] += layer[k] * weight
        weight_sum += weight
        weight *= 0.55
    lo, hi = min(total), max(total)
    return [(v - lo) / max(hi - lo, 1e-6) for v in total]


def write_png(path, width, height, pixels):
    """pixels: Liste von (r, g, b) Bytes, zeilenweise."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for x in range(width):
            raw.extend(pixels[y * width + x])

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b""))


def make_noise_png(path):
    r = fbm(SIZE, (8, 16, 32, 64), 11)
    g = fbm(SIZE, (4, 8, 16), 23)
    b = fbm(SIZE, (32, 64, 128), 37)
    write_png(path, SIZE, SIZE, [(int(r[k] * 255), int(g[k] * 255), int(b[k] * 255)) for k in range(SIZE * SIZE)])


def make_water_normal_png(path):
    h = fbm(SIZE, (8, 16, 32, 64), 51)
    strength = 6.0
    pixels = []
    for y in range(SIZE):
        for x in range(SIZE):
            dx = h[y * SIZE + (x + 1) % SIZE] - h[y * SIZE + (x - 1) % SIZE]
            dy = h[((y + 1) % SIZE) * SIZE + x] - h[((y - 1) % SIZE) * SIZE + x]
            nx, ny, nz = -dx * strength, -dy * strength, 1.0
            inv = 1.0 / math.sqrt(nx * nx + ny * ny + nz * nz)
            pixels.append((int((nx * inv * 0.5 + 0.5) * 255), int((ny * inv * 0.5 + 0.5) * 255), int((nz * inv * 0.5 + 0.5) * 255)))
    write_png(path, SIZE, SIZE, pixels)


def import_texture(filename, normal):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", TEXTURES)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("factory", unreal.TextureFactory())
    tools.import_asset_tasks([task])
    path = "{}/{}".format(TEXTURES, os.path.splitext(os.path.basename(filename))[0])
    tex = eal.load_asset(path)
    if tex is None:
        raise RuntimeError("Textur nicht eingefuehrt: " + path)
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings",
                            unreal.TextureCompressionSettings.TC_NORMALMAP if normal else unreal.TextureCompressionSettings.TC_MASKS)
    tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
    tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
    if not eal.save_loaded_asset(tex, only_if_is_dirty=False):
        raise RuntimeError("Textur nicht gespeichert: " + path)
    return tex


# ------------------------------------------------------------------ Materialien

TERRAIN_HLSL = r"""
float2 p = WP.xy;
float n1 = Texture2DSample(Tex, TexSampler, p / 900.0).r;
float n2 = Texture2DSample(Tex, TexSampler, p / 5300.0 + 0.37).g;
float n3 = Texture2DSample(Tex, TexSampler, p / 230.0 + 0.71).b;
float detail = (0.78 + 0.44 * n1) * (0.88 + 0.24 * n2) * (0.93 + 0.14 * n3);
// Eckpunktfarben sind sRGB-Werte: nach linear umrechnen
float3 col = pow(saturate(VC.rgb), 2.2) * detail;
float wet = saturate(VA);
col *= lerp(1.0, 0.9, wet);
float rough = lerp(0.93, 0.5, wet);
return float4(col, rough);
"""

DIG_HLSL = r"""
float2 uv = (WP.xy - TileOrigin.xy) / max(TileSize, 1.0);
if (any(uv < 0.0) || any(uv > 1.0)) return 1.0;
return 1.0 - Texture2DSampleLevel(Dig, DigSampler, uv, 0).r;
"""

WATER_HLSL = r"""
float2 p = WP.xy;
float speed = lerp(1.0, 4.0, saturate(VA));
float2 d = float2(0.011, 0.006) * T * speed;
float3 a = Texture2DSample(Tex, TexSampler, p / 1900.0 + d).xyz * 2.0 - 1.0;
float3 b = Texture2DSample(Tex, TexSampler, p / 700.0 - d * 1.6 + 0.43).xyz * 2.0 - 1.0;
float2 xy = (a.xy + b.xy) * 0.32;
return normalize(float3(xy, 1.0));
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


def save_checked(m, name):
    m.set_editor_property("used_with_nanite", True)
    mel.recompile_material(m)
    if not eal.save_loaded_asset(m, only_if_is_dirty=False):
        raise RuntimeError(name + " konnte nicht gespeichert werden")
    reloaded = eal.load_asset(MATERIALS + "/" + name)
    if mel.get_material_property_input_node(reloaded, unreal.MaterialProperty.MP_BASE_COLOR) is None:
        raise RuntimeError(name + ": Grundfarbe nach dem Speichern nicht verbunden")


def build_terrain_material(noise):
    m = reuse_material("M_MilTerrain")
    custom = custom_node(m, TERRAIN_HLSL, ["VC", "VA", "WP", "Tex"], unreal.CustomMaterialOutputType.CMOT_FLOAT4, "MilTerrainLook")
    vc = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -600, -100)
    link(vc, custom, "VC", "")
    link(vc, custom, "VA", "A")
    link(mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -600, 0), custom, "WP")
    tex = mel.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -600, 100)
    tex.set_editor_property("parameter_name", "TerrainNoise")
    tex.set_editor_property("texture", noise)
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    link(tex, custom, "Tex")
    rgb = mel.create_material_expression(m, unreal.MaterialExpressionComponentMask, 250, -60)
    for k, v in (("r", True), ("g", True), ("b", True), ("a", False)):
        rgb.set_editor_property(k, v)
    alpha = mel.create_material_expression(m, unreal.MaterialExpressionComponentMask, 250, 60)
    for k, v in (("r", False), ("g", False), ("b", False), ("a", True)):
        alpha.set_editor_property(k, v)
    link(custom, rgb, "")
    link(custom, alpha, "")
    connect(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR, "Gelaende Grundfarbe")
    connect(alpha, "", unreal.MaterialProperty.MP_ROUGHNESS, "Gelaende Rauheit")
    spec = mel.create_material_expression(m, unreal.MaterialExpressionConstant, 250, 160)
    spec.set_editor_property("r", 0.3)
    connect(spec, "", unreal.MaterialProperty.MP_SPECULAR, "Gelaende Glanz")
    # Grabmaske (Kapitel FW, FW-M1): je Kachel mit Grube setzt AMilTerrainActor eine Instanz mit DigMask (1 = aus-
    # geschnitten), DigTileOrigin (Suedwestecke der Kachel, Welt) und DigTileSize. Ohne Grube schwarz = nichts fehlt.
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("opacity_mask_clip_value", 0.5)
    dig = custom_node(m, DIG_HLSL, ["WP", "Dig", "TileOrigin", "TileSize"], unreal.CustomMaterialOutputType.CMOT_FLOAT1,
                      "MilDigMask", 0, 400)
    link(mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -600, 300), dig, "WP")
    dtex = mel.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -600, 400)
    dtex.set_editor_property("parameter_name", "DigMask")
    dtex.set_editor_property("texture", eal.load_asset("/Engine/EngineResources/Black"))
    dtex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    link(dtex, dig, "Dig")
    origin = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -600, 500)
    origin.set_editor_property("parameter_name", "DigTileOrigin")
    link(origin, dig, "TileOrigin")
    size = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -600, 600)
    size.set_editor_property("parameter_name", "DigTileSize")
    size.set_editor_property("default_value", 1.0)
    link(size, dig, "TileSize")
    connect(dig, "", unreal.MaterialProperty.MP_OPACITY_MASK, "Gelaende Grabmaske")
    save_checked(m, "M_MilTerrain")
    log("M_MilTerrain neu aufgebaut")


def build_water_material(normal):
    m = reuse_material("M_MilWater")
    m.set_editor_property("tangent_space_normal", False)	# Normale in Weltkoordinaten (Wasser liegt waagerecht)
    base = custom_node(m, "return pow(saturate(VC.rgb), 2.2);", ["VC"], unreal.CustomMaterialOutputType.CMOT_FLOAT3,
                       "MilWaterColor", 0, -200)
    vc = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -600, -200)
    link(vc, base, "VC", "")
    connect(base, "", unreal.MaterialProperty.MP_BASE_COLOR, "Wasser Grundfarbe")
    waves = custom_node(m, WATER_HLSL, ["VA", "WP", "Tex", "T"], unreal.CustomMaterialOutputType.CMOT_FLOAT3, "MilWaterNormal")
    link(vc, waves, "VA", "A")
    link(mel.create_material_expression(m, unreal.MaterialExpressionWorldPosition, -600, 0), waves, "WP")
    tex = mel.create_material_expression(m, unreal.MaterialExpressionTextureObjectParameter, -600, 100)
    tex.set_editor_property("parameter_name", "WaterNormal")
    tex.set_editor_property("texture", normal)
    tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    link(tex, waves, "Tex")
    link(mel.create_material_expression(m, unreal.MaterialExpressionTime, -600, 200), waves, "T")
    connect(waves, "", unreal.MaterialProperty.MP_NORMAL, "Wasser Normale")
    rough = mel.create_material_expression(m, unreal.MaterialExpressionConstant, 250, 160)
    rough.set_editor_property("r", 0.12)
    connect(rough, "", unreal.MaterialProperty.MP_ROUGHNESS, "Wasser Rauheit")
    spec = mel.create_material_expression(m, unreal.MaterialExpressionConstant, 250, 260)
    spec.set_editor_property("r", 0.5)
    connect(spec, "", unreal.MaterialProperty.MP_SPECULAR, "Wasser Glanz")
    save_checked(m, "M_MilWater")
    log("M_MilWater aufgebaut")


def main():
    os.makedirs(SOURCE, exist_ok=True)
    noise_png = SOURCE + "/T_TerrainNoise.png"
    normal_png = SOURCE + "/T_WaterNormal.png"
    make_noise_png(noise_png)
    make_water_normal_png(normal_png)
    noise = import_texture(noise_png, False)
    normal = import_texture(normal_png, True)
    build_terrain_material(noise)
    build_water_material(normal)


main()
