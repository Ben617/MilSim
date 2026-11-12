"""Kapitel FM, FM-3: Pilotmodell GTK Boxer in Blender erzeugen (Skript, kein Handmodell).

Ausfuehren (Blender 4.2 LTS, ohne Fenster):
  D:/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_boxer.py -- [--bake 2048] [--samples 16] [--no-preview]

Ergebnis:
  Data/Art/Vehicles/Source/DA_Vehicle_DEU_Boxer.fbx         Modell mit Sockets (Leerobjekte "SOCKET_<Name>")
  Data/Art/Vehicles/Source/DA_Vehicle_DEU_Boxer_Detail.png  gebackene Karte: R = Verdeckung (AO), G = Kanten
  Saved/Blender/Boxer.blend, Saved/Blender/Boxer_*.png      Arbeitsdatei und Vorschaubilder

Konventionen (wie die Einlese-Pruefung sie verlangt, siehe MilModelCheck):
  - X nach vorn, Y nach links, Z nach oben; Ursprung Bodenmitte; Masse in Metern (Unreal: cm)
  - Masse aus Data/Art/Vehicles/models.csv (Laenge 7,93 m, Breite 2,99 m, Hoehe 2,37 m) - UNGEPRUEFT
  - UV 0 "UVMap": 1 UV je Meter (Texeldichte 1024 px/m), UV 1 "Bake": eindeutig, fuer die Detailkarte
  - Werkstoffplaetze: 0 "Lack", 1 "Glas" (Optiken, Lampen)
  - Sockets: Turret, Gun_0, Muzzle_0, Seat_0..10, Exhaust, Hatch_0, Hatch_1

Form: gattungstypisch fuer ein 8x8-Radfahrzeug mit Fahr- und Missionsmodul und fernbedienter Waffenstation.
Keine Herstellerzeichnung, keine Hoheitszeichen; Einzelheiten (Platten, Lampen, Luken) sind frei gestaltet.
"""

import math
import os
import sys
import time

import bmesh
import bpy
from mathutils import Matrix, Vector

PROJECT = "D:/MilSimClaude"
MODEL_ID = "DA_Vehicle_DEU_Boxer"
SOURCE_DIR = PROJECT + "/Data/Art/Vehicles/Source"
WORK_DIR = PROJECT + "/Saved/Blender"

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def arg(name, default):
    if name in ARGS:
        i = ARGS.index(name)
        return type(default)(ARGS[i + 1]) if i + 1 < len(ARGS) else default
    return default


BAKE_SIZE = arg("--bake", 4096)
BAKE_SAMPLES = arg("--samples", 16)
PREVIEW = "--no-preview" not in ARGS

PAINT, GLASS = 0, 1
T0 = time.time()


def log(msg):
    print("[MilSim Boxer {:6.1f}s] {}".format(time.time() - T0, msg), flush=True)


# ---------------------------------------------------------------- Baukasten (wird in FM-4 allgemein)

