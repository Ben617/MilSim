"""Kapitel ZG (ZG-M5/M6, docs/CONCEPT_DESTRUCTION_TERRAIN.md): Wiese und Feldfruechte in Blender.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_crops.py -- [--no-preview]

Ergebnis (Data/Art/Vegetation/Source, eingelesen von import_vegetation_models.py):
  Wiese:  SM_GrassTall (hohes Gras mit Rispen, ~0,8 m), SM_Flowers (Wiesenblumen in drei Farben, ~0,45 m)
  Felder: SM_Wheat (Getreide mit Aehren, 0,9 m, Bueschel ~0,6 m), SM_Maize (Maispflanze 2,2 m mit Blaettern und
          Kolben), SM_Rapeseed (Raps 1,2 m mit gelben Bluetenstaenden), SM_Sprout (junge Saat 0,25 m),
          SM_Stubble (Stoppel 0,15 m)
Wie die Pflanzen aus build_vegetation.py: Eckpunktfarben, ein Material, Ursprung am Fuss. Frei gestaltet.
"""

import math
import random
import sys

import bmesh
from mathutils import Matrix, Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_vegetation as veg  # noqa: E402

STRAW = [(0.42, 0.34, 0.14), (0.46, 0.37, 0.16), (0.38, 0.31, 0.12)]
EAR = (0.50, 0.39, 0.16)
MAIZE = [(0.10, 0.20, 0.05), (0.12, 0.23, 0.06), (0.09, 0.18, 0.04)]
COB = (0.42, 0.36, 0.14)
TASSEL = (0.40, 0.33, 0.15)
RAPE_STEM = [(0.12, 0.20, 0.06), (0.14, 0.22, 0.07)]
RAPE_FLOWER = [(0.62, 0.55, 0.04), (0.66, 0.58, 0.05)]
SPROUT = [(0.10, 0.22, 0.05), (0.12, 0.25, 0.06)]
STUBBLE = [(0.40, 0.34, 0.18), (0.35, 0.30, 0.16)]
GRASS_TALL = [(0.14, 0.22, 0.06), (0.18, 0.24, 0.07), (0.22, 0.24, 0.09)]
PANICLE = (0.30, 0.27, 0.14)
FLOWER = [(0.62, 0.60, 0.55), (0.55, 0.42, 0.05), (0.32, 0.18, 0.40), (0.60, 0.15, 0.10)]


def leaf(p, base, direction, length, width, color, droop=0.35):
    """Blatt: duenner, gebogener Streifen aus drei Abschnitten."""
    before = len(p.bm.faces)
    d = Vector(direction).normalized()
    side = d.cross(Vector((0, 0, 1)))
    if side.length < 1e-4:
        side = Vector((1, 0, 0))
    side.normalize()
    pts = []
    for k in range(4):
        t = k / 3.0
        pos = Vector(base) + d * length * t - Vector((0, 0, droop * length * t * t))
        w = width * (1.0 - t * 0.85)
        pts.append((pos - side * w * 0.5, pos + side * w * 0.5))
    for k in range(3):
        verts = [p.bm.verts.new(v) for v in (pts[k][0], pts[k + 1][0], pts[k + 1][1], pts[k][1])]
        p.bm.faces.new(verts)
    p._tag(before, color)


def ear(p, top, color, length=0.08, r=0.012):
    before = len(p.bm.faces)
    bmesh.ops.create_cone(p.bm, cap_ends=True, cap_tris=True, segments=4, radius1=r, radius2=r * 0.5, depth=length,
                          matrix=Matrix.Translation(Vector(top) + Vector((0, 0, length * 0.5))))
    p._tag(before, color)


def tuft(name, seed, count, radius, h_min, h_max, width, colors, lean, head=None, head_len=0.08):
    p = veg.Plant()
    rnd = random.Random(seed)
    for k in range(count):
        r = radius * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        h = rnd.uniform(h_min, h_max)
        base = (math.cos(a) * r, math.sin(a) * r, -0.02)
        veg.blade(p, rnd, base, h, width * rnd.uniform(0.8, 1.2), colors[k % len(colors)], h * rnd.uniform(*lean))
        if head:
            # Kopf etwas unter der Spitze des Halms (der Halm laeuft spitz aus)
            ear(p, (base[0], base[1], h * 0.86), head, head_len)
    return p.to_object(name)


