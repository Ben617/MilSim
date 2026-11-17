"""Kapitel FM, FM-6 (Vorstufe ohne MetaHuman): Soldatenfiguren je Haltung - stehend, kniend, liegend.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_soldiers.py -- [--no-preview]

Ergebnis: Data/Art/Soldiers/Source/SM_Soldier_Stand.fbx, SM_Soldier_Kneel.fbx, SM_Soldier_Prone.fbx

Statische Figuren in fester Haltung (kein Skelett, keine Animation): Helm, Kopf, Rumpf mit Weste und Taschen,
Rucksack, Arme mit Gewehr im Anschlag, Beine, Stiefel. Farben als Eckpunktfarben (Uniform oliv, Weste dunkler, Haut,
Stiefel, Waffe schwarz); der Alphakanal markiert die Armbinde - das Material faerbt sie in der Fraktionsfarbe (so
bleiben Freund und Feind unterscheidbar). Ursprung zwischen den Fuessen bzw. unter der Huefte (liegend), Blick +X,
Groesse 1,80 m. ~1-2 Tsd. Dreiecke je Figur (Nanite; 5 000 Soldaten = einige Mio. Dreiecke).
PLATZHALTER fuer FM-6a (MetaHuman mit Animation) - gattungstypisch, kein Vorbild.
"""

import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_structures as bs  # noqa: E402

OUT = mk.PROJECT + "/Data/Art/Soldiers/Source"

UNIFORM = (0.10, 0.11, 0.065)
UNIFORM2 = (0.085, 0.09, 0.058)
VEST = (0.045, 0.05, 0.035)
SKIN = (0.40, 0.27, 0.19)
BOOT = (0.03, 0.025, 0.02)
GUN = (0.02, 0.02, 0.02)
HELMET = (0.06, 0.07, 0.045)
BAND = (1.0, 1.0, 1.0)      # Farbe egal - der Alphakanal 1 laesst das Material die Fraktionsfarbe setzen


class Figure(bs.Prop):
    """Prop mit Alphakanal je Flaeche (Armbinde)."""

    def __init__(self):
        super().__init__(seed=5)
        self.alpha = []

    def _tag(self, before, color, alpha=0.0):
        n = len(self.bm.faces) - before
        self.colors += [color] * n
        self.alpha += [alpha] * n

    def limb(self, a, b, r0, r1, color, seg=8, alpha=0.0):
        """Glied von a nach b (Kegelstumpf mit runden Enden durch kleine Kugeln)."""
        a, b = Vector(a), Vector(b)
        d = b - a
        before = len(self.bm.faces)
        rot = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
        bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r0, radius2=r1,
                              depth=d.length, matrix=Matrix.Translation((a + b) * 0.5) @ rot)
        self._tag(before, color, alpha)
        for c, r in ((a, r0), (b, r1)):
            before = len(self.bm.faces)
            bmesh.ops.create_icosphere(self.bm, subdivisions=1, radius=r * 1.02, matrix=Matrix.Translation(c))
            self._tag(before, color, alpha)

    def ball(self, c, r, color, squash=(1, 1, 1), subdiv=2):
        before = len(self.bm.faces)
        m = Matrix.Translation(c) @ Matrix.Diagonal((*squash, 1.0))
        bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=r, matrix=m)
        self._tag(before, color)

    def block(self, c, size, color, rot=None, alpha=0.0):
        before = len(self.bm.faces)
        m = Matrix.Translation(c) @ (rot.to_4x4() if rot is not None else Matrix.Identity(4)) @ Matrix.Diagonal((*size, 1.0))
        geom = bmesh.ops.create_cube(self.bm, size=1.0, matrix=m)
        edges = list({e for v in geom["verts"] for e in v.link_edges})
        bmesh.ops.bevel(self.bm, geom=edges, offset=min(size) * 0.2, segments=1, affect="EDGES")
        self._tag(before, color, alpha)

    def to_object(self, name):
        ob = super().to_object(name)
        attr = ob.data.color_attributes["Col"]
        for poly, a in zip(ob.data.polygons, self.alpha + [0.0] * (len(ob.data.polygons) - len(self.alpha))):
            for li in poly.loop_indices:
                c = attr.data[li].color
                attr.data[li].color = (c[0], c[1], c[2], a)
        return ob


