"""Kapitel FM / GR-M5 Stufe 2: Pflanzenmodelle fuer die Vegetation (Nadelbaum, Laubbaum, Busch) in Blender.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vegetation.py -- [--no-preview]

Ergebnis: Data/Art/Vegetation/Source/SM_Tree_Conifer.fbx, SM_Tree_Leaf.fbx, SM_Bush.fbx (+ Vorschau Saved/Blender/Veg_*.png)

Gestaltung fuer die RTS-Hoehe: geschlossene, leicht zerklueftete Kronenkoerper statt Einzelblaetter (keine Masken,
Nanite-tauglich, ~1-2 Tsd. Dreiecke), Farben als Eckpunktfarben (Rinde, Nadeln, Laub mit Abwechslung) - so braucht
die ganze Pflanze EIN Material und EINEN Zeichenaufruf je Kachel. Ursprung am Stammfuss, X/Y beliebig (die Streuung
dreht und skaliert jede Pflanze). Frei gestaltet, kein Vorbild.
"""

import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402

OUT = mk.PROJECT + "/Data/Art/Vegetation/Source"

BARK = (0.16, 0.11, 0.07)
NEEDLES = [(0.05, 0.13, 0.05), (0.06, 0.15, 0.06), (0.045, 0.11, 0.05)]
LEAVES = [(0.10, 0.22, 0.06), (0.13, 0.25, 0.07), (0.09, 0.19, 0.05), (0.15, 0.24, 0.08)]
BUSH = [(0.09, 0.18, 0.05), (0.12, 0.21, 0.06), (0.10, 0.16, 0.06)]
# Kapitel LA (LA-M4): Grasbueschel und Schilf
GRASS = [(0.11, 0.20, 0.05), (0.15, 0.22, 0.06), (0.20, 0.22, 0.08), (0.09, 0.17, 0.04)]
REED = [(0.16, 0.18, 0.07), (0.20, 0.20, 0.08), (0.24, 0.20, 0.10)]
REED_HEAD = (0.22, 0.14, 0.07)


