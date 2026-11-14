"""Kapitel FM, FM-4: Teilebaukasten fuer Fahrzeugmodelle in Blender (4.2 LTS).

Wird von den Fahrzeugskripten (build_<fahrzeug>.py) und von build_parts.py (Einzelpruefung der Teile) geladen:

    import sys; sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
    import milkit

Inhalt:
  - Kit: Bauwerkzeuge (konvexe Koerper mit Fasen, Quader, Zylinder/Kegel, Profilkoerper, Zahnscheiben)
  - Teile: Rad, Laufrolle, Treibrad, Leitrad, Stuetzrolle, Kette, Seitenschuerze, Rohr, Waffenstation,
    Maschinengewehr, Nebelwurfanlage, Luken, Winkelspiegel, Staukasten, Korb, Leuchten, Haken, Antennenfuss,
    Bolzenreihe, Gitter, Rotor, Stummelfluegel
  - Verarbeitung (finish): zusammenfuegen, verdeckte Flaechen entfernen, Dreiecke, UV 0 (1 je Meter) und UV 1
    (eindeutig, Kleinteile gewichtet), gewichtete Normalen, Detailkarte backen (R = Verdeckung, G = Kanten),
    Vorschau, Stationen abtrennen, FBX mit Sockets ausgeben

Konventionen (wie MilModelCheck sie prueft): X nach vorn, Y nach links, Z nach oben, Meter, Ursprung Bodenmitte.
Werkstoffplaetze 0 "Lack", 1 "Glas". Jedes Teil haengt sich mit seinem Bezugspunkt an die uebergebene Lage:
Raeder an die Achsmitte, Rohre an den Rohransatz, Stationen an den Drehpunkt, Aufbauten mit der Unterseite auf die
Flaeche. Einzelpruefung der Teile: build_parts.py.
"""

import math
import os
import sys
import time

import bmesh
import bpy
from mathutils import Matrix, Vector

PROJECT = "D:/MilSimClaude"
SOURCE_DIR = PROJECT + "/Data/Art/Vehicles/Source"
WORK_DIR = PROJECT + "/Saved/Blender"

PAINT, GLASS = 0, 1
_T0 = time.time()
_NAME = "MilKit"


def set_log_name(name):
    global _NAME
    _NAME = name


def log(msg):
    print("[MilSim {} {:6.1f}s] {}".format(_NAME, time.time() - _T0, msg), flush=True)


def args():
    return sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def arg(name, default):
    a = args()
    if name in a:
        i = a.index(name)
        return type(default)(a[i + 1]) if i + 1 < len(a) else default
    return default


def flag(name):
    return name in args()


def rot(axis, deg):
    return Matrix.Rotation(math.radians(deg), 3, axis)


# ================================================================== Bauwerkzeuge

class Kit:
    """Erzeugt Teile als eigene Objekte mit Fasen; join() fuegt sie zu einem Modell zusammen.

    weight: Anteil an der Detailkarte (Kantenlaenge der UV-Insel). Kleinteile in grosser Zahl (Stollen, Muttern,
            Bolzen, Kettenglieder) bekommen weniger, damit Wanne und Aufbau scharf werden.
    part:   0 = Wanne, 1 + i = Waffenstation i (dreht im Spiel, eigene FBX-Datei)
    """

    def __init__(self, materials):
        self.materials = materials
        self.objects = []
        self.collection = bpy.context.scene.collection
        self.weight = 1.0
        self.part = 0

    # -- Rahmen fuer Gewicht und Teil
    class _Scope:
        def __init__(self, kit, weight=None, part=None):
            self.kit, self.weight, self.part = kit, weight, part

        def __enter__(self):
            self.saved = (self.kit.weight, self.kit.part)
            if self.weight is not None:
                self.kit.weight = self.weight
            if self.part is not None:
                self.kit.part = self.part
            return self.kit

        def __exit__(self, *exc):
            self.kit.weight, self.kit.part = self.saved

    def scope(self, weight=None, part=None):
        return Kit._Scope(self, weight, part)

    def finish(self, name, bm, mat, bevel, segments, limit_deg=30.0):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        for m in self.materials:
            me.materials.append(m)
        me.polygons.foreach_set("material_index", [mat] * len(me.polygons))
        attr = me.attributes.new("uv_weight", "FLOAT", "FACE")
        attr.data.foreach_set("value", [self.weight] * len(me.polygons))
        part = me.attributes.new("part", "INT", "FACE")
        part.data.foreach_set("value", [self.part] * len(me.polygons))
        ob = bpy.data.objects.new(name, me)
        self.collection.objects.link(ob)
        if bevel > 0.0:
            mod = ob.modifiers.new("Fase", "BEVEL")
            mod.width = bevel
            mod.segments = segments
            mod.limit_method = "ANGLE"
            mod.angle_limit = math.radians(limit_deg)
            mod.use_clamp_overlap = True
        self.objects.append(ob)
        return ob

    def hull(self, name, points, bevel=0.012, segments=2, mat=PAINT):
        """Konvexer Koerper aus Eckpunkten - fuer Panzerformen (schraege Platten) das einfachste Werkzeug."""
        bm = bmesh.new()
        for p in points:
            bm.verts.new(p)
        bmesh.ops.convex_hull(bm, input=bm.verts[:], use_existing_faces=False)
        for v in [v for v in bm.verts if not v.link_faces]:
            bm.verts.remove(v)
        bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(0.5), verts=bm.verts[:], edges=bm.edges[:])
        return self.finish(name, bm, mat, bevel, segments)

    def box(self, name, center, size, bevel=0.008, segments=2, mat=PAINT, rot=None):
        c = Vector(center)
        h = Vector(size) * 0.5
        r = rot if rot is not None else Matrix.Identity(3)
        pts = [c + r @ Vector((sx * h.x, sy * h.y, sz * h.z)) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
        return self.hull(name, pts, bevel, segments, mat)

    def cylinder(self, name, center, radius, length, axis="Z", segments=24, bevel=0.004, mat=PAINT, rot=None,
                 radius2=None):
        """Zylinder bzw. Kegelstumpf (radius2) um die Mitte; axis X/Y/Z, rot dreht zusaetzlich."""
        bm = bmesh.new()
        align = {"X": Matrix.Rotation(math.radians(90), 4, "Y"),
                 "Y": Matrix.Rotation(math.radians(-90), 4, "X"),
                 "Z": Matrix.Identity(4)}[axis]
        extra = rot.to_4x4() if rot is not None else Matrix.Identity(4)
        m = Matrix.Translation(center) @ extra @ align
        bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segments, radius1=radius,
                              radius2=radius if radius2 is None else radius2, depth=length, matrix=m)
        return self.finish(name, bm, mat, bevel, 1)

    def prism(self, name, profile_xz, y0, y1, bevel=0.01, segments=2, mat=PAINT):
        """Profilkoerper: Umriss in der XZ-Ebene (beliebig, auch nicht konvex), von y0 bis y1 ausgezogen."""
        bm = bmesh.new()
        a = [bm.verts.new((x, y0, z)) for x, z in profile_xz]
        b = [bm.verts.new((x, y1, z)) for x, z in profile_xz]
        n = len(profile_xz)
        bm.faces.new(a)
        bm.faces.new(list(reversed(b)))
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((a[i], a[j], b[j], b[i]))
        return self.finish(name, bm, mat, bevel, segments)

    def toothed_disc(self, name, center, r_root, r_tip, width, teeth, axis_side=1, mat=PAINT):
        """Zahnscheibe (Treibrad) um die Y-Achse: Zaehne als Trapeze im Umriss."""
        prof = []
        for k in range(teeth):
            a0 = 2 * math.pi * k / teeth
            step = 2 * math.pi / teeth
            for frac, r in ((0.0, r_root), (0.30, r_tip), (0.55, r_tip), (0.85, r_root)):
                a = a0 + frac * step
                prof.append((r * math.cos(a), r * math.sin(a)))
        bm = bmesh.new()
        hw = width * 0.5
        a = [bm.verts.new((center[0] + x, center[1] - hw, center[2] + z)) for x, z in prof]
        b = [bm.verts.new((center[0] + x, center[1] + hw, center[2] + z)) for x, z in prof]
        bm.faces.new(a)
        bm.faces.new(list(reversed(b)))
        for i in range(len(prof)):
            j = (i + 1) % len(prof)
            bm.faces.new((a[i], a[j], b[j], b[i]))
        return self.finish(name, bm, mat, 0.004, 1)

    def join(self, name):
        bpy.ops.object.select_all(action="DESELECT")
        for ob in self.objects:
            ob.select_set(True)
        bpy.context.view_layer.objects.active = self.objects[0]
        bpy.ops.object.convert(target="MESH")      # Fasen anwenden
        bpy.ops.object.join()
        ob = bpy.context.view_layer.objects.active
        ob.name = name
        ob.data.name = name
        return ob


