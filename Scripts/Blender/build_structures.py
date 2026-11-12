"""Kapitel FM: Modelle fuer Feldbefestigungen und Gelaendeobjekte (Graben, Schuetzenloch, MG-Nest, Sandsaecke,
Bunker, Unterstand, Hoehle, Fahrzeugdeckung, Panzersperre, Draht, Barrikade, Kontrollpunkt, Zaun, Hecke, Mauern,
Masten, Stein- und Holzstapel, Wrack, Bruecken).

Ausfuehren (Blender 4.2 LTS):
  D:/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_structures.py -- [--only DA_Structure_Bunker] [--no-preview]

Masse aus Data/Art/Structures/structures.csv (aus den Definitionen: halbe Ausdehnung, Hoehe). Konvention wie die
Bauteile (MilStructureParts): Ursprung Bodenmitte, +X = Feindseite (Wall, Scharte), -X = Eingang. Farben als
Eckpunktfarben (Erde, Sandsack, Beton, Holz, Stahl, Laub) - ein Material M_MilProp, ein Zeichenaufruf.
Frei gestaltet. Die Modelle zeigen den fertigen, unbeschaedigten Zustand; Schaden zeigt das Spiel ueber die Bauteile.
"""

import csv
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402

OUT = mk.PROJECT + "/Data/Art/Structures/Source"
ROWS = {r["id"]: r for r in csv.DictReader(open(mk.PROJECT + "/Data/Art/Structures/structures.csv", encoding="utf-8"))}

EARTH = (0.13, 0.10, 0.07)
EARTH2 = (0.16, 0.13, 0.09)
DARK = (0.05, 0.04, 0.03)
SAND = [(0.33, 0.28, 0.18), (0.30, 0.25, 0.16), (0.36, 0.31, 0.20)]
CONCRETE = (0.30, 0.29, 0.27)
CONCRETE2 = (0.24, 0.23, 0.22)
WOOD = (0.22, 0.15, 0.09)
WOOD2 = (0.17, 0.11, 0.07)
STEEL = (0.10, 0.10, 0.10)
RUST = (0.17, 0.08, 0.04)
GRASS = [(0.05, 0.10, 0.035), (0.07, 0.14, 0.045), (0.05, 0.11, 0.04)]
STONE = [(0.25, 0.24, 0.22), (0.20, 0.19, 0.18), (0.29, 0.27, 0.25)]
BRICK = (0.28, 0.12, 0.08)
RED = (0.45, 0.04, 0.03)
WHITE = (0.70, 0.70, 0.68)