class Kit:
    """Erzeugt Teile als eigene Objekte mit Fasen; am Ende join() zu einem Modell."""

    def __init__(self, materials):
        self.materials = materials
        self.objects = []
        self.collection = bpy.context.scene.collection

    # Anteil an der Detailkarte (Kantenlaenge der UV-Insel): Kleinteile in grosser Zahl (Stollen, Muttern) bekommen
    # weniger Flaeche, damit Wanne und Aufbau scharf werden
    weight = 1.0

    def _finish(self, name, bm, mat, bevel, segments, limit_deg=30.0):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        me = bpy.data.meshes.new(name)
        bm.to_mesh(me)
        bm.free()
        for m in self.materials:
            me.materials.append(m)
        me.polygons.foreach_set("material_index", [mat] * len(me.polygons))
        attr = me.attributes.new("uv_weight", "FLOAT", "FACE")
        attr.data.foreach_set("value", [self.weight] * len(me.polygons))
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
        loose = [v for v in bm.verts if not v.link_faces]
        for v in loose:
            bm.verts.remove(v)
        bmesh.ops.dissolve_limit(bm, angle_limit=math.radians(0.5), verts=bm.verts[:], edges=bm.edges[:])
        return self._finish(name, bm, mat, bevel, segments)

    def box(self, name, center, size, bevel=0.008, segments=2, mat=PAINT, rot=None):
        c = Vector(center)
        h = Vector(size) * 0.5
        r = rot if rot is not None else Matrix.Identity(3)
        pts = [c + r @ Vector((sx * h.x, sy * h.y, sz * h.z)) for sx in (-1, 1) for sy in (-1, 1) for sz in (-1, 1)]
        return self.hull(name, pts, bevel, segments, mat)

    def cylinder(self, name, center, radius, length, axis="Z", segments=24, bevel=0.004, mat=PAINT, rot=None,
                 radius2=None):
        bm = bmesh.new()
        align = {"X": Matrix.Rotation(math.radians(90), 4, "Y"),
                 "Y": Matrix.Rotation(math.radians(-90), 4, "X"),
                 "Z": Matrix.Identity(4)}[axis]
        extra = rot.to_4x4() if rot is not None else Matrix.Identity(4)
        m = Matrix.Translation(center) @ extra @ align
        bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segments, radius1=radius,
                              radius2=radius if radius2 is None else radius2, depth=length, matrix=m)
        return self._finish(name, bm, mat, bevel, 1)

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


# ---------------------------------------------------------------- Teile

def wheel(kit, name, center, side, r_out=0.60, r_in=0.36, width=0.40):
    """Reifen (gedrehtes Profil) mit Pfeilprofil-Stollen, Felge, Nabe, Radmuttern. side = +1 links, -1 rechts."""
    cx, cy, cz = center
    bm = bmesh.new()
    hw = width * 0.5
    # Querschnitt (radial, axial): Wulst innen, gewoelbte Flanke, flache Lauffläche
    prof = [(r_in, -hw * 0.80), (r_in + 0.05, -hw * 0.95), (r_out - 0.10, -hw), (r_out - 0.04, -hw * 0.96),
            (r_out - 0.01, -hw * 0.85), (r_out, -hw * 0.60), (r_out, hw * 0.60), (r_out - 0.01, hw * 0.85),
            (r_out - 0.04, hw * 0.96), (r_out - 0.10, hw), (r_in + 0.05, hw * 0.95), (r_in, hw * 0.80)]
    verts = [bm.verts.new((0.0, a, rr)) for rr, a in prof]
    edges = [bm.edges.new((verts[i], verts[(i + 1) % len(verts)])) for i in range(len(verts))]
    bmesh.ops.spin(bm, geom=verts + edges, cent=(0, 0, 0), axis=(0, 1, 0), dvec=(0, 0, 0),
                   angle=2 * math.pi, steps=64, use_merge=True, use_duplicate=False)
    bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
    # Stollen: zwei versetzte Reihen, schraeg (Pfeilform)
    blocks = 30
    for k in range(blocks):
        for row, ay in ((0, -hw * 0.32), (1, hw * 0.32)):
            ang = 2 * math.pi * (k + 0.5 * row) / blocks
            m = (Matrix.Rotation(ang, 4, "Y") @ Matrix.Translation((0.0, ay, r_out + 0.012)) @
                 Matrix.Rotation(math.radians(28 if row else -28), 4, "Z") @
                 Matrix.Diagonal((0.075, 0.17, 0.024, 1.0)))
            bmesh.ops.create_cube(bm, size=1.0, matrix=m)
    bmesh.ops.translate(bm, verts=bm.verts[:], vec=(cx, cy, cz))
    kit.weight = 0.3
    kit._finish(name + "_Reifen", bm, PAINT, 0.006, 1, limit_deg=40)
    kit.weight = 0.5
    # Felge (vertieft), Nabe, Muttern - aussen = Richtung side
    out = side * hw
    kit.cylinder(name + "_Felge", (cx, cy + side * 0.02, cz), r_in + 0.01, width * 0.80, "Y", 32, 0.008)
    kit.cylinder(name + "_Felgenring", (cx, cy + out * 0.80, cz), r_in - 0.02, 0.03, "Y", 32, 0.006)
    kit.cylinder(name + "_Nabe", (cx, cy + out * 0.80 + side * 0.05, cz), 0.15, 0.10, "Y", 24, 0.01)
    kit.cylinder(name + "_Kappe", (cx, cy + out * 0.80 + side * 0.11, cz), 0.07, 0.04, "Y", 16, 0.008)
    for n in range(10):
        a = 2 * math.pi * n / 10
        kit.cylinder(name + "_Mutter{}".format(n),
                     (cx + 0.115 * math.cos(a), cy + out * 0.80 + side * 0.11, cz + 0.115 * math.sin(a)),
                     0.02, 0.035, "Y", 6, 0.0)
    # Reifendruckventil (Reifendruckregelanlage)
    kit.cylinder(name + "_Ventil", (cx, cy + out * 0.80 + side * 0.08, cz + 0.22), 0.018, 0.10, "Y", 8, 0.0)
    kit.weight = 1.0


