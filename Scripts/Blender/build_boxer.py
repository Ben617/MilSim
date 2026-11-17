"""Kapitel FM, FM-3: Pilotmodell GTK Boxer in Blender erzeugen (Skript, kein Handmodell). Teile aus milkit (FM-4).

Ausfuehren (Blender 4.2 LTS, ohne Fenster):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_boxer.py -- [--bake 4096] [--samples 16] [--no-preview]

Ergebnis:
  Data/Art/Vehicles/Source/DA_Vehicle_DEU_Boxer.fbx          Wanne mit Sockets (Leerobjekte "SOCKET_<Name>")
  Data/Art/Vehicles/Source/DA_Vehicle_DEU_Boxer_Station0.fbx Waffenstation, Ursprung im Drehpunkt (Socket Turret), Gun_0/Muzzle_0
  Data/Art/Vehicles/Source/DA_Vehicle_DEU_Boxer_Detail.png   gebackene Karte: R = Verdeckung (AO), G = Kanten
  Saved/Blender/DEU_Boxer.blend, Saved/Blender/Boxer_*.png    Arbeitsdatei und Vorschaubilder

Masse aus Data/Art/Vehicles/models.csv (Laenge 7,93 m, Breite 2,99 m, Hoehe 2,37 m) - UNGEPRUEFT.
Form: gattungstypisch fuer ein 8x8-Radfahrzeug mit Fahr- und Missionsmodul und fernbedienter Waffenstation.
Keine Herstellerzeichnung, keine Hoheitszeichen; Einzelheiten (Platten, Lampen, Luken) sind frei gestaltet.
"""

import math
import sys

from mathutils import Matrix, Vector

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402

MODEL_ID = "DA_Vehicle_DEU_Boxer"


