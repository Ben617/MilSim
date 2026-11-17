"""Kapitel AN (AN-M2): Soldat mit Skelett und Bewegungen - berechnete Schluesselbilder (Stufe 1, eigenes Werk).

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_soldier_rig.py -- [--preview] [--only Name,...]

Ergebnis (Data/Art/Soldiers/):
  Source/SK_Soldier.fbx                Figur mit Skelett (20 Knochen, starre Teile je Knochen; muzzle = Muendung)
  Anim/AS_Soldier_<Name>.fbx           je Bewegung ein Skelett mit einer Aufnahme (30 Bilder/s, am Ort)
  Source/SM_Soldier_<Loop>_<k>.fbx     Einzelbilder der Schleifen fuer die mittlere Stufe (8 je Schleife)
  Source/SM_Soldier_Stand/Kneel/Prone  statische Haltungsfiguren aus derselben Figur (ersetzen build_soldiers.py)

Aufbau: Die Figur ist dieselbe wie in build_soldiers.py (Helm, Weste, Rucksack, Gewehr; Eckpunktfarben, Alphakanal =
Fraktionsflaeche), aber aus starren Teilen, je Teil ein Knochen (Gewicht 1). Posen werden als Gelenkziele beschrieben
(Becken, Rumpf, Fuesse, Waffe, Haende) und mit einer eigenen Zwei-Knochen-IK in Knochenlagen umgerechnet; jede
Bewegung ist eine Funktion der Zeit 0..1. Schleifen sind am Ort (keine Wurzelbewegung); das Spiel legt die Phase aus
der zurueckgelegten Strecke fest (CYCLE = Strecke je Schleife in m, siehe MilAnim.h / FMilAnimParams).
PLATZHALTER fuer Bewegungsaufnahmen (TO-M6-artig: Austausch ueber DA_AnimCatalog).
"""

import math
import os
import sys

import bmesh
import bpy
from mathutils import Euler, Matrix, Quaternion, Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_structures as bs  # noqa: E402

OUT = mk.PROJECT + "/Data/Art/Soldiers/Source"
ANIM_OUT = mk.PROJECT + "/Data/Art/Soldiers/Anim"
FPS = 30
V = Vector

UNIFORM = (0.10, 0.11, 0.065)
UNIFORM2 = (0.085, 0.09, 0.058)
VEST = (0.045, 0.05, 0.035)
SKIN = (0.40, 0.27, 0.19)
BOOT = (0.03, 0.025, 0.02)
GUN = (0.02, 0.02, 0.02)
HELMET = (0.06, 0.07, 0.045)
BAND = (1.0, 1.0, 1.0)

# Strecke je Schleife in m (muss zu FMilAnimParams passen)
CYCLE = {"Walk": 1.0, "Run": 2.0, "KneelWalk": 0.8, "Crawl": 0.6}

# ---------------------------------------------------------------------------------------------------------------
# Skelett in Ruhehaltung (stehend, Gewehr im Vorhalt), Blick +X, Z oben, Meter
# ---------------------------------------------------------------------------------------------------------------
J = {
    "pelvis": V((0, 0, 0.95)), "spine": V((0, 0, 1.08)), "chest": V((0, 0, 1.28)), "neck": V((0, 0, 1.50)),
    "head": V((0, 0, 1.57)), "head_end": V((0, 0, 1.80)),
}
for s, y in (("l", 1), ("r", -1)):
    J["hip_" + s] = V((0, 0.10 * y, 0.92))
    J["knee_" + s] = V((0.03, 0.105 * y, 0.50))
    J["ankle_" + s] = V((0, 0.11 * y, 0.10))
    J["toe_" + s] = V((0.17, 0.11 * y, 0.03))
    J["shoulder_" + s] = V((0, 0.20 * y, 1.45))
LEG1 = (J["knee_l"] - J["hip_l"]).length
LEG2 = (J["ankle_l"] - J["knee_l"]).length
ARM1, ARM2 = 0.29, 0.27

# Waffe in Ruhe: Griff, Laufrichtung, oben
G0 = V((0.28, -0.12, 1.12))
D0 = V((1.0, 0.25, -0.35)).normalized()
U0 = V((0, 0, 1))
FORE_LOCAL = V((0.33, 0.03, -0.02))   # linke Hand am Handschutz (Waffenrahmen)
MAG_LOCAL = V((0.10, 0.0, -0.13))     # Magazin
KNEE_POLE_REST = V((1, 0, 0))
ELBOW_POLE_REST = {"l": V((0.3, 0.7, -1)), "r": V((0, -0.6, -1))}


def frame(origin, x, up):
    """4x4-Rahmen: X entlang x, Z moeglichst nach up."""
    X = V(x).normalized()
    Y = V(up).cross(X)
    if Y.length < 1e-6:
        Y = V((0, 0, 1)).cross(X) if abs(X.z) < 0.9 else V((0, 1, 0))
    Y.normalize()
    Z = X.cross(Y)
    o = V(origin)
    return Matrix(((X.x, Y.x, Z.x, o.x), (X.y, Y.y, Z.y, o.y), (X.z, Y.z, Z.z, o.z), (0, 0, 0, 1)))


def limb_frame(a, b, pole):
    """Rahmen eines Glieds: Y entlang a->b (Blender-Knochenachse), Z zur Polrichtung."""
    Y = (V(b) - V(a)).normalized()
    p = V(pole) - Y * V(pole).dot(Y)
    if p.length < 1e-6:
        p = V((0, 0, 1)) - Y * Y.z if abs(Y.z) < 0.9 else V((1, 0, 0))
    Z = p.normalized()
    X = Y.cross(Z)
    o = V(a)
    return Matrix(((X.x, Y.x, Z.x, o.x), (X.y, Y.y, Z.y, o.y), (X.z, Y.z, Z.z, o.z), (0, 0, 0, 1)))


def ik2(a, target, l1, l2, pole):
    """Zwei-Knochen-IK: Mittelgelenk und (ggf. gekuerztes) Ende."""
    a, target, pole = V(a), V(target), V(pole)
    d = target - a
    dist = min(max(d.length, abs(l1 - l2) + 1e-4), l1 + l2 - 1e-4)
    dn = d.normalized() if d.length > 1e-6 else V((0, 0, -1))
    cos_a = (l1 * l1 + dist * dist - l2 * l2) / (2 * l1 * dist)
    sin_a = math.sqrt(max(0.0, 1 - cos_a * cos_a))
    p = pole - dn * pole.dot(dn)
    if p.length < 1e-6:
        p = V((1, 0, 0)) - dn * dn.x
    p.normalize()
    return a + dn * (l1 * cos_a) + p * (l1 * sin_a), a + dn * dist


def tr(v):
    return Matrix.Translation(V(v))


def rot_about(c, euler):
    return tr(c) @ Euler(euler, "XYZ").to_matrix().to_4x4() @ tr(-V(c))


W0 = frame(G0, D0, U0)
HAND_REST = {"r": G0.copy(), "l": W0 @ FORE_LOCAL}
ELBOW_REST = {}
for _s in ("l", "r"):
    ELBOW_REST[_s] = ik2(J["shoulder_" + _s], HAND_REST[_s], ARM1, ARM2, ELBOW_POLE_REST[_s])[0]