class Plant:
    def __init__(self):
        self.bm = bmesh.new()
        self.colors = []      # je Flaeche, in Reihenfolge des Anlegens

    def _tag(self, before, color):
        new = len(self.bm.faces) - before
        self.colors += [color] * new

    def cone(self, base, r0, r1, h, seg, color, jitter=0.0, seed=0):
        before = len(self.bm.faces)
        geom = bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=True, segments=seg, radius1=r0, radius2=r1,
                                     depth=h, matrix=Matrix.Translation(Vector(base) + Vector((0, 0, h * 0.5))))
        if jitter > 0:
            rnd = random.Random(seed)
            for v in geom["verts"]:
                d = Vector((v.co.x - base[0], v.co.y - base[1], 0))
                if d.length > 1e-4:
                    v.co += d.normalized() * rnd.uniform(-jitter, jitter)
                    v.co.z += rnd.uniform(-jitter, jitter) * 0.5
        self._tag(before, color)

    def blob(self, center, radius, color, seed, squash=1.0, subdiv=2, rough=0.22):
        """Kronenballen: Ikosaeder, mit Rauschen verbeult - liest sich als Laubmasse."""
        before = len(self.bm.faces)
        geom = bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=radius,
                                          matrix=Matrix.Translation(center))
        off = Vector((seed * 3.7, seed * 1.3, seed * 2.1))
        for v in geom["verts"]:
            d = v.co - Vector(center)
            n = noise.noise(d * (1.6 / radius) + off)
            v.co = Vector(center) + d * (1.0 + rough * n)
            v.co.z = center[2] + (v.co.z - center[2]) * squash
        self._tag(before, color)

    def branch(self, start, direction, length, r, color):
        before = len(self.bm.faces)
        d = Vector(direction).normalized()
        rotm = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
        bmesh.ops.create_cone(self.bm, cap_ends=False, cap_tris=False, segments=6, radius1=r, radius2=r * 0.45,
                              depth=length, matrix=Matrix.Translation(Vector(start) + d * (length * 0.5)) @ rotm)
        self._tag(before, color)

    def to_object(self, name):
        me = bpy.data.meshes.new(name)
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces[:])
        self.bm.to_mesh(me)
        self.bm.free()
        attr = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
        for poly, color in zip(me.polygons, self.colors):
            for li in poly.loop_indices:
                attr.data[li].color = (color[0], color[1], color[2], 1.0)
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        mat = bpy.data.materials.new("Pflanze")
        mat.use_nodes = True
        nt = mat.node_tree
        vc = nt.nodes.new("ShaderNodeVertexColor")
        vc.layer_name = "Col"
        nt.links.new(vc.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"])
        nt.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.85
        me.materials.append(mat)
        # UV 0 (1 je Meter) fuer die Einlese-Pruefung; glatte Schattierung fuer die Kronen
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        uv = bm.loops.layers.uv.new("UVMap")
        mk.project_uv0(bm, uv)
        bm.to_mesh(me)
        bm.free()
        me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
        return ob


def conifer():
    p = Plant()
    rnd = random.Random(11)
    p.cone((0, 0, 0), 0.28, 0.05, 12.0, 8, BARK)
    tiers = 10
    for k in range(tiers):
        t = k / (tiers - 1)
        z = 2.2 + t * 9.0
        r = 2.5 * (1 - t) ** 0.9 + 0.35
        h = 2.2 - t * 0.9
        p.cone((rnd.uniform(-0.08, 0.08), rnd.uniform(-0.08, 0.08), z), r, r * 0.25, h, 11, NEEDLES[k % 3],
               jitter=r * 0.18, seed=k + 1)
    p.cone((0, 0, 11.2), 0.35, 0.0, 1.4, 7, NEEDLES[0])
    return p.to_object("SM_Tree_Conifer")


def leaf_tree():
    p = Plant()
    rnd = random.Random(23)
    p.cone((0, 0, 0), 0.32, 0.18, 5.2, 8, BARK)
    for k in range(4):
        a = k * 1.7 + 0.4
        p.branch((0, 0, 3.8 + k * 0.35), (math.cos(a), math.sin(a), 1.3), 2.4, 0.11, BARK)
    blobs = [((0, 0, 7.4), 2.6), ((1.6, 0.5, 6.4), 1.9), ((-1.4, 1.0, 6.6), 1.8), ((0.3, -1.6, 6.5), 1.9),
             ((-0.6, -0.5, 8.6), 1.8), ((1.0, 1.4, 8.0), 1.5), ((-1.6, -1.2, 7.6), 1.4)]
    for i, (c, r) in enumerate(blobs):
        p.blob(Vector(c) + Vector((rnd.uniform(-0.2, 0.2), rnd.uniform(-0.2, 0.2), 0)), r, LEAVES[i % 4], i + 3,
               squash=0.85, subdiv=3)
    return p.to_object("SM_Tree_Leaf")


def bush():
    p = Plant()
    blobs = [((0, 0, 0.75), 0.85), ((0.6, 0.3, 0.55), 0.6), ((-0.55, 0.35, 0.6), 0.65), ((0.1, -0.6, 0.55), 0.6),
             ((-0.3, -0.2, 1.15), 0.55)]
    for i, (c, r) in enumerate(blobs):
        p.blob(Vector(c), r, BUSH[i % 3], i + 40, squash=0.8, subdiv=2, rough=0.3)
    ob = p.to_object("SM_Bush")
    # Unterkante auf den Boden
    lo, hi = mk.bounds(ob)
    ob.data.transform(Matrix.Translation((0, 0, -lo.z)))
    return ob


def blade(p, rnd, base, height, width, color, lean):
    """Halm: schmaler dreikantiger Kegel, zur Seite geneigt."""
    a = rnd.uniform(0, 2 * math.pi)
    tip = Vector(base) + Vector((math.cos(a) * lean, math.sin(a) * lean, height))
    d = tip - Vector(base)
    before = len(p.bm.faces)
    rotm = d.normalized().to_track_quat("Z", "Y").to_matrix().to_4x4()
    bmesh.ops.create_cone(p.bm, cap_ends=False, cap_tris=False, segments=3, radius1=width, radius2=0.0,
                          depth=d.length, matrix=Matrix.Translation(Vector(base) + d * 0.5) @ rotm)
    p._tag(before, color)


def grass_clump():
    """Grasbueschel ~0,5 m: 18 Halme aus einem Fleck von 0,35 m, verschieden hoch und geneigt (LA-M4)."""
    p = Plant()
    rnd = random.Random(61)
    for k in range(18):
        r = 0.17 * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        h = rnd.uniform(0.28, 0.6)
        blade(p, rnd, (math.cos(a) * r, math.sin(a) * r, -0.02), h, rnd.uniform(0.012, 0.022), GRASS[k % 4], h * rnd.uniform(0.15, 0.45))
    return p.to_object("SM_Grass")


def reed():
    """Schilfhorst ~1,8 m: steile Halme mit Kolben (LA-M4)."""
    p = Plant()
    rnd = random.Random(73)
    for k in range(14):
        r = 0.22 * math.sqrt(rnd.random())
        a = rnd.uniform(0, 2 * math.pi)
        h = rnd.uniform(1.2, 1.9)
        base = (math.cos(a) * r, math.sin(a) * r, -0.02)
        blade(p, rnd, base, h, rnd.uniform(0.015, 0.025), REED[k % 3], h * rnd.uniform(0.05, 0.15))
        if k % 3 == 0:
            before = len(p.bm.faces)
            bmesh.ops.create_cone(p.bm, cap_ends=True, cap_tris=True, segments=5, radius1=0.035, radius2=0.03, depth=0.22,
                                  matrix=Matrix.Translation(Vector(base) + Vector((0, 0, h * 0.82))))
            p._tag(before, REED_HEAD)
    return p.to_object("SM_Reed")


def export(ob):
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = "{}/{}.fbx".format(OUT, ob.name)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_NONE", axis_forward="-Z", axis_up="Y",
                             mesh_smooth_type="FACE", colors_type="LINEAR", add_leaf_bones=False, bake_anim=False,
                             path_mode="STRIP")
    lo, hi = mk.bounds(ob)
    mk.log("{}: {} Dreiecke, Hoehe {:.1f} m, Breite {:.1f} m".format(ob.name, len(ob.data.polygons), hi.z - lo.z, hi.x - lo.x))


def main():
    mk.set_log_name("Vegetation")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    plants = [conifer(), leaf_tree(), bush(), grass_clump(), reed()]
    for ob in plants:
        export(ob)
    if not mk.flag("--no-preview"):
        plants[0].location = (-6, 0, 0)
        plants[2].location = (6, 0, 0)
        plants[3].location = (3, -4, 0)
        plants[4].location = (-3, -4, 0)
        mk.previews(plants[1], "Veg", (0, 0, 4.5), 26.0)


if __name__ == "__main__":
    main()
