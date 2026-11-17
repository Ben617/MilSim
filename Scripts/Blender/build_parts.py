"""Kapitel FM, FM-4: Einzelpruefung der Teile des Baukastens (milkit).

Ausfuehren:
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_parts.py -- [--no-render]

Jedes Teil wird allein an seinem Bezugspunkt gebaut und geprueft:
  - Bezugspunkt: "Achse" (Mitte der Grenzen in X und Z im Ursprung, Raeder), "Unterseite" (Unterkante z = 0, Mitte in
    X und Y im Ursprung, Aufbauten), "Ansatz" (Rohr beginnt bei x = 0 auf der Achse), "Drehpunkt" (Station: Unterkante
    z = 0 im Drehkranz), Toleranz 1 cm
  - Sockets (Muendung vor dem Rohransatz, Laenge wie bestellt)
  - Texeldichte UV 0 (1024 px/m +-25 %, wie MilModelCheck)
  - Flaechen nach aussen (Volumen mit Vorzeichen > 0)
  - Dreiecke
Bericht: Saved/Reports/Parts_<Zeit>.md, Tafel: Saved/Blender/Parts.png
"""

import datetime
import math
import os
import sys

import bmesh
import bpy
from mathutils import Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402

TOL = 0.01


def measure(ob):
    me = ob.data
    bm = bmesh.new()
    bm.from_mesh(me)
    bmesh.ops.triangulate(bm, faces=bm.faces[:])
    uv = bm.loops.layers.uv["UVMap"]
    world, uvarea, volume = 0.0, 0.0, 0.0
    for f in bm.faces:
        a, b, c = (l.vert.co for l in f.loops)
        world += f.calc_area()
        ua, ub, uc = (l[uv].uv for l in f.loops)
        uvarea += abs((ub - ua).cross(uc - ua)) * 0.5
        volume += a.dot(b.cross(c)) / 6.0
    tris = len(bm.faces)
    bm.free()
    texel = math.sqrt(uvarea / world) * 1024.0 if world > 0 else -1.0
    lo, hi = mk.bounds(ob)
    return {"tris": tris, "texel": texel, "volume": volume, "lo": lo, "hi": hi}


def check_reference(ref, lo, hi):
    c = (lo + hi) * 0.5
    if ref == "Achse":
        return abs(c.x) <= TOL and abs(c.z) <= TOL, "Mitte x {:.3f} z {:.3f}".format(c.x, c.z)
    if ref == "Unterseite":
        return abs(lo.z) <= TOL and abs(c.x) <= TOL and abs(c.y) <= TOL, \
            "Unterkante {:.3f}, Mitte x {:.3f} y {:.3f}".format(lo.z, c.x, c.y)
    if ref == "Ansatz":
        return abs(lo.x) <= TOL * 3 and abs(c.y) <= TOL and abs(c.z) <= TOL * 3, \
            "Beginn x {:.3f}, Achse y {:.3f} z {:.3f}".format(lo.x, c.y, c.z)
    if ref == "Drehpunkt":
        return abs(lo.z) <= TOL, "Unterkante {:.3f}".format(lo.z)
    return True, "-"


# Teil: (Name, Bezug, Baufunktion(kit) -> Sockets {Name: Lage} oder None, Pruefung der Sockets(sockets) -> (ok, Text))
def muzzle_check(length):
    def f(s):
        m = s.get("Muzzle")
        ok = m is not None and abs(m.x - length) <= TOL and abs(m.y) <= TOL
        return ok, "Muendung x {:.3f} (Soll {:.3f})".format(m.x if m else -1, length)
    return f


def gun_pair_check(s):
    g, m = s.get("Gun"), s.get("Muzzle")
    ok = g is not None and m is not None and m.x > g.x
    return ok, "Rohransatz x {:.3f}, Muendung x {:.3f}".format(g.x if g else -1, m.x if m else -1)