# ---------------------------------------------------------------------------------------------------------------
# Figur aus starren Teilen
# ---------------------------------------------------------------------------------------------------------------
BONES = ["root", "pelvis", "spine", "chest", "neck", "head", "weapon", "muzzle",
         "thigh_l", "calf_l", "foot_l", "thigh_r", "calf_r", "foot_r",
         "upperarm_l", "lowerarm_l", "hand_l", "upperarm_r", "lowerarm_r", "hand_r"]


class Figure(bs.Prop):
    """Teile mit Knochen und Farbe je Flaeche - als Flaechenschicht markiert (nicht ueber die Reihenfolge: bmesh
    verwendet nach dem Abschraegen freie Plaetze wieder, dann verrutscht eine Zuordnung nach Reihenfolge)."""

    def __init__(self):
        super().__init__(seed=5)
        self.palette = []
        self.bone = "pelvis"
        self.lay_bone = self.bm.faces.layers.int.new("bone")
        self.lay_col = self.bm.faces.layers.int.new("col")

    def _tag(self, before, color, alpha=0.0):
        key = (tuple(color), alpha)
        if key not in self.palette:
            self.palette.append(key)
        ci = self.palette.index(key) + 1
        bi = BONES.index(self.bone) + 1
        for face in self.bm.faces:
            if face[self.lay_col] == 0:
                face[self.lay_col] = ci
                face[self.lay_bone] = bi

    def limb(self, a, b, r0, r1, color, seg=8, alpha=0.0):
        a, b = V(a), V(b)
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
        self.colors = [self.palette[f[self.lay_col] - 1][0] for f in self.bm.faces]
        ob = super().to_object(name)
        col = ob.data.attributes["col"]
        attr = ob.data.color_attributes["Col"]
        for poly in ob.data.polygons:
            a = self.palette[col.data[poly.index].value - 1][1]
            for li in poly.loop_indices:
                c = attr.data[li].color
                attr.data[li].color = (c[0], c[1], c[2], a)
        ob.data.attributes.remove(col)
        return ob


def hand_ball(f, s, pos):
    f.bone = "hand_" + s
    f.ball(pos, 0.045, SKIN)


def build_figure():
    f = Figure()
    up = V((0, 0, 1))
    fwd = V((1, 0, 0))
    side = V((0, 1, 0))
    rotz = up.to_track_quat("Z", "Y").to_matrix()
    # Becken
    f.bone = "pelvis"
    pts = []
    for z, w, d in ((0.86, 0.17, 0.11), (1.08, 0.16, 0.12)):
        for s in (-1, 1):
            for df in (-1, 1):
                pts.append(V((df * d, s * w, z)))
    f.hull(pts, UNIFORM)
    # Bauch
    f.bone = "spine"
    pts = []
    for z, w, d in ((1.04, 0.16, 0.12), (1.30, 0.20, 0.13)):
        for s in (-1, 1):
            for df in (-1, 1):
                pts.append(V((df * d, s * w, z)))
    f.hull(pts, UNIFORM)
    # Brust, Weste, Taschen, Rucksack
    f.bone = "chest"
    pts = []
    for z, w, d in ((1.26, 0.21, 0.13), (1.50, 0.13, 0.10)):
        for s in (-1, 1):
            for df in (-1, 1):
                pts.append(V((df * d, s * w, z)))
    f.hull(pts, UNIFORM)
    vc = V((0, 0, 1.31))
    f.block(vc + fwd * 0.04, (0.22, 0.40, 0.30), VEST, rot=rotz)
    for k in (-1, 0, 1):
        f.block(vc + fwd * 0.16 + side * k * 0.1 - up * 0.06, (0.05, 0.08, 0.12), VEST, rot=rotz)
    f.block(V((0, 0, 1.28)) - fwd * 0.19, (0.16, 0.30, 0.36), UNIFORM2, rot=rotz)
    f.block(V((0, 0, 1.47)) - fwd * 0.19, (0.17, 0.26, 0.03), BAND, rot=rotz, alpha=1.0)
    # Hals, Kopf, Helm, Helmband
    f.bone = "neck"
    f.limb(V((0, 0, 1.48)), V((0, 0, 1.58)), 0.055, 0.05, SKIN, 6)
    f.bone = "head"
    head = V((0.02, 0, 1.69))
    f.ball(head, 0.105, SKIN, (1.05, 0.95, 1.1))
    f.ball(head + up * 0.04 - fwd * 0.005, 0.135, HELMET, (1.08, 1.0, 0.75))
    f.limb(head + up * 0.035, head + up * 0.075, 0.142, 0.138, BAND, 14, alpha=1.0)
    # Beine
    for s in ("l", "r"):
        f.bone = "thigh_" + s
        f.limb(J["hip_" + s], J["knee_" + s], 0.085, 0.065, UNIFORM2)
        f.bone = "calf_" + s
        f.limb(J["knee_" + s], J["ankle_" + s], 0.062, 0.05, UNIFORM2)
        f.bone = "foot_" + s
        t = (J["toe_" + s] - J["ankle_" + s]) * V((1, 0, 0))
        f.block(J["ankle_" + s] + V((0.07, 0, -0.04)), (0.27, 0.10, 0.10), BOOT,
                rot=V((1, 0, 0)).to_track_quat("X", "Z").to_matrix())
    # Arme (Ruhehaltung aus der IK)
    for s in ("l", "r"):
        f.bone = "upperarm_" + s
        f.limb(J["shoulder_" + s], ELBOW_REST[s], 0.055, 0.048, UNIFORM)
        if s == "l":
            mid = J["shoulder_l"] * 0.55 + ELBOW_REST["l"] * 0.45
            dd = (ELBOW_REST["l"] - J["shoulder_l"]).normalized()
            f.limb(mid - dd * 0.04, mid + dd * 0.04, 0.062, 0.06, BAND, 8, alpha=1.0)
        f.bone = "lowerarm_" + s
        f.limb(ELBOW_REST[s], HAND_REST[s], 0.046, 0.04, UNIFORM)
        hand_ball(f, s, HAND_REST[s])
    # Gewehr (Knochen weapon)
    f.bone = "weapon"
    g, d = G0, D0
    q = d.to_track_quat("X", "Z").to_matrix()
    f.block(g + d * 0.05, (0.42, 0.06, 0.10), GUN, rot=q)
    f.block(g - d * 0.28, (0.26, 0.05, 0.12), GUN, rot=q)
    f.block(g + d * 0.08 - q @ V((0, 0, 0.1)), (0.04, 0.04, 0.12), GUN, rot=q)
    f.limb(g + d * 0.25, g + d * 0.67, 0.012, 0.011, GUN, 6)
    f.block(g + d * 0.12 + q @ V((0, 0, 0.07)), (0.12, 0.03, 0.04), GUN, rot=q)
    return f


