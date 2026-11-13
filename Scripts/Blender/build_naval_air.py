"""Kapitel FM: Schiffe, Boote und Flugzeuge (allgemeine Vorlagen) aus dem Teilebaukasten.

Ausfuehren (Blender 4.2 LTS):
  D:/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_naval_air.py -- [--only DA_Vehicle_Frigate] [--bake 2048] [--no-preview]

Masse aus Data/Art/Vehicles/models.csv (= Simulationsmasse der Vorlagen). Schiffe: Ursprung am Kiel (die Einlese-
Pruefung misst ab Kiel), im Spiel um den Tiefgang abgesenkt (Spalte z_offset_m); Marinegrau statt Tarnmuster
(Spalte paint). Flugzeuge: Fahrwerk eingefahren, Luftwaffengrau. Alles frei gestaltete Gattungsvertreter.

Station 0 eines Kampfschiffs (Geschuetzturm) dreht als eigenes Teil im Socket "Turret"; Flugkoerper, Torpedos und
Bordkanonen der Flugzeuge sitzen fest im Rumpf.
"""

import math
import sys

from mathutils import Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402

S = (-1, 1)


# ================================================================== Rumpf aus Spanten

def ring(x, hw, z_keel, z_deck, flare=1.0, n=10):
    """Spant: Deckkante, Kimm, Boden, Kiel - unten V-foermig, oben leicht ausgestellt."""
    pts = []
    for s in S:
        pts += [(x, s * hw * flare, z_deck), (x, s * hw, z_keel + (z_deck - z_keel) * 0.55),
                (x, s * hw * 0.82, z_keel + (z_deck - z_keel) * 0.2), (x, s * hw * 0.35, z_keel + 0.02 * (z_deck - z_keel))]
    pts.append((x, 0, z_keel))
    return pts


def hull_loft(kit, name, sections, mat=mk.PAINT, bevel=0.02):
    """Rumpf als Kette konvexer Abschnitte zwischen Spanten [(x, halbe Breite, Kiel z, Deck z, Ausstellung)]."""
    for a, b in zip(sections[:-1], sections[1:]):
        kit.hull(name, ring(*a) + ring(*b), bevel, 2, mat)


def ship_hull(kit, L, W, deck, bow_rise=0.25, transom=0.85, keel_rise=0.15, beam_at=0.45):
    hl, hw = L / 2, W / 2
    secs = []
    for t, beam, keel, sheer in ((0.0, transom, keel_rise, 0.0), (0.06, 0.95, 0.03, 0.0), (beam_at, 1.0, 0.0, 0.0),
                                 (0.70, 0.95, 0.0, 0.03), (0.85, 0.72, 0.05, 0.08), (0.95, 0.35, 0.25, 0.16),
                                 (1.0, 0.03, 0.55, bow_rise)):
        x = -hl + L * t
        secs.append((x, hw * beam, deck * keel, deck * (1 + sheer), 1.0 if t < 0.8 else 1.08))
    hull_loft(kit, "Rumpf", secs)
    # Wasserpass (dunkler Streifen wird ueber den Werkstoff nicht abgebildet) - Scheuerleiste als Kante
    kit.box("Scheuerleiste", (-hl * 0.1, hw * 0.0, deck * 0.98), (L * 0.75, W * 1.002, 0.04 * deck), 0.0)


def block(kit, name, x0, x1, half, z0, z1, slope=0.15, windows=None):
    pts = []
    for s in S:
        pts += [(x0, s * half, z0), (x1, s * half, z0), (x0 + slope * (z1 - z0), s * (half - slope * 0.3 * (z1 - z0)), z1),
                (x1 - slope * (z1 - z0), s * (half - slope * 0.3 * (z1 - z0)), z1)]
    kit.hull(name, pts, 0.03, 2)
    if windows:
        kit.box("Bruecke", (x1 - slope * (z1 - z0) * 0.5 + 0.02, 0, z1 - (z1 - z0) * 0.25), (0.05, half * 1.6, (z1 - z0) * 0.22),
                0.0, mat=mk.GLASS, rot=mk.rot("Y", -math.degrees(math.atan(slope))))


def mast(kit, x, z0, z1, yard):
    kit.cylinder("Mast", (x, 0, (z0 + z1) * 0.5), 0.35, z1 - z0, "Z", 12, 0.0, radius2=0.15)
    for k, f in enumerate((0.55, 0.8)):
        kit.box("Rah", (x, 0, z0 + (z1 - z0) * f), (0.2, yard * (1 - 0.3 * k), 0.15), 0.0)
    kit.box("Radarflaeche", (x + 0.3, 0, z0 + (z1 - z0) * 0.68), (0.25, yard * 0.45, 1.2), 0.02)
    kit.cylinder("Radarkuppel", (x, 0, z1 - 0.6), 0.9, 1.2, "Z", 16, 0.05)


