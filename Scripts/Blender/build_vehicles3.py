"""Kapitel FM (Erweiterung 2026-11-15): weitere reale Fahrzeuge fuer USA und Russland.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles3.py -- [--only DA_Vehicle_USA_M10] [--bake 4096] [--no-preview]

USA:         M10 Booker, M1151 HMMWV, M142 HIMARS, M1083 MTV, UH-60M Black Hawk
Russland:    T-90M, GAZ Tigr-M, BM-21 Grad, KamAZ-5350, Mi-8AMTSh, 2S6M1 Tunguska
Deutschland: Marder 1A5, TPz Fuchs 1A8, Eagle V, HX58, NH90 TTH, Flakpanzer Gepard 1A2, Spaehwagen Fennek (AU-M2)

Familien und Bauteile aus build_vehicles.py (Kette, Hubschrauber) und build_generic.py (Lkw, leichtes Radfahrzeug) -
hier nur die Formwerte je Fahrzeug. Masse aus Data/Art/Vehicles/models.csv (UNGEPRUEFT, aus dem Gedaechtnis). Zahl
der Stationen und Sitze wie die Typvorlage, von der das Fahrzeug erbt (Data/Real). Die Formen sind GATTUNGSTYPISCH
und frei gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen; Einzelheiten sind erfunden. Besonderheiten
der Vorbilder, die der Baukasten nicht hat (Haubenfahrerhaus des Ural, Einzelbehaelter des HIMARS, Heckklappe der
Mi-8), sind NICHT nachgebildet.
"""

import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402
import build_generic as bg  # noqa: E402