# Knochen: Kopf, Ende, Eltern, Polrichtung fuer Glieder (None = starrer Knochen)
def bone_table():
    t = {
        "root": (V((0, 0, 0)), V((0, 0.25, 0)), None),
        "pelvis": (J["pelvis"], J["spine"], "root"),
        "spine": (J["spine"], J["chest"], "pelvis"),
        "chest": (J["chest"], J["neck"], "spine"),
        "neck": (J["neck"], J["head"], "chest"),
        "head": (J["head"], J["head_end"], "neck"),
        "weapon": (G0, G0 + D0 * 0.3, "chest"),
        "muzzle": (G0 + D0 * 0.68, G0 + D0 * 0.74, "weapon"),     # Muendung (Muendungsfeuer im Spiel)
    }
    for s in ("l", "r"):
        t["thigh_" + s] = (J["hip_" + s], J["knee_" + s], "pelvis")
        t["calf_" + s] = (J["knee_" + s], J["ankle_" + s], "thigh_" + s)
        t["foot_" + s] = (J["ankle_" + s], J["toe_" + s], "calf_" + s)
        t["upperarm_" + s] = (J["shoulder_" + s], ELBOW_REST[s], "chest")
        t["lowerarm_" + s] = (ELBOW_REST[s], HAND_REST[s], "upperarm_" + s)
        t["hand_" + s] = (HAND_REST[s], HAND_REST[s] + (HAND_REST[s] - ELBOW_REST[s]).normalized() * 0.08, "lowerarm_" + s)
    return t


# ---------------------------------------------------------------------------------------------------------------
# Posen
# ---------------------------------------------------------------------------------------------------------------
class P:
    """Pose als Gelenkziele. Vektoren/Winkel werden zwischen Posen linear gemischt, Waffe/Haende als Spezifikation."""

    NUM = ["pelvis", "prot", "spine", "chest", "neck", "head", "foot_l", "foot_r", "frot_l", "frot_r",
           "kpole_l", "kpole_r", "epole_l", "epole_r", "kick"]

    def __init__(self, **kw):
        self.pelvis = V((0, 0, 0.94))
        self.prot = V((0, 0, 0))
        self.spine = V((0, 0.03, 0))
        self.chest = V((0, 0, 0))
        self.neck = V((0, 0, 0))
        self.head = V((0, 0, 0))
        self.foot_l = J["ankle_l"].copy()
        self.foot_r = J["ankle_r"].copy()
        self.frot_l = V((0, 0, 0))      # Fuss: (Rollen, Neigen, Gieren)
        self.frot_r = V((0, 0, 0))
        self.kpole_l = V((1, 0.1, 0))
        self.kpole_r = V((1, -0.1, 0))
        self.epole_l = ELBOW_POLE_REST["l"].copy()
        self.epole_r = ELBOW_POLE_REST["r"].copy()
        self.kick = V((0, 0, 0))        # Rueckstoss: (zurueck m, hoch rad, -)
        self.weapon = ("chest", G0, D0, U0)
        self.hand_l = "fore"
        self.hand_r = "grip"
        for k, v in kw.items():
            setattr(self, k, V(v) if isinstance(v, tuple) and k in P.NUM else v)

    def copy(self, **kw):
        p = P()
        for k in P.NUM:
            setattr(p, k, getattr(self, k).copy())
        p.weapon, p.hand_l, p.hand_r = self.weapon, self.hand_l, self.hand_r
        for k, v in kw.items():
            setattr(p, k, V(v) if isinstance(v, tuple) and k in P.NUM else v)
        return p


def mix(a, b, t):
    if t <= 0:
        return a.copy()
    if t >= 1:
        return b.copy()
    p = P()
    for k in P.NUM:
        setattr(p, k, getattr(a, k).lerp(getattr(b, k), t))
    p.weapon = a.weapon if a.weapon == b.weapon else ("blend", a.weapon, b.weapon, t)
    p.hand_l = a.hand_l if a.hand_l == b.hand_l else ("blend", a.hand_l, b.hand_l, t)
    p.hand_r = a.hand_r if a.hand_r == b.hand_r else ("blend", a.hand_r, b.hand_r, t)
    return p


