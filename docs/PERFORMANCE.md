# PERFORMANCE.md – Budgets, Messverfahren, Messwerte

Stand: **Phase 4 abgeschlossen** (Tag `phase-4`). Budgets gelten weiter und werden in jeder Phase mit `MilSimPerf.*` geprüft. Messwerte werden je Meilenstein ergänzt (neueste oben in „Verlauf“).

## Messverfahren

| Werkzeug | Verwendung |
|---|---|
| `FMilSimProfiler` (Core) | immer aktiv; je Simulationsschritt Zeit je Abschnitt (Step, Commands, FormationAssign, Movement, Follow, Separation, Combat → CombatTargets/CombatFire/CombatProjectiles, AI, Grid) und Zähler (NavRaycasts, NavProjections, PathQueries, LineOfSightTraces, ShotTraces, TargetSearches, TargetSearchesDeferred, ActiveUnits, Projectiles); je Frame Frame/Representation/Hud. Mittel, p95, p99, Max über die letzten Proben |
| Debug-Panel (Tab) | Zeile „Sim-Schritt … / Frame … / Darstellung … / HUD …“ |
| `stat MilSim` | Konsole im Spiel: Zykluszähler je Abschnitt |
| Unreal Insights | Bereiche `MilSim_<Abschnitt>` (z. B. `-trace=cpu`) |
| `MilSim.Bench.Run <Idle\|Move\|Fight\|Order\|Far\|Assault\|Mech\|Tactics\|Combined\|Supply\|Fortified\|Armor\|Urban\|Brigade\|Mech2> <Soldaten> [Schritte]` | blockierender Lauf in der aktuellen Karte; Bericht `Saved/Benchmarks/Bench_*.json`, Sammeltabelle `Saved/Benchmarks/summary.csv` |
| `MilSim.Bench.Spawn <Soldaten>`, `MilSim.Bench.Orders <Lastfall>`, `MilSim.Bench.Report` | Lastszenario im laufenden Spiel aufbauen (Sichtprüfung, Darstellung mit GPU), Statistik ins Log |
| Lasttests | `Automation RunTests MilSimPerf.` (headless, ~4 min): `MilSimPerf.Stress.<Lastfall>_<N>` (24 Läufe à 600 Schritte) und `MilSimPerf.Frame.Fight_<N>` (10 s Echtzeit) |

**Lastfälle** (Karte `L_Phase3_Stress`, Züge à 28 Soldaten, Fronten bei x = ∓180 m, bis 12 Spalten à 55 m, Reihen à 50 m nach hinten, Hindernisfeld zwischen den Fronten):
- **Idle** – stehen, Kampf/KI an, kein Kontakt (Lücke 360 m > wirksame Reichweite 300 m)
- **Move** – jeder Zug „schnell“ 100 m vor, Kampf/KI aus
- **Fight** – wie Move, Kampf/KI an → Gefecht nach ~10 s
- **Order** – je Seite *ein* Befehl an alle Soldaten (Spitzenlast Befehlsverarbeitung), Kampf/KI aus
- **Far** – Fronten bei ∓650 m, alle Verbände aggregiert, rücken 100 m vor, Kampf/KI an (P3-M5)
- **Assault** – je Zug ein **Angriffsauftrag** 200 m nach vorn, zerlegt nach Zugdoktrin (Befehlsketten), Kampf/KI/Moral/Deckung an; Bericht zusätzlich mit Auftragszahl, Soldaten in Deckung, Unterdrückten (P4-M9)
- **Mech**, **Tactics**, **Combined** – siehe Phase 5, Taktik- und Ausrüstungskapitel
- **Supply** – wie Fight mit 35 % Munition, Depots und Logistiktrupps (P6-M7)
- **Fortified** – Verteidiger in Gräben, Angreifer nach Doktrin (ENG-M7)
- **Urban** – je Zug der Seite 1 ein Mehrfamilien- und ein Wohnhaus 15 m hinter der Front (Front nach Westen), der Zug besetzt das erste; Seite 0 greift nach Doktrin 200 m an, die Ortskampf-KI räumt; Kampf/KI an (H-M7)
- **Urban2** – wie Urban mit Plattenbau, Schule und Scheune je Zug der Seite 1 (begehbare Gebäude, Laufwege), Seite 0 räumt das gegenüberliegende Gebäude Raum für Raum; Brand möglich; Kampf/KI an (H2-M8)
- **Naval** – Landgefecht plus Seekrieg: ein Küstenstreifen hinter der Front von Seite 0, je Seite ein Kampfschiff (Fregatte/Korvette), vier Landungsboote laufen die Küste an, zwei Seeminensperren im Fahrwasser, mittlerer Seegang; Seite 0 greift an (B-M8)
- **Urban3** – wie Urban2, zusätzlich mit dem Bauteilsatz aus Kapitel S: jedes Gebäude steht aus Wand-, Decken- und Dachteilen, eine Öffnung ist verbarrikadiert und eine Wand gesprengt (die Bauteile werden dabei zur Laufzeit neu gesetzt); Sicht und Schuss gehen durch die Öffnungen; Kampf/KI an (S-M8)
- **Air** – wie Mech, dazu Luftkrieg: je Seite vier Kampfhubschrauber im Deckungsflug und zwei Aufklärungsdrohnen über der gegnerischen Front, Seite 0 fordert Luftnahunterstützung an; Kampf/KI an (C-M9)
- **Brigade** – Bataillone (256 Soldaten) je Seite mit dreifachem Abstand; Seite 0 greift je Bataillon nach Doktrin 200 m an (Ketten Bataillon → Kompanie → Zug → Gruppe), Seite 1 führt die Führungs-KI (Verteidigen, Angriff mit Schwerpunkt, Verzögern); Meldungen laufen mit; Kampf/KI an (D-M8)
- **Mech2** – Züge aus drei Panzergrenadiergruppen (Schützenpanzer) und einer Panzerbesatzung, aufgesessen, Angriff nach Doktrin 200 m vor; Maschinenkanonen, Lenkflugkörper; Kampf/KI an (A-M11)
- **UnitTactics** – die Einheitentaktik zugleich: jeder Verband mit einer anderen Profilvorlage, Seite 0 greift mit wechselnden Angriffsvarianten und Marscharten an (jeder vierte klärt stattdessen in Sprüngen auf), Seite 1 verteidigt mit wechselnden Verteidigungsvarianten, baut ihre Stellungen aus (je Soldat ein Loch) und hält jeden vierten Verband als Reserve; Kampf/KI an (UT-M12)
- **Strategy** – wie Fight, aber beide Seiten handeln nach einem **Strategieplan** (ST-M9): Seite 0 greift mit drei Streifen und Schwerpunkt in der Mitte an (ein Fünftel Reserve), Seite 1 verteidigt in zwei Staffeln mit Sicherung; die Streifen und Ziele entstehen aus den tatsächlichen Standorten der Verbände, die Verteilung nach Kampfwert (KA-M6); Lagebeurteilung alle 5 s, Mindestlaufzeit 5 s, damit Phasenfortschritt und Wechsel in der Messzeit vorkommen; Kampf/KI an (ST-M9)
- **Armor** – Züge mit drei motorisierten Gruppen und einer Panzerbesatzung (aufgesessen, 4 Fahrzeuge je Zug), je zwei Züge eine Nebelwolke 60 m vor der Front, alle schnell 100 m vor; Kampf/KI an (Z-M7)

Messung im Editor-Build (Development, `UnrealEditor-Cmd -NullRHI`), 20 Warm-up-Schritte, 600 Messschritte. Headless ohne GPU: „Representation“ misst nur den Spielthread-Anteil.

## Budgets (bestätigt)

Ryzen 5 3600 / 32 GB / RX 9060 XT. Simulation im Lastfall Fight mit 5 000 Soldaten: Mittel ≤ 4 ms, p99 ≤ 8 ms je 20-Hz-Schritt; einmaliger Befehl an 5 000 ≤ 30 ms; Darstellung ≤ 3 ms je Frame; 60 FPS; Simulationsdaten ≤ 50 MB. **Phase 4:** Lastfall Assault mit 5 000 Soldaten: Mittel ≤ 5 ms, p99 ≤ 10 ms. **Phase 5:** Lastfall Mech (5 000 Soldaten, ~500 Fahrzeuge): Mittel ≤ 6 ms, p99 ≤ 12 ms. **Taktikkapitel:** Lastfall Tactics (5 000 Soldaten): Mittel ≤ 5 ms, p99 ≤ 10 ms; erreicht 6,00 / 9,87 ms und Fight 5,41 / 7,72 ms – vom Benutzer akzeptiert (2026-10-12). **Formationskapitel:** Fight-Mittel 4,52 ms vom Benutzer akzeptiert (2026-10-12; Ursache: Standardform Schützenreihe), p99 ≤ 8 ms bleibt. **Ausrüstungskapitel:** akzeptierte Werte dürfen nicht schlechter werden; neuer Lastfall Combined (gemischte Züge mit MG-, Panzerabwehr- und Mörsertrupp) Mittel ≤ 6 ms, p99 ≤ 12 ms (Entscheidung an Claude übertragen, 2026-10-12). **Phase 6:** Lastfall Supply ≤ 6 / ≤ 12 ms (gilt bis auf Widerspruch). **Kapitel Pioniere:** Lastfall Fortified ≤ 6 / ≤ 12 ms (Entscheidung §8). **Kapitel Z:** Lastfall Armor ≤ 8 / ≤ 12 ms (Benutzer 2026-10-19). **Kapitel H:** Lastfall Urban ≤ 8 / ≤ 12 ms (Konzept §11). **Kapitel D:** Lastfall Brigade ≤ 10 / ≤ 15 ms (Konzept §12). **Kapitel A:** Lastfall Mech2 ≤ 9 / ≤ 13 ms (Konzept §6). **Kapitel H2:** Lastfall Urban2 ≤ 8 / ≤ 12 ms (wie Urban). **Kapitel C:** Lastfall Air ≤ 8 / ≤ 12 ms (Konzept §7). **Kapitel B:** Lastfall Naval ≤ 8 / ≤ 12 ms (Konzept §6) – gemessen **4,71 / 7,69 ms** bei 5 040 Soldaten (2026-10-25). **Kapitel ST:** Lastfall Strategy ≤ 8 / ≤ 12 ms (wie Fight mit Aufschlag für die Strategieschicht) – gemessen **4,56 / 8,23 ms** bei 5 040 Soldaten (2026-11-05). **Kapitel S:** Lastfall Urban3 ≤ 8 / ≤ 12 ms (wie Urban/Urban2) – gemessen **5,01 / 9,15 ms** bei 5 040 Soldaten (2026-10-25; die erste Messung am 2026-10-24 lief versehentlich ohne Gebäude und ist ungültig). **Kapitel AU:** Lastfall Recon wie Combined ≤ 6 / ≤ 12 ms (Konzept AU-M7); bewertet im Vergleich mit Fight im selben Lauf, siehe „Kapitel AU abgeschlossen“. **N-6 (Benutzer 2026-12-01):
Budgets an den gemessenen Stand angepasst** für Fight, Night, Tactics, Combined, Armor, Supply und Recon – die
geltenden Werte stehen im Abschnitt „Budgets angepasst (N-6)“ und gehen den älteren Angaben in diesem Absatz vor.