def build(kit):
    S = (-1, 1)
    # Masse (m). Hoehe 2,37 m bis Oberkante Waffenstation (Masse ungeprueft, models.csv)
    ROOF = 2.05
    BAND_LO, BAND_HI = 1.28, 1.72
    SIDE = 1.45
    ROOF_W = 1.28
    FRONT, REAR = 3.965, -3.93
    GLACIS_X = 2.80

    def glacis_z(x):
        return 1.36 + (FRONT - x) / (FRONT - GLACIS_X) * (ROOF - 1.36)

    # --- Fahrmodul-Unterwanne: V-Boden, zwischen den Raedern
    pts = []
    for s in S:
        pts += [(3.30, s * 0.98, 0.70), (3.92, s * 0.98, 1.30), (3.30, s * 0.60, 0.50), (-3.65, s * 0.60, 0.50),
                (-3.88, s * 0.98, 0.75), (REAR, s * 0.98, 1.30)]
    pts += [(3.30, 0.0, 0.44), (-3.60, 0.0, 0.44)]
    kit.hull("Unterwanne", pts, 0.02, 2)

    # --- Oberwanne: senkrechtes Band ueber den Raedern, schraege Seiten, Bugplatte (Glacis), Dach
    pts = []
    for s in S:
        pts += [(FRONT, s * 1.30, BAND_LO), (FRONT, s * 1.30, 1.36), (3.85, s * SIDE, BAND_LO),
                (3.85, s * SIDE, glacis_z(3.85)), (3.357, s * SIDE, BAND_HI),
                (REAR, s * SIDE, BAND_LO), (REAR, s * SIDE, BAND_HI),
                (GLACIS_X, s * ROOF_W, ROOF), (REAR + 0.05, s * ROOF_W, ROOF), (REAR, s * ROOF_W, ROOF - 0.05)]
    kit.hull("Oberwanne", pts, 0.025, 3)

    # --- Fuge Fahrmodul / Missionsmodul (umlaufende Leiste)
    for s in S:
        kit.box("Fuge_Seite", (2.05, s * (SIDE + 0.008), 1.50), (0.05, 0.03, 0.44), 0.006)
    kit.box("Fuge_Dach", (2.05, 0.0, ROOF + 0.008), (0.05, 2 * ROOF_W - 0.1, 0.03), 0.006)

    # --- Zusatzpanzerung am Band (Platten mit Bolzen); vorn links das Kuehlergitter statt Platte
    plates = [(3.20, 2.20), (1.90, 0.25), (0.15, -1.65), (-1.75, -3.55)]
    for s in S:
        for i, (x1, x0) in enumerate(plates):
            if i == 0 and s > 0:
                continue
            cx, ln = (x0 + x1) * 0.5, x1 - x0
            kit.box("Platte", (cx, s * (SIDE + 0.0175), 1.50), (ln, 0.035, 0.38), 0.008)
            for bx in (x0 + 0.08, cx, x1 - 0.08):
                for bz in (1.35, 1.65):
                    kit.weight = 0.5
                    kit.cylinder("Bolzen", (bx, s * (SIDE + 0.04), bz), 0.018, 0.02, "Y", 8, 0.0)
                    kit.weight = 1.0
    # Kuehlergitter (Triebwerk vorn links) und Auspuff
    kit.box("Gitterrahmen", (2.60, SIDE + 0.02, 1.50), (0.74, 0.04, 0.34), 0.008)
    for k in range(8):
        kit.box("Lamelle", (2.30 + k * 0.085, SIDE + 0.045, 1.50), (0.025, 0.03, 0.28), 0.0,
                rot=Matrix.Rotation(math.radians(30), 3, "Z"))
    kit.cylinder("Auspuff", (2.25, SIDE + 0.03, 1.72 - 0.08), 0.06, 0.06, "Y", 16, 0.006)

    # --- Raeder: vier Achsen (Mitte = Radius + Stollenhoehe, damit die Stollen auf dem Boden stehen)
    WHEEL_Z = 0.60 + 0.024
    # vier Achsen, Abstand 1,5 / 2,1 / 1,5 m
    for i, x in enumerate((2.55, 1.05, -1.05, -2.55)):
        for s in S:
            wheel(kit, "Rad{}{}".format(i, "L" if s > 0 else "R"), (x, s * 1.20, WHEEL_Z), s)
    # Spritzlappen hinter den Achsgruppen
    for x in (0.38, -3.22):
        for s in S:
            kit.box("Spritzlappen", (x, s * 1.20, 0.99), (0.02, 0.42, 0.58), 0.004)

    # --- Bug: Leuchten, Abschleppaugen, Rammbuegel
    for s in S:
        kit.box("Leuchtengehaeuse", (3.86, s * 1.15, 1.52), (0.18, 0.34, 0.16), 0.01)
        for dy in (-0.08, 0.08):
            kit.cylinder("Scheinwerfer", (3.955, s * 1.15 + dy, 1.52), 0.05, 0.02, "X", 16, 0.0, mat=GLASS)
        kit.box("Abschleppauge", (3.70, s * 0.62, 1.05), (0.16, 0.07, 0.14), 0.01)
        kit.box("Rammbuegel", (3.72, s * 0.35, 0.80), (0.10, 0.10, 0.10), 0.008)
    kit.box("Rammleiste", (3.75, 0.0, 0.80), (0.08, 0.80, 0.06), 0.008)

    # --- Dach Fahrmodul: Fahrerluke (vorn rechts), Winkelspiegel
    kit.cylinder("Fahrerluke", (2.45, -0.62, ROOF + 0.025), 0.33, 0.05, "Z", 32, 0.008)
    kit.box("Lukengriff", (2.45, -0.62, ROOF + 0.07), (0.20, 0.03, 0.04), 0.004)
    for dy in (-0.22, 0.0, 0.22):
        kit.box("Spiegelkopf", (2.72, -0.62 + dy, ROOF + 0.05), (0.12, 0.17, 0.10), 0.006)
        kit.box("Spiegelglas", (2.785, -0.62 + dy, ROOF + 0.055), (0.012, 0.14, 0.06), 0.0, mat=GLASS)
    # Nebelwurfanlagen an den vorderen Dachecken
    for s in S:
        kit.box("Werferfuss", (2.45, s * 1.05, ROOF + 0.04), (0.26, 0.22, 0.08), 0.006)
        for k in range(4):
            tilt = Matrix.Rotation(math.radians(-40), 3, "Y") @ Matrix.Rotation(math.radians(s * (20 + 12 * k)), 3, "Z")
            kit.cylinder("Werferrohr", (2.40 + 0.06 * (k % 2), s * (0.96 + 0.06 * k), ROOF + 0.14), 0.035, 0.18,
                         "X", 12, 0.004, rot=tilt)

    # --- Dach Missionsmodul: Kommandantenluke, Winkelspiegel, Dachluken, Staukaesten, Antennenfuesse
    kit.cylinder("Kommandantenluke", (0.05, -0.55, ROOF + 0.03), 0.35, 0.06, "Z", 32, 0.008)
    kit.cylinder("Lukenring", (0.05, -0.55, ROOF + 0.015), 0.42, 0.03, "Z", 32, 0.006)
    for k in range(6):
        a = math.radians(-60 + k * 36)
        p = (0.05 + 0.50 * math.cos(a), -0.55 + 0.50 * math.sin(a), ROOF + 0.045)
        r = Matrix.Rotation(a, 3, "Z")
        kit.box("Ringspiegel", p, (0.09, 0.13, 0.09), 0.005, rot=r)
        kit.box("Ringglas", Vector(p) + r @ Vector((0.05, 0, 0.005)), (0.01, 0.10, 0.05), 0.0, mat=GLASS, rot=r)
    for s in S:
        kit.box("Dachluke", (-2.30, s * 0.55, ROOF + 0.02), (0.90, 0.70, 0.04), 0.008)
        kit.cylinder("Scharnier", (-2.30, s * 0.55 + s * 0.36, ROOF + 0.03), 0.03, 0.70, "X", 12, 0.0)
        kit.box("Staukasten", (-1.00, s * 1.02, ROOF + 0.08), (1.40, 0.35, 0.16), 0.012)
        kit.cylinder("Antennenfuss", (-3.40, s * 1.05, ROOF + 0.06), 0.05, 0.12, "Z", 16, 0.006)
        kit.cylinder("Antennenstumpf", (-3.40, s * 1.05, ROOF + 0.17), 0.012, 0.12, "Z", 8, 0.0)

    # --- Heck: Rampe mit Tuer, Scharniere, Rueckleuchten, Haken
    kit.box("Rampe", (-3.945, 0.0, 1.30), (0.04, 1.70, 1.36), 0.01)
    kit.box("Rampentuer", (-3.97, 0.20, 1.27), (0.02, 0.62, 1.00), 0.006)
    kit.box("Tuergriff", (-3.985, -0.02, 1.30), (0.02, 0.04, 0.16), 0.004)
    for s in S:
        kit.cylinder("Rampenscharnier", (-3.93, s * 0.55, 0.64), 0.05, 0.25, "Y", 16, 0.004)
        kit.box("Rueckleuchte", (-3.945, s * 1.25, 1.55), (0.04, 0.18, 0.10), 0.004)
        kit.box("Leuchtglas", (-3.968, s * 1.25, 1.55), (0.008, 0.15, 0.07), 0.0, mat=GLASS)
        kit.box("Heckhaken", (-3.92, s * 0.95, 0.85), (0.12, 0.08, 0.12), 0.008)
        kit.box("Trittstufe", (-3.90, s * 1.20, 1.10), (0.12, 0.20, 0.03), 0.004)

    # --- Fernbediente Waffenstation (gattungstypisch, 12,7 mm), Mitte bei RWS
    C = Vector((0.95, 0.10, ROOF))
    kit.cylinder("Drehkranz", C + Vector((0, 0, 0.03)), 0.32, 0.06, "Z", 32, 0.006)
    pts = []
    for s in S:
        pts += [C + Vector((-0.30, s * 0.25, 0.06)), C + Vector((0.25, s * 0.25, 0.06)),
                C + Vector((0.32, s * 0.18, 0.12)), C + Vector((-0.30, s * 0.25, 0.18)),
                C + Vector((0.22, s * 0.22, 0.18))]
    kit.hull("Stationssockel", pts, 0.01, 2)
    for dy in (-0.30, 0.04):
        kit.box("Wiegenarm", C + Vector((0.05, dy, 0.25)), (0.22, 0.05, 0.14), 0.006)
    kit.cylinder("Schildzapfen", C + Vector((0.05, -0.13, 0.25)), 0.03, 0.40, "Y", 12, 0.0)
    kit.box("Waffengehaeuse", C + Vector((0.10, -0.13, 0.25)), (0.75, 0.13, 0.13), 0.008)
    kit.box("Tragegriff", C + Vector((0.18, -0.13, 0.305)), (0.20, 0.025, 0.03), 0.004)
    gun_start = C + Vector((0.475, -0.13, 0.25))
    kit.cylinder("Rohr", gun_start + Vector((0.525, 0, 0)), 0.022, 1.05, "X", 16, 0.0)
    kit.cylinder("Kuehlmantel", gun_start + Vector((0.20, 0, 0)), 0.032, 0.36, "X", 16, 0.003)
    kit.cylinder("Muendungsfeuerdaempfer", gun_start + Vector((1.10, 0, 0)), 0.032, 0.12, "X", 16, 0.003)
    muzzle = gun_start + Vector((1.16, 0, 0))
    kit.box("Munitionskasten", C + Vector((0.00, 0.13, 0.22)), (0.30, 0.14, 0.16), 0.008)
    kit.box("Sensorkopf", C + Vector((0.02, 0.29, 0.20)), (0.32, 0.18, 0.24), 0.012)
    kit.box("Sensorfenster", C + Vector((0.18, 0.26, 0.23)), (0.012, 0.09, 0.08), 0.0, mat=GLASS)
    kit.box("Sensorfenster", C + Vector((0.18, 0.33, 0.16)), (0.012, 0.07, 0.06), 0.0, mat=GLASS)

    sockets = {
        "Turret": C,
        "Gun_0": gun_start,
        "Muzzle_0": muzzle,
        "Exhaust": Vector((2.25, SIDE + 0.06, 1.64)),
        "Hatch_0": Vector((0.05, -0.55, ROOF + 0.06)),
        "Hatch_1": Vector((2.45, -0.62, ROOF + 0.05)),
    }
    # Sitze: Fahrer vorn rechts, Kommandant, Richtschuetze, acht Mann im Missionsmodul (Baenke an den Seiten)
    seats = [(2.50, -0.55, 1.05), (0.05, -0.55, 1.15), (0.05, 0.55, 1.15)]
    for x in (-0.70, -1.40, -2.10, -2.80):
        seats += [(x, 0.60, 0.95), (x, -0.60, 0.95)]
    for i, p in enumerate(seats):
        sockets["Seat_{}".format(i)] = Vector(p)
    return sockets