# ================================================================== Teile: Fahrwerk

def wheel(kit, name, center, side, r_out=0.60, r_in=0.36, width=0.40, blocks=30):
    """Luftreifen mit Pfeilprofil, Felge, Nabe, Muttern. Bezug: Achsmitte. side = +1 links, -1 rechts.
    Achtung: die Stollen ragen 2,4 cm ueber r_out - Achshoehe = r_out + 0.024."""
    cx, cy, cz = center
    hw = width * 0.5
    with kit.scope(weight=0.3):
        bm = bmesh.new()
        prof = [(r_in, -hw * 0.80), (r_in + 0.05, -hw * 0.95), (r_out - 0.10, -hw), (r_out - 0.04, -hw * 0.96),
                (r_out - 0.01, -hw * 0.85), (r_out, -hw * 0.60), (r_out, hw * 0.60), (r_out - 0.01, hw * 0.85),
                (r_out - 0.04, hw * 0.96), (r_out - 0.10, hw), (r_in + 0.05, hw * 0.95), (r_in, hw * 0.80)]
        verts = [bm.verts.new((0.0, a, rr)) for rr, a in prof]
        edges = [bm.edges.new((verts[i], verts[(i + 1) % len(verts)])) for i in range(len(verts))]
        bmesh.ops.spin(bm, geom=verts + edges, cent=(0, 0, 0), axis=(0, 1, 0), dvec=(0, 0, 0),
                       angle=2 * math.pi, steps=64, use_merge=True, use_duplicate=False)
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
        for k in range(blocks):
            for row, ay in ((0, -hw * 0.32), (1, hw * 0.32)):
                ang = 2 * math.pi * (k + 0.5 * row) / blocks
                m = (Matrix.Rotation(ang, 4, "Y") @ Matrix.Translation((0.0, ay, r_out + 0.012)) @
                     Matrix.Rotation(math.radians(28 if row else -28), 4, "Z") @
                     Matrix.Diagonal((0.075 * r_out / 0.6, hw * 0.85, 0.024, 1.0)))
                bmesh.ops.create_cube(bm, size=1.0, matrix=m)
        bmesh.ops.translate(bm, verts=bm.verts[:], vec=(cx, cy, cz))
        kit.finish(name + "_Reifen", bm, PAINT, 0.006, 1, limit_deg=40)
    out = side * hw
    with kit.scope(weight=0.5):
        kit.cylinder(name + "_Felge", (cx, cy + side * 0.02, cz), r_in + 0.01, width * 0.80, "Y", 32, 0.008)
        kit.cylinder(name + "_Felgenring", (cx, cy + out * 0.80, cz), r_in - 0.02, 0.03, "Y", 32, 0.006)
        kit.cylinder(name + "_Nabe", (cx, cy + out * 0.80 + side * 0.05, cz), r_in * 0.42, 0.10, "Y", 24, 0.01)
        kit.cylinder(name + "_Kappe", (cx, cy + out * 0.80 + side * 0.11, cz), r_in * 0.2, 0.04, "Y", 16, 0.008)
        for n in range(10):
            a = 2 * math.pi * n / 10
            kit.cylinder(name + "_Mutter{}".format(n),
                         (cx + r_in * 0.32 * math.cos(a), cy + out * 0.80 + side * 0.11, cz + r_in * 0.32 * math.sin(a)),
                         0.02, 0.035, "Y", 6, 0.0)
        kit.cylinder(name + "_Ventil", (cx, cy + out * 0.80 + side * 0.08, cz + r_in * 0.6), 0.018, 0.10, "Y", 8, 0.0)


def road_wheel(kit, name, center, side, r=0.35, width=0.32, dual=True):
    """Laufrolle (Kettenfahrzeug), doppelt mit Spalt fuer die Fuehrungszaehne. Bezug: Achsmitte."""
    cx, cy, cz = center
    halves = (-1, 1) if dual else (0,)
    part_w = width * (0.42 if dual else 1.0)
    with kit.scope(weight=0.45):
        for h in halves:
            y = cy + h * width * 0.29
            kit.cylinder(name + "_Gummi", (cx, y, cz), r, part_w, "Y", 36, 0.012)
            kit.cylinder(name + "_Scheibe", (cx, y + side * part_w * 0.08, cz), r * 0.82, part_w * 0.95, "Y", 36, 0.008)
        kit.cylinder(name + "_Nabe", (cx, cy + side * width * 0.5, cz), r * 0.3, 0.08, "Y", 20, 0.008)
        for n in range(6):
            a = 2 * math.pi * n / 6
            kit.cylinder(name + "_Mutter{}".format(n), (cx + r * 0.2 * math.cos(a), cy + side * (width * 0.5 + 0.04),
                                                         cz + r * 0.2 * math.sin(a)), 0.015, 0.03, "Y", 6, 0.0)


