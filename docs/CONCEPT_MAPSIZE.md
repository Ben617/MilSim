# Kapitel KG – Größere Karten (Konzept, freigegeben 2026-11-29)

Vorgemerkt vom Benutzer am 2026-11-27 („Kartengröße später nochmals erhöhen“), freigegeben zur Konzeptarbeit am
2026-11-27. **Freigegeben am 2026-11-29** mit den Antworten in §6 und dem zusätzlichen Abschnitt Maßstabstreue (§7).

## 1. Ausgangslage

| Was | Heute |
|---|---|
| Menügefecht (Generator zur Laufzeit) | 1–8 km je Seite (`SMilMainMenu`, Regler Breite/Tiefe); Höhenraster 8 m bis 25 km², darüber 16 m (`MilScenarioSetup.cpp`) |
| Gefecht aus der Weltkarte (`docs/CONCEPT_BATTLE_INTERFACE.md`) | Gefechtsraum 1,5–8 km Durchmesser, `FMilBattleMap::SizeMetersX/Y` |
| Große Hand-Karte | `L_World_Brigade` 20 × 40 km, Höhenraster 16 m, Lastfall `MilSimPerf.World` (Mech 8,34 / 12,84 ms) |
| Gelände | Streaming in Kacheln um die Rufer (Einheitenhaufen und Blickpunkt), Vegetation nur auf nahen Kacheln |
| Navmesh | nur um die Navigations-Rufer, Kachelgröße wächst mit der Karte (`UMilNavigationSystem::ConfigureInvokerNavMesh`), Fernwege über das Kostenraster |
| Bauwerke | **alle als Actor**, auch weit weg; nicht gestreamt |
| Straßen | je Straße ein Actor mit Band (ZG-M7), Leitpfosten und Schildern (ZG-M9), Abschnitte zu 400 Reihen |
| Generator | 20 × 40 km „nicht durchgerechnet“ (`docs/CONCEPT_WORLD.md` §18); Erosion auf großen Karten gedeckelt |

Die Technik für große Karten ist also da (Kapitel W). Was fehlt, ist der Weg dahin **zur Laufzeit aus dem
Generator**, und es fehlt, was erst mit der Fläche wächst.

## 2. Was mit der Fläche wächst

Bei 20 × 40 km statt 8 × 8 km ist die Fläche 12,5-mal so groß:

1. **Generierungszeit**: Erosion (Tropfen je km², gedeckelt), Senken füllen, Abfluss, Orte, Straßennetz über
   das Kostenfeld. Heute im Spiel-Thread vor dem Laden.
2. **Bauwerke**: 0,15 Orte je km² → rund 120 Orte zu 50–300 Häusern = **bis 36 000 Bauwerk-Actors**. Jeder hat
   Bauteilsätze, Navmesh-Box und Anmeldung im Pioniersystem. Das ist das größte Risiko, gemessen ist es nicht.
3. **Straßen**: Band, Leitpfosten (alle 50 m beidseits), Schilder. Bei einigen hundert km Straße sind es
   zehntausende Pfosten. Instanzen sind billig, aber das Band jeder Straße wird auf der ganzen Länge gebaut.
4. **Speicher**: Höhenfeld 16 m bei 20 × 40 km = 1 250 × 2 500 Werte (unkritisch), Flächenkarte, Kostenraster.
5. **Spielstand**: Eine erzeugte Welt liegt gepackt im Spielstand (SL-M2), dazu alle Bauwerkzustände.
6. **Oberfläche**: Minikarte und Lagekarte (Bildauflösung), Kamera-Bewegungsbereich, Aufstellungszonen,
   Karteneditor (Vorschaubild).
7. **KI**: Reichweiten der Lagebeurteilung und der Strategie sind nach Gefechtsbreiten bemessen
   (`docs/CONCEPT_WORLD.md` §10). Auf größeren Karten müssen die Verbände sich erst finden.

## 3. Ziel

Die Kartengröße im Menü **und** in der Gefechtsschnittstelle auf **20 × 40 km** anheben (§6). Dabei gelten:

- **Ladezeit** aus dem Menü unter 2 Minuten (Vorgabe aus `docs/CONCEPT_WORLD.md` §8), mit Fortschrittsanzeige.
- **Simulation**: Lastfälle auf der erzeugten großen Karte im Budget von `MilSimPerf.World`.
- **Bild**: kein Einbruch durch ferne Bauwerke und Straßen.
- Spielstände großer Karten unter 50 MB (PLATZHALTER, zu messen).
- Kleine Karten bleiben unverändert (gleicher Startwert = gleiche Karte wie bisher).