def torso(f, hip, chest_dir, lean=0.0):
    """Rumpf von der Huefte (Punkt) entlang chest_dir (Einheitsvektor), Laenge 0,55 m; liefert Schulterpunkte."""
    up = Vector(chest_dir).normalized()
    side = Vector((0, 1, 0))
    fwd = side.cross(up).normalized()
    h = Vector(hip)
    neck = h + up * 0.55
    pts = []
    for t, w, dpt in ((0.0, 0.17, 0.11), (0.25, 0.16, 0.12), (0.7, 0.21, 0.13), (1.0, 0.13, 0.10)):
        c = h + up * (0.55 * t)
        for s in (-1, 1):
            for df in (-1, 1):
                pts.append(c + side * s * w + fwd * df * dpt)
    f.hull(pts, UNIFORM)
    # Weste mit Magazintaschen
    vc = h + up * 0.36
    f.block(vc + fwd * 0.04, (0.22 if True else 0, 0.40, 0.30), VEST, rot=up.to_track_quat("Z", "Y").to_matrix())
    for k in (-1, 0, 1):
        f.block(vc + fwd * 0.16 + side * k * 0.1 - up * 0.06, (0.05, 0.08, 0.12), VEST, rot=up.to_track_quat("Z", "Y").to_matrix())
    # Rucksack
    f.block(h + up * 0.33 - fwd * 0.19, (0.16, 0.30, 0.36), UNIFORM2, rot=up.to_track_quat("Z", "Y").to_matrix())
    # Fraktionsflaeche oben auf dem Rucksack (von oben sichtbar)
    f.block(h + up * 0.52 - fwd * 0.19, (0.17, 0.26, 0.03), BAND, rot=up.to_track_quat("Z", "Y").to_matrix(), alpha=1.0)
    # Kopf mit Helm
    head = neck + up * 0.14 + fwd * 0.02
    f.limb(neck - up * 0.02, neck + up * 0.06, 0.055, 0.05, SKIN, 6)
    f.ball(head, 0.105, SKIN, (1.05, 0.95, 1.1))
    f.ball(head + up * 0.04 - fwd * 0.005, 0.135, HELMET, (1.08, 1.0, 0.75))
    # Helmband in Fraktionsfarbe (aus der RTS-Hoehe das Erkennungszeichen)
    f.limb(head + up * 0.035, head + up * 0.075, 0.142, 0.138, BAND, 14, alpha=1.0)
    shoulders = (neck - up * 0.04 + side * 0.2, neck - up * 0.04 - side * 0.2)
    return shoulders, head, fwd, up


def rifle(f, grip, direction, length=0.95):
    d = Vector(direction).normalized()
    g = Vector(grip)
    q = d.to_track_quat("X", "Z").to_matrix()
    f.block(g + d * 0.05, (0.42, 0.06, 0.10), GUN, rot=q)               # Gehaeuse
    f.block(g - d * 0.28, (0.26, 0.05, 0.12), GUN, rot=q)               # Schaft
    f.block(g + d * 0.08 - q @ Vector((0, 0, 0.1)), (0.04, 0.04, 0.12), GUN, rot=q)   # Magazin
    f.limb(g + d * 0.25, g + d * (length - 0.28), 0.012, 0.011, GUN, 6)  # Lauf
    f.block(g + d * 0.12 + q @ Vector((0, 0, 0.07)), (0.12, 0.03, 0.04), GUN, rot=q)  # Optik


def arms(f, shoulders, hand_r, hand_l, elbow_r, elbow_l):
    for sh, el, ha, band in ((shoulders[1], elbow_r, hand_r, False), (shoulders[0], elbow_l, hand_l, True)):
        f.limb(sh, el, 0.055, 0.048, UNIFORM)
        # Armbinde am linken Oberarm (Alpha 1 -> Fraktionsfarbe)
        if band:
            mid = (Vector(sh) * 0.55 + Vector(el) * 0.45)
            dd = (Vector(el) - Vector(sh)).normalized()
            f.limb(mid - dd * 0.04, mid + dd * 0.04, 0.062, 0.06, BAND, 8, alpha=1.0)
        f.limb(el, ha, 0.046, 0.04, UNIFORM)
        f.ball(ha, 0.045, SKIN)


def leg(f, hip, knee, ankle, toe_dir):
    f.limb(hip, knee, 0.085, 0.065, UNIFORM2)
    f.limb(knee, ankle, 0.062, 0.05, UNIFORM2)
    t = Vector(toe_dir).normalized()
    a = Vector(ankle)
    f.block(a + t * 0.07 - Vector((0, 0, 0.03)), (0.27, 0.10, 0.10), BOOT, rot=t.to_track_quat("X", "Z").to_matrix())


