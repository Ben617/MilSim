"""Kapitel NU (NU-M4, 2026-11-24): Fahrzeuge des Heeres Russlands.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles7.py -- [--only DA_Vehicle_RUS_BREM1] [--bake 2048] [--no-preview]

Tor-M2K (Radausfuehrung, Starter mit Radar), 2S34 Khosta (Moerser), 9P148 Konkurs (BRDM-2 mit Startern), Ural-4320
(Ladung) und ATZ-5-4320 (Tank), UAZ-452A (Sanitaet), BREM-1 (Bergepanzer).

Bauablaeufe der vorhandenen Familien wie build_vehicles6.py, hier nur die Formwerte. Masse aus
Data/Art/Vehicles/models.csv (Quellen dort). Zahl der Stationen und Sitze wie die Typvorlage. Die Formen sind
GATTUNGSTYPISCH und frei gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen; Einzelheiten sind erfunden.
Das Haubenfahrerhaus des Ural, die Kettenausfuehrung des Tor und die Turmform des 2S34 sind NICHT nachgebildet.
"""

import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
import milkit as mk  # noqa: E402
import build_generic as bg  # noqa: E402
import build_generic2 as bg2  # noqa: E402
import build_vehicles4 as bv4  # noqa: E402

STYLES = {
    "DA_Vehicle_RUS_TorM2K": (bv4, dict(bg2.STYLES["DA_Vehicle_SAMLauncher"], wheel_r=0.62, axles=(2.65, -1.3, -2.7))),
    "DA_Vehicle_RUS_2S34": (bg, dict(bg.STYLES["DA_Vehicle_MortarCarrier"], wheel_r=0.30, track_w=0.40, deck=2.45)),
    "DA_Vehicle_RUS_9P148": (bv4, dict(bg.STYLES["DA_Vehicle_ATGMCarrier"], wheel_r=0.52, axles=(1.45, -1.45), roof=1.98,
                                       hood=1.35, belt=1.25)),
    "DA_Vehicle_RUS_Ural4320": (bv4, dict(bg.STYLES["DA_Vehicle_SupplyTruck"], wheel_r=0.55, axles=(2.55, -1.25, -2.6),
                                          cab=2.0, cab_h=2.8)),
    "DA_Vehicle_RUS_ATZ5": (bv4, dict(bg.STYLES["DA_Vehicle_FuelTruck"], wheel_r=0.55, axles=(2.55, -1.25, -2.6),
                                      cab=2.0, cab_h=2.8)),
    "DA_Vehicle_RUS_UAZ452A": (bv4, dict(bg.STYLES["DA_Vehicle_Ambulance"], wheel_r=0.38, axles=(1.40, -1.40), cab=1.3,
                                         cab_h=2.09)),
    "DA_Vehicle_RUS_BREM1": (bv4, dict(bg2.STYLES["DA_Vehicle_Recovery"], wheel_r=0.37, track_w=0.58, deck=1.30)),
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