## 4. Meilensteine

| Meilenstein | Inhalt | Prüfung |
|---|---|---|
| **KG-M1 Messung** | Generator und Aufbau bei 8 × 8, 12 × 12, 20 × 20 und 20 × 40 km: Zeit je Schritt, Speicher, Zahl der Actors und Komponenten, Bild/s mit Grafik, Spielstandgröße | Bericht in `docs/PERFORMANCE.md`; legt fest, welche der folgenden Meilensteine nötig sind. **Erledigt 2026-11-29** (ohne Bild/s mit Grafik): Engpässe im Schritt und im Generator behoben; KG-M3 und KG-M4 nötig; Spielstand siehe Bericht |
| **KG-M2 Generator** | die gemessenen Engpässe beheben (Deckel und Stufen nach Fläche, ggf. Rechnen auf Hintergrund-Threads); Fortschrittsanzeige beim Laden | Zeit-Test je Größe; gleicher Startwert = gleiche Karte. **Erledigt 2026-11-30:** Raster im Generator (874 → 14 s bei 2 Orten/km²), Fortschritt über `MilSim::LoadProgress`, Anzeige `MilSim::LoadingScreen` (Spiel: Ladebildschirm, Editor: Fortschrittsdialog) |
| **KG-M3 Bauwerke streamen** (wenn KG-M1 es verlangt) | Bauwerke bleiben Datensätze im Pioniersystem; Actors entstehen nur auf den aufgebauten Geländekacheln und verschwinden mit ihnen (Zustand bleibt in den Daten) | Gefecht bitgleich mit und ohne Streaming; Lastfall. **Erledigt 2026-11-30, anders als geplant:** Bauwerke bleiben Actors. Die Messung zeigte als Speichertreiber den Bewuchs aller Kacheln; erzeugte Welten über 64 km² streamen jetzt das Gelände (`bStreamTerrain`, wie die Brigade-Karte). Bauwerke werden bis 8 km gezeichnet, Geländeobjekte bis 3 km (nur Bild). 20 × 40 km mit 0,15 Orten/km²: Aufbau 87 → 26 s, Speicher 11 → 2 GB |
| **KG-M4 Straßen** (wenn KG-M1 es verlangt) | Band, Pfosten und Schilder je Abschnitt nur nahe den Rufern | Bild/s, Test RoadRibbon/RoadJunction. **Zurückgestellt 2026-11-30:** Straßen kosten bei 20 × 40 km 6–27 s Aufbau und ~1–1,8 GB; das Ladeziel wird ohne diesen Meilenstein erreicht. **Bild/s gemessen 2026-11-30** (`MilSimPerf.GraphicsWorld`): ohne Einheiten 100–112 Bilder/s wie auf kleinen Karten, Grafikkarte ≤ 6 ms → für die Bildrate nicht nötig, bleibt zurückgestellt **Umgesetzt 2026-12-06** (Auftrag des Benutzers): Straßen in Abschnitte von rund 500 m geteilt; Band, Pfosten, Schilder und Fahrflächen je Abschnitt nur im Umkreis von 3 km um die Rufer (Abbau ab 3,75 km, Zeitbudget 4 ms je Schritt, nächster Abschnitt zuerst); nur auf Karten mit gestreamtem Gelände. Ergebnis §KG-M4 in `docs/PERFORMANCE.md` |
| **KG-M5 Menü, Oberfläche, Schnittstelle** | Grenzen der Regler bis 20 × 40 km, Aufstellungszonen, Minikarte/Lagekarte, Kamera; Gefechtsraum aus der Weltkarte bis 20 × 40 km (§5) | Tests Menü/Aufstellung/Gefechtsschnittstelle, Sichttest. **Erledigt 2026-11-30:** Regler 1–40 km, Fläche bis 800 km² (`MilSim::Scenario::ClampWorldArea`), Erwartung Orte/Gebäude/Aufbauzeit im Menü (`EstimateWorld`), Gefechtsseite nimmt bis 20 × 40 km an (Notiz in `CONCEPT_BATTLE_INTERFACE.md`). Aufstellungsräume, Minikarte und Kamera richten sich schon nach der Kartengröße. Sichttest offen |
| **KG-M6 Abschluss** | Lastfall auf der erzeugten großen Karte (Mech, Fight), alle Lastfälle, Doku | `MilSimPerf.World` auf erzeugter Karte |
| **KG-S1 Maßstab prüfen** (§7) | Bezugstabelle aller Objektarten, Prüfung der Modellmaße und Simulationsmaße gegen sie, Bericht | Test `MilSim.Editor.ScaleCheck`, Bericht `Saved/Reports/Scale.md`. **Erledigt 2026-11-30:** 1 264 Werte (Haltungen, Figuren, Bewuchs, Gebäude, Gräben, Hecke, Straßen, Bauwerksmodelle, Fahrzeuge); Tabelle `Data/Art/scale_reference.csv` |
| **KG-S2 Maßstab berichtigen** (§7) | Abweichungen aus KG-S1 in Blender-Skripten bzw. Daten beheben, Modelle neu einlesen | KG-S1 ohne Abweichung; Modellprüfung grün; Sichttest im Fotostudio. **Erledigt 2026-11-30** (Sichttest offen): Bewuchs-Skalierung (Nadelbaum 12,6 → 21 m, Gras, Weizen); Rechenmaß von 61 Fahrzeugen auf `models.csv` (Benutzer 2026-11-30, `Scripts/Python/fix_vehicle_dimensions.py`, Quelltabellen nachgeführt); 7 begründete Ausnahmen |

