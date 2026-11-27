# Kapitel KG – Größere Karten (Konzept, Entwurf 2026-11-27)

Vorgemerkt vom Benutzer am 2026-11-27 („Kartengröße später nochmals erhöhen“), freigegeben zur Konzeptarbeit am
2026-11-27. **Entwurf – noch nicht freigegeben.** Die offenen Entscheidungen stehen in §6.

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

Die Kartengröße im Menü (und, wenn gewünscht, in der Gefechtsschnittstelle) auf die gewählte Zielgröße anheben
(§6, Frage 1). Dabei gelten:

- **Ladezeit** aus dem Menü unter 2 Minuten (Vorgabe aus `docs/CONCEPT_WORLD.md` §8), mit Fortschrittsanzeige.
- **Simulation**: Lastfälle auf der erzeugten großen Karte im Budget von `MilSimPerf.World`.
- **Bild**: kein Einbruch durch ferne Bauwerke und Straßen.
- Spielstände großer Karten unter 50 MB (PLATZHALTER, zu messen).
- Kleine Karten bleiben unverändert (gleicher Startwert = gleiche Karte wie bisher).

## 4. Meilensteine

| Meilenstein | Inhalt | Prüfung |
|---|---|---|
| **KG-M1 Messung** | Generator und Aufbau bei 8 × 8, 12 × 12, 20 × 20 und 20 × 40 km: Zeit je Schritt, Speicher, Zahl der Actors und Komponenten, Bild/s mit Grafik, Spielstandgröße | Bericht in `docs/PERFORMANCE.md`; legt fest, welche der folgenden Meilensteine nötig sind |
| **KG-M2 Generator** | die gemessenen Engpässe beheben (Deckel und Stufen nach Fläche, ggf. Rechnen auf Hintergrund-Threads); Fortschrittsanzeige beim Laden | Zeit-Test je Größe; gleicher Startwert = gleiche Karte |
| **KG-M3 Bauwerke streamen** (wenn KG-M1 es verlangt) | Bauwerke bleiben Datensätze im Pioniersystem; Actors entstehen nur auf den aufgebauten Geländekacheln und verschwinden mit ihnen (Zustand bleibt in den Daten) | Gefecht bitgleich mit und ohne Streaming; Lastfall |
| **KG-M4 Straßen** (wenn KG-M1 es verlangt) | Band, Pfosten und Schilder je Abschnitt nur nahe den Rufern | Bild/s, Test RoadRibbon/RoadJunction |
| **KG-M5 Menü, Oberfläche, Schnittstelle** | Grenzen der Regler, Aufstellungszonen, Minikarte/Lagekarte, Kamera; Gefechtsschnittstelle nur nach Entscheidung (§6, Frage 2) | Tests Menü/Aufstellung, Sichttest |
| **KG-M6 Abschluss** | Lastfall auf der erzeugten großen Karte (Mech, Fight), alle Lastfälle, Doku | `MilSimPerf.World` auf erzeugter Karte |

## 5. Grenzen

- Kein World Partition für erzeugte Karten: Gelände und Bauwerke streamen über die eigenen Kacheln
  (wie heute das Gelände).
- Keine neue Simulation: Gefecht, Wegplanung und KI bleiben, wie sie sind. Angepasst werden nur die
  Reichweiten, die an der Kartengröße hängen.
- Ränder der Gefechtsschnittstelle: Der Vertrag liegt im Modul `MilSimContract` und ist mit dem Branch
  `weltkarte` geteilt. Eine größere Grenze dort ist eine Bedeutungsänderung und braucht die Abstimmung mit dem
  Weltkarten-Strang (neue Schemaversion oder nur ein größerer erlaubter Bereich, §6 Frage 2).

## 6. Offene Entscheidungen (Benutzer)

1. **Zielgröße im Menü:** (a) 20 × 20 km, (b) 20 × 40 km wie die Brigade-Karte (Vorschlag), (c) Division
   80–100 km Breite.
2. **Gefechtsschnittstelle:** Soll auch der Gefechtsraum aus der Weltkarte größer werden können (heute bis
   8 km), oder nur das Menügefecht?
3. **Ladezeit:** Reichen 2 Minuten mit Fortschrittsanzeige, oder soll die Karte schneller stehen (dann eher
   gröberes Raster oder weniger Orte auf großen Karten)?
4. **Siedlungsdichte auf großen Karten:** gleiche Dichte wie heute (bis 36 000 Bauwerke bei 20 × 40 km) oder
   mit der Fläche ausdünnen?