def grass_tall():
    return tuft("SM_GrassTall", 83, 26, 0.22, 0.45, 0.85, 0.014, GRASS_TALL, (0.1, 0.3), PANICLE, 0.07)


def flowers():
    p = veg.Plant()
    rnd = random.Random(91)
    for k in range(16):
        r = 0.2 * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        h = rnd.uniform(0.2, 0.48)
        base = (math.cos(a) * r, math.sin(a) * r, -0.02)
        veg.blade(p, rnd, base, h, 0.008, veg.GRASS[k % 4], h * 0.12)
        if k % 2 == 0:
            p.blob((base[0], base[1], h * 0.92), 0.025, FLOWER[(k // 2) % len(FLOWER)], seed=k, subdiv=1, squash=0.6, rough=0.2)
    return p.to_object("SM_Flowers")


def wheat():
    return tuft("SM_Wheat", 101, 34, 0.3, 0.75, 0.95, 0.006, STRAW, (0.02, 0.08), EAR, 0.09)


def maize():
    p = veg.Plant()
    rnd = random.Random(113)
    p.cone((0, 0, 0), 0.025, 0.012, 2.1, 6, MAIZE[0])
    for k in range(9):
        z = 0.3 + k * 0.19
        a = k * 2.4 + rnd.uniform(-0.3, 0.3)
        d = (math.cos(a), math.sin(a), 0.45)
        leaf(p, (0, 0, z), d, rnd.uniform(0.55, 0.85), 0.09, MAIZE[k % 3], 0.45)
    # Kolben und Fahne
    before = len(p.bm.faces)
    bmesh.ops.create_cone(p.bm, cap_ends=True, cap_tris=True, segments=6, radius1=0.035, radius2=0.025, depth=0.2,
                          matrix=Matrix.Translation(Vector((0.05, 0.0, 1.1))) @ Matrix.Rotation(0.35, 4, "Y"))
    p._tag(before, COB)
    for k in range(5):
        a = k * 1.26
        leaf(p, (0, 0, 2.08), (math.cos(a), math.sin(a), 0.9), 0.22, 0.012, TASSEL, 0.6)
    return p.to_object("SM_Maize")


def rapeseed():
    p = veg.Plant()
    rnd = random.Random(127)
    for k in range(7):
        r = 0.12 * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        h = rnd.uniform(0.95, 1.25)
        base = (math.cos(a) * r, math.sin(a) * r, -0.02)
        veg.blade(p, rnd, base, h, 0.012, RAPE_STEM[k % 2], h * 0.12)
        for j in range(3):
            top = (base[0] + rnd.uniform(-0.06, 0.06), base[1] + rnd.uniform(-0.06, 0.06), h * rnd.uniform(0.85, 1.0))
            p.blob(top, rnd.uniform(0.05, 0.08), RAPE_FLOWER[(k + j) % 2], seed=k * 3 + j, subdiv=1, squash=0.7, rough=0.3)
    for k in range(5):
        a = k * 1.3
        leaf(p, (0, 0, 0.1), (math.cos(a), math.sin(a), 0.2), 0.3, 0.1, RAPE_STEM[k % 2], 0.3)
    return p.to_object("SM_Rapeseed")


def sprout():
    return tuft("SM_Sprout", 131, 30, 0.35, 0.15, 0.3, 0.008, SPROUT, (0.15, 0.35))


def stubble():
    return tuft("SM_Stubble", 137, 30, 0.35, 0.08, 0.18, 0.006, STUBBLE, (0.0, 0.1))


def main():
    mk.set_log_name("Feldfruechte")
    import bpy
    bpy.ops.wm.read_factory_settings(use_empty=True)
    plants = [grass_tall(), flowers(), wheat(), maize(), rapeseed(), sprout(), stubble()]
    for ob in plants:
        veg.export(ob)
    if not mk.flag("--no-preview"):
        for k, ob in enumerate(plants):
            ob.location = ((k % 4) * 1.6 - 2.4, (k // 4) * 1.8 - 0.9, 0)
        mk.previews(plants[0], "Crops", (0, 0, 0.8), 7.0)


main()
