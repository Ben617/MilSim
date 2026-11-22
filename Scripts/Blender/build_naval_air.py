"""Kapitel FM: Schiffe, Boote und Flugzeuge (allgemeine Vorlagen) aus dem Teilebaukasten.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_naval_air.py -- [--only DA_Vehicle_Frigate] [--bake 2048] [--no-preview]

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


class Deck:
    """Deckkante des Rumpfs: halbe Breite und Deckhoehe an der Stelle x (lineare Zwischenwerte der Spanten)."""

    def __init__(self, secs):
        self.secs = [(x, hw * flare, zd) for (x, hw, zk, zd, flare) in secs]

    def at(self, x):
        pts = self.secs
        if x <= pts[0][0]:
            return pts[0][1], pts[0][2]
        for (x0, h0, z0), (x1, h1, z1) in zip(pts[:-1], pts[1:]):
            if x <= x1:
                t = (x - x0) / max(x1 - x0, 1e-6)
                return h0 + (h1 - h0) * t, z0 + (z1 - z0) * t
        return pts[-1][1], pts[-1][2]


def ship_hull(kit, L, W, deck, bow_rise=0.25, transom=0.85, keel_rise=0.15, beam_at=0.45):
    """Rumpf aus 11 Spanten (feiner Bugverlauf, Spiegelheck) mit Scheuerleiste und Schanzkleid am Bug. Liefert die
    Deckkante (Deck) fuer Reling und Ausstattung."""
    hl, hw = L / 2, W / 2
    secs = []
    for t, beam, keel, sheer in ((0.0, transom, keel_rise, 0.0), (0.03, 0.92, 0.07, 0.0), (0.08, 0.97, 0.02, 0.0),
                                 (beam_at, 1.0, 0.0, 0.0), (0.62, 0.99, 0.0, 0.015), (0.72, 0.94, 0.0, 0.035),
                                 (0.80, 0.84, 0.02, 0.06), (0.87, 0.68, 0.06, 0.09), (0.93, 0.47, 0.15, 0.13),
                                 (0.97, 0.25, 0.3, 0.17), (1.0, 0.03, 0.55, bow_rise)):
        x = -hl + L * t
        secs.append((x, hw * beam, deck * keel, deck * (1 + sheer), 1.0 if t < 0.75 else 1.0 + (t - 0.75) * 0.32))
    hull_loft(kit, "Rumpf", secs)
    edge = Deck(secs)
    # Scheuerleiste knapp unter der Deckkante, je Seite in Abschnitten entlang der Kante
    for s in S:
        for a, b in zip(secs[1:-2], secs[2:-1]):
            (h0, z0), (h1, z1) = edge.at(a[0]), edge.at(b[0])
            kit.hull("Scheuerleiste", [(a[0], s * (h0 + 0.03), z0 - 0.35), (a[0], s * (h0 - 0.05), z0 - 0.35),
                                       (a[0], s * (h0 + 0.03), z0 - 0.15), (a[0], s * (h0 - 0.05), z0 - 0.15),
                                       (b[0], s * (h1 + 0.03), z1 - 0.35), (b[0], s * (h1 - 0.05), z1 - 0.35),
                                       (b[0], s * (h1 + 0.03), z1 - 0.15), (b[0], s * (h1 - 0.05), z1 - 0.15)], 0.0, 1)
    return edge


# ================================================================== Schiffsausstattung

def railing(kit, edge, x0, x1, step=2.0, height=1.0, inset=0.12, rail_every=3):
    """Reling auf beiden Seiten der Deckkante: Stuetzen alle step m, zwei Handlaeufe (Abschnitte ueber rail_every Stuetzen)."""
    n = max(int((x1 - x0) / step), 1)
    xs = [x0 + (x1 - x0) * k / n for k in range(n + 1)]
    for s in S:
        pts = []
        for x in xs:
            h, z = edge.at(x)
            y = s * max(h - inset, 0.1)
            pts.append((x, y, z))
            kit.box("Relingstuetze", (x, y, z + height * 0.5), (0.05, 0.05, height), 0.0)
        for k in range(0, len(pts) - 1, rail_every):
            a, b = pts[k], pts[min(k + rail_every, len(pts) - 1)]
            for f in (0.5, 1.0):
                kit.hull("Handlauf", [(p[0], p[1] + dy, p[2] + height * f + dz) for p in (a, b)
                                      for dy in (-0.025, 0.025) for dz in (-0.025, 0.025)], 0.0, 1)


def bollards(kit, edge, xs, inset=0.9):
    """Doppelpoller an Deck (Festmacher)."""
    for x in xs:
        h, z = edge.at(x)
        for s in S:
            for dx in (-0.35, 0.35):
                kit.cylinder("Poller", (x + dx, s * (h - inset), z + 0.3), 0.14, 0.6, "Z", 12, 0.02)
            kit.box("Pollerplatte", (x, s * (h - inset), z + 0.02), (1.2, 0.5, 0.04), 0.0)


def windlass(kit, edge, x, chain_to):
    """Ankerspill auf dem Vorschiff: zwei Spillkoepfe, Ketten bis zur Kluese an der Bordwand."""
    h, z = edge.at(x)
    for s in S:
        y = s * min(1.2, h * 0.3)
        kit.cylinder("Spillkopf", (x, y, z + 0.45), 0.45, 0.6, "Z", 16, 0.03, radius2=0.35)
        kit.box("Spillsockel", (x, y, z + 0.1), (1.2, 1.0, 0.2), 0.02)
        hx, zx = edge.at(chain_to)
        kit.hull("Ankerkette", [(x, y + dy, z + 0.12 + dz) for dy in (-0.12, 0.12) for dz in (0, 0.1)]
                 + [(chain_to, s * (hx - 0.5) + dy, zx + 0.12 + dz) for dy in (-0.12, 0.12) for dz in (0, 0.1)], 0.0, 1)
        kit.cylinder("Klueseplatte", (chain_to, s * (hx - 0.3), zx + 0.08), 0.4, 0.12, "Z", 14, 0.0)


def window_row(kit, x0, x1, half, z, h=0.7, n=None, slope_inset=0.0):
    """Fensterreihe auf beiden Seitenwaenden eines Aufbaus (Glas)."""
    n = n or max(int((x1 - x0) / 2.2), 1)
    w = min(1.1, (x1 - x0) / n * 0.6)
    for s in S:
        for k in range(n):
            x = x0 + (x1 - x0) * (k + 0.5) / n
            kit.box("Fenster", (x, s * (half - slope_inset + 0.01), z), (w, 0.04, h), 0.0, mat=mk.GLASS)


def doors(kit, xs, half, z0, slope_inset=0.0):
    for s in S:
        for x in xs:
            kit.box("Schott", (x, s * (half - slope_inset + 0.02), z0 + 1.0), (0.9, 0.05, 1.9), 0.01)


def liferafts(kit, x0, x1, half, z, n):
    """Rettungsinsel-Behaelter auf Gestellen an der Aufbauseite."""
    for s in S:
        for k in range(n):
            x = x0 + (x1 - x0) * (k + 0.5) / n
            kit.cylinder("Rettungsinsel", (x, s * (half + 0.45), z + 0.45), 0.38, 1.4, "X", 14, 0.08)
            kit.box("Inselgestell", (x, s * (half + 0.3), z + 0.08), (1.6, 0.8, 0.16), 0.0)


def ciws(kit, pos):
    """Nahbereichsabwehr: Sockel, Kuppel, kurzes Rohrbuendel."""
    p = Vector(pos)
    kit.cylinder("NBSockel", p + Vector((0, 0, 0.4)), 0.9, 0.8, "Z", 18, 0.03)
    kit.cylinder("NBKuppel", p + Vector((0, 0, 1.6)), 0.8, 1.6, "Z", 18, 0.25, radius2=0.55)
    kit.cylinder("NBRohr", p + Vector((1.1, 0, 1.2)), 0.12, 1.4, "X", 10, 0.0)


def ram_launcher(kit, pos):
    """Flugkoerper-Nahbereichsstarter (Kastenstarter auf Sockel)."""
    p = Vector(pos)
    kit.cylinder("RAMSockel", p + Vector((0, 0, 0.4)), 0.7, 0.8, "Z", 16, 0.03)
    kit.box("RAMStarter", p + Vector((0.2, 0, 1.45)), (2.2, 1.1, 1.1), 0.05, rot=mk.rot("Y", -15))


def vls(kit, center, rows, cols, cell=0.9):
    """Senkrechtstartanlage: Feld aus Zellendeckeln, leicht ueber Deck."""
    c = Vector(center)
    kit.box("VLSRahmen", c + Vector((0, 0, 0.06)), (rows * cell + 0.3, cols * cell + 0.3, 0.12), 0.01)
    for i in range(rows):
        for j in range(cols):
            kit.box("VLSDeckel", c + Vector(((i - (rows - 1) / 2) * cell, (j - (cols - 1) / 2) * cell, 0.15)),
                    (cell * 0.84, cell * 0.84, 0.06), 0.0)


def dome(kit, name, center, r, n=10):
    """Kuppel (Halbkugel) als konvexe Huelle."""
    c = Vector(center)
    pts = [c + Vector((r * math.cos(a) * math.cos(e), r * math.sin(a) * math.cos(e), r * math.sin(e)))
           for a in [2 * math.pi * k / n for k in range(n)] for e in (0.0, 0.5, 1.0)]
    pts.append(c + Vector((0, 0, r)))
    kit.hull(name, pts, 0.0, 1)


def radar_mast(kit, x, z0, z1, half):
    """Moderner geschlossener Mast: Pyramidenstumpf mit vier flachen Radarpaneelen, darauf Antennenstock."""
    top = z0 + (z1 - z0) * 0.62
    kit.hull("Mastblock", [(x + dx * f, s * half * f, z) for dx in (-half, half) for s in S
                           for (f, z) in ((1.0, z0), (0.62, top))], 0.05, 2)
    mid = z0 + (z1 - z0) * 0.42
    for k, (nx, ny) in enumerate(((1, 0), (-1, 0), (0, 1), (0, -1))):
        f = 0.82
        off = half * f + 0.06
        size = (0.12, half * 0.9, half * 0.9) if nx else (half * 0.9, 0.12, half * 0.9)
        kit.box("Radarpaneel", (x + nx * off, ny * off, mid), size, 0.02)
    kit.cylinder("Antennenstock", (x, 0, (top + z1) * 0.5), 0.25, z1 - top, "Z", 10, 0.0, radius2=0.08)
    for k, f in enumerate((0.3, 0.6)):
        kit.box("Antennenrah", (x, 0, top + (z1 - top) * f), (0.15, half * (1.6 - 0.5 * k), 0.12), 0.0)


def heli_deck(kit, x, z, r):
    """Landedeck-Markierung: Kreis aus Segmenten, Mittellinie, Aufsetzmarke."""
    for k in range(20):
        a = 2 * math.pi * k / 20
        kit.box("Landekreis", (x + r * math.cos(a), r * math.sin(a), z + 0.02), (0.35, r * 0.3, 0.03), 0.0,
                rot=mk.rot("Z", math.degrees(a)))
    kit.box("Landelinie", (x, 0, z + 0.02), (r * 2.4, 0.3, 0.03), 0.0)


def hangar_door(kit, x, half, z0, z1):
    """Rolltor an der Hangarrueckwand mit Querrippen."""
    kit.box("Hangartor", (x - 0.03, 0, (z0 + z1) * 0.5), (0.06, half * 1.5, (z1 - z0) * 0.9), 0.0)
    n = max(int((z1 - z0) / 0.6), 2)
    for k in range(1, n):
        kit.box("Torrippe", (x - 0.08, 0, z0 + (z1 - z0) * 0.9 * k / n + (z1 - z0) * 0.05), (0.05, half * 1.5, 0.06), 0.0)


def bridge_wings(kit, x, half, z, reach):
    """Brueckennocken: Plattformen seitlich der Bruecke mit Schanzkleid."""
    for s in S:
        kit.box("Nock", (x, s * (half + reach * 0.5), z), (1.6, reach, 0.15), 0.01)
        kit.box("Nockwand", (x, s * (half + reach - 0.05), z + 0.55), (1.6, 0.06, 1.0), 0.0)


def whip_antennas(kit, pts, h):
    for p in pts:
        kit.cylinder("Stabantenne", (p[0], p[1], p[2] + h * 0.5), 0.05, h, "Z", 6, 0.0, radius2=0.02)


def funnel_top(kit, x0, x1, half, z):
    """Schornsteinkappe mit Abgasrohren."""
    kit.box("Kappe", ((x0 + x1) * 0.5, 0, z + 0.1), (x1 - x0 + 0.3, half * 2 + 0.3, 0.2), 0.02)
    for k in range(2):
        kit.cylinder("Abgasrohr", (x0 + (x1 - x0) * (0.3 + 0.4 * k), 0, z + 0.6), min(0.6, half * 0.5), 1.0, "Z", 14, 0.0)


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


def hatches(kit, x0, x1, half, z, length=9.0):
    """Lukendeckel auf freiem Deck: Suellrand und Deckel mit Rippen."""
    n = max(int((x1 - x0) / (length + 2.0)), 1)
    step = (x1 - x0) / n
    for k in range(n):
        cx = x0 + step * (k + 0.5)
        kit.box("Lukensuell", (cx, 0, z + 0.45), (step - 2.0, half * 2, 0.9), 0.03)
        kit.box("Lukendeckel", (cx, 0, z + 1.0), (step - 1.6, half * 2 + 0.3, 0.2), 0.03)
        for j in range(4):
            kit.box("Deckelrippe", (cx - (step - 2.0) * 0.375 + j * (step - 2.0) * 0.25, 0, z + 1.15), (0.15, half * 2 + 0.2, 0.12), 0.0)


def deck_walkways(kit, edge, x0, x1, hw):
    """Laufwege entlang beider Decksseiten (helle Streifen leicht ueber dem Deck) - machen das Deck lesbar."""
    n = max(int((x1 - x0) / 12.0), 1)
    for k in range(n):
        a, b = x0 + (x1 - x0) * k / n, x0 + (x1 - x0) * (k + 1) / n
        (h, z) = edge.at((a + b) / 2)
        for sd in S:
            kit.box("Laufweg", ((a + b) / 2, sd * (h - 1.4), z + 0.03), (b - a - 0.4, 1.0, 0.06), 0.0)


def ras_gantry(kit, x, half, z, h, max_half=99.0):
    """Uebergabeportal (Versorgung in See): zwei Pfosten, Quertraeger, Ausleger je Seite."""
    for sd in S:
        kit.box("RASPfosten", (x, sd * half, z + h / 2), (0.6, 0.6, h), 0.02)
        reach = max(0.5, min(3.0, max_half - half))
        kit.box("RASAusleger", (x, sd * (half + reach / 2), z + h - 0.6), (0.4, reach, 0.4), 0.0)
    kit.box("RASTraeger", (x, 0, z + h), (0.6, half * 2 + 0.6, 0.6), 0.02)


def a_frame(kit, x, half, z, h):
    """Heckportal (Bergungsschiff)."""
    for sd in S:
        kit.box("APortalbein", (x, sd * half, z + h / 2), (0.7, 0.7, h), 0.02, rot=mk.rot("Y", -12))
    kit.box("APortaltraeger", (x - h * 0.2, 0, z + h), (0.8, half * 2 + 0.7, 0.8), 0.02)


def crane(kit, x, y, z, length):
    kit.cylinder("Kransaeule", (x, y, z + 3), 0.6, 6, "Z", 16, 0.02)
    kit.box("Kranausleger", (x - length * 0.4, y, z + 6.5), (length, 0.5, 0.5), 0.02, rot=mk.rot("Y", -12))


# ================================================================== Schiffstypen

def warship(kit, mid, p):
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    deck = H * p.get("deck", 0.36)
    edge = ship_hull(kit, L, W, deck)
    sockets = {}
    pivots = []
    # Aufbau: Bruecke vorn, Hangar hinten, dazwischen Schornstein
    sx0, sx1 = -hl + L * p.get("super_from", 0.25), -hl + L * p.get("super_to", 0.62)
    h1, h2 = H * 0.17, H * 0.27
    block(kit, "Aufbau", sx0, sx1, hw * 0.7, deck, deck + h1, 0.25)
    block(kit, "Bruecke", sx1 - L * 0.12, sx1, hw * 0.62, deck + h1, deck + h2, 0.35, windows=True)
    window_row(kit, sx1 - L * 0.11, sx1 - L * 0.02, hw * 0.62, deck + h2 - (h2 - h1) * 0.3, 0.6, slope_inset=0.35 * 0.3 * (h2 - h1) * 0.7)
    window_row(kit, sx0 + L * 0.03, sx1 - L * 0.02, hw * 0.7, deck + h1 * 0.55, 0.45, slope_inset=0.25 * 0.3 * h1 * 0.55)
    doors(kit, (sx0 + L * 0.02, sx1 - L * 0.04), hw * 0.7, deck, slope_inset=0.07)
    bridge_wings(kit, sx1 - L * 0.04, hw * 0.55, deck + h1 + 0.1, min(hw * 0.35, 3.0))
    fx = sx0 + L * 0.12
    kit.hull("Schornstein", [(fx + dx, s * hw * 0.25, z) for dx in (0, L * 0.06) for s in S
                            for z in (deck + h1, deck + H * 0.33)], 0.04, 2)
    funnel_top(kit, fx, fx + L * 0.06, hw * 0.25, deck + H * 0.33)
    mx = sx1 - L * 0.08
    if p.get("modern_mast", L < 200 and not p.get("battleship")):
        radar_mast(kit, mx, deck + h2, H - 0.1, min(hw * 0.32, 3.2))
    else:
        mast(kit, mx, deck + h2, H - 0.1, W * 0.5)
    dome(kit, "Satkuppel", (fx + L * 0.03, hw * 0.45, deck + h1), min(1.2, hw * 0.12))
    dome(kit, "Satkuppel", (fx + L * 0.03, -hw * 0.45, deck + h1), min(1.2, hw * 0.12))
    whip_antennas(kit, [(sx0 + L * 0.02, s * hw * 0.55, deck + h1) for s in S], min(6.0, H - deck - h1 - 0.2))
    liferafts(kit, sx0 + L * 0.06, sx0 + L * 0.06 + min(L * 0.12, 14.0), hw * 0.7, deck, 4 if L > 100 else 2)
    if p.get("hangar", True):
        block(kit, "Hangar", -hl + L * 0.12, sx0, hw * 0.75, deck, deck + H * 0.13, 0.05)
        hangar_door(kit, -hl + L * 0.12, hw * 0.75 * 0.85, deck, deck + H * 0.13)
        heli_deck(kit, -hl + L * 0.065, deck, min(hw * 0.75, L * 0.05))
        ciws(kit, (-hl + L * 0.12 + L * 0.03, 0, deck + H * 0.13))
    # Vorschiff: Senkrechtstartanlage zwischen Geschuetz und Bruecke, Ankerspill, Poller
    if not p.get("battleship"):
        vx = (hl - L * 0.2 + sx1) * 0.5
        vh, _ = edge.at(vx)
        cols = max(min(int(vh * 1.2 / 0.9), 8), 2)
        vls(kit, (vx, 0, deck), max(int(L * 0.06 / 0.9), 2), cols)
        ram_launcher(kit, (sx1 - L * 0.02, 0, deck + h2))
    windlass(kit, edge, hl - L * 0.1, hl - L * 0.06)
    bollards(kit, edge, (hl - L * 0.14, -hl + L * 0.04, (sx0 + sx1) * 0.5))
    railing(kit, edge, -hl + 0.5, hl - L * 0.035, step=2.0 if L > 60 else 1.5)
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
    # Ausstattung: Beiboote in Davits, Anker in der Klüse
    for s in S:
        bx = sx0 + L * 0.2
        kit.cylinder("Beiboot", (bx, s * hw * 0.8, deck + H * 0.08), 0.8, min(L * 0.06, 9.0), "X", 12, 0.3)
        for dx in (-0.35, 0.35):
            kit.box("Davit", (bx + dx * min(L * 0.06, 9.0), s * hw * 0.78, deck + H * 0.08 + 0.6), (0.15, 0.15, 1.3), 0.0)
    ah, az = edge.at(hl - L * 0.06)
    for s in S:
        kit.box("Anker", (hl - L * 0.06, s * (ah + 0.02), az - 0.9), (0.6, 0.1, 1.0), 0.0)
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
    edge = ship_hull(kit, L * 0.97, W * 0.72, deck * 0.92, bow_rise=0.1)
    # Flugdeck ueber den ganzen Rumpf, an Steuerbord ueberstehend (Insel rechts)
    kit.hull("Flugdeck", [(x, s * hw * f, z) for (x, f) in ((-hl, 0.75), (hl * 0.86, 0.75), (hl, 0.35), (hl * 0.3, 1.0), (-hl * 0.6, 1.0))
                          for s in S for z in (deck * 0.92, deck)], 0.05, 2)
    # Mittellinie gestrichelt, Landepunkte, Randlinien
    for k in range(10):     # K7-1: vorher 18 Striche ueber 1,8 Schiffslaengen - die Haelfte schwebte vor dem Bug
        kit.box("Mittellinie", (-hl * 0.85 + k * hl * 0.19, 0, deck + 0.02), (L * 0.05, 0.4, 0.04), 0.0)
    for k in range(5):
        kit.box("Landepunkt", (-hl * 0.6 + k * L * 0.2, hw * 0.1, deck + 0.02), (3.0, 3.0, 0.04), 0.0)
    for s in S:
        kit.box("Randlinie", (-hl * 0.1, s * hw * 0.68, deck + 0.02), (L * 0.8, 0.3, 0.04), 0.0)
    for k in range(3):
        kit.box("Aufzug", (-hl * 0.4 + k * hl * 0.45, hw * 0.55, deck + 0.02), (12, 10, 0.05), 0.0)
    ix = -hl * 0.1
    ih = H * 0.25
    block(kit, "Insel", ix - L * 0.08, ix + L * 0.08, hw * 0.13, deck, deck + ih, 0.05, windows=True)
    kit.box("InselOffset", (ix, -hw * 0.82, deck + H * 0.12), (L * 0.16, hw * 0.26, H * 0.24), 0.03)
    for k in range(3):
        for s2 in (-1,):
            kit.box("Inselfenster", (ix, -hw * 0.82 + s2 * hw * 0.13 - 0.01, deck + H * 0.05 + k * H * 0.06),
                    (L * 0.13, 0.04, 0.6), 0.0, mat=mk.GLASS)
    for k in range(3):
        kit.box("Inselfenster", (ix + L * 0.08 + 0.01, -hw * 0.82, deck + H * 0.05 + k * H * 0.06), (0.04, hw * 0.2, 0.6), 0.0,
                mat=mk.GLASS)
    radar_mast(kit, ix, deck + ih, H - 0.1, min(hw * 0.12, 3.0))
    dome(kit, "Satkuppel", (ix - L * 0.05, -hw * 0.82, deck + H * 0.24), 1.2)
    # Nahbereichsabwehr an den Ecken, Rettungsinseln unter der Flugdeckkante
    for (x, y) in ((hl * 0.8, hw * 0.6), (-hl * 0.9, -hw * 0.6), (-hl * 0.9, hw * 0.6)):
        ciws(kit, (x, y, deck))
    for s in S:
        for k in range(8):
            x = -hl * 0.5 + k * L * 0.08
            kit.cylinder("Rettungsinsel", (x, s * hw * 0.74, deck * 0.8), 0.38, 1.4, "X", 14, 0.08)
    # Abgestellte Hubschrauber am Rand (Rumpf, Heckausleger, Rotorkreuz)
    for k in range(4):
        x = hl * 0.55 - k * L * 0.06
        y = -hw * 0.45
        kit.box("HeliRumpf", (x, y, deck + 1.4), (8.0, 2.2, 2.4), 0.3)
        kit.box("HeliHeck", (x - 7.0, y, deck + 2.0), (7.0, 0.5, 0.6), 0.1)
        kit.box("HeliRotor", (x, y, deck + 2.8), (0.4, 7.0, 0.08), 0.0, rot=mk.rot("Z", 30))
        kit.box("HeliRotor", (x, y, deck + 2.8), (0.4, 7.0, 0.08), 0.0, rot=mk.rot("Z", -60))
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
    edge = ship_hull(kit, L, W, deck, bow_rise=0.18)
    # Aufbau achtern (Handelsschiffsbauart), Schornstein, Mast
    sx0, sx1 = -hl + L * 0.05, -hl + L * 0.28
    ah = H * 0.25
    block(kit, "Aufbau", sx0, sx1, hw * 0.85, deck, deck + ah, 0.1, windows=True)
    for k in range(3):
        window_row(kit, sx0 + L * 0.02, sx1 - L * 0.02, hw * 0.85, deck + ah * (0.22 + 0.27 * k), 0.55,
                   slope_inset=0.1 * 0.3 * ah * (0.22 + 0.27 * k))
    doors(kit, (sx1 - L * 0.03,), hw * 0.85, deck, slope_inset=0.03)
    bridge_wings(kit, sx1 - L * 0.02, hw * 0.85 - 0.1 * 0.3 * ah, deck + ah - 1.2, min(hw * 0.13, 1.8))
    fx = sx0 + L * 0.03
    kit.hull("Schornstein", [(fx + dx, s * hw * 0.25, z) for dx in (0, L * 0.05) for s in S
                            for z in (deck + ah, deck + H * 0.36)], 0.04, 2)
    funnel_top(kit, fx, fx + L * 0.05, hw * 0.25, deck + H * 0.36)
    mast(kit, sx1 - L * 0.04, deck + ah, H - 0.1, W * 0.4)
    whip_antennas(kit, [(sx1 - L * 0.08, s * hw * 0.6, deck + ah) for s in S], min(5.0, H - deck - ah - 0.2))
    liferafts(kit, sx0 + L * 0.03, sx1 - L * 0.03, hw * 0.85 - 0.1 * 0.3 * ah, deck + H * 0.08, 3)
    windlass(kit, edge, hl - L * 0.08, hl - L * 0.05)
    bollards(kit, edge, (hl - L * 0.12, -hl + L * 0.03, 0.0))
    railing(kit, edge, -hl + 0.5, hl - L * 0.035, step=2.0 if L > 60 else 1.5)
    kind = p.get("kind", "supply")
    if kind in ("supply", "salvage", "repair"):
        # Ladung in getrennten Buchten mit Gang dazwischen, davor Lukendeckel; Versorger mit Uebergabeportalen
        bays = 3 if kind == "supply" else 2
        x0, x1 = sx1 + 3.0, hl - L * 0.16
        bay = (x1 - x0) / bays
        for k in range(bays):
            bx0 = x0 + k * bay
            if kind == "supply" or k == 0:
                containers(kit, bx0 + 1.5, bx0 + bay - 2.5, hw * 0.62, deck, rows=max(int(W * 0.55 // 2.6), 1), tiers=1)
            else:
                hatches(kit, bx0 + 1.5, bx0 + bay - 2.5, hw * 0.55, deck)
            if kind == "supply":
                ras_gantry(kit, bx0 + bay - 1.0, hw * 0.75, deck, H * 0.22, max_half=edge.at(bx0 + bay - 1.0)[0] - 0.2)
        for k in range(2 if kind != "supply" else 1):
            crane(kit, sx1 + L * (0.12 + 0.25 * k), (-1) ** k * hw * 0.6, deck, W * 0.7)
        deck_walkways(kit, edge, sx1 + 1.0, hl - L * 0.12, hw)
        if kind == "salvage":
            a_frame(kit, -hl + 1.5, hw * 0.7, deck, H * 0.2)
    elif kind == "hospital":
        # Aufbau gestuft und kuerzer, Vorschiff frei mit Luken, Hubschrauberdeck vorn
        hx1 = sx1 + L * 0.3
        block(kit, "Krankenstation", sx1, hx1, hw * 0.8, deck, deck + H * 0.11, 0.05)
        block(kit, "Krankenstation2", sx1 + L * 0.02, hx1 - L * 0.04, hw * 0.62, deck + H * 0.11, deck + H * 0.19, 0.1, windows=True)
        window_row(kit, sx1 + L * 0.02, hx1 - L * 0.02, hw * 0.8, deck + H * 0.06, 0.6, slope_inset=0.05 * 0.3 * H * 0.06)
        for sd in S:
            kit.box("Rotkreuzfeld", ((sx1 + hx1) / 2, sd * (hw * 0.8 + 0.02), deck + H * 0.055), (8.0, 0.04, 6.0), 0.0)
        hatches(kit, hx1 + 3.0, hl - L * 0.22, hw * 0.5, deck)
        deck_walkways(kit, edge, sx1 + 1.0, hl - L * 0.2, hw)
        kit.box("Hubschrauberdeck", (hl - L * 0.12, 0, deck + 0.05), (L * 0.14, W * 0.8, 0.1), 0.0)
        heli_deck(kit, hl - L * 0.12, deck + 0.1, min(W * 0.35, L * 0.06))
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
            for s in S:
                kit.box("Seitenfenster", (0.0, s * (hw * 0.7 - 0.4 * 0.3 * (H - 0.2 - deck) * 0.5 + 0.01), deck + (H - 0.2 - deck) * 0.6),
                        (L * 0.25, 0.03, 0.3), 0.0, mat=mk.GLASS)
                kit.cylinder("Fender", (-hl + L * 0.5, s * (hw - 0.05), deck - 0.25), 0.12, 0.5, "Z", 10, 0.06)
                kit.box("Bootsreling", (hl - L * 0.12, s * (hw * 0.8), deck + 0.35), (L * 0.2, 0.03, 0.03), 0.0)
            kit.cylinder("Rettungsinsel", (-hl + L * 0.15, 0, deck + 0.25), 0.25, 0.8, "Y", 12, 0.05)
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
    """U-Boot (Spieltest 2026-11-13 neu): runder Druckkoerper mit stumpfem Bug und langem Heckkegel, stromlinienfoermiger
    Turm mittig-vorn mit Turmrudern, flaches Oberdeck, X-Ruder und siebenfluegelige Schraube. Der Turm ragt ueber die
    Wasserlinie (z_offset in models.csv), der Rumpfruecken knapp."""
    L, W, H = bv.dims(mid)
    hl, hw = L / 2, W / 2
    r = min(hw * 0.8, (H - 3.0) / 2)          # Druckkoerper; der Rest der Hoehe ist der Turm
    zc = r
    bow, stern = L * 0.11, L * 0.3
    xb, xs = hl - bow, -hl + stern
    kit.cylinder("Druckkoerper", ((xb + xs) / 2, 0, zc), r, xb - xs, "X", 32, 0.02)
    n = 5
    for k in range(n):                          # Bug als Halbellipse
        t0, t1 = k / n, (k + 1) / n
        r0 = r * math.sqrt(max(1 - t0 * t0, 0.0))
        r1 = max(r * math.sqrt(max(1 - t1 * t1, 0.0)), r * 0.14)
        kit.cylinder("Bug", (xb + bow * (t0 + t1) / 2, 0, zc), r0, bow * (t1 - t0), "X", 32, 0.0, radius2=r1)

    def stern_r(t):
        return r * (1 - 0.86 * t ** 1.4)
    n = 5
    for k in range(n):                          # Heck: gewoelbter Kegel bis zur Schraube
        t0, t1 = k / n, (k + 1) / n
        kit.cylinder("Heck", (xs - stern * (t0 + t1) / 2, 0, zc), stern_r(t1), stern * (t1 - t0), "X", 32, 0.0,
                     radius2=stern_r(t0))
    # Schraube: Nabe und sieben Fluegel, dahinter keine Ruder
    hub_x = -hl + 0.5
    kit.cylinder("Schraubennabe", (hub_x, 0, zc), r * 0.06, 1.0, "X", 16, 0.02, radius2=r * 0.14)
    for k in range(7):
        a = 360.0 * k / 7
        rr = mk.rot("X", a)
        d = r * 0.14 + r * 0.32
        kit.box("Schraubenfluegel", Vector((hub_x + 0.1, 0, zc)) + rr @ Vector((0, 0, d)), (0.5, 0.08, r * 0.62), 0.01,
                rot=rr @ mk.rot("Z", 25))
    # Kreuzruder vor der Schraube; die Tiefenruder reichen bis zur Breite des Modells
    fx = -hl + stern * 0.25
    rad = stern_r(0.75)
    for k in range(4):
        rr = mk.rot("X", 90 * k)
        span = (hw if k % 2 else min(hw, zc - 0.05)) - rad   # das untere Seitenruder endet am Kiel
        kit.box("XRuder", Vector((fx, 0, zc)) + rr @ Vector((0, 0, rad + span / 2 - 0.1)), (2.6, 0.18, span + 0.2), 0.03, rot=rr)
    # Oberdeck (flache Verkleidung auf dem Druckkoerper) mit Luken und Pollern
    kit.box("Oberdeck", ((xb + bow * 0.4 + xs - stern * 0.3) / 2, 0, 2 * r - 0.05), (xb + bow * 0.4 - xs + stern * 0.3, 1.8, 0.3), 0.04)
    for x in (xb - L * 0.05, -L * 0.18, xs + L * 0.02):
        kit.cylinder("Decksluke", (x, 0, 2 * r + 0.12), 0.4, 0.1, "Z", 16, 0.02)
    for x in (xb, xs + L * 0.05):
        for sd in S:
            kit.cylinder("Poller", (x, sd * 0.6, 2 * r + 0.2), 0.12, 0.25, "Z", 10, 0.0)
    # Turm: stromlinienfoermig (vorn rund, hinten schmal), etwas vor der Mitte
    tx0, tl = L * 0.2, L * 0.15
    zb, zt = 2 * r - 0.3, H - 1.35          # Ausfahrgeraete reichen bis H
    prof = ((0.0, 0.35), (0.06, 0.62), (0.18, 0.8), (0.55, 0.8), (0.85, 0.6), (1.0, 0.25))
    pts = []
    for (t, w) in prof:
        for sd in S:
            pts += [(tx0 - tl * t, sd * w, zb), (tx0 - tl * t, sd * w * 0.9, zt)]
    kit.hull("Turm", pts, 0.08, 3)
    for sd in S:                                # Turmruder
        kit.box("Turmruder", (tx0 - tl * 0.3, sd * (0.8 + 1.0), zt - 1.1), (1.6, 2.0, 0.14), 0.03)
    kit.box("Brueckenfenster", (tx0 - tl * 0.08, 0, zt - 0.25), (0.6, 1.1, 0.2), 0.0, mat=mk.GLASS)
    for (dx, rr_, h) in ((0.3, 0.12, 1.3), (0.45, 0.15, 1.1), (0.6, 0.1, 0.9), (0.75, 0.18, 0.8)):   # Periskop, Schnorchel, Antennen
        kit.cylinder("Ausfahrgeraet", (tx0 - tl * dx, 0, zt + h / 2), rr_, h, "Z", 10, 0.0)
    o = Vector((hl - 1.0, 0, zc))
    sockets = {"Gun_0": o, "Muzzle_0": o + Vector((1.2, 0, 0)), "Exhaust": Vector((tx0 - tl * 0.75, 0, zt + 0.9))}
    for i in range(p["seats"]):
        sockets["Seat_{}".format(i)] = Vector((L * 0.1 - i * 2.0, 0, zc))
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
    # Reale Fregatte F125 (Masse belegt, ND-M6): langer geschlossener Aufbau, grosser Hangar - gattungstypisch gestaltet
    "DA_Vehicle_DEU_F125": dict(family="warship", stations=3, seats=3, super_from=0.2, super_to=0.66),
    # Reale Korvette K130 (ND-M6): kurzer, hoher Aufbau mittschiffs mit Hangar fuer Drohnen - gattungstypisch gestaltet
    "DA_Vehicle_DEU_K130": dict(family="warship", stations=2, seats=3, super_from=0.3, super_to=0.66),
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
    # Reale Kampfflugzeuge der Luftwaffe (ND-M7): gattungstypisch frei gestaltet - Eurofighter Deltafluegel mit einem
    # Seitenleitwerk, Tornado Schulterdecker mit einem Seitenleitwerk und Aussenlasten
    "DA_Vehicle_DEU_Eurofighter": dict(family="plane", kind="jet", engines="jet_internal", wing_pos="mid", sweep=5.5, root_chord=7.0,
                                       tip_chord=1.0, twin_fin=False, gun=True, wing_x=-0.12, radius=0.85, seats=1),
    "DA_Vehicle_DEU_TornadoIDS": dict(family="plane", kind="jet", engines="jet_internal", wing_pos="high", sweep=4.0,
                                      root_chord=5.0, tip_chord=1.5, pods=2, gun=True, radius=1.05, seats=2),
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
