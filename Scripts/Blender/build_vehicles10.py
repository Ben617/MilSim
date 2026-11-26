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
import build_vehicles6 as bv6  # noqa: E402
import build_vehicles7 as bv7  # noqa: E402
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
    # Kapitel NR: Moerser auf der Fuchs-Familie - die Vorlage Moertraeger hat zwei Stationen (Moerser, MG)
    "DA_Vehicle_CHN_PLL05": {"Gun_1": ("Gun_0", (-0.4, 0.45, 0.25)), "Muzzle_1": ("Muzzle_0", (-0.4, 0.45, 0.25))},
    "DA_Vehicle_FRA_MEPAC": {"Gun_1": ("Gun_0", (-0.4, 0.45, 0.25)), "Muzzle_1": ("Muzzle_0", (-0.4, 0.45, 0.25))},
    # CAESAR: MG auf dem Fahrerhaus (die Haubitze baut EXTRA_PARTS)
    "DA_Vehicle_FRA_CAESAR": {"Gun_1": (None, (2.6, 0.4, 3.45)), "Muzzle_1": (None, (3.2, 0.4, 3.45))},
}


def _caesar_gun(kit, sockets):
    """Kapitel NR: Haubitze 155 mm L/52 in Marschlage (Rohr nach vorn ueber dem Fahrerhaus), Wiege und Erdsporn am Heck.
    Gattungstypisch, frei gestaltet; im Spiel feuert sie in Fahrtrichtung (real nach hinten abgestuetzt)."""
    from mathutils import Vector
    breech = Vector((-3.3, 0.0, 2.75))
    kit.box("Wiege", breech + Vector((0.7, 0.0, -0.25)), (1.8, 0.75, 0.45), 0.02)
    kit.box("Lafette", Vector((-3.4, 0.0, 1.95)), (1.4, 1.9, 0.9), 0.03)
    kit.box("Erdsporn", Vector((-4.05, 0.0, 0.9)), (0.25, 2.1, 1.3), 0.02)
    kit.box("Rohrstuetze", Vector((1.6, 0.0, 2.55)), (0.25, 0.5, 0.35), 0.01)
    sockets["Gun_0"] = breech
    sockets["Muzzle_0"] = mk.gun_barrel(kit, "Haubitze", breech, 6.9, 155.0, sleeve=False, brake=True)


# Zusaetzliche Geometrie je Fahrzeug (Name -> Funktion(kit, sockets)), vor dem Abschluss gebaut
EXTRA_PARTS = {"DA_Vehicle_FRA_CAESAR": _caesar_gun}

_finish = mk.finish


def _finish_with_extra(kit, mid, sockets, pivots, *args, **kwargs):
    from mathutils import Vector
    if mid in EXTRA_PARTS:
        EXTRA_PARTS[mid](kit, sockets)
    for name, (ref, offset) in EXTRA_SOCKETS.get(mid, {}).items():
        if name not in sockets:
            base = sockets[ref] if ref else Vector((0.0, 0.0, 0.0))
            sockets[name] = Vector(base) + Vector(offset)
    return _finish(kit, mid, sockets, pivots, *args, **kwargs)


mk.finish = _finish_with_extra

MODULES = {"bv": bv, "bv3": bv3, "bv4": bv4, "bv5": bv5, "bv6": bv6, "bv7": bv7, "bg": bg, "bg2": bg2, "bn": bn, "bv8": bv8, "bv9": bv9}


def build(v):
    module_name, base, changes = v["style"]
    module = MODULES[module_name]
    style = None
    for m in (module, bv, bv3, bv4, bv5, bv6, bv7, bg, bg2, bn, bv8, bv9):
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