PARTS = [
    ("Rad 1,2 m (Radfahrzeug)", "Achse", lambda k: mk.wheel(k, "Rad", (0, 0, 0), 1), None),
    ("Laufrolle doppelt", "Achse", lambda k: mk.road_wheel(k, "Laufrolle", (0, 0, 0), 1), None),
    ("Treibrad", "Achse", lambda k: mk.sprocket(k, "Treibrad", (0, 0, 0), 1), None),
    ("Leitrad", "Achse", lambda k: mk.idler(k, "Leitrad", (0, 0, 0), 1), None),
    ("Stuetzrolle", "Achse", lambda k: mk.return_roller(k, "Stuetzrolle", (0, 0, 0), 1), None),
    ("Kette (Laufwerk 4 m)", "frei", lambda k: mk.track(k, "Kette", 0.0, 0.6, [(2.0, 0.6, 0.33), (-2.0, 0.55, 0.3)]
                                                        + [(x, 0.37, 0.35) for x in (1.2, 0.4, -0.4, -1.2)]), None),
    ("Seitenschuerze", "frei", lambda k: mk.side_skirt(k, "Schuerze", -2.0, 2.0, 0.5, 1.1, 0.0, 1, 4), None),
    ("Kuehlergitter", "frei", lambda k: mk.grille(k, "Gitter", (0, 0, 0), (0.7, 0.35), 1), None),
    ("Deckgitter", "Unterseite", lambda k: mk.deck_grille(k, "Deckgitter", (0, 0, 0), (1.2, 0.8)), None),
    ("Luke rund", "Unterseite", lambda k: mk.hatch_round(k, "Luke", (0.0, 0, 0), 0.33, handle=True), None),
    ("Luke eckig", "Unterseite", lambda k: mk.hatch_rect(k, "Luke", (0, 0, 0), (0.9, 0.7)), None),
    ("Winkelspiegel", "Unterseite", lambda k: mk.periscope(k, "Spiegel", (0, 0, 0)), None),
    ("Spiegelkranz", "frei", lambda k: mk.periscope_ring(k, "Kranz", (0, 0, 0), 0.5), None),
    ("Staukasten", "Unterseite", lambda k: mk.stowage_box(k, "Kasten", (0, 0, 0), (1.2, 0.4, 0.3)), None),
    ("Korb", "Unterseite", lambda k: mk.basket(k, "Korb", (0, 0, 0), (1.4, 0.8, 0.35)), None),
    ("Leuchtengruppe", "frei", lambda k: mk.light_cluster(k, "Leuchte", (0, 0, 0), 1), None),
    ("Abschlepphaken", "frei", lambda k: mk.tow_hook(k, "Haken", (0, 0, 0)), None),
    ("Antennenfuss", "Unterseite", lambda k: mk.antenna_base(k, "Antenne", (0, 0, 0)), None),
    ("Nebelwurfanlage", "frei", lambda k: mk.smoke_launchers(k, "Nebel", (0, 0, 0), 1), None),
    ("Optikkopf", "Unterseite", lambda k: mk.sight_head(k, "Optik", (0, 0, 0)), None),
    ("Rohr 120 mm mit Rauchabsauger", "Ansatz",
     lambda k: {"Muzzle": mk.gun_barrel(k, "Rohr", (0, 0, 0), 5.3, 120, fume=(0.45, 0.6))}, muzzle_check(5.3)),
    ("Rohr 155 mm mit Muendungsbremse", "Ansatz",
     lambda k: {"Muzzle": mk.gun_barrel(k, "Rohr", (0, 0, 0), 8.0, 155, fume=(0.6, 0.7), brake=True)}, muzzle_check(8.0)),
    ("Maschinenkanone 30 mm", "Ansatz",
     lambda k: {"Muzzle": mk.gun_barrel(k, "Rohr", (0, 0, 0), 2.4, 30)}, muzzle_check(2.4)),
    ("Maschinengewehr 12,7 mm", "frei",
     lambda k: {"Gun": Vector((0, 0, 0)), "Muzzle": mk.machine_gun(k, "MG", (0, 0, 0))}, gun_pair_check),
    ("Waffenstation 12,7 mm", "Drehpunkt",
     lambda k: dict(zip(("Gun", "Muzzle"), mk.rws(k, "Station", Vector((0, 0, 0))))), gun_pair_check),
    ("Hauptrotor 4 Blatt (2 m)", "frei", lambda k: {"Rotor": mk.rotor(k, "Rotor", (0, 0, 0.5), 2.0)}, None),
    ("Stummelfluegel", "frei", lambda k: mk.stub_wing(k, "Fluegel", (0, 0, 0), 1, 2.4, 1.0), None),
]


