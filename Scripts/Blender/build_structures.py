"""Kapitel FM: Modelle fuer Feldbefestigungen und Gelaendeobjekte (Graben, Schuetzenloch, MG-Nest, Sandsaecke,
Bunker, Unterstand, Hoehle, Fahrzeugdeckung, Panzersperre, Draht, Barrikade, Kontrollpunkt, Zaun, Hecke, Mauern,
Masten, Stein- und Holzstapel, Wrack, Bruecken).

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_structures.py -- [--only DA_Structure_Bunker] [--no-preview]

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

    def berm(self, x0, x1, y0, y1, h, color, rough=0.25, seed=0, steps=10, fade_ends=0.0):
        """Erdwall: laengs Y, Querschnitt Trapez mit verbeulter Oberseite. fade_ends (m): die Beulen laufen zu den Enden
        hin aus - aneinandergesetzte Abschnitte (Graben, FW-M1) haben dort dieselbe Hoehe und keine Stufe."""
        before = len(self.bm.faces)
        verts = []
        for i in range(steps + 1):
            y = y0 + (y1 - y0) * i / steps
            row = []
            w = (x1 - x0)
            for j, (fx, fz) in enumerate(((0.0, 0.0), (0.3, 0.85), (0.5, 1.0), (0.7, 0.85), (1.0, 0.0))):
                n = noise.noise(Vector((y * 0.7 + seed, fx * 2, 0.3))) * rough
                if fade_ends > 0:
                    n *= min(1.0, min(y - y0, y1 - y) / fade_ends)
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

    def beam(self, a, b, w, color, d=None):
        """Balken von a nach b (Querschnitt w x d)."""
        a, b = Vector(a), Vector(b)
        along = b - a
        r = along.to_track_quat("X", "Z").to_matrix()
        self.box((a + b) * 0.5, (along.length, w, d if d is not None else w), color, rot=r)

    def cut_middle(self, g):
        """Kapitel BR (eingestuerzt): alles mit |x| < g entfernen. Die Farben wandern als Flaechenwert mit, weil das
        Schneiden Flaechen teilt und loescht."""
        palette = []
        for c in self.colors:
            if c not in palette:
                palette.append(c)
        bm = self.bm
        lay = bm.faces.layers.int.new("ci")
        for f, c in zip(bm.faces, self.colors):
            f[lay] = palette.index(c)
        merged = bmesh.new()
        for sign in (-1.0, 1.0):
            part = bm.copy()
            geom = part.verts[:] + part.edges[:] + part.faces[:]
            # behalten: sign * x > g (die negative Seite der Ebene faellt weg)
            bmesh.ops.bisect_plane(part, geom=geom, plane_co=(sign * g, 0.0, 0.0), plane_no=(sign, 0.0, 0.0), clear_inner=True)
            me = bpy.data.meshes.new("cut")
            part.to_mesh(me)
            part.free()
            merged.from_mesh(me)
            bpy.data.meshes.remove(me)
        bm.free()
        lay = merged.faces.layers.int.get("ci")
        self.colors = [palette[f[lay]] for f in merged.faces]
        self.bm = merged

    def carve(self, x0, x1, y0, y1, z0, z1):
        """K7-5: Quader [x0,x1]x[y0,y1]x[z0,z1] herausschneiden - erst an den sechs Ebenen teilen, dann alle Flaechen mit
        Mittelpunkt im Quader loeschen. Die Farben wandern als Flaechenwert mit."""
        palette = []
        for c in self.colors:
            if c not in palette:
                palette.append(c)
        bm = self.bm
        lay = bm.faces.layers.int.new("ci")
        for f, c in zip(bm.faces, self.colors):
            f[lay] = palette.index(c)
        for co, no in (((x0, 0, 0), (1, 0, 0)), ((x1, 0, 0), (1, 0, 0)), ((0, y0, 0), (0, 1, 0)), ((0, y1, 0), (0, 1, 0)),
                       ((0, 0, z0), (0, 0, 1)), ((0, 0, z1), (0, 0, 1))):
            geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
            bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no)
        dead = []
        for f in bm.faces:
            c = f.calc_center_median()
            if x0 < c.x < x1 and y0 < c.y < y1 and z0 < c.z < z1:
                dead.append(f)
        bmesh.ops.delete(bm, geom=dead, context="FACES")
        # Netz verdichten (ueber ein Mesh): sonst belegt bmesh geloeschte Plaetze neu, und spaeter angefuegte Teile
        # stuenden nicht am Ende der Flaechenliste - ihre Farben verrutschten
        me = bpy.data.meshes.new("carve")
        bm.to_mesh(me)
        bm.free()
        bm = bmesh.new()
        bm.from_mesh(me)
        bpy.data.meshes.remove(me)
        lay = bm.faces.layers.int.get("ci")
        self.colors = [palette[f[lay]] for f in bm.faces]
        bm.faces.layers.int.remove(lay)
        self.bm = bm

    def cut_above(self, z):
        """FW-M5 (Schnittansicht): alles oberhalb z entfernen, die Schnittkanten mit Deckeln schliessen. Jeder Deckel
        bekommt die Farbe einer angrenzenden Flaeche (Wand bleibt Holz/Beton, Erde bleibt Erde)."""
        palette = []
        for c in self.colors:
            if c not in palette:
                palette.append(c)
        bm = self.bm
        lay = bm.faces.layers.int.new("ci")
        for f, c in zip(bm.faces, self.colors):
            f[lay] = palette.index(c) + 1          # 0 = neu (Deckel)
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        res = bmesh.ops.bisect_plane(bm, geom=geom, plane_co=(0.0, 0.0, z), plane_no=(0.0, 0.0, 1.0), clear_outer=True)
        edges = [e for e in res["geom_cut"] if isinstance(e, bmesh.types.BMEdge) and e.is_valid and e.is_boundary]
        if edges:
            try:
                bmesh.ops.holes_fill(bm, edges=edges, sides=0)
            except Exception as ex:   # noqa: BLE001 - Deckel sind Zierde
                mk.log("Deckel nicht geschlossen: {}".format(ex))
        for f in bm.faces:
            if f[lay] == 0:
                c = 0
                for e in f.edges:
                    for lf in e.link_faces:
                        if lf is not f and lf[lay] > 0:
                            c = lf[lay]
                            break
                    if c:
                        break
                f[lay] = c if c else 1
        self.colors = [palette[f[lay] - 1] for f in bm.faces]

    def to_object(self, name):
        me = bpy.data.meshes.new(name)
        bmesh.ops.recalc_face_normals(self.bm, faces=self.bm.faces[:])
        self.bm.to_mesh(me)
        self.bm.free()
        if "ci" in me.attributes:
            me.attributes.remove(me.attributes["ci"])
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


# ------------------------------------------------------------------ Kapitel BR: Brueckenarten
# Konvention wie bisher: z = 0 ist die Fahrbahn (Ursprung = Boden des Bauwerks), Querung entlang X. Pfeiler stehen bei
# x = +-hx/3 (drei Felder) und reichen bis PIER_DEPTH unter die Fahrbahn - das Gelaende verdeckt, was im Boden steckt.
ASPHALT = (0.06, 0.06, 0.06)
PIER_DEPTH = 9.0


def railing(p, hx, y, h, color, every=2.0, z0=0.0, rails=2):
    n = max(int(hx * 2 / every), 1)
    for k in range(n + 1):
        p.box((-hx + k * hx * 2 / n, y, z0 + h * 0.5), (0.1, 0.1, h), color)
    for r in range(rails):
        p.box((0, y, z0 + h * (1.0 - r * 0.5)), (hx * 2, 0.07, 0.07), color)


def abutments(p, hx, hy, color, depth=4.0):
    """Widerlager mit Fluegelwaenden an beiden Enden (liegen ueber dem Ufer)."""
    for sx in (-1, 1):
        p.box((sx * (hx - 0.4), 0, -depth * 0.5 - 0.3), (1.6, hy * 2 + 0.6, depth), color)
        for s in (-1, 1):
            p.box((sx * (hx + 1.2), s * (hy + 0.15), -depth * 0.5 + 0.4), (3.2, 0.4, depth), color)


def bridge_field(p, hx, hy, h):
    """Feldwegbruecke: Holz - Bohlenbelag auf Rundholztraegern, Pfahljoche, Radabweiser, Holzgelaender."""
    n = int(hx * 2 / 0.25)
    for k in range(n):
        p.box((-hx + 0.125 + k * 0.25, 0, -0.06), (0.235, hy * 2, 0.12), WOOD if k % 3 else WOOD2)
    for y in (-hy * 0.75, -hy * 0.25, hy * 0.25, hy * 0.75):
        p.cyl((0, y, -0.32), 0.2, hx * 2, "X", WOOD2, 10)
    for s in (-1, 1):
        p.box((0, s * (hy - 0.35), 0.1), (hx * 2, 0.2, 0.2), WOOD2)     # Radabweiser
        railing(p, hx, s * (hy - 0.06), 1.0, WOOD, every=2.0)
    for x in (-hx / 3, hx / 3):
        p.box((x, 0, -0.62), (0.32, hy * 2 + 0.4, 0.3), WOOD)          # Holm
        for y in (-hy * 0.8, 0.0, hy * 0.8):
            p.cyl((x, y, -0.8 - PIER_DEPTH * 0.3), 0.17, PIER_DEPTH * 0.6, "Z", WOOD2, 8)
        for s in (-1, 1):
            p.beam((x, -hy * 0.8, -0.9 - (1 + s) * 1.2), (x, hy * 0.8, -0.9 - (1 - s) * 1.2), 0.12, WOOD2)
    abutments(p, hx, hy, STONE[1], depth=3.0)


def bridge_beam(p, hx, hy, h, lamps=False):
    """Balkenbruecke aus Beton: Platte auf Laengstraegern, Kappen mit Gehweg, Stahlgelaender, Wandpfeiler mit runden
    Koepfen bis zur Sohle, Widerlager. lamps: Leuchten (lange Strassenbruecke)."""
    deck = 0.6
    p.box((0, 0, -deck * 0.5), (hx * 2, hy * 2, deck), CONCRETE, bevel=0.03)
    p.box((0, 0, 0.012), (hx * 2, hy * 2 - 1.8, 0.025), ASPHALT)
    for s in (-1, 1):
        p.box((0, s * (hy - 0.45), 0.12), (hx * 2, 0.9, 0.24), CONCRETE2)
        p.box((0, s * (hy + 0.06), -0.25), (hx * 2, 0.16, 0.6), CONCRETE)   # Gesims
        railing(p, hx, s * (hy - 0.08), 1.1, STEEL, every=2.0, z0=0.24, rails=3)
    girders = 4 if hy > 3.5 else 3
    for k in range(girders):
        y = -hy * 0.7 + k * hy * 1.4 / (girders - 1)
        p.box((0, y, -deck - 0.55), (hx * 2, 0.5, 1.1), CONCRETE2)
    for x in (-hx / 3, hx / 3):
        top = -deck - 1.1
        p.box((x, 0, top - 0.45), (1.6, hy * 2 - 0.4, 0.9), CONCRETE)      # Pfeilerkopf
        p.box((x, 0, top - 0.9 - PIER_DEPTH * 0.5), (1.2, hy * 1.2, PIER_DEPTH), CONCRETE2)
        for s in (-1, 1):
            p.cyl((x, s * hy * 0.6, top - 0.9 - PIER_DEPTH * 0.5), 0.6, PIER_DEPTH, "Z", CONCRETE2, 16)
    abutments(p, hx, hy, CONCRETE2)
    if lamps:
        k = 0
        x = -hx + 6.0
        while x < hx - 4.0:
            s = 1 if k % 2 else -1
            p.cyl((x, s * (hy - 0.3), 0.24 + 4.0), 0.08, 8.0, "Z", STEEL, 8)
            p.beam((x, s * (hy - 0.3), 8.2), (x, s * (hy - 2.0), 8.4), 0.08, STEEL)
            p.box((x, s * (hy - 2.1), 8.3), (0.6, 0.3, 0.15), WHITE)
            x += 12.0
            k += 1


def bridge_truss(p, hx, hy, h):
    """Strombruecke: drei Stahlfachwerkfelder (Strebenfachwerk mit Pfosten, oben Querriegel und Windverband) auf
    massiven Strompfeilern mit Vorkoepfen."""
    deck = 0.5
    p.box((0, 0, -deck * 0.5), (hx * 2, hy * 2 - 0.6, deck), CONCRETE)
    p.box((0, 0, 0.012), (hx * 2, hy * 2 - 2.4, 0.025), ASPHALT)
    for s in (-1, 1):
        p.box((0, s * (hy - 0.9), 0.12), (hx * 2, 0.9, 0.24), CONCRETE2)
        railing(p, hx, s * (hy - 1.35), 1.0, STEEL, every=2.5, z0=0.24)
    H = 7.0
    spans = [(-hx, -hx / 3), (-hx / 3, hx / 3), (hx / 3, hx)]
    for x0, x1 in spans:
        x0 += 0.4
        x1 -= 0.4
        panels = max(int(round((x1 - x0) / 5.0)), 2)
        dx = (x1 - x0) / panels
        for s in (-1, 1):
            y = s * (hy - 0.25)
            p.box(((x0 + x1) * 0.5, y, -0.2), (x1 - x0, 0.45, 0.6), STEEL)          # Untergurt
            p.box(((x0 + x1) * 0.5, y, H), (x1 - x0 - dx, 0.45, 0.45), STEEL)       # Obergurt
            p.beam((x0, y, 0.0), (x0 + dx * 0.5, y, H), 0.4, STEEL)                 # Endstreben
            p.beam((x1, y, 0.0), (x1 - dx * 0.5, y, H), 0.4, STEEL)
            for k in range(panels):
                a = x0 + k * dx
                top = a + dx * 0.5
                if 0 < k:
                    p.beam((a, y, 0.0), (top, y, H), 0.25, STEEL)                    # Strebe
                if k < panels - 1:
                    p.beam((top, y, H), (a + dx, y, 0.0), 0.25, STEEL)
                    p.box((a + dx, y, H * 0.5), (0.22, 0.3, H), STEEL)               # Pfosten
        for k in range(panels):
            top = x0 + dx * (k + 0.5)
            if k < panels - 1:
                p.box((top + dx * 0.5, 0, H + 0.1), (0.3, hy * 2 - 0.5, 0.35), STEEL)  # Querriegel
            if 0 < k < panels - 1:
                p.beam((top, -(hy - 0.25), H + 0.25), (top + dx, hy - 0.25, H + 0.25), 0.12, STEEL)  # Windverband
                p.beam((top, hy - 0.25, H + 0.25), (top + dx, -(hy - 0.25), H + 0.25), 0.12, STEEL)
        for k in range(panels + 1):
            p.box((x0 + k * dx, 0, -0.65), (0.4, hy * 2 - 0.4, 0.5), STEEL)        # Quertraeger
    for x in (-hx / 3, hx / 3):
        depth = PIER_DEPTH + 2.0
        p.box((x, 0, -1.0 - depth * 0.5), (2.6, hy * 2, depth), STONE[0])
        for s in (-1, 1):
            p.hull([(x + sx * 1.3, s * hy, z) for sx in (-1, 1) for z in (-1.0, -1.0 - depth)] +
                   [(x, s * (hy + 2.2), z) for z in (-1.0, -1.0 - depth)], STONE[2])   # Vorkopf
        p.box((x, 0, -0.95), (3.0, hy * 2 + 0.4, 0.3), CONCRETE2)                     # Auflagerbank
    abutments(p, hx, hy, STONE[0], depth=5.0)


def collapsed(builder, deck_color):
    """Eingestuerzte Bruecke: das Mittelfeld fehlt, die Bruchenden haengen ins Wasser, Truemmer auf der Sohle."""
    def build(p, hx, hy, h):
        builder(p, hx, hy, h)
        g = hx / 3 - 0.8
        p.cut_middle(g)
        drop = 4.0
        length = g * 0.75
        a = math.degrees(math.asin(min(drop / length, 0.85)))
        for sign in (-1, 1):
            # Bruchstueck: haengt von der Kante bei sign*g schraeg nach unten zur Mitte hin
            d = Vector((-sign * math.cos(math.radians(a)), 0, -math.sin(math.radians(a))))
            c = Vector((sign * g, 0, -0.3)) + d * (length * 0.5)
            p.box(c, (length, hy * 1.7, 0.5), deck_color, rot=mk.rot("Y", sign * -a))
            for k in range(3):
                y = (k - 1) * hy * 0.6
                p.beam((sign * g, y, -0.2), (sign * g + p.rnd.uniform(-0.4, 0.4), y + p.rnd.uniform(-0.6, 0.6), -0.2 - p.rnd.uniform(0.8, 1.6)),
                       0.04, STEEL)   # Bewehrung bzw. Stahl ragt aus der Bruchkante
        for k in range(10):
            r = p.rnd.uniform(0.5, 1.2)
            p.blob((p.rnd.uniform(-g * 0.6, g * 0.6), p.rnd.uniform(-hy, hy), -drop - 0.3), r,
                   deck_color if k % 2 else CONCRETE2, 90 + k, squash=0.6, rough=0.35, subdiv=1)
        for k in range(4):
            x = p.rnd.uniform(-g * 0.5, g * 0.5)
            p.beam((x, -hy * 0.8, -drop + 0.2), (x + p.rnd.uniform(-3, 3), hy * 0.8, -drop + p.rnd.uniform(-0.5, 1.5)),
                   0.3, STEEL if deck_color != WOOD else WOOD2)
    return build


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


# ---------------------------------------------------------------- Kapitel FW: eingegrabene Graeben (FW-M1)
# Ursprung = Gelaendeoberflaeche in der Mitte; die Grube (halbe Breite PIT) reicht bis -depth. Das Gelaende ueber der
# Grube schneidet die Grabmaske im Spiel aus; Waende, Sohle, Brustwehr (+X, Front) und Rueckenwehr bringt das Modell mit.
TRENCH_PIT = 0.6        # halbe lichte Breite (m), passt zu DigHalfExtent.X der Definition
PLANK = (0.34, 0.25, 0.16)      # Verschalung, heller als WOOD2 (das Innere des tiefen Grabens soll lesbar bleiben)
EARTH_CUT = (0.24, 0.19, 0.13)  # frisch gegrabene Erde (Sohle, Auftritt)


JUNCTION_GAP = 0.68    # halbe Breite der Oeffnung eines Abzweigs (Verbindungsgraben: Grube 0,6 m + Wand)


def trench_dug(depth, opening=0):
    deep = depth >= 1.4

    def spans(a, b, side):
        """Laengsabschnitte [a, b] einer Seite - beim Abzweig (FW-M4) mit Luecke um die Mitte."""
        if side != opening or opening == 0:
            return [(a, b)]
        return [(a, -JUNCTION_GAP), (JUNCTION_GAP, b)]

    def build(p, hx, hy, h):
        w = TRENCH_PIT
        y0, y1 = -hy - 0.05, hy + 0.05          # Abschnitte stossen leicht ueberlappend aneinander
        e0, e1 = -hy - 0.35, hy + 0.35          # Waende und Waelle reichen weiter: schliessen Fugen und Ecken
        p.box((0, 0, -depth + 0.02), (w * 2, e1 - e0, 0.04), EARTH_CUT)
        for k in range(int((y1 - y0) / 1.0)):
            p.box((0, y0 + 0.5 + k * 1.0, -depth + 0.07), (w * 1.2, 0.85, 0.05), WOOD2)       # Laufrost
        for s in (-1, 1):
            for a, b in spans(e0, e1, s):
                p.box((s * (w + 0.03), (a + b) * 0.5, -depth * 0.5 + 0.03), (0.06, b - a, depth + 0.06), PLANK)  # Verschalung
                p.box((s * (w + 0.35), (a + b) * 0.5, -0.25), (0.6, b - a, 0.5), EARTH2)   # Erde hinter der Wand
            for k in range(int((y1 - y0) / 1.5) + 1):
                yk = y0 + k * 1.5
                if s == opening and abs(yk) < JUNCTION_GAP:
                    continue
                p.cyl((s * (w - 0.02), yk, -depth * 0.5 + 0.05), 0.06, depth + 0.1, "Z", WOOD, 6)
            if s == opening:
                for c in (-1, 1):   # Rahmen der Oeffnung
                    p.cyl((s * (w - 0.02), c * JUNCTION_GAP, -depth * 0.5 + 0.05), 0.07, depth + 0.1, "Z", WOOD, 6)
        if deep:
            # Schuetzenauftritt an der Front, Sandsaecke auf der Brustwehr
            for a, b in spans(y0, y1, 1):
                p.box((w - 0.22, (a + b) * 0.5, -depth + 0.3), (0.44, b - a, 0.6), EARTH_CUT)
                p.box((w - 0.22, (a + b) * 0.5, -depth + 0.62), (0.46, b - a, 0.04), PLANK)
        for a, b in spans(e0, e1, 1):
            p.berm(w, hx, a, b, h, EARTH, seed=1, fade_ends=0.8 if opening != 1 else 0.3)        # Brustwehr (Front +X)
            if deep:
                p.sandbag_wall(w + 0.35, max(a, y0) + 0.1, min(b, y1) - 0.1, 2, z0=h * 0.6)
        for a, b in spans(e0, e1, -1):
            p.berm(-hx, -w, a, b, h * 0.6, EARTH2, seed=2, fade_ends=0.8 if opening != -1 else 0.3)  # Rueckenwehr

    return build


def trench_end(depth):
    """FW-M4: Stirnwand am offenen Linienende. Offen nach -Y (zur Linie), Wand bei +Y; Waelle umlaufend.
    K7-5: Unreal spiegelt Y beim Einlesen (rechts- zu linkshaendig) - im Spiel liegt die Wand darum bei -Y; der
    Eingangsgraben dreht das Stueck entsprechend (vorher offen nach aussen: blaues Loch)."""
    def build(p, hx, hy, h):
        w = TRENCH_PIT
        y_wall = 0.36
        a = -hy - 0.35
        p.box((0, (a + y_wall) * 0.5, -depth + 0.02), (w * 2, y_wall - a, 0.04), EARTH_CUT)
        for s in (-1, 1):
            p.box((s * (w + 0.03), (a + y_wall + 0.06) * 0.5, -depth * 0.5 + 0.03), (0.06, y_wall + 0.06 - a, depth + 0.06), PLANK)
            p.box((s * (w + 0.35), (a + y_wall) * 0.5, -0.25), (0.6, y_wall - a, 0.5), EARTH2)
            p.cyl((s * (w - 0.02), y_wall - 0.04, -depth * 0.5 + 0.05), 0.07, depth + 0.1, "Z", WOOD, 6)
        p.box((0, y_wall + 0.03, -depth * 0.5 + 0.03), (w * 2 + 0.12, 0.06, depth + 0.06), PLANK)       # Stirnwand
        p.box((0, y_wall + 0.35, -0.25), (w * 2 + 1.2, 0.6, 0.5), EARTH2)
        p.berm(w, hx, a, y_wall + 0.6, h * 0.85, EARTH, seed=5, steps=6, fade_ends=0.3)
        p.berm(-hx, -w, a, y_wall + 0.6, h * 0.6, EARTH2, seed=6, steps=6, fade_ends=0.3)
        p.hull([(x, y_wall + 0.06, 0.0) for x in (-hx, hx)] + [(x, y_wall + 1.1, 0.0) for x in (-hx + 0.3, hx - 0.3)]
               + [(x, y_wall + 0.25, h * 0.6) for x in (-hx + 0.4, hx - 0.4)], EARTH)
        if depth >= 1.4:
            for k in range(3):   # Steigbrett zum Aussteigen
                p.box((0, y_wall - 0.12 - k * 0.0, -depth + 0.35 + k * 0.45), (w * 1.4, 0.18, 0.05), PLANK)

    return build


def trench_connector(depth):
    """FW-M4: Stueck des Verbindungsgrabens (1 m) - Waende genau ueber die Laenge, damit es weder in den Graben noch
    in das Bauwerk ragt; flache Waelle."""
    def build(p, hx, hy, h):
        w = TRENCH_PIT
        e = hy + 0.03
        p.box((0, 0, -depth + 0.02), (w * 2, e * 2, 0.04), EARTH_CUT)
        p.box((0, 0, -depth + 0.07), (w * 1.2, hy * 1.7, 0.05), WOOD2)
        for s in (-1, 1):
            p.box((s * (w + 0.03), 0, -depth * 0.5 + 0.03), (0.06, e * 2, depth + 0.06), PLANK)
            p.box((s * (w + 0.35), 0, -0.25), (0.6, e * 2, 0.5), EARTH2)
        p.berm(w + 0.05, hx - 0.3, -e, e, h * 0.5, EARTH, seed=7, steps=4)
        p.berm(-hx + 0.3, -w - 0.05, -e, e, h * 0.5, EARTH2, seed=8, steps=4)

    return build


def trench_corner(depth):
    def build(p, hx, hy, h):
        # Eckstueck: quadratische Grube, offen nach +-Y (dort schliessen die Abschnitte an), Waende vorn und hinten
        w = TRENCH_PIT
        p.box((0, 0, -depth + 0.02), (w * 2 + 0.4, hy * 2 + 0.6, 0.04), EARTH_CUT)
        p.box((0, 0, -depth + 0.07), (w * 1.4, hy * 1.6, 0.05), PLANK)
        for s in (-1, 1):
            p.box((s * (w + 0.03), 0, -depth * 0.5 + 0.03), (0.06, hy * 2 + 0.7, depth + 0.06), PLANK)
            p.box((s * (w + 0.35), 0, -0.25), (0.6, hy * 2 + 0.7, 0.5), EARTH2)
            for c in (-1, 1):
                p.cyl((s * (w - 0.02), c * (hy - 0.05), -depth * 0.5 + 0.05), 0.07, depth + 0.1, "Z", WOOD, 6)
        p.berm(w, hx, -hy - 0.35, hy + 0.35, h, EARTH, seed=3, steps=6, fade_ends=0.5)
        p.berm(-hx, -w, -hy - 0.35, hy + 0.35, h * 0.6, EARTH2, seed=4, steps=6, fade_ends=0.5)

    return build


# ---------------------------------------------------------------- Kapitel FW: Bunker und Kampfstaende (FW-M3)
# Holz: Rundholzwaende und Balkendecke unter Erdabdeckung; Beton: Betonkoerper mit abgestuften Scharten, Splitterschutz-
# wand am Eingang, Erdanschuettung an den Seiten. +X = Feindseite (Scharten), -X = Eingang.
FP_DEPTH = 0.8          # Kampfstaende: Sohle 0,8 m unter Gelaende (DigDepth der Definition), Grube = Innenraum
FP_WALL = 0.32          # Wandstaerke; die Grube (Definition DigHalfExtent) endet 0,3 m innerhalb der Aussenkante
LOG_R = 0.11


def log_stack(p, a, b, z0, z1, axis, r=LOG_R):
    """Rundholzwand: liegende Staemme von z0 bis z1 entlang axis ("X"/"Y") zwischen a und b (Mitte, Laenge)."""
    k = 0
    z = z0 + r
    while z <= z1 - r * 0.5:
        p.cyl((a[0], a[1], z), r, b, axis, WOOD if k % 2 else WOOD2, 8)
        z += r * 1.9
        k += 1


def earth_cover(p, bx, by, z, top, seed):
    """Erdabdeckung ueber der Decke (abgeflachte Kuppel) und Grasnarbe."""
    r = max(bx, by) * 1.02
    p.blob((-0.1, 0, z), r, EARTH, seed, squash=max(top - z, 0.1) / r, rough=0.18, subdiv=3)
    p.blob((-0.1, 0, z + (top - z) * 0.35), r * 0.8, GRASS[seed % 3], seed + 1, squash=max(top - z, 0.1) * 0.7 / (r * 0.8),
           rough=0.2, subdiv=3)


def fight_pos(kind, concrete):
    emb_w = {"rifle": 1.3, "mg": 1.0, "at": 2.0}[kind]
    emb_z0, emb_z1 = 0.25, (0.6 if kind != "at" else 0.68)

    def build(p, hx, hy, h):
        d = FP_DEPTH
        bx, by = hx - 0.35, hy - 0.15          # Koerper; vorn bleibt Platz fuer die Erdbrustwehr
        ix, iy = bx - FP_WALL, by - FP_WALL    # Innenraum (= Grube)
        roof = 0.78
        # Sohle und Boden - bis unter die Aussenwaende: die Grabmaske schneidet mit weichem Rand etwas ueber die Grube
        # hinaus, sonst saehe man zwischen Boden und Wand durch das Gelaende (K7-5, blauer Streifen)
        p.box((0, 0, -d + 0.02), (ix * 2 + 0.1, iy * 2 + 0.1, 0.04), EARTH_CUT)
        if not concrete:
            for k in range(int(iy * 2 / 0.5)):
                p.box((0, -iy + 0.25 + k * 0.5, -d + 0.07), (ix * 1.7, 0.42, 0.05), PLANK)
        # Waende
        if concrete:
            for sgn in (-1, 1):
                p.box((sgn * (bx - FP_WALL * 0.5), 0, (roof - d) * 0.5), (FP_WALL, by * 2, roof + d), CONCRETE, bevel=0.03)
                p.box((0, sgn * (by - FP_WALL * 0.5), (roof - d) * 0.5), (bx * 2, FP_WALL, roof + d), CONCRETE, bevel=0.03)
            p.box((0, 0, roof + 0.12), (bx * 2 + 0.25, by * 2 + 0.25, 0.24), CONCRETE2, bevel=0.04)   # Deckenplatte
        else:
            for sgn in (-1, 1):
                log_stack(p, (sgn * (bx - LOG_R), 0), by * 2, -d, roof, "Y")
                log_stack(p, (0, sgn * (by - LOG_R)), bx * 2 - LOG_R * 2, -d, roof, "X")
                for c in (-1, 1):
                    p.cyl((sgn * (bx - 0.12), c * (by - 0.12), (roof - d) * 0.5), 0.12, roof + d + 0.1, "Z", WOOD, 8)
            for k in range(int(by * 2 / 0.22)):
                p.cyl((0, -by + 0.11 + k * 0.22, roof + 0.11), 0.11, bx * 2 + 0.3, "X", WOOD2 if k % 2 else WOOD, 8)
        # Scharte vorn (dunkel, aussen und innen); Beton: abgestufte Laibung mit Kragen
        zc, zh = (emb_z0 + emb_z1) * 0.5, emb_z1 - emb_z0
        if concrete:
            p.box((bx + 0.07, 0, emb_z1 + 0.08), (0.14, emb_w + 0.6, 0.12), CONCRETE2)
            p.box((bx + 0.01, 0, zc), (0.04, emb_w + 0.3, zh + 0.14), CONCRETE2)
        p.box((bx + 0.05, 0, zc), (0.06, emb_w, zh), DARK)
        p.box((ix - 0.02, 0, zc), (0.04, emb_w - 0.1, zh - 0.04), DARK)
        # Erde: Brustwehr vor der Scharte (bis knapp darunter), Erdabdeckung auf der Decke
        p.berm(bx - 0.05, hx + 0.25, -by - 0.25, by + 0.25, emb_z0 - 0.02, EARTH, seed=31, steps=6, fade_ends=0.3)
        if not concrete:
            p.sandbag_wall(bx + 0.2, -emb_w * 0.5 - 0.55, -emb_w * 0.5 - 0.02, 3, z0=emb_z0 - 0.05)
            p.sandbag_wall(bx + 0.2, emb_w * 0.5 + 0.02, emb_w * 0.5 + 0.55, 3, z0=emb_z0 - 0.05)
        # Anschuettung an den Seiten und hinten (neben dem Eingang): das Bauwerk steckt in der Erde
        top = roof + (0.22 if concrete else 0.2)
        for sgn in (-1, 1):
            p.hull([(x, sgn * (by + 0.75), 0.0) for x in (-bx - 0.3, bx + 0.2)] + [(x, sgn * by, 0.0) for x in (-bx - 0.3, bx + 0.2)]
                   + [(x, sgn * (by - 0.02), top) for x in (-bx + 0.05, bx - 0.05)], EARTH2)
        for sgn in (-1, 1):   # beidseits des Eingangs (Mitte der Rueckseite, FW-M4: dort endet der Verbindungsgraben)
            y_in, y_out = sgn * 0.5, sgn * (by + 0.3)
            p.hull([(-bx - 0.7, y, 0.0) for y in (y_in, y_out)] + [(-bx, y, 0.0) for y in (y_in, y_out)]
                   + [(-bx + 0.02, y, top) for y in (sgn * 0.45, sgn * (by - 0.05))], EARTH2)
        earth_cover(p, bx, by, top, h + (0.0 if concrete else 0.05), 33 if concrete else 34)
        # Eingang hinten in der Mitte: Tuer zur Sohle mit Rahmen (Beton: Laibung), Stufen
        p.box((-bx - 0.005, 0, (roof - d) * 0.5 - 0.05), (0.04, 0.7, roof + d - 0.2), DARK)
        for c in (-1, 1):
            if concrete:
                p.box((-bx - 0.06, c * 0.42, (roof - d) * 0.5), (0.12, 0.14, roof + d), CONCRETE2)
            else:
                p.cyl((-bx - 0.06, c * 0.42, (roof - d) * 0.5), 0.08, roof + d, "Z", WOOD, 8)
        for k in range(3):
            p.box((-bx - 0.15 - k * 0.2, 0, -d + 0.15 + k * 0.22), (0.2, 0.7, 0.06), EARTH_CUT if concrete else PLANK)
        # Waffe in der Scharte (Dekor)
        if kind == "mg":
            p.cyl((bx - 0.1, 0, zc), 0.025, 0.9, "X", STEEL, 8)
            p.box((ix - 0.35, 0, zc - 0.05), (0.6, 0.12, 0.12), STEEL)
            p.cyl((ix - 0.5, 0, zc - 0.5), 0.05, 0.9, "Z", STEEL, 6)
        elif kind == "at":
            p.cyl((ix - 0.2, 0.2, zc), 0.06, 1.2, "X", (0.18, 0.2, 0.12), 10)
            p.box((ix - 0.35, 0.2, zc - 0.1), (0.2, 0.08, 0.12), STEEL)
            p.cyl((ix - 0.35, 0.2, zc - 0.55), 0.04, 0.9, "Z", STEEL, 6)
        else:
            p.sandbag_wall(ix - 0.2, -emb_w * 0.45, emb_w * 0.45, 1, z0=emb_z0 - 0.17)

    return build


def fight_pos_open(kind):
    """GK-M4: offener Kampfstand ohne Decke - Grube 0,8 m mit Bretterverschalung, Brustwehr aus Erde mit Sandsaecken
    vorn, niedrige Waelle an den Seiten, hinten in der Mitte der Eingang mit Stufen. Die Soldaten stehen bzw. knien
    darin und feuern ueber die Brustwehr (Platz = Grube: ix = hx - 0,5, iy = hy - 0,35)."""
    def build(p, hx, hy, h):
        d = FP_DEPTH
        ix, iy = hx - 0.5, hy - 0.35
        gate = 0.35     # halbe Breite des Eingangs hinten
        # Sohle bis unter die Verschalung (die Grabmaske schneidet etwas ueber die Grube hinaus, K7-5)
        p.box((0, 0, -d + 0.02), (ix * 2 + 0.3, iy * 2 + 0.3, 0.04), EARTH_CUT)
        for k in range(int(iy * 2 / 0.5)):
            p.box((0, -iy + 0.25 + k * 0.5, -d + 0.07), (ix * 1.7, 0.42, 0.05), PLANK)
        # Verschalung: vorn, an den Seiten, hinten beidseits des Eingangs; Pfosten
        top = 0.06
        p.box((ix + 0.03, 0, (top - d) * 0.5), (0.06, iy * 2 + 0.12, d + top), PLANK)
        for sgn in (-1, 1):
            p.box((0, sgn * (iy + 0.03), (top - d) * 0.5), (ix * 2 + 0.12, 0.06, d + top), PLANK)
            seg = iy + 0.06 - gate
            p.box((-ix - 0.03, sgn * (gate + seg * 0.5), (top - d) * 0.5), (0.06, seg, d + top), PLANK)
            for x in (-ix - 0.08, ix + 0.08):
                for y in (sgn * (iy + 0.08), sgn * gate * 1.05):
                    p.cyl((x, y, (0.12 - d) * 0.5), 0.06, d + 0.12, "Z", WOOD, 8)
        # Brustwehr vorn mit zwei Lagen Sandsaecke auf der Krone, Waelle an den Seiten, hinten niedriger
        p.berm(ix + 0.08, hx + 0.2, -hy - 0.1, hy + 0.1, 0.42, EARTH, seed=41, steps=6, fade_ends=0.3)
        p.sandbag_wall(ix + 0.28, -iy - 0.05, iy + 0.05, 2, z0=0.28)
        for sgn in (-1, 1):
            y0, y1 = sgn * (iy + 0.08), sgn * (hy + 0.15)
            p.hull([(x, y, 0.0) for x in (-ix - 0.1, ix + 0.2) for y in (y0, y1)]
                   + [(x, sgn * (iy + 0.25), 0.3) for x in (-ix + 0.05, ix + 0.1)], EARTH2)
            y0, y1 = sgn * (gate + 0.1), sgn * (hy + 0.1)
            p.hull([(x, y, 0.0) for x in (-hx, -ix - 0.08) for y in (y0, y1)]
                   + [(-ix - 0.25, y, 0.18) for y in (sgn * (gate + 0.2), sgn * (hy - 0.1))], EARTH2)
        # Eingang hinten: Stufen von der Sohle zum Gelaende (innen an der Rueckwand)
        steps(p, "X", -ix + 0.6, -ix - 0.02, -d, 0.0, gate - 0.04, PLANK)
        # Waffe auf der Brustwehr (Dekor)
        if kind == "mg":
            p.cyl((ix + 0.45, 0, 0.62), 0.025, 0.9, "X", STEEL, 8)
            p.box((ix + 0.05, 0, 0.6), (0.6, 0.12, 0.12), STEEL)
            for c in (-1, 1):
                p.cyl((ix + 0.6, c * 0.1, 0.5), 0.015, 0.25, "Z", STEEL, 6)
        elif kind == "at":
            p.cyl((ix - 0.05, 0.25, 0.25), 0.06, 1.2, "X", (0.18, 0.2, 0.12), 10)
            p.box((ix - 0.2, 0.25, 0.15), (0.2, 0.08, 0.12), STEEL)
            for k in range(2):
                p.cyl((ix - 0.45, -0.3 + k * 0.16, -d + 0.45), 0.06, 0.8, "Z", (0.18, 0.2, 0.12), 10)  # Reserve an der Wand
        else:
            p.sandbag_wall(ix - 0.12, -iy * 0.5, iy * 0.5, 1, z0=-0.3)   # Ellbogenauflage

    return build


def bunker_wood_fw3(p, hx, hy, h):
    """FW-M3: Holzbunker - Rundholzwaende und Balkendecke, dick mit Erde abgedeckt, zwei Scharten, Eingang hinten."""
    bx, by = hx - 0.7, hy - 0.6
    roof = h - 0.55
    p.box((0, 0, 0.02), (bx * 2, by * 2, 0.04), DARK)
    for sgn in (-1, 1):
        log_stack(p, (sgn * (bx - LOG_R), 0), by * 2, 0.0, roof, "Y", r=0.14)
        log_stack(p, (0, sgn * (by - LOG_R)), bx * 2 - 0.28, 0.0, roof, "X", r=0.14)
        for c in (-1, 0, 1):
            p.cyl((sgn * (bx - 0.14), c * (by - 0.14), roof * 0.5), 0.15, roof + 0.1, "Z", WOOD, 8)
    for k in range(int(by * 2 / 0.28)):
        p.cyl((0, -by + 0.14 + k * 0.28, roof + 0.14), 0.14, bx * 2 + 0.6, "X", WOOD2 if k % 2 else WOOD, 8)
    # Scharten: Rahmen aus Kanthoelzern, dunkle Oeffnung
    for y in (-1.5, 1.5):
        p.box((bx + 0.07, y, 1.15), (0.06, 1.4, 0.3), DARK)
        p.box((bx + 0.12, y, 1.36), (0.24, 1.8, 0.14), PLANK)
        p.box((bx + 0.12, y, 0.94), (0.24, 1.8, 0.14), PLANK)
    # Erde: Brustwehr vorn mit Sandsaecken, Anschuettung an den Seiten, Kuppel auf der Decke
    p.berm(bx - 0.1, hx, -hy + 0.3, hy - 0.3, 0.9, EARTH, seed=41, steps=8, fade_ends=0.4)
    p.sandbag_wall(bx + 0.35, -hy + 0.6, hy - 0.6, 2, z0=0.75)
    for sgn in (-1, 1):
        y_out, y_in = sgn * hy, sgn * (by - 0.05)
        p.hull([(x, y_out, 0.0) for x in (-bx, bx + 0.3)] + [(x, y_in, roof * 0.9) for x in (-bx + 0.3, bx)] +
               [(x, y_in, 0.0) for x in (-bx, bx + 0.3)], EARTH2)
    earth_cover(p, bx, by, roof + 0.28, h + 0.1, 43)
    # Eingang hinten: Rahmen, Tuer, Splitterschutz aus Sandsaecken, Ofenrohr
    ex = -bx - 0.02
    p.box((ex, -1.2, 0.85), (0.04, 0.9, 1.7), DARK)
    for yy in (-1.7, -0.7):
        p.cyl((ex - 0.08, yy, 0.9), 0.1, 1.8, "Z", WOOD, 8)
    p.cyl((ex - 0.08, -1.2, 1.78), 0.1, 1.3, "Y", WOOD, 8)
    p.sandbag_wall(-hx + 0.1, -0.5, 1.5, 8)       # Splitterschutz neben der Tuer (FW-M4: davor kommt der Verbindungsgraben)
    p.cyl((-bx * 0.4, by * 0.4, h + 0.25), 0.07, 0.8, "Z", STEEL, 8)


def bunker_concrete_fw3(p, hx, hy, h):
    """FW-M3: Betonbunker - gefaster Koerper mit ueberstehender Decke, zwei abgestufte Scharten, Erdanschuettung,
    Eingang hinten hinter einer Splitterschutzwand, Lueftung und Periskop."""
    bx, by = hx - 0.6, hy - 0.5
    top = h - 0.3
    p.box((0, 0, top * 0.5), (bx * 2, by * 2, top), CONCRETE, bevel=0.08)
    p.box((0, 0, top + 0.15), (bx * 2 + 0.35, by * 2 + 0.35, 0.3), CONCRETE2, bevel=0.05)
    for y in (-1.6, 1.6):
        p.box((bx + 0.12, y, 1.42), (0.24, 1.9, 0.14), CONCRETE2)          # Kragen gegen Abpraller
        p.box((bx + 0.01, y, 1.12), (0.04, 1.5, 0.52), CONCRETE2)          # Stufe der Laibung
        p.box((bx + 0.03, y, 1.12), (0.04, 1.1, 0.3), DARK)
    # Erde: Vorlage bis unter die Scharten, Seiten angeschuettet, Tarnflecken auf der Decke
    p.berm(bx - 0.1, hx, -hy + 0.3, hy - 0.3, 0.8, EARTH, seed=51, steps=8, fade_ends=0.4)
    for sgn in (-1, 1):
        y_out, y_in = sgn * hy, sgn * (by - 0.02)
        p.hull([(x, y_out, 0.0) for x in (-bx + 0.6, bx + 0.3)] + [(x, y_in, top * 0.8) for x in (-bx + 0.9, bx)] +
               [(x, y_in, 0.0) for x in (-bx + 0.6, bx + 0.3)], EARTH2)
    for k, (x, y) in enumerate(((0.6, -1.2), (-0.8, 1.4), (0.2, 2.0))):
        p.blob((x, y, top + 0.3), 1.0, GRASS[k % 3], 53 + k, squash=0.18, rough=0.3, subdiv=2)
    # Eingang hinten mit Splitterschutzwand (Winkel), Lueftung, Periskop
    p.box((-bx - 0.005, -1.0, 0.95), (0.04, 1.0, 1.9), DARK)
    p.box((-hx + 0.15, 0.9, 0.9), (0.3, 1.6, 1.8), CONCRETE, bevel=0.03)   # Splitterschutz neben der Tuer (FW-M4)
    for k in range(3):
        p.cyl((-bx * 0.4 + k * 0.45, -by * 0.5, top + 0.45), 0.08, 0.35, "Z", STEEL, 8)
    p.box((bx * 0.3, by * 0.5, top + 0.45), (0.25, 0.25, 0.3), STEEL)


# ---------------------------------------------------------------- Kapitel FW (FW-M5): eingegrabene Bauwerke
# Bunker 1,5 m in der Erde (Decke 0,55 m ueber Gelaende, Scharten knapp ueber dem Boden), Unterstand ganz in der Erde
# (Sohle 1,8 m). Grube = Innenraum (DigHalfExtent der Definition). Eingang hinten zur Sohle; dorthin fuehrt der
# Eingangs- bzw. Verbindungsgraben (FW-M4/FW-M5). Die Schnittansicht (_Cut) schneidet alles ueber 0,15 m ab.
BK_DEPTH = 1.5
BK_ROOF = 0.55          # Unterkante der Decke ueber Gelaende
BK_DOOR_Y = -1.2        # Tuer in der Rueckwand (EntranceOffset Y)
DG_DEPTH = 1.8
CUT_Z = 0.15            # Schnitthoehe der Schnittansicht


def spans_without(a, b, gaps):
    """Strecke [a, b] ohne die Luecken (Mitte, halbe Breite)."""
    out = []
    lo = a
    for c, w in sorted(gaps):
        if c - w > lo:
            out.append((lo, c - w))
        lo = max(lo, c + w)
    if b > lo:
        out.append((lo, b))
    return out


def log_wall(p, x_or_y, along, a, b, z0, z1, r, gaps=()):
    """Rundholzwand laengs `along` ("X"/"Y") an der Stelle x_or_y, von a bis b, mit Luecken (Mitte, halbe Breite)."""
    for lo, hi in spans_without(a, b, gaps):
        c = (lo + hi) * 0.5
        at = (x_or_y, c) if along == "Y" else (c, x_or_y)
        log_stack(p, at, hi - lo, z0, z1, along, r=r)


def bunk(p, x0, x1, y, depth_y, z_floor, tiers=2):
    """Pritsche (ein- oder zweistoeckig) laengs X an der Wand bei y (depth_y zeigt in den Raum)."""
    yc = y + depth_y * 0.5
    for t in range(tiers):
        z = z_floor + 0.45 + t * 0.75
        p.box(((x0 + x1) * 0.5, yc, z), (x1 - x0, abs(depth_y), 0.06), PLANK)
        p.box(((x0 + x1) * 0.5, yc, z + 0.06), (x1 - x0 - 0.2, abs(depth_y) - 0.15, 0.08), (0.20, 0.22, 0.14))  # Decke
    for x in (x0 + 0.04, x1 - 0.04):
        for yy in (y + depth_y * 0.08, y + depth_y * 0.92):
            p.box((x, yy, z_floor + 0.1 + tiers * 0.38), (0.07, 0.07, 0.2 + tiers * 0.76), WOOD)


def room_interior(p, ix, iy, d, roof, stove=(-1.4, 2.5)):
    """Einrichtung: Pritschen an der Seitenwand +Y, Tisch mit Baenken, Ofen mit Rohr, Munitionskisten."""
    z = -d
    bunk(p, -ix + 0.15, -ix + 2.1, iy, -0.75, z)
    p.box((-ix + 0.7, -iy + 0.9, z + 0.72), (1.0, 0.7, 0.05), PLANK)           # Tisch
    for yy in (-iy + 0.45, -iy + 1.35):
        p.box((-ix + 0.7, yy, z + 0.42), (1.0, 0.25, 0.05), PLANK)
    for dx in (-0.4, 0.4):
        p.box((-ix + 0.7 + dx, -iy + 0.9, z + 0.36), (0.06, 0.6, 0.7), WOOD)
    sx, sy = stove
    p.cyl((sx, sy, z + 0.35), 0.22, 0.7, "Z", STEEL, 10)
    p.cyl((sx, sy, (z + 0.7 + roof + 0.9) * 0.5), 0.06, roof + 0.9 - z - 0.7, "Z", STEEL, 8)
    for k in range(3):
        p.box((ix - 0.35, -0.3 + k * 0.32, z + 0.14), (0.45, 0.28, 0.28), (0.20, 0.24, 0.12))   # Munition an der Front


def bunker_dug(concrete):
    def build(p, hx, hy, h):
        d, zr = BK_DEPTH, BK_ROOF
        bx, by = hx - 0.7, hy - 0.6
        t = 0.35 if concrete else 0.28                  # Wandstaerke
        ix, iy = bx - t, by - t
        emb = [(-1.6, 0.55), (1.6, 0.55)] if concrete else [(-1.5, 0.7), (1.5, 0.7)]    # Scharten (Mitte, halbe Breite)
        ez0, ez1 = 0.05, 0.40                           # Scharte ueber Gelaende
        door = (BK_DOOR_Y, 0.45)
        dz1 = -d + 1.85                                 # Oberkante der Tuer
        # Boden (bis unter die Aussenwaende, K7-5)
        p.box((0, 0, -d + 0.02), (ix * 2 + 0.1, iy * 2 + 0.1, 0.04), CONCRETE2 if concrete else EARTH_CUT)
        if not concrete:
            for k in range(int(iy * 2 / 0.5)):
                p.box((0, -iy + 0.25 + k * 0.5, -d + 0.07), (ix * 1.9, 0.44, 0.05), PLANK)
        if concrete:
            # Waende als Bloecke mit Aussparungen fuer Scharten und Tuer
            for sgn in (-1, 1):
                p.box((0, sgn * (by - t * 0.5), (zr - d) * 0.5), (bx * 2, t, zr + d), CONCRETE, bevel=0.03)
            xf = bx - t * 0.5
            p.box((xf, 0, (ez0 - d) * 0.5), (t, iy * 2, ez0 + d), CONCRETE)
            p.box((xf, 0, (ez1 + zr) * 0.5), (t, iy * 2, zr - ez1), CONCRETE)
            for lo, hi in spans_without(-iy, iy, emb):
                p.box((xf, (lo + hi) * 0.5, (ez0 + ez1) * 0.5), (t, hi - lo, ez1 - ez0), CONCRETE)
            xr = -bx + t * 0.5
            for lo, hi in spans_without(-iy, iy, [door]):
                p.box((xr, (lo + hi) * 0.5, (zr - d) * 0.5), (t, hi - lo, zr + d), CONCRETE)
            p.box((xr, door[0], (dz1 + zr) * 0.5), (t, door[1] * 2, zr - dz1), CONCRETE)
            p.box((0, 0, zr + 0.17), (bx * 2 + 0.4, by * 2 + 0.4, 0.34), CONCRETE2, bevel=0.05)     # Deckenplatte
            for y, w in emb:   # abgestufte Laibung und Kragen
                p.box((bx + 0.1, y, ez1 + 0.09), (0.2, w * 2 + 0.5, 0.12), CONCRETE2)
                p.box((bx + 0.02, y, ez0 - 0.05), (0.06, w * 2 + 0.3, 0.1), CONCRETE2)
                p.box((bx + 0.03, y, (ez0 + ez1) * 0.5), (0.03, w * 2 - 0.1, ez1 - ez0 - 0.06), DARK)
            roof_top = zr + 0.34
        else:
            r = 0.14
            log_wall(p, bx - r, "Y", -by, by, -d, ez0, r)                                   # Front: unten,
            log_wall(p, bx - r, "Y", -by, by, ez0, ez1, r, emb)                             # Scharten,
            log_wall(p, bx - r, "Y", -by, by, ez1, zr, r)                                   # oben
            log_wall(p, -bx + r, "Y", -by, by, -d, dz1, r, [door])                          # Rueckwand mit Tuer
            log_wall(p, -bx + r, "Y", -by, by, dz1, zr, r)
            for sgn in (-1, 1):
                log_wall(p, sgn * (by - r), "X", -bx + 2 * r, bx - 2 * r, -d, zr, r)
                for c in (-1, 0, 1):
                    p.cyl((sgn * (bx - r), c * (by - r), (zr - d) * 0.5), 0.15, zr + d + 0.1, "Z", WOOD, 8)
            for c in (-1, 1):   # Tuerrahmen
                p.cyl((-bx + r, door[0] + c * (door[1] + 0.05), (dz1 - d) * 0.5), 0.1, dz1 + d, "Z", WOOD, 8)
            for k in range(int(by * 2 / 0.28)):
                p.cyl((0, -by + 0.14 + k * 0.28, zr + 0.14), 0.14, bx * 2 + 0.6, "X", WOOD2 if k % 2 else WOOD, 8)
            for y, w in emb:    # Scharten: Kanthoelzer, dunkle Laibung
                p.box((bx + 0.12, y, ez1 + 0.07), (0.24, w * 2 + 0.4, 0.14), PLANK)
                p.box((bx + 0.12, y, ez0 - 0.06), (0.24, w * 2 + 0.4, 0.12), PLANK)
                p.box((bx + 0.01, y, (ez0 + ez1) * 0.5), (0.03, w * 2 - 0.1, ez1 - ez0 - 0.04), DARK)
                p.sandbag_wall(bx + 0.35, y - w - 0.6, y - w - 0.05, 3)
                p.sandbag_wall(bx + 0.35, y + w + 0.05, y + w + 0.6, 3)
            roof_top = zr + 0.28
        room_interior(p, ix, iy, d, zr)
        # Erde: Seiten und Rueckseite angeschuettet (an der Tuer frei - dort kommt der Graben an), Erdabdeckung oben
        for sgn in (-1, 1):
            p.hull([(x, sgn * hy, 0.0) for x in (-bx, bx + 0.2)] + [(x, sgn * (by - 0.02), roof_top - 0.05) for x in (-bx + 0.2, bx)]
                   + [(x, sgn * (by - 0.02), 0.0) for x in (-bx, bx + 0.2)], EARTH2)
        for lo, hi in spans_without(-by, by, [(door[0], door[1] + 0.75)]):
            p.hull([(-hx + 0.1, y, 0.0) for y in (lo, hi)] + [(-bx + 0.02, y, roof_top - 0.05) for y in (lo, hi)]
                   + [(-bx + 0.02, y, 0.0) for y in (lo, hi)], EARTH2)
        if concrete:
            for k, (x, y) in enumerate(((0.6, -1.2), (-0.8, 1.4), (0.2, 2.0))):
                p.blob((x, y, roof_top), 1.0, GRASS[k % 3], 53 + k, squash=0.15, rough=0.3, subdiv=2)
            for k in range(3):
                p.cyl((-bx * 0.4 + k * 0.45, -by * 0.5, roof_top + 0.15), 0.08, 0.35, "Z", STEEL, 8)
            p.box((bx * 0.3, by * 0.5, roof_top + 0.15), (0.25, 0.25, 0.3), STEEL)            # Periskop
        else:
            earth_cover(p, bx, by, roof_top, h, 43)
        # Treppenstufe von der Grabensohle (1,8 m) zur Bunkersohle (1,5 m) vor der Tuer
        p.box((-bx - 0.25, door[0], -DG_DEPTH + (DG_DEPTH - d) * 0.5), (0.5, door[1] * 2, DG_DEPTH - d), PLANK)

    return build


def dugout_dug(p, hx, hy, h):
    """FW-M5: Unterstand ganz in der Erde - Rundholzkasten, Sohle 1,8 m (wie der tiefe Graben), Decke knapp ueber dem
    Gelaende unter einem flachen Erdhuegel, zweistoeckige Pritschen, Ofen, Eingang hinten in der Mitte."""
    d, zr, r = DG_DEPTH, 0.1, 0.12
    bx, by = hx - 0.3, hy - 0.2
    ix, iy = bx - 2 * r, by - 2 * r
    door = (0.0, 0.42)
    dz1 = -d + 1.75
    p.box((0, 0, -d + 0.02), (ix * 2 + 0.1, iy * 2 + 0.1, 0.04), EARTH_CUT)
    for k in range(int(iy * 2 / 0.5)):
        p.box((0, -iy + 0.25 + k * 0.5, -d + 0.07), (ix * 1.9, 0.44, 0.05), PLANK)
    log_wall(p, bx - r, "Y", -by, by, -d, zr, r)
    log_wall(p, -bx + r, "Y", -by, by, -d, dz1, r, [door])
    log_wall(p, -bx + r, "Y", -by, by, dz1, zr, r)
    for sgn in (-1, 1):
        log_wall(p, sgn * (by - r), "X", -bx + 2 * r, bx - 2 * r, -d, zr, r)
        for c in (-1, 1):
            p.cyl((sgn * (bx - r), c * (by - r), (zr - d) * 0.5), 0.13, zr + d + 0.1, "Z", WOOD, 8)
        bunk(p, -ix + 0.1, ix - 0.1, sgn * iy, -sgn * 0.75, -d)
    for c in (-1, 1):
        p.cyl((-bx + r, door[0] + c * (door[1] + 0.05), (dz1 - d) * 0.5), 0.09, dz1 + d, "Z", WOOD, 8)
    for k in range(int(by * 2 / 0.24)):
        p.cyl((0, -by + 0.12 + k * 0.24, zr + 0.12), 0.12, bx * 2 + 0.4, "X", WOOD2 if k % 2 else WOOD, 8)
    p.cyl((ix - 0.35, 0, -d + 0.35), 0.2, 0.7, "Z", STEEL, 10)                                   # Ofen an der Stirnwand
    p.cyl((ix - 0.35, 0, (-d + 0.7 + h + 0.3) * 0.5), 0.05, h + 0.3 + d - 0.7, "Z", STEEL, 8)
    p.box((ix - 0.35, 0, -d + 1.4), (0.08, 0.08, 0.12), (0.6, 0.5, 0.2))                       # Lampe
    earth_cover(p, bx + 0.2, by + 0.1, 0.45, h + 0.05, 61)     # Unterseite der Kuppel ueber dem Schnitt (0,15 m)
    for lo, hi in spans_without(-hy, hy, [(door[0], door[1] + 0.7)]):
        p.hull([(-hx, y, 0.0) for y in (lo, hi)] + [(-bx + 0.02, y, zr + 0.3) for y in (lo, hi)]
               + [(-bx + 0.02, y, 0.0) for y in (lo, hi)], EARTH2)


# ---------------------------------------------------------------- Kapitel FW (FW-M6): Tunnel
TN_DEPTH = 2.0          # Sohle (TunnelDepth der Definition)
TN_HALF = 0.55          # halbe lichte Breite


def tunnel_trace(p, hx, hy, h):
    """Spur an der Oberflaeche: aufgeschuetteter, leicht eingesunkener Erdstreifen ueber dem Gang, Luftschacht."""
    p.box((0, 0, 0.015), (1.3, hy * 2 + 0.1, 0.03), EARTH2)
    for k in range(3):
        y = -hy + 0.5 + k * hy * 2 / 3
        p.blob((0.25 * (1 if k % 2 else -1), y, 0.0), 0.35, EARTH, 70 + k, squash=0.25, rough=0.3, subdiv=1)
    p.cyl((0.35, 0.0, 0.18), 0.06, 0.36, "Z", STEEL, 8)          # Luftschacht
    p.cyl((0.35, 0.0, 0.37), 0.09, 0.04, "Z", STEEL, 8)


def tunnel_cut(p, hx, hy, h):
    """Schnittansicht: der Gang offen von oben - Sohle mit Laufbrettern, verschalte Waende bis zum Gelaende, Tuerstock-
    Rahmen (Stempel und Kappe) je Meter."""
    d, w = TN_DEPTH, TN_HALF
    e = hy + 0.05
    p.box((0, 0, -d + 0.02), (w * 2, e * 2, 0.04), EARTH_CUT)
    p.box((0, 0, -d + 0.07), (w * 1.2, e * 2 - 0.1, 0.05), WOOD2)
    for s in (-1, 1):
        p.box((s * (w + 0.03), 0, -d * 0.5 + 0.02), (0.06, e * 2, d + 0.04), PLANK)
        p.box((s * (w + 0.3), 0, -0.1), (0.5, e * 2, 0.2), EARTH2)
    for k in range(int(e * 2 / 1.0) + 1):
        y = -e + 0.1 + k * 1.0
        for s in (-1, 1):
            p.cyl((s * (w - 0.05), y, -d + 0.9), 0.08, 1.8, "Z", WOOD, 8)
        p.cyl((0, y, -d + 1.85), 0.09, w * 2 + 0.1, "X", WOOD, 8)
    p.box((0, 0.2, -d + 1.55), (0.06, 0.06, 0.1), (0.6, 0.5, 0.2))     # Lampe


def tunnel_destroyed(p, hx, hy, h):
    """Eingestuerzt: Erdfall an der Oberflaeche - Trichter, Rand aus Erde, gebrochene Stempel."""
    p.blob((0, 0, -0.05), 1.2, DARK, 81, squash=0.12, rough=0.3, subdiv=2)
    for k, (x, y) in enumerate(((0.9, 0.6), (-0.8, -0.7), (0.2, -1.2), (-0.5, 1.1))):
        p.blob((x, y, 0.0), 0.5, EARTH, 82 + k, squash=0.35, rough=0.35, subdiv=1)
    p.beam((-0.4, -0.3, 0.05), (0.5, 0.4, 0.35), 0.12, WOOD)
    p.beam((0.3, -0.6, 0.0), (-0.2, 0.5, 0.25), 0.1, WOOD2)


# ---------------------------------------------------------------- Spieltest 2026-11-14 (K7-5): Einbau je Grabentiefe
# Geometrie der eingegrabenen Bauwerke fuer den Einbau: Sohle, halbe Innenweite quer zum Graben (Y), Unterkante der
# Decke, Tuer (x der Rueckwand, Mitte y, halbe Breite). Die Grube des Grabens laeuft beim Einbau "hinein" bis an die
# Innenkante, die Waende des Grabennetzes enden ausserhalb des Grundrisses (HalfExtent.Y - 0,2 m).
TRENCH_GAP = 0.72       # halbe Breite des Durchgangs (Grube 0,6 m + Verschalung)


def attach_geometry(sid, hx, hy):
    if "Open" in sid:   # GK-M4: offener Kampfstand - keine Decke, Eingang mit Stufen in der Grube
        ix, iy = hx - 0.5, hy - 0.35
        return dict(d=FP_DEPTH, ix=ix, iy=iy, by=iy, roof=0.32, door_x=-ix, door_y=0.0, door_w=0.35, clear=False, open=True)
    if "FightPos" in sid:
        bx, by = hx - 0.35, hy - 0.15
        return dict(d=FP_DEPTH, ix=bx - FP_WALL, iy=by - FP_WALL, by=by, roof=0.78, door_x=-bx, door_y=0.0, door_w=0.36, clear=False)
    if "Dugout" in sid:
        bx, by = hx - 0.3, hy - 0.2
        return dict(d=DG_DEPTH, ix=bx - 0.24, iy=by - 0.24, by=by, roof=0.1, door_x=-bx, door_y=0.0, door_w=0.40, clear=True)
    bx, by = hx - 0.7, hy - 0.6
    t = 0.35 if "Concrete" in sid else 0.28
    return dict(d=BK_DEPTH, ix=bx - t, iy=by - t, by=by, roof=BK_ROOF, door_x=-bx, door_y=BK_DOOR_Y, door_w=0.42, clear=True)


def steps(p, axis, a, b, z_from, z_to, half_w, color, at=0.0):
    """Stufen von a nach b entlang axis ("X"/"Y"), Hoehe von z_from (bei a) nach z_to (bei b); Stufen bis 0,3 m."""
    rise = z_to - z_from
    n = max(1, int(math.ceil(abs(rise) / 0.3)))
    lo = min(z_from, z_to) - 0.02
    for k in range(n):
        t0, t1 = k / n, (k + 1) / n
        top = z_from + rise * (k + 1) / n if rise < 0 else z_from + rise * t1
        top = z_from + rise * t1
        c0, c1 = a + (b - a) * t0, a + (b - a) * t1
        mid = (c0 + c1) * 0.5
        length = abs(c1 - c0)
        if axis == "Y":
            p.box((at, mid, (lo + top) * 0.5), (half_w * 2, length, top - lo), color)
        else:
            p.box((mid, at, (lo + top) * 0.5), (length, half_w * 2, top - lo), color)


def attach_variant(builder, sid, mode, td):
    """Einbau-Variante eines eingegrabenen Bauwerks fuer einen Graben der Tiefe td: mode "in" - Durchgang in beiden
    Seitenwaenden (der Graben fuehrt laengs Y hindurch), Verschalung, Sohle auf Grabentiefe und Stufen zur Sohle des
    Bauwerks; mode "door" - an der Tuer Stufen auf die Tiefe des Verbindungsgrabens."""
    def build(p, hx, hy, h):
        builder(p, hx, hy, h)
        g = attach_geometry(sid, hx, hy)
        d, iy, by, roof = g["d"], g["iy"], g["by"], g["roof"]
        low = max(d, td) + 0.15
        if mode == "in":
            # Spieltest 2026-11-14: eingebaut fuehrt der Graben durch die Seitenwaende - die Tuer hinten ginge ins Erdreich.
            # Stufen davor entfernen, Tuer bzw. Eingang mit einer Wand schliessen.
            dx, dy, dw = g["door_x"], g["door_y"], g["door_w"]
            if g.get("open"):
                p.carve(dx + 0.01, dx + 0.65, dy - dw, dy + dw, -d + 0.1, 0.3)
                p.box((dx - 0.03, dy, (0.06 - d) * 0.5), (0.06, dw * 2 + 0.12, d + 0.06), PLANK)
                p.hull([(x, y, 0.0) for x in (-hx, dx - 0.08) for y in (dy - dw - 0.15, dy + dw + 0.15)]
                       + [(dx - 0.25, y, 0.18) for y in (dy - dw - 0.05, dy + dw + 0.05)], EARTH2)
            else:
                p.carve(dx - 1.0, dx - 0.07, dy - dw - 0.05, dy + dw + 0.05, -d - 0.3, 0.0)
                p.box((dx - 0.04, dy, (roof - d) * 0.5), (0.1, dw * 2 + 0.16, roof + d), WOOD2)
            y_out = hy - 0.15
            for sgn in (-1, 1):
                y0, y1 = sorted((sgn * (iy - 0.02), sgn * (hy + 0.6)))
                p.carve(-TRENCH_GAP, TRENCH_GAP, y0, y1, -low, roof - 0.02)
                # innen (Bunker, Unterstand): Einrichtung vor dem Durchgang frei machen - nur innerhalb der Innenweite,
                # sonst schnitte es Front- und Rueckwand an (Kampfstand: innen schmaler als der Graben)
                if g["clear"]:
                    y0, y1 = sorted((sgn * (iy - 0.85), sgn * (iy - 0.02)))
                    half = min(TRENCH_GAP + 0.1, g["ix"] - 0.03)
                    p.carve(-half, half, y0, y1, -d + 0.1, roof - 0.02)
            for sgn in (-1, 1):
                ya, yb = sgn * (iy - 0.02), sgn * y_out
                for xs in (-1, 1):   # Verschalung des Durchgangs
                    p.box((xs * (TRENCH_GAP - 0.07), (ya + yb) * 0.5, (-low + 0.05) * 0.5), (0.06, abs(yb - ya), low + 0.05), PLANK)
                    p.cyl((xs * (TRENCH_GAP - 0.1), sgn * (iy + 0.02), (roof - low) * 0.5), 0.08, roof + low, "Z", WOOD, 8)
                if not g.get("open"):
                    p.cyl((0, sgn * (iy + 0.02), roof - 0.08), 0.09, TRENCH_GAP * 2, "X", WOOD, 8)   # Kappe ueber dem Durchgang
                if abs(td - d) < 0.05:
                    p.box((0, (ya + yb) * 0.5, -d + 0.02), (TRENCH_GAP * 2 - 0.1, abs(yb - ya), 0.04), EARTH_CUT)
                else:
                    steps(p, "Y", ya, yb, -d, -td, TRENCH_GAP - 0.1, PLANK)
        else:
            dx, dy, dw = g["door_x"], g["door_y"], g["door_w"]
            # alte Stufen bzw. Schwelle vor der Tuer entfernen (sie fuehrten zum Gelaende bzw. auf 1,8 m)
            p.carve(dx - 0.9, dx - 0.06, dy - dw, dy + dw, -low - 0.3, -0.02)
            if g.get("open"):
                p.carve(dx + 0.01, dx + 0.65, dy - dw, dy + dw, -d + 0.1, 0.3)   # Stufen zum Gelaende innen entfernen
            if abs(td - d) < 0.05:
                p.box((dx - 0.35, dy, -d + 0.02), (0.6, dw * 2, 0.04), EARTH_CUT)
            else:
                steps(p, "X", dx + 0.05, dx - 0.65, -d, -td, dw - 0.02, PLANK, at=dy)

    return build


ATTACH_BASES = {
    "DA_Structure_Bunker": lambda: bunker_dug(False), "DA_Structure_BunkerConcrete": lambda: bunker_dug(True),
    "DA_Structure_Dugout": lambda: dugout_dug,
    "DA_Structure_FightPosRifleWood": lambda: fight_pos("rifle", False), "DA_Structure_FightPosRifleConcrete": lambda: fight_pos("rifle", True),
    "DA_Structure_FightPosMGWood": lambda: fight_pos("mg", False), "DA_Structure_FightPosMGConcrete": lambda: fight_pos("mg", True),
    "DA_Structure_FightPosATWood": lambda: fight_pos("at", False), "DA_Structure_FightPosATConcrete": lambda: fight_pos("at", True),
    # GK-M4: offene Kampfstaende (ohne Decke, keine Schnittansicht noetig)
    "DA_Structure_FightPosRifleOpen": lambda: fight_pos_open("rifle"), "DA_Structure_FightPosMGOpen": lambda: fight_pos_open("mg"),
    "DA_Structure_FightPosATOpen": lambda: fight_pos_open("at"),
}
ATTACH_VARIANTS = {"_InShallow": ("in", 0.9), "_InDeep": ("in", 1.8), "_DoorShallow": ("door", 0.9), "_DoorDeep": ("door", 1.8)}


def cut_variant(builder, z=CUT_Z):
    """FW-M5: Schnittansicht - dasselbe Modell, alles ueber z abgeschnitten (Decke, Erdabdeckung, obere Waende)."""
    def build(p, hx, hy, h):
        builder(p, hx, hy, h)
        p.cut_above(z)

    return build


BUILDERS = {
    "DA_Structure_Trench": trench, "DA_Structure_TrenchShallow": trench_dug(0.9), "DA_Structure_TrenchDeep": trench_dug(1.8),
    "DA_Structure_TrenchCornerShallow": trench_corner(0.9), "DA_Structure_TrenchCornerDeep": trench_corner(1.8),
    # FW-M4: Stirnwand, Verbindungsgraben, Abschnitt mit Abzweig (Katalogschluessel <Definition>_JunctionFront/Rear)
    "DA_Structure_TrenchEndShallow": trench_end(0.9), "DA_Structure_TrenchEndDeep": trench_end(1.8),
    "DA_Structure_TrenchConnectorShallow": trench_connector(0.9), "DA_Structure_TrenchConnectorDeep": trench_connector(1.8),
    "DA_Structure_TrenchShallow_JunctionFront": trench_dug(0.9, 1), "DA_Structure_TrenchShallow_JunctionRear": trench_dug(0.9, -1),
    "DA_Structure_TrenchDeep_JunctionFront": trench_dug(1.8, 1), "DA_Structure_TrenchDeep_JunctionRear": trench_dug(1.8, -1),
    "DA_Structure_Foxhole": foxhole, "DA_Structure_MGNest": mg_nest,
    "DA_Structure_Sandbag": sandbag,
    # FW-M5: Bunker und Unterstand eingegraben (die FW-M3-Bunker bleiben als bunker_wood_fw3/bunker_concrete_fw3 im Skript)
    "DA_Structure_Bunker": bunker_dug(False), "DA_Structure_Dugout": dugout_dug,
    # Kapitel FW (FW-M3): Bunker Beton (der bisherige Betonbunker `bunker` bleibt als Vorlage im Skript) und Kampfstaende
    "DA_Structure_BunkerConcrete": bunker_dug(True),
    "DA_Structure_FightPosRifleWood": fight_pos("rifle", False), "DA_Structure_FightPosRifleConcrete": fight_pos("rifle", True),
    "DA_Structure_FightPosMGWood": fight_pos("mg", False), "DA_Structure_FightPosMGConcrete": fight_pos("mg", True),
    "DA_Structure_FightPosATWood": fight_pos("at", False), "DA_Structure_FightPosATConcrete": fight_pos("at", True),
    "DA_Structure_FightPosRifleOpen": fight_pos_open("rifle"), "DA_Structure_FightPosMGOpen": fight_pos_open("mg"),
    "DA_Structure_FightPosATOpen": fight_pos_open("at"),
    # FW-M5: Schnittansicht (Katalogschluessel <Definition>_Cut)
    "DA_Structure_Bunker_Cut": cut_variant(bunker_dug(False)), "DA_Structure_BunkerConcrete_Cut": cut_variant(bunker_dug(True)),
    "DA_Structure_Dugout_Cut": cut_variant(dugout_dug, 0.04),    # Decke liegt knapp ueber dem Gelaende
    "DA_Structure_FightPosRifleWood_Cut": cut_variant(fight_pos("rifle", False)),
    "DA_Structure_FightPosRifleConcrete_Cut": cut_variant(fight_pos("rifle", True)),
    "DA_Structure_FightPosMGWood_Cut": cut_variant(fight_pos("mg", False)),
    "DA_Structure_FightPosMGConcrete_Cut": cut_variant(fight_pos("mg", True)),
    "DA_Structure_FightPosATWood_Cut": cut_variant(fight_pos("at", False)),
    "DA_Structure_FightPosATConcrete_Cut": cut_variant(fight_pos("at", True)),
    # FW-M6: Tunnel (Spur, Schnittansicht, Erdfall)
    "DA_Structure_Tunnel": tunnel_trace, "DA_Structure_Tunnel_Cut": tunnel_cut, "DA_Structure_Tunnel_Destroyed": tunnel_destroyed,
    "DA_Structure_Cave": lambda p, hx, hy, h: dugout(p, hx, hy, h, cave=True), "DA_Structure_VehiclePit": vehicle_pit,
    "DA_Structure_TankTrap": tank_trap, "DA_Structure_Wire": wire, "DA_Structure_Barricade": barricade,
    "DA_Terrain_Checkpoint": checkpoint, "DA_Terrain_Fence": fence, "DA_Terrain_Hedge": hedge,
    "DA_Terrain_WallLow": wall, "DA_Terrain_WallHigh": wall, "DA_Terrain_PowerPole": power_pole,
    "DA_Terrain_Pylon": pylon, "DA_Terrain_RockPile": rock_pile, "DA_Terrain_WoodPile": wood_pile,
    "DA_Terrain_Wreck": wreck,
    # Kapitel BR: Brueckenarten je Spannweite und ihr eingestuerzter Zustand (Katalogschluessel <Definition>_Destroyed)
    "DA_Terrain_BridgeShort": bridge_field,
    "DA_Terrain_Bridge": bridge_beam,
    "DA_Terrain_BridgeLong": lambda p, hx, hy, h: bridge_beam(p, hx, hy, h, lamps=True),
    "DA_Terrain_BridgeRiver": bridge_truss,
    "DA_Terrain_BridgeShort_Destroyed": collapsed(bridge_field, WOOD),
    "DA_Terrain_Bridge_Destroyed": collapsed(bridge_beam, CONCRETE),
    "DA_Terrain_BridgeLong_Destroyed": collapsed(lambda p, hx, hy, h: bridge_beam(p, hx, hy, h, lamps=True), CONCRETE),
    "DA_Terrain_BridgeRiver_Destroyed": collapsed(bridge_truss, CONCRETE),
    "DA_Terrain_Footbridge": lambda p, hx, hy, h: bridge(p, hx, hy, h, "foot"),
    "DA_Terrain_BridgeAVLB": lambda p, hx, hy, h: bridge(p, hx, hy, h, "avlb"),
    # Nachschublager (Darstellungssatz MilSim.Visual.Depot, kein Bauwerk)
    "Depot": depot,
}


# K7-5: Einbau-Varianten je Grabentiefe samt Schnittansicht (<Definition>_In|Door<Shallow|Deep>[_Cut])
for _sid, _base in ATTACH_BASES.items():
    for _suffix, (_mode, _td) in ATTACH_VARIANTS.items():
        BUILDERS[_sid + _suffix] = attach_variant(_base(), _sid, _mode, _td)
        if "Open" not in _sid:
            BUILDERS[_sid + _suffix + "_Cut"] = cut_variant(attach_variant(_base(), _sid, _mode, _td), 0.04 if "Dugout" in _sid else CUT_Z)


def export(ob):
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    path = "{}/{}.fbx".format(OUT, ob.name)
    # Wiederholen: frisch geschriebene Dateien sperrt zeitweise ein anderer Prozess (Virenscanner) - "Invalid argument"
    import time
    for attempt in range(5):
        try:
            bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH"}, apply_unit_scale=True,
                                     apply_scale_options="FBX_SCALE_NONE", axis_forward="-Z", axis_up="Y",
                                     mesh_smooth_type="FACE", colors_type="LINEAR", add_leaf_bones=False, bake_anim=False,
                                     path_mode="STRIP")
            break
        except (RuntimeError, OSError) as ex:
            if attempt == 4:
                raise
            mk.log("Export {} gesperrt, neuer Versuch ({})".format(ob.name, ex.__class__.__name__))
            time.sleep(1.0 + attempt)
    lo, hi = mk.bounds(ob)
    mk.log("{}: {} Dreiecke, {:.1f} x {:.1f} x {:.1f} m".format(ob.name, len(ob.data.polygons), hi.x - lo.x, hi.y - lo.y,
                                                              hi.z - lo.z))


def main():
    mk.set_log_name("Bauwerke")
    only = mk.arg("--only", "")
    if mk.flag("--bridges"):
        # Kapitel BR: nur die Brueckenarten samt eingestuerztem Zustand bauen und auf einer Tafel zeigen
        ids = [k for k in BUILDERS if k.startswith("DA_Terrain_Bridge") and "AVLB" not in k]
        for sid in ids:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            r = ROWS[sid]
            p = Prop(seed=len(sid))
            BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
            export(p.to_object("SM_" + sid.replace("DA_", "")))
        if not mk.flag("--no-preview"):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            objs = []
            y = 0.0
            for sid in ids:
                r = ROWS[sid]
                p = Prop(seed=len(sid))
                BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
                ob = p.to_object(sid)
                ob.location = (0, y, 12.0)   # ueber der Bodenplatte der Vorschau, damit die Pfeiler zu sehen sind
                y -= float(r["half_y_m"]) * 2 + 14.0
                objs.append(ob)
            mk.previews(objs[0], "Bruecken", (0, y * 0.5, 10.0), 110.0,
                        {"tafel": ((90, y * 0.5 + 60, 50), (0, y * 0.5, 8.0), 28),
                         "nah": ((26, 18, 16), (0, -4, 9.0), 35)})
        return
    if mk.flag("--gk4"):
        ids = [k for k in BUILDERS if "Open" in k and k.startswith("DA_Structure_FightPos")]
        for sid in ids:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            r = ROWS[sid]
            p = Prop(seed=len(sid.split("_In")[0].split("_Door")[0]))
            BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
            export(p.to_object("SM_" + sid.replace("DA_", "")))
        if not mk.flag("--no-preview"):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            objs = []
            y = 0.0
            for sid in ["DA_Structure_FightPosRifleOpen", "DA_Structure_FightPosMGOpen", "DA_Structure_FightPosATOpen",
                        "DA_Structure_FightPosMGOpen_InDeep", "DA_Structure_FightPosRifleOpen_DoorShallow"]:
                r = ROWS[sid]
                p = Prop(seed=3)
                BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
                ob = p.to_object(sid)
                ob.location = (0, y - float(r["half_y_m"]), 2.0)
                y -= float(r["half_y_m"]) * 2 + 3.0
                objs.append(ob)
            mk.previews(objs[0], "Offen", (0, y * 0.5, 1.5), abs(y) * 0.6,
                        {"oben": ((9, y * 0.5 + 2, 16), (0, y * 0.5, 1.0), 40),
                         "nah": ((5, -3.5, 5.5), (0, -2.0, 0.8), 40)})
        return
    if mk.flag("--k75"):
        ids = [k for k in BUILDERS if any(k.startswith(b + v) for b in ATTACH_BASES for v in ATTACH_VARIANTS)]
        only_ids = [i for i in ids if mk.arg("--only", "") in i] if mk.arg("--only", "") else ids
        for sid in only_ids:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            r = ROWS[sid]
            p = Prop(seed=len(sid.split("_In")[0].split("_Door")[0]))
            BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
            export(p.to_object("SM_" + sid.replace("DA_", "")))
        if not mk.flag("--no-preview"):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            objs = []
            y = 0.0
            for sid in ["DA_Structure_FightPosMGWood_InDeep_Cut", "DA_Structure_FightPosRifleConcrete_InShallow_Cut",
                        "DA_Structure_Bunker_InDeep_Cut", "DA_Structure_FightPosATWood_DoorDeep_Cut"]:
                r = ROWS[sid]
                p = Prop(seed=3)
                BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
                ob = p.to_object(sid)
                ob.location = (0, y - float(r["half_y_m"]), 2.0)
                y -= float(r["half_y_m"]) * 2 + 3.0
                objs.append(ob)
            mk.previews(objs[0], "Einbau", (0, y * 0.5, 1.5), abs(y) * 0.6,
                        {"oben": ((9, y * 0.5 + 2, 16), (0, y * 0.5, 1.0), 40),
                         "nah": ((5, -3.5, 5.5), (0, -2.0, 0.8), 40)})
        return
    if mk.flag("--fw5"):
        ids = ["DA_Structure_Bunker", "DA_Structure_BunkerConcrete", "DA_Structure_Dugout"]
        ids += [k for k in BUILDERS if k.endswith("_Cut")]
        for sid in ids:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            r = ROWS[sid]
            p = Prop(seed=len(sid.replace("_Cut", "")))
            BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
            export(p.to_object("SM_" + sid.replace("DA_", "")))
        if not mk.flag("--no-preview"):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            objs = []
            y = 0.0
            for sid in ["DA_Structure_Bunker", "DA_Structure_Bunker_Cut", "DA_Structure_BunkerConcrete_Cut", "DA_Structure_Dugout",
                        "DA_Structure_Dugout_Cut", "DA_Structure_FightPosMGWood_Cut"]:
                r = ROWS[sid]
                p = Prop(seed=len(sid.replace("_Cut", "")))
                BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
                ob = p.to_object(sid)
                ob.location = (0, y - float(r["half_y_m"]), 2.0)   # angehoben: die Bodenplatte der Vorschau verdeckt sonst die Grube
                y -= float(r["half_y_m"]) * 2 + 2.5
                objs.append(ob)
            mk.previews(objs[0], "Eingegraben", (0, y * 0.5, 1.5), abs(y) * 0.6,
                        {"oben": ((10, y * 0.5 + 3, 18), (0, y * 0.5, 1.2), 40),
                         "schnitt": ((7, -10.5, 8), (0, -12.5, 1.0), 40),
                         "rueck": ((-12, y * 0.5 - 6, 7), (0, y * 0.5, 1.7), 34)})
        return
    if mk.flag("--fw"):
        ids = ["DA_Structure_Bunker", "DA_Structure_BunkerConcrete", "DA_Structure_FightPosRifleWood",
               "DA_Structure_FightPosRifleConcrete", "DA_Structure_FightPosMGWood", "DA_Structure_FightPosMGConcrete",
               "DA_Structure_FightPosATWood", "DA_Structure_FightPosATConcrete"]
        ids += [k for k in BUILDERS if k.startswith("DA_Structure_Trench") and ("End" in k or "Connector" in k or "Junction" in k)]
        for sid in ids:
            bpy.ops.wm.read_factory_settings(use_empty=True)
            r = ROWS[sid]
            p = Prop(seed=len(sid))
            BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
            export(p.to_object("SM_" + sid.replace("DA_", "")))
        if not mk.flag("--no-preview"):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            objs = []
            y = 0.0
            for sid in ids[:8]:
                r = ROWS[sid]
                p = Prop(seed=len(sid))
                BUILDERS[sid](p, float(r["half_x_m"]), float(r["half_y_m"]), float(r["height_m"]))
                ob = p.to_object(sid)
                ob.location = (0, y - float(r["half_y_m"]), 0)
                y -= float(r["half_y_m"]) * 2 + 2.5
                objs.append(ob)
            mk.previews(objs[0], "Kampfstaende", (0, y * 0.5, 0.6), abs(y) * 0.6,
                        {"front": ((16, y * 0.5 + 6, 6), (0, y * 0.5, 0.5), 30),
                         "rueck": ((-12, y * 0.5 - 8, 6), (0, y * 0.5, 0.5), 30),
                         "nah": ((7, -2.0, 2.6), (0, -4.5, 0.5), 30)})
        return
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