def build(kit):
    S = (-1, 1)
    ROOF = 2.05
    BAND_LO, BAND_HI = 1.28, 1.72
    SIDE = 1.45
    ROOF_W = 1.28
    FRONT, REAR = 3.965, -3.93
    GLACIS_X = 2.80

    def glacis_z(x):
        return 1.36 + (FRONT - x) / (FRONT - GLACIS_X) * (ROOF - 1.36)

    # Fahrmodul-Unterwanne: V-Boden zwischen den Raedern
    pts = []
    for s in S:
        pts += [(3.30, s * 0.98, 0.70), (3.92, s * 0.98, 1.30), (3.30, s * 0.60, 0.50), (-3.65, s * 0.60, 0.50),
                (-3.88, s * 0.98, 0.75), (REAR, s * 0.98, 1.30)]
    pts += [(3.30, 0.0, 0.44), (-3.60, 0.0, 0.44)]
    kit.hull("Unterwanne", pts, 0.02, 2)

    # Oberwanne: senkrechtes Band ueber den Raedern, schraege Seiten, Bugplatte, Dach
    pts = []
    for s in S:
        pts += [(FRONT, s * 1.30, BAND_LO), (FRONT, s * 1.30, 1.36), (3.85, s * SIDE, BAND_LO),
                (3.85, s * SIDE, glacis_z(3.85)), (3.357, s * SIDE, BAND_HI),
                (REAR, s * SIDE, BAND_LO), (REAR, s * SIDE, BAND_HI),
                (GLACIS_X, s * ROOF_W, ROOF), (REAR + 0.05, s * ROOF_W, ROOF), (REAR, s * ROOF_W, ROOF - 0.05)]
    kit.hull("Oberwanne", pts, 0.025, 3)

    # Fuge Fahrmodul / Missionsmodul
    for s in S:
        kit.box("Fuge_Seite", (2.05, s * (SIDE + 0.008), 1.50), (0.05, 0.03, 0.44), 0.006)
    kit.box("Fuge_Dach", (2.05, 0.0, ROOF + 0.008), (0.05, 2 * ROOF_W - 0.1, 0.03), 0.006)

    # Zusatzpanzerung am Band; vorn links das Kuehlergitter statt Platte
    plates = [(3.20, 2.20), (1.90, 0.25), (0.15, -1.65), (-1.75, -3.55)]
    for s in S:
        for i, (x1, x0) in enumerate(plates):
            if i == 0 and s > 0:
                continue
            cx, ln = (x0 + x1) * 0.5, x1 - x0
            kit.box("Platte", (cx, s * (SIDE + 0.0175), 1.50), (ln, 0.035, 0.38), 0.008)
            for bz in (1.35, 1.65):
                mk.bolt_row(kit, "Bolzen", x0 + 0.08, x1 - 0.08, bz, s * (SIDE + 0.03), s, 3, 0.018)
    mk.grille(kit, "Kuehler", (2.60, SIDE, 1.50), (0.74, 0.34), 1, 8)
    kit.cylinder("Auspuff", (2.25, SIDE + 0.03, 1.64), 0.06, 0.06, "Y", 16, 0.006)

    # Raeder: vier Achsen, Abstand 1,5 / 2,1 / 1,5 m; Achshoehe = Radius + Stollen
    for i, x in enumerate((2.55, 1.05, -1.05, -2.55)):
        for s in S:
            mk.wheel(kit, "Rad{}{}".format(i, "L" if s > 0 else "R"), (x, s * 1.20, 0.624), s)
    for x in (0.38, -3.22):
        for s in S:
            kit.box("Spritzlappen", (x, s * 1.20, 0.99), (0.02, 0.42, 0.58), 0.004)

    # Bug
    for s in S:
        mk.light_cluster(kit, "Scheinwerfer", (3.86, s * 1.15, 1.52), 1, 2)
        mk.tow_hook(kit, "Abschleppauge", (3.70, s * 0.62, 1.05), 1)
        kit.box("Rammbuegel", (3.72, s * 0.35, 0.80), (0.10, 0.10, 0.10), 0.008)
    kit.box("Rammleiste", (3.75, 0.0, 0.80), (0.08, 0.80, 0.06), 0.008)

    # Dach Fahrmodul: Fahrerluke vorn rechts, Winkelspiegel, Nebelwurfanlagen
    mk.hatch_round(kit, "Fahrerluke", (2.45, -0.62, ROOF), 0.33)
    for dy in (-0.22, 0.0, 0.22):
        mk.periscope(kit, "Fahrerspiegel", (2.72, -0.62 + dy, ROOF))
    for s in S:
        mk.smoke_launchers(kit, "Nebelwerfer", (2.45, s * 1.05, ROOF), s)

    # Dach Missionsmodul
    mk.hatch_round(kit, "Kommandantenluke", (0.05, -0.55, ROOF), 0.35)
    mk.periscope_ring(kit, "Ringspiegel", (0.05, -0.55, ROOF), 0.50)
    for s in S:
        mk.hatch_rect(kit, "Dachluke", (-2.30, s * 0.55, ROOF), (0.90, 0.70))
        mk.stowage_box(kit, "Staukasten", (-1.00, s * 1.02, ROOF), (1.40, 0.35, 0.14))
        mk.antenna_base(kit, "Antenne", (-3.40, s * 1.05, ROOF))

    # Heck: Rampe mit Tuer, Scharniere, Rueckleuchten, Haken, Tritte
    kit.box("Rampe", (-3.945, 0.0, 1.30), (0.04, 1.70, 1.36), 0.01)
    kit.box("Rampentuer", (-3.97, 0.20, 1.27), (0.02, 0.62, 1.00), 0.006)
    kit.box("Tuergriff", (-3.985, -0.02, 1.30), (0.02, 0.04, 0.16), 0.004)
    for s in S:
        kit.cylinder("Rampenscharnier", (-3.93, s * 0.55, 0.64), 0.05, 0.25, "Y", 16, 0.004)
        kit.box("Rueckleuchte", (-3.945, s * 1.25, 1.55), (0.04, 0.18, 0.10), 0.004)
        kit.box("Leuchtglas", (-3.968, s * 1.25, 1.55), (0.008, 0.15, 0.07), 0.0, mat=mk.GLASS)
        mk.tow_hook(kit, "Heckhaken", (-3.90, s * 0.95, 0.85), -1)
        kit.box("Trittstufe", (-3.90, s * 1.20, 1.10), (0.12, 0.20, 0.03), 0.004)

    # Fernbediente Waffenstation 12,7 mm (Teil 1 = dreht)
    C = Vector((0.95, 0.10, ROOF))
    with kit.scope(part=1):
        gun, muzzle = mk.rws(kit, "Station", C)

    sockets = {"Turret": C, "Gun_0": gun, "Muzzle_0": muzzle,
               "Exhaust": Vector((2.25, SIDE + 0.06, 1.64)),
               "Hatch_0": Vector((0.05, -0.55, ROOF + 0.06)), "Hatch_1": Vector((2.45, -0.62, ROOF + 0.05))}
    seats = [(2.50, -0.55, 1.05), (0.05, -0.55, 1.15), (0.05, 0.55, 1.15)]
    for x in (-0.70, -1.40, -2.10, -2.80):
        seats += [(x, 0.60, 0.95), (x, -0.60, 0.95)]
    for i, p in enumerate(seats):
        sockets["Seat_{}".format(i)] = Vector(p)
    return sockets, [(C, ["Gun_0", "Muzzle_0"])]


def main():
    kit = mk.start("Boxer")
    sockets, pivots = build(kit)
    mk.finish(kit, MODEL_ID, sockets, pivots, mk.arg("--bake", 4096), mk.arg("--samples", 16),
              not mk.flag("--no-preview"), "Boxer",
              preview_extra={"rad_nah": ((3.2, 3.6, 1.0), (2.55, 1.2, 0.8), 35)})


main()
