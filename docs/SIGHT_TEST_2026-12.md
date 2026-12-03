# Sichttest Dezember 2026 (N-2)

Gesammelte Sicht- und Hörtests seit dem 2026-11-14, geordnet nach Spielsituation, damit möglichst viel in wenigen
Sitzungen geprüft werden kann. Plan: `docs/CONCEPT_NEXT_STEPS.md`. **Befunde bitte direkt in die Kästchen bzw. als
kurze Liste an Claude** – daraus wird N-3 (Korrekturen K8-1 …).

Legende: ☐ offen · ✔ in Ordnung · ✘ Befund (mit Stichwort). Was nicht geprüft wird, bleibt ☐.

Hilfreiche Konsolenbefehle (Konsole mit `^` bzw. `ö`, je nach Tastatur):
- `MilSim.TimeScale 4` beschleunigt die Zeit (1 = normal).
- `MilSim.Debug.ShowPaths 1` zeigt die Wege, `MilSim.Debug.ShowSurfaces 1` den Untergrund.
- Vergleichsschalter, jeweils mit `0` aus und `1` an:
  - `MilSim.Roads.Furniture` (Leitpfosten, Schilder),
  - `MilSim.Roads.Junctions` (Kreuzungen),
  - `MilSim.Roads.Ribbon` (Straßenband; 0 = alte Platten),
  - `MilSim.GroundMarks.Craters` (Krater),
  - `MilSim.Formation.Defile` (Queren in Reihe),
  - `MilSim.Bridges.DeckNav` (Traglast-Umweg).

  Straßen bauen sich nur beim Laden neu; nach dem Umschalten der Straßenschalter die Karte neu laden.
- Feuerunterstützung: Taste `J`. Lagekarte: Taste `M`. Nachtbildfilter: Taste `L`.

---

## Sitzung A – Talkarte (Brücke, Straßen, Gelände)

Im Editor `L_World_Valley` öffnen und **Play**.

| # | Prüfung | Wie | Worauf achten | Befund |
|---|---|---|---|---|
| A1 | Traglast (N-1) | Eine Panzerkompanie (Leopard) auswählen und über die Talbrücke (30 t) schicken | Kein Leopard fährt auf die Brücke. Entweder Umweg oder Halt etwa 15 m davor mit Meldung „Brücke trägt nur 30 t …“. Die Meldung ist anklickbar und springt zur Brücke | ☐ |
| A2 | Queren in Reihe (FK-3/FK-4) | Einen Zug Infanterie und leichte Fahrzeuge über eine Brücke schicken | Die Folger reihen sich davor ein, queren nacheinander und entfalten sich dahinter. Im Panel steht in der Zeile Auftrag „quert Brücke“ | ☐ |
| A3 | Straßenband (ZG-M7) | Über die Straßen fliegen, Kamera nah | Bankett, Randlinien, gestrichelte Leitlinie; Ortsstraße mit Bordstein; Feldweg mit Grasnarbe. Schneidet das Band in Hängen ein, oder schwebt es? **Seit 2026-12-03 liegt es auf dem Gelände (S4); besonders an Querhängen ansehen** | ☐ |
| A4 | Kreuzungen (ZG-M8) | An Einmündungen und Kreuzungen | Die stärkere Straße liegt durch; im Mund der einmündenden befestigten Straße sind Linien und Bankett unterbrochen. Kein Flimmern | ☐ |
| A5 | Leitpfosten, Schilder (ZG-M9) | Entlang von Land- und Fernstraßen | Pfosten alle 50 m beidseits, weiß mit schwarzem Kopf, nicht auf Brücken und nicht in Kreuzungen. „Vorfahrt gewähren“ (rotes Dreieck, Spitze unten) an Einmündungen, rechts in Fahrtrichtung | ☐ |
| A6 | Wiese und Felder (ZG-M6) | Über offenes Land, nah und mittel | Gras und Feldfrüchte aus Blender: Dichte, Farbe, Übergang zum Wald | ☐ |
| A7 | Krater, Brandflecken (ZG-M3) | Mit `J` Artillerie auf freies Feld legen | Große Kaliber: Mulde; kleine: Brandfleck. Soldaten nutzen Krater als Deckung | ☐ |
| A8 | Fahrzeugspuren (ZG-M4) | Kettenfahrzeug und Radfahrzeug über Wiese fahren lassen | Spuren nach Art (Kette, Reifen), nicht auf Straße und Wasser | ☐ |
| A9 | Brücke zerstören (BR, ZG-M2) | Brücke mit `J` beschießen bzw. Pioniere sprengen lassen | Die Felder fallen als Stücke ins Tal bzw. in den Fluss; eingestürztes Modell. Fahrzeuge planen um. Instandsetzen mit Pionieren | ☐ |
| A10 | Panel J (Feuerunterstützung) | Panel öffnen, Feuer anfordern, einstellen | **Kein Flackern** mehr | ☐ |
| A11 | Grabenabzweig (2026-12-01) | Pioniere einen tiefen Graben ziehen lassen, danach einen zweiten Graben zeichnen, der am ersten beginnt (seitlich, nicht am Ende). Dazu einen Verbindungsgraben zwischen zwei Gräben | Der Hinweis nennt „Abzweig“. Die Wand des ersten Grabens hat an der Stelle eine Öffnung, ohne Stirnwand dazwischen, und die Grube geht durch. Ein Soldat kann vom einen Graben in den anderen gehen | ☐ |