## 5. Grenzen

- Kein World Partition für erzeugte Karten: Gelände und Bauwerke streamen über die eigenen Kacheln
  (wie heute das Gelände).
- Keine neue Simulation: Gefecht, Wegplanung und KI bleiben, wie sie sind. Angepasst werden nur die
  Reichweiten, die an der Kartengröße hängen.
- Ränder der Gefechtsschnittstelle: Der Vertrag liegt im Modul `MilSimContract` und ist mit dem Branch
  `weltkarte` geteilt. Der Vertrag selbst kennt keine Obergrenze (`ValidateRequest` prüft nur ≥ 500 m), die
  Felder `SizeMetersX/Y` behalten ihre Bedeutung. Größer wird nur der erlaubte Bereich auf der Gefechtsseite. Das
  ist keine neue Schemaversion. Der Weltkarten-Strang erfährt es über die Notiz in
  `docs/CONCEPT_BATTLE_INTERFACE.md`.

## 6. Entscheidungen (Benutzer 2026-11-29)

1. **Zielgröße:** vorerst **20 × 40 km** wie die Brigade-Karte.
2. **Gefechtsschnittstelle:** **beide**, also das Menügefecht und der Gefechtsraum aus der Weltkarte.
3. **Ladezeit:** Bis 2 Minuten sind in Ordnung, **mit Fortschrittsanzeige**.
4. **Siedlungsdichte:** **abhängig vom Modifikator**. Es gilt der Regler „Orte je Quadratkilometer“ im Menü
   (`SettlementsPerSqKm`, 0–2) ohne eigene Ausdünnung. Bei großen Karten zeigt das Menü die erwartete Zahl der
   Orte und Gebäude, damit die Wahl bewusst fällt. KG-M1 misst den Aufbau bei der Vorgabe 0,15 und beim
   Höchstwert.

## 7. Maßstabstreue aller Objekte

**Warum hier:** Auf großen Karten schaut man von weit oben auf viele Objekte gleichzeitig. Ein zu großes Haus
neben einem zu kleinen Panzer, zu breite Straßen oder zu niedrige Bäume fallen dann sofort auf, und die Entfernungen
wirken falsch. Maßstab heißt in Unreal **1 Einheit = 1 cm**. Jedes Objekt soll in seinen echten Maßen erscheinen,
und das Bild soll zu den Maßen passen, mit denen die Simulation rechnet.

### 7.1 Zwei Maße je Objekt

- **Bildmaß:** die Hüllkiste des Modells, wie es im Spiel erscheint. Rotoren, Rohr und Aufbauten sind getrennt
  ausgewiesen.
- **Rechenmaß:** was die Simulation benutzt, etwa Länge und Breite des Fahrzeugs für Abstand, Kollision und
  Fußabdruck, die Höhe der Haltung (`FMilPostureModifiers::Height`) für Sicht und Treffer, die Geschosshöhe der
  Gebäude für die Plätze und die Grabentiefe für Deckung.
- Beide müssen zum **Bezugsmaß** passen, dem echten Maß mit Quelle. Wo es kein echtes Vorbild gibt (allgemeine
  Typen), gilt ein typisches Maß der Klasse.