# ---------------------------------------------------------------- Nachbearbeitung

def triangulate_and_uv(ob):
    me = ob.data
    me.uv_layers.new(name="UVMap")
    me.uv_layers.new(name="Bake")
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    layer = bm.loops.layers.uv["UVMap"]
    # UV 0: Projektion je Dreieck auf die Hauptachse, 1 UV je Meter (Kachel-Texturen, Texeldichte 1024 px/m)
    for f in bm.faces:
        n = f.normal
        ax = max(range(3), key=lambda i: abs(n[i]))
        for loop in f.loops:
            co = loop.vert.co
            loop[layer].uv = (co.y, co.z) if ax == 0 else (co.x, co.z) if ax == 1 else (co.x, co.y)
    bm.to_mesh(me)
    bm.free()
    # UV 1: eindeutige Abwicklung fuer die gebackene Karte
    me.uv_layers.active = me.uv_layers["Bake"]
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.002, area_weight=0.0,
                             correct_aspect=True, scale_to_bounds=False)
    bpy.ops.object.mode_set(mode="OBJECT")
    weight_islands(me)
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.uv.select_all(action="SELECT")
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin=0.001)
    bpy.ops.object.mode_set(mode="OBJECT")
    me.attributes.remove(me.attributes["uv_weight"])
    me.uv_layers.active = me.uv_layers["UVMap"]
    me.uv_layers["UVMap"].active_render = True


