"""Kapitel FM, FM-5 (Erweiterung, Runde 2): weitere ALLGEMEINE Fahrzeugvorlagen.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_generic2.py -- [--only DA_Vehicle_FieldGun] [--bake 2048] [--no-preview]

Neu: Pionier-, Berge-, Brueckenlege- und Minenraeumpanzer (Kettenwanne mit Aufbau und Arbeitsgeraet),
Schwimmpanzer, Drohnenabwehr, Lkw mit Radar, Satellitenschuessel, Mast und Flugabwehr-Startgeraet, gezogenes
Geschuetz, Krad, Quad, Spezialkraefte-Fahrzeug, schwerer und leichter Hubschrauber. Alles frei gestaltete
Gattungsvertreter; Masse aus Data/Art/Vehicles/models.csv (aus den Simulationsmassen der Vorlagen).
"""

import math
import sys

from mathutils import Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402
import build_generic as bg  # noqa: E402

S = (-1, 1)


# ================================================================== Kettenfahrzeuge mit Arbeitsgeraet

def work_tracked(kit, mid, p):
    h = bv.tracked(kit, mid, p)
    L, W, H, deck, hl, hw = h["L"], h["W"], h["H"], h["deck"], h["hl"], h["hw"]
    roof = H - p.get("roof_extra", 0.30)
    sockets = {}
    # Aufbau (Fahrer- und Mannschaftsraum) auf dem Deck
    if p.get("cabin"):
        x0, x1, half = p["cabin"]
        pts = []
        for s in S:
            pts += [(x1, s * (half - 0.1), deck), (x1 - 0.35, s * (half - 0.15), roof), (x0, s * (half - 0.15), roof),
                    (x0, s * half, deck)]
        kit.hull("Aufbau", pts, 0.03, 3)
        for s in S:
            kit.box("Aufbaufenster", (x1 - 0.2, s * 0.4, (deck + roof) * 0.5 + 0.1), (0.01, 0.4, 0.2), 0.0, mat=mk.GLASS,
                    rot=mk.rot("Y", -35))
        mk.hatch_round(kit, "Kommandantenluke", ((x0 + x1) * 0.5, 0.45, roof), 0.28)
        sockets["Hatch_0"] = Vector(((x0 + x1) * 0.5, 0.45, roof + 0.07))
        top = roof
    else:
        top = deck
        sockets["Hatch_0"] = h["driver"] + Vector((-0.8, 0.5, 0.07))
    # Raeumschild vorn (Pionier, Minenraeumer als Pflug)
    if p.get("blade"):
        bw = W - 0.1
        prof = [(hl + 0.15, 0.05), (hl + 0.55, 0.15), (hl + 0.70, 0.75), (hl + 0.55, 1.05), (hl + 0.40, 0.95), (hl + 0.40, 0.2)]
        kit.prism("Raeumschild", prof, -bw / 2, bw / 2, 0.015)
        for s in S:
            kit.box("Schildarm", (hl - 0.1, s * (bw / 2 - 0.3), 0.55), (1.0, 0.12, 0.14), 0.01, rot=mk.rot("Y", 10))
    if p.get("plough"):
        for s in S:
            kit.box("Pflugbalken", (hl + 0.35, s * 1.05, 0.5), (1.1, 0.14, 0.14), 0.01, rot=mk.rot("Y", 15))
            for k in range(5):
                kit.box("Pflugzinke", (hl + 0.95, s * (0.55 + k * 0.22), 0.29), (0.35, 0.05, 0.4), 0.004, rot=mk.rot("Y", -35))
            kit.box("Pflugrahmen", (hl + 0.85, s * 1.0, 0.45), (0.12, 1.0, 0.18), 0.008)
    # Kran (Pionier, Bergepanzer)
    if p.get("crane"):
        # auf dem Deck neben dem Aufbau, Ausleger nach hinten abgelegt
        cx, cy = p["crane"]
        kit.cylinder("Kransaeule", (cx, cy, deck + 0.25), 0.22, 0.5, "Z", 20, 0.01)
        kit.box("Kranausleger", (cx - 1.4, cy, deck + 0.55), (3.0, 0.3, 0.3), 0.015, rot=mk.rot("Y", 4))
        kit.box("Kranhaken", (cx - 2.8, cy, deck + 0.30), (0.12, 0.12, 0.25), 0.006)
    # Sporn hinten (Bergepanzer)
    if p.get("spade"):
        kit.box("Sporn", (-hl + 0.30, 0, 0.55), (0.3, W - 0.6, 0.9), 0.02, rot=mk.rot("Y", -25))
    # Bruecke zusammengelegt obenauf (Brueckenleger)
    if p.get("bridge"):
        bl = L - 0.1
        bz = deck + 0.35
        for s in S:
            kit.box("Brueckenspur", (0, s * 1.05, bz + (H - bz) * 0.5), (bl, 1.6, H - bz - 0.02), 0.03)
            for k in range(6):
                kit.box("Brueckenrippe", (-bl / 2 + 0.4 + k * (bl - 0.8) / 5, s * (1.05 + 0.81), bz + (H - bz) * 0.5),
                        (0.08, 0.02, H - bz - 0.15), 0.0)
        kit.box("Legearm", (hl - 0.6, 0, deck + 0.2), (0.6, 1.2, 0.4), 0.02)
    if p.get("trim_vane"):
        kit.box("Schwallbrett", (hl + 0.05, 0, deck - 0.35), (0.05, W - 0.6, 0.4), 0.006, rot=mk.rot("Y", -35))
    if p.get("ramp"):
        bv.rear_ramp(kit, h, 1.6)
    # MG auf dem Dach (Station 0, in der Wanne - dreht nicht sichtbar)
    if p.get("mg"):
        o = Vector(p["mg"]) + Vector((0, 0, top + 0.22))
        kit.cylinder("MGLafette", o + Vector((-0.3, 0, -0.14)), 0.05, 0.16, "Z", 12, 0.0)
        sockets["Gun_0"], sockets["Muzzle_0"] = o, mk.machine_gun(kit, "MG", o, 0.9, 7.62)
    sockets["Hatch_1"] = h["driver"] + Vector((0, 0, 0.07))
    sockets["Exhaust"] = Vector(p.get("exhaust", (-hl, 1.0, deck - 0.2)))
    for i, q in enumerate(bv.seat_list(p["seats"], hl - h["gl"] - 0.3, -hl + 1.0, deck - 0.75, 0.55)):
        sockets["Seat_{}".format(i)] = q
    return sockets, []