**Testnamen:** `MilSimPerf.Stress.<Fall>_<N>` mit N = 500/1000/2500/**5000** (tatsächlich 5 040 Soldaten) – nicht `_5040`; ein falscher Filter misst nichts, `Scripts/run_perf.sh` zeigt dann die letzten alten Zeilen aus `summary.csv`.

## FK Brücken (2026-11-30)

Engstellen im Verband (Soldaten) und Traglast (Fahrzeuge), `docs/CONCEPT_FIX_CROSSINGS.md` §5a. Lastfälle einzeln
gestartet:

| Lastfall | Mittel / p95 / p99 ms | Schüsse / Treffer |
|---|---|---|
| `Stress.Fight_5000` | 5,73 / 7,82 / 9,15 | 11 984 / 2 313 bitgleich |
| `Stress.Mech_5000` | 7,88 / 11,20 / 13,82 | 26 224 / 1 163 bitgleich |
| `World.Mech_5000` (Brigade-Karte) | 8,09 / 10,62 / 12,31 | 35 537 / 763 bitgleich |

Die Suche nach Engstellen läuft alle 5 Schritte und nur für Führer mit Weg. Die Traglastprüfung schlägt einmal je
Landfahrzeug und Schritt im Bauwerksraster nach. Beides ist nicht messbar.

## KG-M4 Straßen streamen (2026-12-06)

Straßen werden in Abschnitte von rund 500 m geteilt. Band, Leitpfosten, Schilder und unsichtbare Fahrflächen gibt es
je Abschnitt nur im Umkreis von 3 km um die Rufer (Navmesh-Rufer); ab 3,75 km wird abgebaut. Je Schritt werden höchstens
4 ms gebaut, der nächste Abschnitt zuerst; beim Laden ohne Grenze. Die Simulation (Straßenraster, Oberfläche,
Fahrgeschwindigkeit) hängt nicht an den Abschnitten. Aktiv nur mit gestreamtem Gelände (Brigadekarte, erzeugte Karten
ab 64 km²); kleine Karten bauen alles wie bisher.

`MilSimPerf.MapSize`, Startwert 1 (vorher = KG-M6 vom 2026-11-30; Speicher = Zuwachs, streut):

| Karte | Orte je km² | Aufbau | Speicher | Komponenten | Spielstand | Schritt |
|---|---|---|---|---|---|---|
| 8 × 8 km | 0,4 | 14,7 → 13,2 s | ~0,3 → ~0,5 GB | 22 605 → 18 093 | 1,5 → 1,4 MB | 0,8 → 0,8 ms |
| 12 × 12 km | 0,4 | 16,0 → 12,5 s | ~0,4 → ~0,4 GB | 45 294 → 26 302 | 3,2 MB | 6,2 → 6,1 ms |
| 20 × 20 km | 0,4 | 28,7 → 20,9 s | ~0,8 → ~0,7 GB | 118 991 → 58 361 | 8,8 MB | 9,2 → 7,9 ms |
| 20 × 40 km | 0,15 | 26,0 → 20,5 s | ~2,2 → ~1,5 GB | 111 898 → 51 798 | 10,8 MB | 9,6 → 8,2 ms |
| 20 × 40 km | 0,4 | 51,5 → 34,8 s | ~2,2 → ~1,4 GB | 233 094 → 108 545 | 17,4 → 17,3 MB | 14,9 → 11,4 ms |
| 20 × 40 km | 2 | 82,2 → 66,8 s | ~3,2 → ~2,5 GB | 525 765 → 298 847 | 21,3 → 21,2 MB | 17,8 → 14,1 ms |

**Ergebnis:** Aufbau 18–32 % schneller, Komponenten etwa halbiert, Speicher auf der großen Karte −0,7 GB, Schritt
−1 bis −3,7 ms. Die 8-×-8-km-Karte streamt nicht (unter 64 km²), ihr Unterschied ist Messstreuung. Prüfung im Test
`MilSim.World.LargeMap`: 22 von 157 Abschnitten gebaut, keiner nahe einem Rufer fehlt, keiner jenseits der Abbaugrenze
steht.

## KG Nachtrag: Bildrate auf der großen Karte (2026-11-30)

Neuer Lastfall `MilSimPerf.GraphicsWorld.World_<Soldaten>_<Near|Wide|Pan>_P<Stufe>` (`MilGraphicsTests.cpp`, Aufruf
über `Scripts/run_gfx.sh`). Er nutzt die erzeugte Karte 20 × 40 km wie `WorldGenerated` (Startwert 1, 0,15 Orte je km²,
2 459 Gebäude, Gelände-Streaming).

Kameralagen:
- Near: Spielabstand, ohne Einheiten über dem dichtesten Ort nahe der Mitte (319 Bauwerke im Umkreis von 300 m),
  mit Einheiten an der Front.
- Wide: Übersicht 800 m.
- Pan: Schwenk in 150 m Höhe mit 600 m/s, 600 Bilder.

Einheiten: Mech-Verbände mit 5 040 Soldaten, nur bei Stufe Mittel.

Messbedingungen: RX 9060 XT, etwa 1900 × 900, Editor-Prozess, Bild außerhalb des Bildschirms.

| Fall | Bilder/s | Bild ms (p99 / Max) | Spiel-Thread ms | Grafikkarte ms | RAM (Prozess) |
|---|---|---|---|---|---|
| 0 Near P0 / P1 / P2 | 105,7 / 108,5 / 81,2 | 18,4 / 17,9 / 23,5 (Max ≤ 27,5) | 9,0 / 8,9 / 12,3 | 2,6 / 3,6 / 6,1 | 6,8–7,2 GB |
| 0 Wide P0 / P1 / P2 | 110,7 / 110,6 / 99,7 | 16,0 / 14,7 / 17,8 (Max ≤ 23,8) | 8,7 / 8,8 / 9,9 | 2,8 / 3,7 / 5,8 | 7,1–7,2 GB |
| 0 Pan P0 / P1 / P2 | 112,4 / 104,8 / 104,3 | 15,7 / 18,0 / 18,4 (Max 28,5 / **85,2** / 22,9) | 8,2 / 9,3 / 9,4 | 2,5 / 3,5 / 5,9 | 7,1–7,3 GB |
| 5000 Near P1 | 50,8 | 34,3 / 45,6 | 19,7 (Sim 4,5, Darst. 2,2, HUD 0,4) | 3,6 | 7,3 GB |
| 5000 Wide P1 | 59,6 | 30,1 / 36,5 | 16,8 (Sim 3,7, Darst. 1,3, HUD 0,7) | 3,8 | 7,3 GB |
| 5000 Pan P1 | 46,2 | 45,7 / 74,0 | 21,6 (Sim 5,0, Darst. 0,7, **HUD 2,9**) | 3,5 | 7,3 GB |

**Ergebnis:**
- **Die Kartengröße kostet keine Bildrate.**
  - Ohne Einheiten liegt die große Karte bei 100–112 Bildern/s. Die Talkarte von 2,4 km (`GraphicsForest`) liegt bei
    106–109.
  - Die Grundlast von rund 9 ms im Spiel-Thread hat der Editor-Prozess auf jeder Karte.
  - Die Grafikkarte braucht höchstens 6,1 ms (Stufe Hoch).
  - Beim Schwenk gibt es einen einzelnen Ruckler von 85 ms (Stufe Mittel; Nachladen einer Kachel). p99 bleibt bei
    18 ms.
  - **KG-M4 (Straßen streamen) ist für die Bildrate nicht nötig und bleibt zurückgestellt.** Sein Nutzen wäre nur
    Speicher und Aufbauzeit.
- **Mit 5 000 Soldaten begrenzt der Spiel-Thread, nicht die Grafikkarte.**
  - 46–60 Bilder/s; auf der Stress-Karte `Graphics.Fight_5000_Near_P1` 59 Bilder/s bei 16,7 ms.
  - Der Mech-Schritt ist teurer als Fight (10–11 statt 6 ms je Schritt).
  - Beim Schwenk kostet das HUD 2,9 ms statt 0,4–0,7 ms. Das ist eine Spur für später (Zeichnen der Lagekarte bzw.
    Minikarte beim Bewegen der Kamera).
- Der Arbeitsspeicher von rund 7 GB ist der ganze Editor-Prozess samt Editor. Die Karte selbst braucht rund 2 GB
  (KG-M6).

## Kapitel KG abgeschlossen (KG-M6, 2026-11-30)

`MilSimPerf.MapSize` nach allen Abhilfen (Startwert 1; Speicher = Zuwachs, streut):

| Karte | Orte je km² | Aufbau | Generator | Speicher | Komponenten | Spielstand | Schritt |
|---|---|---|---|---|---|---|---|
| 8 × 8 km | 0,4 | 14,7 s | 5,1 s | ~0,3 GB | 22 605 | 1,5 MB | 0,8 ms |
| 12 × 12 km | 0,4 | 16,0 s | 8,1 s | ~0,4 GB | 45 294 | 3,2 MB | 6,2 ms |
| 20 × 20 km | 0,4 | 28,7 s | 10,0 s | ~0,8 GB | 118 991 | 8,8 MB | 9,2 ms |
| 20 × 40 km | 0,15 | 26,0 s | 11,5 s | ~2,2 GB | 111 898 | 10,8 MB | 9,6 ms |
| 20 × 40 km | 0,4 | 51,5 s | 13,1 s | ~2,2 GB | 233 094 | 17,4 MB | 14,9 ms |
| 20 × 40 km | 2 | 82,2 s | 14,7 s | ~3,2 GB | 525 765 | 21,3 MB | 17,8 ms |

Alle unter dem Ladeziel von 2 Minuten und unter 50 MB Spielstand. Der Schritt ist hier ein kurzer Lauf mit zwei
Kompanien direkt nach dem Aufbau. Ab 64 km² streamt das Gelände, und die Kacheln entstehen in den ersten Schritten;
dieser Lauf misst sie mit. Maßgeblich sind die Lastfälle:

| Lastfall | Mittel / p99 ms | Schüsse / Treffer |
|---|---|---|
| `MilSimPerf.WorldGenerated.Mech_5000` (erzeugt 20 × 40 km, 0,15) | 8,63 / 17,31 | 5 152 / 132 |
| `MilSimPerf.WorldGenerated.Fight_5000` | 7,04 / 14,72 | 0 / 0 (wie Brigade, s. u.) |
| `MilSimPerf.World.Mech_5000` (Brigade-Karte) | 8,13 / 12,39 | 35 537 / 763 bitgleich |
| `MilSimPerf.World.Fight_5000` (Brigade-Karte) | 5,71 / 8,31 | 0 / 0 |

- **Fight auf den großen Karten** hat keinen Feuerkampf, auch auf `L_World_Brigade` nicht (0 Schüsse). Dort misst
  er nur die Grundlast der Infanterie; für das Gefecht ist Mech maßgeblich.
- **Mech auf der erzeugten Karte** liegt im Mittel im Bereich der Brigade-Karte. p99 ist höher (17,3 statt 12,4 ms).
  Ursache sind Spitzen beim Nachladen von Geländekacheln. Die Anzeige läuft weiter über `MilSimPerf.WorldGenerated`.
- **Reihenfolge im selben Prozess:** `World.Mech_5000` liefert nach `Stress.Fight` und `Stress.Mech` im selben
  Lauf 34 974 / 735, allein gestartet bitgleich 35 537 / 763. Bezugswerte deshalb einzeln messen.
- **Neu seit KG-M1:**
  - Bauwerke im Spielstand gepackt (`FMilSavedStructureList`, `bStructuresPacked`).
  - Gelände-Streaming für erzeugte Welten über 64 km².
  - Sichtweite für Bauwerke 8 km und Geländeobjekte 3 km.
  - Wärmebild-Blendung nur noch über die brennenden Bauwerke: `RefreshGlareSources` kostete 1,3 ms je Schritt.
    Dazu wird `Burning` jetzt beim Laden neu aufgebaut; vorher brannte nach dem Laden nichts weiter.
- **Maßstab (KG-S1/S2):**
  - Rechenmaß von 61 Fahrzeugen auf `models.csv` gesetzt.
  - Alle Stress-Lastfälle (24 × 5 000) und World.Mech/Conceal bitgleich zum Stand davor. Die Lastfälle nutzen die
    allgemeinen Typen, deren Maße schon passten. Die korrigierten Fahrzeuge wirken in Gefechten mit nationalen
    Kräften.
- Alle 551 Tests grün.

## KG-M1 Kartengröße gemessen (2026-11-29)

Test `MilSimPerf.MapSize.<X>x<Y>[_<Orte je km²>]` (neu, `MilMapSizePerfTests.cpp`): erzeugte Welt mit Startwert 1, je
Seite eine Kompanie (DEU PzGrenKp gegen RUS MotSchtzKp), Aufbau über `BuildScenario`, danach 200 Schritte. Zeile je
Lauf in `Saved/Benchmarks/mapsize.csv`; mit `-dpcvars=MilSim.Perf.Sample=2` Stichproben von Aufbau und Schritten
(`Samples_MapSize_*.md`, `Samples_MapSizeSteps_*.md`; `FMilStackSampler::BuildReport` hat dafür einen Stapelfilter
bekommen, leer = alle Stichproben). Im Log: Komponenten nach Actor/Klasse und Bauwerke im Spielstand nach Art.

**Befunde und Abhilfen** (alle mit unverändertem Ergebnis: Fight 11 984 / 2 313, Mech 26 224 / 1 163 bitgleich;
gleiche Karte bei gleichem Startwert – Orte, Gebäude, Straßen, Brücken, Waldzellen gleich; `MilSimPerf.World.Mech_5000`
35 537 / 763 bitgleich, 7,87 / 12,26 ms statt 8,65 / 13,37 ms; alle 550 Tests grün):

1. **Aufbau 12 × 12 km 413 s**, davon 387 s „Straßen“: `UMilVegetationComponent::IsOnRoad` prüfte jede Pflanze gegen
   alle Straßen. Jetzt Raster der Straßenzellen (`AMilRoadActor::GetSegmentCellKeys`): 32,6 s.
2. **Schritt wächst mit der Fläche** (12 × 12 km 105 ms, 20 × 40 km 4,7 s bei zwei Kompanien). Ursachen in dieser
   Reihenfolge, jede eine Schleife über *alle* Objekte der Karte:
   - `UMilEngineeringSubsystem::FindCrossingAt` (84 %), aufgerufen je Wegpunkt aus `AlignCrossings`, dazu
     `VehicleSpeedFactorAt`, die Brückensuche in `AlignCrossings` und `UpdateCrushing`: jetzt über das vorhandene
     Bauwerksraster (`FindFirstStructureNear` liefert wie die Schleife den kleinsten Index; `GatherStructuresNear`
     liefert die Kandidaten aufsteigend).
   - `UMilSurfaceSubsystem::GetSurfaceAt`: alle Straßen und alle Untergrundvolumen je Aufruf; jetzt zwei Raster
     (Volumen in der Reihenfolge der Liste geprüft, bei gleicher Priorität gewinnt wie bisher das erste).
   - `UMilWorldDescription::CoarseCostUncached` (94 % bei 20 × 40 km): alle Straßenpunkte und alle Bauwerke je
     Zelle der Grobplanung; jetzt Raster, aufgebaut mit dem Zwischenspeicher (`EnsureCoarseCache`).
3. **Generierung bei 2 Orten je km² 874 s**: `CanBuild` (je Bauplatz alle bisherigen Bauwerke), `InsideAnyBuilding`
   (je Straßenpunkt alle Bauwerke) und in der Landnutzung `IsBuilt`/`IsOnRoad`. Jetzt Raster, für die wachsende
   Bauwerksliste mit Nachtragen (`FStructureCells`): 14,3 s.

**Messung nach den Abhilfen** (Aufbau = Generator + Weltbauer; Speicher = Zuwachs des belegten Arbeitsspeichers,
streut stark zwischen Läufen):

| Karte | Orte je km² | Orte / Gebäude | Aufbau | davon Generator | Speicher | Actors | Komponenten | Spielstand | Schritt |
|---|---|---|---|---|---|---|---|---|---|
| 8 × 8 km | 0,4 | – | 14 s* | – | ~0,4–1,5 GB | 1 179 | 22 605 | 44 MB | 0,9 ms |
| 12 × 12 km | 0,4 | 58 / 1 258 | 25 s | 7,6 s | ~0,8–2,7 GB | 2 154 | 46 778 | 103 MB | 1,6 ms |
| 20 × 20 km | 0,4 | 160 / 3 250 | 106 s* | – | – | 5 083 | 123 322 | 286 MB | 5,0 ms |
| 20 × 40 km | 0,15 | 120 / 2 459 | 83 s | 10,8 s | ~11 GB | 4 977 | 119 093 | 247 MB | 5,4 ms |
| 20 × 40 km | 0,4 | 320 / 6 358 | 314 s* | – | ~7,6 GB | 9 598 | 241 602 | 565 MB | 10,7 ms |
| 20 × 40 km | 2 | 503 / 19 756 | 148 s | 14,3 s | ~9,7 GB | 24 451 | 534 932 | 727 MB | 13,6 ms |

\* gemessen vor der Generator-Abhilfe (20 × 40 km: Generator damals 212 s, nach ihr ≈ 115 s Aufbau zu erwarten;
20 × 20 km: Generator damals 58 s).

**Was übrig bleibt (für KG-M2 … M4):**

- **Weltbauer** bei 20 × 40 km mit 2 Orten je km²: Gelände 43 s, Straßen 55 s, Bauwerke 34 s – zusammen über dem
  Ziel von 2 Minuten. Bei 0,15 Orten je km² (Vorgabe für große Karten) 83 s im Ziel.
- **Komponenten**: je 10-m-Straßenabschnitt ein Navmesh-Quader und eine Platzhalterfläche
  (`MilRoadActor/BoxComponent` + `StaticMeshComponent`: 63 378 Paare bei 20 × 40 km, 114 424 bei 2 Orten je km²),
  dazu die Teile der Bauwerks-Actors (59 094 bzw. 179 505 instanzierte Meshes). Das ist der Großteil von Speicher
  und Aufbauzeit der Bauwerke → **KG-M3 und KG-M4 sind nötig**.
- **Spielstand**: zu 98 % die Bauwerksliste, und die besteht fast nur aus **Hecken** (`DA_Terrain_Hedge`: 29 283
  von 29 939 bei 8 × 8 km, 163 694 von 166 334 bei 20 × 40 km mit 0,15). Ein Eintrag kostet rund 1,5 KB, weil das
  Archiv die Feldnamen je Element schreibt. Die Weltbeschreibung selbst ist gepackt nur 0,6–8,8 MB.
  Abhilfe (Entscheidung offen, ändert das Spielstandformat): Bauwerksliste packen wie Einheiten (SL-M5) und/oder
  unveränderte erzeugte Bauwerke nicht speichern (sie stehen in der Weltbeschreibung).
- **Bild/s mit Grafik** noch nicht gemessen (`scripts/run_gfx.sh`; sinnvoll nach KG-M3/M4).

## Budgets angepasst (N-6, Benutzer 2026-12-01)

Entscheidung des Benutzers: „Budgets anpassen“ statt `TraceThroughOpenings` anzugehen. Regel: jüngstes Mittel
plus etwa 1 ms und jüngstes p99 plus etwa 1 bis 1,5 ms – das ist die Schwankung zwischen Läufen auf diesem Rechner.
Die neuen Werte sind wieder Grenzen: Ein Lastfall darüber ist ein Befund, wenn er sich in drei Läufen auf dem
ruhigen Rechner bestätigt (ein Einzelwert nicht, siehe Mech 2026-11-14).

| Lastfall | bisher Mittel / p99 | gemessen (jüngster Lauf) | **neu Mittel / p99** |
|---|---|---|---|
| Fight | ≤ 4,52 / ≤ 8 | 5,73–6,55 / 9,15–11,12 | **≤ 7,5 / ≤ 12** |
| Night (bisher „wie Fight“) | ≤ 4,52 / ≤ 8 | 9,63 / 16,00 | **≤ 10,5 / ≤ 17** (wie Mech, Aufschlag p99) |
| Tactics | ≤ 5 / ≤ 10 | 5,19 / 9,32 | **≤ 6 / ≤ 10** |
| Combined | ≤ 6 / ≤ 12 | 6,90 / 12,86 | **≤ 8 / ≤ 14** |
| Armor | ≤ 8 / ≤ 12 | 8,52 / 13,35 | **≤ 9,5 / ≤ 14,5** |
| Supply | ≤ 6 / ≤ 12 | 7,37 / 12,25 | **≤ 8,5 / ≤ 13,5** |
| Recon (wie Combined) | ≤ 6 / ≤ 12 | 7,28 / 11,37 | **≤ 8 / ≤ 14** |

Unverändert, weil im Budget: Assault, Mech (≤ 10,5 / ≤ 16), Mech2, Brigade, Urban/Urban2/Urban3, Air, Naval,
Strategy, Fortified, Conceal (im Mech-Budget). UnitTactics hat Spitzen im Stellungsbau (p99 25–28 ms, bekannt seit
UT-M12); dafür gibt es kein eigenes Zahlenbudget, es bleibt so. Das Ziel von 60 Bildern/s ist von der Anpassung
nicht berührt: Die Simulation läuft mit 20 Hz, ein Schritt von 8 ms im Mittel verteilt sich auf drei Bilder.

## FK-6 / N-3: Messung nach Straßenband und zweiter Linie (2026-12-03)

Nach K8-2 (zweite Linie in der Gefechtsgliederung), K8-3 (Bauplätze ohne Navmesh) und S4 (Straßenband auf dem
Gelände). Ruhiger Rechner, keine andere Instanz.

| Lastfall | gemessen Mittel / p99 | Budget |
|---|---|---|
| Fight | 7,22 / 11,88 · 7,05 / 11,01 · 7,19 / 11,70 | ≤ 7,5 / ≤ 12 |
| Fight ohne zweite Linie (`MilSim.Formation.CombatSecondLine=0`) | 7,26 / 12,29 | – |
| Mech | 9,41 / 14,67 | ≤ 10,5 / ≤ 16 |

Im Budget. Fight liegt rund 0,5 ms über dem Lauf vom 2026-12-01 (6,55 / 11,12). Die Gegenprobe ohne zweite Linie ist
gleich, die Spalte Kampf ist ebenso gestiegen (3,23 → 3,55–3,65 ms): Das ist der Rechner, keine der Änderungen.
Das Straßenband betrifft nur den Aufbau der Welt, nicht den Simulationsschritt.

## N-6 Grundlast, Messung (2026-12-01)

Die vier Lastfälle über dem Budget, mit Stichproben-Profiler (`-dpcvars=MilSim.Perf.Sample=1`, Berichte
`Saved/Benchmarks/Samples_*_20261201_*.md`) und danach ohne Profiler (Mittel / p99 in ms):

| Lastfall | ohne Profiler | Budget | Schüsse / Treffer |
|---|---|---|---|
| Combined | 6,90 / 12,86 | ≤ 6 / ≤ 12 | 11 309 / 1 449 |
| Armor | 8,52 / 13,35 | ≤ 8 / ≤ 12 | 18 803 / 609 |
| Supply | 7,37 / 12,25 | ≤ 6 / ≤ 12 | 11 565 / 2 176 |
| Recon | 7,28 / 11,37 | ≤ 6 / ≤ 12 | 12 860 / 2 329 |

- **Profil flach wie in Teil 2 bis 4:** Kein Posten über 10 %.
  - Größter Posten in Combined: `UMilCombatSubsystem::TraceThroughOpenings` mit 0,82 ms (9,1 %).
  - Danach folgen `FMilSpatialGrid::QueryRadius` (0,48), `UpdateTargets` (0,44), `FollowStep` (0,42),
    `QueryRadiusInGroups` (0,37) und `GetClearRadius` (0,37).
  - In Armor liegt `QueryRadius` vorn (0,58 ms, 6,1 %).
- **Kandidat für eine Einsparung:** `TraceThroughOpenings` (Schuss durch Türen und Fenster). Ein Zwischenspeicher
  je Schütze und Gebäude könnte die Hälfte sparen. Es bleibt aber das Risiko, das Gefecht zu verändern (wie bei der
  Streuung je Schuss, Teil 4).
- **Befund:** Der Lauf **mit** Profiler veränderte Recon (12 545 / 2 189 statt 12 860 / 2 329). Ohne Profiler ist
  Recon bitgleich. Für Vergleiche der Simulation also immer ohne Profiler messen.
- Die Zeiten schwanken zwischen Läufen um 1 bis 1,5 ms, etwa wenn sie direkt hintereinander kommen; die
  Überschreitungen liegen in dieser Größe.
- **Entscheidung (Benutzer, 2026-12-01):** Budgets an den gemessenen Stand anpassen (Abschnitt „Budgets angepasst
  (N-6)“). `TraceThroughOpenings` bleibt als Kandidat notiert, wird aber nicht angegangen.

## N-1 Brücken richtig (2026-12-01)

- Fight und Stress.Mech bitgleich (11 984 / 2 313; 26 224 / 1 163). Zeiten 7,64 bzw. 9,54 ms im Mittel – bei
  gleicher Simulation Rechnerzustand (Läufe direkt hintereinander), nicht der Code.
- `World.Mech_5000`: mit Deckkosten 1,01 verändert (34 974 / 735), mit Kosten wie die Straße wieder bitgleich
  (35 537 / 763). Gegenprobe `MilSim.Bridges.DeckNav=0` ebenso bitgleich.
- Eintrittskosten des Decks: Mit 1 cm sind Fight, Mech, World.Mech und Recon bitgleich. Ein Versuch mit 0,001 cm
  veränderte Fight (12 151 / 2 343). Es bleibt bei 1 cm.

## ZG-M9 Trümmer im Spielstand und Straßenausstattung (2026-11-27)

- `MilSimPerf.World.Mech_5000`: 8,65 / 13,37 ms (vorher 8,34 / 12,84), Schüsse/Treffer 35 537 / 763 bitgleich.
  `Stress.Fight_5000` bitgleich (11 984 / 2 313).
- Grafik Talkarte nah (`MilSimPerf.GraphicsForest.Forest_Near`), mit / ohne `MilSim.Roads.Furniture`: Mittel P1
  9,24 / 9,35 ms Bild, Hoch P2 10,14 / 10,86 ms – Streuung; die Ausstattung sind dort 178 Instanzen.

## Kapitel ZG abgeschlossen (ZG-M8, 2026-11-27)

Alle 24 Lastfälle der Stress-Karte und die 4 der großen Karte mit 5 000 Soldaten in einem Lauf (Mittel / p99 in ms,
Schüsse / Treffer):

| Lastfall | Mittel / p99 | Schüsse / Treffer | Budget | Vergleich (gleiche Simulation) |
|---|---|---|---|---|
| Fight | 6,35 / 9,90 | 11 984 / 2 313 | ≤ 4,52 akz. / ≤ 8 | 8,27 / 13,55 (heute früh) |
| Mech | 8,15 / 14,22 | 26 224 / 1 163 | ≤ 10,5 / ≤ 16 | 9,65 / 16,64 (heute früh) |
| Combined | 6,18 / 14,07 | 11 309 / 1 449 | ≤ 6 / ≤ 12 | 6,16 / 12,83 (heute früh) |
| Armor | 8,34 / 13,32 | 18 803 / 609 | ≤ 8 / ≤ 12 | 8,13 / 12,73 (heute früh) |
| Urban / Urban2 / Urban3 | 4,36 / 7,90 · 5,88 / 11,35 · 5,98 / 11,45 | 3 770 · 7 882 · 7 991 | ≤ 8 / ≤ 12 | 4,94 · 8,91 · 9,54 |
| Brigade | 7,46 / 14,56 | 13 175 / 3 339 | ≤ 10 / ≤ 15 | 10,75 / 20,77 |
| Mech2 | 6,49 / 11,93 | 9 074 / 69 | ≤ 9 / ≤ 13 | – |
| Supply | 6,79 / 11,74 | 11 565 / 2 176 | ≤ 6 / ≤ 12 | – |
| Recon | 6,74 / 11,60 | 12 860 / 2 329 | ≤ 6 / ≤ 12 | – (Krater, s. u.) |
| Naval / Air / Strategy | 5,50 / 9,34 · 5,03 / 11,16 · 4,68 / 9,78 | | ≤ 8 / ≤ 12 | 6,17 / 10,95 (Naval) |
| Assault / Tactics / Fortified | 4,48 / 8,13 · 5,42 / 8,72 · 4,02 / 7,51 | | | 4,94 · 7,56 · 5,89 |
| Idle / Move / Order / Far | 2,90 · 3,94 · 4,30 · 2,86 | | | |
| Conceal / Night | 7,83 / 14,26 · 9,40 / 15,87 | 25 710 · 18 355 | | 10,29 · 9,38 |
| UnitTactics | 7,32 / 25,12 | 780 / 190 | (Spitzen im Stellungsbau, bekannt) | |
| World Mech / Fight / Conceal / Night | 8,34 / 12,84 · 5,86 / 8,70 · 8,25 / 13,97 · 9,64 / 13,66 | | | 11,22 (Mech) |

**Befund:**
- **Kapitel ZG kostet in der Simulation nichts Messbares.** Fight, Mech, Combined und Armor sind bitgleich zu den
  Läufen vor ZG; die Zeiten liegen in der Streuung (heute Nachmittag allgemein schneller als in der Nacht).
- **Krater verändern Recon** (12 545 → 12 860 Schüsse): Die Mulden geben Deckung und bremsen Fahrzeuge – gewollt.
  Gegenprobe mit `MilSim.GroundMarks.Craters=0`: Recon wie vorher, Air, Mech2, Strategy, Supply, UnitTactics
  bitgleich wie mit Kratern (deren Simulation hat sich schon vor ZG geändert, zuletzt gemessen am 12. bzw. 24.11.).
- Über dem Budget wie schon vorher: Combined (Mittel knapp, p99), Armor, Supply, Recon im Mittel – die bekannte
  Grundlast (siehe „Grundlast Teil 3“), nicht ZG.
- **Grafik** (`sh Scripts/run_gfx.sh "MilSimPerf.GraphicsForest." 8 1594 862`, Talkarte mit Wiese und Feldern):
  Mittel P1 606 000 Pflanzen (Kapitel LA: 343 000), Bild / GPU nah 9,40 / 2,92 ms (LA 8,36 / 2,64), weit 9,13 /
  2,67; Hoch P2 nah 9,82 / 5,15 (LA 8,72 / 4,76). Das Bild begrenzt weiter der Spiel-Thread; die Grafikkarte zahlt
  für Wiese und Felder auf Mittel ~0,3 ms, auf Hoch ~0,4 ms mehr.
- Kreuzungen: Ausformen einmal nach dem Laden (nur Straßen mit Nachbarn), im Spiel keine Kosten.

## Übergang ins Gefecht (Spieltest 2026-11-16)

Der Benutzer meldete, dass der Wechsel vom Karteneditor ins Gefecht und „Gefecht beginnen“ zeitweise eine Minute
und länger dauerten. Im Log seiner Sitzung stand `LoadMap` mit 120 s. Nach „Gefecht beginnen“ blieb das Spiel
mehr als 40 s im selben Bild hängen.

Nachgestellt im Lastfall `MilSimPerf.Transition`: erzeugte Welt 6,7 × 3,5 km, Stellungen „stark“, beide Seiten
mit KI-Auftrag, Aufstellungsphase. Gemessen werden Aufbau, „Gefecht beginnen“ und die ersten 20 s Simulation.
Die Dauer je Abschnitt steht im Log: „Weltbauer: Dauer …“ sowie „Auftrag … dauerte“ für jeden Befehl über 100 ms.

| Ursache | vorher | nachher | Abhilfe |
|---|---|---|---|
| Grabenstücke bauen je Stück die Geländekachel neu | ~45 ms je Stück, ~35 s auf der Karte des Benutzers | 3 ms gesamt | `AMilTerrainActor::BeginDigBatch/EndDigBatch` in `PlaceFortifications`: jede Kachel einmal |
| Grobweg je Einheit: Kosten je Zelle gehen alle Bauwerke (13.000 mit Hecken) und Straßen durch, Abkürzungsprüfung ebenso | 3,5 s je Angriffsbefehl über 6 km; erste 20 s Simulation 12,8 s | unter 100 ms je Befehl; 2,2 s | Kosten je Zelle zwischengespeichert (`CoarseCostCache`, geleert von den Gelände- und Untergrundwerkzeugen), Brücken und Furten als eigene Liste, Gebäude für die Abkürzungsprüfung in einem 30-m-Raster |
| Fahrzeugmodelle nach erneuter Einfuhr neu aufgebaut (DDC) | 2–3 s je Modell beim ersten Gefecht | einmalig | `import_vehicle_models.py` liest nur geänderte FBX bzw. Detailkarten neu ein |
| 13.000 Zeilen „Bauwerk … bei …“ im Log | – | Verbose | |

**Offen:**
- **Bauwerke 14–16 s:** `SpawnActorDeferred` allein 11,7 s, knapp 1 ms je Actor mit 14 Unterobjekten. Davon sind
  rund 12.000 Hecken.
  - Erfolglos versucht: die Komponenten erst bei Bedarf anmelden. Keine Wirkung, wieder entfernt – die Kosten
    entstehen beim Anlegen der Objekte, nicht beim Anmelden.
  - Lösung wäre ein leichter Weg für Hecken, als Instanzen ohne eigenen Actor. Hecken sperren aber die Sicht über
    ihre Kollision, können durchbrochen werden und haben ein Schadensbild – das ist ein eigener Abschnitt.
- **Straßen ~5 s, Gelände ~2,5 s, Erzeugen der Welt ~2,5 s.**
- Die 44 s Gelände und Straßen aus dem Log des Benutzers ließen sich nicht nachstellen (hier 7–8 s). Zur selben
  Zeit lief vermutlich die volle Testreihe eines zweiten Arbeitsstands auf demselben Rechner.

Stand nach der Abhilfe: Aufbau 25 s, „Gefecht beginnen“ unter 0,1 s, erste 20 s Simulation 2,2 s.

**Hecken als Instanzen (2026-11-17):**
- `AMilInstancedStructures`: je Art ein sichtbarer Instanzsatz (Modell) und ein unsichtbarer Quader für Sicht und
  Schuss. Angemeldet beim Pioniersystem ohne Actor; zerstört bzw. instand gesetzt über `OnStructureDestroyed` bzw.
  `OnStructureRestored`.
- Daten-Schalter `UMilStructureDefinition::bWorldInstance`, gesetzt für `DA_Terrain_Hedge`.
- Ergebnis: Bauwerke 16 s → 0,8 s (10.730 Instanzen), Aufbau 25 s → 17,5 s.
- Test `MilSim.Game.Integration.InstancedHedges`. Offen bleiben Straßen (5–7 s) und Gelände (2,5–3,5 s).

## Grundlast untersucht (2026-11-15)

Frage aus Kapitel KA: Warum ist die Grundlast seit Mitte Oktober in allen Lastfaellen um rund 1 ms gestiegen, auch
im Leerlauf (Idle 2,48 -> 3,2-4,0 ms)? Vergleich der Berichte `Bench_Idle_5000_20261019` und `_20261115` je Abschnitt:

| Abschnitt (Idle, ms) | 2026-10-19 | 2026-11-15 | Faktor |
|---|---|---|---|
| Schritt gesamt | 2,48 | 3,74 | 1,5 |
| Bewegung (Haltung, Erschoepfung) | 0,11 | 0,32 | 3,0 |
| Zielpruefung/-suche | 0,17 | 0,39 | 2,3 |
| Moral | 0,08 | 0,16 | 1,9 |
| Deckung | 0,04 | 0,08 | 1,9 |
| Wahrnehmung | 0,22 | 0,36 | 1,7 |
| Folgen | 0,69 | 0,90 | 1,3 |
| Abstandhalten (unveraendert) | 0,44 | 0,51 | 1,15 |
| Raster (unveraendert) | 0,21 | 0,25 | 1,2 |

**Befund:** Es gibt **keinen einzelnen Schuldigen**. Zwei Anteile ueberlagern sich:
1. **Rechnerzustand** - unveraenderte Abschnitte sind 15-20 % langsamer; derselbe Lastfall schwankt am selben Tag
   um bis zu 35 % (Fight 6,0 bis 8,3 ms), je nachdem, wie lange der Rechner zuvor unter Last stand.
2. **Viele kleine Durchlaeufe ueber alle Einheiten**, die mit den Kapiteln seither dazukamen (Erschoepfung UT-M4,
   Erfahrung, Teildeckung KA-M3, befohlene Ziele, groessere Datensaetze je Soldat und damit mehr Cache-Fehlgriffe).

**Eingespart** (gemessen relativ zum unveraenderten Abschnitt Abstandhalten, je drei Laeufe vorher/nachher, damit der
Rechnerzustand herausfaellt): Zielpruefung ohne Nachschlagen fuer Soldaten ohne Ziel **-23 %**, Erschoepfung nur fuer
bewegte oder ermuedete Soldaten **-32 %** im Abschnitt Bewegung, Moralparameter ohne Kopie je Soldat (kein messbarer
Gewinn). Schritt gesamt: **Idle -9 %, Move -6 %, Fight -4 %** - gleiche Ergebnisse (Tests gruen).

**Offen:** Der Rest verteilt sich (Wahrnehmung, Folgen, Vorbereitung der Trefferdaten). Weiterer Gewinn braucht ein
Messwerkzeug mit Stichproben statt Abschnittszeiten; Vergleiche nur noch relativ zu einem unveraenderten Abschnitt
oder in abwechselnden Laeufen fuehren.

## Kapitel AN Soldaten-Animation (AN-M6, 2026-11-14)

`MilSimPerf.Graphics.Fight_5000_Near_P1` über `Scripts/run_gfx.sh`, direkt nacheinander; ohne Animation mit
`GFX_EXTRA="-ini:Game:[/Script/MilSimGame.MilSimSettings]:AnimCatalog="` (statische Haltungsfiguren wie bisher).
Budget (Konzept §5): höchstens 10 % weniger Bilder/s, Animation nah ≤ 1 ms im Spiel-Thread.

| Lauf | Nah | Bilder/s | Bild ms | Zeichenaufrufe | Darstellung ms |
|---|---|---|---|---|---|
| ohne Animation | 108 Actors, statische Figur | 64,9 | 15,40 | 207 | 1,98 |
| alle 107 nahen mit Skelett | 107 Skelette | 53,6 / 55,3 | 18,67 / 18,09 | 386 | 2,63 / 2,60 |
| dazu Update-Raten-Optimierung, feste Grenzen | 107 Skelette | 55,9 / 55,6 | 17,89 / 17,99 | 386 | 2,58 / 2,65 |
| **Skelett bis 40 m, höchstens 64; sonst Einzelbilder** | 0 Skelette in dieser Ansicht (Kamera 60 m) | **59,8 / 59,1** | 16,72 / 16,91 | 207 | 2,39 / 2,41 |

**Befund:** Die Kosten der Skelette hängen nicht am Ticken der Pose (Probe: Ticken aus – gleich teuer) und nicht an den
Schatten, sondern an den dynamischen Figuren selbst (Render-Thread, keine zwischengespeicherten Zeichenbefehle): rund
0,03 ms je Skelett. Mit der Begrenzung liegt der Lastfall bei −8 bis −9 % (im Budget). Die Darstellung im Spiel-Thread
kostet +0,4 ms (Animationszustand für ~160 Soldaten nah und mittel, Bildwechsel). Ganz nah (Kamera unter 40 m) kommen bis
zu 64 Skelette hinzu, also bis ~2 ms – der Regler ist `MaxAnimSkeletons`.

## Block TO Ton – Tonbudget (TO-M7, 2026-11-14)

Budget (Claude, gilt bis auf Widerspruch): **Tonauswahl im Spiel-Thread ≤ 0,3 ms im Mittel, ≤ 2 ms Spitze je Bild**;
Simulationsschritt durch den Ton nicht messbar schlechter. Gemessen mit `UMilSoundSubsystem::FStats`
(Logzeile `Ton:` beim Ende der Welt):

| Lastfall | Ton gemeldet | ins Bett | Auswahl je Bild Mittel / Spitze |
|---|---|---|---|
| `MilSimPerf.Frame.Fight_5000` (10 s Echtzeit, ~1 000 Bilder) | 3 037 | 1 007 | **0,050 / 0,169 ms** |
| `MilSimPerf.Stress.Fight_5000` (blockierend, 2 Aufrufe) | 21 453 | 11 280 | 2,0 ms für ~10 000 Ereignisse je Aufruf |
| `MilSimPerf.Stress.Mech_5000` (blockierend, 2 Aufrufe) | 53 232 | 27 935 | 5,5 ms für ~26 000 Ereignisse je Aufruf |

Verbesserungen während der Messung: Warteschlange als Haufen statt linearem Einsortieren (im blockierenden Lastfall
wuchs sie auf Zehntausende und kostete quadratisch); alle Töne des Katalogs beim Start geladen und festgehalten
(erste Spitze 1,58 → 0,17 ms).

**Gegenprobe Simulationsschritt** (Konsole `MilSim.Sound.Enabled 0`, Mech 5 040, Mittel ms): Ton aus 10,88 / 10,96,
Ton an 11,22 / 10,90 / 10,95 – Unterschied in der Streuung. Fight 5 040 mit Ton: 7,49 / 7,81 / 8,04 ms.

**Mech über Budget - untersucht 2026-11-14/15, keine Regression:** Tagsüber maß Mech 10,8-11,5 ms (Budget 10,5).
Vergleich der Berichte `Bench_Mech_5000_*.json`: identische Simulation wie bei der Budgetmessung (27 332 Schüsse,
1 190 Treffer), aber **alle** Teilsysteme gleichmäßig 8-10 % langsamer (auch unveränderte wie Raster und Bewegung) -
das Muster eines langsameren Rechners, nicht einer teuren Stelle. Nach einer Pause des Rechners mit **unverändertem
Code**: Mech **9,12 / 9,20 / 9,20 ms** (p99 14,8-15,0), Fight **6,01 ms**. Der Rechner war also unter Dauerlast
(Builds, Blender, Editorläufe) gedrosselt. Folgerung: Budgetmessungen nur auf dem ausgeruhten Rechner und mehrfach;
ein einzelner Wert über dem Budget ist kein Befund. Aufteilung der Fahrzeugwaffen (1,9 ms): Zielsuche 0,84, Schuss
0,85, Vorlauf 0,2 ms - kein Ausreißer. Einmalige Spitze im Abschnitt Engineering (8 ms in einem Schritt) fällt im
Mittel nicht ins Gewicht.

## Kapitel FX Effekte – erste Messung (2026-11-13)

`MilSimPerf.Graphics.Fight_5000_Near_P1` über `Scripts/run_gfx.sh`, gleicher Rechner, direkt nacheinander;
ohne Effekte mit `GFX_EXTRA="-dpcvars=MilSim.Fx.Enabled=0"`.

| Lauf | Instanzen | Bilder/s | Bild ms | p95 | p99 | Spiel ms | Grafikkarte ms |
|---|---|---|---|---|---|---|---|
| ohne Effekte | 4 933 | 69,6 | 14,37 | 20,19 | 22,98 | 14,36 | 3,50 |
| mit Effekten | 6 726 (etwa 1 800 Teilchen) | 56,4 | 17,73 | 25,14 | 29,30 | 17,73 | 3,57 |
| mit Effekten, ohne vollen Neuaufbau | 6 558 | 67,5 | 14,81 | 20,84 | 22,35 | 14,80 | 3,55 |

**Befund:** Die Effekte kosteten den Spiel-Thread zuerst rund 3,4 ms: Die drei Instanzensätze wurden jedes Bild mit
`MarkRenderStateDirty` vollständig neu aufgebaut. Der Instanzdaten-Verwalter der Engine meldet geänderte Instanzen
aber selbst (`MarkRenderInstancesDirty`). Ohne den vollen Neuaufbau bleiben **rund 0,4 ms**. Einzelläufe; eine
Messreihe steht noch aus.

## Mech über dem Budget (2026-11-24)

Mech mit 5 040 Soldaten: 10,79 / 11,28 / 10,99 ms im Mittel (Budget ≤ 10,5); am 2026-11-14 waren es 9,12 ms. Fight
liegt am selben Tag bei 7,59 ms.
- Der Fahrzeugabstand ist nicht die Ursache: Mit dem neuen Schalter `MilSim.Vehicle.Spacing 0` misst Mech 10,84
  bzw. 10,97 ms.
- TA-M1 (Sichtbarkeit der Fahrzeuge) rechnet einmal je Durchlauf ohne zusätzliche Abfragen.
- Offen, wie die Grundlast insgesamt.

## Grundlast Teil 4 (2026-11-29)

**Ausgangslage:** Fight 6,35–6,50 ms, Mech gut 8 ms (5 040 Soldaten). Laut Stichproben-Profiler war
`MilSim::Posture::FindModifiers` mit 0,49 ms je Schritt der zweitgrößte Einzelposten. Es gibt drei Aufrufer:
Vorbereitung des Kampfs, Geschwindigkeit nach Haltung und Wahrnehmung. Die Suche selbst ist kurz. Teuer ist der
Zugriff auf `Stats.Postures`, das je Einheit getrennt auf dem Heap liegt: etwa 46 ns je Aufruf, also Cache-Fehlgriffe.

**Abhilfe:** `FMilUnitStore::GetCurrentPostureModifiers(Index)` speichert die Werte der aktuellen Haltung je Einheit
in einem dichten Feld.
- Neu gesucht wird, wenn sich die Haltung geändert hat (Vergleich mit `Current`). Das erfasst auch direkte
  Schreibzugriffe, etwa der Pioniere.
- Ebenso nach `FindStatsMutable`, dem einzigen Weg, die Werte einer Einheit zu ändern.
- Der Speicher wird mit `Add`, `Remove`, `Reset` und `RebuildAfterLoad` mitgeführt und nicht gespeichert.
- Umgestellt: `PrepareStepData`, `PostureVisibilityOf`, Wahrnehmung (`UpdateSpotting`) und die Geschwindigkeit im
  Bewegungsschritt.
- **Nicht umgestellt: die Streuung je Schuss** (`FireWeapons`). Mit dem zwischengespeicherten Wert änderten sich die
  Schüsse (12 443 / 2 359 statt 11 984 / 2 313). Das ist derselbe Befund wie beim verworfenen Versuch in Teil 2:
  rechnerisch gleich, aber der Compiler ordnet die Gleitkomma-Rechnung anders. Der Aufruf je Schuss ist billig.

| Lastfall (5 040) | vorher | nachher | Schüsse / Treffer |
|---|---|---|---|
| Stress.Fight | 6,51 / 6,35 | 6,24 / 6,13 / 6,44 / 6,79 | 11 984 / 2 313 (bitgleich) |
| Stress.Mech | – | 7,91 / 8,00 / 8,10 | 26 224 / 1 163 (bitgleich) |

- Im Profil fällt die Haltungssuche von 0,49 auf etwa 0,06 ms. Der Mittelwert sinkt nur um etwa 0,2 ms, das liegt
  in der Streuung des Rechners.
- **Stand der Grundlast:** Fight liegt bei 6,1–6,5 ms. Die 7,6–8,1 ms vom 15. bis 24.11. waren Rechnerzustand
  (Teil 1). Gegenüber Oktober (4,5–5,4 ms) bleiben rund 1 ms. Sie verteilen sich auf viele Kapitel:
  - Sichtlinie: etwa 0,8 ms, Spielverhalten;
  - Folgen in der Formation: 0,44 ms;
  - Raster der Zielsuche und Abstandhalten: je 0,3 ms;
  - Wahrnehmung: 0,37 ms;
  - Freiraum: 0,26 ms (schon zweistufig zwischengespeichert, kostet über die Zahl der Abfragen).
- Ein einzelner Schuldiger ist nicht zu finden. Weitere Einsparungen gingen nur über ein anderes Spielverhalten:
  weniger Sichtlinien oder Zielsuche seltener.

## Grundlast Teil 3 (2026-11-26)

- **Ruckler der Pionier-KI behoben:** Laut Stichproben-Profiler kostete `UMilEngineeringSubsystem::FindDefinition`
  0,35 ms je Schritt, fast die ganze Zeit von `UpdateAIEngineering`. Diese Funktion läuft aber nur alle paar Sekunden.
  - Ursache: Ihr erster Aufruf lud alle Bauwerksdefinitionen mit `LoadSynchronous` von der Platte. Das war ein
    einmaliger Ruckler von etwa 200 ms mitten im Gefecht, im Lastfall auf alle Schritte verteilt.
  - Die Einordnung als Messfehler in Teil 2 war falsch: Gemessen wurde dort der Mittelwert ohne diesen ersten Aufruf.
  - Jetzt lädt `OnWorldBeginPlay` die Definitionen vor. Danach taucht die Funktion im Profil nicht mehr auf.
- **Sichtlinie vorab parallel – verworfen:**
  - Versuch: Die Sichtlinien der Zielverfolgung („bisheriges Ziel behalten“) wurden vor der Zielsuche parallel
    gerechnet und nur bei bitgleichen Punkten genutzt. Die Ergebnisse blieben gleich.
  - Im Wechsel ein/aus (je zwei Läufe) kein messbarer Unterschied: 5,93 und 6,29 ms gegen 5,88 und 6,26 ms, Kampf
    jeweils 2,9 bis 3,2 ms. Wieder entfernt.
  - Die Sichtlinie bleibt der größte Einzelposten mit etwa 240 Strahlen je Schritt.
- Fight bitgleich: 11 984 Schüsse / 2 313 Treffer.

## Grundlast Teil 2 (2026-11-25)

- **Stichproben-Profiler berichtigt:** Ruecksprungadressen werden um 1 zurueckgesetzt (in den Aufruf hinein). Vorher
  landeten sie hinter einem Aufruf am Funktionsende in der naechsten Funktion - `GetBuildableDefinitions` erschien mit
  0,27 ms je Schritt, gemessen waren es 0,02 ms (KI-Pioniere alle 10 s).
- **Haltungswerte je Schritt einmal:** Der Kampf schlaegt die Sichtbarkeit der Haltung in `PrepareStepData` nach
  (vorher je Zielkandidat), die Formation uebernimmt Haltung x Unterdrueckung aus dem Bewegungsschritt.
- **Freiraum-Cache:** direkt adressierter Vorspeicher vor der TMap (`UMilNavClearanceSubsystem`).
- **Abstandhaltung:** keine Rasterabfrage fuer Einheiten, deren Paare ohnehin verworfen werden.
- Alle Ergebnisse bitgleich (Fight 11 984 / 2 313, Night 18 210 / 5 564, Mech 26 224 / 1 163).
  Ein Versuch, auch die Streuung der Haltung vorzuberechnen, war rechnerisch gleich, aenderte aber die Schuesse
  (Gleitkomma-Umstellung des Compilers, das Gefecht ist chaotisch) - verworfen.

| Lastfall (5 040) | vorher | nachher |
|---|---|---|
| Stress.Fight | 7,14 / 7,89 | 6,20 / 6,26 / 6,40 |
| Stress.Night | 9,86 / 10,69 | 9,25 |

Offen bleibt die Strahlpruefung der Sichtlinie (`TraceThroughOpenings`, etwa 0,8 ms, rund 375 Strahlen je Schritt,
schon budgetiert): ein Sichtlinien-Cache wuerde die Ergebnisse aendern.

## Kapitel NA abgeschlossen (NA-M7, 2026-11-25)

Neuer Lastfall **Night**:
- Wie Fight, aber um 2 Uhr und mit Fronten auf halbem Abstand.
- Wirksam sind Nachtsichtgeräte, Feuer verrät, Feuerdisziplin bis 150 m, Leuchtkugeln der KI und langsamere
  Bewegung.

| Lastfall (5 040, warmer Rechner) | Mittel | p99 | Schüsse / Treffer |
|---|---|---|---|
| Stress.Night | 9,86 / 10,69 | 17,0 / 16,9 | 18 210 / 5 564 (30 Leuchtkugeln) |
| Stress.Fight (Vergleich) | 7,14 / 7,89 | 13,1 / 14,9 | 11 984 / 2 313 |

**Befund:** Night kostet etwa das 1,4-Fache von Fight. Der Grund ist das dichtere Gefecht: 52 % mehr Schüsse,
2,4-mal so viele Treffer.

Der Stichproben-Profiler fand zwei Engstellen in der neuen Logik, beide sind behoben (gleiche Ergebnisse):
- Leuchtkugel-Prüfung je Zielkandidat über die Wahrnehmung: 1,2 ms.
- Feuerdisziplin erst nach der Sichtbarkeitsrechnung: Die Zielsuche kostete nachts 4,3 ms.

Fight bleibt bei gleichen Schüssen und Treffern.

## Grundlast: Stichproben-Profiler und Raumraster (2026-11-24)

**Ausgangslage:** Fight schwankte in den letzten Tagen zwischen 6,4 und 8,1 ms, Mech zwischen 10,8 und 11,3 ms.

**1. Rechnerzustand gegen Code.** Vergleich aller Fight-Berichte mit identischem Gefecht (11 984 Schüsse / 2 313
Treffer seit 2026-11-15), jeweils bester Lauf des Tages:

| Tag | Schritt | Wahrnehmung | Bewegung | Folgen | Zielsuche |
|---|---|---|---|---|---|
| 2026-10-19 (anderes Gefecht, 12 562 Schüsse) | 4,99 | 0,22 | 0,14 | 1,28 | 1,33 |
| 2026-11-15 | 6,66 | 0,53 | 0,41 | 1,56 | 1,41 |
| 2026-11-19 | 7,65 | 0,73 | 0,49 | 1,74 | 1,57 |
| 2026-11-24 | 6,42 | 0,53 | 0,38 | 1,49 | 1,39 |

- Seit dem 15.11. ist der Code **nicht** langsamer geworden. Die 7,6–8,1 ms waren Rechnerzustand: Alle Abschnitte
  sind dann gleichmäßig 15–25 % langsamer.
- Seit Oktober sind rund 1,4 ms dazugekommen, verteilt auf viele Kapitel: Wahrnehmung +0,31, Bewegung +0,24, Folgen
  +0,21, Befehle +0,13, KI +0,10 ms. Einen einzelnen Schuldigen gibt es nicht.

**2. Neues Messwerkzeug: Stichproben-Profiler** (`FMilStackSampler`, `MilStackSampler.h/.cpp`).
- Ein eigener Thread hält den Spiel-Thread jede Millisekunde kurz an, liest seinen Aufrufstapel
  (`FPlatformStackWalk::CaptureThreadStackBackTrace`) und lässt ihn weiterlaufen. Das braucht keine Adminrechte.
- **Einschalten:** `-dpcvars=MilSim.Perf.Sample=1` (Abstand in ms) beim Lastfall.
- **Bericht** `Saved/Benchmarks/Samples_<Fall>_<Soldaten>_<Zeit>.md`, vier Tabellen:
  - Eigenzeit je Projektfunktion (Engine-Hilfen werden dem Aufrufer im Spiel zugerechnet);
  - Eigenzeit nach Aufrufer;
  - Eigenzeit des obersten Rahmens;
  - Gesamtzeit je Funktion.
- Die Anteile sind verlässlich, die Absolutwerte etwas höher als ohne Stichproben.

**3. Befund der Stichproben** (Fight 5 040, 3 850 Stichproben):
- **Strahlabfragen** (`TraceThroughOpenings` mit den Chaos-Abfragen): 0,72 ms (11 %) für rund 375 Abfragen je
  Schritt, also etwa 2 µs je Abfrage. Das ist günstig; weniger Abfragen hieße das Spielverhalten ändern.
- **Raumraster:** `QueryRadius`, `QueryRadiusInGroups`, `QuerySegment` und die Hash-Suche der Zellen kosteten
  zusammen etwa 1 ms.

**4. Einsparung: dichte Zelltabelle im Raumraster** (`FMilSpatialGrid`). Die Ergebnisse sind bitgleich: dieselben
sortierten Indexlisten, also dieselben Schüsse und Treffer.
- **Zelltabelle:** Über das Rechteck der belegten Zellen liegt eine dichte Tabelle statt der Hash-Tabelle. Bei mehr
  als 262 144 Zellen (weit verstreute Einheiten) springt das Raster auf die Hash-Tabelle zurück. Geleert werden nur
  die belegten Plätze.
- **Neuaufbau:** Die Bereiche je Zelle entstehen als Läufe in der sortierten Folge, ohne Nachschlagen je Eintrag.
- **`QuerySegment`:** Die Funktion durchläuft das Rechteck um die Strecke. Je Zelle prüft sie konservativ den Abstand
  der Zellmitte, statt die Strecke abzutasten und eine Besuchsmenge zu führen. Lange Strecken (Fahrzeugwaffen)
  waren vorher teuer.
- **Test:** `MilSim.Core.Simulation.SpatialGridBruteForce` vergleicht alle drei Abfragen mit einer Suche über alle
  Punkte, sowohl mit dichter Tabelle (3 km) als auch mit Hash-Rückfall (500 km).

| Lauf (5 040, gleicher Rechnerzustand) | Schritt | Feuer | Geschosse | Raster | Schüsse / Treffer |
|---|---|---|---|---|---|
| Fight vorher (21:41) | 6,41 | 0,31 | 0,44 | 0,25 | 11 984 / 2 313 |
| Fight nachher (21:46 / 21:47) | **5,91 / 6,04** | 0,19 | 0,30 | 0,20 | 11 984 / 2 313 |
| Mech vorher (06:16, Rechner unter Last) | 11,14 | 3,18 | 0,37 | 0,27 | 26 224 / 1 163 |
| Mech nachher (21:46 / 21:47) | **7,92 / 8,37** | 1,87 / 1,94 | 0,18 / 0,20 | 0,20 | 26 224 / 1 163 |

- Bei Mech kommt ein Teil des Gewinns vom ausgeruhten Rechner (alle unveränderten Abschnitte sind etwa 15 % schneller).
- Der Abschnitt Feuer (−40 %) kommt aber vom Code: Die Fahrzeugwaffen fragen lange Strecken ab.
- Mech liegt damit wieder im Budget (Mittel ≤ 10,5 ms).

**5. Verworfen:** Ein eigenes feines Raster (2,5 m) für das Abstandhalten. Es lieferte dieselben Kandidaten, kostete
aber mehr (Abstandhalten 0,45 → 0,67 ms): Ein zweiter Aufbau je Schritt und mehr Zellen je Abfrage fressen den Gewinn.

**Weiter offen:** Abstandhalten (0,43 ms in `QueryRadius`), Wahrnehmung (0,34 ms `UpdateSpotting`),
`GetClearRadius` (0,25 ms) und `Posture::FindModifiers` (0,24 ms; mehrfach je Soldat und Schritt).

## Kapitel TA abgeschlossen (TA-M7, 2026-11-24)

Neuer Lastfall **Conceal**: Aufstellung wie Mech. Alle Fahrzeuge der Seite 1 stehen unter Tarnnetz und bleiben am
Ort, Seite 0 greift an. Auf der großen Karte (`MilSimPerf.World.Conceal_*`) kommt der Wald dazu.

| Lastfall (5 040) | Mittel | p95 | p99 | Max | Schüsse / Treffer |
|---|---|---|---|---|---|
| Stress.Mech (Vergleich, derselbe Tag) | 11,16 | 14,27 | 17,31 | 22,83 | 26 224 / 1 163 |
| Stress.Conceal | 10,29 | 13,23 | 16,41 | 26,30 | 25 710 / 1 138 |
| World.Conceal (Wald) | 11,24 | 14,21 | 16,71 | 21,67 | 32 086 / 646 |
| Stress.Fight (im selben Lauf) | 8,11 | 11,38 | 13,61 | 15,83 | 11 984 / 2 313 |

**Befund:**
- Tarnung, Signatur, Wald und Stufen am Kontakt kosten nichts Messbares: Conceal liegt bei bzw. unter Mech.
- Fight streut auf diesem Rechner zwischen 6,4 und 8,1 ms bei gleichen Schüssen; die Grundlast bleibt offen.

## Kapitel AU abgeschlossen (AU-M7, 2026-11-19)

Neuer Lastfall **Recon**: wie Fight, dazu zwei deutsche Aufklärungskompanien hinter Seite 0. Sie fahren Fennek
(aufgesessen) und haben je Spähzug einen Drohnentrupp. Jeder Spähzug klärt 400 m nach vorn auf: Sprünge,
Feuer halten, Meldungen, Ausweichen, Drohnenstart.

| Lastfall (5 000) | Soldaten | Mittel | p95 | p99 | Max | Schüsse / Treffer |
|---|---|---|---|---|---|---|
| Fight (Vergleich, derselbe Tag) | 5 040 | 7,66 | 10,72 | 12,62 | 18,95 | – |
| Recon | 5 108 | 8,12 | 10,94 | 13,81 | 21,24 | 12 906 / 2 255 |
| Recon (Wiederholung) | 5 108 | 8,24 | 11,31 | 13,65 | 20,19 | 12 906 / 2 255 |

Kleinere Stufen (Mittel / p99): 500 → 1,70 / 2,85, 1 000 → 2,84 / 5,15, 2 500 → 5,45 / 8,75.

**Befund:**
- Die Aufklärung kostet gegenüber Fight rund **+0,5 ms im Mittel und +1 ms im p99**. Darin stecken 68 zusätzliche
  Soldaten, die Fennek und vier Drohnen.
- `UpdateRecon` läuft nur alle 2 s, die Drohnensicht 2 Hz mit Budget.
- Das Budget ≤ 6 / ≤ 12 ms ist nicht erreicht. **Schon Fight liegt auf diesem Stand bei 7,7 ms**, in den Messungen
  seit 2026-11-15 durchweg 7,6–8,1 ms statt der akzeptierten 5,4 ms.
- Das ist eine offene Verschlechterung der Grundlast, nicht von Kapitel AU verursacht. Ob der Rechner wie bei E-M7
  ausgelastet war, ist nicht geprüft. Die Ursache wird gesondert gesucht.

## Block E Realdaten abgeschlossen (E-M7, 2026-11-12)

Alle 21 Lastfälle mit 5 000 Soldaten wurden einzeln gemessen (je ein Prozess: Zwei Läufe über die ganze Reihe
brachen nach etwa 6 Minuten mitten im Kartenladen ab, ohne Absturzmeldung). **Die Zeiten sind nicht
verwertbar.** Der Rechner war ohne Unreal zu 45–93 % ausgelastet, und alle Fälle lagen gleichmäßig 20–35 % über
früheren Messungen (Fight 9,05 ms, Mech 13,0, Armor 12,2, Combined 9,4).

**Aussagekräftig ist der Vergleich der Schüsse und Treffer, und die sind identisch.** Die Simulation ist mit
Block E also unverändert, wie vorgesehen: reale Modelle sind eigene Assets, die generischen Typen bleiben
unberührt, und die Lastfälle nutzen nur generische Typen.

| Lastfall | Schüsse / Treffer jetzt | früher gleich (Datum) |
|---|---|---|
| Combined | 6303 / 10960 | 2026-11-11 |
| Mech | 6308 / 27332 | 2026-11-11 (Budgetmessung 10,05 ms) |
| Armor | 6298 / 18990 | 2026-11-12, vor E-M4 |
| Urban | 6263 / 3770 | 2026-11-11 |
| Tactics | 6278 / 5085 | 2026-11-11 |
| Fight | 6268 / 11744 | 2026-11-12, vor E-M4 |

Eine **Zeitmessung auf einem ruhigen Rechner steht noch aus.** Bis dahin gelten die Budgets unverändert.

## Stand der Budgets (WK3-M1 Datenvertrag, 2026-11-02)

Das synthetische Paket mit zwei Akteuren, zwei Gliederungsdefinitionen und drei Formationen wird im
Development-Editor-Build aus JSON geladen, vollständig validiert und einem JSON-Roundtrip unterzogen. Budget für
Laden und Validieren: `< 1.000 ms`; gemessen wurden **0,874 ms**. Der gesamte Automationstest
`MilSim.WorldMap.WK3.ForcePackage` liegt einschließlich Roundtrip, Alias- und Negativprüfungen bei `8,35 ms`.

## Stand der Budgets (WK3-M7 regionaler Streitkräfte-Slice, 2026-11-03)

Gemessen im Development-Editor-Build auf dem Mitteleuropa-Pilotpaket; Testname
`MilSim.WorldMap.WK3.RegionalForcesSlice`:

| Vorgang | Budget | Gemessen |
|---|---:|---:|
| Formationssuche im 50er Paket | `< 5 ms` | **0,078 ms** |
| Hierarchiebaum mit 2.000 Formationen | `< 20 ms` | **0,452 ms** |
| strategischer Tick mit 500 Formationen | `< 2 ms` im Mittel | **0,144 ms** |
| 500er Session serialisieren, laden und validieren | `< 1.000 ms` | **220,166 ms** |

Der 500er JSON-Zustand belegt 0,90 MB. Die statischen Akteurs-, Struktur- und Formationsdefinitionen werden nicht
in der Session dupliziert. Der Hierarchieaufbau verwendet einen temporären ID-Index statt einer quadratischen
Kindersuche.

## Stand der Budgets (WK2-M7 regionaler Vertical-Slice, 2026-11-02)

Gemessen im Development-Editor-Build auf dem realen Mitteleuropa-Pilotpaket mit 249 Knoten und 482 Kanten:

| Vorgang | Budget | Gemessen |
|---|---:|---:|
| strategischer Tick mit 500 Verbänden und 500 aktiven Pilotaufträgen | `< 2 ms` im Mittel | **0,524 ms** |
| 50-Verbände-Session serialisieren, deserialisieren und validieren | `< 1.000 ms` | **26,04 ms** |

Der Session-Roundtrip enthält Anspruch, Kontrolle, Front, Infrastrukturzustände, Revisionen, Verbände, Aufträge
und Ereignisse. Statische Regionen, Infrastrukturknoten, Verkehrswege und anerkannte Grenzen werden nicht
dupliziert. Testnamen: `MilSim.WorldMap.WK2.RegionalScale` und `MilSim.WorldMap.WK2.RegionalVerticalSlice`.

## Stand der Budgets (WK2-M6 skalierbare Weltkarte, 2026-11-02)

Headless-Abnahme des realen Mitteleuropa-Pilotpakets im Development-Editor-Build. Der Automationstest wiederholt
Indexabfragen, Sichtbarkeitsplanung und Routenwahl und prüft zusätzlich einen stabilen Kennzahlen-Fingerprint.

| Vorgang | Budget | Gemessen |
|---|---:|---:|
| Paket laden und validieren | `< 2.000 ms` | **60,35 ms** |
| räumliche Indexabfrage, Mittel aus 200 Läufen | `< 1 ms` | **0,0156 ms** |
| Sichtbarkeit und LOD planen, Mittel | `< 4 ms` | **2,7132 ms** |
| multimodale Route, Mittel | `< 5 ms` | **0,6711 ms** |

Objektumfang Welt/Region/Nah: Regionen **10/218/218**, Infrastrukturknoten **33/60/249** und
Verkehrsverbindungen **183/443/482**. Zwei Indizes mit unterschiedlicher technischer Zellgröße liefern dieselbe
Objektmenge und dieselbe Region für München; damit ist die fachliche Unabhängigkeit von Indexzellen getestet.

## Stand der Budgets (WK5-M8 strategische Logistik, 2026-11-11)

Headless-Abnahme des regionalen Logistik-Slice im Development-Editor-Build. Test:
`MilSim.WorldMap.WK5.RegionalLogisticsSlice`.

| Vorgang | Budget | Gemessen |
|---|---:|---:|
| vier Pakete laden und streng validieren | `< 1.000 ms` | **122,174 ms** |
| einzelne regionale Logistikroute | `< 5 ms` | **1,2416 ms** |
| Planung für 50 Formationen | `< 20 ms` | **0,9237 ms** |
| UI-/Overlayableitung | `< 4 ms` | **0,0001 ms** |
| 500 Formationen, 1.000 Lager, 5.000 aktive Transporte | `< 50 ms` | **13,523 ms** |
| Roundtrip mit 10.000 Buchungen | `< 1.000 ms`, `< 15 MB` | **699,670 ms**, **10,18 MB** |

Der Transportfortschritt verwendet eine stabile Indexliste und eine einmal je Schritt gebaute Auftragsmap.
Der Planer berechnet Routen nur bis zum höchsten ausführbaren, bereits nach Priorität/ID sortierten Bedarf.
Die typisierte Buchungshistorie wird im Session-JSON als kompakte Zeilenfolge gespeichert; Import, Migration und
strenger Bilanzvalidator stellen weiterhin den vollständigen Strukturzustand her.

## Stand der Budgets (W-M9 Abschluss Kapitel W, 2026-10-24)

Neuer Testsatz **`MilSimPerf.World`**: Lastfälle auf der großen Karte `L_World_Brigade` (20 × 40 km, Relief,
Gelände-Streaming, Navmesh um die Rufer). Gemessen (`Result={Success}` geprüft; Mittel / p99 in ms):
**Mech 5 000 Soldaten: 7,40 / 10,59** bei 206 von 800 aufgebauten Geländekacheln und 5 Rufern – also im selben Rahmen
wie auf der flachen Stress-Karte (7,8–8,5 / 11,8–12,9) und innerhalb des Mech-Budgets der Streuung. Relief und
Kartengröße kosten die Simulation nichts Zusätzliches, weil nur die Umgebung der Einheiten aufgebaut ist; die
Wegplanung läuft dort über das Kostenraster (W-M3), solange kein Navmesh da ist.

Aufruf: `sh Scripts/run_perf.sh "MilSimPerf.World.Mech_5000" 1`.

## Stand der Budgets (W-M3 grosse Karte, 2026-10-21)

Drei Lastfälle nach W-M3 (`Result={Success}` geprüft; Mittel / p99 in ms): Air **4,10 / 6,75**, Mech **7,58 / 11,78**,
Urban2 **4,56 / 8,60** – alle im Budget und etwas besser als nach W-M2 (Streuung). Die Lastkarten haben keine
Weltbeschreibung, also laufen Streaming, Rufer und Fernwegplanung dort nicht an; die Sichtlinie prüft zusätzlich nur
einen Zeiger. Auf der großen Karte selbst ist bisher nur der Aufbau gemessen (Abnahmetest
`MilSim.Game.Integration.WorldLargeMap`): 98 von 800 Geländekacheln aufgebaut, Fernweg über 16 km in 1 ms. Ein
richtiger Lastfall auf der generierten Brigade-Karte kommt mit W-M9.

## Stand der Budgets (W-M1/W-M2 Weltbau, 2026-10-21)

Zwei Lastfälle nach dem Weltbau (`Result={Success}` geprüft; Mittel / p99 in ms): Mech **8,51 / 13,72**, Wiederholung
**7,92 / 12,93** (A-M12: 7,79 / 12,35), Urban2 **5,28 / 9,12** (A-M12: 4,82 / 9,27) – im Rahmen der Streuung. Die
Lastkarten haben keine Weltbeschreibung; Höhe, Neigung und Flächenkarte kosten dort nur je eine Abfrage auf einen
gemerkten Zeiger (`HasRelief()`), die Fahrzeuge holen das Subsystem einmal je Schritt. Gemessene Werte auf einer
Karte **mit** Relief stehen noch aus – der Lastfall auf einer großen generierten Karte kommt mit W-M3/W-M9.

## Stand der Budgets (A-M12 Drohnenabwehr, 2026-10-21)

Vier Lastfälle nach A-M12 (`Result={Success}` geprüft; Mittel / p99 in ms): Air **4,36 / 8,03**, Urban2 **4,82 / 9,27**,
Armor **7,56 / 11,37**, Mech **7,98 / 14,28** – der Mech-Wert war ein Ausreißer, die Wiederholung ergab **7,79 / 12,35**
(C-M9: 7,86 / 11,53), also unverändert im Rahmen der Streuung. Die Zielgröße kostet nichts Messbares: sie ist eine
Multiplikation in der ohnehin vorhandenen Luftzielprüfung, und weil Kleinziele erst spät erfasst werden, entfallen sogar
Sichtlinienprüfungen (Air: Sichtlinien 10 911 → 6 356). Die Störgeräte sind eine kurze Liste, die nur bei
Verbindungsprüfungen der Drohnen durchlaufen wird.

## Stand der Budgets (Abschluss Kapitel C Luftstreitkräfte, C-M9, 2026-10-20)

Alle gemessenen Lastfälle mit 5 000 Soldaten bestanden (`Result={Success}` geprüft; Mittel / p99 in ms): Air **4,84 / 9,06** (neu, Ziel ≤ 8 / ≤ 12); Urban2 5,07 / 9,76, Mech 7,86 / 11,53, Armor 7,96 / 12,67. Luftfahrzeuge sind wenige; teuer waren die Sichtlinien der Drohnen- und Luftaufklärung – sie prüfen je Durchgang höchstens 24 Einheiten (Zeiger wandert reihum), damit bleibt der Lastfall Air im Budget (vorher p99 13,3 ms).

## Stand der Budgets (Abschluss Kapitel H2 Strukturen, H2-M8, 2026-10-20)

Alle gemessenen Lastfälle mit 5 000 Soldaten bestanden (`Result={Success}` geprüft; Mittel / p99 in ms): Urban2 **4,47 / 8,19** (neu, Ziel ≤ 8 / ≤ 12); Urban 3,53 / 5,63, Assault 3,71 / 6,04, Brigade 5,72 / 9,94, Mech 7,28 / 11,70, Mech2 7,04 / 11,75, Armor 7,14 / 11,28, Supply 5,89 / 10,13. Der Straßenfilter ist nur auf Karten mit Straßen aktiv (Lastkarte ohne Straßen: Wegsuche wie vorher); Laufwege im Gebäude und Brand kosten nur, solange Besetzer laufen bzw. Gebäude brennen.

## Stand der Budgets (Abschluss Kapitel A Landstreitkräfte, A-M11, 2026-10-19)

Alle 15 Lastfälle mit 5 000 Soldaten bestanden (`Result={Success}` geprüft; Mittel / p99 in ms): Mech2 **7,35 / 12,79** (neu, Ziel ≤ 9 / ≤ 13); Mech 7,70 / 11,14, Armor 7,38 / 10,79, Supply 6,12 / 11,04, Brigade 6,05 / 10,41, Combined 5,52 / 11,44, Fight 5,44 / 9,29, Assault 4,49 / 7,78, Tactics 4,10 / 6,08, Urban 3,54 / 6,24, Fortified 3,52 / 6,03, Order 3,43 / 5,45, Move 3,10 / 5,10, Idle 2,48 / 3,93, Far 2,12 / 3,66. Fahrzeugsysteme, Sensoren und Sanität laufen 1 Hz bzw. nur bei vorhandenen Geräten/Verwundeten; die Fahrzeugoptik aufgesessener Beobachter (A-M5) ändert die Erkennung in Mech/Armor.

## Stand der Budgets (Abschluss Kapitel D Kommandostrukturen, D-M8, 2026-10-19)

Alle 14 Lastfälle mit 5 000 Soldaten bestanden (`Result={Success}` geprüft; Mittel / p99 in ms): Brigade **6,14 / 11,08** (neu, 5 120 Soldaten, Ziel ≤ 10 / ≤ 15); Armor 7,21 / 10,59, Mech 7,40 / 11,52, Supply 5,93 / 10,53, Combined 5,70 / 11,96, Fight 5,38 / 9,04, Tactics 4,09 / 6,14, Assault 3,85 / 6,17, Urban 3,50 / 5,77, Order 3,48 / 5,25, Fortified 3,28 / 5,08, Move 3,04 / 4,58, Idle 2,44 / 3,77, Far 2,08 / 3,57. Das Meldesystem (1 Hz) und die Führungs-KI (30 s je Großverband) kosten im Mittel weniger als 0,1 ms; Combined 5,70 / 11,96 (H-M7: 5,46 / 11,53, innerhalb der Streuung).

## Stand der Budgets (Abschluss Kapitel H Strukturen, H-M7, 2026-10-19)

Alle 13 Lastfälle mit 5 040 Soldaten bestanden (Mittel / p99 in ms): Urban **3,35 / 4,65** (neu, Ziel ≤ 8 / ≤ 12), Armor 6,99 / 10,52, Fight 5,32 / 8,71, Combined 5,46 / 11,53, Supply 5,93 / 10,25, Mech 7,58 / 10,86, Tactics 4,15 / 8,39, Assault 3,66 / 5,60, Fortified 3,18 / 4,48, Order 3,45 / 5,75, Move 2,85 / 3,78, Idle 2,30 / 2,88, Far 1,96 / 2,99.

**Korrektur:** Der Lastfall Idle schlug seit Z-M6 fehl (die Pionier-KI gräbt sich seither auch ohne vorhandene Bauwerke ein; die Verbände rückten 3 m vor und kamen in MG-Reichweite: 99 Schüsse, 2,9 m Bewegung). In den Läufen zu Z-M6/Z-M7 wurden nur die Messzeilen gelesen, nicht das Prüfergebnis. Behebung: Idle misst ohne Pionier-KI (`MilSim.AI.Engineering 0`, nur in diesem Lastfall). Seit H-M7 wird `Result={Success}` je Lasttest geprüft.

## Lastfall Panel (Abschluss Kapitel UP, UP-M4, 2026-11-04)

`MilSimPerf.Panel.Selection_<n>`: Das Einheitenpanel rechnet bei jeder Aktualisierung **einmal über die ganze
Auswahl** (`AMilPlayerController::ComputeSelectionStats`). Gemessen wird die Rechnung, nicht das Zeichnen – das
Widget baut sich nur neu auf, wenn sich der Stand geändert hat. Budget laut `docs/CONCEPT_UNITPANEL.md`:
**0,2 ms bei 500 gewählten Soldaten**, mitskaliert für die größeren Fälle.

| gewählte Soldaten | vorher (ein `Find…` je Wert) | nachher (Index einmal) | Budget |
|---|---|---|---|
| 504 | 0,197 | **0,124** | 0,20 |
| 1 008 | 0,415 ✗ | **0,347** | 0,40 |
| 2 520 | 1,025 ✗ | **0,881** | 1,01 |
| 5 012 | 1,964 | **1,388** | 2,00 |

**Gefundener Engpass:** Die Schleife holte jeden Wert mit einem eigenen `Store.Find…(Unit)` – neun
Hash-Zugriffe auf die ID-Tabelle je Soldat, dazu `CanAct`. Damit lag der Grundfall *genau* auf dem Budget
(0,197 von 0,2 ms) und die beiden mittleren Fälle knapp darüber; ob der Test bestand, entschied das Rauschen.
Jetzt wird die Nummer **einmal** aufgelöst (`IndexOf`) und alle Werte laufen über den Index in die
Fragment-Arrays: rund ein Drittel schneller, alle vier Fälle im Budget. Dieselbe Lehre wie beim Debug-Panel
oben – die Oberfläche darf die Simulationsdaten nicht einzeln befragen.

Nebenbefund: Das Panel rechnet ohnehin nur **einmal je Sekunde** (Zwischenspeicher, sofort neu bei geänderter
Auswahl). Die Messung oben ist also der Preis einer Aktualisierung, nicht einer je Frame.

## Lastfall UnitTactics (Abschluss Kapitel UT, UT-M12, 2026-11-02)

5 040 Soldaten, 180 Verbände, 3 259 Aufträge, 157 Meldungen. Der Lastfall hat zwei Engpässe aufgedeckt, beide
im **Stellungsbau**, nicht in den neuen Prüfungen des Kapitels:

| Messung (5 040) | Schritt Mittel | p95 | p99 | Max | Befehle Max |
|---|---|---|---|---|---|
| erster Lauf | 11,47 | 6,37 | 16,19 | **1 684,8** | 1 678,4 |
| mit Befehlsgewicht | 11,47 | 57,25 | 75,84 | 82,9 | 78,3 |
| mit Bauwerksraster | **7,79** | **26,79** | **33,96** | **48,4** | 43,4 |

1. **Alle Baubefehle fielen in einen Schritt.** Die Befehlswarteschlange begrenzt die Last nach der **Zahl der
   Soldaten** je Schritt – als wäre jeder Befehl je Soldat gleich teuer. Gemessen aus den Zeitstempeln des
   Protokolls: eine Gruppenstellung kostete 17 bis 48 ms, 90 davon in einem Schritt. Mit
   `FortifyCommandWeight` (ein Bauplatz zählt wie 50 Soldaten in einem Marschbefehl) fällt je Schritt ein
   Baubefehl.
2. **Die Überlappungsprüfung lief über alle Bauwerke** – je Bauplatz neun Punkttests gegen jedes vorhandene
   Bauwerk, also quadratisch, während sich ein Verband eingräbt: 0,6 ms je Platz bei 1 260 Bauwerken, 1,7 ms
   bei 2 520. Mit einem Bauwerksraster im Pioniersystem (20-m-Zellen, dieselbe Lösung wie in der
   Weltbeschreibung) nur noch die Bauwerke der eigenen Zellen.

**Offen:** p99 33,96 ms liegt über dem ≤ 12 ms der vergleichbaren Kapitel. Was bleibt, ist der Navmesh-Test je
Bauplatz (Mitte und vier Ecken, ~0,8 ms je Platz, ~20 ms je Gruppenstellung) – der Preis dafür zu prüfen, ob
dort überhaupt gegraben werden kann. Im Spiel betrifft das einen Schritt je Baubefehl; 90 Verbände graben sich
nur im Lastfall gleichzeitig ein. Nächste Hebel, falls es im Spiel auffällt: weniger Projektionen je Platz
(bei kleinen Grundrissen liegen die Ecken in der Fangweite der Mitte) oder die Bauplätze **eines** Befehls
über mehrere Schritte prüfen. Der Mittelwert von 7,79 ms liegt in der Größenordnung von Mech/Armor (7,2–7,6).

## Stand der Budgets (Abschluss Kapitel Zurückgestellte Punkte, Z-M7, 2026-10-19)

Mittel / p99 in ms je Simulationsschritt (Abschlusslauf; Vergleich mit dem Abschluss des Kapitels Leistung):

| Lastfall (5 040) | Abschluss L-M5 | Abschluss Z-M7 | Ziel |
|---|---|---|---|
| Armor (5 056, neu) | – | **7,19 / 11,02** | ≤ 8 / ≤ 12 |
| Idle | 2,48 | 2,65 / 4,17 | – |
| Fight | 5,95 / 9,28 | **5,36 / 8,49** | ≤ 5,4 / ≤ 8 |
| Combined | 6,22 / 12,85 | **5,36 / 12,55** | ≤ 6 / ≤ 12 |
| Supply | 6,40 / 10,52 | **5,87 / 10,22** | ≤ 6 / ≤ 12 |
| Mech | 8,03 / 12,82 | **7,23 / 10,45** | ≤ 7,5 (akz.) / ≤ 12 |
| Fortified | 3,55 / 5,29 | 3,29 / 5,04 | ≤ 6 / ≤ 12 |

Neu in Kapitel Z: Rauchprüfung vor jedem Sicht-Strahl (ohne Wolken kostenlos), Rauchdarstellung mit 5 Hz gestaffelt (vorher 20 Hz: Abschnitt `Engineering` 0,97 statt 0,30 ms im Lastfall Armor), Pionier-KI gräbt sich jetzt ab Beginn ein – höchstens 8 neue Bauaufträge je Prüfung (sonst einmalige Spitze von 31 ms im Lastfall Idle). Idle-Mittel dadurch etwas höher (2,5–2,7 ms, mehr Bauwerke).

## Stand der Budgets (Abschluss Kapitel Leistung, L-M5, 2026-10-13)

Mittel / p99 in ms je Simulationsschritt (Abschlusslauf aller Lastfälle; Ausgang = Lauf zu L-M1 in derselben Sitzung):

| Lastfall (5 040) | Ausgang L-M1 | Abschluss L-M5 | Einzelläufe dazwischen | Ziel | Schüsse/Treffer |
|---|---|---|---|---|---|
| Idle | 2,79 | **2,48** | 2,50–2,72 | – | – |
| Move | 3,23 | 3,19 | 3,08–3,13 | – | – |
| Fight | 6,35 / 9,36 | **5,95 / 9,28** | 5,51–5,63 | ≤ 5,4 | 12 760 → 12 562 (−1,6 %), Treffer −0,7 % |
| Combined | 6,85 / 14,72 | **6,22 / 12,85** | 6,00–6,13 | ≤ 6 | 9 133 → 8 879 (−2,8 %), Treffer −1,4 % |
| Supply | 6,77 / 10,86 | **6,40 / 10,52** | – | ≤ 6 | – |
| Mech | 8,53 / 12,99 | **8,03 / 12,82** | 7,71 | ≤ 7,5 | 21 330 → 21 310 |
| Tactics | 4,80 / 7,33 | **4,64 / 7,86** | 4,32 | ≤ 5 (akz. 6,0) | 5 095 → 5 427 (+6,5 %), Treffer +3,4 % |
| Assault | 4,29 / 7,42 | **4,05 / 6,54** | – | ≤ 5 | – |
| Fortified | 3,83 / 5,89 | **3,55 / 5,29** | – | ≤ 6 | – |
| Order / Far | 3,84 / 2,20 | 3,60 / 2,23 | – | – | – |

Neue Messabschnitte (L-M1): `Perception`, `Morale`, `Cover`, `Logistics`, `Engineering`, `CombatStations`, `CombatSecondary`, `FollowTrails`, `FollowRouting`, `FollowValidate` – im Bericht unter `segments`. Hinweis: Die Kampflastfälle streuen zwischen Läufen um ±5 % bei identischen Schusszahlen; nur innerhalb eines Laufs vergleichen. Details und weitere Hebel: `docs/CONCEPT_PERFORMANCE_CHAPTER.md` §7.

## Stand der Budgets (Abschluss Kapitel Pioniere, ENG-M7, 2026-10-13)

| Budget | Ziel | Gemessen (5 040 Soldaten) |
|---|---|---|
| Simulation Fortified, Mittel / p99 | ≤ 6 / ≤ 12 ms | **3,52 / 5,08** |
| Assault / Fight (Vergleich im selben Lauf) | nicht schlechter | 4,13 / 6,44 bzw. 5,88 / 8,49 |

**Lastfall Fortified** (ENG-M7): Seite 1 in Grabenabschnitten (einer je Unterverband, Front nach Westen) ohne Befehl, Seite 0 greift je Zug nach Doktrin 200 m an; Kampf/KI an. Ohne Bauwerke kostet das Pioniersystem nichts (frühe Rückkehr); mit Bauwerken eine Rasterabfrage je Bauwerk alle 0,5 s.

## Stand der Budgets (Abschluss Phase 6, P6-M7, 2026-10-13)

| Budget | Ziel | Gemessen (5 040 Soldaten) |
|---|---|---|
| Simulation Supply, Mittel / p99 | ≤ 6 / ≤ 12 ms | **6,64 / 10,40** – Mittel über dem Ziel, aber nur ~0,4 ms über Fight im selben Lauf (6,22 / 9,29); **dem Benutzer vorgelegt** |
| übrige Lastfälle | nicht schlechter als K-M7 | Gesamtlauf aller Fälle (2026-10-13, ~5 % Drift, auch Idle 2,79 statt 2,65 bei gleichen Schusszahlen): Idle 2,79, Move 3,09, Order 3,54, Far 2,10, Assault 4,31 / 6,82, Fight 6,33 / 9,58, Mech 8,63 / 14,09, Tactics 4,67 / 7,23, Combined 6,84 / 13,70, Supply 6,58 / 10,45; Einzelläufe davor: Combined 6,51 / 12,08, Mech 7,78 / 10,88 |

**Lastfall Supply** (P6-M7): wie Fight, alle Soldaten starten mit 35 % Munition; je Seite ein Depot hinter dem letzten Glied (Ladebereich 40 m) und ein Logistiktrupp je vier Züge (23 je Seite bei 5 040), der zu Beginn einen Zug versorgt; Weitergeben im Verband und Logistik-KI laufen mit. Das Auffüllen sucht Kandidaten über das Raumraster der Simulation (vorher alle Soldaten je Versorger).

## Stand der Budgets (Abschluss Kapitel Korrekturen, K-M7, 2026-10-13)

| Budget | Ziel | Gemessen (5 040 Soldaten) |
|---|---|---|
| Simulation Combined, Mittel / p99 | ≤ 6 / ≤ 12 ms | **6,51 / 12,08 ms** – knapp über dem Ziel (vorher 5,72 / 11,75): Formationsfolge mit Spur (K-M1, +0,35 ms) und veränderter Gefechtsverlauf (+0,25 ms Kampf); **dem Benutzer vorgelegt** |
| Simulation Fight, Mittel / p99 | akzeptiert 5,41 / ≤ 8 ms | **6,01 / 8,73 ms** (Folge wie Combined) |
| Simulation Mech, Mittel / p99 | akzeptiert 7,95 / ≤ 12 ms | **7,78 / 10,88 ms** ✓ |
| Simulation Tactics, Mittel / p99 | akzeptiert 6,00 / ≤ 10 ms | **4,60 / 7,10 ms** ✓ |
| Move (Mittel) | – | 3,10 ms (vorher 2,70: Spur und Vorrang beim Ausweichen) |

Befehlsleiste, Fahrzeugbaum und Waffenwahl kosten im Simulationsschritt nichts (Darstellung/Eingabe).

## Stand der Budgets (Abschluss Ausrüstung und Spezialisierung, E-M10)

| Budget | Ziel | Gemessen (5 040 Soldaten) |
|---|---|---|
Nachmessung ohne Rechnerlast (2026-10-13, Stand `equipment`):

| Budget | Ziel | Gemessen (5 040 Soldaten) |
|---|---|---|
| Simulation Combined, Mittel / p99 | ≤ 6 / ≤ 12 ms | **5,72 / 11,75 ms** ✓ (neuer Lastfall) |
| Simulation Fight, Mittel / p99 | akzeptiert 5,41 / ≤ 8 ms | **5,84 / 8,72 ms** – p99 knapp über 8 ms wie seit N-M8 (5,6–5,8 / 8,6–8,9), keine Verschlechterung |
| Simulation Mech, Mittel / p99 | akzeptiert 7,95 / ≤ 12 ms | **7,51–7,57 / 10,85–11,52 ms** ✓ (ein Ausreißer 8,09 / 13,27; Gefechtsverlauf seit E-M10 etwas anders: 22 542 statt 21 957 Schüsse – KI-Feueranforderungen) |
| Simulation Tactics, Mittel / p99 | akzeptiert 6,00 / ≤ 10 ms | **4,38 / 6,99 ms** ✓ |
| Simulation Assault, Mittel / p99 | ≤ 5 / ≤ 10 ms | **3,91 / 5,60 ms** ✓ |
| Idle / Move / Order / Far (Mittel) | – | 2,46 / 2,70 / 2,83 / 1,86 ms (wie N-M8) |
| Darstellung (Frame headless) | ≤ 3 ms | **1,73 ms** (mit Minimap; headless wird das HUD vermutlich nicht gezeichnet – im Spiel Debug-Panel „HUD …“) |

## Stand der Budgets (KA-M8, Waffenwirkung C1-C4, 2026-11-05)

Gemessen nach KA-M8 (Batteriesalve, Vorhalt, Flugabwehr-Zielvorrang, Fallkurve), 5 032-5 056 Soldaten,
600 Schritte:

| Lastfall | Ziel (Mittel / p99) | nach KA-B | nach KA-M8 | |
|---|---|---|---|---|
| Fight | 5,4 / 8 ms | 6,65 / 10,45 ms | **6,43 / 11,56 ms** | über dem Ziel (unverändert) |
| Combined | 6 / 12 ms | 7,02 / 13,43 ms | **6,52 / 12,89 ms** | über dem Ziel (unverändert) |
| Armor | 8 / 12 ms | 9,04 / 12,44 ms | **8,67 / 13,30 ms** | über dem Ziel (unverändert) |

**Im Mittel kostet KA-M8 nichts** (−0,2 bis −0,5 ms, Streuung zwischen zwei Läufen). Das war zu erwarten:
Der Vorhalt sind drei Iterationen je Schuss auf ein Fahrzeug, die Fallkurve eine Subtraktion je Geschoss und
Schritt, und die Batterieverteilung läuft einmal je Feueranforderung.

Die Trefferquoten bleiben gleich (Fight 18,8 % → 18,3 %, Combined 12,6 % → 13,4 %, Armor 3,1 % → 3,1 %) –
die Erhöhung beim Abschuss gleicht den Fall also aus. Der p99 von Fight schwankt über die Läufe zwischen
9,9 und 12,0 ms, auch ohne Änderungen am Kampf.

## Stand der Budgets (Kapitel ST, Strategie und Lagekarte, 2026-11-05)

Gemessen nach ST-M9 mit dem neuen Lastfall **Strategy**, 5 032–5 120 Soldaten, 600 Schritte, im selben Lauf
wie die drei Vergleichsfälle:

| Lastfall | Ziel (Mittel / p99) | nach KA-B | nach ST | |
|---|---|---|---|---|
| Strategy | 8 / 12 ms | – | **4,56 / 8,23 ms** | ✓ (neu) |
| Fight | 5,4 / 8 ms | 6,65 / 10,45 ms | **6,27 / 9,88 ms** | über dem Ziel (unverändert) |
| Combined | 6 / 12 ms | 7,02 / 13,43 ms | **6,82 / 12,96 ms** | über dem Ziel (unverändert) |
| Brigade | 10 / 15 ms | 7,42 / 13,45 ms | **7,30 / 14,12 ms** | ✓ |

**Die Strategieschicht kostet im Simulationsschritt nichts.** Strategy liegt mit 4,56 ms deutlich **unter**
Fight (6,27 ms) im selben Lauf, obwohl zusätzlich Pläne, Führungsmittel und Lagebeurteilung mitlaufen. Der
Grund ist nicht Sparsamkeit, sondern das veränderte Verhalten: wer nach Plan handelt, läuft nicht frontal an.
Im Lauf wurden 3 582 Schüsse abgegeben und 25 m je Soldat zurückgelegt, bei Fight 12 157 Schüsse und 82 m;
die Sichtlinienprüfungen fallen von 254 auf 75 je Schritt. Die Strategie macht das Gefecht also **ruhiger**,
nicht teurer. Fight, Combined und Brigade sind gegenüber KA-B unverändert (−0,38 bis +0,67 ms, Streuung
zwischen zwei Läufen).

Wo die Strategie Zeit braucht, ist der **Befehlstakt**: Spitze 10,45 ms gegen 4,30 ms bei Fight. Dort werden
die Planaufträge (`OrderFor`) an die Führungs-KI gegeben; das ist die Spitze eines einzelnen Takts, nicht die
Last je Schritt, und bleibt unter Combined (12,12 ms) und dem Budget für einen Befehl an 5 000 Soldaten
(30 ms).

Was dieser Lastfall **nicht** beweist: weil die Verbände weniger Kontakt haben, prüft er die Strategieschicht
unter *geringerer* Gefechtslast als Fight. Für die Kosten der Lagebeurteilung bei dichtem Gefecht wäre ein
Fall mit erzwungenem Zusammenstoß nötig; der Befehlstakt (10,45 ms) ist der bisher beste Anhalt dafür.

## Stand der Budgets (GR-M2, Umstellung der Darstellung, 2026-11-05)

Gemessen nach GR-M1 und GR-M2 (Austauschpunkt der Darstellung; alle 14 Stellen mit `/Engine/BasicShapes`
laufen jetzt über `UMilVisualSubsystem`), 5 040–5 056 Soldaten, 600 Schritte:

| Lastfall | Ziel (Mittel / p99) | nach KA-C | **nach GR-M2** | |
|---|---|---|---|---|
| Fight | 5,4 / 8 ms | 7,21 / 12,52 ms | **6,52 / 10,50 ms** | über dem Ziel (unverändert), aber niedriger als zuvor |
| Urban | 8 / 12 ms | 5,07 / 8,77 ms | **4,91 / 8,28 ms** | ✓ |
| Urban2 | 8 / 12 ms | 6,26 / 9,87 ms | **6,36 / 10,56 ms** | ✓ |
| Armor | 8 / 12 ms | 9,47 / 14,06 ms | **9,69 / 14,77 ms** | über dem Ziel (unverändert) |

**Alle vier Werte liegen in der bekannten Messstreuung dieses Rechners** (bei KA-M11 dreimal gemessen: Fight
7,21/12,52 – 7,35/11,76 – 6,78/10,78 ms, also 0,57 ms Streuung im Mittel und 1,75 ms im p99). Zwei Lastfälle
sind niedriger als vorher, zwei höher; das ist Rauschen, keine Richtung.

**Der strukturelle Grund ist stärker als die Zahlen:** GR-M2 verschiebt einmalige Asset-Abfragen aus
Konstruktoren in die Einrichtungsfunktionen der Actors. Je Frame wird dadurch **nichts** zusätzlich getan –
keine Abfrage, keine Zuordnung, kein Laden. Die Kosten fallen einmal je Darstellungsobjekt an: ein
`TMap`-Zugriff und ein gepufferter Mesh-Zeiger. Bei den Soldaten-Instanzen ist es **eine** Abfrage für alle
5 040 Soldaten, bei den Actors höchstens 256 (die Obergrenze der Actor-Stufe aus P3-M3).

**Was diese Messung nicht zeigt:** ob das Bild noch stimmt. Die Lastfälle laufen mit `-NullRHI`, also ohne
Grafikausgabe. Dass die Darstellung unverändert aussieht, kann nur ein Sichttest belegen.

**Kein neuer Lastfall:** Der Grafik-Lastfall kommt erst mit GR-M4; vorher gibt es nichts zu messen, weil die
Darstellung noch dieselben Grundkörper zeichnet.

## Stand der Budgets (GR-M3, Platzhalter 2.0, 2026-11-05)

Gemessen nach GR-M3 (zusammengesetzte Platzhalter für Soldat und Fahrzeug), 5 040–5 056 Soldaten,
600 Schritte:

| Lastfall | Ziel (Mittel / p99) | nach KA-C | nach GR-M2 | **nach GR-M3** | |
|---|---|---|---|---|---|
| Fight | 5,4 / 8 ms | 7,21 / 12,52 ms | 6,52 / 10,50 ms | **6,42 / 10,36 ms** | über dem Ziel (unverändert), niedrigster Wert der Reihe |
| Urban | 8 / 12 ms | 5,07 / 8,77 ms | 4,91 / 8,28 ms | **4,86 / 8,24 ms** | ✓ |
| Urban2 | 8 / 12 ms | 6,26 / 9,87 ms | 6,36 / 10,56 ms | **6,23 / 9,55 ms** | ✓ |
| Armor | 8 / 12 ms | 9,47 / 14,06 ms | 9,69 / 14,77 ms | **9,08 / 12,68 ms** | über dem Ziel (unverändert), niedrigster Wert der Reihe |

Alle vier Werte liegen auf oder unter dem Stand von GR-M2 und damit in der bekannten Messstreuung dieses
Rechners (0,57 ms im Mittel, 1,75 ms im p99, bei KA-M11 dreifach gemessen). Dass alle vier zugleich niedriger
ausfallen, ist kein Beweis für eine Verbesserung – GR-M3 fügt der Simulation nichts hinzu und nimmt ihr
nichts.

**Was diese Zahlen über GR-M3 aussagen: wenig – und das ist der Punkt.** Die Lastfälle laufen mit `-NullRHI`,
also ohne Grafikausgabe. Gerade die Kosten von GR-M3 sind Zeichenkosten und tauchen hier **nicht** auf. Was
die Messung belegt, ist das Gegenstück: der zusammengesetzte Körper belastet die **Simulation** nicht. Je
Darstellungsobjekt entstehen die Instanzen einmal beim Einrichten; ein Haltungswechsel legt die vorhandenen
Instanzen um (`UpdateInstanceTransform`) und baut keine Komponente neu – das ist in
`MilSim.Game.Integration.PlaceholderBody` geprüft.

**Das eigentliche Budget von GR-M3 ist die Zahl der Zeichenaufrufe, und die ist festgelegt, nicht gemessen:
ein Aufruf je Paar (Form, Farbgruppe), nicht je Teil.** Stand heute:

| Darstellung | Teile | Zeichenaufrufe je Objekt | zusätzlich |
|---|---|---|---|
| Soldat (Actor-Stufe) | 6 | **4** (Quader/Körper, Kugel/Kopf, Quader/Ausrüstung, Quader/Abzeichen) | – |
| Fahrzeug | 8 | **3** (Quader/Rumpf, Quader/Laufwerk, Quader/Abzeichen) | je Waffenstation ein Turm und ein Rohr |

Stand nach der Korrektur vom 2026-11-05 (Farben und Fahrzeugform). Der Soldat kostet einen Aufruf mehr als
zuvor, weil das **Fraktionsabzeichen** eine eigene Farbgruppe braucht – ohne es wäre der ganze Körper
olivgrün und die Zugehörigkeit nicht zu erkennen. Beim Fahrzeug kamen Frontplatte und drei Abzeichen hinzu
und kosten zusammen **einen** Aufruf: die Frontplatte liegt in der Rumpfgruppe, die drei Abzeichen teilen
eine. Das ist die Budgetregel in Reinform – vier neue Teile, ein neuer Aufruf.

`MilSim::Visual::CountDrawGroups` liefert diese Zahl aus den Daten, **bevor** Geometrie entsteht – das Budget
ist damit ohne Welt und ohne Grafikausgabe prüfbar. Die Soldaten-Instanzen (mittel und fern) sind davon
unberührt: sie zeichnen weiter einen Grundkörper je Instanz, der zusammengesetzte Körper gilt nur für die
Actor-Stufe, deren Zahl P3-M3 auf 256 begrenzt. Obergrenze also 768 Aufrufe für Soldaten.

**Gemessen wird das erst in GR-M4**, dem Grafik-Lastfall mit Zeichenaufrufen, Dreiecken und Speicher. Bis
dahin ist die obige Tabelle eine Rechnung, keine Messung – und der Sichttest ist der einzige Nachweis, dass
die Silhouetten überhaupt richtig aussehen.

## Stand der Budgets (Kapitel KA abgeschlossen, Block KA-C Waffenwirkung, 2026-11-05)

Gemessen nach KA-M8 bis KA-M10 (Batteriesalve, Vorhalt, Flugabwehr, Fallkurve; Feuerkampf im Raum und
Sicherung; Brand im Gebäude und Löschen), 5 032–5 056 Soldaten, 600 Schritte:

| Lastfall | Ziel (Mittel / p99) | nach KA-B | nach KA-M8 | **nach KA-C** | |
|---|---|---|---|---|---|
| Fight | 5,4 / 8 ms | 6,65 / 10,45 ms | 6,43 / 11,56 ms | **7,21 / 12,52 ms** | über dem Ziel (unverändert) |
| Combined | 6 / 12 ms | 7,02 / 13,43 ms | 6,52 / 12,89 ms | **7,10 / 13,72 ms** | über dem Ziel (unverändert) |
| Urban | 8 / 12 ms | 5,04 / 8,10 ms | – | **5,07 / 8,77 ms** | ✓ |
| Urban2 | 8 / 12 ms | 6,08 / 9,68 ms | – | **6,26 / 9,87 ms** | ✓ |
| Armor | 8 / 12 ms | 9,04 / 12,44 ms | 8,67 / 13,30 ms | **9,47 / 14,06 ms** | über dem Ziel (unverändert) |

**Die beiden Lastfälle, in denen KA-M9 und KA-M10 überhaupt laufen, sind im Budget.** Nur Urban und Urban2
haben begehbare Gebäude, Räumen Raum für Raum und Brand; sie steigen um 0,03 bzw. 0,18 ms im Mittel. Das ist
der gemessene Preis des Kapitels: **unter 0,2 ms**.

Fight, Combined und Armor haben **keine Gebäude und keinen Brand** – dort kann nichts aus KA-M9/KA-M10 laufen.
Trotzdem liegen sie 0,6–0,8 ms über der Messung nach KA-M8. Drei Nachweise, dass das die Messstreuung dieses
Rechners ist und keine neue Last:

1. **Fight dreimal hintereinander gemessen:** 7,21 / 12,52 – 7,35 / 11,76 – 6,78 / 10,78 ms. Die Streuung
   zwischen zwei Läufen desselben Stands beträgt also **0,57 ms im Mittel und 1,75 ms im p99** und ist damit
   größer als der Unterschied zur Messung nach KA-M8.
2. **Die Abschnittszeiten steigen gleichmäßig**, nicht an einer Stelle: Combat +0,40, Follow +0,19,
   CombatTargets +0,14, Perception +0,09, Movement +0,08, Morale +0,03, Separation +0,03 ms – rund +10 % über
   alle Abschnitte, auch über solche, die das Kapitel nie angefasst hat. Eine neue Rechnung schlägt in einem
   Abschnitt zu, nicht in allen.
3. **Idle ist unverändert:** 3,34 / 4,79 ms gegen 3,23 / 4,67 ms am Vormittag desselben Tages (+0,11 ms). Idle
   rechnet kein Gefecht, keine Gebäude und keinen Brand. Move (4,36 / 6,76 gegen 3,96 / 5,66) zeigt dieselbe
   Streuung in einem Lastfall, den das Kapitel ebenfalls nicht berührt.

Die drei Überschreitungen bei Fight, Combined und Armor bestehen unverändert seit **KA-A** und haben die
bekannte Ursache: die **Grundlast ist seit Mitte Oktober um etwa 1 ms gestiegen**, in allen Lastfällen, auch
ohne Gefecht (Tabelle im Abschnitt zu KA-A). Das bleibt eine eigene Untersuchung außerhalb von Kapitel KA.

**Kein neuer Lastfall:** Kapitel KA bringt keinen eigenen Lastfall mit. Die Deckung und die Gefechts-KI messen
Fight und Combined, der Häuserkampf und der Brand Urban und Urban2, die Waffenwirkung Armor – alle fünf waren
vorher da und sind in jedem Block mitgemessen worden.

## Stand der Budgets (Block KA-B, Kampfwert und KI-Entscheidungen, 2026-11-05)

Gemessen nach KA-M6 und KA-M7 (Kampfwert statt Kopfzahl; Verzögern, Beobachten, Koordination,
Feueranforderung gegen Deckung), 5 032–5 120 Soldaten, 600 Schritte:

| Lastfall | Ziel (Mittel / p99) | nach KA-A | nach KA-B | |
|---|---|---|---|---|
| Fight | 5,4 / 8 ms | 6,74 / 12,04 ms | **6,65 / 10,45 ms** | über dem Ziel (unverändert) |
| Combined | 6 / 12 ms | 6,94 / 13,70 ms | **7,02 / 13,43 ms** | über dem Ziel (unverändert) |
| Armor | 8 / 12 ms | 8,84 / 13,26 ms | **9,04 / 12,44 ms** | über dem Ziel (unverändert) |
| Brigade | 10 / 15 ms | – | **7,42 / 13,45 ms** | ✓ |
| Urban | 8 / 12 ms | 4,89 / 8,21 ms | **5,04 / 8,10 ms** | ✓ |
| Urban2 | 8 / 12 ms | 6,13 / 10,25 ms | **6,08 / 9,68 ms** | ✓ |

**KA-B kostet nichts Messbares.** Die Unterschiede zu KA-A liegen zwischen −1,6 und +0,2 ms und damit in der
Streuung zwischen zwei Läufen; keine neue Überschreitung, keine Verschlechterung eines Ziels. Das war zu
erwarten: der Kampfwert wird einmal je Verband und Entscheidung gerechnet (Entscheidungstakt, nicht je
Schritt), die Navmesh-Prüfung für den Raum im Rücken nur bei Kontakt, und die Koordination ist ein
Durchgang über die Angriffsansprüche (so viele wie Verbände).

Die drei Überschreitungen bei Fight, Combined und Armor bestehen seit KA-A und haben eine andere Ursache –
siehe den folgenden Abschnitt: die Grundlast ist seit Mitte Oktober um etwa 1 ms gestiegen, auch in
Lastfällen ohne Gefecht. Das bleibt eine eigene Untersuchung außerhalb von Kapitel KA.

## Stand der Budgets (Block KA-A, Kampf in der Tiefe, 2026-11-05)

Gemessen nach KA-M1 bis KA-M5 (Deckung im Gebäude, Teildeckung, Gefahrenkarte mit Höhe, Deckungswahl),
5 040 Soldaten, 600 Schritte:

| Lastfall | Ziel (Mittel / p99) | Gemessen | |
|---|---|---|---|
| Fight | 5,4 / 8 ms | **6,74 / 12,04 ms** | über dem Ziel |
| Combined | 6 / 12 ms | **6,94 / 13,70 ms** | über dem Ziel |
| Armor | 8 / 12 ms | **8,84 / 13,26 ms** | über dem Ziel |
| Urban | 8 / 12 ms | **4,89 / 8,21 ms** | ✓ |
| Urban2 | 8 / 12 ms | **6,13 / 10,25 ms** | ✓ |

**KA-A ist nicht die Ursache.** Zwei Nachweise:

1. **Gegenprobe mit Schalter.** Neu: `MilSim.Combat.PartialCover` (1 = Teildeckung wirkt auf die Trefferfläche,
   0 = ganzer Körper wie vor Kapitel KA). Fight mit Teildeckung 6,74 / 12,04 ms, **ohne** Teildeckung
   6,82 / 11,08 ms – im Mittel kein Unterschied, der p99-Abstand liegt in der Streuung zwischen zwei Läufen
   (zwei Läufe mit Teildeckung ergaben 7,22 / 11,88 und 6,74 / 12,04).
2. **Abschnitt Cover** kostet 0,045–0,071 ms im Mittel – unverändert gegenüber dem Stand vor dem Kapitel
   (0,051–0,053 ms am 2026-10-19), obwohl jetzt Tausende Deckungspunkte in den Gebäuden liegen.

**Der eigentliche Befund: die Grundlast ist seit Mitte Oktober um etwa 1 ms gestiegen** – in **allen**
Lastfällen, auch in solchen ohne Gefecht und ohne Deckungssuche:

| Lastfall | 2026-10-19 | 2026-11-05 | Differenz |
|---|---|---|---|
| Idle | 2,44–2,48 / 3,77–3,93 ms | 3,23 / 4,67 ms | +0,8 |
| Move | 3,04–3,10 / 4,58–5,10 ms | 3,96 / 5,66 ms | +0,9 |
| Urban | 3,35–3,54 / 4,65–6,24 ms | 4,89 / 8,21 ms | +1,4 |
| Fight | 5,32–5,44 / 8,71–9,29 ms | 6,74 / 12,04 ms | +1,4 |
| Armor | 6,99–7,38 / 10,52–10,79 ms | 8,84 / 13,26 ms | +1,7 |

Idle rechnet kein Gefecht, keine Deckungssuche und keine Gefahrenkarte – dort kann weder KA-A noch irgendein
Kampfsystem die Ursache sein. Zwischen den beiden Messzeitpunkten liegen die Kapitel UT (Einheitentaktik),
S (Strukturen 3), B zweite Stufe (See), SL, M2, UP sowie zwei Runden Spieltest-Korrekturen. Die Ursache ist
**nicht untersucht**; in Frage kommen ein Subsystem, das seither jeden Schritt läuft, und der Zustand des
Rechners (die Messungen vom 2026-10-13 tragen ausdrücklich den Vermerk „ohne Rechnerlast"). Das gehört in eine
eigene Untersuchung, nicht in Kapitel KA.

## Stand der Budgets (Abschluss Nahkampf und Erfahrung, N-M8)

| Budget | Ziel | Gemessen (5 040 Soldaten) |
|---|---|---|
| Simulation Tactics, Mittel / p99 | akzeptiert 6,00 / ≤ 10 ms | **4,43 / 7,88 ms** (Lastfall jetzt mit Angriff/Einbruch und gemischter Erfahrung) |
| Simulation Fight, Mittel / p99 | akzeptiert 5,41 / ≤ 8 ms | **5,68 / 8,56 ms** |
| Simulation Assault, Mittel / p99 | ≤ 5 / ≤ 10 ms | **3,98 / 6,40 ms** |
| Simulation Mech, Mittel / p99 | akzeptiert 7,95 / ≤ 12 ms | **8,09 / 11,95 ms** |

## Stand der Budgets (Abschluss Taktikkapitel, T-M9)

| Budget | Ziel | Gemessen (5 040 Soldaten) | Erfüllt |
|---|---|---|---|
| Simulation Tactics, Mittel / p99 | ≤ 5 / ≤ 10 ms | **6,00 / 9,87 ms** | Mittel ✗ – vom Benutzer akzeptiert (2026-10-12) |
| Simulation Fight, Mittel / p99 | akzeptiert 4,52 / ≤ 8 ms | **5,41 / 7,72 ms** | Mittel ✗ – vom Benutzer akzeptiert (2026-10-12) |
| Simulation Assault, Mittel / p99 | ≤ 5 / ≤ 10 ms | **3,73 / 5,53 ms** | ✓ |
| Simulation Mech, Mittel / p99 | akzeptiert 7,95 / ≤ 12 ms | **7,32 / 10,29 ms** | ✓ |

## Stand der Budgets (Abschluss Formationskapitel, F-M7)

| Budget | Ziel | Gemessen (5 040 Soldaten) | Erfüllt |
|---|---|---|---|
| Simulation Fight, Mittel | ≤ 4 ms | **4,52 ms** | ✗ – vom Benutzer akzeptiert (2026-10-12) |
| Simulation Fight, p99 | ≤ 8 ms | **6,60 ms** | ✓ |
| Simulation Assault, Mittel / p99 | ≤ 5 / ≤ 10 ms | **3,44 / 4,85 ms** | ✓ |
| Simulation Mech, Mittel / p99 | akzeptiert 7,95 / ≤ 12 ms | **7,27 / 11,36 ms** | ✓ (besser) |
| Befehl an 5 000 | ≤ 30 ms | ≤ **17,2 ms** (Order) | ✓ |
| Frame (headless) | – | **9,13 ms**, Darstellung **1,69 ms** | ✓ |

## Stand der Budgets (Abschluss Phase 5, P5-M9)

| Budget | Ziel | Gemessen (5 040 Soldaten) | Erfüllt |
|---|---|---|---|
| Simulation Mech, Mittel | ≤ 6 ms | **7,95 ms** | ✗ – vom Benutzer akzeptiert (2026-10-12); darf nicht schlechter werden |
| Simulation Mech, p99 | ≤ 12 ms | **11,37 ms** | ✓ |
| Simulation Fight, Mittel | ≤ 4 ms | **4,01 ms** | ≈ (Streuung ±10 %) |
| Simulation Fight, p99 | ≤ 8 ms | **5,46 ms** | ✓ |
| Simulation Assault, Mittel / p99 | ≤ 5 / ≤ 10 ms | **2,99 / 3,96 ms** | ✓ |
| Befehl an 5 000 | ≤ 30 ms | ≤ **11,4 ms** (Assault 2 520), Mech **8,9 ms** | ✓ |
| Frame (headless) | – | **9,00 ms**, Darstellung **1,65 ms** | ✓ |

## Stand der Budgets (Abschluss Phase 4, P4-M9)

| Budget | Ziel | Gemessen (5 040 Soldaten) | Erfüllt |
|---|---|---|---|
| Simulation Assault, Mittel | ≤ 5 ms | **2,95 ms** | ✓ |
| Simulation Assault, p99 | ≤ 10 ms | **6,45 ms** | ✓ |
| Simulation Fight, Mittel | ≤ 4 ms | **3,94 ms** → P5-M0: **3,43 ms** | ✓ |
| Simulation Fight, p99 | ≤ 8 ms | **7,90 ms** → P5-M0: **4,92 ms** | ✓ |
| Befehl an 5 000 | ≤ 30 ms | Order **19,3 ms**, Assault **29,5 ms** → P5-M0: ≤ **10,5 ms** (verteilt) | ✓ |
| Darstellung Spielthread | ≤ 3 ms | **1,65 ms** (Frame-Lasttest) | ✓ |
| Speicher Simulationsdaten | ≤ 50 MB | **4,1 MB** | ✓ |

Fight und Befehlsspitze liegen nach Phase 4 nahe an der Grenze (KI greift an → zusätzliche Befehlsketten, Moral, Deckung). Reserve für Phase 5 schaffen: siehe „Verlauf P4-M8/M9“.

## Stand der Budgets (nach P3-M6)

| Budget | Ziel | Gemessen (5 040 Soldaten) | Erfüllt |
|---|---|---|---|
| Simulation Fight, Mittel | ≤ 4 ms | **3,16 ms** | ✓ |
| Simulation Fight, p99 | ≤ 8 ms | **6,22 ms** | ✓ |
| Befehl an 5 000 (Order, ein Befehl je Seite) | ≤ 30 ms | **7,5 ms** (Move, 180 Einzelbefehle: 9,3 ms) | ✓ |
| Darstellung Spielthread | ≤ 3 ms | **1,59 ms** (Frame-Lasttest) | ✓ |
| Speicher Simulationsdaten | ≤ 50 MB | **3,4 MB** | ✓ |
| 60 FPS in der Übersicht | 16,7 ms/Frame | headless 8,9 ms/Frame (Spielthread); Sichttest des Benutzers mit 5 040 Soldaten im Gefecht: „funktioniert gut“ (keine GPU-Messwerte erhoben) | ✓ (Sichttest) |

## Profiling-Leitfaden

1. **Erst messen, dann ändern.** Ausgangswert mit `Automation RunTests MilSimPerf.` (headless, ~4 min) oder gezielt `MilSimPerf.Stress.<Lastfall>_<N>`; Ergebnis in `Saved/Benchmarks/summary.csv` und `Bench_*.json` (Abschnitte mit Mittel/p50/p95/p99/Max, Zähler).
2. **Engpass eingrenzen:** Abschnitt mit dem größten Mittel suchen, dann Zähler daneben ansehen (z. B. hoher `NavRaycasts`/`PathQueries` → Navigation, `TargetSearchesDeferred` > 0 → Sichtlinien-Budget, `CombatTargets` hoch bei wenig `LineOfSightTraces` → Rasterabfrage).
3. **Tiefer:** Unreal Insights (`-trace=cpu,stats` beim Start, Bereiche `MilSim_<Abschnitt>`), im Spiel `stat MilSim` und `stat unit`; Lastszenario per `L_Phase3_Stress` (Szenario-Actor) oder `MilSim.Bench.Spawn/Orders`.
4. **Neue Abschnitte/Zähler:** `EMilSimSegment`/`EMilSimCounter` (Core) + Namen + `DECLARE_CYCLE_STAT_EXTERN`/`DEFINE_STAT` (Game) ergänzen, mit `MILSIM_PROFILE_SCOPE`/`MILSIM_PROFILE_COUNT` messen.
5. **Ergebnis absichern:** Verhalten darf sich durch Optimierungen nicht ändern – Schüsse/Treffer/Strecke im Bericht vergleichen, `MilSim.Game.Integration.Reproducibility` muss bitgleich bleiben; gewollte Verhaltensänderungen dokumentieren.
6. **Vergleiche nur innerhalb einer Sitzung** (Streuung ±10 %), Werte mit Meilenstein in diesem Dokument festhalten.
7. **Neue Systeme** an den Simulations-LOD koppeln (teure Pruefungen nur High oder gestaffelt), Navmesh-Abfragen über `UMilNavClearanceSubsystem` vorfiltern, Fernabfragen über `QueryRadiusInGroups`/`QuerySegment`.

## Verlauf

### Ausrüstung und Spezialisierung E-M1 … E-M10 (2026-10-12)

Trefferzonen/Schutz nur je Treffer, Zusatzwaffen und Steilfeuer nur bei Ereignissen bzw. für Soldaten mit Zusatzwaffe (Schleife über einen Zeiger je Einheit), selbstständige Zielprüfung gestaffelt alle 0,5 s. Messungen 5 040 (Mittel / p99 ms):

| Stand | Fight | Mech | Tactics | Assault | Combined | Hinweis |
|---|---|---|---|---|---|---|
| E-M6 | 5,85 / 8,72 | 7,73 / 11,25 | 4,38 / 7,01 | 4,17 / 6,75 | – | erste gültige Messung des Kapitels (zwei Läufe davor mit falschem Filter `_5040` = keine Messung) |
| E-M7 | 5,61–5,79 / 8,60–9,06 | 7,45 / 10,37 | 4,31 / 7,03 | 3,88 / 5,45 | – | ein Fight-Ausreißer 6,76 / 12,61 bei gleichen Schüssen |
| E-M8 | 5,69 / 8,77 | 7,36 / 10,36 | 4,20 / 6,53 | 3,87 / 5,77 | – | |
| E-M9 | 5,70 / 8,89 | 7,43 / 10,39 | 4,21 / 6,30 | 4,05 / 6,32 | – | |
| E-M10 (Rechnerlast) | 7,68 / 12,08 | 11,31 / 17,17 | 6,69–6,88 / 10,7–11,4 | 5,35 / 8,49 | 6,42 / 13,32 | **Baldur's Gate 3 lief parallel**: Tactics bei identischen Schüssen/Treffern +60 % → Werte ungültig, nur Verhältnisse |

**Gefundener Fehler (E-M10):** Die Feueranforderung war als Auftrag angelegt und löste den laufenden Auftrag (z. B. Angriff) der Anfordernden ab; mit der KI-Feueranforderung entstand Auftragswechsel und Neuplanung → im Lastfall Combined Befehls-p99 10 ms, Spitzen 20 ms, Schritt-p99 20 ms. Jetzt Sofortbefehl ohne Auftrag: Combined 8,92 / 20,14 → 6,42 / 13,32 ms in derselben Reihe; Fight wieder mit dem früheren Gefechtsverlauf (11 840 / 2 509 Schüsse/Treffer). Strahltests hoch fliegender Granaten nur in Bodennähe (bis 30 m über Mündung/Ziel) brachte kaum etwas (Granaten sind nicht der Engpass).

### Nahkampf und Erfahrung N-M1 … N-M8 (2026-10-12)

Erfahrung kostet fast nichts (Faktoren an vorhandenen Stellen, Punkte bei Ereignissen, Gefechtsprüfung 1 Hz); Handgranaten und Nahkampf nur bei Ereignissen bzw. für markierte Soldaten im Einbruch. Lastfall Tactics seit N-M8: Seite 0 mit der Taktik Angriff (Einbruch mit Handgranaten/Nahkampf), Stufen je Verband reihum (Rekrut … Elite). Weitere Werte 5 040: Idle 2,54, Move 2,80, Order 2,91, Far 1,88 ms. Zwischenmessung nach N-M7: Fight 5,49 / 8,19 ms, Tactics 6,06 / 10,06 ms. Abschlussmessung (Wiederholungen): Fight 5,68–6,17 / 8,56–9,80 ms, Mech 8,09–8,29 / 11,95–12,91 ms – **auch die unveränderten Lastfälle Idle/Move/Order liegen in dieser Sitzung 5–8 % höher** (gleiche Schüsse/Treffer wie vorher), daher vermutlich Maschinendrift; **offen:** Fight-p99 über 8 ms und Mech-Mittel über 7,95 ms – in einer frischen Sitzung erneut messen, bei Bestätigung Kampfsystem (Zielsuche) optimieren. Tactics mit Einbruch deutlich besser (4,43 / 7,88 ms, weniger Feuer, Gegner schneller ausgeschaltet).

### Taktikkapitel T-M1 … T-M9 (2026-10-12)

Lastfall **Tactics** 5 040: Mittel 5,997 ms, p95 8,409, p99 9,870, Max 12,222 ms. Erste Messung mit KI-Taktiken: Tactics 6,80 / 19,43 ms, Fight 5,82 / 8,81 ms, Mech 8,10 / 12,72 ms. Maßnahmen: Kontakte ohne Sortieren suchen (`FMilContactList::FindNearest`/`CountNear` statt `GetSorted` je Taktik/KI-Entscheidung), Prüfungen der Taktiken nach ihrer ID über die Schritte verteilt, Neubewertung der Ziele nach Niederhalten/Angriff gestaffelt über 0,5 s (vorher alle Soldaten eines Teils im selben Schritt: bis 311 Zielsuchen, CombatTargets p99 15 ms), Niederhalten auf einen Ort alle 2,5 s statt 1,2 s. Weitere Werte 5 040: Idle 2,34, Move 2,58, Order 2,68, Far 1,74 ms. Tactics-Mittel und Fight-Mittel über dem Budget – die Gegner-KI kämpft mit Taktiken aus Stellungen und schießt mehr (Fight 11 225 statt 8 844 Schüsse); **vom Benutzer akzeptiert (2026-10-12)**, Werte dürfen nicht schlechter werden.

### Formationskapitel F-M1 … F-M6 (2026-10-12)

| Lastfall 5 040 | Mittel | p95 | p99 | Max |
|---|---|---|---|---|
| Idle | 2,58 | 3,40 | 3,88 | 4,48 |
| Move | 2,90 | 3,96 | 4,86 | 7,82 |
| Fight | 4,52 | 5,68 | 6,60 | 8,90 |
| Order | 2,98 | 4,10 | 6,95 | 17,19 |
| Far | 1,83 | 2,31 | 3,08 | 5,36 |
| Assault | 3,44 | 4,28 | 4,85 | 14,71 |
| Mech | 7,27 | 9,76 | 11,36 | 14,33 |

Die neue Standardform der Gruppe (Schützenreihe, tief gegliedert) verändert die Gefechtsgeometrie der Lastfälle: Fight stieg zunächst auf 5,07 / 8,80 ms (p99 über Budget). Ursache: hintere Soldaten prüften jeden Schritt „eigene Leute in der Schusslinie“ (Segmentabfrage) → jetzt erst nach 0,5 s erneut (`FriendlyBlockSteps`) → 4,52 / 6,60 ms. Der Rest kommt von mehr Soldaten mit Gegnern in Wirkweite (mehr Zielsuchen/Sichtlinien). Gegenprobe mit „Linie nebeneinander“ als Standard: 5,62 ms (alle schießen, 11 801 statt 8 844 Schüsse) – die Last hängt von der Formation ab. Mech wurde besser (Kolonne statt Fahrzeuge nebeneinander). Idle/Move/Assault leicht höher (Streuung bzw. tiefere Formationen).

### P5-M5 … P5-M9 – Fahrzeugkampf, Boot, Hubschrauber, Fahrzeug-KI, Lastfall Mech (2026-10-12)

| Lastfall | 504 | 1 008 | 2 520 | 5 040 (Mittel / p95 / p99 / Max) |
|---|---|---|---|---|
| Idle | 0,20 | 0,43 | 1,06 | 2,23 / 2,92 / 3,42 / 4,39 |
| Move | 0,36 | 0,62 | 1,37 | 2,60 / 3,07 / 3,52 / 6,94 |
| Fight | 0,83 | 1,49 | 2,58 | 4,01 / 4,89 / 5,46 / 7,06 |
| Order | 0,31 | 0,59 | 1,46 | 2,60 / 3,03 / 3,83 / 12,43 |
| Far | 0,22 | 0,39 | 1,02 | 1,87 / 2,81 / 3,29 / 4,49 |
| Assault | 0,55 | 0,93 | 1,73 | 2,99 / 3,66 / 3,96 / 14,08 |
| **Mech** | 1,52 | 2,64 | 4,60 | **7,95 / 10,27 / 11,37 / 13,70** |

**Lastfall Mech:** Template `DA_Org_PlatoonMot` (Zugführung + 3 Gruppen mit je einem Jeep, `UMilSimSettings::BenchmarkMechTemplate`), beim Start aufgesessen (`MountImmediately`), dann wie Assault (Annäherung, Kontakt, Absitzen, Gefecht). Bei 5 040 Soldaten 540 Jeeps.

**Weg von 36 ms auf 7,95 ms (Mittel):**
1. Fahrzeug-Raumraster im Kampf (`VehicleGrid`, je Schritt neu): Strahlen prüfen nur Fahrzeuge nahe der Strecke (`QuerySegment`), Zielsuche nur im Umkreis.
2. Waffenstation: Zielsuche nur in gegnerischen Gruppen (`QueryRadiusInGroups`), nächste Kandidaten ohne Vollsortierung; mit gültigem Ziel nur alle 2 s neu suchen.
3. MG-Daten: Geschoss-Grenze 600 m, Feuerstoß 5 Schuss, Pause 1,5 s.
4. Infanterie wählt Fahrzeugziele nur unter den zwei nächsten mit Sichtlinie.
5. Verbands-KI gestaffelt (`DecisionStep`) statt alle Verbände im selben Schritt.
6. Bodenhöhe der Landfahrzeuge nur nach 2 m Fahrt neu gemessen; Nachrücken nur nach Ausfall geprüft; Fahrzeug-Sichtlinien der Aufklärung begrenzt, Motorgeräusch über die Schritte verteilt.

**Entscheidung (2026-10-12):** Benutzer akzeptiert 7,95 ms. Der Rest im Mech-Mittel ist vor allem die Schussmenge der 540 MGs (Geschosse, Treffer-, Sichtlinienprüfung). Mögliche Wege: Ergebnis akzeptieren, MG-Feuerrate/Pausen in den Daten senken, Budget anpassen – Entscheidung des Benutzers. Fight 5 040 mit 4,01 ms an der Grenze (Streuung, vorher 3,43–4,02 ms).

### P5-M2 … P5-M4 – Fahrzeuge, Besatzung, Bodenbewegung (2026-10-12)

| Lastfall 5 040 | Mittel | p95 | p99 | Max |
|---|---|---|---|---|
| Idle | 2,15 | 2,67 | 3,46 | 4,12 |
| Move | 3,02 | 4,37 | 5,67 | 7,51 |
| Fight | 4,02 | 5,14 | 6,00 | 8,15 |
| Order | 2,72 | 3,28 | 4,46 | 13,52 |
| Far | 1,92 | 3,07 | 3,54 | 4,67 |
| Assault | 2,95 | 3,58 | 4,46 | 14,31 |

Die Lastfälle enthalten noch keine Fahrzeuge (Lastfall „Mech“ folgt in P5-M9). Fight an der Grenze (Wiederholungen nach P5-M2: 3,65 / 3,74 ms → Streuung); zweiter Navmesh-Agent verlängert nur den Kartenstart. Beobachten: Move 2,4 → 3,0 ms.

### P5-M1 – Wahrnehmung (2026-10-12)

| Lastfall 5 040 | Mittel | p95 | p99 | Max |
|---|---|---|---|---|
| Idle | 2,18 | 2,78 | 3,28 | 4,08 |
| Move | 2,85 | 3,88 | 4,48 | 8,43 |
| Fight | **3,92** | 4,92 | **5,88** | 7,99 |
| Order | 2,92 | 3,93 | 5,47 | 15,77 |
| Far | 1,91 | 3,12 | 3,86 | 5,84 |
| Assault | 3,12 | 4,12 | 5,45 | 18,02 |

Budgets erfüllt (Fight knapp unter 4 ms; Lauf insgesamt ~10 % langsamer als P5-M0, auch in Lastfällen ohne Kampf → Messrauschen). Lehre: Aufklärung je Soldat bis 400 m kostete 7,3 ms (Sichtlinien-Budget erschöpft), je Verband mit Einzelprüfung aller Gegner im Umkreis noch 5 ms; erst die Stichprobe über gegnerische Verbände (Schwerpunkt/Radius) bringt die Kosten auf ~0,3 ms.

### P5-M0 – Leistungsreserve (2026-10-11)

| Lastfall 5 040 | Mittel | p95 | p99 | Max | Befehle Max |
|---|---|---|---|---|---|
| Idle | 1,92 | 2,33 | 2,40 | 2,49 | – |
| Move | 2,36 | 2,82 | 3,05 | 6,52 | 3,80 |
| Fight | **3,43** | 4,28 | **4,92** | 8,70 | 4,33 |
| Order | 2,47 | 2,98 | 3,68 | 13,74 | 10,07 |
| Far | 1,82 | 3,06 | 3,50 | 4,44 | 2,28 |
| Assault | 2,68 | 3,28 | 4,11 | 13,75 | 10,53 |

Vorher (P4-M9): Fight p99 7,90 ms, Assault-Befehlsspitze 29,5 ms. Ziel P5-M0 (Fight p99 < 7 ms, Spitze < 20 ms) erreicht.

- **Formations-Neuberechnung nur für betroffene oberste Verbände** (`BuildFollowAssignmentsForRoots`, `UMilFormationSubsystem::RebuildAssignments`): Ausfälle, Spreizungswechsel, Abkoppeln, Selbstständigkeit und Formationswechsel (`OnOrgLayoutChanged`) rechnen nur ihren obersten Verband neu; unveränderte Folge-Einträge behalten ihren Zustand. Vollständig nur noch bei Strukturänderungen (`OnHierarchyChanged`). FormationAssign im Fight: p99 2,56 → 0,27 ms.
- **Befehlsausführung verteilt:** höchstens 1 500 befehligte Einheiten je Schritt (mindestens ein Befehl), Rest im nächsten Schritt in gleicher Reihenfolge – zählbasiert, also reproduzierbar.


### P4-M8 / P4-M9 – KI ausgebaut, Abschluss (2026-10-11)

| Lastfall 5 040 | Mittel | p95 | p99 | Max | Befehle Max |
|---|---|---|---|---|---|
| Idle | 1,93 | 2,35 | 2,49 | 2,97 | – |
| Move | 2,37 | 2,85 | 3,46 | 13,04 | 10,30 |
| Fight | 3,94 | 6,52 | 7,90 | 13,31 | 10,51 |
| Order | 2,47 | 2,91 | 3,56 | 22,20 | 19,25 |
| Far | 1,88 | 3,06 | 3,99 | 9,60 | 7,13 |
| **Assault** | **2,95** | 5,36 | **6,45** | 34,73 | 29,52 |

Assault 5 040 (30 s): 970 Aufträge (Ketten + Teilaufträge + KI-Aufträge), 1 965 Schüsse, 609 Treffer, 47 Soldaten in Deckung und 45 unterdrückt am Ende. Assault 500/1 000/2 500: 0,46 / 0,83 / 1,62 ms Mittel.

**Gefundener Engpass:** Das Debug-Panel (`SMilOrgTreePanel`) baute bei *jeder* Hierarchieänderung den ganzen Organisationsbaum neu auf. Jede Befehlskette macht ihre Unterverbände selbstständig (`TakeCommandOf` → `OnHierarchyChanged`); 180 Ketten in einem Schritt ergaben **745 ms** Befehlsspitze, und die angreifende KI hob im Fight das p99 auf 12,4 ms. Jetzt markiert das Panel nur und baut höchstens einmal je Frame neu auf → Spitze 26–30 ms, Fight p99 6,9–7,9 ms. Lehre: Empfänger von Hierarchie-Ereignissen müssen billig sein (bündeln).


### P4-M7 (2026-10-11)

Fight 5 040: Mittel **3,80 ms**, p99 **6,82 ms** (Budget erfüllt). Deckungssuche mit Pfadsuche (~6 Pfade je Schritt), Feuerdisziplin-Prüfung nur bei schussbereiter Waffe. Stress-Karte: 2 032 Deckungspunkte (Erzeugung einmalig beim Start).

### P4-M4 … P4-M6 (2026-10-11)

Fight 5 040 nach P4-M6: Mittel **3,52 ms**, p99 **6,53 ms** (Budget erfüllt). Moral-Tick und Beinahetreffer kosten ~0,1 ms; durch Unterdrückung weniger Schüsse in 30 s (8 011 → 5 702) bei etwa gleich vielen Treffern. Move 2,52 / Idle 1,85 / Far 1,76 ms.

### GR-M4 – Grafik-Lastfall (2026-11-11)

Erste Messung **mit** Grafik (`sh Scripts/run_gfx.sh "MilSimPerf.Graphics." 16`): Karte L_Phase3_Stress, Lastfall
Fight in Echtzeit, je 300 Bilder nach dem Einschwingen. Kamera **nah** (60 m, mitten in einer Front) und **weit**
(800 m, Uebersicht); Qualitaetsstufen der Engine 0 bis 3. AMD Radeon RX 9060 XT, rund 1900 x 900 (s. Grenzen).

| Lauf | Bilder/s | Bild ms (p95) | Spiel-Thread ms | Grafikkarte ms | Zeichenaufrufe | Actor / Instanzen |
|---|---|---|---|---|---|---|
| 1000, nah, niedrig / mittel / hoch / episch | 87 / 84 / 78 / 85 | 11,6–12,9 (15,1–16,8) | 11,5–12,9 | 1,9 / 2,6 / 3,5 / 4,3 | 497–537 | 45 / 1275 |
| 1000, weit, niedrig / mittel / hoch / episch | 108 / 88 / 105 / 102 | 9,3–11,3 (12,7–16,6) | 9,1–11,3 | 1,8 / 2,4 / 3,1 / 3,8 | 191–203 | 0 / 1008 |
| 5000, nah, niedrig / mittel / hoch / episch | 42 / 42 / 42 / 42 | 23,8–24,1 (34,2–34,9) | 23,8–24,1 | 1,9 / 2,5 / 3,2 / 4,0 | 674–699 | 111 / 5595 |
| 5000, weit, niedrig / mittel / hoch / episch | 59 / 57 / 58 / 58 | 17,0–17,7 (28,9–29,7) | 17,0–17,7 | 2,3 / 2,6 / 3,1 / 3,6 | 189–203 | 0 / 5514 |

**Was die Zahlen sagen:**
- **Die Grafikkarte ist mit Platzhaltern nicht die Grenze** (2 bis 4 ms). Begrenzend ist der **Spiel-Thread**:
  Simulation des Gefechts plus Fortschreiben der Darstellung. Bei 5000 Soldaten im Gefecht liegt dieser Rechner
  bei 42 Bildern/s (nah) bzw. 58 (weit) - **unter 60**, und das auf einem Rechner oberhalb des Mindestziels.
- **Nah kostet rund 7 ms mehr als weit** bei 5000 Soldaten (111 Einheiten als eigene Actor, dazu fast 500
  Zeichenaufrufe mehr). Das ist der Preis der Nahdarstellung, nicht der Masse.
- **Die Qualitaetsstufen der Engine aendern fast nichts** (nur die Grafikkarten-Zeit, 1,9 -> 4,0 ms). Mit
  Platzhaltern gibt es nichts, was sie abschalten koennten. Die Stufen des Spiels (GR-M11) lassen sich daraus
  **noch nicht** ableiten - sie brauchen echte Inhalte oder eigene Schalter (Sichtweite der Nahdarstellung,
  Zahl der Actor).

**Grenzen der Messung:**
- Ein Rechner (AMD Radeon RX 9060 XT), nicht das Mindestziel aus dem Konzept. Das Budget "60 Bilder/s bei mittel
  auf dem Mindestziel" ist damit **nicht** nachgewiesen und wird vom Test bewusst nicht geprueft.
- Der Lauf rechnet das Bild ausserhalb des Bildschirms (`-RenderOffscreen`) im Editor-Prozess. Die
  **Render-Thread-Zeit** meldet die Engine so nicht (sie wird nur beim Zeichnen eines Fensters gesetzt) - Spalte
  0. Im Spielfenster liefert `MilSim.Gfx.Measure` sie.
- Die Aufloesung war nicht fest: das Fenster schrumpfte von Lauf zu Lauf (1914 x 1042 bis 1872 x 728). Bei 2 bis
  4 ms Grafikkarten-Zeit aendert das die Aussage nicht, fuer echte Inhalte muss es behoben werden.
- **Dreiecke:** Die Engine zaehlte 9 000 bis 15 000 je Bild. Das ist fuer 5000 Instanzen auffaellig wenig und
  **nicht nachgeprueft** - der Zaehler ist mit Vorsicht zu lesen, bis ein Lauf mit bekanntem Modell ihn bestaetigt.
- Editor-Prozess, kein gepacktes Spiel: Der Spiel-Thread traegt Editor-Last mit.

Berichte: `Saved/Benchmarks/Graphics_<Name>_<Zeit>.json`, Zeilen in `Saved/Benchmarks/graphics.csv`.

### GR-M11 – Grafikstufen des Spiels gemessen (2026-11-11)

Grafik-Lastfall jetzt je **Spielstufe** (P0 Niedrig, P1 Mittel, P2 Hoch aus `UMilSimSettings::GraphicsPresets`),
nach der Korrektur der Profilabfrage. Lastfall Fight, 300 Bilder, AMD Radeon RX 9060 XT, rund 1900 x 900.

| Lauf | Actor | Bilder/s | Bild ms (p95) | Grafikkarte ms | Darstellung ms |
|---|---|---|---|---|---|
| 1000 nah, Niedrig / Mittel / Hoch | 0 / 46 / 135 | 111 / 89 / 70 | 9,0 / 11,2 / 14,4 (12,5 / 16,4 / 18,3) | 2,0 / 2,7 / 4,0 | 0,35 / 0,87 / 1,63 |
| 1000 weit, Niedrig / Mittel / Hoch | 0 | 112 / 110 / 112 | 8,9–9,1 (12,0–13,8) | 2,0 / 2,5 / 3,4 | 0,36–0,38 |
| 5000 nah, Niedrig / Mittel / Hoch | 0 / 106 / 344 | 80 / 57 / 36 | 12,4 / 17,6 / 27,7 (20,6 / 25,6 / 35,7) | 1,9 / 2,6 / 3,8 | 1,60 / 2,65 / 4,84 |
| 5000 weit, Niedrig / Mittel / Hoch | 0 | 78 / 77 / 76 | 12,8–13,2 (20,0–23,1) | 2,2 / 2,6 / 3,4 | 1,60–1,64 |

**Was die Zahlen sagen:**
- Die Stufen wirken jetzt, und zwar dort, wo es zaehlt: **die Zahl der einzeln dargestellten Soldaten.** Bei 5000
  Soldaten in Nahsicht liegen Niedrig und Hoch 15 ms je Bild auseinander (80 gegen 36 Bilder/s); die Gruppen der
  Engine allein brachten in GR-M4 fast nichts.
- **Mittel** haelt auf diesem Rechner 60 Bilder/s im Mittel knapp nicht (57 bei 5000 nah, p95 25,6 ms); Weitsicht
  und 1000 Soldaten liegen klar darueber.
- **Hoch** ist bei 5000 Soldaten in Nahsicht zu teuer (344 Actor, Darstellung 4,8 ms) - so gewollt: "Hoch ist fuer
  staerkere Rechner" (Konzept, Entscheidung 12). Die Werte von Hoch sind ein erster Vorschlag.
- Bei **Niedrig** steht die Kamera mit 60 m knapp ausserhalb der Nahdarstellung (40 m): keine Actor. Das ist die
  Stufe "alle Soldaten als Instanzen".
- Die Grafikkarte bleibt mit Platzhaltern bei 2 bis 4 ms; Lumen aus (Niedrig) spart rund 0,7 ms.

**Nicht nachgewiesen:** das Budget auf dem Mindestziel; die Stufen sind auf einem staerkeren Rechner gemessen.

### Lastfaelle nach Wegfindung und Profil-Korrektur (2026-11-11)

Alle `_5000`-Lastfaelle ohne Grafik neu gemessen, 33 gruen. Im Rahmen der bisherigen Werte (Mittel ms): Idle 3,54,
Move 4,35, Fight 6,42–7,29, Order 4,87, Far 3,35, Assault 5,36, Tactics 6,19, Combined 7,75, Supply 8,65,
Fortified 5,08, Armor 9,08–9,69, Urban 4,86–5,52, Brigade 8,23, Mech2 9,08, Urban2 6,23–6,79, Urban3 6,83,
UnitTactics 7,92 (p95 20,7 - Spitzen wie bisher), Naval 6,35, Strategy 6,21, Air 5,91. Mech auf der Stress-Karte
**10,25** (vorher 7,4–9,0) - leicht hoeher, zu beobachten.

**Auffaellig war `MilSimPerf.World.Mech_5000` mit 136,8 ms** (am 2026-11-05 schon 126,8, am 2026-10-24 noch 7,40).
**Untersucht und behoben (2026-11-11):** Die Zeit lag ganz in der Untergrundabfrage der Fahrzeuge (1080 Aufrufe je
Schritt zu 0,13 ms). `AMilRoadActor::Contains` kopierte bei jedem Aufruf alle Punkte des Linienzugs in Weltkoordinaten
und pruefte jedes Teilstueck. Seit den Strassen der erzeugten Welt (S3-7, 2026-11-02) ist eine Strasse ein Linienzug
mit tausenden Punkten - die Karte hat nur 3 Strassen, aber sehr lange. Jetzt ein Raster der Teilstuecke (50-m-Zellen):
**Mech auf der grossen Karte 11,9 / 18,0 ms** (Mittel / p99) statt 136,8 / 166,7. Der Test
`MilSim.Game.Integration.RoadContains` vergleicht das Raster an 6574 Orten mit der vollstaendigen Pruefung (keine
Abweichung) und misst 1000 Abfragen in 0,09 ms.
Mech auf der Stress-Karte lag im selben Lauf ebenfalls bei 11,9 ms (heute frueher 10,25, bis 2026-10-24 7,4-8,5) -
dieser Anstieg hat mit den Strassen nichts zu tun (die Stress-Karte hat keine erzeugten Strassen).

**Untersucht (2026-11-11):**
- Die 11,9 ms waren **Rechnerlast**: Der Lauf vom Morgen (10,25) und der vom Abend (11,85) rechnen genau dasselbe
  Gefecht (gleiche Schuesse und Treffer), der Abendlauf ist in jedem Abschnitt gleichmaessig rund 15 % langsamer.
  Neu gemessen ohne Last: **9,73 / 9,77 ms**.
- Der Rest gegenueber Oktober (7,6 ms) ist **ein anderes Gefecht, kein Fehler**: 27 332 statt 21 400 Schuesse
  (+28 %), 1301 statt 521 Befehle (Gefechts-KI und Koordination aus KA-B, Feuerfuehrung UT). Abschnitte (Mittel ms,
  2026-10-21 -> heute): Kampf 4,13 -> 5,59 (Feuern 1,85 -> 2,88, Waffenstationen 1,65 -> 2,06, Geschosse 0,13 ->
  0,31 - seit KA-M8 fliegt jede Kugel mit Fallkurve als Geschoss), Moral 0,16 -> 0,51, Befehle 0,87 -> 1,12,
  Bewegung 0,22 -> 0,45, Wahrnehmung 0,45 -> 0,64. Je Schuss kostet das Feuern rund 20 % mehr (Fallkurve,
  Vorhalt).
- **Behoben:** Die Moral suchte fuer jeden Soldaten in jedem Schritt das taktische Profil ueber die Gliederung und
  den Deckungszustand, auch wenn beides das Ergebnis nicht aendern konnte (das Profil senkt nur die Schwelle zum
  Hinwerfen, nie unter 0,1). Jetzt nur noch dann: **Moral 0,51 -> 0,30 ms**, gleiches Gefecht. Mech danach 9,79 /
  10,05 ms - im Gesamtwert geht der Gewinn in der Streuung unter.
- Das akzeptierte Mech-Budget (7,95 ms, 2026-10-12) ist damit ueberschritten; p99 14,7-15,6 ms liegt ueber 12 ms.
  **Entscheidung des Benutzers (2026-11-11): Budget anpassen.** Neues Mech-Budget **Mittel ≤ 10,5 ms, p99 ≤ 16 ms**
  (gemessen 9,7-10,1 / 14,7-15,6). Es gilt wie das alte: darf nicht schlechter werden; Schussmenge und Kosten je
  Schuss bleiben unveraendert.

### Szenenbild FM-0 (2026-11-12)

Grafik-Lastfall Mittel (P1), 1914 x 1042, im direkten Wechsel ohne (`-ini:Game:[/Script/MilSimGame.MilSimSettings]:bApplySceneLook=False`)
und mit Szenenbild (eigene Sonne, Himmelslicht in Echtzeit, Hoehennebel mit volumetrischem Nebel, volumetrische
Wolken, feste Belichtung):

| Lauf | Bilder/s ohne / mit | Bild ms (p95) ohne / mit | Grafikkarte ms ohne / mit | Zeichenaufrufe |
|---|---|---|---|---|
| 5000 nah | 56,3 / 54,7 | 17,8 (23,2) / 18,3 (24,7) | 3,49 / 3,76 | 646 / 650 |
| 5000 weit | 74,2 / 76,8 | 13,5 (19,1) / 13,0 (18,4) | 3,59 / 3,78 | 188 / 193 |
| 1000 nah | 87,4 / 87,6 | 11,4 (14,2) / 11,4 (14,3) | 3,34 / 3,55 | 507 / 512 |

**Das Szenenbild kostet die Grafikkarte rund 0,2 ms**; die Bildzeit begrenzt weiter der Spiel-Thread, die
Unterschiede liegen in der Streuung (weit sogar schneller). Werte wie bei GR-M11 (5000 nah Mittel 57 Bilder/s) -
"Lastfall Graphics unveraendert im Budget" ist erfuellt. Die Fahrzeuge werfen jetzt Schatten (+5 Zeichenaufrufe).

### Pilotmodell Boxer, 500 im Bild (FM-3, 2026-11-12)

Lastfall `MilSimPerf.GraphicsVehicles` (`sh Scripts/run_gfx.sh "MilSimPerf.GraphicsVehicles." 4`): Fotostudio-Karte,
500 stehende Boxer im Raster 25 x 20 (12 m), Grafikstufe Mittel, 1914 x ~1000. Modell = Wanne 55 588 + Station
1 412 Dreiecke (Nanite), Detailkarte 4096; Platzhalter = derselbe Typ mit `bUseVehicleModels` aus.

| Lauf | Bilder/s (p99) | Bild ms (p95) | Spiel ms | Grafikkarte ms | Zeichenaufrufe | Dreiecke |
|---|---|---|---|---|---|---|
| Modell nah (6000) | 110,5 | 9,05 (10,07) | 7,20 | 5,15 | 2 214 | 3,66 Mio. |
| Modell weit (40000, alle 500) | 99,0 | 10,10 (11,52) | 7,20 | 5,85 | 3 235 | 5,17 Mio. |
| Platzhalter nah | 98,6 | 10,15 (11,66) | 7,62 | 5,23 | 3 570 | 0,32 Mio. |
| Platzhalter weit | 84,4 | 11,85 (13,16) | 7,71 | 5,75 | 4 836 | 0,38 Mio. |

**Das echte Modell ist billiger als der Platzhalter:** weniger Zeichenaufrufe (Nanite fasst die Wanne zu einem
Aufruf je Werkstoff zusammen, der Platzhalter braucht Gruppen, Turm und Rohr je Fahrzeug), Grafikkarte gleich
(5,2 / 5,9 ms), Spiel-Thread etwas kleiner. Speicher: Modell + Karte rund 16 MB auf der Platte, RAM unveraendert
(~3 GB). Die Bedingung "Messung 500x im Bild" von FM-3 ist erfuellt, mit Reserve bis 60 Bilder/s.

**Gemischter Bestand (FM-5):** 500 Fahrzeuge aller 15 Typen reihum (Raster 16 m), `Vehicles_500_Mixed*`:

| Lauf | Bilder/s | Bild ms (p95) | Spiel ms | Grafikkarte ms | Zeichenaufrufe | Dreiecke | Texturen MB |
|---|---|---|---|---|---|---|---|
| Modelle nah | 97,9 | 10,21 (12,63) | 8,88 | 5,00 | 2 023 | 2,55 Mio. | 586 |
| Modelle weit | 94,1 | 10,62 (12,99) | 7,86 | 5,81 | 3 099 | 3,91 Mio. | 520 |
| Platzhalter nah | 87,9 | 11,37 (13,15) | 8,33 | 5,36 | 4 057 | 0,37 Mio. | 520 |
| Platzhalter weit | 73,0 | 13,70 (15,63) | 8,09 | 6,43 | 6 185 | 0,69 Mio. | 520 |

Auch gemischt sind die Modelle billiger. Die 15 Detailkarten (4096, Masken) kosten im nahen Fall ~66 MB
Texturspeicher (Streaming). Wiederholung der Boxer-Faelle nach dem Umbau (verdeckte Flaechen entfernt): 98 / 87
Bilder/s Modell gegen 88 / 77 Platzhalter - die Laeufe streuen zwischen Sitzungen um ~10 %, das Verhaeltnis bleibt.

### Vegetation GR-M5 (2026-11-11)

Lastfall `MilSimPerf.GraphicsForest` (`sh Scripts/run_gfx.sh "MilSimPerf.GraphicsForest." 8`): Talkarte
`L_World_Valley`, keine Einheiten, Vegetation aus ("Off", sonst Mittel) und Stufen P0-P2, Kamera nah (60 m) ueber
einem Waldstueck bzw. weit (800 m). Mittel ms / Grafikkarte ms:

| Fall | Pflanzen | Nah: Bild / GPU | Weit: Bild / GPU |
|---|---|---|---|
| Off | 0 | 9,75 / 2,72 | 9,28 / 2,64 |
| P0 Niedrig | 1 033 | 8,96 / 1,89 | 9,25 / 1,98 |
| P1 Mittel | 2 059 | 10,21 / 2,65 | 9,94 / 2,75 |
| P2 Hoch | 4 112 | 10,52 / 3,82 | 9,94 / 3,64 |

(Zweite Reihe nach dem Wechsel auf `UInstancedStaticMeshComponent`; die erste mit der hierarchischen Variante ergab
dasselbe Bild: Mittel wie "aus", Hoch GPU +1,0 ms.)
Das Bild begrenzt der Spiel-Thread (Grundlast des Editorprozesses, ~11 ms); die Grafikkarte zahlt auf Hoch rund 1 ms
mehr (dort auch Schatten der Baeume und die uebrigen Hoch-Werte). Auf Mittel kein messbarer Unterschied zu "aus".
Zusaetzlich auf der erzeugten Karte `L_World_Generated` (4 x 4 km, 64 Kacheln; Lauf formal rot wegen der
Navmesh-Meldung der Karte): Mittel 8 627 Pflanzen, Bild 11,6 / GPU 2,7 ms wie ohne; **Hoch 17 293 Pflanzen in der
Uebersicht 15,4 ms (p95 25,3), GPU 4,5 ms** gegenueber 11,7 / 3,1 ohne - Hoch ist fuer staerkere Rechner gedacht.
Der Dreieckszaehler ist weiterhin nicht verlaesslich (gleiche Werte bei verschiedener Pflanzenzahl).
**Nicht nachgewiesen:** Kosten auf dem Mindestziel.

**Nachmessung Kapitel LA (2026-11-13)** mit Gelaendefarbe 2.0, Gelaendematerial mit Feinrauschen, Wasserflaeche
und Gras (2 000/ha, Sichtweite 150 m) bzw. Schilf: Bild / GPU ms bei 1594 x 862 - Nah P1 8,36 / 2,64 (343 176 Pflanzen
inkl. Gras), Weit P1 8,38 / 2,67, Nah P2 8,72 / 4,76. Kein Mehrpreis gegenueber den Werten oben (Spiel-Thread begrenzt);
auf Hoch zahlt die Grafikkarte ~1 ms mehr (Schatten aller Pflanzen).

### Spiel-Thread mit Darstellung: Profil je Soldat und Schritt (2026-11-11)

Die Grafikmessung teilt den Spiel-Thread jetzt auf (aus dem Simulations-Profiler): Simulationsschritte,
Darstellung fortschreiben, HUD, Rest. Dabei fiel auf, dass ein Schritt im laufenden Spiel **16,1 ms** kostete, im
Lastfall ohne Grafik aber 7,4 ms - und dass der Unterschied fast ganz im Abschnitt Moral lag (8,8 statt 0,66 ms).

**Ursache:** `UMilOrganizationSubsystem::GetEffectiveProfile` rief fuer jeden Soldaten in jedem Schritt
`TSoftObjectPtr::LoadSynchronous()`. Der Soft-Zeiger merkt sich sein Ziel nur, solange nirgends ein Objekt geladen
wird; im laufenden Spiel mit Rendering verfaellt dieser Merker staendig, und jeder Aufruf sucht das Profil neu
ueber seinen Pfad. Ohne Grafik geschieht das nicht - **darum haben die Lastfaelle es nie gezeigt.**
**Behebung:** eigener Merker im Organisationssystem (`ResolveProfile`).

| 5000 Soldaten im Gefecht, Stufe mittel | vorher | nachher |
|---|---|---|
| Simulationsschritt | 16,1 ms | 6,6 ms |
| davon Moral | 8,8 ms | 0,48 ms |
| Kamera nah: Bilder/s (Bild p95) | 41 (35,1 ms) | 55 (24,1 ms) |
| Kamera weit: Bilder/s (Bild p95) | 56 (30,4 ms) | 75 (19,2 ms) |

Aufteilung des Spiel-Threads je Bild nachher (nah / weit): Simulation 2,4 / 1,7 ms, Darstellung 2,7 / 1,6 ms,
HUD 1,8 / 1,9 ms, **Rest 11,4 / 8,2 ms**. Der Rest faellt auch bei 1000 Soldaten an (9,3 ms) und ist damit
ueberwiegend Sockel des Editor-Prozesses im Hintergrundlauf; die rund 3 ms Unterschied zwischen nah und weit
gehoeren zu den etwa 110 Einheiten als eigene Actor. **Nicht getrennt gemessen** - dafuer braucht es einen Lauf
als eigenstaendiges Spiel.

Die Tabelle der ersten Messreihe unten ist **vor** dieser Korrektur entstanden.
Lastfall ohne Grafik zum Vergleich (nach der Wegfindungs-Aenderung vom 2026-11-10): Fight 5000 **7,42 / 10,16 ms**
(vorher 7,21 / 12,52) - in der Messstreuung.

**Lehre:** `LoadSynchronous()` gehoert nicht in eine Schleife ueber Einheiten. Die uebrigen 57 Stellen im Code
sind durchgesehen: Sie liegen in der Initialisierung oder in seltenen Abfragen.

### Navmesh um die Rufer (2026-11-10)

Erzeugte Welt 3 x 3 km, eine neu aufgestellte Gruppe abseits der Kamera (`MilSim.Game.Integration.NavBuildRate`):

| | vorher | nachher |
|---|---|---|
| gebaute Flaeche | ganze Karte (Schalter wirkungslos) | 600 m um jeden Rufer |
| Kachel / Zelle | 128 m / 19 cm (beide Navmeshs) | 32 m / 19 cm Infanterie, 50 cm Fahrzeuge |
| Bauauftraege | 1136, rund 3 je Sekunde | rund 4400 kleine, alle in 12 s |
| Navmesh am Standort der Gruppe | nach 202 s | nach 9 s |

Die Verfeinerung der Grobwege kostet je Schritt hoechstens 16 Einheiten x 3 Abfragen (Infanterie) und laeuft nur
fuer Wege aus der Grobplanung. **Lastfaelle danach noch nicht neu gemessen.**

### P4-M1 … P4-M3 (2026-10-11)

Fight 5 040 nach P4-M3: Mittel **3,45 ms**, p99 **7,15 ms** (Budget 4 / 8 ms erfüllt, Reserve kleiner). Mehrkosten durch Formationszuordnung mit Platzzuordnung nach Lage und Spreizung im Gefecht (FormationAssign Mittel 0,41 ms, einzelne Neuberechnung bis 3,1 ms); Spreizung deshalb nur je Sekunde geprüft und mit Ausfall-Neuberechnungen gebündelt. Move/Far unverändert (2,2 / 1,6 ms). Kandidat für später: Neuberechnung je oberstem Verband statt der ganzen Hierarchie.

### P3-M7 – Abschluss (2026-10-11)

Alle Budgets erfüllt (Tabelle oben). Für den Sichttest: Kamerabereich aus den Navmesh-Volumen der Karte (Stress-Karte 2,4 × 1,2 km), Zoom bis 1,5 km, Szenario-Actor in `L_Phase3_Stress` (5 000 Soldaten, Gefecht beim Spielstart). Sichttest des Benutzers bestanden.

### P3-M6 – Kampf und Navigation skalieren (2026-10-11)

| Maßnahme | Wirkung (5 040 Soldaten) |
|---|---|
| Raumraster: grobes Raster (100 m) je Fraktion, Zielsuche fragt nur fremde Gruppen ab (`QueryRadiusInGroups`); Schüsse fragen nur Zellen entlang der Schussbahn ab (`QuerySegment`) | Zielsuche Fight 3,51 → 0,37 ms, identische Schüsse/Treffer |
| Freiraum-Cache (`UMilNavClearanceSubsystem`): je 8-m-Zelle einmalig Abstand zur Navmesh-Wand; Bewegungen/Punkte im freien Kreis brauchen keinen Navmesh-Strahl bzw. keine Projektion | Navmesh-Strahlen Fight 2 474 → 57 je Schritt, Projektionen 784 → 9; Follow 2,9 → 1,0 ms; identisches Ergebnis (Sicherheitstest) |
| Pfadsuche ohne UObject (`MilSim::Navigation::FindPath` über `FindPathSync`), Umwege mit Kostengrenze | Move: Follow 2,93 → 1,01 ms, Schritt 4,0 → 2,1 ms |
| Abdeckungsprüfung (`FindOrgsFullyCovered`) nur über betroffene Wurzeln | Befehlsspitze Move 24 → 9 ms, Order 9,5 → 6,7 ms |
| Formationszuordnung: nur bei Ausfällen (nicht bei Verwundung), gebündelt höchstens alle 4 Schritte | Fight FormationAssign 0,6 → < 0,05 ms |
| Sichtlinien-Budget 128 → 512 je Schritt | verschobene Zielsuchen 226 → 0 je Schritt (schnellere Reaktion: Schüsse in 30 s 6 150 → 8 507) |

Vollständige Matrix (Schritt Mittel ms, 504 / 1 008 / 2 520 / 5 040): Idle 0,15 / 0,32 / 0,81 / 1,64; Move 0,27 / 0,51 / 1,12 / 2,08; Fight 0,66 / 1,19 / 2,00 / 3,16; Order 0,27 / 0,53 / 1,20 / 2,18; Far 0,16 / 0,31 / 0,74 / 1,56.

Gesamtverlauf Fight 5 040: 21,30 ms (P3-M1) → 8,45 (P3-M4) → **3,16 ms** (P3-M6). Idle 5 040: 30,90 → **1,64 ms**.

**Nicht umgesetzt (bewusst):** `ParallelFor` – die Budgets sind ohne Parallelisierung erfüllt; Parallelisierung brächte Risiken für die Reproduzierbarkeit (Reihenfolge von Traces/Schreibzugriffen) und wird erst bei Bedarf (Phase 7, größere Schlachten) mit Test eingeführt. Asynchrone Traces/Pfade ebenso.

### P3-M5 – Aggregierte Verbände (2026-10-11)

Neuer Lastfall **Far** (Fronten bei ∓650 m, kein Gegner näher als 1,1 km, alle Züge rücken 100 m vor, Kampf/KI an); Stress-Karte dafür auf 2,4 km Boden und 2,2 × 1,0 km Navmesh erweitert.

| Far, 5 040 Soldaten | Schritt Mittel | Follow | Aggregation | SimLOD |
|---|---|---|---|---|
| ohne Aggregation (`MilSim.Aggregation.Enabled 0`) | 2,48 ms | 1,20 | – | 0,36 |
| mit Aggregation, erste Fassung | 2,06 ms | 0,13 | 0,66 | 0,31 |
| mit Aggregation, optimiert | **1,38 ms** | 0,12 | 0,26 | 0,08 |

Optimierungen: Rotation einmal je Datensatz (statt je Mitglied), Navmesh-Projektion der Mitglieder nur nach Bewegung > 1 m, Kandidatenprüfung alle 20 Schritte; Simulations-LOD: Mitgliedschaft der obersten Verbände zwischengespeichert (alle 20 Schritte bzw. bei geänderter Einheitenzahl neu), vollständige Neubestimmung der Stufen nur jeden 4. Schritt (Kontaktreaktion ≤ 0,2 s). Dadurch auch Idle 5 040: 2,0 → **1,8 ms**, SimLOD-Anteil überall 0,35 → 0,08 ms.

Hinweis: Wiederholte Läufe derselben Konfiguration streuen um etwa ±10 % (Hintergrundlast, Takt). Vergleiche nur mit Läufen derselben Sitzung.

### P3-M4 – Simulations-LOD (2026-10-11)

Stufe je oberstem Verband nach Gefechtsrelevanz (Gegnerabstand Rand zu Rand: High ≤ 400 m oder Kontakt, Medium ≤ 1 km, sonst Low; ±10 % Hysterese). Wirkung: (a) Zielsuche nur, wenn ein Gegnerverband innerhalb der Suchreichweite liegen kann (verlustfrei), (b) Navmesh-Prüfung der Folger bei Medium alle 4, bei Low alle 20 Schritte über die gesamte Strecke seit der letzten bestätigten Position (Abstandshaltung überlässt diesen Folgern die Prüfung).

| Lastfall 5 040 | Schritt Mittel vorher → jetzt | p99 | Combat | Follow | Navmesh-Strahlen/Schritt |
|---|---|---|---|---|---|
| Idle | 30,90 → **2,00** ms | 2,27 | 29,10 → 0,20 | 1,02 → 0,79 | 0 |
| Move | 6,17 → **5,88** ms | 10,75 | 0,14 → 0,13 | 5,27 → 4,59 | 4 619 → 2 897 |
| Fight | 21,30 → **8,45** ms | 12,10 | 15,88 → 3,88 | 3,76 → 2,72 | 4 336 → 2 474 |
| Order | 4,74 → **3,99** ms | 5,30 | – | 3,72 → 2,64 | 4 915 → 2 680 |

Vollständige Matrix (Mittel ms): Idle 0,18 / 0,38 / 0,98 / 2,00; Move 1,48 / 2,45 / 3,98 / 5,88; Fight 1,61 / 2,78 / 5,23 / 8,45; Order 1,13 / 1,64 / 2,39 / 3,99 (je 504 / 1 008 / 2 520 / 5 040 Soldaten).

Offen für P3-M6: Befehlsspitze (Move 5 040: 25,5 ms Max), Folgeschritt ohne Strahlen (~2–4 ms), Zielsuche im Gefecht (3,9 ms, 226 verschobene Suchen je Schritt), Budget Fight ≤ 4 ms noch verfehlt.

**Reproduzierbarkeit:** `MilSim.Game.Integration.Reproducibility` – zwei Gefechtsläufe (500 Soldaten, Kampf, KI, LOD, 300 Schritte) in neu geladener Welt sind bitgleich (Prüfsummen nach je 50 Schritten). Gefundener Fehler: Entscheidungstakt der KI und LOD-Staffelung zählten ab Weltstart; vor dem Erzeugen laufen je nach Ladezeit unterschiedlich viele leere Schritte → abweichende Phase. Abhilfe: `UMilSimulationSubsystem::ResetStepPhase()` als definierter Szenariostart (Benchmark ruft ihn auf).

### P3-M3 – Darstellungs-LOD (2026-10-11)

Actor nah (bis 80 m zur Kamera, höchstens 256, aus einem Pool), sonst Instanz in einem ISM je Fraktion und Zustand, ab 3 km nichts. `MilSimPerf.Frame.Fight_<N>` (Spielthread, headless):

| N | Darstellung vorher (P3-M1) | Darstellung jetzt Mittel / p95 / Max | Frame jetzt |
|---|---|---|---|
| 1 000 | 2,92 ms | **0,28** / 0,33 / 1,02 ms | 8,5 ms |
| 5 000 | 18,11 ms | **1,67** / 2,11 / 22,22 ms (Max = Aufbau der Instanzen im ersten Frame) | 20,9 ms (Simulation noch 33 ms/Schritt → P3-M4/M6) |

Budget Darstellung ≤ 3 ms: **erfüllt** (Spielthread). GPU-Kosten nicht gemessen (headless) – Sichtprüfung/`stat unit` im Spiel nötig.

### P3-M2 – Mass-Prototyp und Entscheidung (2026-10-11)

Prototyp im Testmodul (`MilMassPrototype.h/.cpp`): unsere Core-Fragmente als Mass-Fragmente (Hülle mit gleichem Speicherlayout), eigenständiger `FMassEntityManager` ohne Welt, Prozessor ruft den **unveränderten** Kern `MilSim::Movement::Step` je Chunk auf, Ausführung über `UE::Mass::Executor::RunProcessorsView` aus dem eigenen Takt. Ergebnis **bitgleich** zum Array-Weg, auch bei paralleler Chunk-Verarbeitung (`MilSim.Core.MassPrototype.MovementParity`).

Bewegungsschritt je 20-Hz-Schritt (`MilSimPerf.Mass.Movement`, 200 Schritte):

| Einheiten | Arrays (FMilUnitStore-Layout) | Mass seriell | Mass parallel (`ParallelForEachEntityChunk`) | Mass-Erzeugung |
|---|---|---|---|---|
| 5 000 | 0,338 ms | 0,338 ms | 0,112 ms | 2,3 ms |
| 20 000 | 1,348 ms | 1,345 ms | 0,286 ms | 6,9 ms |
| 100 000 | 6,869 ms | 6,916 ms | 1,094 ms | 31,9 ms |

**Entscheidung: Variante B** – eigener Store bleibt, gezielte Optimierung der gemessenen Engpässe und `ParallelFor` dort, wo jede Einheit nur ihre eigenen Daten schreibt. Begründung:
1. Seriell bringt Mass keinen Vorteil (gleiche SoA-Schleifen); der Vorteil im Parallelbetrieb kommt aus der Parallelisierung, die mit `ParallelFor` über unsere Arrays ebenso erreichbar ist.
2. Die Engpässe (P3-M1) liegen in Raster-Abfragen, Navmesh, Traces und Actors – unabhängig vom Speicher.
3. Mass bringt Kosten: Fragment-Hüllen bzw. Umbau der Core-Typen, Opt-out für Arrays in Fragmenten, Handle-Lookups statt Indizes für Anker/Ziele, API-Brüche zwischen Versionen (5.6/5.7), MassGameplay experimentell.
4. Der Weg bleibt offen: Der Prototyp zeigt, dass unsere Kerne unverändert als Mass-Prozessoren laufen; ein späterer Wechsel (z. B. für > 50 000 Einheiten oder Replikation über MassReplication) ist ein Austausch der Speicherschicht.

Gewählt wurde selbstständig nach Freigabe „bis P3-M6 selbstständig“ – kann vom Benutzer revidiert werden.

### P3-M1 – Ausgangsmessung (2026-10-11)

Simulationsschritt in ms (Mittel / p99 / Max) und wichtigste Anteile (Mittel):

| Lastfall | N | Schritt Mittel | p99 | Max | Befehle Max | Follow | Separation | Combat | Navmesh-Strahlen/Schritt | Verschobene Zielsuchen/Schritt | Speicher Store |
|---|---|---|---|---|---|---|---|---|---|---|---|
| Idle | 504 | 1,27 | 1,49 | 1,57 | – | 0,09 | 0,05 | 1,10 | 0 | 0 | 0,3 MB |
| Idle | 1 008 | 2,98 | 3,33 | 3,63 | – | 0,17 | 0,10 | 2,66 | 0 | 0 | 0,7 MB |
| Idle | 2 520 | 11,20 | 13,47 | 13,97 | – | 0,53 | 0,23 | 10,28 | 0 | 0 | 1,7 MB |
| Idle | 5 040 | **30,90** | 32,22 | 33,99 | – | 1,02 | 0,44 | **29,10** | 0 | 0 | 3,3 MB |
| Move | 504 | 1,41 | 4,77 | 5,43 | 0,93 | 1,32 | 0,05 | 0,01 | 450 | – | 0,4 MB |
| Move | 1 008 | 2,38 | 6,36 | 7,61 | 3,81 | 2,20 | 0,10 | 0,02 | 914 | – | 0,7 MB |
| Move | 2 520 | 4,10 | 9,08 | 12,92 | 10,69 | 3,63 | 0,25 | 0,07 | 2 307 | – | 1,8 MB |
| Move | 5 040 | **6,17** | 10,74 | 33,87 | **28,82** | **5,27** | 0,46 | 0,14 | 4 619 | – | 3,4 MB |
| Fight | 504 | 1,62 | 2,74 | 3,02 | 1,06 | 0,41 | 0,06 | 1,09 | 316 | 1 | 0,3 MB |
| Fight | 1 008 | 3,02 | 4,06 | 7,50 | 3,98 | 0,65 | 0,12 | 2,07 | 701 | 25 | 0,7 MB |
| Fight | 2 520 | 8,58 | 13,53 | 23,30 | 11,06 | 1,69 | 0,27 | 6,14 | 2 042 | 98 | 1,8 MB |
| Fight | 5 040 | **21,30** | 36,61 | 61,70 | 28,01 | 3,76 | 0,51 | **15,88** | 4 336 | **235** | 3,4 MB |
| Order | 504 | 1,13 | 3,81 | 4,56 | 1,17 | 1,03 | 0,06 | 0,01 | 472 | – | 0,4 MB |
| Order | 1 008 | 1,61 | 4,02 | 4,37 | 3,10 | 1,41 | 0,11 | 0,02 | 949 | – | 0,7 MB |
| Order | 2 520 | 2,40 | 3,29 | 7,40 | 4,83 | 1,93 | 0,29 | 0,06 | 2 386 | – | 1,8 MB |
| Order | 5 040 | 4,74 | 6,82 | 14,70 | 10,05 | 3,72 | 0,59 | 0,17 | 4 915 | – | 3,4 MB |

Frame-Last (`MilSimPerf.Frame`, Gefecht in Echtzeit, Spielthread ohne GPU):

| N | Darstellung Mittel / p95 / Max | Frame Mittel |
|---|---|---|
| 1 000 | 2,92 / 3,40 / 6,24 ms | 9,3 ms |
| 5 000 | **18,11** / 19,42 / 24,90 ms | 116 ms (Simulation holt bis zu 5 Schritte je Frame nach) |

**Befunde (Ursachen per Abschnitt/Zähler):**
1. **Zielsuche (CombatTargets) dominiert:** Schon im Leerlauf 29 ms bei 5 000 – ohne eine einzige Sichtlinie. Ursache ist die Kandidatensuche: je fälliger Suche `QueryRadius` mit 300 m auf 20-m-Zellen (~700 Zellen, sortiert, alle eigenen Soldaten werden mitgeprüft). Wächst quadratisch mit der Dichte. → P3-M6 (Fraktionsfilter im Raster/gröbere Suchzellen, Suche je Verband), P3-M4 (Suchrate nach Relevanz).
2. **Sichtlinien-Budget zu knapp:** 128 Traces je Schritt → im Gefecht mit 5 000 werden 235 fällige Suchen je Schritt verschoben (Reaktionsverzug). → Budget je LOD (P3-M4/M6).
3. **Formationsfolgen (Follow):** ein Navmesh-Strahl je bewegtem Folger und Schritt (~4 600/Schritt) → 5,3 ms in Move 5 000. → seltener prüfen (P3-M4), Strahl nur bei Hindernisnähe (P3-M6).
4. **Befehlsspitze:** 28,8 ms bei 90 Einzelbefehlen je Seite (Move 5 000) – über Budget-Grenze knapp; Ein-Befehl-Fall 10 ms. Anteil `FormationUnits.Contains` (quadratisch) und synchrone Pfadsuche. → P3-M6.
5. **Darstellung:** ein Actor je Soldat → 18 ms Spielthread bei 5 000 (Budget 3 ms). → P3-M3 (ISM).
6. **Unkritisch:** Pfadbewegung, Abstandshaltung (0,5 ms), KI, Raster, Speicher (3,4 MB bei 5 000).
7. **Folgerung für Mass (P3-M2):** Die Schleifen über die Arrays (Movement, Separation, Grid) kosten zusammen < 1,1 ms bei 5 000. Die Kosten liegen in Abfragen (Raster-Radius, Navmesh, Traces) und Actors – ein Speicherwechsel auf Mass würde sie nicht senken.

## Mech wieder im Budget (2026-11-27)

Nach Grundlast Teil 2 und 3 misst Mech mit 5 040 Soldaten **8,72 / 9,37 ms** im Mittel (Budget ≤ 10,5), p99 12,05 /
12,76 ms (Budget ≤ 16). Ergebnisse bitgleich (26 224 Schüsse / 1 163 Treffer). Der offene Punkt „Mech über dem
Budget" vom 2026-11-24 ist damit erledigt; eine Budgetentscheidung ist nicht nötig.
