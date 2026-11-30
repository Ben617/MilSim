"""Kapitel KG (KG-S2): die mit fix_vehicle_dimensions.py korrigierten Rechenmasse in die Quelltabellen
Data/Real/vehicles.csv, aircraft.csv und ships.csv uebernehmen (Spalten length_m, width_m, height_m), damit ein
spaeterer Lauf von import_real_data.py dieselben Werte schreibt. Nur Zeilen und Achsen aus
Saved/Reports/VehicleDimensions.csv; alles andere bleibt Zeichen fuer Zeichen.

Ausfuehren (ohne Editor): python Scripts/Python/fix_vehicle_dimensions_csv.py
"""

import csv
import io
import os

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
COLUMNS = {"x": "length_m", "y": "width_m", "z": "height_m"}


def main():
    changes = {}
    with open(os.path.join(ROOT, "Saved/Reports/VehicleDimensions.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f, delimiter=";"):
            changes[row["id"]] = {axis: float(row[axis]) / 100.0 for axis in row["achsen"].split("+")}
    total = 0
    for name in ("vehicles.csv", "aircraft.csv", "ships.csv"):
        path = os.path.join(ROOT, "Data/Real", name)
        raw = open(path, encoding="utf-8", newline="").read()
        newline = "\r\n" if "\r\n" in raw else "\n"
        lines = raw.split(newline)
        header = next(csv.reader([lines[0]]))
        out = [lines[0]]
        for line in lines[1:]:
            if not line:
                out.append(line)
                continue
            cells = next(csv.reader([line]))
            fix = changes.get(cells[0])
            if fix:
                for axis, value in fix.items():
                    column = COLUMNS[axis]
                    if column in header:
                        cells[header.index(column)] = "{:.2f}".format(value)
                buffer = io.StringIO()
                csv.writer(buffer, lineterminator="").writerow(cells)
                line = buffer.getvalue()
                total += 1
            out.append(line)
        open(path, "w", encoding="utf-8", newline="").write(newline.join(out))
    print("Quelltabellen: {} Zeilen angepasst".format(total))


main()
