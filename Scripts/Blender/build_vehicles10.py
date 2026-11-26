"""Kapitel NE (NE-M2 bis NE-M6, 2026-11-26): Fahrzeuge Grossbritanniens, Chinas und Frankreichs.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles10.py -- [--nation GBR] [--only DA_Vehicle_GBR_AS90] [--bake 2048] [--no-preview]

Welche Fahrzeuge, welche Masse und welche Modellvorlage: Scripts/make_nation_data.py (VEHICLE_ROWS, Spalte style =
Modul, Stil einer vorhandenen Familie, Abweichungen). Masse aus Data/Art/Vehicles/models.csv (vom Generator
geschrieben). Gebaut wird mit dem Bauablauf der jeweiligen Familie. Die Formen sind GATTUNGSTYPISCH und frei
gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen; Einzelheiten sind erfunden.
"""

import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
sys.path.insert(0, "D:/MilSimClaude/Scripts")
import milkit as mk  # noqa: E402
import build_vehicles as bv  # noqa: E402
import build_vehicles3 as bv3  # noqa: E402
import build_vehicles4 as bv4  # noqa: E402
import build_vehicles5 as bv5  # noqa: E402
import build_generic as bg  # noqa: E402
import build_generic2 as bg2  # noqa: E402
import build_naval_air as bn  # noqa: E402
import make_nation_data as nd  # noqa: E402

MODULES = {"bv": bv, "bv3": bv3, "bv4": bv4, "bv5": bv5, "bg": bg, "bg2": bg2, "bn": bn}


def build(v):
    module_name, base, changes = v["style"]
    module = MODULES[module_name]
    style = None
    for m in (module, bv, bv3, bv4, bv5, bg, bg2, bn):
        if base in m.STYLES:
            style = m.STYLES[base]
            break
    if style is None:
        raise RuntimeError("Modellvorlage {} fehlt".format(base))
    module.STYLES[v["id"]] = dict(style, **changes)
    module.build(v["id"])


def main():
    nation = mk.arg("--nation", "")
    only = mk.arg("--only", "")
    for code, rows in nd.VEHICLE_ROWS.items():
        if nation and code != nation:
            continue
        for v in rows:
            if only and v["id"] != only:
                continue
            build(v)


if __name__ == "__main__":
    main()
