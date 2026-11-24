"""Kapitel NU (NU-M2, 2026-11-24): Spaehfahrzeuge der USA und Russlands.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles5.py -- [--only DA_Vehicle_RUS_BRDM2] [--bake 4096] [--no-preview]

USA:      M3A3 Bradley CFV (Kette, wie M2A3), M1127 Stryker RV (Rad 8x8, Waffenstation, Sensorkopf LRAS3)
Russland: BRM-3K Rys (Kette, BMP-Wanne, grosser Turm mit Radar), BRDM-2 (Rad 4x4, Bootswanne, kleiner Kegelturm)

Familien und Bauteile aus build_vehicles.py; hier nur die Formwerte. Masse aus Data/Art/Vehicles/models.csv (Quellen
dort). Zahl der Stationen und Sitze wie die Typvorlage (M3A3 und BRM-3K: Schuetzenpanzer, M1127 und BRDM-2:
Spaehwagen). Die Formen sind GATTUNGSTYPISCH und frei gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen;
Einzelheiten sind erfunden. Die Mittelraeder des BRDM-2 und der Mast des BRM-3K-Radars sind NICHT nachgebildet.
"""

import sys

from mathutils import Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402

STYLES = {
    # M3A3: Wanne und Turm wie M2A3, ohne Schiessluken, mit mehr Staukaesten
    "DA_Vehicle_USA_M3A3": dict(bv.STYLES["DA_Vehicle_USA_M2A3"],
                                roof_items=[("sight", (0.15, 0.45), (0.24, 0.22, 0.22)), ("hatch", (-0.40, -0.35), 0.28),
                                            ("box", (-0.85, 0.55), (0.35, 0.30, 0.18))]),
    # BRM-3K: BMP-Wanne, breiter Turm mit Radar am Turmheck, kein Werfer (Station 2 an der Kanone)
    "DA_Vehicle_RUS_BRM3K": dict(
        family="tracked", wheel_r=0.30, track_w=0.40, skirt=0.03, skirt_panels=5, deck=1.82, glacis=2.0, turret_x=0.05,
        side_in=0.08,
        turret=bv.box_turret(1.05, 1.20, 1.10, 0.30), roof_extra=0.12, gun_at=(1.08, -0.25, 0.28), sleeve=False,
        coax=(1.00, 0.25, 0.28), atgm=(1.08, -0.25, 0.28), mantlet_w=0.6, mantlet_h=0.30, cmd_hatch=(-0.35, 0.50),
        driver_y=0.0,
        roof_items=[("hatch", (-0.35, 0.50), 0.27), ("sight", (0.30, 0.62), (0.22, 0.2, 0.12)),
                    ("box", (-0.95, 0.0), (0.30, 0.90, 0.10))],
        hull_extra=[bv.rear_ramp], seats=9, exhaust=(-3.0, 1.45, 1.4)),
    # M1127: Wanne wie M1126, Waffenstation; Sensorkopf LRAS3 auf der Kuppel (siehe build)
    "DA_Vehicle_USA_M1127": dict(bv.STYLES["DA_Vehicle_USA_M1126"], seats=4, lras=(-0.95, 0.55)),
    # BRDM-2: kurze Bootswanne, Schwallbrett, kleiner Turm vorn auf der Mitte
    "DA_Vehicle_RUS_BRDM2": dict(
        family="wheeled", wheel_r=0.52, axles=(1.45, -1.45), band_lo=1.00, deck=1.85, glacis=1.30, nose=1.0,
        bow_back=1.2, bow_narrow=0.6, bow_in=0.55, side=1.15, roof_w=0.85, upper=0.45, station="turret",
        turret_x=0.15, driver_y=0.30, trim_vane=True, ramp=False, seats=4, exhaust=(-2.75, 0.6, 1.5), roof_hatches=1),
}


def build(mid):
    p = STYLES[mid]
    kit = mk.start(mid.replace("DA_Vehicle_", ""))
    L, W, H = bv.dims(mid)
    if p["family"] == "tracked":
        sockets, pivots, _ = bv.tank_like(kit, mid, p)
    else:
        sockets, pivots, h = bv.wheeled_vehicle(kit, mid, p)
        if p.get("lras"):
            # LRAS3: Kasten mit zwei Fenstern auf einem kurzen Sockel; Oberkante unter der Gesamthoehe aus models.csv
            x, y = p["lras"]
            deck = h["deck"]
            kit.box("Sensorsockel", (x, y, deck + 0.06), (0.16, 0.16, 0.12), 0.01)
            kit.box("LRAS", (x, y, deck + 0.24), (0.42, 0.32, 0.24), 0.02)
            for s in (-1, 1):
                kit.box("LRASFenster", Vector((x + 0.215, y + s * 0.08, deck + 0.25)), (0.01, 0.10, 0.10), 0.0, mat=mk.GLASS)
    mk.finish(kit, mid, sockets, pivots, mk.arg("--bake", 4096), mk.arg("--samples", 16), not mk.flag("--no-preview"),
              mid.replace("DA_Vehicle_", ""), preview_target=(0.5, 0, H * 0.45), preview_distance=max(L * 1.55, 9.0))


def main():
    only = mk.arg("--only", "")
    for mid in ([only] if only else list(STYLES)):
        build(mid)


if __name__ == "__main__":
    main()
