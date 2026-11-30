"""Kapitel KG (KG-S2): Rechenmass der Fahrzeuge (Dimensions) auf das Bezugsmass aus Data/Art/Vehicles/models.csv setzen.

Grundlage ist die Massstabspruefung MilSim.Editor.ScaleCheck: Jede Zeile "pending" in Data/Art/scale_reference.csv
nennt ein Fahrzeug und eine Achse (Laenge/Breite/Hoehe), die ausserhalb der Spanne liegt. Diese Achse bekommt den
Wert aus models.csv. Die Sensorhoehe bleibt gleich: Aendert sich die Hoehe, wird MastHeight um den Unterschied
ausgeglichen (Augenhoehe = Dimensions.Z + MastHeight). Benutzerentscheidung 2026-11-30 ("Fahrzeugmasse korrigieren").

Schreibt die Aenderungen nach Saved/Reports/VehicleDimensions.csv. Die Quelltabellen Data/Real/*.csv fuehrt
fix_vehicle_dimensions_csv.py nach (damit import_real_data.py die Korrektur nicht zurueckdreht).

Ausfuehren (Editor geschlossen):
  UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript
      -script="D:/MilSimClaude/Scripts/Python/fix_vehicle_dimensions.py" -unattended -nopause -nosplash
"""

import csv
import os

import unreal

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
AXES = {"Laenge": "x", "Breite": "y", "Hoehe": "z"}


def log(msg):
    unreal.log("[MilSim] " + msg)


def pending_axes():
    result = {}
    with open(os.path.join(PROJECT, "Data/Art/scale_reference.csv"), encoding="utf-8") as f:
        for row in csv.reader(f, delimiter=";"):
            if len(row) > 2 and row[0] == "pending":
                axis = row[2].split("/")[0]
                if axis in AXES:
                    result.setdefault(row[1], set()).add(AXES[axis])
    return result


def reference():
    result = {}
    with open(os.path.join(PROJECT, "Data/Art/Vehicles/models.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f):
            try:
                result[row["id"]] = {"x": float(row["length_m"]) * 100.0, "y": float(row["width_m"]) * 100.0,
                                     "z": float(row["height_m"]) * 100.0}
            except (KeyError, ValueError):
                pass
    return result


def main():
    wanted = pending_axes()
    ref = reference()
    paths = {}
    for path in unreal.EditorAssetLibrary.list_assets("/Game/MilSim/Data", recursive=True, include_folder=False):
        name = path.split("/")[-1].split(".")[0]
        if name in wanted:
            paths[name] = path.split(".")[0]
    changes = []
    for name in sorted(wanted):
        if name not in paths or name not in ref:
            unreal.log_warning("[MilSim] {}: kein Asset oder kein Bezug - uebersprungen".format(name))
            continue
        asset = unreal.EditorAssetLibrary.load_asset(paths[name])
        if not isinstance(asset, unreal.MilVehicleDefinition):
            unreal.log_warning("[MilSim] {}: keine Fahrzeugdefinition".format(name))
            continue
        dims = asset.get_editor_property("dimensions")
        before = (dims.x, dims.y, dims.z)
        mast_before = asset.get_editor_property("mast_height")
        for axis in sorted(wanted[name]):
            setattr(dims, axis, round(ref[name][axis]))
        asset.set_editor_property("dimensions", dims)
        mast = mast_before
        if mast_before > 0.0 and dims.z != before[2]:
            mast = max(0.0, mast_before + before[2] - dims.z)
            asset.set_editor_property("mast_height", mast)
        unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False)
        changes.append([name, "{:.0f}".format(before[0]), "{:.0f}".format(before[1]), "{:.0f}".format(before[2]),
                        "{:.0f}".format(dims.x), "{:.0f}".format(dims.y), "{:.0f}".format(dims.z),
                        "{:.0f}".format(mast_before), "{:.0f}".format(mast), "+".join(sorted(wanted[name]))])
        log("{}: {:.0f} x {:.0f} x {:.0f} -> {:.0f} x {:.0f} x {:.0f} cm".format(name, *before, dims.x, dims.y, dims.z))
    out = os.path.join(PROJECT, "Saved/Reports/VehicleDimensions.csv")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f, delimiter=";")
        w.writerow(["id", "x_vorher", "y_vorher", "z_vorher", "x", "y", "z", "mast_vorher", "mast", "achsen"])
        w.writerows(changes)
    log("Fahrzeugmasse: {} Definitionen geaendert, Liste {}".format(len(changes), out))


main()
