"""Kapitel NP (2026-12-09): Modelle der Ukraine und Polens.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles12.py -- [--nation UKR] [--only DA_Vehicle_UKR_T64BV] [--missing]

Fahrzeuge, Masse und Modellvorlage: Scripts/make_np_data.py (VEHICLE_ROWS, Spalte style = Modul, Stil einer vorhandenen
Familie, Abweichungen). Masse aus Data/Art/Vehicles/models.csv. Gebaut wird mit dem Bauablauf der Familie
(build_vehicles10.build). Formen GATTUNGSTYPISCH und frei gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen.
"""

import os
import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
sys.path.insert(0, "D:/MilSimClaude/Scripts")
import milkit as mk  # noqa: E402
import build_vehicles10 as b10  # noqa: E402
import make_np_data as np_  # noqa: E402

# Zusaetzliche Sockets (nur Lagepunkte), wenn die Typvorlage mehr Stationen verlangt als die Familie liefert
b10.EXTRA_SOCKETS.update({
    # Moertraeger: zwei Stationen (Moerser, MG) auf 8x8-Familien mit einer
    "DA_Vehicle_UKR_BTR3M2": {"Gun_1": ("Gun_0", (-0.4, 0.45, 0.25)), "Muzzle_1": ("Muzzle_0", (-0.4, 0.45, 0.25))},
    "DA_Vehicle_POL_RakM120": {"Gun_1": ("Gun_0", (-0.4, 0.45, 0.25)), "Muzzle_1": ("Muzzle_0", (-0.4, 0.45, 0.25))},
    # Panzerabwehr-Traeger: zweite Station (Lenkflugkoerper) auf leichter Familie mit einer
    "DA_Vehicle_UKR_StugnaNovator": {"Gun_1": ("Gun_0", (-0.6, 0.0, 0.15)), "Muzzle_1": ("Muzzle_0", (-0.6, 0.0, 0.15))},
    "DA_Vehicle_POL_HMMWVSpike": {"Gun_1": ("Gun_0", (-0.6, 0.0, 0.15)), "Muzzle_1": ("Muzzle_0", (-0.6, 0.0, 0.15))},
})


def main():
    nation = mk.arg("--nation", "")
    only = mk.arg("--only", "")
    for code, rows in np_.VEHICLE_ROWS.items():
        if nation and code != nation:
            continue
        for v in rows:
            if only and v["id"] != only:
                continue
            if mk.flag("--missing") and os.path.exists("D:/MilSimClaude/Data/Art/Vehicles/Source/{}.fbx".format(v["id"])):
                continue
            b10.build(v)


if __name__ == "__main__":
    main()