def weight_islands(me):
    """UV-Inseln der Detailkarte nach dem Gewicht ihrer Teile verkleinern (vor dem Neupacken)."""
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


def bake(ob, size, samples, path):
    """Detailkarte backen: R = Umgebungsverdeckung, G = Kantenmaske (Fasen-Shader gegen Flaechennormale)."""
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = samples
    image = bpy.data.images.new(MODEL_ID + "_Detail", size, size, alpha=False)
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


def add_sockets(ob, sockets):
    empties = []
    for name, p in sockets.items():
        e = bpy.data.objects.new("SOCKET_" + name, None)
        e.empty_display_type = "ARROWS"
        e.empty_display_size = 0.15
        e.location = p
        bpy.context.scene.collection.objects.link(e)
        e.parent = ob
        empties.append(e)
    return empties


def previews(ob):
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
    target = bpy.data.objects.new("Ziel", None)
    target.location = (0.3, 0, 1.1)
    scene.collection.objects.link(target)
    cam = bpy.data.objects.new("Kamera", bpy.data.cameras.new("Kamera"))
    cam.data.lens = 50
    scene.collection.objects.link(cam)
    scene.camera = cam
    track = cam.constraints.new("TRACK_TO")
    track.target = target
    shots = {"vorn_links": (9.5, 7.0, 3.2), "hinten_rechts": (-9.5, -7.0, 3.2), "seite_links": (0.3, 13.0, 1.6),
             "oben": (4.0, 3.0, 11.0), "rad_nah": (3.2, 3.6, 1.0)}
    for name, loc in shots.items():
        cam.location = loc
        if name == "rad_nah":
            target.location = (2.55, 1.2, 0.8)
            cam.data.lens = 35
        scene.render.filepath = "{}/Boxer_{}.png".format(WORK_DIR, name)
        bpy.ops.render.render(write_still=True)
        log("Vorschau " + name)