def naval_gun(kit, pivot, cal=76, length=4.5):
    """Geschuetzturm (dreht, Teil 1) - Ursprung im Drehpunkt auf dem Deck. Liefert Rohransatz und Muendung."""
    with kit.scope(part=1):
        kit.cylinder("Ring", pivot + Vector((0, 0, 0.15)), 1.5, 0.3, "Z", 24, 0.02)
        pts = []
        for s in S:
            pts += [pivot + Vector((1.6, s * 0.9, 0.3)), pivot + Vector((-1.6, s * 1.4, 0.3)),
                    pivot + Vector((0.9, s * 0.7, 1.9)), pivot + Vector((-1.5, s * 1.2, 2.0))]
        kit.hull("Geschuetzturm", pts, 0.06, 2)
        o = pivot + Vector((1.5, 0, 1.1))
        m = mk.gun_barrel(kit, "Geschuetzrohr", o, length, cal, sleeve=False)
    return o, m


def missile_launcher(kit, center, n=4, length=6.0, tilt=25, side=1):
    """Flugkoerperstarter: Kanister schraeg nach vorn. Liefert Ansatz und Muendung (vorderster Kanister)."""
    r = mk.rot("Y", -tilt)
    c = Vector(center)
    for k in range(n):
        kit.cylinder("Kanister", c + Vector((0, (k - (n - 1) / 2) * 0.75, 0.8)), 0.33, length, "X", 16, 0.02, rot=r)
    kit.box("Startgestell", c + Vector((-0.5, 0, 0.25)), (length * 0.6, n * 0.75, 0.5), 0.02)
    return c + Vector((0, 0, 0.8)) - r @ Vector((length * 0.5, 0, 0)), c + Vector((0, 0, 0.8)) + r @ Vector((length * 0.5, 0, 0))


def torpedo_tubes(kit, center, side):
    c = Vector(center)
    r = mk.rot("Z", side * 30)
    for k in range(3):
        kit.cylinder("Torpedorohr", c + Vector((0, 0, 0.3 + k * 0.32)), 0.18, 3.2, "X", 14, 0.01, rot=r)
    return c - r @ Vector((1.6, 0, -0.6)), c + r @ Vector((1.6, 0, 0.6))


def containers(kit, x0, x1, half, z, rows=2, tiers=2):
    colors_alt = 0
    x = x0
    while x + 6.1 <= x1:
        for t in range(tiers):
            for k in range(rows):
                y = (k - (rows - 1) / 2) * 2.5
                if abs(y) + 1.25 <= half:
                    kit.box("Container", (x + 3.05, y, z + 1.3 + t * 2.6), (6.0, 2.4, 2.55), 0.02)
                    colors_alt += 1
        x += 6.3


def crane(kit, x, y, z, length):
    kit.cylinder("Kransaeule", (x, y, z + 3), 0.6, 6, "Z", 16, 0.02)
    kit.box("Kranausleger", (x - length * 0.4, y, z + 6.5), (length, 0.5, 0.5), 0.02, rot=mk.rot("Y", -12))


# ================================================================== Schiffstypen