def sprocket(kit, name, center, side, r=0.33, width=0.30, teeth=12):
    """Treibrad: zwei Zahnkraenze und Nabe. Bezug: Achsmitte."""
    cx, cy, cz = center
    with kit.scope(weight=0.45):
        for h in (-1, 1):
            kit.toothed_disc(name + "_Kranz", (cx, cy + h * width * 0.3, cz), r * 0.86, r, 0.05, teeth)
        kit.cylinder(name + "_Koerper", (cx, cy, cz), r * 0.8, width * 0.7, "Y", 32, 0.01)
        kit.cylinder(name + "_Nabe", (cx, cy + side * width * 0.45, cz), r * 0.4, 0.12, "Y", 24, 0.01)


def idler(kit, name, center, side, r=0.30, width=0.30):
    road_wheel(kit, name, center, side, r, width, dual=True)


def return_roller(kit, name, center, side, r=0.09, width=0.22):
    with kit.scope(weight=0.45):
        kit.cylinder(name, center, r, width, "Y", 20, 0.006)
        kit.cylinder(name + "_Nabe", (center[0], center[1] + side * width * 0.55, center[2]), r * 0.5, 0.05, "Y", 12, 0.0)


def _convex_hull_2d(points):
    pts = sorted(set(points))
    if len(pts) <= 2:
        return pts

    def cross(o, a, b):
        return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    lower, upper = [], []
    for p in pts:
        while len(lower) >= 2 and cross(lower[-2], lower[-1], p) <= 0:
            lower.pop()
        lower.append(p)
    for p in reversed(pts):
        while len(upper) >= 2 and cross(upper[-2], upper[-1], p) <= 0:
            upper.pop()
        upper.append(p)
    return lower[:-1] + upper[:-1]


def track(kit, name, y, width, circles, pitch=0.16, thickness=0.07, sag=0.0):
    """Kette um die Raeder: circles = [(x, z, r), ...] (Treibrad, Laufrollen, Leitrad, Stuetzrollen).
    Die Mittellinie ist die konvexe Huelle der um die halbe Kettendicke vergroesserten Kreise; darauf liegen
    Glieder im Abstand pitch, je mit Steg (aussen) und Fuehrungszahn (innen, jedes zweite Glied)."""
    pts = []
    for (x, z, r) in circles:
        rr = r + thickness * 0.5
        for k in range(48):
            a = 2 * math.pi * k / 48
            pts.append((round(x + rr * math.cos(a), 5), round(z + rr * math.sin(a), 5)))
    hull = _convex_hull_2d(pts)
    # gleichmaessig abtasten
    segs = []
    total = 0.0
    for i in range(len(hull)):
        a, b = Vector((hull[i][0], hull[i][1])), Vector((hull[(i + 1) % len(hull)][0], hull[(i + 1) % len(hull)][1]))
        segs.append((a, b, (b - a).length))
        total += (b - a).length
    count = max(int(total / pitch), 8)
    step = total / count
    cx = sum(p[0] for p in hull) / len(hull)
    cz = sum(p[1] for p in hull) / len(hull)
    bm = bmesh.new()
    with kit.scope(weight=0.25):
        s_pos, seg_i, seg_start = 0.0, 0, 0.0
        for k in range(count):
            target = k * step
            while seg_i < len(segs) - 1 and target > seg_start + segs[seg_i][2]:
                seg_start += segs[seg_i][2]
                seg_i += 1
            a, b, ln = segs[seg_i]
            t = (b - a).normalized() if ln > 0 else Vector((1, 0))
            p = a + (b - a) * ((target - seg_start) / ln if ln > 0 else 0)
            n = Vector((-t.y, t.x))
            if n.dot(Vector((p.x - cx, p.y - cz))) < 0:
                n = -n
            X = Vector((t.x, 0.0, t.y))
            Z = Vector((n.x, 0.0, n.y))
            Y = Z.cross(X)
            R = Matrix((X, Y, Z)).transposed().to_4x4()
            base = Matrix.Translation((p.x, y, p.y)) @ R
            bmesh.ops.create_cube(bm, size=1.0, matrix=base @ Matrix.Diagonal((pitch * 0.88, width, thickness * 0.6, 1)))
            # Steg aussen
            bmesh.ops.create_cube(bm, size=1.0, matrix=base @ Matrix.Translation((0, 0, thickness * 0.4)) @
                                  Matrix.Diagonal((pitch * 0.25, width * 0.9, thickness * 0.35, 1)))
            # Fuehrungszahn innen (jedes zweite Glied)
            if k % 2 == 0:
                bmesh.ops.create_cube(bm, size=1.0, matrix=base @ Matrix.Translation((0, 0, -thickness * 0.55)) @
                                      Matrix.Diagonal((pitch * 0.4, 0.05, thickness * 0.7, 1)))
        kit.finish(name, bm, PAINT, 0.005, 1, limit_deg=40)
    return count


def side_skirt(kit, name, x0, x1, z0, z1, y, side, panels=4, thickness=0.03, bolts=True):
    """Seitenschuerze aus Einzelplatten mit Bolzen; y = Aussenflaeche der Kette."""
    ln = (x1 - x0) / panels
    for i in range(panels):
        cx = x1 - (i + 0.5) * ln
        kit.box(name + "_Platte", (cx, y + side * thickness * 0.5, (z0 + z1) * 0.5), (ln - 0.01, thickness, z1 - z0), 0.006)
        if bolts:
            bolt_row(kit, name + "_Bolzen", cx - ln * 0.4, cx + ln * 0.4, z1 - 0.05, y + side * thickness, side, 3)


# ================================================================== Teile: Aufbau und Ausstattung

def bolt_row(kit, name, x0, x1, z, y, side, n, r=0.016):
    with kit.scope(weight=0.5):
        for k in range(n):
            x = x0 + (x1 - x0) * (k / max(n - 1, 1))
            kit.cylinder(name, (x, y + side * 0.01, z), r, 0.02, "Y", 8, 0.0)