STYLES = {
    # ---- Kette
    "DA_Vehicle_USA_M10": dict(
        family="tracked", wheel_r=0.33, track_w=0.50, skirt=0.07, skirt_panels=4, deck=1.58, glacis=1.7, turret_x=-0.55,
        sprocket_front=True, engine_front=True,
        turret=bv.flat_turret(1.45, 1.95, 1.42, 0.68), roof_extra=0.30, gun_at=(1.45, 0.0, 0.42), sleeve=True,
        coax=(1.30, 0.40, 0.38), mantlet_w=0.6, cmd_hatch=(-0.40, -0.55), driver_y=-0.75,
        roof_items=[("sight", (0.25, 0.70), (0.24, 0.22, 0.18)), ("hatch", (-0.40, -0.55), 0.30), ("hatch", (-0.35, 0.55), 0.28),
                    ("smoke", (0.80, 1.15)), ("smoke", (0.80, -1.15)), ("basket", (-2.25, 0, 1.58 + 0.20), (0.45, 2.5, 0.40))],
        hull_extra=[], seats=4, exhaust=(2.3, 1.65, 1.35)),
    "DA_Vehicle_RUS_T90M": dict(
        family="tracked", wheel_r=0.37, track_w=0.58, skirt=0.07, skirt_panels=6, deck=1.42, glacis=1.55, turret_x=0.05,
        return_rollers=3, front_gap=0.95, rear_gap=0.75,
        turret=bv.flat_turret(1.50, 1.90, 1.40, 0.55), roof_extra=0.13, gun_at=(1.45, 0.0, 0.36), sleeve=True,
        coax=(1.30, -0.40, 0.33), mantlet_w=0.55, mantlet_h=0.36, cmd_hatch=(-0.30, 0.55), driver_y=0.0,
        roof_items=[("hatch", (-0.30, 0.55), 0.30), ("hatch", (-0.30, -0.55), 0.28), ("sight", (0.30, 0.62), (0.26, 0.24, 0.20)),
                    ("mg", (-0.30, 0.55)), ("smoke", (0.2, 1.30)), ("smoke", (0.2, -1.30)),
                    ("basket", (-2.15, 0, 1.42 + 0.18), (0.45, 2.3, 0.38))],
        roof_mg_station=1, hull_extra=[bv.fuel_drums, bv.glacis_era], seats=4, exhaust=(-2.0, 1.82, 1.15)),
    # ---- leichte Radfahrzeuge
    "DA_Vehicle_USA_M1151": dict(family="light", wheel_r=0.47, axles=(1.65, -1.65), roof=1.72, hood=1.55, belt=1.12,
                                 weapon="hmg", weapon_x=-0.45, seats=5, windows=2),
    "DA_Vehicle_RUS_Tigr": dict(family="light", wheel_r=0.52, axles=(1.85, -1.55), roof=2.12, hood=1.65, belt=1.38,
                                weapon="hmg", weapon_x=-0.6, seats=5, windows=2),
    # ---- Lkw
    "DA_Vehicle_USA_M142": dict(family="truck", axles=(2.35, -1.35, -2.60), body="launcher", cab=2.1, cab_h=2.7, seats=3),
    "DA_Vehicle_RUS_BM21": dict(family="truck", wheel_r=0.58, axles=(2.75, -1.45, -2.75), body="launcher", cab=1.9, cab_h=2.5,
                                seats=3),
    "DA_Vehicle_USA_M1083": dict(family="truck", axles=(2.50, -1.30, -2.65), body="cargo", cab=1.9, cab_h=2.75, seats=14),
    "DA_Vehicle_RUS_KamAZ5350": dict(family="truck", wheel_r=0.60, axles=(2.85, -1.35, -2.75), body="cargo", cab=2.0,
                                     cab_h=2.9, seats=14),
    # ---- Hubschrauber
    "DA_Vehicle_USA_UH60M": dict(
        family="heli",
        sections=[(0.0, 0.20, 0.95, 1.35), (1.2, 0.85, 0.55, 2.15), (3.6, 1.10, 0.50, 2.45), (6.6, 1.05, 0.60, 2.40),
                  (7.8, 0.50, 1.30, 2.15)],
        canopy=(0.8, 2.4), canopy_w=0.80, canopy_z=(1.75, 2.20, 2.35), boom=(7.6, 0.34, 0.0), boom_z=1.80,
        fin_h=1.9, stab_span=4.2, stab_x=0.6, engines=(4.9, 0.70), gear=[(2.4, 1.35, 0.32), (12.2, 0.0, 0.20)],
        wings=None, mast_x=5.0, rotor_r=8.18, blades=4, gun=(2.9, 1.20, 1.50), door_mg=True,
        doors=[(4.2, 1.5, 1.00, 1.90)], tail_rotor_r=1.65,
        seats=[(1.5, -0.45, 1.1), (1.5, 0.45, 1.1)] + [(3.2 + 0.55 * (k // 2), (-0.6 if k % 2 else 0.6), 0.95) for k in range(9)]),
    "DA_Vehicle_RUS_Mi8AMTSh": dict(
        family="heli",
        sections=[(0.0, 0.45, 1.00, 1.70), (1.5, 1.15, 0.60, 2.70), (4.5, 1.25, 0.55, 3.00), (8.6, 1.25, 0.60, 3.00),
                  (10.4, 0.60, 1.60, 2.70)],
        canopy=(0.5, 2.4), canopy_w=1.05, canopy_z=(2.10, 2.70, 2.90), boom=(10.2, 0.42, 0.0), boom_z=2.35,
        fin_h=2.3, stab_span=2.8, stab_x=1.4, engines=(5.4, 0.80), gear=[(1.2, 0.0, 0.30), (6.0, 2.25, 0.42)],
        wings=None, mast_x=5.8, rotor_r=10.65, blades=5, gun=(3.0, 1.35, 1.70), door_mg=True,
        doors=[(3.6, 1.2, 1.10, 2.40)], tail_rotor_r=1.95,
        seats=[(1.4, -0.55, 1.3), (1.4, 0.55, 1.3)] + [(3.4 + 0.7 * (k // 2), (-0.75 if k % 2 else 0.75), 1.05) for k in range(9)]),
    # ================= Erweiterung 2: Deutschland und Flugabwehr
    "DA_Vehicle_DEU_Marder1A5": dict(
        family="tracked", wheel_r=0.31, track_w=0.45, skirt=0.05, skirt_panels=5, deck=1.95, glacis=1.9, turret_x=0.35,
        sprocket_front=True, engine_front=True, side_in=0.06,
        turret=bv.box_turret(0.80, 0.85, 0.75, 0.25), roof_extra=0.45, gun_at=(0.85, 0.0, 0.30), sleeve=False,
        coax=(0.80, 0.20, 0.28), atgm=(-0.10, 0.85, 0.40), mantlet_w=0.30, mantlet_h=0.25, cmd_hatch=(-0.30, 0.35),
        driver_y=-0.80,
        roof_items=[("sight", (0.0, 0.40), (0.22, 0.20, 0.20)), ("hatch", (-0.35, -0.35), 0.26)],
        hull_extra=[bv.rear_ramp, bv.side_stowage], seats=9, exhaust=(2.2, 1.60, 1.5)),
    "DA_Vehicle_DEU_Fuchs1A8": dict(
        family="wheeled", wheel_r=0.60, axles=(2.10, 0.35, -1.70), band_lo=1.15, deck=2.16, glacis=1.6, nose=0.9,
        side=1.40, roof_w=1.15, upper=0.50, bow_in=0.45, station="rws", turret_x=0.3, driver_y=0.5, trim_vane=True,
        seats=11, exhaust=(-1.0, 1.44, 1.9), roof_hatches=2),
    "DA_Vehicle_DEU_EagleV": dict(family="light", wheel_r=0.50, axles=(1.75, -1.55), roof=2.05, hood=1.5, belt=1.30,
                                  weapon="hmg", weapon_x=-0.5, seats=5, windows=2),
    # AU-M2 (2026-11-16): Spaehwagen Fennek - flach, kurze schraege Front, Waffenstation, Sensorkopf hinten (eingefahren)
    "DA_Vehicle_DEU_Fennek": dict(family="light", wheel_r=0.50, axles=(1.70, -1.60), roof=1.79, hood=1.05, belt=1.20,
                                  weapon="rws", weapon_x=0.1, seats=4, windows=1, sensor_mast=-1.75),
    "DA_Vehicle_DEU_HX58": dict(family="truck", wheel_r=0.62, axles=(3.10, -1.50, -3.00), body="cargo", cab=2.2, cab_h=3.0,
                                seats=14),
    "DA_Vehicle_DEU_Gepard1A2": dict(
        family="tracked", wheel_r=0.35, track_w=0.55, skirt=0.06, deck=1.75, glacis=1.7, turret_x=0.0,
        turret=bv.box_turret(1.25, 1.45, 1.15, 0.35), roof_extra=0.75, gun_at=(1.15, -1.30, 0.40), sleeve=False,
        mantlet_w=0.3, mantlet_h=0.3, cmd_hatch=(-0.4, 0.4), driver_y=0.7,
        roof_items=[("hatch", (-0.4, 0.4), 0.27), ("radar", (-0.9, 0.0))],
        hull_extra=[], seats=3, exhaust=(-3.5, 1.5, 1.3)),
    "DA_Vehicle_RUS_2S6M1": dict(
        family="tracked", wheel_r=0.33, track_w=0.50, skirt=0.04, deck=1.60, glacis=1.6, turret_x=-0.2,
        turret=bv.box_turret(1.35, 1.55, 1.30, 0.40), roof_extra=0.85, gun_at=(1.20, -1.40, 0.45), sleeve=False,
        mantlet_w=0.3, mantlet_h=0.3, cmd_hatch=(-0.3, 0.45), driver_y=-0.7,
        roof_items=[("hatch", (-0.3, 0.45), 0.27), ("radar", (-1.0, 0.0))],
        hull_extra=[], seats=3, exhaust=(-3.6, 1.4, 1.2)),
    "DA_Vehicle_DEU_NH90": dict(
        family="heli",
        sections=[(0.0, 0.30, 0.90, 1.45), (1.3, 0.95, 0.50, 2.30), (4.0, 1.25, 0.45, 2.60), (7.4, 1.20, 0.55, 2.55),
                  (8.8, 0.55, 1.30, 2.30)],
        canopy=(0.7, 2.5), canopy_w=0.95, canopy_z=(1.85, 2.40, 2.55), boom=(8.6, 0.36, 0.0), boom_z=1.95,
        fin_h=1.9, stab_span=2.6, stab_x=1.0, engines=(5.4, 0.70), gear=[(1.5, 0.0, 0.30), (6.3, 1.45, 0.34)],
        wings=None, mast_x=5.4, rotor_r=8.15, blades=4, gun=(3.2, 1.30, 1.50), door_mg=True,
        doors=[(4.4, 1.5, 1.00, 2.00)], tail_rotor_r=1.60,
        seats=[(1.5, -0.5, 1.1), (1.5, 0.5, 1.1)] + [(3.4 + 0.6 * (k // 2), (-0.7 if k % 2 else 0.7), 0.95) for k in range(9)]),
}


def build(mid):
    p = STYLES[mid]
    kit = mk.start(mid.replace("DA_Vehicle_", ""))
    L, W, H = bv.dims(mid)
    fam = p["family"]
    rotor = None
    if fam == "tracked":
        sockets, pivots, _ = bv.tank_like(kit, mid, p)
    elif fam == "wheeled":
        sockets, pivots, _ = bv.wheeled_vehicle(kit, mid, p)
    elif fam == "truck":
        sockets, pivots = bg.truck(kit, mid, p)
    elif fam == "light":
        sockets, pivots = bg.light(kit, mid, p)
    else:
        sockets, pivots, rotor = bv.heli(kit, mid, p)
    mk.finish(kit, mid, sockets, pivots, mk.arg("--bake", 4096), mk.arg("--samples", 16), not mk.flag("--no-preview"),
              mid.replace("DA_Vehicle_", ""), preview_target=(0.5, 0, H * 0.45), preview_distance=max(L * 1.55, 9.0),
              rotor_pivot=rotor)


def main():
    only = mk.arg("--only", "")
    for mid in ([only] if only else list(STYLES)):
        build(mid)


if __name__ == "__main__":
    main()