def warship(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    deck = H * p.get("deck", 0.36)
    ship_hull(kit, L, W, deck)
    sockets = {}
    pivots = []
    # Aufbau: Bruecke vorn, Hangar hinten, dazwischen Schornstein
    sx0, sx1 = -hl + L * p.get("super_from", 0.25), -hl + L * p.get("super_to", 0.62)
    block(kit, "Aufbau", sx0, sx1, hw * 0.7, deck, deck + H * 0.17, 0.25)
    block(kit, "Bruecke", sx1 - L * 0.12, sx1, hw * 0.62, deck + H * 0.17, deck + H * 0.27, 0.35, windows=True)
    kit.hull("Schornstein", [(sx0 + L * 0.12 + dx, s * hw * 0.25, z) for dx in (0, L * 0.06) for s in S
                            for z in (deck + H * 0.17, deck + H * 0.33)], 0.04, 2)
    mast(kit, sx1 - L * 0.08, deck + H * 0.27, H - 0.1, W * 0.5)
    if p.get("hangar", True):
        block(kit, "Hangar", -hl + L * 0.12, sx0, hw * 0.75, deck, deck + H * 0.13, 0.05)
        kit.box("Flugdeckmarke", (-hl + L * 0.06, 0, deck + 0.02), (L * 0.08, W * 0.5, 0.04), 0.0)
    # Station 0: Geschuetz auf dem Vordeck
    stations = p.get("stations", 1)
    pivot = Vector((hl - L * 0.2, 0, deck))
    gun, muzzle = naval_gun(kit, pivot, 76 if L < 150 else 127, 4.5 if L < 150 else 7.0)
    sockets.update({"Turret": pivot, "Gun_0": gun, "Muzzle_0": muzzle})
    pivots.append((pivot, ["Gun_0", "Muzzle_0"]))
    if stations >= 2:
        if p.get("battleship"):
            # weitere schwere Tuerme (fest): achtern und mittschiffs - als Rumpfteil, ohne eigene Drehung
            for i, xf in ((1, 0.62), (2, 0.18)):
                ox = -hl + L * xf
                kit.cylinder("Turmring", (ox, 0, deck + 0.3), 2.5, 0.6, "Z", 24, 0.02)
                kit.hull("Turm", [(ox + dx, s * w, z) for dx, w in ((2.6, 1.6), (-2.6, 2.4)) for s in S for z in (deck + 0.6, deck + 2.6)], 0.06, 2)
                o = Vector((ox + 2.5, 0, deck + 1.6))
                sockets["Gun_{}".format(i)], sockets["Muzzle_{}".format(i)] = o, mk.gun_barrel(kit, "Turmrohr", o, 9.0, 127, sleeve=False)
        else:
            g, m = missile_launcher(kit, (sx0 + L * 0.2, 0, deck + H * 0.17), 4, min(6.0, L * 0.06))
            sockets["Gun_1"], sockets["Muzzle_1"] = g, m
    if stations >= 3 and not p.get("battleship"):
        g, m = torpedo_tubes(kit, (sx0 + L * 0.05, hw * 0.75, deck), 1)
        sockets["Gun_2"], sockets["Muzzle_2"] = g, m
    # Ausstattung: Boote, Reling als Leiste, Anker
    for s in S:
        kit.cylinder("Beiboot", (sx0 + L * 0.05, s * hw * 0.82, deck + H * 0.08), 0.8, L * 0.06, "X", 12, 0.05)
        kit.box("Reling", (hl - L * 0.3, s * hw * 0.9, deck + 0.5), (L * 0.18, 0.05, 1.0), 0.0)
    kit.box("Anker", (hl - L * 0.07, hw * 0.35, deck * 0.8), (0.6, 0.1, 1.0), 0.0)
    return finish_ship(sockets, pivots, L, W, H, deck, p)


def finish_ship(sockets, pivots, L, W, H, deck, p):
    hl, hw = L / 2, W / 2
    sockets["Exhaust"] = Vector((-hl + L * p.get("super_from", 0.25) + L * 0.15, 0, H * 0.6))
    seats = p.get("seats", 3)
    for i in range(seats):
        sockets["Seat_{}".format(i)] = Vector((-hl + L * (0.3 + 0.5 * (i % 6) / 6), (i % 2 - 0.5) * hw * 0.6, deck + 0.5))
    return sockets, pivots


def carrier(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    deck = H * 0.42
    ship_hull(kit, L * 0.97, W * 0.72, deck * 0.92, bow_rise=0.1)
    # Flugdeck ueber den ganzen Rumpf, an Steuerbord ueberstehend (Insel rechts)
    kit.hull("Flugdeck", [(x, s * hw * f, z) for (x, f) in ((-hl, 0.75), (hl * 0.86, 0.75), (hl, 0.35), (hl * 0.3, 1.0), (-hl * 0.6, 1.0))
                          for s in S for z in (deck * 0.92, deck)], 0.05, 2)
    kit.box("Mittellinie", (0, 0, deck + 0.02), (L * 0.9, 0.4, 0.04), 0.0)
    for k in range(3):
        kit.box("Aufzug", (-hl * 0.4 + k * hl * 0.45, hw * 0.55, deck + 0.02), (12, 10, 0.05), 0.0)
    ix = -hl * 0.1
    block(kit, "Insel", ix - L * 0.08, ix + L * 0.08, hw * 0.13, deck, deck + H * 0.25, 0.05, windows=True)
    kit.box("InselOffset", (ix, -hw * 0.82, deck + H * 0.12), (L * 0.16, hw * 0.26, H * 0.24), 0.03)
    mast(kit, ix, deck + H * 0.25, H - 0.1, W * 0.25)
    if p.get("ramp"):
        kit.hull("Sprungschanze", [(x, s * hw * 0.35, z) for s in S for (x, z) in ((hl * 0.8, deck), (hl, deck), (hl, deck + 3.0))], 0.05, 2)
    if p.get("drones"):
        for k in range(6):
            kit.box("Drohne", (-hl * 0.5 + k * L * 0.12, hw * 0.2, deck + 0.4), (6, 10, 0.6), 0.02)
    return finish_ship({}, [], L, W, H, deck, dict(p, super_from=0.4))


def aux_ship(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    deck = H * p.get("deck", 0.38)
    ship_hull(kit, L, W, deck, bow_rise=0.18)
    # Aufbau achtern (Handelsschiffsbauart), Schornstein, Mast
    sx0, sx1 = -hl + L * 0.05, -hl + L * 0.28
    block(kit, "Aufbau", sx0, sx1, hw * 0.85, deck, deck + H * 0.25, 0.1, windows=True)
    kit.hull("Schornstein", [(sx0 + L * 0.03 + dx, s * hw * 0.25, z) for dx in (0, L * 0.05) for s in S
                            for z in (deck + H * 0.25, deck + H * 0.36)], 0.04, 2)
    mast(kit, sx1 - L * 0.04, deck + H * 0.25, H - 0.1, W * 0.4)
    kind = p.get("kind", "supply")
    if kind in ("supply", "salvage", "repair"):
        containers(kit, sx1 + 2, hl - L * 0.15, hw * 0.9, deck, rows=int(W // 2.6), tiers=2 if kind == "supply" else 1)
        for k in range(2 if kind != "supply" else 3):
            crane(kit, sx1 + L * (0.15 + 0.2 * k), (-1) ** k * hw * 0.6, deck, W * 0.7)
    elif kind == "hospital":
        block(kit, "Krankenstation", sx1, hl - L * 0.2, hw * 0.8, deck, deck + H * 0.18, 0.05)
        kit.box("Hubschrauberdeck", (hl - L * 0.12, 0, deck + 0.05), (L * 0.14, W * 0.8, 0.1), 0.0)
    elif kind == "recon":
        block(kit, "Aufbau2", sx1, hl - L * 0.35, hw * 0.7, deck, deck + H * 0.15, 0.1)
        for k in range(3):
            kit.cylinder("Radom", (sx1 + L * (0.08 + 0.12 * k), 0, deck + H * 0.15 + 3), 3.0, 4.0, "Z", 20, 0.4, radius2=2.5)
    elif kind == "landing":
        block(kit, "Aufbau2", sx1, hl - L * 0.3, hw * 0.8, deck, deck + H * 0.12, 0.05)
        kit.box("Bugklappe", (hl - L * 0.03, 0, deck * 0.6), (0.4, W * 0.35, deck * 0.9), 0.02, rot=mk.rot("Y", 20))
        for k in range(4):
            kit.box("Landungsboot", (sx1 + L * 0.1 + k * L * 0.1, hw * 0.75, deck + H * 0.14), (L * 0.07, 3.0, 2.0), 0.05)
    elif kind in ("minehunter", "minelayer"):
        kit.box("Arbeitsdeck", (-hl + L * 0.15, 0, deck + 0.3), (L * 0.15, W * 0.7, 0.6), 0.02)
        kit.box("Minenschiene", (-hl + L * 0.15, 0, deck + 0.7), (L * 0.2, 0.6, 0.2), 0.0)
        crane(kit, -hl + L * 0.2, hw * 0.6, deck, W * 0.6)
        pivot = Vector((hl - L * 0.2, 0, deck))
    return finish_ship({}, [], L, W, H, deck, dict(p, super_from=0.05))


def small_boat(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    kind = p["kind"]
    sockets = {}
    if kind == "inflatable":
        for s in S:
            kit.cylinder("Schlauch", (0.0, s * (hw - 0.25), 0.25), 0.25, L - 0.5, "X", 16, 0.02)
        kit.cylinder("Bugschlauch", (hl - 0.25, 0, 0.27), 0.25, W - 0.4, "Y", 16, 0.02)
        kit.hull("Bootsboden", [(x, s * w, z) for (x, w) in ((-hl + 0.1, hw - 0.3), (hl - 0.5, hw * 0.4)) for s in S for z in (0.0, 0.15)], 0.02, 2)
        kit.box("Aussenborder", (-hl + 0.2, 0, 0.55), (0.4, 0.35, 0.7), 0.04)
        deck = 0.3
    elif kind == "landingcraft":
        deck = H * 0.45
        kit.hull("Wanne", [(x, s * hw, z) for x in (-hl, hl - 0.5) for s in S for z in (0.0, deck)] + [(hl, s * hw, deck) for s in S], 0.05, 2)
        for s in S:
            kit.box("Bordwand", (0, s * (hw - 0.1), deck + 0.6), (L * 0.95, 0.2, 1.2), 0.02)
        kit.box("Bugrampe", (hl - 0.1, 0, deck + 0.6), (0.3, W - 0.6, 1.5), 0.03, rot=mk.rot("Y", 8))
        block(kit, "Ruderhaus", -hl + 0.3, -hl + L * 0.18, hw * 0.45, deck, H - 0.2, 0.2, windows=True)
    else:
        deck = H * 0.45
        hull_loft(kit, "Rumpf", [(-hl, hw * 0.9, 0.1, deck, 1.0), (-hl + L * 0.5, hw, 0.0, deck, 1.0),
                                 (hl - L * 0.15, hw * 0.8, 0.05, deck * 1.05, 1.05), (hl, 0.05, deck * 0.6, deck * 1.12, 1.0)])
        if kind == "patrol":
            block(kit, "Kajuete", -hl + L * 0.3, hl - L * 0.3, hw * 0.7, deck, H - 0.2, 0.4, windows=True)
            kit.cylinder("Mast", (-hl + L * 0.4, 0, H - 0.1), 0.06, 0.4, "Z", 8, 0.0)
            o = Vector((hl - L * 0.2, 0, deck + 0.9))
            kit.cylinder("MGLafette", o + Vector((-0.3, 0, -0.45)), 0.08, 0.8, "Z", 10, 0.0)
            sockets["Gun_0"], sockets["Muzzle_0"] = o, mk.machine_gun(kit, "MG", o, 1.0, 12.7)
        else:
            kit.box("Steuerstand", (-hl + L * 0.35, 0, deck + (H - deck) * 0.4), (0.8, 0.8, (H - deck) * 0.8), 0.04)
            kit.box("Windschutz", (-hl + L * 0.35 + 0.42, 0, H - 0.12), (0.02, 0.8, 0.2), 0.0, mat=mk.GLASS)
            for k in range(4):
                for s in S:
                    kit.box("Sitzbank", (-hl + L * (0.45 + 0.1 * k), s * hw * 0.5, deck + 0.25), (0.5, 0.5, 0.5), 0.03)
            kit.box("Motor", (-hl + 0.25, 0, deck + 0.3), (0.5, 0.5, 0.6), 0.04)
    sockets["Exhaust"] = Vector((-hl, 0, deck))
    for i in range(p["seats"]):
        sockets["Seat_{}".format(i)] = Vector((-hl + L * (0.3 + 0.5 * (i // 2) / max(p["seats"] // 2, 1)), (i % 2 - 0.5) * hw, deck + 0.3))
    return sockets, []


def submarine(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    r = hw
    kit.cylinder("Druckkoerper", (-L * 0.05, 0, r), r, L * 0.7, "X", 32, 0.05)
    kit.cylinder("Bug", (hl - L * 0.15 + 0.05, 0, r), r, L * 0.3 - 0.1, "X", 32, 0.05, radius2=r * 0.25)
    kit.cylinder("Heck", (-hl + L * 0.1, 0, r), r * 0.2, L * 0.2, "X", 24, 0.05, radius2=r)
    kit.hull("Turm", [(x, s * w, z) for (x, w) in ((L * 0.15, 0.5), (-L * 0.02, 0.7)) for s in S for z in (r * 1.8, H - 0.05)], 0.1, 2)
    for s in S:
        kit.box("Turmruder", (L * 0.07, s * 1.6, H - 1.2), (1.6, 2.4, 0.15), 0.02)
    kit.box("Ruderkreuz_h", (-hl + 1.0, 0, r), (1.6, W * 1.0, 0.2), 0.02)
    kit.box("Ruderkreuz_v", (-hl + 1.0, 0, r), (1.6, 0.2, H * 0.6), 0.02)
    kit.cylinder("Periskop", (L * 0.1, 0, H - 0.35), 0.15, 0.6, "Z", 10, 0.0)
    o = Vector((hl - 1.5, 0, r))
    sockets = {"Gun_0": o, "Muzzle_0": o + Vector((1.5, 0, 0)), "Exhaust": Vector((-hl, 0, r))}
    for i in range(p["seats"]):
        sockets["Seat_{}".format(i)] = Vector((L * 0.1 - i * 2.0, 0, r))
    return sockets, []


# ================================================================== Flugzeuge

def fuselage(kit, L, radius, z, nose=0.18, tail=0.25, tail_up=0.4, n=7):
    hl = L / 2
    secs = []
    for t in (0.0, 0.04, tail * 0.5, tail, 0.5, 1 - nose, 1 - nose * 0.4, 1.0):
        x = -hl + L * t
        if t < tail:
            f = 0.25 + 0.75 * (t / tail)
            zc = z + radius * tail_up * (1 - t / tail)
        elif t > 1 - nose:
            f = max(0.06, ((1 - t) / nose) ** 0.6)
            zc = z - radius * 0.15 * (1 - (1 - t) / nose)
        else:
            f, zc = 1.0, z
        secs.append((x, radius * f, zc))
    for a, b in zip(secs[:-1], secs[1:]):
        pts = []
        for (x, r, zc) in (a, b):
            for k in range(14):
                ang = 2 * math.pi * k / 14
                pts.append((x, r * math.cos(ang), zc + r * math.sin(ang)))
        kit.hull("Rumpf", pts, 0.02, 2)


def wing(kit, name, root_x, root_chord, tip_chord, span, sweep, z, dihedral=0.0, thick=0.25, y0=0.0):
    """Tragflaeche je Seite: Wurzel bei y0, Spitze bei span; root_x = Vorderkante der Wurzel."""
    for s in S:
        pts = []
        for (x, y, c, dz) in ((root_x, y0, root_chord, 0.0), (root_x - sweep, span, tip_chord, span * math.tan(math.radians(dihedral)))):
            for zz in (-thick * c * 0.5, thick * c * 0.5):
                pts += [(x, s * y, z + dz + zz), (x - c, s * y, z + dz + zz * 0.4)]
        kit.hull(name, pts, 0.02, 2)


def plane(kit, mid, p, lift=0.0):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    kind = p["kind"]
    sockets = {}
    if kind == "quad":
        # Quadrokopter (klein, FPV): Kreuzrahmen, vier Motoren mit Luftschrauben, Kamera
        kit.box("Koerper", (0, 0, H * 0.45), (L * 0.35, W * 0.3, H * 0.5), 0.01)
        for sx in (-1, 1):
            for sy in (-1, 1):
                kit.box("Arm", (sx * L * 0.18, sy * W * 0.18, H * 0.45), (L * 0.36, 0.02, 0.015), 0.0, rot=mk.rot("Z", sx * sy * 45))
                kit.cylinder("Motor", (sx * L * 0.35, sy * W * 0.35, H * 0.6), 0.02, H * 0.5, "Z", 10, 0.0)
                kit.cylinder("Luftschraube", (sx * L * 0.35, sy * W * 0.35, H - 0.003), L * 0.15, 0.005, "Z", 16, 0.0)
                kit.cylinder("Fuss", (sx * L * 0.12, sy * W * 0.12, H * 0.12), 0.006, H * 0.24, "Z", 6, 0.0)
        kit.box("Kamera", (L * 0.18, 0, H * 0.4), (0.04, 0.04, 0.04), 0.0, mat=mk.GLASS)
        sockets["Exhaust"] = Vector((0, 0, H * 0.4))
        return sockets, []
    radius = p.get("radius", H * 0.18)
    z = radius + lift     # lift: Triebwerke/Aussenlasten unter dem Rumpf duerfen nicht unter den Boden ragen
    fuselage(kit, L, radius, z, p.get("nose", 0.18), p.get("tail", 0.25), p.get("tail_up", 0.4))
    # Fluegel
    wx = p.get("wing_x", 0.15)
    wz = z + radius * {"low": -0.6, "mid": 0.0, "high": 0.75}[p.get("wing_pos", "low")]
    wing(kit, "Fluegel", -hl + L * (0.5 + wx) + p.get("root_chord", L * 0.18) * 0.5, p.get("root_chord", L * 0.18),
         p.get("tip_chord", L * 0.06), hw, p.get("sweep", L * 0.08), wz, p.get("dihedral", 3.0), p.get("thick", 0.12), radius * 0.6)
    # Leitwerk
    tail_x = -hl + L * 0.1
    ht = p.get("htail", hw * 0.35)
    wing(kit, "Hoehenleitwerk", tail_x + L * 0.08, L * 0.09, L * 0.04, ht, L * 0.04, z + radius * 0.3, 0, 0.1, radius * 0.3)
    fin_h = H - (z + radius * 0.8)
    twin = p.get("twin_fin", False)
    for s in ((-1, 1) if twin else (0,)):
        y = s * radius * 0.6
        kit.hull("Seitenleitwerk", [(tail_x + L * 0.12, y + d, z + radius * 0.5) for d in (-0.08, 0.08)] +
                 [(tail_x - L * 0.01, y + d, z + radius * 0.5) for d in (-0.08, 0.08)] +
                 [(tail_x + L * 0.02, y + d, H - min(0.02, H * 0.02)) for d in (-0.05, 0.05)] +
                 [(tail_x - L * 0.04, y + d, H - min(0.02, H * 0.02)) for d in (-0.05, 0.05)], 0.02, 2)
    # Cockpit / Kanzel
    if p.get("canopy", True):
        cx = hl - L * p.get("nose", 0.18) - L * 0.04
        kit.hull("Kanzel", [(x, s * radius * w, z + radius * h) for (x, w, h) in ((cx + L * 0.06, 0.25, 0.75), (cx, 0.55, 1.15),
                            (cx - L * 0.08, 0.45, 1.05)) for s in S] + [(cx + L * 0.07, 0, z + radius * 0.9)], 0.03, 2, mat=mk.GLASS)
    # Triebwerke
    eng = p.get("engines", "jet_internal")
    if eng == "jet_internal":
        for s in S:
            kit.box("Lufteinlauf", (hl - L * 0.35, s * radius * 0.95, z - radius * 0.1), (L * 0.15, radius * 0.5, radius * 0.9), 0.03)
        kit.cylinder("Duese", (-hl + 0.3, 0, z), radius * 0.7, 0.8, "X", 16, 0.02, radius2=radius * 0.55)
        sockets["Exhaust"] = Vector((-hl, 0, z))
    elif eng in ("jet_pods", "prop"):
        n = p.get("n_engines", 2)
        for k in range(n):
            frac = 0.3 + 0.35 * (k // 2) if n > 2 else 0.33
            y = hw * frac * (1 if k % 2 == 0 else -1)
            ex = -hl + L * (0.5 + wx) - L * 0.02
            if eng == "jet_pods":
                kit.cylinder("Triebwerk", (ex + L * 0.05, y, wz - radius * 0.55), radius * 0.45, L * 0.12, "X", 20, 0.03)
                kit.box("Pylon", (ex + L * 0.02, y, wz - radius * 0.2), (L * 0.08, 0.15, radius * 0.4), 0.0)
            else:
                kit.cylinder("Gondel", (ex + L * 0.02, y, wz), radius * 0.3, L * 0.13, "X", 16, 0.03)
                for b in range(4):
                    r = mk.rot("X", 45 + 90 * b)
                    kit.box("Propeller", Vector((ex + L * 0.09, y, wz)) + r @ Vector((0, radius * 0.5, 0)), (0.06, radius * 1.0, 0.2), 0.0, rot=r)
        sockets["Exhaust"] = Vector((-hl + L * 0.4, hw * 0.33, wz))
    elif eng == "pusher":
        for b in range(3):
            r = mk.rot("X", 60 + 120 * b)
            kit.box("Propeller", Vector((-hl + min(0.05, L * 0.03), 0, z)) + r @ Vector((0, radius * 0.5, 0)), (min(0.05, L * 0.03), radius * 1.0, min(0.12, radius)), 0.0, rot=r)
        sockets["Exhaust"] = Vector((-hl, 0, z))
    # Sonderausstattung
    if p.get("rotodome"):
        dx = -hl + L * 0.4
        for s in S:
            kit.box("Domstuetze", (dx, s * 0.6, z + radius * 1.4), (1.5, 0.3, radius * 1.2), 0.02)
        kit.cylinder("Rotodom", (dx, 0, H - 0.6), L * 0.11, 1.2, "Z", 32, 0.2)
    if p.get("antennas"):
        for k in range(4):
            kit.box("Antenne", (-hl + L * (0.3 + 0.12 * k), 0, z + radius * 1.1), (0.6, 0.15, radius * 0.5), 0.0)
    if p.get("refuel"):
        kit.box("Tankausleger", (-hl + L * 0.07, 0, z - radius * 0.8), (L * 0.12, 0.4, 0.4), 0.02, rot=mk.rot("Y", 20))
    if p.get("pods"):
        for s in S:
            for k in range(p["pods"]):
                kit.cylinder("Aussenlast", (-hl + L * 0.55, s * hw * (0.3 + 0.18 * k), wz - radius * 0.5), radius * 0.18, L * 0.18, "X", 12, 0.02)
    if p.get("gun"):
        o = Vector((hl - L * 0.12, radius * 0.4, z + radius * 0.2))
        sockets["Gun_0"], sockets["Muzzle_0"] = o, o + Vector((L * 0.1, 0, 0))
        kit.cylinder("Bordkanone", o + Vector((L * 0.05, 0, 0)), 0.05, L * 0.1, "X", 10, 0.0)
    if "Exhaust" not in sockets:
        sockets["Exhaust"] = Vector((-hl, 0, z))
    for i in range(p.get("seats", 1)):
        sockets["Seat_{}".format(i)] = Vector((hl - L * 0.2 - (i // 2) * 0.8, (i % 2 - 0.5) * radius if i else 0.0, z))
    return sockets, []


SHIP = dict(family="warship")
STYLES = {
    "DA_Vehicle_Corvette": dict(family="warship", stations=2, seats=3, super_from=0.28, super_to=0.62),
    # Reale Fregatte F125 (Masse ungeprueft): langer geschlossener Aufbau, grosser Hangar - gattungstypisch gestaltet
    "DA_Vehicle_DEU_F125": dict(family="warship", stations=3, seats=3, super_from=0.2, super_to=0.66),
    "DA_Vehicle_Frigate": dict(family="warship", stations=3, seats=3),
    "DA_Vehicle_Destroyer": dict(family="warship", stations=3, seats=3, super_to=0.6),
    "DA_Vehicle_Cruiser": dict(family="warship", stations=2, seats=3, super_from=0.22, super_to=0.6),
    "DA_Vehicle_VeteranBattleship": dict(family="warship", stations=3, seats=3, battleship=True, hangar=False,
                                         super_from=0.32, super_to=0.6),
    "DA_Vehicle_LightCarrier": dict(family="carrier", seats=2, ramp=True),
    "DA_Vehicle_HelicopterCarrier": dict(family="carrier", seats=2),
    "DA_Vehicle_DroneCarrier": dict(family="carrier", seats=2, drones=True),
    "DA_Vehicle_LandingShip": dict(family="aux", kind="landing", seats=22),
    "DA_Vehicle_HospitalShip": dict(family="aux", kind="hospital", seats=2),
    "DA_Vehicle_SupplyShip": dict(family="aux", kind="supply", seats=2),
    "DA_Vehicle_RepairShip": dict(family="aux", kind="repair", seats=2),
    "DA_Vehicle_SalvageShip": dict(family="aux", kind="salvage", seats=2),
    "DA_Vehicle_ReconShip": dict(family="aux", kind="recon", seats=2),
    "DA_Vehicle_MineHunter": dict(family="aux", kind="minehunter", seats=2),
    "DA_Vehicle_Minelayer": dict(family="aux", kind="minelayer", seats=2),
    "DA_Vehicle_PatrolBoat": dict(family="boat", kind="patrol", seats=10),
    "DA_Vehicle_AssaultBoat": dict(family="boat", kind="assault", seats=11),
    "DA_Vehicle_Inflatable": dict(family="boat", kind="inflatable", seats=7),
    "DA_Vehicle_LandingCraft": dict(family="boat", kind="landingcraft", seats=22),
    "DA_Vehicle_Submarine": dict(family="sub", seats=3),
    "DA_Vehicle_Fighter": dict(family="plane", kind="jet", engines="jet_internal", wing_pos="mid", sweep=4.5, root_chord=6.5,
                               tip_chord=1.4, twin_fin=True, gun=True, wing_x=0.0, radius=0.9, seats=1),
    "DA_Vehicle_CAS": dict(family="plane", kind="jet", engines="jet_pods", n_engines=2, wing_pos="low", sweep=0.5, root_chord=3.2,
                           tip_chord=1.8, gun=True, pods=2, radius=0.95, seats=1),
    "DA_Vehicle_TacticalBomber": dict(family="plane", kind="jet", engines="jet_internal", wing_pos="high", sweep=5.0,
                                      root_chord=6.0, tip_chord=1.6, pods=2, radius=1.1, seats=1),
    "DA_Vehicle_Bomber": dict(family="plane", kind="jet", engines="jet_pods", n_engines=4, wing_pos="low", sweep=10.0,
                              root_chord=9.0, tip_chord=2.5, radius=1.8, seats=1),
    "DA_Vehicle_StrategicBomber": dict(family="plane", kind="jet", engines="jet_pods", n_engines=4, wing_pos="low", sweep=16.0,
                                       root_chord=12.0, tip_chord=3.0, radius=2.4, seats=1),
    "DA_Vehicle_TransportPlane": dict(family="plane", kind="cargo", engines="prop", n_engines=4, wing_pos="high", sweep=1.0,
                                      root_chord=5.0, tip_chord=2.5, radius=2.6, tail_up=0.9, seats=62),
    "DA_Vehicle_Tanker": dict(family="plane", kind="cargo", engines="jet_pods", n_engines=4, wing_pos="low", sweep=9.0,
                              root_chord=8.0, tip_chord=2.2, radius=2.2, refuel=True, seats=1),
    "DA_Vehicle_AEW": dict(family="plane", kind="cargo", engines="jet_pods", n_engines=4, wing_pos="low", sweep=9.0,
                           root_chord=8.0, tip_chord=2.2, radius=2.2, rotodome=True, seats=1),
    "DA_Vehicle_AirborneCommand": dict(family="plane", kind="cargo", engines="jet_pods", n_engines=4, wing_pos="low",
                                       sweep=9.0, root_chord=8.0, tip_chord=2.2, radius=2.2, antennas=True, seats=1),
    "DA_Vehicle_MaritimePatrol": dict(family="plane", kind="cargo", engines="prop", n_engines=4, wing_pos="low", sweep=1.0,
                                      root_chord=4.5, tip_chord=2.0, radius=1.9, antennas=True, seats=1),
    "DA_Vehicle_ReconPlane": dict(family="plane", kind="jet", engines="prop", n_engines=2, wing_pos="high", sweep=0.5,
                                  root_chord=2.6, tip_chord=1.3, radius=0.9, seats=1),
    "DA_Vehicle_CombatUAV": dict(family="plane", kind="uav", engines="pusher", wing_pos="mid", sweep=0.3, root_chord=1.4,
                                 tip_chord=0.6, canopy=False, radius=0.45, pods=1, seats=0),
    "DA_Vehicle_ReconUAV": dict(family="plane", kind="uav", engines="pusher", wing_pos="high", sweep=0.2, root_chord=0.9,
                                tip_chord=0.4, canopy=False, radius=0.28, seats=0),
    "DA_Vehicle_LoiteringMunition": dict(family="plane", kind="uav", engines="pusher", wing_pos="mid", sweep=0.05,
                                         root_chord=0.25, tip_chord=0.15, canopy=False, radius=0.08, htail=0.4, seats=0),
    "DA_Vehicle_SmallUAV": dict(family="plane", kind="quad", seats=0),
    "DA_Vehicle_FPV": dict(family="plane", kind="quad", seats=0),
}


def build(mid):
    p = STYLES[mid]
    kit = mk.start(mid.replace("DA_Vehicle_", ""))
    L, W, H = bv.dims(mid)
    fam = p["family"]
    if fam == "warship":
        sockets, pivots = warship(kit, mid, p)
    elif fam == "carrier":
        sockets, pivots = carrier(kit, mid, p)
    elif fam == "aux":
        sockets, pivots = aux_ship(kit, mid, p)
    elif fam == "boat":
        sockets, pivots = small_boat(kit, mid, p)
    elif fam == "sub":
        sockets, pivots = submarine(kit, mid, p)
    else:
        # Zwei Durchgaenge: erst messen, wie tief Triebwerke und Aussenlasten unter den Rumpf ragen, dann um diese
        # Tiefe angehoben bauen (Ursprung am Boden, Seitenleitwerk weiter bis zur Sollhoehe)
        plane(kit, mid, p)
        low = min(min((ob.matrix_world @ Vector(c)).z for c in ob.bound_box) for ob in kit.objects)
        kit = mk.start(mid.replace("DA_Vehicle_", ""))
        sockets, pivots = plane(kit, mid, p, lift=-low)
    mk.finish(kit, mid, sockets, pivots, mk.arg("--bake", 2048), mk.arg("--samples", 12), not mk.flag("--no-preview"),
              mid.replace("DA_Vehicle_", ""), preview_target=(0, 0, H * 0.4), preview_distance=max(L * 1.4, W * 1.0, 3.0))


def main():
    only = mk.arg("--only", "")
    for mid in ([only] if only else list(STYLES)):
        build(mid)


if __name__ == "__main__":
    main()