def grille(kit, name, center, size, side, slats=8):
    """Kuehlergitter an einer Seitenwand (Normale +-Y): Rahmen und schraege Lamellen."""
    cx, cy, cz = center
    kit.box(name + "_Rahmen", (cx, cy + side * 0.02, cz), (size[0], 0.04, size[1]), 0.008)
    for k in range(slats):
        x = cx - size[0] * 0.4 + k * (size[0] * 0.8 / max(slats - 1, 1))
        kit.box(name + "_Lamelle", (x, cy + side * 0.045, cz), (0.025, 0.03, size[1] * 0.82), 0.0, rot=rot("Z", 30))


def deck_grille(kit, name, center, size, slats=10):
    """Lueftungsgitter auf dem Motordeck (Normale +Z)."""
    cx, cy, cz = center
    kit.box(name + "_Rahmen", (cx, cy, cz + 0.015), (size[0], size[1], 0.03), 0.006)
    for k in range(slats):
        x = cx - size[0] * 0.42 + k * (size[0] * 0.84 / max(slats - 1, 1))
        kit.box(name + "_Lamelle", (x, cy, cz + 0.035), (0.03, size[1] * 0.9, 0.02), 0.0, rot=rot("Y", 25))


def hatch_round(kit, name, center, r=0.33, handle=True):
    """Runde Luke; center = Mitte auf der Dachflaeche."""
    cx, cy, cz = center
    kit.cylinder(name + "_Ring", (cx, cy, cz + 0.015), r + 0.07, 0.03, "Z", 32, 0.006)
    kit.cylinder(name, (cx, cy, cz + 0.035), r, 0.05, "Z", 32, 0.008)
    if handle:
        kit.box(name + "_Griff", (cx, cy, cz + 0.075), (r * 0.6, 0.03, 0.03), 0.004)
    kit.cylinder(name + "_Scharnier", (cx - r, cy, cz + 0.04), 0.03, r * 0.8, "Y", 12, 0.0)


def hatch_rect(kit, name, center, size):
    cx, cy, cz = center
    kit.box(name, (cx, cy, cz + 0.02), (size[0], size[1], 0.04), 0.008)
    kit.cylinder(name + "_Scharnier", (cx - size[0] * 0.5 + 0.03, cy, cz + 0.04), 0.03, size[1] * 0.8, "Y", 12, 0.0)


def periscope(kit, name, pos, yaw_deg=0.0, size=(0.12, 0.17, 0.10)):
    """Winkelspiegel: Kopf mit Glas nach vorn (in Blickrichtung yaw)."""
    r = rot("Z", yaw_deg)
    p = Vector(pos)
    kit.box(name, p + Vector((0, 0, size[2] * 0.5)), size, 0.005, rot=r)
    kit.box(name + "_Glas", p + r @ Vector((size[0] * 0.5 + 0.004, 0, size[2] * 0.55)),
            (0.01, size[1] * 0.8, size[2] * 0.55), 0.0, mat=GLASS, rot=r)


def periscope_ring(kit, name, center, radius, count=6, start_deg=-60.0, step_deg=36.0):
    for k in range(count):
        a = start_deg + k * step_deg
        p = Vector(center) + Vector((radius * math.cos(math.radians(a)), radius * math.sin(math.radians(a)), 0))
        periscope(kit, name, p, a, (0.09, 0.13, 0.09))


def stowage_box(kit, name, center, size, lid=True):
    """Staukasten mit Deckelkante; center = Mitte der Unterseite."""
    cx, cy, cz = center
    kit.box(name, (cx, cy, cz + size[2] * 0.5), size, 0.012)
    if lid:
        kit.box(name + "_Deckel", (cx, cy, cz + size[2] + 0.01), (size[0] + 0.02, size[1] + 0.02, 0.02), 0.006)


def basket(kit, name, center, size, bars=6, r=0.015):
    """Gitterkorb (Turmkorb, Gepaeckkorb) aus Rohren; center = Mitte der Unterseite."""
    cx, cy, cz = center
    lx, ly, lz = size
    with kit.scope(weight=0.6):
        kit.box(name + "_Boden", (cx, cy, cz + 0.01), (lx, ly, 0.02), 0.004)
        for z in (cz + lz * 0.5, cz + lz):
            for sy in (-1, 1):
                kit.cylinder(name + "_Laengsrohr", (cx, cy + sy * ly * 0.5, z), r, lx, "X", 10, 0.0)
            for sx in (-1, 1):
                kit.cylinder(name + "_Querrohr", (cx + sx * lx * 0.5, cy, z), r, ly, "Y", 10, 0.0)
        for k in range(bars):
            x = cx - lx * 0.5 + lx * k / max(bars - 1, 1)
            for sy in (-1, 1):
                kit.cylinder(name + "_Stab", (x, cy + sy * ly * 0.5, cz + lz * 0.5), r, lz, "Z", 8, 0.0)


def light_cluster(kit, name, center, facing=1, lamps=2):
    """Leuchtengruppe mit Gehaeuse; facing = +1 nach vorn (Scheinwerfer), -1 nach hinten."""
    cx, cy, cz = center
    kit.box(name + "_Gehaeuse", (cx, cy, cz), (0.16, 0.30, 0.15), 0.01)
    for k in range(lamps):
        dy = (k - (lamps - 1) * 0.5) * 0.14
        kit.cylinder(name + "_Glas", (cx + facing * 0.085, cy + dy, cz), 0.05, 0.02, "X", 16, 0.0, mat=GLASS)


def tow_hook(kit, name, center, facing=1):
    cx, cy, cz = center
    kit.box(name, (cx, cy, cz), (0.16, 0.07, 0.14), 0.01)
    kit.cylinder(name + "_Bolzen", (cx + facing * 0.04, cy, cz), 0.025, 0.12, "Y", 10, 0.0)


def antenna_base(kit, name, center, stub=0.12):
    cx, cy, cz = center
    kit.cylinder(name, (cx, cy, cz + 0.06), 0.05, 0.12, "Z", 16, 0.006)
    kit.cylinder(name + "_Stumpf", (cx, cy, cz + 0.12 + stub * 0.5), 0.012, stub, "Z", 8, 0.0)