def main():
    os.makedirs(SOURCE_DIR, exist_ok=True)
    os.makedirs(WORK_DIR, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    paint, glass = make_materials()
    kit = Kit([paint, glass])
    sockets = build(kit)
    log("{} Teile gebaut".format(len(kit.objects)))
    ob = kit.join("SM_DEU_Boxer")
    triangulate_and_uv(ob)
    shade(ob)
    tris = len(ob.data.polygons)
    bb = [ob.matrix_world @ Vector(c) for c in ob.bound_box]
    lo = Vector((min(v.x for v in bb), min(v.y for v in bb), min(v.z for v in bb)))
    hi = Vector((max(v.x for v in bb), max(v.y for v in bb), max(v.z for v in bb)))
    log("Dreiecke {}, Grenzen x {:.3f}..{:.3f} y {:.3f}..{:.3f} z {:.3f}..{:.3f}".format(
        tris, lo.x, hi.x, lo.y, hi.y, lo.z, hi.z))
    image = None
    if BAKE_SIZE > 0:
        image = bake(ob, BAKE_SIZE, BAKE_SAMPLES, "{}/{}_Detail.png".format(SOURCE_DIR, MODEL_ID))
        log("Detailkarte {} px gebacken".format(BAKE_SIZE))
    empties = add_sockets(ob, sockets)
    preview_paint(paint, image)

    # FBX: nur Modell und Sockets; Meter -> Unreal-Zentimeter ueber die Einheitenskala der Datei
    bpy.ops.object.select_all(action="DESELECT")
    ob.select_set(True)
    for e in empties:
        e.select_set(True)
    bpy.context.view_layer.objects.active = ob
    fbx = "{}/{}.fbx".format(SOURCE_DIR, MODEL_ID)
    bpy.ops.export_scene.fbx(filepath=fbx, use_selection=True, object_types={"MESH", "EMPTY"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE",
                             axis_forward="-Z", axis_up="Y", mesh_smooth_type="FACE", use_mesh_modifiers=True,
                             add_leaf_bones=False, bake_anim=False, use_tspace=False, path_mode="STRIP")
    log("FBX geschrieben: " + fbx)
    if PREVIEW:
        previews(ob)
    bpy.ops.wm.save_as_mainfile(filepath=WORK_DIR + "/Boxer.blend")
    log("fertig: {} Dreiecke, {} Sockets".format(tris, len(sockets)))


main()
