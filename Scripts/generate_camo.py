"""Eigene Tarnmuster erzeugen (Kapitel FM, FM-1).

Die Muster sind prozedural aus Rauschen erzeugt und keinem Originalmuster nachgebildet (Entscheidung des Benutzers
2026-11-12, docs/CONCEPT_MODELS.md §6/§9). Sie aehneln nur einer Gattung:
  - Flecken:  vier Farben in rundlichen, verzogenen Flecken (Waldmuster-Gattung)
  - Dreifarb: drei Farben in grossen, weichen Feldern (Dreifarbanstrich-Gattung)
  - Digital:  vier Farben in Pixelbloecken (Digitalmuster-Gattung)

Ausgabe je Muster eine kachelbare RGBA-PNG (512 x 512) in Data/Art/Camo/:
  R, G, B = Maske der Farben 1, 2, 3 (ueber Farbe 0, die ueberall darunter liegt)
  A       = feines Rauschen (Werkstoff: bricht die Kante von Schmutz und Abrieb auf)
Die Farben selbst stehen NICHT im Bild, sondern je Nation in den Daten (Data/Real/nations.csv) - so teilt sich ein
Muster mehrere Anstriche.

Reproduzierbar: fester Startwert je Muster. Kein Fremdpaket noetig (nur zlib/struct aus der Standardbibliothek).
Aufruf: python -I Scripts/generate_camo.py
"""

import os
import random
import struct
import zlib

SIZE = 512
OUT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "Data", "Art", "Camo")


class TileNoise:
    """Kachelbares Wertrauschen: Gitter mit Periode, weich interpoliert."""

    def __init__(self, period, seed):
        rnd = random.Random(seed)
        self.period = period
        self.values = [rnd.random() for _ in range(period * period)]

    def at(self, x, y):
        # x, y in Gitterzellen (0..period); die Periode macht das Muster kachelbar
        p = self.period
        x0, y0 = int(x) % p, int(y) % p
        x1, y1 = (x0 + 1) % p, (y0 + 1) % p
        fx, fy = x - int(x), y - int(y)
        sx, sy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
        v = self.values
        a = v[y0 * p + x0] + (v[y0 * p + x1] - v[y0 * p + x0]) * sx
        b = v[y1 * p + x0] + (v[y1 * p + x1] - v[y1 * p + x0]) * sx
        return a + (b - a) * sy


class Fbm:
    """Summe mehrerer Oktaven; alle Perioden teilen SIZE, damit die Kachel nahtlos bleibt."""

    def __init__(self, base_period, octaves, seed, gain=0.5):
        self.layers = [TileNoise(base_period * (2 ** o), seed * 101 + o) for o in range(octaves)]
        self.gain = gain

    def at(self, u, v):
        # u, v in 0..1 (eine Kachel)
        total, amp, norm = 0.0, 1.0, 0.0
        for layer in self.layers:
            total += layer.at(u * layer.period, v * layer.period) * amp
            norm += amp
            amp *= self.gain
        return total / norm


def thresholds(values, fractions):
    """Schwellen so, dass die Klassen ungefaehr die gewuenschten Anteile haben (Quantile)."""
    ordered = sorted(values)
    out, acc = [], 0.0
    for f in fractions[:-1]:
        acc += f
        out.append(ordered[min(int(acc * len(ordered)), len(ordered) - 1)])
    return out


def classify(value, cuts):
    k = 0
    while k < len(cuts) and value >= cuts[k]:
        k += 1
    return k


def make_pattern(kind, seed):
    # Je Farbe 1..3 ein eigenes Rauschfeld; die Farben liegen in Schichten uebereinander (spaetere deckt fruehere).
    # Eigene Felder statt Schwellen auf EINEM Feld: sonst liegen die Farben wie Hoehenlinien ineinander.
    coverage = {"Flecken": [0.5, 0.36, 0.22], "Dreifarb": [0.45, 0.3], "Digital": [0.45, 0.33, 0.2]}[kind]
    base_period = {"Flecken": 4, "Dreifarb": 2, "Digital": 4}[kind]
    fields = [Fbm(base_period, 4, seed + 41 * k) for k in range(len(coverage))]
    warp_x = Fbm(3, 3, seed + 7)
    warp_y = Fbm(3, 3, seed + 13)
    fine = Fbm(32, 3, seed + 29)
    block = 8 if kind == "Digital" else 1
    strength = 0.2 if kind == "Flecken" else 0.15 if kind == "Dreifarb" else 0.1
    values = [[] for _ in coverage]
    for y in range(SIZE):
        for x in range(SIZE):
            # Digital: je Block ein Wert (Blockmitte), sonst je Bildpunkt
            bx = (x // block) * block + block * 0.5 if block > 1 else x
            by = (y // block) * block + block * 0.5 if block > 1 else y
            u, v = bx / SIZE, by / SIZE
            # Verzerrung macht aus runden Flecken unregelmaessige, laengliche Formen
            wu = (u + (warp_x.at(u, v) - 0.5) * strength) % 1.0
            wv = (v + (warp_y.at(u, v) - 0.5) * strength) % 1.0
            for k, field in enumerate(fields):
                values[k].append(field.at(wu, wv))
    # Schwelle je Feld: Anteil "coverage" liegt darueber
    cuts = [thresholds(vals, [1.0 - c, c])[0] for vals, c in zip(values, coverage)]
    pixels = bytearray()
    for y in range(SIZE):
        row = bytearray([0])  # PNG-Filter "keiner"
        for x in range(SIZE):
            k = 0
            for layer in range(len(coverage)):
                if values[layer][y * SIZE + x] >= cuts[layer]:
                    k = layer + 1
            r = 255 if k == 1 else 0
            g = 255 if k == 2 else 0
            b = 255 if k == 3 else 0
            a = int(max(0.0, min(1.0, fine.at(x / SIZE, y / SIZE))) * 255)
            row += bytes((r, g, b, a))
        pixels += row
    return bytes(pixels)


def write_png(path, raw):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", SIZE, SIZE, 8, 6, 0, 0, 0)  # 8 Bit, RGBA
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for kind, seed in (("Flecken", 11), ("Dreifarb", 23), ("Digital", 37)):
        path = os.path.join(OUT_DIR, "T_Camo_{}.png".format(kind))
        write_png(path, make_pattern(kind, seed))
        print("geschrieben:", path)


if __name__ == "__main__":
    main()
