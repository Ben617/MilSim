# Kapitel LA – Landschaftsgrafik: Wiesen, Felder, Ufer und Flüsse

Stand: 2026-11-13. Auftrag des Benutzers: „Grafik für Wiesen, Felder, Ufer und Flüsse besser“ (Kapitel 1 der Reihe
Landschaft → Stadtgenerierung → Brücken).

## 1 Ausgangslage

- Das Gelände (`AMilTerrainActor`) ist ein prozedurales Netz je Kachel. Die Farbe kommt allein aus der
  Eckpunktfarbe (`MilSim::WorldPreview::SurfaceColorAt`). `M_MilTerrain` zeigt sie matt an, ohne Textur.
- Wiese: eine einzige Farbe. Acker: zwei Töne im Wechsel als 12-m-Streifen, über die ganze Karte gleich.
- Flüsse und Seen: Das Bett ist ins Höhenfeld geschnitten und blau gefärbt. **Es gibt keine Wasserfläche.** Das
  Wasser ist ein blauer Graben.
- Ufer: Ein Übergang fehlt. Grün stößt hart an Blau.
- Vegetation: Bäume und Büsche aus der Landnutzung (GR-M5). Gras gibt es nicht.

## 2 Grundsätze

- **Nur Darstellung.** Simulation, Untergrund, Sicht und Geschwindigkeit bleiben unverändert (wie GR-M5).
- **Keine fremden Inhalte.** Texturen werden per Skript erzeugt (Rauschen, Normalen), Gras per Blender-Skript.
- **Reproduzierbar und kachelunabhängig.** Farbe und Streuung hängen nur vom Weltort ab, nicht von der Kachel.
- **Budget:** Messung mit `MilSimPerf.GraphicsForest` und Grafikstufen. Gras nur nah und abschaltbar.

## 3 Bausteine (Meilensteine)

| Nr. | Inhalt |
|---|---|
| LA-M1 | **Geländefarbe 2.0** (`MilSim::TerrainLook`): Wiese mit großflächigem Farbwechsel (Rauschen, satt/trocken, Flecken), dunkler am Waldrand; Felder als **Schläge** (Parzellen ~150 × 90 m, je Schlag eigene Richtung und Frucht: gepflügt mit Furchen, Getreide gold, grüne Saat, Raps, Stoppel); **Uferband** (bis 8 m vom Wasser feuchter, dunkler Boden, dann Kies/Schlamm am Wasser); Eckpunkt-Alpha = Nässe |
| LA-M2 | **Geländematerial 2.0** (`M_MilTerrain`): Feinrauschen in zwei Maßstäben (Weltkoordinaten, erzeugte Textur `T_TerrainNoise`) gegen die glatten Eckpunktfarben; Rauheit aus der Nässe (Ufer glänzt) |
| LA-M3 | **Wasserfläche** für Flüsse, Seen und Meer: eigener Netzteil je Kachel auf dem Wasserspiegel (`WaterDepthAt` bzw. `SeaLevel`), Eckpunktfarbe nach Tiefe (flach bräunlich-grün, tief dunkelblau), Material `M_MilWater` deckend mit bewegten Normalen (erzeugte Normalenkarte, Fließrichtung bei Flüssen) |
| LA-M4 | **Gras und Uferpflanzen**: Grasbüschel (Blender) auf Wiese, Schilf am Ufer; Regel bekommt eigene Sichtweite (`CullDistance`), Dichte nach Grafikstufe |
| LA-M5 | Abschluss: Bilder (Talkarte, erzeugte Welt), Messung, Doku |

## 4 Stand (2026-11-13)

LA-M1 bis LA-M5 umgesetzt.

- `MilSim::TerrainLook` (`MilTerrainLook.h`) liefert die Farben, `AMilTerrainActor` nutzt sie je Eckpunkt.
- `create_landscape_content.py` erzeugt `T_TerrainNoise`, `T_WaterNormal`, `M_MilTerrain` 2.0 und `M_MilWater`.
- Die Wasserfläche ist Netzteil 1 jeder Kachel (`BuildWater`).
- Gras und Schilf kommen aus `build_vegetation.py`, die Regeln haben eine eigene Sichtweite (`CullDistance`).
- Tests: `MilSim.Core.TerrainLook`, `MilSim.Game.LandscapeWater`, Bilder `MilSimPerf.Landscape`.

**Wasserspiegel (Befund):** `WaterDepthAt` nimmt das niedrigste Ufer bis 32 m weit. Im Gefälle ist das oft das Ufer
flussabwärts, dann ergibt sich Tiefe 0. Die Darstellung nimmt darum das niedrigste Ufer im Umkreis von 12 m. Die
Simulation (Boote) rechnet unverändert.

**Talkarte (Befund und Korrektur):** Das Schlammfeld war nach dem Bach gemalt und überschrieb ihn auf ~3 km. Dort war
der Bach für die Simulation Schlamm, also durchwatbar, und hatte keine Wasserfläche. In `create_world_handmade.py`
wird der Schlamm jetzt vor dem Bach gemalt.

## 5 Offene Punkte / Platzhalter

- Uferbefestigung, Wellen am Meer, Schaum und Kielwasser: nicht in diesem Kapitel.
- Gras biegt sich nicht (keine Windanimation) – PLATZHALTER.
- Die Feldfrüchte sind Farben, keine Pflanzenmodelle.
