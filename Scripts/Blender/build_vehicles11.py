"""Kapitel NV (NV-M1/NV-M2, 2026-12-06): Modelle der Luftverteidigung aller sechs Staaten.

Ausfuehren (Blender 4.2 LTS):
  D:/Blender/blender.exe -b --factory-startup -P D:/MilSimClaude/Scripts/Blender/build_vehicles11.py -- [--nation RUS] [--only DA_Vehicle_RUS_S400TEL] [--missing]

Fahrzeuge, Masse und Modellvorlage: Scripts/make_nv_data.py (VEHICLES, Spalte style = Modul, Stil einer vorhandenen
Familie, Abweichungen). Masse aus Data/Art/Vehicles/models.csv. Gebaut wird mit dem Bauablauf der Familie
(build_vehicles10.build). Formen GATTUNGSTYPISCH und frei gestaltet - keine Herstellerzeichnungen, keine Hoheitszeichen.
"""

import os
import sys

sys.path.insert(0, "D:/MilSimClaude/Scripts/Blender")
sys.path.insert(0, "D:/MilSimClaude/Scripts")
import milkit as mk  # noqa: E402
import build_vehicles10 as b10  # noqa: E402
import make_nv_data as nv  # noqa: E402


# Zusaetzliche Sockets (nur Lagepunkte): Pantsir auf der Tor-Familie hat einen Sitz weniger als die Vorlage Flakpanzer
b10.EXTRA_SOCKETS.update({
    "DA_Vehicle_RUS_PantsirS1": {"Seat_2": (None, (2.5, -0.6, 2.2))},
    # NV-M5: Wiesel-2-Moerser - Vorlage Moertraeger mit zwei Stationen (Moerser, MG) auf der Wiesel-Familie mit einer
    "DA_Vehicle_DEU_Wiesel2Mrs": {"Gun_1": ("Gun_0", (-0.3, 0.35, 0.2)), "Muzzle_1": ("Muzzle_0", (-0.3, 0.35, 0.2))},
})


def main():
    nation = mk.arg("--nation", "")
    only = mk.arg("--only", "")
    for code, rows in nv.VEHICLES.items():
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