def smoke_launchers(kit, name, center, side, count=4, tilt=-40.0, spread=12.0, tube_len=0.18):
    """Nebelwurfanlage: Fuss und Rohrbuendel, nach vorn oben und aussen gerichtet; center = Mitte der Unterseite."""
    cx, cy, cz = center
    kit.box(name + "_Fuss", (cx, cy, cz + 0.04), (0.26, 0.22, 0.08), 0.006)
    for k in range(count):
        r = rot("Y", tilt) @ rot("Z", side * (20 + spread * k))
        kit.cylinder(name + "_Rohr", (cx - 0.05 + 0.06 * (k % 2), cy + side * (-0.09 + 0.06 * k), cz + 0.14),
                     0.035, tube_len, "X", 12, 0.004, rot=r)


def mirror(kit, name, center, side):
    cx, cy, cz = center
    kit.cylinder(name + "_Arm", (cx, cy - side * 0.08, cz - 0.1), 0.012, 0.25, "Z", 8, 0.0)
    kit.box(name, (cx, cy, cz), (0.03, 0.14, 0.2), 0.004)


# ================================================================== Teile: Bewaffnung

def gun_barrel(kit, name, origin, length, caliber_mm, sleeve=True, fume=None, brake=False, pitch_deg=0.0):
    """Rohr ab dem Rohransatz origin entlang +X (pitch_deg hebt die Muendung).
    fume = (Lage als Anteil der Laenge, Laenge m) fuer einen Rauchabsauger. Liefert die Muendung."""
    r = max(caliber_mm * 0.001 * 0.85, 0.022)
    o = Vector(origin)
    R = rot("Y", -pitch_deg)
    d = R @ Vector((1, 0, 0))

    def at(s):
        return o + d * s
    kit.cylinder(name, at(length * 0.5), r, length, "X", 24, 0.0, rot=R)
    if sleeve and caliber_mm >= 60:
        for k in range(3):
            s = length * (0.15 + 0.25 * k)
            kit.cylinder(name + "_Mantel", at(s + length * 0.1), r * 1.12, length * 0.19, "X", 24, 0.004, rot=R)
    if fume:
        kit.cylinder(name + "_Rauchabsauger", at(length * fume[0]), r * 1.55, fume[1], "X", 24, 0.01, rot=R)
    if brake:
        kit.cylinder(name + "_Muendungsbremse", at(length - r * 2.0), r * 1.6, r * 4.0, "X", 8, 0.006, rot=R)
    elif caliber_mm < 60:
        kit.cylinder(name + "_Feuerdaempfer", at(length - 0.06), r * 1.45, 0.12, "X", 16, 0.003, rot=R)
    else:
        kit.cylinder(name + "_Muendung", at(length - 0.05), r * 1.18, 0.10, "X", 24, 0.004, rot=R)
    return at(length)


def machine_gun(kit, name, origin, length=1.0, caliber_mm=12.7):
    """Maschinengewehr: Gehaeuse hinter dem Rohransatz origin, Rohr nach vorn. Liefert die Muendung."""
    o = Vector(origin)
    kit.box(name + "_Gehaeuse", o + Vector((-0.3, 0, 0)), (0.6, 0.11, 0.12), 0.008)
    kit.box(name + "_Griff", o + Vector((-0.25, 0, 0.08)), (0.18, 0.025, 0.03), 0.004)
    kit.cylinder(name + "_Kuehlmantel", o + Vector((0.18, 0, 0)), 0.03, 0.36, "X", 16, 0.003)
    return gun_barrel(kit, name + "_Rohr", o, length, caliber_mm, sleeve=False)


def rws(kit, name, C, caliber_mm=12.7, gun_len=1.05):
    """Fernbediente Waffenstation, Drehpunkt C auf dem Dach. Hoehe ueber C: 0,32 m.
    Liefert (Rohransatz, Muendung)."""
    kit.cylinder(name + "_Drehkranz", C + Vector((0, 0, 0.03)), 0.32, 0.06, "Z", 32, 0.006)
    pts = []
    for s in (-1, 1):
        pts += [C + Vector((-0.30, s * 0.25, 0.06)), C + Vector((0.25, s * 0.25, 0.06)),
                C + Vector((0.32, s * 0.18, 0.12)), C + Vector((-0.30, s * 0.25, 0.18)),
                C + Vector((0.22, s * 0.22, 0.18))]
    kit.hull(name + "_Sockel", pts, 0.01, 2)
    for dy in (-0.30, 0.04):
        kit.box(name + "_Wiegenarm", C + Vector((0.05, dy, 0.25)), (0.22, 0.05, 0.14), 0.006)
    kit.cylinder(name + "_Schildzapfen", C + Vector((0.05, -0.13, 0.25)), 0.03, 0.40, "Y", 12, 0.0)
    kit.box(name + "_Waffengehaeuse", C + Vector((0.10, -0.13, 0.25)), (0.75, 0.13, 0.13), 0.008)
    kit.box(name + "_Tragegriff", C + Vector((0.18, -0.13, 0.305)), (0.20, 0.025, 0.03), 0.004)
    gun = C + Vector((0.475, -0.13, 0.25))
    kit.cylinder(name + "_Rohr", gun + Vector((gun_len * 0.5, 0, 0)), 0.022, gun_len, "X", 16, 0.0)
    kit.cylinder(name + "_Kuehlmantel", gun + Vector((0.20, 0, 0)), 0.032, 0.36, "X", 16, 0.003)
    kit.cylinder(name + "_Feuerdaempfer", gun + Vector((gun_len + 0.05, 0, 0)), 0.032, 0.12, "X", 16, 0.003)
    kit.box(name + "_Munitionskasten", C + Vector((0.00, 0.13, 0.22)), (0.30, 0.14, 0.16), 0.008)
    kit.box(name + "_Sensorkopf", C + Vector((0.02, 0.29, 0.20)), (0.32, 0.18, 0.24), 0.012)
    kit.box(name + "_Sensorfenster", C + Vector((0.18, 0.26, 0.23)), (0.012, 0.09, 0.08), 0.0, mat=GLASS)
    kit.box(name + "_Sensorfenster", C + Vector((0.18, 0.33, 0.16)), (0.012, 0.07, 0.06), 0.0, mat=GLASS)
    return gun, gun + Vector((gun_len + 0.11, 0, 0))


def sight_head(kit, name, center, size=(0.30, 0.28, 0.32), window_side=1):
    """Kommandanten-/Richtschuetzen-Optik: Kopf mit Fenster nach vorn; center = Mitte der Unterseite."""
    cx, cy, cz = center
    kit.cylinder(name + "_Fuss", (cx, cy, cz + 0.05), size[1] * 0.45, 0.10, "Z", 24, 0.006)
    kit.box(name, (cx, cy, cz + 0.10 + size[2] * 0.5), size, 0.015)
    kit.box(name + "_Fenster", (cx + size[0] * 0.5 + 0.004, cy, cz + 0.10 + size[2] * 0.55),
            (0.012, size[1] * 0.75, size[2] * 0.45), 0.0, mat=GLASS)


