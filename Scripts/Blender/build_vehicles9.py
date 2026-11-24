"""Kapitel NU (NU-M6, 2026-11-24): Kampfflugzeuge der USA und Russlands.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles9.py -- [--only DA_Vehicle_USA_A10C] [--bake 2048] [--no-preview]

USA: F-35A, F-16C, B-1B, A-10C. Russland: Su-35S, Su-34, Su-25SM.

Flugzeugfamilie aus build_naval_air.py, hier nur die Formwerte. Masse aus Data/Art/Vehicles/models.csv (Quellen in
Data/Real/aircraft.csv). Zahl der Stationen und Sitze wie die Typvorlage. Die Formen sind GATTUNGSTYPISCH und frei
gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen; Einzelheiten sind erfunden. Schwenkfluegel (B-1B),
Triebwerke am Heck (A-10C) und Entenfluegel (Su-34) sind NICHT nachgebildet.
"""

import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_naval_air as bn  # noqa: E402

F = bn.STYLES["DA_Vehicle_Fighter"]
STYLES = {
    "DA_Vehicle_USA_F35A": (bn, dict(F, sweep=4.0, root_chord=6.0, tip_chord=1.3, twin_fin=True, radius=0.95)),
    "DA_Vehicle_USA_F16C": (bn, dict(F, sweep=4.2, root_chord=5.2, tip_chord=1.2, twin_fin=False, radius=0.8)),
    "DA_Vehicle_USA_B1B": (bn, dict(bn.STYLES["DA_Vehicle_Bomber"], sweep=14.0, root_chord=10.0, tip_chord=2.0, radius=1.7)),
    "DA_Vehicle_USA_A10C": (bn, dict(bn.STYLES["DA_Vehicle_CAS"], sweep=0.3, root_chord=3.0, tip_chord=1.6)),
    "DA_Vehicle_RUS_Su35S": (bn, dict(F, sweep=5.5, root_chord=7.5, tip_chord=1.4, twin_fin=True, radius=1.0)),
    "DA_Vehicle_RUS_Su34": (bn, dict(bn.STYLES["DA_Vehicle_TacticalBomber"], sweep=5.5, root_chord=7.5, tip_chord=1.4,
                                     radius=1.25)),
    "DA_Vehicle_RUS_Su25SM": (bn, dict(bn.STYLES["DA_Vehicle_CAS"], sweep=1.2, root_chord=3.2, tip_chord=1.4)),
}


def build(mid):
    module, style = STYLES[mid]
    module.STYLES[mid] = style
    module.build(mid)


def main():
    only = mk.arg("--only", "")
    for mid in ([only] if only else list(STYLES)):
        build(mid)


if __name__ == "__main__":
    main()