def smooth(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def keys(t, table, ease=smooth):
    """Posenfolge [(Zeit, Pose), ...] zur Zeit t mischen."""
    if t <= table[0][0]:
        return table[0][1].copy()
    for (t0, p0), (t1, p1) in zip(table, table[1:]):
        if t <= t1:
            return mix(p0, p1, ease((t - t0) / max(t1 - t0, 1e-6)))
    return table[-1][1].copy()


def resolve_weapon(spec, Tc):
    kind = spec[0]
    if kind == "blend":
        a, b, t = resolve_weapon(spec[1], Tc), resolve_weapon(spec[2], Tc), spec[3]
        return a[0].lerp(b[0], t), a[1].lerp(b[1], t).normalized(), a[2].lerp(b[2], t).normalized()
    g, d, u = V(spec[1]), V(spec[2]).normalized(), V(spec[3]).normalized()
    if kind == "chest":
        R = Tc.to_3x3()
        return Tc @ g, (R @ d).normalized(), (R @ u).normalized()
    if kind == "aim":
        return Tc @ g, d, u
    return g, d, u        # world


def resolve_hand(spec, Tw, Tc):
    if isinstance(spec, str):
        local = {"grip": V((0, 0, 0)), "fore": FORE_LOCAL, "mag": MAG_LOCAL}[spec]
        return Tw @ (W0 @ local), True
    kind = spec[0]
    if kind == "blend":
        a, ga = resolve_hand(spec[1], Tw, Tc)
        b, gb = resolve_hand(spec[2], Tw, Tc)
        return a.lerp(b, spec[3]), (ga if spec[3] < 0.5 else gb)
    if kind == "chest":
        return Tc @ V(spec[1]), False
    return V(spec[1]), False


def solve(p):
    """Pose -> starre Transformation je Knochen (Armaturraum, Ruhe -> Pose)."""
    T = {"root": Matrix.Identity(4)}
    Rp = Euler(p.prot, "XYZ").to_matrix()
    T["pelvis"] = tr(p.pelvis) @ Rp.to_4x4() @ tr(-J["pelvis"])
    T["spine"] = T["pelvis"] @ rot_about(J["spine"], p.spine)
    T["chest"] = T["spine"] @ rot_about(J["chest"], p.chest)
    T["neck"] = T["chest"] @ rot_about(J["neck"], p.neck)
    T["head"] = T["neck"] @ rot_about(J["head"], p.head)
    g, d, u = resolve_weapon(p.weapon, T["chest"])
    if p.kick.length > 0:
        g = g - d * p.kick.x
        d = (d * math.cos(p.kick.y) + u * math.sin(p.kick.y)).normalized()
    T["weapon"] = frame(g, d, u) @ W0.inverted()
    T["muzzle"] = T["weapon"]
    Rw = T["weapon"].to_3x3().to_4x4()
    for s in ("l", "r"):
        S = T["chest"] @ J["shoulder_" + s]
        H, gripped = resolve_hand(getattr(p, "hand_" + s), T["weapon"], T["chest"])
        pole = getattr(p, "epole_" + s)
        mid, end = ik2(S, H, ARM1, ARM2, pole)
        T["upperarm_" + s] = limb_frame(S, mid, pole) @ limb_frame(J["shoulder_" + s], ELBOW_REST[s], ELBOW_POLE_REST[s]).inverted()
        T["lowerarm_" + s] = limb_frame(mid, end, pole) @ limb_frame(ELBOW_REST[s], HAND_REST[s], ELBOW_POLE_REST[s]).inverted()
        if gripped:
            T["hand_" + s] = tr(end) @ Rw @ tr(-HAND_REST[s])
        else:
            T["hand_" + s] = T["lowerarm_" + s]
        Hh = T["pelvis"] @ J["hip_" + s]
        A = getattr(p, "foot_" + s)
        kp = getattr(p, "kpole_" + s)
        mid, end = ik2(Hh, A, LEG1, LEG2, kp)
        T["thigh_" + s] = limb_frame(Hh, mid, kp) @ limb_frame(J["hip_" + s], J["knee_" + s], KNEE_POLE_REST).inverted()
        T["calf_" + s] = limb_frame(mid, end, kp) @ limb_frame(J["knee_" + s], J["ankle_" + s], KNEE_POLE_REST).inverted()
        T["foot_" + s] = tr(end) @ Euler(getattr(p, "frot_" + s), "XYZ").to_matrix().to_4x4() @ tr(-J["ankle_" + s])
    return T


# ---------------------------------------------------------------------------------------------------------------
# Grundhaltungen
# ---------------------------------------------------------------------------------------------------------------
AIM_G = V((0.22, -0.17, 1.43))
AIM_D = V((1, 0.03, 0))


def stand():
    return P()


def aim_stand():
    return P(pelvis=(0, 0, 0.93), prot=(0, 0, 0.25), spine=(0, 0.05, -0.15), chest=(0, 0, -0.12), neck=(0.1, 0.1, 0.02),
             head=(0.12, 0.08, 0), foot_l=(0.16, 0.15, 0.10), foot_r=(-0.12, -0.15, 0.10), frot_l=(0, 0, 0.25),
             frot_r=(0, 0, 0.6), kpole_l=(1, 0.3, 0), kpole_r=(0.6, -0.4, 0),
             epole_l=(0.2, 0.3, -1), epole_r=(0, -1, -0.4), weapon=("aim", AIM_G, AIM_D, (0, 0, 1)))


def kneel():
    return P(pelvis=(0, 0, 0.66), prot=(0, 0.08, 0.15), spine=(0, 0.06, -0.05), chest=(0, 0.04, -0.05),
             foot_l=(0.36, 0.14, 0.10), foot_r=(-0.45, -0.13, 0.12), frot_l=(0, 0, 0.1), frot_r=(0, 1.9, 0),
             kpole_l=(1, 0.2, 0.4), kpole_r=(0.3, 0, -1))


def aim_kneel():
    return kneel().copy(prot=(0, 0.08, 0.3), spine=(0, 0.06, -0.12), chest=(0, 0.02, -0.12), neck=(0.1, 0.12, 0.02),
                        head=(0.12, 0.08, 0), epole_l=(0.3, 0.4, -1), epole_r=(0, -1, -0.4),
                        weapon=("aim", AIM_G, AIM_D, (0, 0, 1)))


PRONE_FEET = dict(foot_l=(-0.80, 0.27, 0.06), foot_r=(-0.80, -0.27, 0.06), frot_l=(0, 1.55, 0.3), frot_r=(0, 1.55, -0.3),
                  kpole_l=(0, 0.3, -1), kpole_r=(0, -0.3, -1))


def prone():
    return P(pelvis=(0, 0, 0.17), prot=(0, 1.50, 0), spine=(0, -0.08, 0), chest=(0, -0.12, 0), neck=(0, -0.45, 0),
             head=(0, -0.45, 0), epole_l=(0, 0.6, -1), epole_r=(0, -0.6, -1),
             weapon=("world", (0.66, -0.12, 0.16), (1, 0.12, -0.04), (0, 0, 1)), **PRONE_FEET)


def aim_prone():
    return prone().copy(spine=(0, -0.12, 0), chest=(0, -0.22, 0), neck=(0, -0.5, 0), head=(0.1, -0.55, 0),
                        weapon=("world", (0.70, -0.11, 0.33), (1, 0.03, 0.03), (0, 0, 1)))


def dead_back():
    return P(pelvis=(-0.55, 0, 0.15), prot=(0.15, -1.55, 0.2), spine=(0, 0.05, 0), chest=(0, 0.05, 0), neck=(0, 0.2, 0.3),
             head=(0, 0.2, 0.4), foot_l=(0.30, 0.25, 0.08), foot_r=(0.25, -0.22, 0.08), frot_l=(0, -1.2, 0.4),
             frot_r=(0, -1.3, -0.5), kpole_l=(0, 0.3, 1), kpole_r=(0, -0.3, 1), epole_l=(0, 0.3, -1), epole_r=(0, -0.3, -1),
             weapon=("world", (-0.1, -0.62, 0.03), (0.9, -0.35, 0), (0, 0, 1)),
             hand_l=("world", (-0.85, 0.55, 0.05)), hand_r=("world", (-0.55, -0.55, 0.05)))


def dead_fwd():
    return P(pelvis=(0.80, 0, 0.13), prot=(-0.1, 1.55, 0.15), spine=(0, 0.05, 0), chest=(0, 0.02, 0), neck=(0.3, 0, 0.6),
             head=(0.5, 0, 0.5), foot_l=(0.02, 0.20, 0.07), foot_r=(0.05, -0.24, 0.07), frot_l=(0, 1.5, 0.3),
             frot_r=(0, 1.5, -0.3), kpole_l=(0, 0.3, -1), kpole_r=(0, -0.3, -1), epole_l=(0, 0.5, -1), epole_r=(0, -0.5, -1),
             weapon=("world", (1.35, -0.55, 0.03), (0.5, -0.85, 0), (0, 0, 1)),
             hand_l=("world", (1.45, 0.45, 0.05)), hand_r=("world", (1.0, -0.5, 0.05)))


def dead_side():
    return P(pelvis=(0, -0.70, 0.18), prot=(-1.5, 0.15, 0), spine=(0, 0.1, 0), chest=(0, 0.1, 0), neck=(0.3, 0.1, 0),
             head=(0.3, 0.1, 0), foot_l=(0.15, -0.05, 0.09), foot_r=(0.25, -0.05, 0.25), frot_l=(-1.4, 0, 0),
             frot_r=(-1.4, 0, 0), kpole_l=(1, 0, 0), kpole_r=(1, 0, 0), epole_l=(0, 0, 1), epole_r=(0, 0, -1),
             weapon=("world", (0.6, -0.8, 0.03), (1, -0.2, 0), (0, 0, 1)),
             hand_l=("world", (0.35, -0.85, 0.35)), hand_r=("world", (0.15, -1.25, 0.05)))


def dead_prone():
    return prone().copy(neck=(0.3, 0.1, 0.5), head=(0.5, 0.2, 0.4), epole_l=(0, 0.6, -1), epole_r=(0, -0.6, -1),
                        weapon=("world", (0.62, -0.45, 0.03), (0.9, -0.4, 0), (0, 0, 1)),
                        hand_l=("world", (0.75, 0.42, 0.04)), hand_r=("world", (0.45, -0.45, 0.04)))


# ---------------------------------------------------------------------------------------------------------------
# Bewegungen: Name -> (Bilder, Schleife?, Funktion t -> Pose)
# ---------------------------------------------------------------------------------------------------------------
def foot_cycle(t, stance, length, lift, x_front):
    """Fuss am Ort: Stuetzphase gleitet von vorn nach hinten, Schwungphase bogenfoermig zurueck nach vorn.
    Liefert (x, Hub, Neigung)."""
    t %= 1.0
    if t < stance:
        u = t / stance
        return x_front - length * u, 0.0, -0.25 * (1 - u) * (1 - u) + 0.45 * u ** 4
    u = (t - stance) / (1 - stance)
    x = x_front - length + length * smooth(u)
    return x, lift * math.sin(math.pi * u), 0.45 * (1 - u) ** 2 - 0.3 * u ** 2


def loco(t, base, stance, length, lift, x_front, bob, sway=0.04, width=0.12):
    p = base.copy()
    for s, off, y in (("l", 0.0, width), ("r", 0.5, -width)):
        x, h, pitch = foot_cycle(t + off, stance, length, lift, x_front)
        setattr(p, "foot_" + s, V((x, y, 0.10 + h)))
        setattr(p, "frot_" + s, V((0, pitch, 0)))
    ph = 2 * math.pi * t
    p.pelvis = base.pelvis + V((0, 0, bob * math.cos(2 * ph)))
    p.prot = base.prot + V((0.03 * math.sin(ph), 0, sway * math.sin(ph)))
    p.chest = base.chest + V((0, 0, -sway * 0.8 * math.sin(ph)))
    return p


def a_stand(t):
    p = stand()
    b = math.sin(2 * math.pi * t)
    p.pelvis = p.pelvis + V((0, 0, -0.005 * b))
    p.chest = p.chest + V((0, 0.015 * b, 0))
    p.head = V((0, 0, 0.15 * math.sin(2 * math.pi * t + 1)))
    return p


def a_walk(t):
    base = stand().copy(pelvis=(0, 0, 0.89), spine=(0, 0.06, 0))
    return loco(t, base, 0.6, CYCLE["Walk"] * 0.6, 0.12, 0.30, 0.015)


def a_run(t):
    base = stand().copy(pelvis=(0, 0, 0.86), spine=(0, 0.18, 0), chest=(0, 0.05, 0),
                        weapon=("chest", (0.30, -0.05, 1.20), (0.75, 0.45, 0.35), (0, 0, 1)))
    p = loco(t, base, 0.30, CYCLE["Run"] * 0.30, 0.28, 0.25, 0.03, sway=0.08)
    return p


def a_kneelwalk(t):
    base = P(pelvis=(0, 0, 0.70), prot=(0, 0.35, 0), spine=(0, 0.1, 0), chest=(0, -0.05, 0), neck=(0, -0.25, 0),
             head=(0, -0.15, 0), weapon=("aim", (0.24, -0.16, 1.36), (1, 0.05, -0.30), (0, 0, 1)),
             epole_l=(0.2, 0.4, -1), epole_r=(0, -1, -0.5), kpole_l=(1, 0.2, 0), kpole_r=(1, -0.2, 0))
    return loco(t, base, 0.6, CYCLE["KneelWalk"] * 0.6, 0.10, 0.24, 0.015, width=0.14)


def a_kneel(t):
    p = kneel()
    p.chest = p.chest + V((0, 0.015 * math.sin(2 * math.pi * t), 0))
    p.head = V((0, 0, 0.2 * math.sin(2 * math.pi * t)))
    return p


def a_prone(t):
    p = prone()
    p.chest = p.chest + V((0, 0.01 * math.sin(2 * math.pi * t), 0))
    return p


def a_crawl(t):
    p = prone().copy(neck=(0, -0.35, 0), head=(0, -0.35, 0))
    ph = 2 * math.pi * t
    p.pelvis = V((0.02 * math.sin(ph), 0.03 * math.sin(ph), 0.16))
    p.prot = V((0.10 * math.sin(ph), 1.50, 0.08 * math.sin(ph)))
    # Beine: abwechselnd Knie seitlich heranziehen und abstossen
    for s, off, y in (("l", 0.0, 1), ("r", 0.5, -1)):
        u = (t + off) % 1.0
        draw = math.sin(math.pi * u) if u < 0.5 else 0.0          # Heranziehen in der ersten Haelfte
        push = u >= 0.5
        x = -0.82 + 0.30 * (math.sin(math.pi * u * 2) if u < 0.5 else 0) * 1.0 if not push else -0.82 + 0.30 * (1 - (u - 0.5) * 2) * 0
        x = -0.82 + 0.32 * draw
        setattr(p, "foot_" + s, V((x, y * (0.27 + 0.15 * draw), 0.06)))
        setattr(p, "kpole_" + s, V((0, y * 1.0, -0.4)))
        setattr(p, "frot_" + s, V((0, 1.55, y * 0.6)))
    # linke Hand greift abwechselnd vor, die rechte fuehrt die Waffe
    u = t % 1.0
    reach = math.sin(math.pi * u)
    p.hand_l = ("world", (0.62 + 0.30 * reach, 0.30, 0.05 + 0.06 * math.sin(2 * math.pi * u) ** 2))
    w = math.sin(math.pi * ((u + 0.5) % 1.0))
    p.weapon = ("world", (0.50 + 0.18 * w, -0.24, 0.09), (1, 0.05, 0.02), (0, 0, 1))
    p.hand_r = "grip"
    p.epole_l = V((0, 0.6, -1))
    p.epole_r = V((0, -0.6, -1))
    return p


def sway(p, t, a=0.01):
    q = p.copy()
    q.chest = q.chest + V((0, a * math.sin(2 * math.pi * t), a * 0.6 * math.sin(2 * math.pi * t + 1)))
    return q


def fire(base):
    def f(t):
        k = math.exp(-((t - 0.15) / 0.12) ** 2)
        return base().copy(kick=(0.035 * k, 0.07 * k, 0), chest=base().chest + V((0, -0.04 * k, 0)))
    return f


def reload(base, prone_pose=False):
    def f(t):
        b = base()
        if prone_pose:
            w = ("world", (0.55, -0.10, 0.22), (0.85, 0.3, 0.2), (0, -0.7, 0.7))
            pouch = ("world", (0.30, 0.10, 0.10))
        else:
            w = ("chest", (0.26, -0.08, 1.24), (0.85, 0.35, -0.10), (0, -0.6, 0.8))
            pouch = ("chest", (0.18, 0.08, 1.20))
        tilted = b.copy(weapon=w, head=b.head + V((0, 0.35, 0)), hand_l="fore")
        at_mag = tilted.copy(hand_l="mag")
        at_pouch = tilted.copy(hand_l=pouch)
        return keys(t, [(0.0, b), (0.12, tilted), (0.22, at_mag), (0.40, at_pouch), (0.58, at_mag), (0.72, at_mag),
                        (0.82, tilted), (1.0, b)])
    return f


def throw(base, prone_pose=False):
    def f(t):
        b = base()
        held = b.copy(weapon=("chest", (0.24, 0.20, 1.12), (0.25, 0.15, 1.0), (1, 0, 0)), hand_l="grip")
        if prone_pose:
            hold = held.copy(weapon=("world", (0.55, 0.15, 0.12), (1, 0.2, 0.05), (0, 0, 1)), hand_r=("world", (0.45, -0.3, 0.15)))
            wind = hold.copy(prot=b.prot + V((-0.5, 0, 0)), hand_r=("world", (0.05, -0.35, 0.55)))
            rel = hold.copy(prot=b.prot + V((-0.3, 0, 0)), hand_r=("world", (0.85, -0.25, 0.55)))
            fol = hold.copy(hand_r=("world", (0.80, -0.15, 0.12)))
        else:
            hold = held.copy(hand_r=("chest", (0.20, -0.25, 1.22)))
            wind = hold.copy(chest=b.chest + V((0, -0.1, -0.5)), hand_r=("chest", (-0.25, -0.30, 1.70)),
                             epole_r=(-0.3, -1, 0))
            rel = hold.copy(chest=b.chest + V((0, 0.15, 0.45)), hand_r=("chest", (0.45, -0.22, 1.72)),
                            epole_r=(0, -1, -0.2))
            fol = hold.copy(chest=b.chest + V((0, 0.25, 0.35)), hand_r=("chest", (0.40, -0.05, 1.05)))
        return keys(t, [(0.0, b), (0.15, hold), (0.40, wind), (0.55, rel), (0.70, fol), (1.0, b)])
    return f


def hit(base):
    def f(t):
        b = base()
        k = math.sin(math.pi * min(t / 0.35, 1.0)) if t < 0.35 else max(0.0, 1 - (t - 0.35) / 0.65) * 0.3
        return b.copy(chest=b.chest + V((0.1 * k, -0.25 * k, 0.1 * k)), head=b.head + V((0, -0.35 * k, 0.2 * k)),
                      pelvis=b.pelvis + V((-0.03 * k, 0, 0)))
    return f


def die(start, mids, end):
    def f(t):
        table = [(0.0, start())] + [(tm, pm()) for tm, pm in mids] + [(1.0, end())]
        return keys(t, table, ease=lambda u: smooth(u) if u < 1 else 1)
    return f


def buckle():
    return stand().copy(pelvis=(0.05, 0, 0.70), spine=(0, 0.2, 0), chest=(0, 0.15, 0), kpole_l=(1, 0.2, 0),
                        kpole_r=(1, -0.2, 0), foot_l=(0.05, 0.13, 0.1), foot_r=(-0.05, -0.12, 0.1))


def sit_back():
    return stand().copy(pelvis=(-0.25, 0, 0.35), prot=(0, -0.4, 0), spine=(0, 0.3, 0), foot_l=(0.25, 0.18, 0.1),
                        foot_r=(0.2, -0.16, 0.1), kpole_l=(0.5, 0.3, 1), kpole_r=(0.5, -0.3, 1))


def kneel_slump():
    return kneel().copy(pelvis=(0.15, 0, 0.45), prot=(0, 0.6, 0.1), chest=(0, 0.3, 0))


def a_down(t):
    p = dead_back()
    ph = 2 * math.pi * t
    p.chest = p.chest + V((0, 0.03 * math.sin(ph), 0))
    p.foot_r = p.foot_r + V((-0.12 * (0.5 + 0.5 * math.sin(ph)), 0, 0))
    p.hand_r = ("chest", (0.14, -0.06, 1.30 + 0.02 * math.sin(ph)))
    p.head = p.head + V((0, 0, 0.2 * math.sin(ph * 0.5)))
    return p


def transition(table):
    return lambda t: keys(t, table)


def hands_down_kneel():
    return kneel().copy(pelvis=(0.05, 0, 0.55), prot=(0, 0.55, 0), chest=(0, 0.35, 0), hand_l=("world", (0.55, 0.25, 0.05)),
                        weapon=("world", (0.45, -0.18, 0.40), (1, 0.1, -0.3), (0, 0, 1)), epole_l=(0.3, 0.5, -1))


# ---- Taetigkeiten (Erweiterung 2026-11-15): Waffe auf dem Ruecken, Haende frei
BACK = ("chest", (-0.31, 0.02, 1.22), (0.05, 0.45, 0.90), (-1, 0, 0))


def a_melee(t):
    """Nahkampf: Ausfallschritt und Stoss mit der Waffe, zweimal je Schleife."""
    base = aim_stand().copy(weapon=("chest", (0.26, -0.14, 1.22), (1, 0.12, 0.05), (0, 0, 1)), head=(0, 0.05, 0),
                            neck=(0, 0.05, 0))
    u = (t * 2) % 1.0
    k = math.sin(math.pi * min(u / 0.45, 1.0)) if u < 0.45 else 0.0      # Stoss
    p = base.copy()
    p.pelvis = base.pelvis + V((0.12 * k, 0, -0.06 * k))
    p.chest = base.chest + V((0, 0.18 * k, 0.10 * k))
    p.foot_l = base.foot_l + V((0.18 * k, 0, 0))
    p.weapon = ("chest", (0.26 + 0.34 * k, -0.14, 1.22 + 0.05 * k), (1, 0.12, 0.05 - 0.15 * k), (0, 0, 1))
    return p


def a_dig(t):
    """Schanzen: gebeugt einstechen, anheben, zur Seite werfen (ohne Werkzeug - PLATZHALTER)."""
    stance = stand().copy(weapon=BACK, foot_l=(0.18, 0.16, 0.10), foot_r=(-0.12, -0.16, 0.10), frot_r=(0, 0, -0.4),
                          epole_l=(0, 0.6, -1), epole_r=(0, -0.6, -1))
    stab = stance.copy(pelvis=(0.0, 0, 0.80), prot=(0, 0.25, 0), spine=(0, 0.35, 0), chest=(0, 0.25, 0), neck=(0, -0.3, 0),
                       hand_r=("world", (0.44, -0.08, 0.80)), hand_l=("world", (0.56, 0.10, 0.64)))
    push = stab.copy(pelvis=(0.03, 0, 0.74), spine=(0, 0.45, 0),
                     hand_r=("world", (0.50, -0.08, 0.66)), hand_l=("world", (0.62, 0.10, 0.48)))
    lift = stance.copy(pelvis=(0.0, 0, 0.88), prot=(0, 0.05, 0), spine=(0, 0.12, 0), chest=(0, 0.05, 0.25),
                       hand_r=("world", (0.30, -0.02, 0.95)), hand_l=("world", (0.50, 0.18, 0.80)))
    toss = stance.copy(pelvis=(0.0, 0, 0.90), spine=(0, 0.05, 0), chest=(0, 0.0, 0.75),
                       hand_r=("world", (0.10, 0.30, 1.10)), hand_l=("world", (0.10, 0.62, 1.15)))
    return keys(t, [(0.0, stab), (0.22, push), (0.50, lift), (0.72, toss), (1.0, stab)])


def a_treat(t):
    """Erste Hilfe: kniend ueber den Verwundeten gebeugt, die Haende arbeiten abwechselnd."""
    b = math.sin(2 * math.pi * t * 2)
    return kneel().copy(weapon=BACK, pelvis=(0.05, 0, 0.58), prot=(0, 0.45, 0.1), spine=(0, 0.25, 0), chest=(0, 0.20 + 0.04 * b, 0),
                        neck=(0, -0.1, 0), head=(0, 0.15, 0.15 * math.sin(2 * math.pi * t)),
                        epole_l=(0, 0.6, -0.6), epole_r=(0, -0.6, -0.6),
                        hand_r=("world", (0.52, -0.12, 0.22 + 0.05 * b)), hand_l=("world", (0.56, 0.12, 0.22 - 0.05 * b)))


def a_mount(t):
    """Einsteigen: greift abwechselnd nach oben und setzt den Fuss auf."""
    ph = 2 * math.pi * t
    up_l = 0.5 + 0.5 * math.sin(ph)
    up_r = 0.5 - 0.5 * math.sin(ph)
    return stand().copy(weapon=BACK, pelvis=(0.05, 0, 0.94 + 0.05 * abs(math.sin(ph))), spine=(0, 0.12, 0), neck=(0, -0.2, 0),
                        foot_l=(0.22, 0.12, 0.10 + 0.30 * up_l), foot_r=(0.18, -0.12, 0.10 + 0.30 * up_r),
                        epole_l=(0, 0.4, -1), epole_r=(0, -0.4, -1),
                        hand_l=("chest", (0.42, 0.20, 1.45 + 0.30 * up_r)), hand_r=("chest", (0.42, -0.20, 1.45 + 0.30 * up_l)))


def a_dismount(t):
    """Absitzen: Absprung aus ~0,5 m, Landung in der Hocke, aufrichten (am Ort)."""
    air = stand().copy(pelvis=(0, 0, 1.38), spine=(0, 0.15, 0), foot_l=(0.10, 0.12, 0.55), foot_r=(-0.05, -0.12, 0.60),
                       kpole_l=(1, 0.2, 0.2), kpole_r=(1, -0.2, 0.2))
    land = stand().copy(pelvis=(0.05, 0, 0.66), spine=(0, 0.30, 0), chest=(0, 0.10, 0), foot_l=(0.12, 0.14, 0.10),
                        foot_r=(-0.10, -0.14, 0.10), kpole_l=(1, 0.3, 0), kpole_r=(1, -0.3, 0))
    return keys(t, [(0.0, air), (0.35, land), (0.55, land), (1.0, stand())], ease=lambda u: u * u if u < 1 else 1)


ANIMS = {
    # Zustaende (Schleifen)
    "Stand": (60, True, a_stand),
    "Walk": (30, True, a_walk),
    "Run": (20, True, a_run),
    "Kneel": (60, True, a_kneel),
    "KneelWalk": (30, True, a_kneelwalk),
    "Prone": (60, True, a_prone),
    "Crawl": (40, True, a_crawl),
    "AimStand": (60, True, lambda t: sway(aim_stand(), t)),
    "AimKneel": (60, True, lambda t: sway(aim_kneel(), t)),
    "AimProne": (60, True, lambda t: sway(aim_prone(), t, 0.006)),
    "Down": (90, True, a_down),
    "Melee": (30, True, a_melee),
    "Dig": (40, True, a_dig),
    "Treat": (60, True, a_treat),
    "Mount": (30, True, a_mount),
    "Dismount": (24, False, a_dismount),
    # Einmalbewegungen
    "Fire_Stand": (8, False, fire(aim_stand)),
    "Fire_Kneel": (8, False, fire(aim_kneel)),
    "Fire_Prone": (8, False, fire(aim_prone)),
    "Reload_Stand": (60, False, reload(stand)),
    "Reload_Kneel": (60, False, reload(kneel)),
    "Reload_Prone": (60, False, reload(prone, True)),
    "Throw_Stand": (36, False, throw(stand)),
    "Throw_Kneel": (36, False, throw(kneel)),
    "Throw_Prone": (40, False, throw(prone, True)),
    "Hit_Stand": (12, False, hit(stand)),
    "Hit_Kneel": (12, False, hit(kneel)),
    "Hit_Prone": (12, False, hit(prone)),
    "Die_Stand_0": (36, False, die(stand, [(0.35, buckle)], dead_fwd)),
    "Die_Stand_1": (36, False, die(stand, [(0.40, sit_back)], dead_back)),
    "Die_Stand_2": (36, False, die(stand, [(0.35, buckle)], dead_side)),
    "Die_Kneel_0": (30, False, die(kneel, [(0.4, kneel_slump)], dead_fwd)),
    "Die_Prone_0": (24, False, die(prone, [], dead_prone)),
    # Haltungswechsel
    "StandToKneel": (15, False, transition([(0, stand()), (1, kneel())])),
    "KneelToStand": (15, False, transition([(0, kneel()), (1, stand())])),
    "KneelToProne": (24, False, transition([(0, kneel()), (0.5, hands_down_kneel()), (1, prone())])),
    "ProneToKneel": (24, False, transition([(0, prone()), (0.5, hands_down_kneel()), (1, kneel())])),
    "StandToProne": (30, False, transition([(0, stand()), (0.3, kneel()), (0.6, hands_down_kneel()), (1, prone())])),
    "ProneToStand": (36, False, transition([(0, prone()), (0.4, hands_down_kneel()), (0.7, kneel()), (1, stand())])),
}
FRAME_LOOPS = ["Walk", "Run", "KneelWalk", "Crawl"]
FRAMES_PER_LOOP = 8


# ---------------------------------------------------------------------------------------------------------------
# Aufbau in Blender
# ---------------------------------------------------------------------------------------------------------------
def build_armature():
    arm = bpy.data.armatures.new("Armature")
    ob = bpy.data.objects.new("Armature", arm)
    bpy.context.scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    table = bone_table()
    for name in BONES:
        head, tail, parent = table[name]
        eb = arm.edit_bones.new(name)
        eb.head, eb.tail = head, tail
        eb.roll = 0.0
        if parent:
            eb.parent = arm.edit_bones[parent]
            eb.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    for pb in ob.pose.bones:
        pb.rotation_mode = "QUATERNION"
    return ob


def bind(mesh_ob, arm_ob):
    me = mesh_ob.data
    attr = me.attributes["bone"]
    groups = {name: mesh_ob.vertex_groups.new(name=name) for name in BONES}
    for poly in me.polygons:
        g = groups[BONES[attr.data[poly.index].value - 1]]
        g.add(list(poly.vertices), 1.0, "REPLACE")
    me.attributes.remove(attr)
    mod = mesh_ob.modifiers.new("Skelett", "ARMATURE")
    mod.object = arm_ob
    mesh_ob.parent = arm_ob


def apply_pose(arm_ob, T, frame=None, prev=None):
    """Starre Transformationen als Pose setzen (und auf Wunsch als Schluesselbild)."""
    table = bone_table()
    rest = {b.name: b.matrix_local.copy() for b in arm_ob.data.bones}
    for name in BONES:
        parent = table[name][2]
        Tp = T[parent] if parent else Matrix.Identity(4)
        basis = rest[name].inverted() @ Tp.inverted() @ T[name] @ rest[name]
        loc, rot, _ = basis.decompose()
        pb = arm_ob.pose.bones[name]
        if prev is not None and name in prev and prev[name].dot(rot) < 0:
            rot = -rot
        if prev is not None:
            prev[name] = rot.copy()
        pb.location = loc
        pb.rotation_quaternion = rot
        pb.scale = (1, 1, 1)
        if frame is not None:
            pb.keyframe_insert("location", frame=frame)
            pb.keyframe_insert("rotation_quaternion", frame=frame)


def make_action(arm_ob, name, frames, loop, fn):
    act = bpy.data.actions.new("AS_Soldier_" + name)
    arm_ob.animation_data_create()
    arm_ob.animation_data.action = act
    prev = {}
    last = frames if loop else frames - 1
    for f in range(0, last + 1):
        t = f / frames if loop else f / max(frames - 1, 1)
        apply_pose(arm_ob, solve(fn(t % 1.0 if loop and f < frames else (0.0 if loop else t))), frame=f, prev=prev)
    for fc in act.fcurves:
        for kp in fc.keyframe_points:
            kp.interpolation = "LINEAR"
    return act, last


def export_fbx(path, objects, anim, scale_all=False):
    bpy.ops.object.select_all(action="DESELECT")
    for o in objects:
        o.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={o.type for o in objects},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL" if scale_all else "FBX_SCALE_NONE",
                             axis_forward="-Z", axis_up="Y",
                             mesh_smooth_type="FACE", colors_type="LINEAR", add_leaf_bones=False,
                             primary_bone_axis="Y", secondary_bone_axis="X", use_armature_deform_only=False,
                             bake_anim=anim, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False,
                             bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0,
                             path_mode="STRIP")


