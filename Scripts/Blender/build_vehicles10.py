"""Kapitel NE (NE-M2 bis NE-M6, 2026-11-26): Fahrzeuge Grossbritanniens, Chinas und Frankreichs.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles10.py -- [--nation GBR] [--only DA_Vehicle_GBR_AS90] [--missing] [--bake 2048] [--no-preview]

Welche Fahrzeuge, welche Masse und welche Modellvorlage: Scripts/make_nation_data.py (VEHICLE_ROWS, Spalte style =
Modul, Stil einer vorhandenen Familie, Abweichungen). Masse aus Data/Art/Vehicles/models.csv (vom Generator
geschrieben). Gebaut wird mit dem Bauablauf der jeweiligen Familie. Die Formen sind GATTUNGSTYPISCH und frei
gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen; Einzelheiten sind erfunden.
"""

import os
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
import build_vehicles8 as bv8  # noqa: E402
import build_vehicles9 as bv9  # noqa: E402
import make_nation_data as nd  # noqa: E402

# Zusaetzliche Waffenplaetze, die die Familie nicht liefert (Typvorlage verlangt mehr Stationen). Je Eintrag:
# Name -> (Bezugs-Socket oder None, Versatz in m). Nur Sockets, keine Geometrie (PLATZHALTER).
EXTRA_SOCKETS = {
    # VBCI: Schuetzenpanzer mit drei Stationen (Kanone, Koax, Lenkflugkoerper) auf der 8x8-Familie mit einer Station
    "DA_Vehicle_FRA_VBCI": {"Gun_1": ("Gun_0", (0.0, 0.25, 0.0)), "Muzzle_1": ("Muzzle_0", (0.0, 0.25, 0.0)),
                            "Gun_2": ("Gun_0", (0.0, -0.30, 0.15)), "Muzzle_2": ("Muzzle_0", (0.0, -0.30, 0.15))},
    # CAESAR: Haubitze und MG auf dem Lkw (Geschuetz NICHT nachgebildet)
    "DA_Vehicle_FRA_CAESAR": {"Gun_0": (None, (-2.6, 0.0, 2.9)), "Muzzle_0": (None, (1.4, 0.0, 2.9)),
                              "Gun_1": (None, (2.6, 0.4, 3.45)), "Muzzle_1": (None, (3.2, 0.4, 3.45))},
}

_finish = mk.finish


def _finish_with_extra(kit, mid, sockets, pivots, *args, **kwargs):
    from mathutils import Vector
    for name, (ref, offset) in EXTRA_SOCKETS.get(mid, {}).items():
        if name not in sockets:
            base = sockets[ref] if ref else Vector((0.0, 0.0, 0.0))
            sockets[name] = Vector(base) + Vector(offset)
    return _finish(kit, mid, sockets, pivots, *args, **kwargs)


mk.finish = _finish_with_extra

MODULES = {"bv": bv, "bv3": bv3, "bv4": bv4, "bv5": bv5, "bg": bg, "bg2": bg2, "bn": bn, "bv8": bv8, "bv9": bv9}


def build(v):
    module_name, base, changes = v["style"]
    module = MODULES[module_name]
    style = None
    for m in (module, bv, bv3, bv4, bv5, bg, bg2, bn, bv8, bv9):
        if base in m.STYLES:
            style = m.STYLES[base]
            break
    if style is None:
        raise RuntimeError("Modellvorlage {} fehlt".format(base))
    if isinstance(style, tuple):
        # build_vehicles8/9: (Bauablauf-Modul, Formwerte)
        module, style = style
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
            if mk.flag("--missing") and os.path.exists("D:/MilSimClaude/Data/Art/Vehicles/Source/{}.fbx".format(v["id"])):
                continue  # --missing: nur Fahrzeuge ohne Modell bauen
            build(v)


if __name__ == "__main__":
    main()