class Prop:
    """Ein Modell aus Teilen in EINEM bmesh; je Flaeche eine Farbe."""

    def __init__(self, seed=1):
        self.bm = bmesh.new()
        self.colors = []
        self.rnd = random.Random(seed)

    def _tag(self, before, color):
        self.colors += [color] * (len(self.bm.faces) - before)

    def box(self, center, size, color, rot=None, bevel=0.0):
        before = len(self.bm.faces)
        m = Matrix.Translation(center) @ (rot.to_4x4() if rot is not None else Matrix.Identity(4)) @ Matrix.Diagonal((*size, 1.0))
        geom = bmesh.ops.create_cube(self.bm, size=1.0, matrix=m)
        if bevel > 0:
            edges = list({e for v in geom["verts"] for e in v.link_edges})
            bmesh.ops.bevel(self.bm, geom=edges, offset=bevel, segments=2, affect="EDGES", profile=0.5)
        self._tag(before, color)

    def cyl(self, center, r, length, axis, color, seg=12, r2=None, rot=None):
        before = len(self.bm.faces)
        align = {"X": Matrix.Rotation(math.radians(90), 4, "Y"), "Y": Matrix.Rotation(math.radians(-90), 4, "X"),
                 "Z": Matrix.Identity(4)}[axis]
        m = Matrix.Translation(center) @ (rot.to_4x4() if rot is not None else Matrix.Identity(4)) @ align
        bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r,
                              radius2=r if r2 is None else r2, depth=length, matrix=m)
        self._tag(before, color)

    def hull(self, points, color):
        before = len(self.bm.faces)
        tmp = bmesh.new()
        for p in points:
            tmp.verts.new(p)
        bmesh.ops.convex_hull(tmp, input=tmp.verts[:])
        for v in [v for v in tmp.verts if not v.link_faces]:
            tmp.verts.remove(v)
        me = bpy.data.meshes.new("tmp")
        tmp.to_mesh(me)
        tmp.free()
        self.bm.from_mesh(me)
        bpy.data.meshes.remove(me)
        self._tag(before, color)

    def berm(self, x0, x1, y0, y1, h, color, rough=0.25, seed=0, steps=10):
        """Erdwall: laengs Y, Querschnitt Trapez mit verbeulter Oberseite."""
        before = len(self.bm.faces)
        verts = []
        for i in range(steps + 1):
            y = y0 + (y1 - y0) * i / steps
            row = []
            w = (x1 - x0)
            for j, (fx, fz) in enumerate(((0.0, 0.0), (0.3, 0.85), (0.5, 1.0), (0.7, 0.85), (1.0, 0.0))):
                n = noise.noise(Vector((y * 0.7 + seed, fx * 2, 0.3))) * rough
                z = max(h * fz * (1 + n) if fz > 0 else 0.0, 0.0)
                row.append(self.bm.verts.new((x0 + w * fx, y, z)))
            verts.append(row)
        for i in range(steps):
            for j in range(4):
                self.bm.faces.new((verts[i][j], verts[i][j + 1], verts[i + 1][j + 1], verts[i + 1][j]))
        for row in (verts[0], verts[-1]):
            self.bm.faces.new(row)
        self._tag(before, color)

    def blob(self, center, radius, color, seed, squash=1.0, rough=0.25, subdiv=2):
        before = len(self.bm.faces)
        geom = bmesh.ops.create_icosphere(self.bm, subdivisions=subdiv, radius=radius, matrix=Matrix.Translation(center))
        off = Vector((seed * 3.1, seed * 1.7, seed * 0.9))
        for v in geom["verts"]:
            d = v.co - Vector(center)
            v.co = Vector(center) + d * (1 + rough * noise.noise(d * (1.5 / radius) + off))
            v.co.z = center[2] + (v.co.z - center[2]) * squash
        self._tag(before, color)

    def sandbag(self, center, yaw, color):
        self.box(center, (0.55, 0.32, 0.14), color, mk.rot("Z", yaw), bevel=0.05)

    def sandbag_wall(self, x, y0, y1, rows, front_yaw=0.0, z0=0.0):
        """Sandsackwand laengs Y bei x, versetzt geschichtet."""
        n = max(int(abs(y1 - y0) / 0.53), 1)
        for r in range(rows):
            off = 0.26 if r % 2 else 0.0
            for k in range(n - (1 if r % 2 else 0)):
                y = min(y0, y1) + 0.27 + k * 0.53 + off
                self.sandbag((x, y, z0 + 0.07 + r * 0.135), 90 + front_yaw + self.rnd.uniform(-4, 4),
                             SAND[(k + r) % 3])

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
        mat = bpy.data.materials.new("Prop")
        mat.use_nodes = True
        vc = mat.node_tree.nodes.new("ShaderNodeVertexColor")
        vc.layer_name = "Col"
        mat.node_tree.links.new(vc.outputs["Color"], mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"])
        me.materials.append(mat)
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        mk.project_uv0(bm, bm.loops.layers.uv.new("UVMap"))
        bm.to_mesh(me)
        bm.free()
        return ob


# ================================================================== Bauformen

def trench(p, hx, hy, h):
    # Grabensohle dunkel, Laufroste, Verschalung, Brustwehr vorn mit Sandsaecken, Rueckenwehr
    p.box((0, 0, 0.02), (hx * 0.9, hy * 2, 0.04), DARK)
    for k in range(int(hy * 2 / 1.2)):
        p.box((0, -hy + 0.6 + k * 1.2, 0.06), (hx * 0.6, 1.0, 0.04), WOOD2)
    for s in (-1, 1):
        for k in range(int(hy * 2 / 1.5) + 1):
            p.cyl((s * hx * 0.47, -hy + k * 1.5, 0.3), 0.06, 0.6, "Z", WOOD, 6)
        p.box((s * hx * 0.48, 0, 0.25), (0.05, hy * 2, 0.45), WOOD2)
    p.berm(hx * 0.5, hx + 0.6, -hy, hy, h + 0.45, EARTH, seed=1)
    p.sandbag_wall(hx * 0.62, -hy + 0.1, hy - 0.1, 2, z0=h + 0.25)
    p.berm(-hx - 0.4, -hx * 0.5, -hy, hy, h + 0.15, EARTH2, seed=2)


def foxhole(p, hx, hy, h):
    p.cyl((0, 0, 0.02), min(hx, hy) * 0.8, 0.04, "Z", DARK, 16)
    p.berm(hx * 0.6, hx + 0.6, -hy - 0.3, hy + 0.3, h + 0.35, EARTH, seed=3, steps=6)
    p.sandbag_wall(hx * 0.75, -hy + 0.1, hy - 0.1, 2, z0=h + 0.15)
    for s in (-1, 1):
        p.berm(-hx * 0.4, hx * 0.6, s * hy if s > 0 else -hy - 0.5, hy + 0.5 if s > 0 else -hy, h * 0.8, EARTH2,
               seed=4 + s, steps=4)


def mg_nest(p, hx, hy, h):
    p.box((0, 0, 0.02), (hx * 1.6, hy * 1.6, 0.04), DARK)
    rows = max(int(h / 0.135), 3)
    p.sandbag_wall(hx - 0.2, -hy + 0.1, hy - 0.1, rows)
    for s in (-1, 1):
        n = int(hx * 1.4 / 0.53)
        for r in range(rows - 1):
            for k in range(n):
                p.sandbag((hx - 0.55 - k * 0.53 - (0.26 if r % 2 else 0), s * (hy - 0.2), 0.07 + r * 0.135), 0,
                          SAND[(k + r) % 3])
    # MG auf Dreibein hinter der Bruestung (Dekor)
    p.box((hx - 0.5, 0, h - 0.05), (0.7, 0.12, 0.12), STEEL)
    p.cyl((hx - 0.0, 0, h - 0.05), 0.025, 0.6, "X", STEEL, 8)
    for a in (0, 120, 240):
        p.cyl((hx - 0.7 + 0.15 * math.cos(math.radians(a)), 0.15 * math.sin(math.radians(a)), (h - 0.1) * 0.5),
              0.02, h, "Z", STEEL, 6, rot=mk.rot("X", 15) @ mk.rot("Z", a))


def sandbag(p, hx, hy, h):
    rows = max(int(h / 0.135), 3)
    p.sandbag_wall(hx * 0.3, -hy + 0.1, hy - 0.1, rows)
    p.sandbag_wall(hx * 0.3 - 0.36, -hy + 0.4, hy - 0.4, rows - 2)
    for s in (-1, 1):
        for r in range(rows - 1):
            for k in range(2):
                p.sandbag((hx * 0.3 - 0.6 - k * 0.53, s * (hy - 0.2), 0.07 + r * 0.135), 0, SAND[(k + r) % 3])


def bunker(p, hx, hy, h):
    # Betonkoerper mit Fasen, Scharte vorn, Eingang hinten, Erdabdeckung an Seiten und Dach
    p.box((0, 0, h * 0.5), (hx * 2, hy * 2, h), CONCRETE, bevel=0.08)
    p.box((hx + 0.005, 0, h * 0.55), (0.04, hy * 1.2, h * 0.2), DARK)
    p.box((hx + 0.15, 0, h * 0.47), (0.3, hy * 1.4, 0.06), CONCRETE2)
    p.box((-hx - 0.005, 0, 0.95), (0.04, 1.0, 1.8), DARK)
    p.box((-hx - 0.6, 0, 0.02), (1.2, 1.4, 0.04), CONCRETE2)
    for s in (-1, 1):
        p.berm(-hx + 0.4, hx, s * (hy - 0.2) if s > 0 else -hy - 1.4, hy + 1.4 if s > 0 else -(hy - 0.2), h * 0.85,
               EARTH, seed=5 + s, steps=6)
    p.blob((0, 0, h + 0.05), max(hx, hy) * 0.95, GRASS[0], 7, squash=0.22, rough=0.15, subdiv=3)
    p.box((hx * 0.3, hy * 0.5, h + 0.25), (0.25, 0.25, 0.25), STEEL)       # Periskop
    for k in range(3):
        p.cyl((-hx * 0.4 + k * 0.4, -hy * 0.5, h + 0.2), 0.08, 0.3, "Z", STEEL, 8)   # Lueftung


def dugout(p, hx, hy, h, cave=False):
    body = STONE[1] if cave else EARTH
    p.blob((0.1, 0, h * 0.35), max(hx, hy) * 1.05, body, 11 if cave else 12, squash=(h / max(hx, hy)) * 0.75, rough=0.3,
           subdiv=3)
    if not cave:
        p.blob((0.2, 0, h * 0.62), max(hx, hy) * 0.8, GRASS[1], 13, squash=0.35, rough=0.2, subdiv=3)
    # Eingang hinten: Rahmen aus Rundhoelzern bzw. Felsoeffnung
    ex = -max(hx, hy) * 0.95
    p.box((ex, 0, 0.75), (0.25, 1.1, 1.5), DARK)
    if not cave:
        for s in (-1, 1):
            p.cyl((ex - 0.05, s * 0.6, 0.8), 0.09, 1.6, "Z", WOOD, 8)
        p.cyl((ex - 0.05, 0, 1.62), 0.1, 1.5, "Y", WOOD, 8)
        for k in range(4):
            p.cyl((ex + 0.1 + k * 0.22, 0, 1.75), 0.09, 1.6, "Y", WOOD2, 8)
    p.box((ex - 0.8, 0, 0.02), (1.5, 1.2, 0.04), DARK)


def vehicle_pit(p, hx, hy, h):
    p.box((0, 0, 0.02), (hx * 1.8, hy * 1.6, 0.04), DARK)
    p.berm(hx - 0.3, hx + 1.3, -hy - 1.0, hy + 1.0, h, EARTH, seed=21)
    for s in (-1, 1):
        y0, y1 = (hy - 0.2, hy + 1.3) if s > 0 else (-hy - 1.3, -hy + 0.2)
        p.hull([(x, y, z) for x in (-hx + 0.5, hx) for y in (y0, y1) for z in (0.0,)] +
               [(x, y0 + (y1 - y0) * 0.5, h * f) for x, f in ((-hx + 0.8, 0.5), (hx - 0.3, 0.95))], EARTH2)
    for k in range(3):
        p.cyl((hx - 0.2, -hy * 0.5 + k * hy * 0.5, h + 0.05), 0.12, 0.8, "X", WOOD, 8)   # Stuetzhoelzer


def tank_trap(p, hx, hy, h):
    n = max(int(hy * 2 / 1.7), 2)
    for k in range(n):
        y = -hy + 0.85 + k * (hy * 2 - 1.7) / max(n - 1, 1)
        yaw = p.rnd.uniform(0, 60)
        for a, b in ((0, 45), (90, 45), (45, -45)):
            r = mk.rot("Z", yaw + a) @ mk.rot("X", b)
            p.box((p.rnd.uniform(-0.1, 0.1), y, h * 0.48), (0.12, 0.1, h * 1.35), RUST if k % 2 else STEEL, rot=r)


def wire(p, hx, hy, h):
    # Stacheldrahtrolle: zwei unten, eine oben, aus Ringen (Torus-aehnlich ueber Zylindermaentel)
    r = h * 0.32
    for (dx, z) in ((-r * 0.95, r), (r * 0.95, r), (0.0, r * 2.6)):
        k = 0
        y = -hy
        while y < hy:
            p.cyl((dx, y, z), r, 0.012, "Y", STEEL, 14, rot=mk.rot("X", 12))
            p.cyl((dx, y + 0.06, z), r * 0.985, 0.012, "Y", STEEL, 14, rot=mk.rot("X", -12))
            y += 0.25
            k += 1
    for k in range(int(hy * 2 / 2.5) + 1):
        y = -hy + k * 2.5
        for dx in (-r * 1.9, r * 1.9):
            p.box((dx, y, h * 0.55), (0.04, 0.04, h * 1.1), STEEL)


def barricade(p, hx, hy, h):
    rnd = p.rnd
    for k in range(10):
        y = rnd.uniform(-hy + 0.4, hy - 0.4)
        p.box((rnd.uniform(-hx * 0.5, hx * 0.5), y, rnd.uniform(0.25, h * 0.6)), (rnd.uniform(0.5, 1.0), rnd.uniform(0.4, 0.9),
              rnd.uniform(0.3, 0.6)), [WOOD, WOOD2, STEEL, RUST][k % 4], rot=mk.rot("Z", rnd.uniform(-40, 40)) @ mk.rot("X", rnd.uniform(-15, 15)))
    for k in range(4):
        p.cyl((rnd.uniform(-hx * 0.4, hx * 0.4), -hy + 0.6 + k * hy * 0.5, 0.2), 0.35, 0.25, "Z", STEEL, 16)
        p.cyl((0, rnd.uniform(-hy + 0.5, hy - 0.5), h * 0.8), 0.1, hy * 1.2, "Y", WOOD, 8, rot=mk.rot("Z", rnd.uniform(-25, 25)))
    p.sandbag_wall(hx * 0.6, -hy * 0.6, hy * 0.6, 3)


def checkpoint(p, hx, hy, h):
    for s in (-1, 1):
        p.box((0, s * (hy - 0.3), 0.6), (0.6, 0.6, 1.2), CONCRETE, bevel=0.04)
    # Schlagbaum von Pfosten zu Pfosten, rot-weiss
    span = (hy - 0.3) * 2
    p.cyl((0, 0, 1.05), 0.05, span, "Y", WHITE, 10)
    for k in range(5):
        p.cyl((0, -span * 0.5 + span * (k * 2 + 1) / 10, 1.05), 0.055, span / 10, "Y", RED, 10)
    p.box((-hx * 0.6, hy * 0.5, 0.05), (0.8, 1.2, 0.1), CONCRETE2)
    p.sandbag_wall(hx * 0.5, hy * 0.2, hy - 0.8, 6)


def fence(p, hx, hy, h):
    n = int(hy * 2 / 2.5) + 1
    for k in range(n):
        y = -hy + k * (hy * 2) / max(n - 1, 1)
        p.cyl((0, y, h * 0.5), 0.05, h, "Z", WOOD, 6)
    for z in (h * 0.3, h * 0.6, h * 0.9):
        p.box((0, 0, z), (0.03, hy * 2, 0.12), WOOD2)


def hedge(p, hx, hy, h):
    n = int(hy * 2 / 1.0)
    for k in range(n):
        y = -hy + 0.5 + k * (hy * 2 - 1.0) / max(n - 1, 1)
        p.blob((p.rnd.uniform(-0.1, 0.1), y, h * 0.5), max(hx, 0.6) * 1.1, GRASS[k % 3], 30 + k, squash=h / (max(hx, 0.6) * 2.2),
               rough=0.3)


def wall(p, hx, hy, h):
    p.box((0, 0, h * 0.5), (hx * 2, hy * 2, h), BRICK if h < 2 else STONE[0], bevel=0.02)
    p.box((0, 0, h + 0.04), (hx * 2 + 0.06, hy * 2, 0.08), CONCRETE2)
    n = int(hy * 2 / 2.5) + 1
    for k in range(n):
        p.box((0, -hy + 0.15 + k * (hy * 2 - 0.3) / max(n - 1, 1), h * 0.5), (hx * 2 + 0.1, 0.3, h + 0.04), CONCRETE2)


def power_pole(p, hx, hy, h):
    p.cyl((0, 0, h * 0.5), 0.13, h, "Z", WOOD, 10, r2=0.1)
    p.box((0, 0, h - 0.5), (0.12, 1.8, 0.12), WOOD2)
    for y in (-0.75, 0.0, 0.75):
        p.cyl((0, y, h - 0.35), 0.04, 0.2, "Z", WHITE, 8)


def pylon(p, hx, hy, h):
    # Gittermast: vier Eckstiele, Querverbaende, Traverse
    legs = [(sx, sy) for sx in (-1, 1) for sy in (-1, 1)]
    for sx, sy in legs:
        a = Vector((sx * hx * 0.9, sy * hy * 0.9, 0))
        b = Vector((sx * 0.6, sy * 0.6, h * 0.85))
        d = b - a
        p.cyl((a + b) * 0.5, 0.08, d.length, "Z", STEEL, 6, rot=d.to_track_quat("Z", "Y").to_matrix())
    for k in range(8):
        t = k / 8
        z = h * 0.85 * t
        half = hx * 0.9 * (1 - t) + 0.6 * t
        for axis in ("X", "Y"):
            for s in (-1, 1):
                c = (0, s * half, z) if axis == "X" else (s * half, 0, z)
                p.box(c, (half * 2, 0.06, 0.06) if axis == "X" else (0.06, half * 2, 0.06), STEEL)
    p.box((0, 0, h * 0.86), (0.4, 6.0, 0.3), STEEL)
    p.box((0, 0, h * 0.95), (0.3, 3.6, 0.25), STEEL)
    p.cyl((0, 0, h * 0.97), 0.25, h * 0.06, "Z", STEEL, 6, r2=0.05)


def rock_pile(p, hx, hy, h):
    for k in range(9):
        r = p.rnd.uniform(0.4, 0.8)
        p.blob((p.rnd.uniform(-hx * 0.6, hx * 0.6), p.rnd.uniform(-hy * 0.6, hy * 0.6), r * 0.6), r, STONE[k % 3], 50 + k,
               squash=0.8, rough=0.35, subdiv=1)


def wood_pile(p, hx, hy, h):
    rows = int(h / 0.3)
    for r in range(rows):
        n = int(hx * 2 / 0.3) - r
        for k in range(max(n, 1)):
            x = -hx + 0.15 + k * 0.3 + r * 0.15
            p.cyl((x, 0, 0.15 + r * 0.27), 0.14, hy * 2 * p.rnd.uniform(0.9, 1.0), "Y", WOOD if (k + r) % 2 else WOOD2, 10)
    for s in (-1, 1):
        for x in (-hx, hx):
            p.cyl((x, s * hy * 0.8, h * 0.5), 0.06, h, "Z", WOOD2, 6)


def wreck(p, hx, hy, h):
    # Ausgebranntes Fahrzeug: Wanne, eingedrueckte Kabine, Achsstuempfe
    p.hull([(sx * hx, sy * hy * 0.95, z) for sx in (-1, 1) for sy in (-1, 1) for z in (0.25, h * 0.45)], RUST)
    p.hull([(x, sy * hy * 0.8, z) for x in (-hx * 0.2, hx * 0.5) for sy in (-1, 1) for z in (h * 0.45, h * 0.75)] +
           [(hx * 0.1, 0, h * 0.9)], DARK)
    for sx in (-1, 1):
        for sy in (-1, 1):
            p.cyl((sx * hx * 0.6, sy * hy * 0.9, 0.3), 0.22, 0.2, "Y", STEEL, 10)
    p.box((hx * 0.85, 0, h * 0.35), (0.3, hy * 1.6, 0.3), RUST, rot=mk.rot("Y", 20))


def bridge(p, hx, hy, h, kind="road"):
    deck = max(h, 0.3)
    p.box((0, 0, -deck * 0.5), (hx * 2, hy * 2, deck), CONCRETE if kind == "road" else WOOD, bevel=0.03)
    if kind == "avlb":
        for s in (-1, 1):
            p.box((0, s * hy * 0.55, 0.05), (hx * 2, hy * 0.8, 0.1), STEEL)
            for k in range(12):
                p.box((-hx + 0.5 + k * (hx * 2 - 1) / 11, s * hy * 0.55, -0.35), (0.08, hy * 0.75, 0.5), STEEL)
        return
    for s in (-1, 1):
        n = int(hx * 2 / 2.0) + 1
        for k in range(n):
            p.box((-hx + k * hx * 2 / max(n - 1, 1), s * (hy - 0.08), 0.5), (0.1, 0.1, 1.0), STEEL if kind == "road" else WOOD)
        p.box((0, s * (hy - 0.08), 1.0), (hx * 2, 0.08, 0.08), STEEL if kind == "road" else WOOD2)
        if kind == "road":
            p.box((0, s * (hy - 0.4), 0.08), (hx * 2, 0.5, 0.16), CONCRETE2)
    if kind == "road":
        for x in (-hx * 0.33, hx * 0.33):
            p.box((x, 0, -deck - 1.5), (0.8, hy * 1.6, 3.0), CONCRETE2)


def container(p, center, yaw, color, length=6.06):
    """ISO-Container 20 Fuss mit Rippen, Tueren und Eckbeschlaegen; center = Mitte der Unterseite."""
    c = Vector(center)
    r = mk.rot("Z", yaw)
    p.box(c + Vector((0, 0, 1.3)), (length, 2.44, 2.59), color, rot=r)
    for k in range(int(length / 0.3)):
        x = -length * 0.5 + 0.15 + k * 0.3
        for s in (-1, 1):
            p.box(c + r @ Vector((x, s * 1.23, 1.3)), (0.08, 0.04, 2.4), color, rot=r)
    p.box(c + r @ Vector((-length * 0.5 - 0.02, 0, 1.3)), (0.04, 2.3, 2.45), DARK, rot=r)
    for sx in (-1, 1):
        for sy in (-1, 1):
            for z in (0.08, 2.52):
                p.box(c + r @ Vector((sx * (length * 0.5 - 0.09), sy * 1.13, z)), (0.18, 0.18, 0.16), STEEL, rot=r)


def depot(p, hx, hy, h):
    """Nachschublager: Container, Kistenpaletten unter Tarnnetz, Faesser, Sandsackschutz."""
    olive = [(0.10, 0.12, 0.07), (0.13, 0.12, 0.08), (0.09, 0.10, 0.08)]
    container(p, (-2.5, -2.0, 0), 0, olive[0])
    container(p, (-2.5, 0.8, 0), 0, olive[1])
    container(p, (-2.5, -0.6, 2.62), 0, olive[2])
    for k in range(4):
        for j in range(2):
            x, y = 1.5 + k * 1.3, -2.6 + j * 1.3
            p.box((x, y, 0.07), (1.2, 1.0, 0.14), WOOD2)
            for t in range(2):
                p.box((x, y, 0.42 + t * 0.55), (1.1, 0.9, 0.55), WOOD if (k + j + t) % 2 else (0.14, 0.12, 0.06), bevel=0.02)
    for k in range(10):
        p.cyl((2.0 + (k % 5) * 0.65, 1.6 + (k // 5) * 0.65, 0.45), 0.29, 0.88, "Z", (0.06, 0.09, 0.05) if k % 3 else RUST, 14)
    # Tarnnetz ueber den Paletten: flacher, verbeulter Koerper auf vier Stangen
    for sx in (1.0, 6.4):
        for sy in (-3.4, 2.6):
            p.cyl((sx, sy, 1.4), 0.04, 2.8, "Z", WOOD2, 6)
    p.blob((3.7, -0.4, 2.7), 4.2, (0.07, 0.09, 0.05), 77, squash=0.08, rough=0.35, subdiv=3)
    p.sandbag_wall(7.3, -3.5, 3.5, 4)


BUILDERS = {
    "DA_Structure_Trench": trench, "DA_Structure_Foxhole": foxhole, "DA_Structure_MGNest": mg_nest,
    "DA_Structure_Sandbag": sandbag, "DA_Structure_Bunker": bunker, "DA_Structure_Dugout": dugout,
    "DA_Structure_Cave": lambda p, hx, hy, h: dugout(p, hx, hy, h, cave=True), "DA_Structure_VehiclePit": vehicle_pit,
    "DA_Structure_TankTrap": tank_trap, "DA_Structure_Wire": wire, "DA_Structure_Barricade": barricade,
    "DA_Terrain_Checkpoint": checkpoint, "DA_Terrain_Fence": fence, "DA_Terrain_Hedge": hedge,
    "DA_Terrain_WallLow": wall, "DA_Terrain_WallHigh": wall, "DA_Terrain_PowerPole": power_pole,
    "DA_Terrain_Pylon": pylon, "DA_Terrain_RockPile": rock_pile, "DA_Terrain_WoodPile": wood_pile,
    "DA_Terrain_Wreck": wreck, "DA_Terrain_Bridge": bridge,
    "DA_Terrain_Footbridge": lambda p, hx, hy, h: bridge(p, hx, hy, h, "foot"),
    "DA_Terrain_BridgeAVLB": lambda p, hx, hy, h: bridge(p, hx, hy, h, "avlb"),
    # Nachschublager (Darstellungssatz MilSim.Visual.Depot, kein Bauwerk)
    "Depot": depot,
}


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
    mk.log("{}: {} Dreiecke, {:.1f} x {:.1f} x {:.1f} m".format(ob.name, len(ob.data.polygons), hi.x - lo.x, hi.y - lo.y,
                                                              hi.z - lo.z))


def main():
    mk.set_log_name("Bauwerke")
    only = mk.arg("--only", "")
    built = []
    for sid in ([only] if only else list(BUILDERS)):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        r = ROWS.get(sid, {"half_x_m": 7.5, "half_y_m": 4.0, "height_m": 5.2})
        p = Prop(seed=len(sid))
        BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
        ob = p.to_object("SM_" + sid.replace("DA_", ""))
        export(ob)
        built.append(sid)
    if not mk.flag("--no-preview") and not only:
        # Tafel: alle Feldbefestigungen nebeneinander
        bpy.ops.wm.read_factory_settings(use_empty=True)
        x = 0.0
        objs = []
        for sid in built[:11]:
            r = ROWS[sid]
            p = Prop(seed=len(sid))
            BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
            ob = p.to_object(sid)
            ob.rotation_euler = (0, 0, math.radians(90))
            ob.location = (0, x, 0)
            x -= float(r["half_x_m"]) * 2 + 4.0
            objs.append(ob)
        mk.previews(objs[0], "Bauwerke", (0, x * 0.5, 0.5), abs(x) * 0.7,
                    {"tafel": ((14, x * 0.5 + 6, 9), (0, x * 0.5, 0.3), 24)})


if __name__ == "__main__":
    main()