# ================================================================== Gezogenes Geschuetz

def field_gun(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    wr = 0.48
    ax = hl - 1.05
    for s in S:
        mk.wheel(kit, "Rad", (ax, s * (hw - 0.25), wr + 0.024), s, wr, wr * 0.55, 0.26, 22)
    kit.cylinder("Achse", (ax, 0, wr + 0.024), 0.06, W - 0.6, "Y", 12, 0.0)
    # Spreizlafette: zwei Holme nach hinten, Sporne am Ende
    for s in S:
        a = math.degrees(math.atan2(0.55, hl + ax - 0.3))
        # NV-M5: Neigung so begrenzen, dass lange Holme (M777, Msta-B) nicht unter den Boden ragen; kurze bleiben bei 6 Grad
        tilt = min(6.0, math.degrees(math.atan2(0.28, (hl + ax) * 0.5)))
        kit.box("Holm", ((ax - hl) * 0.5, s * 0.3, 0.38), (hl + ax, 0.14, 0.16), 0.01, rot=mk.rot("Z", s * a) @ mk.rot("Y", -tilt))
        kit.box("Sporn", (-hl + 0.15, s * 0.58, 0.12), (0.3, 0.12, 0.24), 0.008)
    # Oberlafette, Wiege, Schild, Rohr
    kit.box("Oberlafette", (ax, 0, wr + 0.25), (0.8, 0.7, 0.35), 0.02)
    kit.box("Schild", (ax + 0.35, 0, H - 0.45), (0.04, W - 0.4, 0.9), 0.008, rot=mk.rot("Y", -8))
    gun = Vector((ax + 0.5, 0, wr + 0.55))
    kit.box("Wiege", gun + Vector((-0.6, 0, 0)), (1.3, 0.3, 0.28), 0.02)
    muzzle = mk.gun_barrel(kit, "Rohr", gun, float(bv.ROWS[mid]["gun_length_m"]), 105, sleeve=False, brake=True)
    sockets = {"Gun_0": gun, "Muzzle_0": muzzle, "Exhaust": Vector((-hl + 0.2, 0, 0.3))}
    for i, q in enumerate(bv.seat_list(p["seats"], ax - 0.6, -hl + 0.8, 0.5, 0.6)):
        sockets["Seat_{}".format(i)] = q
    return sockets, []


# ================================================================== Krad und Quad

def small_bike(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    wr = p["wheel_r"]
    wz = wr + 0.024 * wr / 0.6
    quad = p.get("quad", False)
    xs = (hl - wr - 0.02, -hl + wr + 0.02)
    for x in xs:
        if quad:
            for s in S:
                mk.wheel(kit, "Rad", (x, s * (hw - 0.24), wz), s, wr, wr * 0.5, 0.22, 16)
        else:
            mk.wheel(kit, "Rad", (x, 0, wz), 1, wr, wr * 0.6, 0.11, 18)
    # Rahmen, Tank, Sitz, Lenker, Gabel
    kit.box("Rahmen", (0, 0, wz + 0.15), (L - 2 * wr - 0.1, 0.18 if not quad else 0.5, 0.18), 0.02)
    kit.hull("Tank", [(0.35, s * 0.14, wz + 0.25) for s in S] + [(0.0, s * 0.15, wz + 0.48) for s in S]
             + [(0.38, s * 0.1, wz + 0.45) for s in S] + [(-0.15, s * 0.12, wz + 0.3) for s in S], 0.03, 3)
    kit.box("Sitz", (-0.35, 0, wz + 0.42), (0.6, 0.28 if not quad else 0.42, 0.1), 0.03)
    kit.cylinder("Lenker", (xs[0] - 0.2, 0, H - 0.08), 0.02, (W - 0.02) if not quad else W - 0.3, "Y", 10, 0.0)
    for s in S:
        kit.cylinder("Gabel", (xs[0] - 0.1, s * 0.08, (wz + H) * 0.5 - 0.05), 0.025, H - wz - 0.1, "Z", 10, 0.0,
                     rot=mk.rot("Y", -20))
    kit.cylinder("Auspuff", (-0.2, -0.16 if not quad else -0.3, wz + 0.05), 0.04, 0.7, "X", 12, 0.004)
    mk.light_cluster(kit, "Scheinwerfer", (xs[0] + 0.05, 0, H - 0.3), 1, 1)
    if quad:
        kit.box("Gepaecktraeger", (xs[1], 0, wz + 0.42), (0.5, W - 0.25, 0.04), 0.004)
        for s in S:
            kit.box("Kotfluegel", (xs[0], s * (hw - 0.14), wz + wr + 0.03), (wr * 2.2, 0.3, 0.03), 0.004)
    sockets = {"Exhaust": Vector((-0.55, -0.16 if not quad else -0.3, wz + 0.05)),
               "Seat_0": Vector((-0.25, 0, wz + 0.5)), "Seat_1": Vector((-0.6, 0, wz + 0.52))}
    return sockets, []


# ================================================================== Geländekettenfahrzeug (zwei Glieder) und Radaranhaenger

def over_snow(kit, mid, p):
    """Zweiglied-Kettenfahrzeug: zwei Wagen mit je eigenem Laufwerk (breite Gummiketten), Knickgelenk dazwischen;
    vorn Fahrerkabine mit Motor, hinten Mannschaftsraum."""
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    unit = (L - 0.6) / 2
    G = 0.05
    tw = 0.62
    ty = hw - tw / 2 - 0.01
    sockets = {}
    for k, (cx, kind) in enumerate(((hl - unit / 2, "front"), (-hl + unit / 2, "rear"))):
        x0, x1 = cx - unit / 2 + 0.15, cx + unit / 2 - 0.15
        for s in S:
            circles = []
            n = 4
            for i in range(n):
                x = x1 - 0.35 - (x1 - x0 - 0.7) * i / (n - 1)
                kit.cylinder("Laufrolle", (x, s * ty, G + 0.22), 0.22, tw * 0.8, "Y", 20, 0.01)
                circles.append((x, G + 0.22, 0.22))
            circles += [(x1, G + 0.42, 0.26), (x0, G + 0.40, 0.24)]
            kit.cylinder("Treibrad", (x1, s * ty, G + 0.42), 0.26, tw * 0.7, "Y", 20, 0.01)
            kit.cylinder("Leitrad", (x0, s * ty, G + 0.40), 0.24, tw * 0.7, "Y", 20, 0.01)
            mk.track(kit, "Gummikette", s * ty, tw, circles, pitch=0.12, thickness=G)
        floor = G + 0.72
        roof = H - 0.05 if kind == "front" else H - 0.12
        nose = 0.5 if kind == "front" else 0.15
        pts = []
        for s2 in S:
            pts += [(cx + unit / 2, s2 * (hw - 0.25), floor + 0.25), (cx + unit / 2 - nose, s2 * (hw - 0.12), roof - 0.35),
                    (cx + unit / 2 - nose - 0.2, s2 * (hw - 0.2), roof), (cx - unit / 2 + 0.05, s2 * (hw - 0.2), roof),
                    (cx - unit / 2, s2 * (hw - 0.05), floor), (cx + unit / 2 - 0.1, s2 * (hw - 0.05), floor)]
        kit.hull("Wagenkasten", pts, 0.05, 3)
        for s2 in S:
            for j in range(2 if kind == "front" else 3):
                kit.box("Fenster", (cx + unit / 2 - nose - 0.6 - j * 0.9, s2 * (hw - 0.14), roof - 0.35), (0.6, 0.01, 0.35), 0.0,
                        mat=mk.GLASS)
        if kind == "front":
            kit.box("Frontscheibe", (cx + unit / 2 - nose * 0.5 - 0.05, 0, roof - 0.2), (0.02, W - 0.6, 0.4), 0.0, mat=mk.GLASS,
                    rot=mk.rot("Y", -30))
            mk.light_cluster(kit, "Scheinwerfer", (cx + unit / 2 - 0.05, 0.45, floor + 0.45), 1, 2)
            sockets["Exhaust"] = Vector((cx, hw - 0.1, roof))
            kit.cylinder("Auspuff", (cx - 0.2, hw - 0.2, roof + 0.0), 0.04, 0.3, "Z", 10, 0.0)
        else:
            kit.box("Hecktuer", (cx - unit / 2 - 0.01, 0, (floor + roof) * 0.5), (0.02, W - 0.7, roof - floor - 0.3), 0.004)
            mk.stowage_box(kit, "Dachgepaeck", (cx, 0, roof), (unit * 0.6, W - 0.6, 0.0), lid=False)
            mk.basket(kit, "Dachkorb", (cx, 0, roof), (unit * 0.6, W - 0.6, 0.1))
    # Knickgelenk
    kit.box("Knickgelenk", (hl - unit - 0.3, 0, G + 0.75), (0.6, 0.5, 0.3), 0.03)
    kit.cylinder("Gelenkachse", (hl - unit - 0.3, 0, G + 0.75), 0.12, 0.6, "Z", 12, 0.0)
    sockets["Hatch_1"] = Vector((hl - unit / 2, 0, H))
    for i, q in enumerate(bv.seat_list(p["seats"], hl - unit * 0.3, -hl + unit * 0.3, G + 1.0, 0.45)):
        sockets["Seat_{}".format(i)] = q
    return sockets, []


def radar_trailer(kit, mid, p):
    """Zweiachsiger Anhaenger mit Deichsel, Rahmen, Stuetzen und abgelegter Radarantenne auf Drehteller."""
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    wr = 0.42
    for x in (0.45, -0.75):
        for s in S:
            mk.wheel(kit, "Rad", (x, s * (hw - 0.32), wr + 0.024), s, wr, wr * 0.55, 0.3, 22)
    kit.box("Rahmen", (-0.2, 0, wr + 0.3), (L - 1.4, W - 0.7, 0.18), 0.01)
    kit.box("Plattform", (-0.2, 0, wr + 0.45), (L - 1.5, W - 0.2, 0.12), 0.01)
    for s in S:
        kit.box("Deichsel", (hl - 0.65, s * 0.25, wr + 0.3), (1.3, 0.08, 0.08), 0.0, rot=mk.rot("Z", -s * 12))
        for x in (hl - 1.4, -hl + 0.25):
            kit.box("Stuetze", (x, s * (hw - 0.2), wr * 0.6), (0.12, 0.12, wr * 1.2), 0.0)
            kit.box("Stuetzfuss", (x, s * (hw - 0.2), 0.03), (0.3, 0.3, 0.06), 0.0)
    kit.cylinder("Zugoese", (hl - 0.05, 0, wr + 0.3), 0.08, 0.04, "Z", 12, 0.0)
    top = wr + 0.51
    kit.box("Geraetekasten", (-0.9, 0, top + 0.45), (1.6, W - 0.5, 0.9), 0.03)
    kit.cylinder("Drehteller", (0.5, 0, top + 0.1), 0.6, 0.2, "Z", 24, 0.01)
    # Antenne abgelegt: flache Platte nach hinten geneigt, auf der Hoehe des Anhaengers
    kit.box("Radarantenne", (0.3, 0, H - 0.5), (0.25, W - 0.3, 1.1), 0.02, rot=mk.rot("Y", -60))
    kit.box("Antennenstuetze", (0.6, 0, top + 0.6), (0.2, 0.3, 1.0), 0.01)
    return {"Exhaust": Vector((-0.9, hw - 0.25, top + 0.9))}, []


# ================================================================== Formwerte

STYLES = {
    "DA_Vehicle_EngineerTank": dict(family="work", wheel_r=0.34, track_w=0.60, skirt=0.05, deck=1.55, glacis=1.4,
                                    cabin=(-0.6, 1.4, 1.5), roof_extra=0.36, blade=True, crane=(-1.0, -0.9),
                                    mg=(0.1, 0.45, 0), driver_y=-0.6, seats=3, exhaust=(-3.8, 1.3, 1.2)),
    "DA_Vehicle_Recovery": dict(family="work", wheel_r=0.34, track_w=0.60, skirt=0.05, deck=1.55, glacis=1.4,
                                cabin=(0.4, 2.0, 1.5), roof_extra=0.36, crane=(-0.6, 0.9), spade=True, blade=True,
                                mg=(1.0, 0.45, 0), driver_y=-0.6, seats=3, exhaust=(-3.8, 1.3, 1.2)),
    "DA_Vehicle_BridgeLayer": dict(family="work", wheel_r=0.34, track_w=0.62, skirt=0.05, deck=1.55, glacis=1.3,
                                   bridge=True, driver_y=0.0, seats=2, exhaust=(-4.0, 1.4, 1.2)),
    "DA_Vehicle_MineClearer": dict(family="work", wheel_r=0.34, track_w=0.60, skirt=0.05, deck=1.55, glacis=1.4,
                                   cabin=(-1.2, 0.9, 1.4), roof_extra=0.12, plough=True, driver_y=-0.6, seats=2,
                                   exhaust=(-3.8, 1.3, 1.2)),
    "DA_Vehicle_AmphibiousAPC": dict(family="work", wheel_r=0.30, track_w=0.45, skirt=0.04, deck=2.30, glacis=2.0,
                                     rear_drop=0.02, roof_extra=0.12, trim_vane=True, ramp=True, driver_y=0.7,
                                     front_gap=1.4, rear_gap=0.8, sprocket_front=True, engine_front=True, seats=10,
                                     exhaust=(2.0, 1.48, 2.0)),
    "DA_Vehicle_CounterUAV": dict(
        family="tracked", wheel_r=0.33, track_w=0.55, skirt=0.05, deck=1.85, glacis=1.5, turret_x=-0.3,
        turret=bv.box_turret(1.1, 1.3, 1.25, 0.35), roof_extra=1.05, gun_at=(1.15, 1.0, 0.45), sleeve=False,
        mantlet_w=0.3, mantlet_h=0.3, cmd_hatch=(-0.4, -0.4), driver_y=0.7,
        roof_items=[("hatch", (-0.4, -0.4), 0.27), ("radar", (-0.6, 0.0)), ("box", (0.5, 0.0), (0.4, 0.5, 0.25))],
        hull_extra=[], seats=3, exhaust=(-3.4, 1.4, 1.3)),
    "DA_Vehicle_SAMLauncher": dict(family="truck", axles=(2.65, -1.3, -2.7), body="sam", seats=2),
    # Reale Startgeraete der Luftwaffe (ND-M7): gattungstypisch frei gestaltet, Patriot auf drei, IRIS-T SLM auf vier Achsen
    "DA_Vehicle_DEU_Patriot": dict(family="truck", axles=(3.6, -1.6, -3.1), body="sam", seats=2),
    "DA_Vehicle_DEU_IRIST_SLM": dict(family="truck", axles=(3.9, 2.4, -1.9, -3.3), body="sam", seats=2),
    "DA_Vehicle_SAMCommand": dict(family="truck", axles=(2.65, -1.3, -2.7), body="radar", antenna_h=0.9, seats=3),
    "DA_Vehicle_RadarTruck": dict(family="truck", axles=(2.65, -1.3, -2.7), body="radar", antenna_h=1.0, seats=2),
    "DA_Vehicle_EW": dict(family="truck", axles=(2.4, -1.2, -2.45), body="mast", antenna_h=0.75, seats=3),
    "DA_Vehicle_Satcom": dict(family="truck", axles=(2.1, -1.9), body="dish", antenna_h=1.2, cab=1.9, cab_h=2.6, seats=2),
    "DA_Vehicle_CommsMast": dict(family="truck", axles=(2.25, -2.0), body="mast", antenna_h=0.75, seats=2),
    "DA_Vehicle_Workshop": dict(family="truck", axles=(2.65, -1.3, -2.7), body="container", seats=2),
    "DA_Vehicle_FieldGun": dict(family="fieldgun", seats=2),
    "DA_Vehicle_OverSnow": dict(family="oversnow", seats=10),
    "DA_Vehicle_RadarTrailer": dict(family="trailer", seats=0),
    "DA_Vehicle_Motorcycle": dict(family="bike", wheel_r=0.33),
    "DA_Vehicle_Quad": dict(family="bike", wheel_r=0.29, quad=True),
    "DA_Vehicle_SpecialForces": dict(family="light", wheel_r=0.42, axles=(1.65, -1.6), roof=1.62, hood=1.4, belt=1.0,
                                     open=True, weapon="hmg", weapon_x=-1.1, seats=5, stations=2, spare=True),
    "DA_Vehicle_HeavyHeli": dict(
        family="heli",
        sections=[(0.0, 0.4, 1.6, 2.2), (2.0, 1.6, 0.8, 3.6), (6.0, 2.1, 0.7, 4.1), (14.0, 2.1, 0.8, 4.0),
                  (18.5, 1.2, 1.9, 3.8)],
        canopy=(1.2, 3.6), canopy_w=1.4, canopy_z=(3.0, 3.6, 3.85), boom=(18.0, 0.7, 0.0), boom_z=3.0,
        fin_h=2.3, stab_span=4.2, stab_x=2.0, engines=(7.5, 1.4), gear=[(4.0, 2.38, 0.5), (12.0, 2.38, 0.5)],
        wings=None, mast_x=9.0, rotor_r=16.0, blades=8, gun=(4.5, 2.15, 2.4), door_mg=True,
        doors=[(5.0, 1.8, 1.7, 3.2), (12.0, 1.8, 1.7, 3.2)], tail_rotor_r=3.0,
        seats=[(2.4, -0.7, 2.2), (2.4, 0.7, 2.2), (3.8, 0, 2.2)] + [(6.0 + 0.55 * (k // 2), (-1.4 if k % 2 else 1.4), 1.3)
                                                                    for k in range(30)]),
    "DA_Vehicle_SpecOpsHeli": dict(
        family="heli",
        sections=[(0.0, 0.2, 0.7, 1.1), (0.8, 0.65, 0.45, 1.75), (2.4, 0.72, 0.45, 1.95), (3.6, 0.55, 0.65, 1.85),
                  (4.4, 0.25, 1.1, 1.6)],
        canopy=(0.5, 2.0), canopy_w=0.62, canopy_z=(1.5, 1.85, 2.0), boom=(4.2, 0.15, 0.0), boom_z=1.35,
        fin_h=1.1, stab_span=1.4, stab_x=0.8, engines=(3.0, 0.35), gear=[(1.6, 1.15, 0.12), (3.2, 1.15, 0.12)],
        wings=None, mast_x=2.6, rotor_r=4.4, blades=5, gun=(1.8, 0.95, 0.9), door_mg=True,
        doors=[(2.2, 1.2, 0.85, 1.6)], tail_rotor_r=0.7,
        seats=[(1.0, -0.3, 0.9), (1.0, 0.3, 0.9)] + [(2.0 + 0.5 * (k // 2), (-0.5 if k % 2 else 0.5), 0.8) for k in range(8)]),
}


def build(mid):
    p = STYLES[mid]
    kit = mk.start(mid.replace("DA_Vehicle_", ""))
    L, W, H = bv.dims(mid)
    fam = p["family"]
    rotor = None
    if fam == "work":
        sockets, pivots = work_tracked(kit, mid, p)
    elif fam == "tracked":
        sockets, pivots, _ = bv.tank_like(kit, mid, p)
    elif fam == "truck":
        sockets, pivots = bg.truck(kit, mid, p)
    elif fam == "light":
        sockets, pivots = bg.light(kit, mid, p)
    elif fam == "fieldgun":
        sockets, pivots = field_gun(kit, mid, p)
    elif fam == "bike":
        sockets, pivots = small_bike(kit, mid, p)
    elif fam == "oversnow":
        sockets, pivots = over_snow(kit, mid, p)
    elif fam == "trailer":
        sockets, pivots = radar_trailer(kit, mid, p)
    else:
        sockets, pivots, rotor = bv.heli(kit, mid, p)
    mk.finish(kit, mid, sockets, pivots, mk.arg("--bake", 2048), mk.arg("--samples", 16), not mk.flag("--no-preview"),
              mid.replace("DA_Vehicle_", ""), preview_target=(0.3, 0, H * 0.45), preview_distance=max(L * 1.6, 5.0),
              rotor_pivot=rotor)


def main():
    only = mk.arg("--only", "")
    for mid in ([only] if only else list(STYLES)):
        build(mid)


if __name__ == "__main__":
    main()