def bake_static(mesh_ob, name):
    """Aktuelle Pose als statische Figur (Einzelbild der mittleren Stufe) ausgeben."""
    dg = bpy.context.evaluated_depsgraph_get()
    ev = mesh_ob.evaluated_get(dg)
    me = bpy.data.meshes.new_from_object(ev, preserve_all_data_layers=True, depsgraph=dg)
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    export_fbx("{}/{}.fbx".format(OUT, name), [ob], False)
    bpy.data.objects.remove(ob)
    bpy.data.meshes.remove(me)


def render_preview(arm_ob, mesh_ob, names, path):
    """Schnelle Vorschau (Workbench, Eckpunktfarben): je Bewegung einige Bilder nebeneinander."""
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "VERTEX"
    scene.render.resolution_x, scene.render.resolution_y = 1500, 420
    cam = bpy.data.objects.get("PrevCam") or bpy.data.objects.new("PrevCam", bpy.data.cameras.new("PrevCam"))
    if cam.name not in scene.collection.objects:
        scene.collection.objects.link(cam)
    cam.data.type = "ORTHO"
    cam.data.ortho_scale = 6.0
    scene.camera = cam
    copies = []
    for name in names:
        frames, loop, fn = ANIMS[name]
        for k, t in enumerate((0.0, 0.25, 0.5, 0.75, 1.0 if not loop else 0.875)):
            apply_pose(arm_ob, solve(fn(t)))
            bpy.context.view_layer.update()
            dg = bpy.context.evaluated_depsgraph_get()
            me = bpy.data.meshes.new_from_object(mesh_ob.evaluated_get(dg), preserve_all_data_layers=True, depsgraph=dg)
            o = bpy.data.objects.new("prev", me)
            o.location = (k * 2.2, 0, 0)
            scene.collection.objects.link(o)
            copies.append(o)
        mesh_ob.hide_render = True
        for view in ("seite", "schraeg"):
            if view == "seite":
                cam.location = (4.4, -12.0, 0.9)
                cam.rotation_euler = (math.radians(90), 0, 0)
                cam.data.ortho_scale = 11.5
            else:
                cam.location = (4.4 - 7.0, -9.0, 7.0)
                cam.rotation_euler = (math.radians(55), 0, math.radians(-38))
                cam.data.ortho_scale = 12.5
            scene.render.filepath = "{}/{}_{}.png".format(path, name, view)
            bpy.ops.render.render(write_still=True)
        for o in copies:
            me = o.data
            bpy.data.objects.remove(o)
            bpy.data.meshes.remove(me)
        copies = []
        mesh_ob.hide_render = False
        mk.log("Vorschau " + name)