# ================================================================== Teile: Hubschrauber

def rotor(kit, name, hub, radius, blades=4, chord=0.5, start_deg=45.0, mast=0.5):
    """Hauptrotor: Mast (gehoert zur Zelle) und Nabe mit Blaettern in der Ebene z = hub.z. Nabe und Blaetter liegen im
    Teil ROTOR_PART (dreht im Spiel), sofern der Aufrufer nichts anderes setzt. Liefert den Nabenpunkt."""
    h = Vector(hub)
    if mast > 0:
        kit.cylinder(name + "_Mast", h + Vector((0, 0, -mast * 0.5)), 0.12, mast, "Z", 20, 0.01)
    part = ROTOR_PART if kit.part == 0 else kit.part
    with kit.scope(part=part):
        kit.cylinder(name + "_Nabe", h, 0.35, 0.18, "Z", 24, 0.015)
        with kit.scope(weight=0.7):
            for k in range(blades):
                a = start_deg + 360.0 * k / blades
                r = rot("Z", a)
                kit.box(name + "_Blatt", h + r @ Vector((radius * 0.5 + 0.2, 0, 0.02)), (radius - 0.4, chord, 0.05), 0.008, rot=r)
    return h


def stub_wing(kit, name, root, side, span, chord, pylons=2):
    """Stummelfluegel mit Lastentraegern; root = Fluegelwurzel am Rumpf."""
    rx, ry, rz = root
    kit.box(name, (rx, ry + side * span * 0.5, rz), (chord, span, 0.12), 0.02, rot=rot("X", side * -4))
    for k in range(pylons):
        y = ry + side * span * (0.35 + 0.5 * k / max(pylons - 1, 1))
        kit.box(name + "_Pylon", (rx, y, rz - 0.15), (chord * 0.6, 0.08, 0.2), 0.008)
        kit.cylinder(name + "_Werfer", (rx + 0.1, y, rz - 0.38), 0.17, 1.4, "X", 16, 0.01)


# ================================================================== Verarbeitung

def remove_hidden_faces(ob, gap=0.002):
    """Flaechen entfernen, die auf einer anderen Flaeche aufliegen (Unterseiten von Aufbauten, Innenseiten von
    Platten): Mittelpunkt einen halben Millimeter vor die Flaeche, gibt es dort in gap eine Gegenflaeche (Normale
    entgegengesetzt), ist die Flaeche unsichtbar. Spart Flaeche auf der Detailkarte und Dreiecke."""
    from mathutils.bvhtree import BVHTree
    me = ob.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bm.faces.ensure_lookup_table()
    tree = BVHTree.FromBMesh(bm)
    dead = []
    def covered(f, p):
        for (co, normal, index, dist) in tree.find_nearest_range(p + f.normal * 0.0005, gap):
            if index != f.index and normal.dot(f.normal) < -0.9:
                return True
        return False

    for f in bm.faces:
        n = f.normal
        if n.length < 0.5 or f.calc_area() < 1e-6:
            continue
        # Spieltest 2026-11-14 (K7-1): nur ganz bedeckte Flaechen - Mitte UND jede Ecke (leicht nach innen geruckt)
        # muessen eine Gegenflaeche haben. Vorher genuegte die Mitte: ein Markierungsstreifen auf der Mittellinie des
        # Flugdecks loeschte das ganze Deck, das Schiff wurde durchsichtig.
        c = f.calc_center_median()
        if all(covered(f, c + (v.co - c) * 0.97) for v in f.verts) and covered(f, c):
            dead.append(f)
    bmesh.ops.delete(bm, geom=dead, context="FACES")
    bm.to_mesh(me)
    bm.free()
    log("{} verdeckte Flaechen entfernt".format(len(dead)))
    return len(dead)


def weight_islands(me):
    from bpy_extras import bmesh_utils
    bm = bmesh.new()
    bm.from_mesh(me)
    uv = bm.loops.layers.uv["Bake"]
    wl = bm.faces.layers.float.get("uv_weight")
    scaled = 0
    for faces in bmesh_utils.bmesh_linked_uv_islands(bm, uv):
        w = max(f[wl] for f in faces)
        if abs(w - 1.0) < 1e-3:
            continue
        loops = [l for f in faces for l in f.loops]
        c = sum((l[uv].uv for l in loops), Vector((0.0, 0.0))) / len(loops)
        for l in loops:
            l[uv].uv = c + (l[uv].uv - c) * w
        scaled += 1
    bm.to_mesh(me)
    bm.free()
    log("{} UV-Inseln verkleinert".format(scaled))


def project_uv0(bm, layer):
    """UV 0: Projektion je Dreieck auf die Hauptachse, 1 UV je Meter (Texeldichte 1024 px/m)."""
    for f in bm.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for loop in f.loops:
            co = loop.vert.co
            loop[layer].uv = (co.y, co.z) if ax == 0 else (co.x, co.z) if ax == 1 else (co.x, co.y)


def triangulate_and_uv(ob, pack=True):
    me = ob.data
    me.uv_layers.new(name="UVMap")
    me.uv_layers.new(name="Bake")
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    project_uv0(bm, bm.loops.layers.uv["UVMap"])
    bm.to_mesh(me)
    bm.free()
    me.uv_layers.active = me.uv_layers["Bake"]
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.002, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    if pack:
        weight_islands(me)
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(rotate=True, scale=True, margin=0.001)
        bpy.ops.object.mode_set(mode="OBJECT")
    if "uv_weight" in me.attributes:
        me.attributes.remove(me.attributes["uv_weight"])
    me.uv_layers.active = me.uv_layers["UVMap"]
    me.uv_layers["UVMap"].active_render = True


def shade(ob):
    """Glatt schattieren, Normalen nach Flaechengewicht: grosse Platten bleiben eben, Fasen runden die Kanten."""
    me = ob.data
    me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
    mod = ob.modifiers.new("Normalen", "WEIGHTED_NORMAL")
    mod.mode = "FACE_AREA"
    mod.weight = 50
    mod.keep_sharp = False
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.modifier_apply(modifier=mod.name)


def make_materials():
    paint = bpy.data.materials.new("Lack")
    paint.use_nodes = True
    glass = bpy.data.materials.new("Glas")
    glass.use_nodes = True
    g = glass.node_tree.nodes["Principled BSDF"]
    g.inputs["Base Color"].default_value = (0.01, 0.012, 0.015, 1)
    g.inputs["Roughness"].default_value = 0.05
    return paint, glass


