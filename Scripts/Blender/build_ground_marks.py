"""Kapitel ZG (ZG-M3/M4, docs/CONCEPT_DESTRUCTION_TERRAIN.md): Spuren am Boden in Blender.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_ground_marks.py -- [--no-preview]

Ergebnis (Data/Art/Ground/Source):
  - SM_Crater: Krater grosser Granaten, Einheitsgroesse (Radius 1 m, wird je Einschlag skaliert). Die Mulde steht
    **ueber** dem Gelaende: Grund auf 3 cm, aufgeworfener Rand bis 30 cm, Auswurf flach auslaufend bis 1,6 m. Das
    Gelaendenetz bleibt unveraendert (Entscheidung: Mulde mit Deckung, Hoehenfeld unberuehrt), der Rand macht die Mulde
    lesbar. Farben: verbrannter Grund, frische Erde am Rand, Auswurf.
  - SM_Scorch: Brandfleck kleiner Einschlaege, flach (2 cm), unregelmaessiger Umriss, Radius 1 m.
  - SM_TrackMark: Kettenspur, 1 m lang und 1 m breit (zwei Ketten je 0,3 m, Stollen quer); wird auf Spurbreite und
    Stueckl\u00e4nge skaliert.
  - SM_TireMark: Reifenspur, zwei glatte Streifen je 0,22 m.
Farben als Eckpunktfarben (ein Material M_MilFoliage), Ursprung in der Mitte am Boden, frei gestaltet.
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

OUT = mk.PROJECT + "/Data/Art/Ground/Source"

BURNT = (0.035, 0.03, 0.025)
SOIL = (0.16, 0.11, 0.07)
FRESH = (0.22, 0.16, 0.10)
EJECTA = (0.19, 0.15, 0.10)
TRACK = (0.09, 0.07, 0.05)
TRACK_BAR = (0.06, 0.045, 0.035)


class Mark:
    def __init__(self):
        self.bm = bmesh.new()
        self.colors = []

    def quad(self, a, b, c, d, color):
        verts = [self.bm.verts.new(p) for p in (a, b, c, d)]
        self.bm.faces.new(verts)
        self.colors.append(color)

    def to_object(self, name):
        me = bpy.data.meshes.new(name)
        self.bm.to_mesh(me)
        self.bm.free()
        attr = me.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
        for poly, color in zip(me.polygons, self.colors):
            for li in poly.loop_indices:
                attr.data[li].color = (color[0], color[1], color[2], 1.0)
        ob = bpy.data.objects.new(name, me)
        bpy.context.scene.collection.objects.link(ob)
        mat = bpy.data.materials.new("Boden")
        mat.use_nodes = True
        nt = mat.node_tree
        vc = nt.nodes.new("ShaderNodeVertexColor")
        vc.layer_name = "Col"
        nt.links.new(vc.outputs["Color"], nt.nodes["Principled BSDF"].inputs["Base Color"])
        me.materials.append(mat)
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        uv = bm.loops.layers.uv.new("UVMap")
        mk.project_uv0(bm, uv)
        bm.to_mesh(me)
        bm.free()
        me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
        return ob


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def crater():
    """Ringe von innen nach aussen: Grund (3 cm), Innenhang, Rand (30 cm), Auswurf bis 1,6 m."""
    m = Mark()
    rings = [0.0, 0.25, 0.5, 0.72, 0.9, 1.02, 1.15, 1.35, 1.6]
    height = [0.03, 0.035, 0.06, 0.14, 0.26, 0.30, 0.18, 0.07, 0.015]
    colors = [BURNT, BURNT, mix(BURNT, SOIL, 0.5), SOIL, FRESH, FRESH, EJECTA, mix(EJECTA, SOIL, 0.5), SOIL]
    seg = 28
    off = Vector((3.1, 1.7, 0.4))

    def point(r, k, h):
        a = 2.0 * math.pi * k / seg
        wob = 1.0 + 0.12 * noise.noise(Vector((math.cos(a) * 1.7, math.sin(a) * 1.7, r * 2.0)) + off) if r > 0 else 1.0
        rr = r * wob
        hh = h * (1.0 + 0.35 * noise.noise(Vector((math.cos(a) * 2.3, math.sin(a) * 2.3, r)) + off * 2.0))
        return (math.cos(a) * rr, math.sin(a) * rr, max(hh, 0.01))

    for i in range(len(rings) - 1):
        for k in range(seg):
            a0, a1 = point(rings[i], k, height[i]), point(rings[i], k + 1, height[i])
            b0, b1 = point(rings[i + 1], k, height[i + 1]), point(rings[i + 1], k + 1, height[i + 1])
            color = mix(colors[i], colors[i + 1], 0.5)
            if i == 0:
                verts = [m.bm.verts.new(p) for p in (a0, b0, b1)]
                m.bm.faces.new(verts)
                m.colors.append(color)
            else:
                m.quad(a0, b0, b1, a1, color)
    # Erdbrocken auf dem Auswurf
    rnd = random.Random(11)
    for _ in range(26):
        a = rnd.uniform(0, 2 * math.pi)
        r = rnd.uniform(1.05, 1.55)
        s = rnd.uniform(0.04, 0.09)
        c = Vector((math.cos(a) * r, math.sin(a) * r, 0.05))
        before = len(m.bm.faces)
        bmesh.ops.create_icosphere(m.bm, subdivisions=1, radius=s, matrix=Matrix.Translation(c))
        m.colors.extend([FRESH] * (len(m.bm.faces) - before))
    return m.to_object("SM_Crater")


def scorch():
    m = Mark()
    seg = 24
    rnd = random.Random(5)
    raw = [0.65 + 0.35 * rnd.random() for _ in range(seg)]
    radii = [(raw[k - 1] + 2.0 * raw[k] + raw[(k + 1) % seg]) / 4.0 for k in range(seg)]	# geglaettet
    for k in range(seg):
        a0, a1 = 2 * math.pi * k / seg, 2 * math.pi * (k + 1) / seg
        r0, r1 = radii[k], radii[(k + 1) % seg]
        mid0, mid1 = r0 * 0.5, r1 * 0.5
        c = (0.0, 0.0, 0.02)
        p0 = (math.cos(a0) * mid0, math.sin(a0) * mid0, 0.02)
        p1 = (math.cos(a1) * mid1, math.sin(a1) * mid1, 0.02)
        q0 = (math.cos(a0) * r0, math.sin(a0) * r0, 0.015)
        q1 = (math.cos(a1) * r1, math.sin(a1) * r1, 0.015)
        verts = [m.bm.verts.new(p) for p in (c, p0, p1)]
        m.bm.faces.new(verts)
        m.colors.append(BURNT)
        m.quad(p0, q0, q1, p1, mix(BURNT, SOIL, 0.55))
    return m.to_object("SM_Scorch")


def track_mark(name, strip, bars):
    """Zwei Streifen ueber 1 m Laenge (X), Breite 1 m (Y); Stollen als dunklere Querbaender."""
    m = Mark()
    for side in (-1, 1):
        y0 = side * 0.5 - (strip if side > 0 else 0.0)
        y1 = y0 + strip
        n = bars if bars > 0 else 1
        for k in range(n):
            x0 = -0.5 + k / n
            x1 = -0.5 + (k + 1) / n
            color = TRACK_BAR if bars > 0 and k % 2 == 0 else TRACK
            m.quad((x0, y0, 0.012), (x1, y0, 0.012), (x1, y1, 0.012), (x0, y1, 0.012), color)
    return m.to_object(name)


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
    mk.log("{}: {} Flaechen, {:.2f} x {:.2f} x {:.2f} m".format(ob.name, len(ob.data.polygons), hi.x - lo.x, hi.y - lo.y, hi.z - lo.z))


def main():
    mk.set_log_name("Bodenspuren")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    marks = [crater(), scorch(), track_mark("SM_TrackMark", 0.3, 10), track_mark("SM_TireMark", 0.22, 0)]
    for ob in marks:
        export(ob)
    if not mk.flag("--no-preview"):
        marks[1].location = (3.5, 0, 0)
        marks[2].location = (0, 3.5, 0)
        marks[3].location = (3.5, 3.5, 0)
        mk.previews(marks[0], "Ground", (1.5, 1.5, 0.2), 9.0)


main()
