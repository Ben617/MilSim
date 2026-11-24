"""Kapitel NU (NU-M3, 2026-11-24): Fahrzeuge des Heeres der USA.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles6.py -- [--only DA_Vehicle_USA_M88A2] [--bake 2048] [--no-preview]

M-SHORAD SGT Stout (Stryker mit Flugabwehrturm), M903 Patriot-Startgeraet, M1064A3 Moerserpanzer (M113), M1167 HMMWV
TOW, M977/M978 HEMTT (Ladung/Tank), M997A3 HMMWV-Sanitaet, M88A2 HERCULES (Bergepanzer).

Familien und Bauteile aus build_vehicles.py, build_generic.py, build_generic2.py und build_vehicles4.py - hier nur die
Formwerte; gebaut wird mit dem Bauablauf der jeweiligen Familie. Masse aus Data/Art/Vehicles/models.csv (Quellen dort).
Zahl der Stationen und Sitze wie die Typvorlage. Die Formen sind GATTUNGSTYPISCH und frei gestaltet - keine
Herstellerzeichnungen, keine Hoheitszeichen; Einzelheiten sind erfunden. Der M903 ist wie das deutsche Patriot-Modell
ein Startgeraet auf eigenem Fahrgestell (Sattelzug NICHT nachgebildet).
"""

import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_generic as bg  # noqa: E402
import build_generic2 as bg2  # noqa: E402
import build_vehicles4 as bv4  # noqa: E402

STYLES = {
    # Flugabwehrturm auf der Stryker-Wanne (Bauablauf wie Skyranger, Wanne nach M1126)
    "DA_Vehicle_USA_MSHORAD": (bv4, dict(bv4.STYLES["DA_Vehicle_DEU_Skyranger30"], wheel_r=0.53,
                                        axles=(2.30, 1.10, -1.00, -2.25), band_lo=1.20, deck=2.30, glacis=1.35, side=1.34,
                                        roof_w=1.12, upper=0.55, bow_in=0.30, turret_x=-0.3, driver_y=0.55,
                                        exhaust=(2.2, -1.38, 1.6))),
    "DA_Vehicle_USA_M903": (bv4, dict(bg2.STYLES["DA_Vehicle_DEU_Patriot"])),
    "DA_Vehicle_USA_M1064": (bg, dict(bg.STYLES["DA_Vehicle_MortarCarrier"], wheel_r=0.30, track_w=0.38, deck=2.15)),
    "DA_Vehicle_USA_M1167": (bv4, dict(bg.STYLES["DA_Vehicle_ATGMCarrier"], wheel_r=0.42, axles=(1.65, -1.65), roof=1.50,
                                       hood=1.55, belt=1.05)),
    "DA_Vehicle_USA_M977": (bv4, dict(bv4.STYLES["DA_Vehicle_DEU_HX2Vers"], wheel_r=0.58, axles=(3.55, 2.10, -1.85, -3.30),
                                      cab=2.2, cab_h=2.84)),
    "DA_Vehicle_USA_M978": (bv4, dict(bv4.STYLES["DA_Vehicle_DEU_HX2Tank"], wheel_r=0.58, axles=(3.55, 2.10, -1.85, -3.30),
                                      cab=2.2, cab_h=2.84)),
    "DA_Vehicle_USA_M997": (bv4, dict(bg.STYLES["DA_Vehicle_Ambulance"], wheel_r=0.42, axles=(1.65, -1.65), cab=1.6,
                                      cab_h=1.85)),
    "DA_Vehicle_USA_M88A2": (bv4, dict(bg2.STYLES["DA_Vehicle_Recovery"], wheel_r=0.34, track_w=0.62, deck=1.70)),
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