def preview_paint(paint, image):
    """Vorschau-Lack: oliv, abgedunkelt mit der Verdeckung, aufgehellte Kanten - zeigt, ob das Backen stimmt."""
    nt = paint.node_tree
    nodes, links = nt.nodes, nt.links
    bsdf = nodes["Principled BSDF"]
    bsdf.inputs["Roughness"].default_value = 0.55
    olive = (0.055, 0.065, 0.04, 1)
    if image is None:
        bsdf.inputs["Base Color"].default_value = olive
        return
    uv = nodes.new("ShaderNodeUVMap")
    uv.uv_map = "Bake"
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = image
    links.new(uv.outputs["UV"], tex.inputs["Vector"])
    sep = nodes.new("ShaderNodeSeparateColor")
    links.new(tex.outputs["Color"], sep.inputs["Color"])
    mul = nodes.new("ShaderNodeMix")
    mul.data_type = "RGBA"
    mul.blend_type = "MULTIPLY"
    mul.inputs["Factor"].default_value = 1.0
    mul.inputs[6].default_value = olive
    links.new(sep.outputs["Red"], mul.inputs[7])
    edge = nodes.new("ShaderNodeMix")
    edge.data_type = "RGBA"
    links.new(sep.outputs["Green"], edge.inputs["Factor"])
    links.new(mul.outputs[2], edge.inputs[6])
    edge.inputs[7].default_value = (0.2, 0.19, 0.17, 1)
    links.new(edge.outputs[2], bsdf.inputs["Base Color"])


def bake(ob, size, samples, path, name):
    """Detailkarte backen: R = Umgebungsverdeckung, G = Kantenmaske (Fasen-Shader gegen Flaechennormale)."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    image = bpy.data.images.new(name + "_Detail", size, size, alpha=False)
    image.colorspace_settings.name = "Non-Color"
    mat = bpy.data.materials.new("Backen")
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    nodes.clear()
    out = nodes.new("ShaderNodeOutputMaterial")
    emit = nodes.new("ShaderNodeEmission")
    ao = nodes.new("ShaderNodeAmbientOcclusion")
    ao.samples = 16
    ao.inputs["Distance"].default_value = 0.6
    bevel = nodes.new("ShaderNodeBevel")
    bevel.samples = 8
    bevel.inputs["Radius"].default_value = 0.02
    geo = nodes.new("ShaderNodeNewGeometry")
    dot = nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    links.new(bevel.outputs["Normal"], dot.inputs[0])
    links.new(geo.outputs["Normal"], dot.inputs[1])
    inv = nodes.new("ShaderNodeMath")
    inv.operation = "SUBTRACT"
    inv.inputs[0].default_value = 1.0
    links.new(dot.outputs["Value"], inv.inputs[1])
    gain = nodes.new("ShaderNodeMath")
    gain.operation = "MULTIPLY"
    gain.use_clamp = True
    gain.inputs[1].default_value = 6.0
    links.new(inv.outputs["Value"], gain.inputs[0])
    comb = nodes.new("ShaderNodeCombineColor")
    links.new(ao.outputs["AO"], comb.inputs["Red"])
    links.new(gain.outputs["Value"], comb.inputs["Green"])
    links.new(comb.outputs["Color"], emit.inputs["Color"])
    links.new(emit.outputs["Emission"], out.inputs["Surface"])
    target = nodes.new("ShaderNodeTexImage")
    target.image = image
    nodes.active = target
    target.select = True
    originals = list(ob.data.materials)
    for i in range(len(originals)):
        ob.data.materials[i] = mat
    ob.data.uv_layers.active = ob.data.uv_layers["Bake"]
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.bake(type="EMIT", margin=16, use_clear=True, uv_layer="Bake")
    for i, m in enumerate(originals):
        ob.data.materials[i] = m
    ob.data.uv_layers.active = ob.data.uv_layers["UVMap"]
    image.filepath_raw = path
    image.file_format = "PNG"
    image.save()
    return image


def add_sockets(ob, sockets, offset=Vector((0.0, 0.0, 0.0))):
    empties = []
    for name, p in sockets.items():
        e = bpy.data.objects.new("SOCKET_" + name, None)
        e.empty_display_type = "ARROWS"
        e.empty_display_size = 0.15
        e.location = Vector(p) - offset
        bpy.context.scene.collection.objects.link(e)
        e.parent = ob
        empties.append(e)
    return empties


def split_part(ob, part, pivot, name):
    """Flaechen mit Attribut part abtrennen (nach dem Backen: gleiche Detailkarte, gleiche Normalen); Ursprung in
    den Drehpunkt. None, wenn das Modell keine solchen Flaechen hat."""
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    bm = bmesh.from_edit_mesh(ob.data)
    layer = bm.faces.layers.int.get("part")
    for f in bm.faces:
        f.select_set(False)
    found = 0
    for f in bm.faces:
        if f[layer] == part:
            f.select_set(True)
            found += 1
    bm.select_flush_mode()
    bmesh.update_edit_mesh(ob.data)
    if found == 0:
        bpy.ops.object.mode_set(mode="OBJECT")
        return None
    bpy.ops.mesh.separate(type="SELECTED")
    bpy.ops.object.mode_set(mode="OBJECT")
    piece = [o for o in bpy.context.selected_objects if o != ob][0]
    piece.name = name
    piece.data.name = name
    piece.data.transform(Matrix.Translation(-Vector(pivot)))
    return piece


def export_fbx(path, ob, empties):
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    for e in empties:
        e.select_set(True)
    bpy.context.view_layer.objects.active = ob
    # Meter -> Unreal-Zentimeter ueber die Einheitenskala der Datei; X nach vorn bleibt X nach vorn
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"MESH", "EMPTY"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", use_mesh_modifiers=True,
                             add_leaf_bones=False, bake_anim=False, use_tspace=False, path_mode="STRIP")
    log("FBX geschrieben: {} ({} Dreiecke, {} Sockets)".format(os.path.basename(path), len(ob.data.polygons), len(empties)))


def bounds(ob):
    bb = [ob.matrix_world @ Vector(c) for c in ob.bound_box]
    lo = Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb)))
    hi = Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb)))
    return lo, hi


def previews(ob, prefix, target=(0.3, 0, 1.1), distance=12.0, extra=None):
    """Vorschaubilder (Cycles, CPU) nach Saved/Blender/<prefix>_<blick>.png."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 32
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1200, 675
    world = bpy.data.worlds.new("Himmel")
    world.use_nodes = True
    sky = world.node_tree.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "NISHITA"
    sky.sun_elevation = math.radians(35)
    sky.sun_rotation = math.radians(140)
    world.node_tree.links.new(sky.outputs["Color"], world.node_tree.nodes["Background"].inputs["Color"])
    world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.25
    scene.world = world
    scene.view_settings.exposure = -1.0
    ground = bpy.data.meshes.new("Boden")
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=60.0)
    bm.to_mesh(ground)
    bm.free()
    gmat = bpy.data.materials.new("Boden")
    gmat.use_nodes = True
    gmat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.18, 0.18, 0.18, 1)
    ground.materials.append(gmat)
    gob = bpy.data.objects.new("Boden", ground)
    scene.collection.objects.link(gob)
    aim = bpy.data.objects.new("Ziel", None)
    aim.location = target
    scene.collection.objects.link(aim)
    cam = bpy.data.objects.new("Kamera", bpy.data.cameras.new("Kamera"))
    cam.data.lens = 50
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.constraints.new("TRACK_TO").target = aim
    d = distance
    # je Blick (Kameraort, Zielpunkt, Brennweite mm)
    shots = {"vorn_links": ((d * 0.8, d * 0.6, d * 0.27), target, 50),
             "hinten_rechts": ((-d * 0.8, -d * 0.6, d * 0.27), target, 50),
             "seite_links": ((0.3, d * 1.08, d * 0.13), target, 50)}
    if extra:
        shots.update(extra)
    for name, (loc, look, lens) in shots.items():
        cam.location = loc
        aim.location = look
        cam.data.lens = lens
        scene.render.filepath = "{}/{}_{}.png".format(WORK_DIR, prefix, name)
        bpy.ops.render.render(write_still=True)
        log("Vorschau " + name)


