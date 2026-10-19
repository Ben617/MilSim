# CONCEPT_WORLD.md – Kapitel W: Weltbau und Weltgenerierung

Stand: 2026-10-19. **Detailkonzept, Entscheidungen §9 offen.** Auftrag des Benutzers (2026-10-19): „Erarbeite ein Konzept für a. den Weltbau und b. die Weltgenerierung (automatisch).“ Bezug: Phase 7 (große Karte, `docs/ROADMAP.md`), Strukturen (`docs/CONCEPT_STRUCTURES.md`, `CONCEPT_STRUCTURES2.md`), Menü (`docs/CONCEPT_MENU.md`: Kartenwahl und „Karte generieren“).

## 1. Ausgangslage

- Alle Karten sind flache Platzhalter-Ebenen (bis 2,4 km), per Python-Skript gebaut: Bodenplatte, Untergrund-Volumen (Straße, Wald, Schlamm, Wasser, Schnee), Bauwerke und Ortschaftsbausteine, Spawner, ein Navmesh über die ganze Fläche.
- Systeme sind auf flaches Gelände ausgelegt (Freiraum-Cache 2D, Höhenlinien nur über Navmesh-Projektion); Untergrund über Volumen, nicht über Landschaftsmaterialien.
- Installierte Engine (5.7.4) bringt mit: **Landscape**, **World Partition**, **PCG** (Procedural Content Generation, inkl. Python-Interop), **Water**/**Landmass** (experimentell), **ProceduralMeshComponent**.

## 2. Ziel

- **a. Weltbau:** große, zusammenhängende Karten (Vorschlag 8 × 8 km als erste Stufe, später 20 × 20 km) mit Höhenrelief, Gewässern, Straßennetz, Ortschaften, Wald, Feldern und Hecken – von Hand gestaltbar mit Werkzeugen im Editor, aus denselben Bausteinen wie die generierten Karten.
- **b. Weltgenerierung:** Karten aus wenigen Parametern (Größe, Geländetyp, Besiedlung, Startwert) automatisch erzeugen – reproduzierbar (gleicher Startwert = gleiche Karte), spielbar (Aufstellungsräume, Ziele, Navmesh) und im Menü wählbar.

## 3. Grundsatzentscheidung: Weltbeschreibung als Daten

Weltbau und Weltgenerierung erzeugen beide eine **Weltbeschreibung** (`UMilWorldDescription`, Data Asset bzw. JSON):

- Höhenfeld (Raster, z. B. 2 m Auflösung, als 16-Bit-Bild),
- Flächenkarte (Untergrund je Zelle: Feld, Wiese, Wald, Sumpf, Schnee, Wasser, Siedlung),
- Gewässer (Flüsse als Linienzüge mit Breite und Tiefe, Seen als Flächen, Furten),
- Straßennetz (Linienzüge mit Klasse, Brücken an Kreuzungen mit Gewässern),
- Siedlungen (Bausteine bzw. generierte Gebäude mit Ort und Ausrichtung),
- Einzelobjekte (Hecken, Mauern, Masten, Wracks), Wälder als Flächen,
- Spielinformation: Aufstellungsräume, Ziele, Name, Vorschaubild.

Aus der Weltbeschreibung baut ein **Weltbauer** die spielbare Karte: Landscape (Höhen, Materialschichten), Bauwerke (`AMilStructureActor`), Untergrund (Flächenkarte statt einzelner Volumen), Navmesh, `UMilMapInfo` für das Menü. Vorteil: Hand-Karten und generierte Karten nutzen denselben Weg; Generator und Weltbauer sind getrennt testbar.

## 4. a. Weltbau (von Hand)

- **Werkzeug im Editor:** Python-/Editor-Utility-Werkzeuge auf Basis der Weltbeschreibung:
  - Höhen: Landscape-Werkzeuge der Engine (Formen, Glätten, Erosion) bzw. Import eines Höhenbilds.
  - Straßen und Flüsse: Splines zeichnen (Klasse/Breite wählen), Brücken entstehen an Kreuzungen automatisch.
  - Ortschaften: Bausteine bzw. Gebäudegenerator (`CONCEPT_STRUCTURES2.md` §7) entlang von Straßen setzen.
  - Wald/Felder/Hecken: Flächen malen (Flächenkarte), Bewuchs per PCG streuen.
  - Spielinformation: Aufstellungsräume und Ziele als Rechtecke setzen.
- **Prüfwerkzeug:** Karte validieren (Navmesh vollständig, Aufstellungsräume erreichbar, Brücken tragfähig, keine Gebäude im Wasser), Vorschaubild erzeugen.
- **Später im Spiel:** einfacher Szenario-Editor (Phase 7) auf derselben Weltbeschreibung (Objekte setzen, Räume ändern), nicht Höhen formen.

## 5. b. Weltgenerierung (automatisch)

Pipeline aus Schritten, jeder mit eigenem Startwert-Zweig (reproduzierbar, einzeln testbar):

1. **Relief:** Höhen aus mehrlagigem Rauschen (fraktal), Geländetyp bestimmt Amplitude und Form (Flachland, Hügelland, Mittelgebirge, Küste); einfache hydraulische Erosion für glaubwürdige Täler.
2. **Gewässer:** Quellen in Höhenlagen, Fluss folgt dem steilsten Abstieg zum Rand bzw. See (Senken füllen); Flussbreite wächst mit dem Einzugsgebiet; Seen in Senken; Furten an flachen Stellen.
3. **Siedlungsorte:** Kandidaten an günstigen Stellen (flach, nahe Wasser, nicht in Senken), Abstand zueinander nach Besiedlungsdichte; Größe (Weiler, Dorf, Kleinstadt) nach Zufall und Lage.
4. **Straßennetz:** Verbindungen zwischen Siedlungen (minimaler Spannbaum plus Zusatzkanten), Wegsuche über Kostenfeld (Steigung, Wasser teuer, Wald mittel), Brücken an Flusskreuzungen, Feldwege zu Höfen.
5. **Bebauung:** Ortsplan je Siedlung entlang der Straßen (Kern mit Kirche/Platz, Reihen, Höfe außen, Industrie am Rand), Gebäude aus dem Gebäudegenerator bzw. Bausteinen, Gärten/Mauern/Zäune.
6. **Landnutzung:** Wald nach Höhe, Steigung und Rauschen (geschlossene Waldstücke statt Einzelbäume), Felder in Parzellen mit Hecken an den Grenzen, Wiesen, Sumpf an Gewässern, Schnee nach Höhe/Jahreszeit.
7. **Spielinformation:** zwei gegenüberliegende Aufstellungsräume (erreichbar, offen, nicht in Ortschaften), Ziele (Siedlungen, Brücken, Höhen), Kartenname aus Silben.
8. **Bauen und Prüfen:** Weltbauer erzeugt die Karte; Validierung wie §4; bei Fehlern neuer Teil-Startwert für den betroffenen Schritt.

- **Ort der Generierung:** Vorschlag **im Editor bzw. als Commandlet** (Ergebnis wird als Karte gespeichert, Navmesh vorgebaut) – Generieren zur Laufzeit aus dem Menü braucht Navmesh zur Laufzeit (dynamisches Navmesh, mehrere Minuten bei 8 km) und ist eine spätere Stufe.
- **Werkzeuge:** Rechenschritte in C++ (`MilSimCore`, ohne Welt – testbar), Platzierung im Editor über PCG-Graphen (Bewuchs, Kleinobjekte) bzw. eigene Spawner; Landscape aus dem Höhenbild.

## 6. Auswirkungen auf die Simulation

- **Höhenrelief:** Sichtlinien über Gelände (Landscape-Kollision ist WorldStatic – Traces treffen sie bereits), Freiraum-Cache und Formationsprüfung mit Höhe (heute 2D), Fahrzeugsteigung (MaxSlope vorhanden), Hinterhangstellungen; Artillerie über Höhen (berechnete Flugbahnen vorhanden).
- **Untergrund aus der Flächenkarte:** schnelle Abfrage je Zelle statt Volumensuche (wichtig für Infanterie-Schnee/-Schlamm auf großen Karten).
- **World Partition und Streaming:** Simulation bleibt vollständig (alle Einheiten simuliert, Simulations-LOD wie bisher), nur Darstellung und Bauwerks-Actors werden gestreamt; Bauwerkszustand liegt im Pioniersystem (unabhängig vom Actor).
- **Navmesh:** gekachelt, je Agent (Infanterie, Rad, Kette); Bauzeit für 8 km messen; Sperren/Trümmer ändern Kacheln zur Laufzeit wie bisher.
- **Leistung:** neue Lastfälle auf einer generierten 8-km-Karte (Bewegung über Relief, Gefecht in Ortschaft und Wald).

## 7. Meilensteine (Vorschlag)

Voraussetzung: Strukturen H2 (Straßennetz, Gewässer, Gebäudegenerator). Teile von Phase 7 (P7-M1 große Karte) gehen in dieses Kapitel auf.

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| W-M1 Weltbeschreibung und Weltbauer | `UMilWorldDescription`, Weltbauer (Landscape aus Höhenfeld, Flächenkarte, Straßen, Bauwerke, Navmesh, MapInfo); bisherige Testkarte als Beschreibung nachgebaut | Test: Beschreibung → spielbare Karte |
| W-M2 Relief in der Simulation | Höhe im Freiraum-Cache und in Formationen, Sicht über Gelände, Fahrzeugsteigung, Untergrund aus der Flächenkarte | Test: Hinterhang verdeckt, Steigung bremst |
| W-M3 Große Karte | World Partition, Streaming der Darstellung, gekacheltes Navmesh je Agent, 8 × 8 km Hand-Karte | Lastfall auf großer Karte |
| W-M4 Weltbau-Werkzeuge | Editor-Werkzeuge (Straßen/Flüsse zeichnen, Ortschaften setzen, Flächen malen, Räume/Ziele), Validierung, Vorschaubild | Sichttest: Karte bauen |
| W-M5 Generator: Relief und Wasser | Rauschen, Erosion, Flüsse, Seen, Furten (Core, Startwert) | Test: reproduzierbar, Flüsse fließen bergab |
| W-M6 Generator: Siedlungen und Straßen | Orte, Straßennetz mit Brücken, Bebauung | Test: alle Orte verbunden, Brücken an Kreuzungen |
| W-M7 Generator: Landnutzung und Spielinfo | Wald, Felder, Hecken, Schnee; Aufstellungsräume und Ziele; Validierung | Test: Räume erreichbar |
| W-M8 Abschluss | „Karte generieren“ im Menü (Commandlet im Hintergrund bzw. vorbereitete Startwerte), Lastfall auf generierter Karte, Doku | Tag `world` |

## 8. Leistung und Umfang

- 8 × 8 km bei 2 m Höhenraster = 4 000 × 4 000 Werte (32 MB als 16 Bit) – Landscape-Standardgrößen beachten.
- Gebäude: eine Kleinstadt ≈ 300–500 Gebäude; Bauwerke sind im Pioniersystem einfache Datensätze, die Actors werden gestreamt.
- Generierung als Commandlet: Ziel < 5 Minuten für 8 km inklusive Navmesh.

## 9. Offene Entscheidungen

1. **Kartengröße** der ersten Stufe: 8 × 8 km (Vorschlag) oder größer?
2. **Generierung im Editor/Commandlet** (Vorschlag) oder zur Laufzeit aus dem Menü (später, dynamisches Navmesh)?
3. **Geländetypen** der ersten Stufe: Flachland und Hügelland mit Flüssen und Dörfern (Vorschlag); Gebirge, Küste/Meer (Kapitel B), Stadt später?
4. **PCG der Engine** für Bewuchs und Kleinobjekte nutzen (Vorschlag) oder alles in eigenem C++?
5. **Reihenfolge:** nach Kapitel I, Menü und H2 (wie vom Benutzer vorgegeben) – Weltbau vor Weltgenerierung (Vorschlag)?