## Sitzung B – Ortschaft (Einsturz, Spielstand)

Gefecht aus dem Menü mit erzeugter Karte und Orten, oder auf der Talkarte im Ort.

| # | Prüfung | Wie | Worauf achten | Befund |
|---|---|---|---|---|
| B1 | Teileinsturz (ZG-M1) | Ein mehrstöckiges Haus mit `J` beschießen | Bei Stufe 2 fällt das oberste Geschoss als Stücke; Staub | ☐ |
| B2 | Volleinsturz (ZG-M1) | Weiter beschießen | Bauteile fallen vom Einschlag weg, liegen nach wenigen Sekunden still; flacher Schuttsockel; Fahrzeuge kommen nicht durch, Infanterie schon | ☐ |
| B3 | Trümmer im Spielstand (ZG-M9) | Nach dem Einsturz speichern (Pausenmenü), dann laden | Die Stücke liegen **genau so** da, nichts fällt neu; der Trümmerhaufen ist da, Fahrzeuge bleiben gesperrt | ☐ |
| B4 | Ortsbild (OG) | Durch einen erzeugten Ort fliegen | Straßen im Ort, Häuser nicht auf Straßen, Bordsteine | ☐ |

## Sitzung C – Große Karte (Kapitel KG)

Menü → Gefecht → Karte erzeugen.

| # | Prüfung | Wie | Worauf achten | Befund |
|---|---|---|---|---|
| C1 | Menü bei großen Karten | Breite/Tiefe auf 20 × 40 km stellen | Regler, Anzeige der Größe, Vorschaubild | ☐ |
| C2 | Ladebildschirm | Gefecht starten | Fortschritt läuft sichtbar, Aufbau etwa 30–80 s, kein „hängt“-Eindruck | ☐ |
| C3 | Baumhöhen, Maßstab | Kamera nah an Wald, Fahrzeuge daneben | Bäume nicht zu klein/groß gegenüber Fahrzeugen und Häusern | ☐ |
| C4 | Bildrate | Über die Karte fliegen | Flüssig; Nachladen des Geländes ohne Löcher | ☐ |

## Sitzung D – Menüs und Aufstellung

| # | Prüfung | Wie | Worauf achten | Befund |
|---|---|---|---|---|
| D1 | Kräfteauswahl (EA) | Menü → Gefecht → Kräfte | Land oben, links Teilstreitkraft → Gattung → Größe, rechts vier Fenster; was ein Staat nicht hat, fehlt | ☐ |
| D2 | Nationswahl | dort Staat wechseln | Deutschland, USA, Russland, Großbritannien, China, Frankreich – Einheiten passen | ☐ |
| D3 | Karteneditor (KE) | Menü → Karteneditor | Karte rechts unverzerrt, Zoom mit Mausrad, Verschieben mit mittlerer Taste, Befestigungen setzen | ☐ |
| D4 | Befestigen in der Aufstellung (KE-M6) | Gefecht mit Bau-Punkten starten | Rechte Maustaste setzt im eigenen Raum; Soldaten besetzen Stellungen | ☐ |
| D5 | Grafikstufen (GR-M11) | Einstellungen → Bild | Niedrig/Mittel/Hoch wirken nach Neustart | ☐ |

## Sitzung E – Figuren, Modelle, Ton