def main():
    mk.set_log_name("Soldat-Skelett")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.render.fps = FPS
    os.makedirs(OUT, exist_ok=True)
    os.makedirs(ANIM_OUT, exist_ok=True)
    arm_ob = build_armature()
    mesh_ob = build_figure().to_object("SK_Soldier")
    mesh_ob.data.polygons.foreach_set("use_smooth", [True] * len(mesh_ob.data.polygons))
    bind(mesh_ob, arm_ob)
    mk.log("Figur: {} Dreiecke, {} Knochen".format(len(mesh_ob.data.polygons), len(BONES)))

    only = None
    for a in mk.args():
        if a.startswith("--only="):
            only = set(a.split("=", 1)[1].split(","))
    if mk.flag("--preview"):
        names = sorted(only) if only else list(ANIMS)
        render_preview(arm_ob, mesh_ob, names, mk.WORK_DIR + "/Rig")
        return

    # Figur mit Skelett (Ruhehaltung)
    arm_ob.animation_data_clear()
    apply_pose(arm_ob, solve(stand()))
    for pb in arm_ob.pose.bones:
        pb.location = (0, 0, 0)
        pb.rotation_quaternion = (1, 0, 0, 0)
    # Skelett: Massstab in die Daten (sonst kommen die Knochen der Bewegungen in Metern statt cm an)
    export_fbx("{}/SK_Soldier.fbx".format(OUT), [arm_ob, mesh_ob], False, scale_all=True)

    # Einzelbilder der Schleifen und statische Haltungsfiguren (mittlere/ferne Stufe)
    for loop in FRAME_LOOPS:
        frames, _, fn = ANIMS[loop]
        for k in range(FRAMES_PER_LOOP):
            apply_pose(arm_ob, solve(fn(k / FRAMES_PER_LOOP)))
            bpy.context.view_layer.update()
            bake_static(mesh_ob, "SM_Soldier_{}_{}".format(loop, k))
    for name, pose in (("SM_Soldier_Stand", stand), ("SM_Soldier_Kneel", aim_kneel), ("SM_Soldier_Prone", aim_prone)):
        apply_pose(arm_ob, solve(pose()))
        bpy.context.view_layer.update()
        bake_static(mesh_ob, name)
    mk.log("Einzelbilder: {} Schleifen x {}".format(len(FRAME_LOOPS), FRAMES_PER_LOOP))

    # Bewegungen
    count = 0
    for name, (frames, loop, fn) in ANIMS.items():
        if only and name not in only:
            continue
        act, last = make_action(arm_ob, name, frames, loop, fn)
        bpy.context.scene.frame_start = 0
        bpy.context.scene.frame_end = last
        export_fbx("{}/AS_Soldier_{}.fbx".format(ANIM_OUT, name), [arm_ob], True, scale_all=True)
        arm_ob.animation_data.action = None
        bpy.data.actions.remove(act)
        count += 1
    mk.log("{} Bewegungen ausgegeben".format(count))


main()