### 7.2 Objektarten und Bezug

| Objektart | Bezugsmaß (Beispiele) | Quelle | heute geprüft |
|---|---|---|---|
| Fahrzeuge, Schiffe, Flugzeuge (real) | Länge, Breite, Höhe, Rohrlänge | `Data/Real/*.csv`, `Data/Art/Vehicles/models.csv` | Bildmaß gegen `models.csv` (5 %, Modellprüfung) |
| Fahrzeuge (allgemeine Typen) | typische Maße der Klasse | `models.csv` | wie oben; Rechenmaß nicht |
| Soldaten | stehend 1,80 m, kniend etwa 1,20 m, liegend etwa 0,40 m; Waffe etwa 1,0 m | Anthropometrie, Waffendaten | nein |
| Gebäude und Bauteilsatz | Geschoss 2,8–3,0 m, Tür 2,0 × 0,9 m, Fensterbrüstung 0,9 m, Dachneigung | Bauordnung bzw. typische Werte | nein |
| Feldbefestigung | Graben flach 0,8 m und tief 1,6–1,8 m, Brustwehr, Bunker, Kampfstände | Feldhandbücher | nein |
| Straßen | Fahrstreifen 3,0–3,5 m, Feldweg 3 m, Bankett, Leitpfosten 1,0 m Höhe alle 50 m, Schilder | Richtlinien (RAA/RAL) | nein |
| Brücken | Fahrbahnbreite, Geländer 1,0 m | wie Straßen | nein |
| Vegetation | Laubbaum 15–30 m, Nadelbaum 20–35 m, Busch 1–4 m, Hecke 1,5–2,5 m, Getreide 0,8–1,2 m, Mais 2–3 m | Forst und Landwirtschaft | nein |
| Bodenzeichen | Krater je Kaliber (z. B. 155 mm etwa 3–5 m), Fahrspuren je Spurweite | Waffenwirkung bzw. Fahrzeugdaten | nein |
| Nachschub und Sonstiges | Kisten, Fässer (Ø 0,58 m, 0,88 m), Tarnnetz, Container (6,06 m) | Normmaße | nein |

### 7.3 Prüfung (KG-S1)

- **Bezugstabelle** `Data/Art/scale_reference.csv`: je Objektart bzw. Asset das Bezugsmaß mit Spanne und Quelle.
  Fahrzeuge bleiben in `models.csv` und werden nicht doppelt geführt.
- **Editor-Prüfung** (`UMilModelEditorLibrary`, ohne Spiellogik):
  - liest die Hüllkisten aller Modelle aus den Katalogen (Fahrzeuge, Soldaten, Bauwerke, Vegetation,
    Bodenzeichen, Straßenteile);
  - vergleicht Bildmaß mit Bezugsmaß und Rechenmaß mit Bezugsmaß.
- **Bericht** `Saved/Reports/Scale.md`: je Objekt die drei Maße und die Abweichung in %, sortiert nach Abweichung.
  Gekennzeichnet sind fehlende Bezüge sowie PLATZHALTER ohne echtes Vorbild.
- **Test** `MilSim.Editor.ScaleCheck`: schlägt fehl bei Abweichung über der Spanne. Bekannte, gewollte Ausnahmen
  stehen mit Begründung in der Tabelle, zum Beispiel ein vergrößertes Abzeichen zur Lesbarkeit.
- **Augenprüfung:** eine Maßstabsreihe im Fotostudio (`L_FM_Studio`) mit Soldat, Fahrzeug, Haus, Baum und Straße
  nebeneinander, als Bild in `Saved/Blender` bzw. `Saved/Screenshots`.

### 7.4 Berichtigung (KG-S2)

- Abweichungen werden an der Quelle behoben: in den Blender-Skripten, in der Bezugstabelle, falls sie falsch war,
  oder in den Simulationsdaten.
- Ändert sich ein Rechenmaß, etwa die Haltungshöhe oder die Fahrzeugbreite, ändert sich das Gefecht. Das wird je
  Fall in den Lastfällen gezeigt und erst nach Rückfrage übernommen.
- Bildmaße allein ändern die Simulation nicht.

### 7.5 Grenzen

- Geprüft werden die Hüllkisten, keine Einzelheiten wie Lukengröße oder Radabstand.
- Ausnahmen für die Lesbarkeit sind gewollt und gekennzeichnet, etwa Symbole, Abzeichen und Markierungen auf
  großer Entfernung.
