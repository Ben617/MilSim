"""Kapitel ND (Ausarbeitung 2026-11-21): Modelle der deutschen Fahrzeuge aus ND-M2 bis ND-M5.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles4.py -- [--only DA_Vehicle_DEU_Caracal] [--bake 2048] [--no-preview]

Fahrzeuge: Caracal, Mungo ESK, Wiesel 1 TOW, Skyranger 30 (Boxer), Boxer Sanitaet, Wolf, HX2 8x8 Versorgung/Tank/
Werkstatt, Bergepanzer 3 Bueffel, ABC-Spuerpanzer Fuchs.

Masse aus Data/Art/Vehicles/models.csv (Quellen dort). Zahl der Stationen und Sitze wie die Typvorlage, von der das
Fahrzeug in Data/Real erbt. Formen GATTUNGSTYPISCH und frei gestaltet - keine Herstellerzeichnungen, keine Hoheits-
oder Schutzzeichen; Einzelheiten sind erfunden (Grundsatz wie build_vehicles3.py).
"""

import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
from mathutils import Vector  # noqa: E402
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402
import build_generic as bg  # noqa: E402
import build_generic2 as bg2  # noqa: E402

S = (1, -1)

STYLES = {
    # Leichte Radfahrzeuge (Vorlage Jeep bzw. Fuehrungs-Lkw): offen bzw. geschlossen, MG-Ring
    "DA_Vehicle_DEU_Caracal": dict(family="light", wheel_r=0.42, axles=(1.45, -1.40), roof=1.50, hood=1.45, belt=1.05,
                                   open=True, weapon="mg", weapon_x=-0.9, seats=5, spare=True),
    "DA_Vehicle_DEU_Wolf": dict(family="light", wheel_r=0.38, axles=(1.25, -1.35), roof=1.95, hood=1.40, belt=1.00,
                                weapon="mg", weapon_x=-0.5, seats=5, windows=2, spare=True),
    # Mungo: kurzer Frontlenker mit Pritsche und Plane (Vorlage Lkw: 14 Sitze aus der Vorlage)
    "DA_Vehicle_DEU_Mungo": dict(family="truck", wheel_r=0.42, axles=(1.25, -1.20), body="cargo", cab=1.4, cab_h=2.2, seats=14),
    # HX2 8x8: vier Achsen, Aufbauten wie die Vorlagen
    "DA_Vehicle_DEU_HX2Vers": dict(family="truck", wheel_r=0.62, axles=(3.55, 2.10, -1.85, -3.30), body="container", cab=2.3,
                                   cab_h=3.25, seats=2),
    "DA_Vehicle_DEU_HX2Tank": dict(family="truck", wheel_r=0.62, axles=(3.55, 2.10, -1.85, -3.30), body="tank", cab=2.3,
                                   cab_h=3.25, seats=2),
    "DA_Vehicle_DEU_HX2Werkstatt": dict(family="truck", wheel_r=0.62, axles=(3.55, 2.10, -1.85, -3.30), body="container",
                                        cab=2.3, cab_h=3.25, seats=2),
    # Bueffel: Leopard-2-Fahrgestell mit Aufbau, Kran, Raeumschild, Sporn (Vorlage Bergepanzer)
    "DA_Vehicle_DEU_Bueffel": dict(family="work", wheel_r=0.35, track_w=0.63, skirt=0.06, deck=1.75, glacis=1.5,
                                   cabin=(0.2, 2.3, 1.6), roof_extra=0.30, crane=(-0.3, 1.1), spade=True, blade=True,
                                   mg=(1.3, 0.5, 0), driver_y=-0.6, seats=3, exhaust=(-4.3, 1.5, 1.4)),
    # Fuchs ABC: Fuchs 1A8 mit hoeherem Aufbau, Waffenstation (Vorlage Transportpanzer)
    "DA_Vehicle_DEU_FuchsABC": dict(
        family="wheeled", wheel_r=0.60, axles=(2.30, 0.45, -1.85), band_lo=1.15, deck=3.02, glacis=1.6, nose=0.9,
        side=1.50, roof_w=1.20, upper=0.55, bow_in=0.45, station="rws", turret_x=0.2, driver_y=0.5, trim_vane=True,
        seats=11, exhaust=(-1.0, 1.54, 2.0), roof_hatches=2),
    # Skyranger 30: Boxer mit Flugabwehrturm (Vorlage Flakpanzer: 3 Sitze, Turm mit Kanone)
    "DA_Vehicle_DEU_Skyranger30": dict(
        family="skyranger", wheel_r=0.62, axles=(2.75, 1.15, -1.10, -2.65), band_lo=1.30, deck=2.35, glacis=1.30,
        side=1.48, roof_w=1.25, upper=0.50, bow_in=0.25, turret_x=-0.6, driver_y=-0.6,
        seats=3, exhaust=(2.4, 1.50, 1.7), roof_hatches=1, ramp=False),
    # Boxer Sanitaet: Boxer ohne Waffe, hohes Sanitaetsmodul (Vorlage Sanitaetsfahrzeug)
    "DA_Vehicle_DEU_BoxerSan": dict(
        family="boxer_san", wheel_r=0.62, axles=(2.75, 1.15, -1.10, -2.65), band_lo=1.30, deck=2.25, glacis=1.30,
        side=1.48, roof_w=1.25, upper=0.50, bow_in=0.25, driver_y=0.6, seats=6, exhaust=(2.4, 1.50, 1.7), roof_hatches=0),
    # Wiesel 1 TOW: kleines Kettenfahrzeug, TOW-Werfer auf Lafette (Vorlage Panzerabwehr-Waffentraeger: 2 Stationen)
    "DA_Vehicle_DEU_Wiesel1TOW": dict(family="wiesel", wheel_r=0.22, track_w=0.18, skirt=0.06, deck=1.20, glacis=0.9,
                                      sprocket_front=True, engine_front=True, driver_y=0.35, seats=3,
                                      exhaust=(1.2, -0.85, 1.0), return_rollers=0),
}