ROTOR_PART = 99
ELEV_PART_BASE = 50     # Hoehenrichtteil der Station i: Teil ELEV_PART_BASE + i (Rohr mit Blende)


def finish(kit, model_id, sockets, pivots, bake_size=4096, samples=16, preview=True, preview_name=None,
           preview_target=(0.3, 0, 1.1), preview_distance=12.0, preview_extra=None, rotor_pivot=None):
    """Vom Teilehaufen zum fertigen Modell: Wanne <id>.fbx (+ Sockets), je Station <id>_Station<i>.fbx (Ursprung im
    Drehpunkt, Sockets der Station relativ dazu), Rotor <id>_Rotor.fbx (Teil ROTOR_PART, Ursprung in der Nabe),
    Detailkarte <id>_Detail.png.
    sockets: {Name: Lage}; pivots: [(Drehpunkt, [Socketnamen, die mit der Station drehen]), ...] je Station."""
    os.makedirs(SOURCE_DIR, exist_ok=True)
    os.makedirs(WORK_DIR, exist_ok=True)
    short = model_id.replace("DA_Vehicle_", "")
    log("{} Teile gebaut".format(len(kit.objects)))
    ob = kit.join("SM_" + short)
    remove_hidden_faces(ob)
    triangulate_and_uv(ob)
    shade(ob)
    tris = len(ob.data.polygons)
    lo, hi = bounds(ob)
    log("Dreiecke {}, Grenzen x {:.3f}..{:.3f} y {:.3f}..{:.3f} z {:.3f}..{:.3f}".format(
        tris, lo.x, hi.x, lo.y, hi.y, lo.z, hi.z))
    image = None
    if bake_size > 0:
        image = bake(ob, bake_size, samples, "{}/{}_Detail.png".format(SOURCE_DIR, model_id), model_id)
        log("Detailkarte {} px gebacken".format(bake_size))
    preview_paint(kit.materials[0], image)
    if preview:
        previews(ob, preview_name or short, preview_target, preview_distance, preview_extra)

    # Stationen abtrennen; jede Station nimmt ihre Sockets mit (Gun_i/Muzzle_i der ihr zugeordneten Stationen)
    hull_sockets = dict(sockets)
    outputs = []
    # Hoehenrichtteile zuerst (sie liegen innerhalb der Station): pivots-Eintrag (Drehpunkt, Namen, Schildzapfen,
    # Namen des Rohrs); die Station bekommt den Socket Elevation_<i> im Schildzapfen
    for i, entry in enumerate(pivots):
        if len(entry) < 4 or entry[2] is None:
            continue
        trunnion, elev_names = entry[2], entry[3]
        piece = split_part(ob, ELEV_PART_BASE + i, trunnion, "SM_{}_Elevation{}".format(short, i))
        if piece is None:
            continue
        own = {n: hull_sockets.pop(n) for n in elev_names if n in hull_sockets}
        outputs.append(("{}/{}_Elevation{}.fbx".format(SOURCE_DIR, model_id, i), piece, own, Vector(trunnion)))
        hull_sockets["Elevation_{}".format(i)] = Vector(trunnion)
        entry[1].append("Elevation_{}".format(i))
    for i, entry in enumerate(pivots):
        pivot, names = entry[0], entry[1]
        piece = split_part(ob, i + 1, pivot, "SM_{}_Station{}".format(short, i))
        if piece is None:
            continue
        own = {n: hull_sockets.pop(n) for n in names if n in hull_sockets}
        outputs.append(("{}/{}_Station{}.fbx".format(SOURCE_DIR, model_id, i), piece, own, Vector(pivot)))
    if rotor_pivot is not None:
        piece = split_part(ob, ROTOR_PART, rotor_pivot, "SM_{}_Rotor".format(short))
        if piece is not None:
            outputs.append(("{}/{}_Rotor.fbx".format(SOURCE_DIR, model_id), piece, {}, Vector(rotor_pivot)))
    if "part" in ob.data.attributes:
        ob.data.attributes.remove(ob.data.attributes["part"])
    export_fbx("{}/{}.fbx".format(SOURCE_DIR, model_id), ob, add_sockets(ob, hull_sockets))
    for path, piece, own, pivot in outputs:
        if "part" in piece.data.attributes:
            piece.data.attributes.remove(piece.data.attributes["part"])
        export_fbx(path, piece, add_sockets(piece, own, pivot))
    bpy.ops.wm.save_as_mainfile(filepath="{}/{}.blend".format(WORK_DIR, short))
    log("fertig: {} Dreiecke, {} Sockets, {} Stationsteile".format(tris, len(sockets), len(outputs)))
    return tris


def start(name):
    """Leere Szene, Werkstoffe, Baukasten."""
    set_log_name(name)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    paint, glass = make_materials()
    return Kit([paint, glass])