def build_part(label, fn):
    kit = mk.start("Teile")
    result = fn(kit)
    sockets = result if isinstance(result, dict) else {}
    ob = kit.join(label)
    mk.triangulate_and_uv(ob, pack=False)
    return ob, sockets


def render_sheet(results):
    """Alle Teile in einem Raster nebeneinander (je Feld 9 m) und eine Aufnahme von schraeg oben."""
    kit = mk.start("Teile")
    cols = 7
    for i, (label, ref, fn, _) in enumerate(PARTS):
        before = len(kit.objects)
        fn(kit)
        dx, dy = (i % cols) * 5.0, -(i // cols) * 5.0
        for ob in kit.objects[before:]:
            ob.location = (dx, dy, 1.0 if ref == "Achse" else 0.0)
    mk.preview_paint(kit.materials[0], None)
    rows = (len(PARTS) + cols - 1) // cols
    center = ((cols - 1) * 2.5, -(rows - 1) * 2.5, 0.3)
    scene = bpy.context.scene
    mk.previews(kit.objects[0], "Parts", center, 40.0,
                {"tafel": ((center[0] + 2, center[1] - 17, 13), center, 30)})


def main():
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    lines = ["# Teilebaukasten (FM-4) {}".format(stamp), "",
             "Jedes Teil allein an seinem Bezugspunkt gebaut (Scripts/Blender/milkit.py, Pruefung build_parts.py).", "",
             "| Teil | Bezug | Lage | Sockets | Texel px/m | Volumen | Dreiecke | Ergebnis |",
             "|---|---|---|---|---|---|---|---|"]
    passed = 0
    for label, ref, fn, sock_check in PARTS:
        ob, sockets = build_part(label, fn)
        m = measure(ob)
        ok_ref, ref_text = check_reference(ref, m["lo"], m["hi"])
        ok_sock, sock_text = sock_check(sockets) if sock_check else (True, ", ".join(sorted(sockets)) or "-")
        ok_texel = abs(m["texel"] / 1024.0 - 1.0) <= 0.25
        ok_vol = m["volume"] > 0
        ok = ok_ref and ok_sock and ok_texel and ok_vol
        passed += 1 if ok else 0
        lines.append("| {} | {} | {}{} | {}{} | {:.0f}{} | {:.4f}{} | {} | {} |".format(
            label, ref, ref_text, "" if ok_ref else " **falsch**", sock_text, "" if ok_sock else " **falsch**",
            m["texel"], "" if ok_texel else " **ausserhalb**", m["volume"], "" if ok_vol else " **innen**",
            m["tris"], "bestanden" if ok else "**Fehler**"))
        mk.log("{}: {}".format(label, "bestanden" if ok else "FEHLER"))
    lines[2] = "{} von {} Teilen bestanden. ".format(passed, len(PARTS)) + lines[2]
    out = "{}/Saved/Reports/Parts_{}.md".format(mk.PROJECT, stamp)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    mk.log("{} von {} Teilen bestanden, Bericht: {}".format(passed, len(PARTS), out))
    if not mk.flag("--no-render"):
        render_sheet(None)


main()