def boxer_san(kit, mid, p):
    """Boxer ohne Waffe; hinten das hohe Sanitaetsmodul bis zur Dachhoehe aus models.csv."""
    h = bv.wheeled(kit, mid, p)
    L, H, hl, deck = h["L"], h["H"], h["hl"], h["deck"]
    x0, x1 = -hl + 0.3, hl * 0.15
    with kit.scope(part=0):
        kit.box("Modul", ((x0 + x1) * 0.5, 0, (deck + H) * 0.5), (x1 - x0, h["side"] * 2 - 0.25, H - deck), 0.04)
        for s in S:
            kit.box("Modultuer", ((x0 + x1) * 0.5 - 0.4, s * (h["side"] - 0.12), (deck + H) * 0.5 - 0.1), (1.0, 0.02, 0.9), 0.004)
        kit.box("Hecktuer", (x0 - 0.02, 0, (deck + H) * 0.5 - 0.2), (0.03, 1.3, H - deck - 0.5), 0.004)
    sockets = {"Hatch_0": h["driver"] + Vector((0, 0, 0.07)), "Hatch_1": Vector((x1 - 0.6, 0.4, H)),
               "Exhaust": Vector(p["exhaust"])}
    for i, q in enumerate(bv.seat_list(p["seats"], hl - p.get("glacis", 1.2) - 0.3, -hl + 0.8, h["band_lo"] - 0.3, 0.55)):
        sockets["Seat_{}".format(i)] = q
    return sockets, []


