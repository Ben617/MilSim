"""Kapitel FM, FM-5: Fahrzeugreihe nach Familien aus dem Teilebaukasten (milkit).

Ausfuehren (Blender 4.2 LTS, ohne Fenster), alle oder einzelne Fahrzeuge:
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles.py -- [--only DA_Vehicle_DEU_Leopard2A7] [--bake 4096] [--no-preview]

Familien: Kettenfahrzeug (Kampfpanzer, Schuetzenpanzer, Panzerhaubitze), Radfahrzeug, Hubschrauber. Je Fahrzeug ein
Satz Formwerte (STYLES); Masse aus Data/Art/Vehicles/models.csv (UNGEPRUEFT, aus dem Gedaechtnis), Zahl der Stationen
und Sitze wie die Definitionen (Data/Real, Stand 2026-11-12). Der Boxer hat ein eigenes Skript (build_boxer.py).

Die Formen sind GATTUNGSTYPISCH und frei gestaltet (Keilturm, Gussturm mit Reaktivpanzerung, Kastenturm, Bootswanne,
Tandem- und Nebeneinander-Cockpit, Koaxialrotor) - keine Herstellerzeichnungen, keine Hoheitszeichen, keine Kopie
eines bestehenden Spielmodells. Einzelheiten (Platten, Lampen, Kaesten) sind erfunden.

Stationen: Station 0 (Turm samt Hauptwaffe, Koax-MG, Lenkflugkoerper-Werfer) ist ein eigenes, drehbares Teil mit
Ursprung im Socket "Turret"; die Sockets Gun_i/Muzzle_i aller Stationen auf dem Turm liegen in dessen Datei.
Hubschrauber: keine Stationsteile, aber ein Rotorteil (<id>_Rotor.fbx, Ursprung in der Nabe, Socket "Rotor").
"""

import csv
import math
import sys

from mathutils import Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402

S = (-1, 1)
ROWS = {r["id"]: r for r in csv.DictReader(open(mk.PROJECT + "/Data/Art/Vehicles/models.csv", encoding="utf-8"))}


def dims(mid):
    r = ROWS[mid]
    return float(r["length_m"]), float(r["width_m"]), float(r["height_m"])


