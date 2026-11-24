"""Kapitel NU (NU-M5, 2026-11-24): Marine der USA und Russlands.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles8.py -- [--only DA_Vehicle_USA_ACV] [--bake 2048] [--no-preview]

Zerstoerer Arleigh Burke (DDG 51), Fregatte Constellation (FFG 62), Fregatte Admiral Grigorowitsch, Korvette
Steregushchiy, Radpanzer ACV des Marine Corps.

Bauablaeufe der vorhandenen Familien (Kriegsschiff aus build_naval_air.py, Radpanzer aus build_vehicles.py), hier nur
die Formwerte. Masse aus Data/Art/Vehicles/models.csv (Quellen dort; Schiffshoehen geschaetzt). Zahl der Stationen
und Sitze wie die Typvorlage. Die Formen sind GATTUNGSTYPISCH und frei gestaltet - keine Herstellerzeichnungen, keine
Hoheitszeichen, keine Rumpfnummern; Einzelheiten sind erfunden.
"""

import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402
import build_naval_air as bn  # noqa: E402

STYLES = {
    "DA_Vehicle_USA_DDG51": (bn, dict(bn.STYLES["DA_Vehicle_Destroyer"], super_from=0.25, super_to=0.62)),
    "DA_Vehicle_USA_FFG62": (bn, dict(bn.STYLES["DA_Vehicle_Frigate"], super_from=0.22, super_to=0.64)),
    "DA_Vehicle_RUS_Grigorovich": (bn, dict(bn.STYLES["DA_Vehicle_Frigate"], super_from=0.28, super_to=0.62)),
    "DA_Vehicle_RUS_Steregushchiy": (bn, dict(bn.STYLES["DA_Vehicle_Corvette"], super_from=0.30, super_to=0.64)),
    # ACV: Stryker-aehnliche Wanne mit Bootsbug und Schwallbrett, Waffenstation
    "DA_Vehicle_USA_ACV": (bv, dict(bv.STYLES["DA_Vehicle_USA_M1126"], wheel_r=0.60, axles=(3.05, 1.55, -1.30, -2.85),
                                    band_lo=1.25, deck=2.55, glacis=1.6, side=1.53, roof_w=1.30, bow_back=1.0,
                                    bow_narrow=0.75, bow_in=0.40, trim_vane=True, seats=11,
                                    exhaust=(2.4, -1.57, 1.8))),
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