def skyranger(kit, mid, p):
    """Boxer mit kantigem Flugabwehrturm: Revolverkanone rechts, Suchradar auf dem Turmdach (dreht mit)."""
    h = bv.wheeled(kit, mid, p)
    deck, H, hl = h["deck"], h["H"], h["hl"]
    pivot = Vector((p.get("turret_x", -0.6), 0.0, deck))
    radar_h = 0.70
    sockets = {"Turret": pivot}
    with kit.scope(part=1):
        roof = bv.turret_body(kit, "Turm", pivot, bv.box_turret(1.05, 1.05, 1.00, 0.30)(H - deck - radar_h))
        gun = pivot + Vector((1.0, -0.62, 0.42))
        kit.box("Waffenwiege", gun + Vector((-0.25, 0, 0)), (0.6, 0.32, 0.32), 0.02)
        muzzle = mk.gun_barrel(kit, "Rohr", gun, float(bv.ROWS[mid]["gun_length_m"] or 2.6), float(bv.ROWS[mid]["gun_caliber_mm"] or 30), sleeve=False)
        mk.sight_head(kit, "Optik", Vector((pivot.x + 0.55, 0.55, roof)), (0.30, 0.26, 0.24))
        kit.cylinder("Radarmast", Vector((pivot.x - 0.55, 0, roof + 0.18)), 0.08, 0.36, "Z", 12, 0.006)
        kit.box("Radarantenne", Vector((pivot.x - 0.55, 0, roof + radar_h * 0.68)), (0.12, 1.1, 0.45), 0.01, rot=mk.rot("Y", 12))
        mk.hatch_round(kit, "Turmluke", Vector((pivot.x - 0.1, -0.35, roof)), 0.24, handle=False)
    sockets["Gun_0"], sockets["Muzzle_0"] = gun, muzzle
    sockets["Hatch_0"] = Vector((pivot.x - 0.1, -0.35, roof + 0.05))
    sockets["Hatch_1"] = h["driver"] + Vector((0, 0, 0.07))
    sockets["Exhaust"] = Vector(p["exhaust"])
    for i, q in enumerate(bv.seat_list(p["seats"], hl - p.get("glacis", 1.2) - 0.3, -hl + 0.8, h["band_lo"] - 0.3, 0.55)):
        sockets["Seat_{}".format(i)] = q
    return sockets, [(pivot, ["Gun_0", "Muzzle_0"])]


def wiesel(kit, mid, p):
    """Waffentraeger Wiesel: flache Kettenwanne, TOW-Werfer auf der Lafette (Station 0, dreht), MG vorn (Station 1)."""
    h = bv.tracked(kit, mid, p)
    deck, hl = h["deck"], h["hl"]
    pivot = Vector((-0.35, 0.0, deck))
    sockets = {"Turret": pivot, "Exhaust": Vector(p["exhaust"])}
    with kit.scope(part=1):
        kit.cylinder("Lafette", pivot + Vector((0, 0, 0.30)), 0.09, 0.60, "Z", 12, 0.0)
        c = pivot + Vector((0, 0, 0.72))
        kit.box("Werfer", c, (1.25, 0.24, 0.24), 0.02)
        kit.box("Werferhaube", c + Vector((0.64, 0, 0)), (0.02, 0.2, 0.2), 0.0, mat=mk.GLASS)
        mk.sight_head(kit, "Visier", c + Vector((-0.15, 0.24, -0.08)), (0.22, 0.16, 0.16))
        gun, muzzle = c - Vector((0.62, 0, 0)), c + Vector((0.66, 0, 0))
    sockets["Gun_0"], sockets["Muzzle_0"] = gun, muzzle
    o = Vector((hl - 0.6, -0.35, deck + 0.12))
    sockets["Gun_1"], sockets["Muzzle_1"] = o, mk.machine_gun(kit, "BugMG", o, 0.6, 7.62)
    sockets["Hatch_0"] = h["driver"] + Vector((0, 0, 0.07))
    for i, q in enumerate(bv.seat_list(p["seats"], hl - 0.6, -hl + 0.6, deck - 0.4, 0.3)):
        sockets["Seat_{}".format(i)] = q
    return sockets, [(pivot, ["Gun_0", "Muzzle_0"])]


def build(mid):
    p = STYLES[mid]
    kit = mk.start(mid.replace("DA_Vehicle_", ""))
    L, W, H = bv.dims(mid)
    fam = p["family"]
    if fam == "light":
        sockets, pivots = bg.light(kit, mid, p)
    elif fam == "truck":
        sockets, pivots = bg.truck(kit, mid, p)
    elif fam == "work":
        sockets, pivots = bg2.work_tracked(kit, mid, p)
    elif fam == "wheeled":
        sockets, pivots, _ = bv.wheeled_vehicle(kit, mid, p)
    elif fam == "skyranger":
        sockets, pivots = skyranger(kit, mid, p)
    elif fam == "boxer_san":
        sockets, pivots = boxer_san(kit, mid, p)
    else:
        sockets, pivots = wiesel(kit, mid, p)
    mk.finish(kit, mid, sockets, pivots, mk.arg("--bake", 2048), mk.arg("--samples", 16), not mk.flag("--no-preview"),
              mid.replace("DA_Vehicle_", ""), preview_target=(0.3, 0, H * 0.45), preview_distance=max(L * 1.6, 5.0))


def main():
    only = mk.arg("--only", "")
    for mid in ([only] if only else list(STYLES)):
        build(mid)


if __name__ == "__main__":
    main()