def standing():
    f = Figure()
    for s in (-1, 1):
        leg(f, (0.0, s * 0.1, 0.92), (0.03, s * 0.11, 0.5), (0.0, s * 0.12, 0.11), (1, s * 0.15, 0))
    shoulders, head, fwd, up = torso(f, (0.0, 0, 0.92), (0.05, 0, 1))
    # Gewehr im Vorhalt (schraeg nach vorn unten)
    grip = Vector((0.28, -0.12, 1.12))
    d = Vector((1.0, 0.25, -0.35))
    rifle(f, grip, d)
    arms(f, shoulders, grip, grip + d.normalized() * 0.35 + Vector((0, 0.04, 0.02)),
         Vector((0.12, -0.27, 1.05)), Vector((0.2, 0.18, 1.08)))
    return f


def kneeling():
    f = Figure()
    # rechtes Knie am Boden, linker Fuss vorn aufgestellt
    leg(f, (0.0, -0.1, 0.62), (-0.08, -0.12, 0.08), (-0.45, -0.12, 0.12), (-1, 0, -0.6))
    leg(f, (0.0, 0.1, 0.62), (0.38, 0.12, 0.55), (0.36, 0.13, 0.11), (1, 0.1, 0))
    shoulders, head, fwd, up = torso(f, (0.0, 0, 0.62), (0.12, 0, 1))
    # im Anschlag: Gewehr waagerecht an der Schulter
    grip = Vector((0.33, -0.16, 1.08))
    d = Vector((1, 0.05, 0.02))
    rifle(f, grip, d)
    arms(f, shoulders, grip, grip + d * 0.33 + Vector((0, 0.05, -0.03)), Vector((0.18, -0.3, 0.98)), Vector((0.32, 0.12, 0.95)))
    return f


def prone():
    f = Figure()
    # Rumpf flach nach vorn (+X), Beine nach hinten gespreizt, Ellbogen aufgestuetzt
    hip = Vector((0.0, 0, 0.14))
    for s in (-1, 1):
        leg(f, hip + Vector((0, s * 0.1, 0)), (-0.42, s * 0.2, 0.1), (-0.85, s * 0.28, 0.09), (0, s * 0.2, -1))
    shoulders, head, fwd, up = torso(f, hip, (1, 0, 0.12))
    grip = Vector((0.62, -0.1, 0.3))
    d = Vector((1, 0.02, 0.06))
    rifle(f, grip, d)
    arms(f, shoulders, grip, grip + d * 0.35 + Vector((0, 0.06, -0.03)), Vector((0.5, -0.24, 0.07)), Vector((0.62, 0.22, 0.07)))
    ob_lift = 0.0
    return f


def export(ob):
    os.makedirs(OUT, exist_ok=True)
    lo, hi = mk.bounds(ob)
    ob.data.transform(Matrix.Translation((0, 0, -lo.z)))        # Unterkante auf den Boden
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = "{}/{}.fbx".format(OUT, ob.name)
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_NONE", axis_forward="-Z", axis_up="Y",
                             mesh_smooth_type="FACE", colors_type="LINEAR", add_leaf_bones=False, bake_anim=False,
                             path_mode="STRIP")
    lo, hi = mk.bounds(ob)
    mk.log("{}: {} Dreiecke, {:.2f} x {:.2f} x {:.2f} m".format(ob.name, len(ob.data.polygons), hi.x - lo.x, hi.y - lo.y, hi.z - lo.z))


def main():
    mk.set_log_name("Soldaten")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    objs = []
    for name, fn in (("SM_Soldier_Stand", standing), ("SM_Soldier_Kneel", kneeling), ("SM_Soldier_Prone", prone)):
        ob = fn().to_object(name)
        ob.data.polygons.foreach_set("use_smooth", [True] * len(ob.data.polygons))
        export(ob)
        objs.append(ob)
    if not mk.flag("--no-preview"):
        objs[1].location = (0, 1.5, 0)
        objs[2].location = (0, 3.0, 0)
        mk.previews(objs[0], "Soldaten", (0.2, 1.5, 0.8), 6.0, {"nah": ((3.0, -0.5, 1.4), (0.2, 1.5, 0.7), 35)})


main()