def seat_list(n, front, rear, z, y):
    """Sitze vorn beginnend, abwechselnd rechts und links (wie der Grundkoerper)."""
    rows = max((n + 1) // 2, 1)
    out = []
    for s in range(n):
        row = s // 2
        x = front + (rear - front) * (row / (rows - 1) if rows > 1 else 0.0)
        out.append(Vector((x, -y if s % 2 == 0 else y, z)))
    return out


def turret_body(kit, name, pivot, levels, bevel=0.03):
    """Turm als konvexer Koerper aus Hoehenschichten: levels = [(dz, [(x, y), ...]), ...] relativ zum Drehpunkt;
    Punkte mit y > 0 werden gespiegelt. Liefert die Dachhoehe (absolut)."""
    pts = []
    for dz, poly in levels:
        for x, y in poly:
            for s in ((-1, 1) if y > 0 else (1,)):
                pts.append(pivot + Vector((x, s * y, dz)))
    kit.hull(name, pts, bevel, 3)
    return pivot.z + max(dz for dz, _ in levels)


def ellipse(rx_front, rx_rear, ry, n=10, x0=0.0):
    """Halbe Ellipse (y >= 0) mit verschiedenem Vorder- und Hinterradius - fuer Gusstuerme."""
    out = []
    for k in range(n + 1):
        a = math.pi * k / n
        x = math.cos(a)
        out.append((x0 + x * (rx_front if x >= 0 else rx_rear), math.sin(a) * ry))
    return out


# ================================================================== Kettenfahrzeuge

def tracked(kit, mid, p):
    L, W, H = dims(mid)
    n = int(ROWS[mid]["road_wheels"])
    hl, hw = L / 2, W / 2
    G = 0.07                                   # Kettendicke: Raeder stehen um G hoeher
    wr = p.get("wheel_r", 0.33)
    tw = p.get("track_w", 0.60)
    skirt = p.get("skirt", 0.05)
    hw_u = hw - skirt
    ty = hw_u - tw / 2 - 0.03
    deck = p["deck"]
    top_z = G + 2 * wr + 0.06
    fender = p.get("fender", top_z + 0.08 + G + 0.06)
    xs = [hl - p.get("front_gap", 1.05) - (L - p.get("front_gap", 1.05) - p.get("rear_gap", 0.95)) * k / (n - 1)
          for k in range(n)]
    sf = p.get("sprocket_front", False)
    spr = (hl - 0.40 if sf else -hl + 0.40, G + p.get("sprocket_h", 0.62))
    idl = (-hl + 0.42 if sf else hl - 0.42, G + p.get("idler_h", 0.56))

    # Laufwerk
    for s in S:
        y = s * ty
        circles = []
        for x in xs:
            mk.road_wheel(kit, "Laufrolle", (x, y, G + wr), s, wr, tw * 0.85)
            circles.append((x, G + wr, wr))
        mk.sprocket(kit, "Treibrad", (spr[0], y, spr[1]), s, 0.31, tw * 0.8)
        mk.idler(kit, "Leitrad", (idl[0], y, idl[1]), s, 0.28, tw * 0.8)
        circles += [(spr[0], spr[1], 0.31), (idl[0], idl[1], 0.28)]
        for k in range(p.get("return_rollers", 3)):
            x = xs[0] - (xs[0] - xs[-1]) * (k + 0.5) / p.get("return_rollers", 3)
            mk.return_roller(kit, "Stuetzrolle", (x, y, top_z), s, 0.08, tw * 0.6)
            circles.append((x, top_z, 0.08))
        mk.track(kit, "Kette", y, tw, circles, thickness=G)

    # Unterwanne zwischen den Ketten, Oberwanne ueber Ketten und Kotfluegeln
    hy = ty - tw / 2 - 0.04
    belly = p.get("belly", 0.45)
    nose_z = p.get("nose_z", fender + 0.08)
    pts = []
    for s in S:
        pts += [(hl - 0.02, s * hy, nose_z), (hl - p.get("lower_glacis", 0.9), s * hy, belly),
                (-hl + 0.25, s * hy, belly), (-hl + 0.02, s * hy, fender + 0.05)]
    kit.hull("Unterwanne", pts, 0.02, 2)
    gl = p.get("glacis", 1.6)
    rd = p.get("rear_drop", 0.05)
    side_in = p.get("side_in", 0.0)           # Seiten oben eingezogen
    pts = []
    for s in S:
        pts += [(hl - 0.05, s * hw_u, fender), (hl, s * (hw_u - 0.10), nose_z), (hl - gl, s * (hw_u - side_in), deck),
                (-hl + 0.06, s * (hw_u - side_in), deck - rd), (-hl, s * hw_u, fender), (-hl, s * hw_u, deck - rd - 0.08)]
    kit.hull("Oberwanne", pts, 0.025, 3)
    if skirt > 0:
        for s in S:
            mk.side_skirt(kit, "Schuerze", -hl + 0.30, hl - 0.25, G + wr * 1.15, fender + 0.03, s * hw_u, s,
                          p.get("skirt_panels", 5), skirt)

    # Bug und Heck
    for s in S:
        mk.light_cluster(kit, "Scheinwerfer", (hl - 0.12, s * (hw_u - 0.3), fender + 0.12), 1, 1)
        mk.tow_hook(kit, "Bughaken", (hl - 0.10, s * (hy - 0.15), (belly + nose_z) * 0.5 + 0.1), 1)
        mk.tow_hook(kit, "Heckhaken", (-hl + 0.08, s * (hy - 0.15), fender - 0.15), -1)
        kit.box("Rueckleuchte", (-hl - 0.01, s * (hw_u - 0.25), deck - rd - 0.25), (0.03, 0.16, 0.08), 0.004)
        kit.box("Leuchtglas", (-hl - 0.03, s * (hw_u - 0.25), deck - rd - 0.25), (0.008, 0.13, 0.05), 0.0, mat=mk.GLASS)
    # Motordeck
    eng_front = p.get("engine_front", False)
    ex = hl - gl - 0.9 if eng_front else -hl + 1.0
    for s in S:
        mk.deck_grille(kit, "Motorgitter", (ex, s * min(0.55, hw_u * 0.48), deck - (0 if eng_front else rd)), (1.2, min(0.8, hw_u * 0.75)))  # schmale Wannen (Wiesel): mitwachsen
    # Fahrerluke
    dx = hl - gl - 0.30
    mk.hatch_round(kit, "Fahrerluke", (dx, p.get("driver_y", 0.0), deck), 0.28)
    for k in (-1, 0, 1):
        mk.periscope(kit, "Fahrerspiegel", (dx + 0.32, p.get("driver_y", 0.0) + k * 0.16, deck))

    return {"L": L, "W": W, "H": H, "hl": hl, "hw": hw, "hw_u": hw_u, "deck": deck, "fender": fender, "gl": gl,
            "driver": Vector((dx, p.get("driver_y", 0.0), deck)), "rd": rd}


def tank_like(kit, mid, p):
    """Kampfpanzer, Schuetzenpanzer und Panzerhaubitze: Laufwerk, Wanne, Turm mit Waffen. Liefert Sockets und Drehpunkte."""
    h = tracked(kit, mid, p)
    L, W, H, deck = h["L"], h["W"], h["H"], h["deck"]
    gun_len = float(ROWS[mid]["gun_length_m"] or 0)
    cal = float(ROWS[mid]["gun_caliber_mm"] or 0)
    pivot = Vector((p.get("turret_x", 0.0), 0.0, deck))
    sockets = {"Turret": pivot}
    station_names = []
    with kit.scope(part=1):
        roof = turret_body(kit, "Turm", pivot, p["turret"](H - deck - p.get("roof_extra", 0.1)))
        gun_o = pivot + Vector(p["gun_at"]) + Vector((0, 0, 0))
        # Blende vor dem Rohransatz; Panzerhaubitzen (elevate): Blende und Rohr als Hoehenrichtteil, kippt im Spiel
        # um den Schildzapfen (Spieltest 2026-11-13: Artillerie richtet sich beim Schiessen aus)
        with kit.scope(part=mk.ELEV_PART_BASE if p.get("elevate") else 1):
            kit.box("Blende", gun_o + Vector((-0.12, 0, 0)), (0.32, p.get("mantlet_w", 0.55), p.get("mantlet_h", 0.40)), 0.03)
            muzzle = mk.gun_barrel(kit, "Rohr", gun_o, gun_len, cal, sleeve=p.get("sleeve", cal >= 100),
                                   fume=p.get("fume"), brake=p.get("brake", False))
        sockets["Gun_0"], sockets["Muzzle_0"] = gun_o, muzzle
        station_names += ["Gun_0", "Muzzle_0"]
        # Koax-MG (Station 1) neben der Hauptwaffe
        if "coax" in p:
            c = pivot + Vector(p["coax"])
            kit.box("KoaxBlende", c + Vector((-0.05, 0, 0)), (0.14, 0.12, 0.12), 0.01)
            kit.cylinder("KoaxRohr", c + Vector((0.12, 0, 0)), 0.018, 0.24, "X", 10, 0.0)
            sockets["Gun_1"], sockets["Muzzle_1"] = c, c + Vector((0.24, 0, 0))
            station_names += ["Gun_1", "Muzzle_1"]
        # Lenkflugkoerper-Werfer (Station 2) an der Turmseite
        if "atgm" in p:
            a = pivot + Vector(p["atgm"])
            kit.box("Werfer", a, (1.10, 0.30, 0.34), 0.02)
            kit.box("Werferhaube", a + Vector((0.56, 0, 0)), (0.02, 0.26, 0.30), 0.0, mat=mk.GLASS)
            sockets["Gun_2"], sockets["Muzzle_2"] = a + Vector((-0.55, 0, 0)), a + Vector((0.57, 0, 0))
            station_names += ["Gun_2", "Muzzle_2"]
        # Dachausstattung des Turms
        for kind, at, *rest in p.get("roof_items", []):
            q = Vector((pivot.x + at[0], at[1], roof))
            if kind == "sight":
                mk.sight_head(kit, "Optik", q, rest[0] if rest else (0.30, 0.28, 0.32))
            elif kind == "hatch":
                mk.hatch_round(kit, "Turmluke", q, rest[0] if rest else 0.30)
            elif kind == "smoke":
                mk.smoke_launchers(kit, "Nebelwerfer", q, 1 if at[1] > 0 else -1, 4, -35.0)
            elif kind == "box":
                mk.stowage_box(kit, "Turmkasten", q, rest[0])
            elif kind == "basket":
                mk.basket(kit, "Turmkorb", Vector((pivot.x + at[0], at[1], at[2])), rest[0])
            elif kind == "mg":
                kit.cylinder("MGLafette", q + Vector((0, 0, 0.06)), 0.05, 0.12, "Z", 12, 0.0)
                o = q + Vector((0.3, 0, 0.16))
                m = mk.machine_gun(kit, "DachMG", o, 0.9, 12.7)
                if p.get("roof_mg_station") is not None:
                    i = p["roof_mg_station"]
                    sockets["Gun_{}".format(i)], sockets["Muzzle_{}".format(i)] = o, m
                    station_names += ["Gun_{}".format(i), "Muzzle_{}".format(i)]
            elif kind == "radar":
                # Suchradar: Mast und schraeg gestellte Antennenflaeche (Flugabwehr)
                kit.cylinder("Radarmast", q + Vector((0, 0, 0.3)), 0.08, 0.6, "Z", 12, 0.006)
                kit.box("Radarantenne", q + Vector((0, 0, 0.78)), (0.12, 1.2, 0.5), 0.01, rot=mk.rot("Y", 15))
                kit.box("Radarfuss", q + Vector((0, 0, 0.06)), (0.4, 0.4, 0.12), 0.01)
            elif kind == "era":
                # Reaktivpanzerung: Bloecke im Bogen vorn am Turm (Winkel in Grad, Radius, Hoehe)
                for (ang, rad, dz) in rest[0]:
                    r = mk.rot("Z", ang)
                    kit.box("ERA", pivot + r @ Vector((rad, 0, 0)) + Vector((0, 0, dz)), (0.12, 0.34, 0.30), 0.01, rot=r)
        sockets["Hatch_0"] = Vector((pivot.x + p.get("cmd_hatch", (-0.5, 0.55))[0], p.get("cmd_hatch", (-0.5, 0.55))[1], roof + 0.07))
    sockets["Hatch_1"] = h["driver"] + Vector((0, 0, 0.07))
    sockets["Exhaust"] = Vector(p.get("exhaust", (-h["hl"], 1.0, h["fender"] + 0.2)))
    # Wannenausstattung je Fahrzeug
    for fn in p.get("hull_extra", []):
        fn(kit, h)
    seats = seat_list(p["seats"], h["hl"] - h["gl"] - 0.3, pivot.x - 0.6 if p["seats"] <= 5 else -h["hl"] + 0.9,
                      deck - 0.75, 0.55)
    for i, q in enumerate(seats):
        sockets["Seat_{}".format(i)] = q
    if p.get("elevate"):
        station_names.remove("Muzzle_0")
        return sockets, [(pivot, station_names, gun_o + Vector((-0.12, 0, 0)), ["Muzzle_0"])], h
    return sockets, [(pivot, station_names)], h


# Wannenausstattung (Hilfen fuer hull_extra)
def rear_ramp(kit, h, width=1.4, door=True):
    z0, z1 = h["fender"] - 0.35, h["deck"] - h["rd"] - 0.12
    kit.box("Heckrampe", (-h["hl"] - 0.015, 0, (z0 + z1) * 0.5), (0.03, width, z1 - z0), 0.008)
    if door:
        kit.box("Rampentuer", (-h["hl"] - 0.035, 0.22, (z0 + z1) * 0.5), (0.02, 0.6, (z1 - z0) * 0.75), 0.005)


def fuel_drums(kit, h):
    for s in S:
        kit.cylinder("Fass", (-h["hl"] + 0.32, s * 0.55, h["deck"] - h["rd"] + 0.29), 0.29, 0.85, "Y", 24, 0.01)


def glacis_era(kit, h, rows=2, cols=8):
    """Reaktivpanzerung in Reihen auf der oberen Bugplatte."""
    hl, gl, deck, fender = h["hl"], h["gl"], h["deck"], h["fender"]
    slope = math.atan2(deck - fender, gl)
    r = mk.rot("Y", -math.degrees(slope))
    for i in range(rows):
        t = 0.25 + 0.4 * i
        x = hl - gl * (1 - t) - 0.05
        z = fender + (deck - fender) * t + 0.12
        for k in range(cols):
            y = (k - (cols - 1) / 2) * 0.36
            kit.box("BugERA", (hl - gl * t - 0.02, y, fender + (deck - fender) * t + 0.10), (0.30, 0.32, 0.10), 0.008, rot=r)


def side_stowage(kit, h, n=3, z=None):
    for s in S:
        for k in range(n):
            x = h["hl"] - h["gl"] - 0.6 - k * 1.4
            mk.stowage_box(kit, "Seitenkasten", (x, s * (h["hw_u"] - 0.25), h["deck"]), (1.1, 0.40, 0.22))


def travel_lock(kit, h):
    kit.box("Zurrung_Fuss", (h["hl"] - 0.55, 0, h["deck"] + 0.20), (0.18, 0.45, 0.40), 0.01)
    kit.box("Zurrung_Buegel", (h["hl"] - 0.55, 0, h["deck"] + 0.42), (0.22, 0.30, 0.06), 0.006)


def wedge_turret(length_f, length_r, half_w, apex, apex_w):
    """Keilturm (Pfeilform vorn), Kasten hinten."""
    def levels(height):
        return [(0.0, [(length_f, half_w), (apex, apex_w), (-length_r, half_w), (-length_r - 0.1, half_w - 0.25)]),
                (height, [(length_f - 0.25, half_w - 0.10), (apex - 0.35, apex_w - 0.05), (-length_r + 0.05, half_w - 0.10),
                          (-length_r - 0.05, half_w - 0.30)])]
    return levels


def flat_turret(length_f, length_r, half_w, front_w):
    """Flacher, kantiger Turm mit schraeger Front und langem Heck."""
    def levels(height):
        return [(0.0, [(length_f, front_w), (length_f - 0.45, half_w), (-length_r, half_w), (-length_r - 0.08, half_w - 0.5)]),
                (height, [(length_f - 0.35, front_w - 0.08), (length_f - 0.65, half_w - 0.12), (-length_r + 0.05, half_w - 0.1),
                          (-length_r - 0.02, half_w - 0.55)])]
    return levels


def dome_turret(rf, rr, ry):
    """Gussturm: drei Ellipsenschichten."""
    def levels(height):
        return [(0.0, ellipse(rf, rr, ry)), (height * 0.6, ellipse(rf * 0.86, rr * 0.88, ry * 0.85)),
                (height, ellipse(rf * 0.55, rr * 0.62, ry * 0.58))]
    return levels


def box_turret(length_f, length_r, half_w, chamfer=0.3):
    def levels(height):
        return [(0.0, [(length_f, half_w - chamfer), (length_f - chamfer, half_w), (-length_r, half_w)]),
                (height, [(length_f - 0.15, half_w - chamfer - 0.05), (length_f - chamfer - 0.1, half_w - 0.05),
                          (-length_r + 0.02, half_w - 0.05)])]
    return levels


STYLES = {
    # ---- Kampfpanzer
    "DA_Vehicle_DEU_Leopard2A7": dict(
        family="tracked", wheel_r=0.35, track_w=0.63, skirt=0.07, deck=1.62, glacis=1.9, turret_x=0.15,
        turret=wedge_turret(1.20, 2.25, 1.66, 2.55, 0.22), roof_extra=0.42, gun_at=(2.05, 0.0, 0.46), sleeve=True,
        coax=(1.95, -0.48, 0.42), mantlet_w=0.6, cmd_hatch=(-0.55, 0.60), driver_y=-0.75,
        roof_items=[("sight", (-0.25, 0.68)), ("box", (0.85, -0.95), (0.40, 0.35, 0.22)), ("hatch", (-0.55, 0.60), 0.30),
                    ("hatch", (-0.55, -0.62), 0.30), ("smoke", (0.3, 1.40)), ("smoke", (0.3, -1.40)),
                    ("basket", (-2.45, 0, 1.62 + 0.18), (0.40, 2.6, 0.45))],
        hull_extra=[], seats=4, exhaust=(-3.85, 1.25, 1.25)),
    "DA_Vehicle_USA_M1A2SEPv3": dict(
        family="tracked", wheel_r=0.32, track_w=0.63, skirt=0.08, deck=1.38, glacis=2.0, turret_x=-0.05,
        turret=flat_turret(1.75, 2.55, 1.62, 0.78), roof_extra=0.30, gun_at=(1.70, 0.0, 0.46), sleeve=True,
        coax=(1.55, 0.45, 0.42), mantlet_w=0.7, cmd_hatch=(-0.4, -0.65), driver_y=0.0, sprocket_h=0.58,
        roof_items=[("sight", (0.35, 0.80), (0.24, 0.22, 0.18)), ("hatch", (-0.40, -0.65), 0.32), ("hatch", (-0.35, 0.62), 0.28),
                    ("smoke", (0.95, 1.30)), ("smoke", (0.95, -1.30)), ("basket", (-2.85, 0, 1.38 + 0.20), (0.5, 2.9, 0.42))],
        hull_extra=[], seats=4, exhaust=(-3.97, 0.0, 1.05)),
    "DA_Vehicle_RUS_T72B3M": dict(
        family="tracked", wheel_r=0.37, track_w=0.58, skirt=0.06, skirt_panels=6, deck=1.42, glacis=1.55, turret_x=0.10,
        return_rollers=3, front_gap=0.95, rear_gap=0.75,
        turret=dome_turret(1.45, 1.35, 1.22), roof_extra=0.11, gun_at=(1.30, 0.0, 0.36), sleeve=True,
        coax=(1.15, -0.40, 0.33), mantlet_w=0.6, mantlet_h=0.36, cmd_hatch=(-0.30, 0.55), driver_y=0.0,
        roof_items=[("hatch", (-0.30, 0.55), 0.30), ("hatch", (-0.30, -0.55), 0.28), ("box", (0.35, -0.55), (0.30, 0.28, 0.08)),
                    ("era", (0, 0), [(a, 1.28 if abs(a) < 40 else 1.15, dz) for a in (-62, -48, -34, -20, 20, 34, 48, 62)
                                     for dz in (0.18, 0.46)])],
        hull_extra=[fuel_drums, glacis_era], seats=4, exhaust=(-2.0, 1.72, 1.15)),
    # ---- Schuetzenpanzer
    "DA_Vehicle_DEU_Puma": dict(
        family="tracked", wheel_r=0.34, track_w=0.60, skirt=0.12, skirt_panels=4, deck=2.42, glacis=1.9, turret_x=0.35,
        sprocket_front=True, engine_front=True, side_in=0.10, rear_drop=0.02,
        turret=flat_turret(1.25, 1.25, 1.22, 0.70), roof_extra=0.42, gun_at=(1.30, -0.10, 0.36), sleeve=False,
        coax=(1.15, 0.22, 0.30), atgm=(0.05, 1.38, 0.45), cmd_hatch=(-0.6, 0.0), driver_y=-0.8,
        roof_items=[("sight", (-0.45, 0.55)), ("sight", (0.75, -0.75), (0.26, 0.24, 0.20))],
        hull_extra=[rear_ramp], seats=9, exhaust=(3.0, -1.9, 1.7)),
    "DA_Vehicle_USA_M2A3": dict(
        family="tracked", wheel_r=0.30, track_w=0.53, skirt=0.06, skirt_panels=4, deck=2.02, glacis=1.45, turret_x=0.15,
        sprocket_front=True, engine_front=True, side_in=0.05,
        turret=box_turret(0.95, 1.0, 0.92, 0.25), roof_extra=0.32, gun_at=(0.98, -0.18, 0.32), sleeve=False,
        coax=(0.92, 0.25, 0.30), atgm=(-0.15, 1.08, 0.36), mantlet_w=0.4, mantlet_h=0.3, cmd_hatch=(-0.4, -0.35),
        driver_y=0.65,
        roof_items=[("sight", (0.15, 0.45), (0.24, 0.22, 0.22)), ("hatch", (-0.40, -0.35), 0.28)],
        hull_extra=[rear_ramp, side_stowage], seats=9, exhaust=(2.6, -1.72, 1.6)),
    "DA_Vehicle_RUS_BMP3": dict(
        family="tracked", wheel_r=0.30, track_w=0.38, skirt=0.03, skirt_panels=5, deck=1.78, glacis=2.1, turret_x=0.20,
        side_in=0.08,
        turret=dome_turret(1.20, 1.10, 1.05), roof_extra=0.12, gun_at=(1.10, -0.32, 0.30), sleeve=False,
        coax=(1.05, 0.30, 0.30), atgm=(1.15, 0.0, 0.30), mantlet_w=0.85, mantlet_h=0.32, cmd_hatch=(-0.35, 0.50),
        driver_y=0.0,
        roof_items=[("hatch", (-0.35, 0.50), 0.27), ("hatch", (-0.35, -0.50), 0.27), ("sight", (0.35, 0.62), (0.22, 0.2, 0.12))],
        hull_extra=[rear_ramp], seats=9, exhaust=(-3.0, 1.5, 1.4)),
    # ---- Panzerhaubitzen
    "DA_Vehicle_DEU_PzH2000": dict(
        family="tracked", elevate=True, wheel_r=0.33, track_w=0.55, skirt=0.05, deck=1.78, glacis=1.6, turret_x=-0.85,
        sprocket_front=True, engine_front=True,
        turret=box_turret(1.40, 2.55, 1.62, 0.35), roof_extra=0.15, gun_at=(1.45, 0.0, 0.58), fume=(0.55, 0.65),
        brake=True, mantlet_w=0.85, mantlet_h=0.6, cmd_hatch=(-0.6, 0.85), driver_y=-0.8,
        roof_items=[("hatch", (-0.6, 0.85), 0.30), ("hatch", (-0.9, -0.85), 0.30), ("mg", (0.2, 0.95)),
                    ("smoke", (0.9, 1.40)), ("smoke", (0.9, -1.40))], roof_mg_station=1,
        hull_extra=[travel_lock], seats=5, exhaust=(2.4, 1.79, 1.4)),
    "DA_Vehicle_USA_M109A7": dict(
        family="tracked", elevate=True, wheel_r=0.30, track_w=0.50, skirt=0.0, deck=1.62, glacis=1.3, turret_x=-0.55,
        sprocket_front=True, engine_front=True, rear_gap=0.6,
        turret=box_turret(1.40, 2.50, 1.48, 0.45), roof_extra=0.30, gun_at=(1.45, 0.0, 0.55), fume=(0.55, 0.55),
        brake=True, mantlet_w=0.75, mantlet_h=0.55, cmd_hatch=(-0.3, -0.85), driver_y=0.85,
        roof_items=[("hatch", (-0.3, -0.85), 0.32), ("mg", (-0.3, -0.85)), ("hatch", (-1.4, 0.75), 0.28)], roof_mg_station=1,
        hull_extra=[travel_lock], seats=5, exhaust=(2.0, -1.58, 1.4)),
    "DA_Vehicle_RUS_2S19M2": dict(
        family="tracked", elevate=True, wheel_r=0.33, track_w=0.58, skirt=0.04, deck=1.55, glacis=1.6, turret_x=-0.35,
        turret=box_turret(1.65, 2.55, 1.62, 0.45), roof_extra=0.22, gun_at=(1.70, 0.0, 0.58), fume=(0.5, 0.6),
        brake=True, mantlet_w=0.9, mantlet_h=0.6, cmd_hatch=(-0.5, 0.85), driver_y=0.0,
        roof_items=[("hatch", (-0.5, 0.85), 0.30), ("mg", (-0.2, -0.85)), ("box", (-1.6, 0.0), (0.8, 0.9, 0.2))],
        roof_mg_station=1, hull_extra=[], seats=5, exhaust=(-2.5, 1.65, 1.3)),
}


# ================================================================== Radfahrzeuge

def wheeled(kit, mid, p):
    L, W, H = dims(mid)
    hl, hw = L / 2, W / 2
    wr = p.get("wheel_r", 0.53)
    wz = wr + 0.024
    wy = hw - 0.30          # Radmitte: Nabe und Kappe ragen ~0,29 m nach aussen
    band_lo, deck = p["band_lo"], p["deck"]
    side = p.get("side", hw - 0.02)
    roof_w = p.get("roof_w", side - 0.25)
    for i, x in enumerate(p["axles"]):
        for s in S:
            mk.wheel(kit, "Rad{}{}".format(i, s), (x, s * wy, wz), s, wr, wr * 0.6, 0.40)
    # Unterwanne (V-Boden bzw. Bootsboden)
    lw = wy - 0.22
    pts = []
    for s in S:
        pts += [(hl - p.get("bow_back", 0.6), s * lw, 0.55), (hl - 0.05, s * lw * p.get("bow_narrow", 1.0), band_lo + 0.05),
                (-hl + 0.3, s * lw, 0.55), (-hl + 0.05, s * lw, band_lo + 0.05)]
    pts += [(hl - p.get("bow_back", 0.6), 0, 0.45), (-hl + 0.4, 0, 0.45)]
    kit.hull("Unterwanne", pts, 0.02, 2)
    # Oberwanne
    nose = p.get("nose", 0.6)
    pts = []
    for s in S:
        pts += [(hl - 0.1, s * (side - 0.2), band_lo), (hl, s * (side - p.get("bow_in", 0.25)), band_lo + 0.25),
                (hl - nose, s * side, band_lo), (hl - p.get("glacis", 1.2), s * roof_w, deck),
                (-hl + 0.05, s * roof_w, deck), (-hl, s * side, band_lo), (-hl, s * side, deck - p.get("upper", 0.45))]
        pts += [(hl - nose - 0.3, s * side, deck - p.get("upper", 0.45))]
    kit.hull("Oberwanne", pts, 0.025, 3)
    for s in S:
        mk.light_cluster(kit, "Scheinwerfer", (hl - 0.18, s * (side - 0.4), band_lo + 0.3), 1, 2)
        mk.tow_hook(kit, "Bughaken", (hl - 0.1, s * 0.5, band_lo - 0.1), 1)
        kit.box("Rueckleuchte", (-hl - 0.01, s * (side - 0.2), band_lo + 0.35), (0.03, 0.16, 0.08), 0.004)
        kit.box("Leuchtglas", (-hl - 0.03, s * (side - 0.2), band_lo + 0.35), (0.008, 0.13, 0.05), 0.0, mat=mk.GLASS)
        for x in p.get("stowage_x", []):
            mk.stowage_box(kit, "Seitenkasten", (x, s * (side - 0.02), band_lo - 0.02), (0.9, 0.12, 0.30), lid=False)
        # Seitentuer zwischen Achse 2 und 3 (BTR)
        if p.get("side_door"):
            kit.box("Seitentuer", (p["side_door"], s * (side + 0.01), (band_lo + deck) * 0.5), (0.7, 0.03, 0.55), 0.006)
    dx = hl - p.get("glacis", 1.2) - 0.25
    mk.hatch_round(kit, "Fahrerluke", (dx, p.get("driver_y", 0.4), deck), 0.28)
    for k in (-1, 0, 1):
        mk.periscope(kit, "Fahrerspiegel", (dx + 0.32, p.get("driver_y", 0.4) + k * 0.16, deck))
    if p.get("ramp", True):
        kit.box("Heckrampe", (-hl - 0.015, 0, (band_lo - 0.3 + deck - 0.1) * 0.5), (0.03, 1.4, deck - band_lo + 0.2), 0.008)
    if p.get("trim_vane"):
        kit.box("Schwallbrett", (hl - 0.35, 0, band_lo + 0.32), (0.04, side * 1.6, 0.35), 0.006, rot=mk.rot("Y", -40))
    for k in range(p.get("roof_hatches", 2)):
        for s in S:
            mk.hatch_rect(kit, "Dachluke", (-hl + 1.2 + k * 1.1, s * 0.5, deck), (0.7, 0.55))
    return {"L": L, "W": W, "H": H, "hl": hl, "deck": deck, "band_lo": band_lo, "driver": Vector((dx, p.get("driver_y", 0.4), deck)),
            "side": side}


def wheeled_vehicle(kit, mid, p):
    h = wheeled(kit, mid, p)
    deck, H = h["deck"], h["H"]
    pivot = Vector((p.get("turret_x", 0.6), p.get("turret_y", 0.0), deck))
    sockets = {"Turret": pivot}
    names = []
    with kit.scope(part=1):
        if p.get("station") == "rws":
            gun, muzzle = mk.rws(kit, "Station", pivot)
        else:
            gun_len = float(ROWS[mid]["gun_length_m"] or 0)
            cal = float(ROWS[mid]["gun_caliber_mm"] or 0)
            roof = turret_body(kit, "Turm", pivot, dome_turret(0.75, 0.75, 0.72)(H - deck - 0.20))
            gun = pivot + Vector((0.72, 0.0, 0.28))
            kit.box("Blende", gun + Vector((-0.1, 0, 0)), (0.25, 0.30, 0.25), 0.02)
            muzzle = mk.gun_barrel(kit, "Rohr", gun, gun_len, cal, sleeve=False)
            mk.sight_head(kit, "Optik", Vector((pivot.x - 0.1, 0.32, roof)), (0.20, 0.18, 0.10))
            mk.hatch_round(kit, "Turmluke", Vector((pivot.x - 0.2, -0.25, roof)), 0.22, handle=False)
        sockets["Gun_0"], sockets["Muzzle_0"] = gun, muzzle
        names += ["Gun_0", "Muzzle_0"]
    sockets["Hatch_0"] = pivot + Vector((-0.3, -0.5, 0.1))
    sockets["Hatch_1"] = h["driver"] + Vector((0, 0, 0.07))
    sockets["Exhaust"] = Vector(p["exhaust"])
    for i, q in enumerate(seat_list(p["seats"], h["hl"] - p.get("glacis", 1.2) - 0.3, -h["hl"] + 0.8, h["band_lo"] - 0.3, 0.55)):
        sockets["Seat_{}".format(i)] = q
    return sockets, [(pivot, names)], h


STYLES.update({
    "DA_Vehicle_USA_M1126": dict(
        family="wheeled", wheel_r=0.53, axles=(2.30, 1.10, -1.00, -2.25), band_lo=1.20, deck=2.30, glacis=1.35,
        side=1.34, roof_w=1.12, upper=0.55, bow_in=0.30, station="rws", turret_x=-0.2, turret_y=0.0, driver_y=0.55,
        stowage_x=(0.0, -1.0), seats=11, exhaust=(2.2, -1.38, 1.6), roof_hatches=1),
    "DA_Vehicle_RUS_BTR82A": dict(
        family="wheeled", wheel_r=0.52, axles=(2.45, 1.10, -0.35, -1.70), band_lo=1.20, deck=2.08, glacis=1.55, nose=1.1,
        bow_back=1.4, bow_narrow=0.55, bow_in=0.70, side=1.43, roof_w=1.00, upper=0.55, station="turret",
        turret_x=0.85, driver_y=0.45, side_door=0.38, trim_vane=True, ramp=False, seats=11, exhaust=(-3.6, 0.9, 1.7),
        roof_hatches=1),
})


# ================================================================== Hubschrauber

def heli(kit, mid, p):
    L, W, H = dims(mid)
    hl = L / 2
    secs = list(p["sections"])                 # [(x relativ zur Nase, halbe Breite, unten, oben), ...]
    # Nase rund statt spitz (Spieltest 2026-11-13): die Querschnitte bis zum zweiten werden als Viertelellipse neu
    # gesetzt (Breite und Hoehe wachsen mit sqrt(1 - (1 - t)^2)), Mittelhoehe gleitet von der Spitze zum Querschnitt
    (d0, w0, b0, t0), (d1, w1, b1, t1) = secs[0], secs[1]
    zc0, zc1, hh1 = (b0 + t0) * 0.5, (b1 + t1) * 0.5, (t1 - b1) * 0.5
    nose_secs = []
    for t in (0.0, 0.3, 0.6, 0.85):
        f = max(math.sqrt(max(1.0 - (1.0 - t) ** 2, 0.0)), 0.18)
        zc = zc0 + (zc1 - zc0) * t
        nose_secs.append((d0 + (d1 - d0) * t, w1 * f, zc - hh1 * f, zc + hh1 * f))
    secs = nose_secs + secs[1:]
    nose = hl
    # Rumpf: konvexe Abschnitte zwischen benachbarten Querschnitten
    def ring(dx, hw, zb, zt, n=16):
        # Querschnitt als Ellipse, unten etwas flacher (Bauch) - runder Rumpf statt Kasten
        zc, rz = (zb + zt) * 0.5, (zt - zb) * 0.5
        out = []
        for k in range(n):
            a = 2 * math.pi * k / n
            z = zc + rz * math.sin(a)
            y = hw * math.cos(a) * (0.92 if math.sin(a) < 0 else 1.0)
            out.append((nose - dx, y, max(z, zb)))
        return out
    for a, b in zip(secs[:-1], secs[1:]):
        kit.hull("Rumpf", ring(*a) + ring(*b), 0.02, 2)
    # Kanzel (Glas) ueber den Cockpit-Abschnitten
    c0, c1 = p["canopy"]
    pts = []
    for dx, hw, top in ((c0, p["canopy_w"] * 0.6, p["canopy_z"][0]), (c0 + 0.6, p["canopy_w"], p["canopy_z"][1]),
                        (c1, p["canopy_w"] * 0.9, p["canopy_z"][2])):
        for s in S:
            pts += [(nose - dx, s * hw, top - 0.55), (nose - dx, s * hw * 0.75, top)]
    kit.hull("Kanzel", pts, 0.03, 3, mat=mk.GLASS)
    # Heckausleger, Seitenleitwerk, Hoehenleitwerk (Kapitel NR: no_tail - Tandemhubschrauber ohne Heck)
    bz, br = p.get("boom_z", 1.0), p.get("boom", (0.0, 0.3, 0.0))[1]
    if not p.get("no_tail"):
        bx, br, tail_r = p["boom"]
        bz = p["boom_z"]
        kit.cylinder("Heckausleger", ((nose - bx + (-hl)) * 0.5 + 0.2, 0, bz), br, nose - bx + hl - 0.4, "X", 24, 0.01,
                     radius2=None)
        kit.cylinder("Auslegerende", (-hl + 0.4, 0, bz), br, 0.8, "X", 24, 0.01, radius2=br * 0.6)
        fin_h = p.get("fin_h", 1.5)
        if p.get("twin_fins"):
            for s in S:
                kit.box("Seitenleitwerk", (-hl + 0.5, s * p["stab_span"] * 0.5, bz + fin_h * 0.3), (0.9, 0.08, fin_h), 0.02,
                        rot=mk.rot("Y", 15))
        else:
            kit.box("Seitenleitwerk", (-hl + 0.6, 0, bz + fin_h * 0.5), (1.0, 0.12, fin_h), 0.02, rot=mk.rot("Y", 25))
            # Heckrotor (steht still, klein)
            # Nabe so, dass die Blaetter weder hinter das Heck noch ueber die Hoehe ragen
            hr = p.get("tail_rotor_r", 1.3)
            hub = Vector((-hl + hr + 0.05, -0.22, min(bz + fin_h * 0.7, H - 0.15 - hr)))
            kit.cylinder("Heckrotornabe", hub, 0.1, 0.12, "Y", 12, 0.0)
            for k in range(4):
                r = mk.rot("Y", 45 + 90 * k)
                kit.box("Heckrotorblatt", hub + r @ Vector((hr * 0.5, 0, 0)), (hr, 0.03, 0.18), 0.004, rot=r)
        kit.box("Hoehenleitwerk", (-hl + p.get("stab_x", 1.4), 0, bz + p.get("stab_dz", 0.0)), (0.7, p["stab_span"], 0.08), 0.02)
    # Triebwerke beiderseits oben
    ex, ew = p["engines"]
    for s in S:
        kit.cylinder("Triebwerk", (nose - ex, s * ew, p["sections"][2][3] - 0.05), 0.35, 1.9, "X", 24, 0.02)
        kit.cylinder("Austritt", (nose - ex - 1.05, s * (ew + 0.08), p["sections"][2][3] - 0.05), 0.24, 0.35, "X", 16, 0.01,
                     rot=mk.rot("Z", s * 25))
    # Fahrwerk
    for (gx, gy, r) in p["gear"]:
        # Federbein vom Rad bis an die Zelle (Rumpfunterseite bzw. Heckausleger)
        x = nose - gx
        sec_zb = min((sz for (dx, hw, sz, zt) in secs if abs((nose - dx) - x) < 1.5), default=None)
        top = sec_zb + 0.05 if sec_zb is not None else bz - br * 0.5
        for s in (S if gy > 0 else (1,)):
            y = s * gy
            kit.cylinder("Fahrwerksrad", (x, y, r), r, 0.16, "Y", 20, 0.01)
            ln = top - r
            ry = (y * 0.4 - y) if gy > 0 else 0.0
            tilt = math.degrees(math.atan2(ry, ln))
            kit.cylinder("Federbein", (x, y + ry * 0.5, r + ln * 0.5), 0.05, math.hypot(ln, ry), "Z", 10, 0.0,
                         rot=mk.rot("X", -tilt))
    # Stummelfluegel mit Werfern
    root_y = p["sections"][2][1]
    if p.get("wings"):
        wx, wz = p["wings"]
        for s in S:
            mk.stub_wing(kit, "Fluegel", (nose - wx, s * root_y, wz), s, W / 2 - root_y - 0.05, 1.1, p.get("pylons", 2))
    # Kabinentueren (Transporthubschrauber)
    for (dx, ln, z0, z1) in p.get("doors", []):
        for s in S:
            kit.box("Kabinentuer", (nose - dx, s * (root_y + 0.01), (z0 + z1) * 0.5), (ln, 0.03, z1 - z0), 0.008)
            kit.box("Kabinenfenster", (nose - dx, s * (root_y + 0.025), z1 - 0.3), (ln * 0.5, 0.01, 0.3), 0.0, mat=mk.GLASS)
    # Rotor: Mast in der Zelle, Nabe und Blaetter als drehendes Teil
    hub = Vector((nose - p["mast_x"], 0, p.get("hub_z", H - 0.12)))
    mast_len = hub.z - p["sections"][2][3]
    chord = min(max(p["rotor_r"] * 0.055, 0.28), 0.75)    # Blatttiefe etwa 5,5 % des Radius (vorher fest 0,55 m)
    mk.rotor(kit, "Rotor", hub, p["rotor_r"], p.get("blades", 4), chord, mast=mast_len + 0.1)
    if p.get("coaxial"):
        with kit.scope(part=mk.ROTOR_PART):
            mk.rotor(kit, "UntererRotor", hub - Vector((0, 0, 0.95)), p["rotor_r"], 3, chord, start_deg=0.0, mast=0.0)
    if p.get("mast_radar"):
        kit.cylinder("Mastradar", hub + Vector((0, 0, -0.05)), 0.48, 0.30, "Z", 24, 0.04)
    # Kapitel NR: Tandem - hinterer Rotor auf einem Pylon; Socket Rotor_1, das Spiel setzt dasselbe Rotorteil dort ein
    rear_hub = None
    if p.get("tandem"):
        rx, pylon_len, pylon_w = p["tandem"]
        rear_hub = Vector((nose - rx, 0, H - 0.12))
        top = p["sections"][2][3]
        kit.hull("Heckpylon", [(nose - rx + sx, s * w, z) for sx, w, z in
                               ((pylon_len * 0.5, pylon_w * 0.5, top - 0.1), (-pylon_len * 0.5, pylon_w * 0.5, top - 0.1),
                                (pylon_len * 0.25, pylon_w * 0.3, rear_hub.z - 0.25), (-pylon_len * 0.35, pylon_w * 0.3, rear_hub.z - 0.25))
                               for s in S], 0.04, 2)
        kit.cylinder("Heckmast", rear_hub - Vector((0, 0, 0.18)), 0.16, 0.36, "Z", 16, 0.01)
        kit.box("Bugpylon", hub - Vector((0, 0, mast_len * 0.5 + 0.1)), (1.6, 0.9, mast_len * 0.6), 0.05)

    # Waffen: Station 0 Kanone (Kinn oder Rumpfseite), Station 1 Werfer am linken Fluegel
    g = p["gun"]
    gun_o = Vector((nose - g[0], g[1], g[2]))
    sockets = {"Exhaust": Vector((nose - ex - 1.2, ew + 0.2, p["sections"][2][3] - 0.05)), "Rotor": hub}
    if rear_hub is not None:
        sockets["Rotor_1"] = rear_hub
    if p.get("door_mg"):
        # Tuer-MG: Lafette an der Kabinenseite, Rohr nach vorn
        kit.box("MGLafette", gun_o + Vector((-0.35, 0, -0.1)), (0.1, 0.1, 0.25), 0.004)
        sockets["Gun_0"], sockets["Muzzle_0"] = gun_o, mk.machine_gun(kit, "TuerMG", gun_o, 0.6, 7.62)
    else:
        if p.get("chin_turret"):
            kit.cylinder("Kinnturm", gun_o + Vector((-0.15, 0, 0.12)), 0.22, 0.25, "Z", 20, 0.01)
        gun_len = float(ROWS[mid]["gun_length_m"] or 0) or 1.6
        sockets["Gun_0"], sockets["Muzzle_0"] = gun_o, mk.gun_barrel(kit, "Kanone", gun_o, gun_len, 30.0, sleeve=False)
    if p.get("wings"):
        wx, wz = p["wings"]
        ls = Vector((nose - wx + 0.1 - 0.7, (W / 2 - 0.05) * 0.85, wz - 0.38))
        sockets["Gun_1"], sockets["Muzzle_1"] = ls, ls + Vector((1.4, 0, 0))
    for i, q in enumerate(p["seats"]):
        sockets["Seat_{}".format(i)] = Vector((nose - q[0], q[1], q[2]))
    return sockets, [], hub


STYLES.update({
    "DA_Vehicle_DEU_TigerUHT": dict(
        family="heli",
        sections=[(0.0, 0.10, 0.75, 1.05), (0.9, 0.45, 0.45, 1.55), (3.2, 0.62, 0.42, 2.05), (5.4, 0.55, 0.55, 2.00),
                  (6.6, 0.32, 1.05, 1.80)],
        canopy=(0.7, 3.2), canopy_w=0.48, canopy_z=(1.75, 2.15, 2.30), boom=(6.4, 0.24, 0.0), boom_z=1.45,
        fin_h=1.6, stab_span=2.2, stab_x=1.5, engines=(4.6, 0.55), gear=[(3.0, 1.0, 0.25), (12.6, 0.0, 0.18)],
        wings=(4.4, 1.25), mast_x=4.7, rotor_r=6.5, blades=4, gun=(0.6, 0.0, 0.55), chin_turret=True, pylons=2,
        seats=[(1.4, 0, 1.0), (2.6, 0, 1.25), (4.2, 0, 1.0)]),
    "DA_Vehicle_USA_AH64E": dict(
        family="heli",
        sections=[(0.0, 0.12, 0.85, 1.10), (1.0, 0.48, 0.55, 1.70), (3.6, 0.68, 0.55, 2.15), (5.8, 0.60, 0.70, 2.10),
                  (7.0, 0.35, 1.15, 1.85)],
        canopy=(0.8, 3.6), canopy_w=0.50, canopy_z=(1.85, 2.30, 2.50), boom=(6.8, 0.28, 0.0), boom_z=1.55,
        fin_h=1.9, stab_span=3.4, stab_x=0.9, stab_dz=-0.5, engines=(5.2, 0.75), gear=[(2.3, 1.0, 0.30), (13.8, 0.0, 0.18)],
        wings=(4.8, 1.30), mast_x=5.2, rotor_r=7.3, blades=4, gun=(1.9, 0.0, 0.50), chin_turret=True, pylons=2,
        mast_radar=True, seats=[(1.5, 0, 1.1), (2.9, 0, 1.4), (4.6, 0, 1.1)]),
    "DA_Vehicle_RUS_Ka52": dict(
        family="heli",
        sections=[(0.0, 0.25, 0.95, 1.25), (1.2, 0.75, 0.60, 1.85), (3.6, 0.80, 0.55, 2.30), (6.0, 0.62, 0.75, 2.20),
                  (7.2, 0.40, 1.20, 1.95)],
        canopy=(0.9, 3.1), canopy_w=0.78, canopy_z=(1.95, 2.40, 2.55), boom=(7.0, 0.30, 0.0), boom_z=1.65,
        fin_h=1.4, twin_fins=True, stab_span=3.2, stab_x=0.8, engines=(5.0, 0.95), gear=[(1.0, 0.0, 0.25), (5.2, 1.25, 0.32)],
        wings=(4.4, 1.35), pylons=3, mast_x=4.9, rotor_r=7.25, blades=3, coaxial=True,
        gun=(4.5, -0.85, 1.05), chin_turret=False, seats=[(2.0, -0.45, 1.2), (2.0, 0.45, 1.2), (4.4, 0, 1.0)]),
})


def build(mid):
    p = STYLES[mid]
    kit = mk.start(mid.replace("DA_Vehicle_", ""))
    L, W, H = dims(mid)
    if p["family"] == "tracked":
        sockets, pivots, _ = tank_like(kit, mid, p)
        rotor = None
    elif p["family"] == "wheeled":
        sockets, pivots, _ = wheeled_vehicle(kit, mid, p)
        rotor = None
    else:
        sockets, pivots, rotor = heli(kit, mid, p)
    mk.finish(kit, mid, sockets, pivots, mk.arg("--bake", 4096), mk.arg("--samples", 16), not mk.flag("--no-preview"),
              mid.replace("DA_Vehicle_", ""), preview_target=(0.5, 0, H * 0.45), preview_distance=max(L * 1.55, 12.0),
              rotor_pivot=rotor)


def main():
    only = mk.arg("--only", "")
    ids = [only] if only else list(STYLES)
    for mid in ids:
        build(mid)


if __name__ == "__main__":
    main()