| # | Prüfung | Wie | Worauf achten | Befund |
|---|---|---|---|---|
| E1 | Animation (AN) | Kamera nah an Soldaten im Gefecht | Gehen, Laufen, Kriechen, Schießen, Nachladen, Nahkampf, Schanzen, Erste Hilfe, Auf-/Absitzen | ☐ |
| E2 | Mündungsfeuer | nah an schießenden Soldaten | Feuer an der Waffe, nicht am Körper | ☐ |
| E3 | Fahrzeugmodelle (FM, NE, NU) | Fotostudio `L_FM_Studio`, Konsole `MilSim.Studio.View` | Maßstabsreihe, Ausrichtung, Rotoren drehen | ☐ |
| E4 | **Hörtest (TO)** | Gefecht mit Ton | Schüsse, Einschläge, Motoren, Gefechtslärm in der Ferne, Schalllaufzeit. **Entscheidung:** Genügen die Skript-Töne (rund 300 Platzhalter, noch nicht eingecheckt), oder kommen freie Aufnahmen? | ☐ |

## Sitzung F – Führung und Übersicht

| # | Prüfung | Wie | Worauf achten | Befund |
|---|---|---|---|---|
| F1 | Lagekarte (ST) | Taste `M` | Zoom, Verschieben, Ebenen, Planungsgrafik | ☐ |
| F2 | Einheitenpanel (UP) | Verband wählen | Zeilen, Marschart anklickbar, Meldungen mit Dringlichkeit | ☐ |
| F3 | Nacht (NA) | Gefecht bei Nacht, Taste `L` | Nachtsicht- und Wärmebild, Leuchtkugeln | ☐ |

---

## Ältere offene Sichttests (nur bei Gelegenheit)

Aus STATUS, vor dem 2026-11-14:
- Platzhalter 2.0 (GR-M3)
- Vegetation (GR-M5)
- Effekte (FX)
- Brückenmodelle (BR)
- Graben, Bunker und Tunnel (FW, GK)
- Kampf (KA-A/KA-B/KA-M9/KA-M10)
- Wasser und Küste (LA)
- Ortsgenerator (OG)

Befunde dazu gern formlos.

---

## Befunde und Korrekturen (N-3)

| Nr. | Befund (Benutzer 2026-12-02) | Ursache | Korrektur | Stand |
|---|---|---|---|---|
| K8-1 | Nach den Einschlägen der Artilleriegranaten kommt ein Knistern | Der Platzhalterton der Explosion (`Scripts/generate_sounds.py`, `boom(..., crackle=…)`) mischt bis zu 2 s nach dem Knall kurze, hohe Stöße hinein (nachfallende Splitter und Erde). In der Ferne bleibt davon nur Knistern; schon im Spieltest 2026-11-16 gemeldet und damals nur verlängert | Stöße weggelassen; es bleiben Knall, Rauschen und Grollen | umgesetzt 2026-12-03 (Benutzer: „du darfst die beiden Explosionstöne überschreiben“): WAV neu erzeugt, nur `SW_Explosion_Small`/`SW_Explosion_Large` über `Scripts/Python/reimport_explosion_sounds.py` eingelesen (Tonklasse erhalten); **Hörtest offen** |
| K8-2 | Gefechtsgliederung: nur die Kampfeinheiten in die Linie, alle anderen in eine zweite Linie | Die zweite Linie galt nur beim Aufstellen (Regel je Ebene, `DeploymentLineRules`); in der Gefechtsgliederung standen alle Unterverbände nebeneinander | `UMilFormationSubsystem::GetParamsForOrg`: Bei der Form Linie stehen auf jeder Ebene nur die Kampftruppen (`CombatBranches`: Infanterie, Panzergrenadiere, Panzer) vorn, alle anderen Unterverbände und die Führung dahinter. Ein Unterverband ohne eigene Gattung erbt die seines Vorgesetzten (`ComputeRearSubunits(..., bInheritBranch)`). Sind alle Kampftruppe oder keiner, bleibt es bei einer Linie. Beim Aufstellen gilt weiter die Regel je Ebene | umgesetzt, Test `MilSim.Core.Formation.TwoLines` (Fall 5) |
| K8-3 | Pioniere: wieder Probleme mit der Prüfung, ob sie irgendwo bauen können | Protokoll: „Bauen entlang Linie TrenchDeep – 0 Abschnitte ausserhalb des begehbaren Gelaendes“. In großen und erzeugten Welten entsteht das Navmesh nur um die Rufer (600 m); `CanPlaceArea` verlangte es an Mitte und Ecken jedes Bauplatzes – weiter weg ist jeder Platz ungültig | Fehlt im Umkreis von 30 m jedes Navmesh, ist es noch nicht gebaut: Dann entscheiden Wasser, Kartenrand und Steigung (höchstens rund 35°) aus dem Höhenfeld. Liegt ringsum Navmesh, nur an der Stelle nicht, bleibt sie unbegehbar. Hand gebaute Karten (ohne Höhenfeld) wie bisher | umgesetzt, Test `MilSim.Game.Integration.PlaceWithoutNavmesh` |
