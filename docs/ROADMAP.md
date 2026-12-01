# ROADMAP.md – Grobplanung der Phasen 3–7

Stand: Ende Phase 3 (2026-10-11). **Grobplanung, keine Freigabe.** Jede Phase beginnt mit Bestandsaufnahme, Detailplan und Freigabe durch den Benutzer (`CLAUDE.md`). Reihenfolge laut `docs/VISION.md`, Abschnitt 10.

Leitlinien für alle Phasen: Kern in C++ und rein testbar in `MilSimCore`; jede Weltänderung über das Befehlssystem; feste Simulationsschritte; Daten über Data Assets und Gameplay Tags; je Meilenstein Build, Unit-Tests und mindestens ein PIE-Ende-zu-Ende-Test.

---

## Phase 3 – Skalierung (abgeschlossen 2026-10-11, Tag `phase-3`)

**Ziel:** mehrere Tausend gleichzeitig simulierte Soldaten mit messbaren Budgets; stufenweise Simulations- und Darstellungsqualität.

**Budgets (bestätigt, Entwicklungsrechner Ryzen 5 3600 / 32 GB / RX 9060 XT):**

| Größe | Ziel |
|---|---|
| Soldaten gleichzeitig (beide Seiten) | 5 000 voll simuliert (mit Fernaggregation P3-M5 deutlich mehr) |
| Simulation je 20-Hz-Schritt (Lastfall Gefecht) | Mittel ≤ 4 ms, p99 ≤ 8 ms |
| Einmaliger Befehl an 5 000 Soldaten | ≤ 30 ms Spitze |
| Darstellung (Spielthread) | ≤ 3 ms je Frame |
| Bildrate Sandbox, Übersicht mit 5 000 Soldaten | 60 FPS |
| Speicher Simulationsdaten | Richtwert ≤ 50 MB bei 5 000 |

**Bestandsaufnahme Mass (UE 5.7.4):** `MassEntity` ist Engine-Modul (Plugin seit 5.5 veraltet/leer), nutzbar ohne Welt (`FMassEntityManager(UObject*)`), Prozessoren mit 5.6-API (`ConfigureQueries(const TSharedRef<FMassEntityManager>&)`, `ForEachEntityChunk(Context, Func)`), eigene Ausführung über `FMassRuntimePipeline` + `UE::Mass::Executor::Run` – also aus unserem festen 20-Hz-Schritt. `MassGameplay` (LOD, Representation, Simulation, Spawner), `MassAI`, `ZoneGraph` sind **experimentell**; `UMassSimulationSubsystem` tickt pro Frame mit variabler Zeitschrittweite (passt nicht zum festen Takt). Hauptkosten werden in Navmesh-/Trace-Abfragen und Actors vermutet, nicht in den SoA-Schleifen → erst messen.

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| P3-M1 Messgrundlage | Zeitmessung je Simulationsabschnitt (eigene Statistik `FMilSimProfiler` in Core: Mittel/p95/p99/Max; `stat MilSim`; Insights-Scopes), Zähler (Navmesh-Strahlen, Sichtlinien, Pfade), Benchmark-Subsystem mit Szenarien Idle/Move/Fight/Order und 500/1 000/2 500/5 000 Soldaten, Stress-Karte `L_Phase3_Stress` (1,2 × 1,2 km), Bericht JSON unter `Saved/Benchmarks`, Ausgangsmessung in `docs/PERFORMANCE.md` | Unit-Test Statistik, Lasttests `MilSimPerf.*` (eigenes Präfix, nicht in `RunTests MilSim`), Messbericht |
| P3-M2 Mass-Prototyp + Entscheidung | eigenständiger `FMassEntityManager` im Testmodul, Bewegung/Waffenstand als Prozessoren über eigene Pipeline, Vergleich mit `FMilUnitStore` (5 000/20 000) → Entscheidung Benutzer: **A** MassEntity als Speicher/Prozessoren mit eigenem Takt ohne MassGameplay, **B** eigener Store + gezielte Optimierung/`ParallelFor`, **C** vollständig Mass inkl. MassGameplay (abgeraten). Bei A: P3-M2b Store-Fassade über Mass, alle Tests grün | Vergleichsmessung, Entscheidung dokumentiert |
| P3-M3 Darstellungs-LOD | eigene Lösung: Actor nah (Obergrenze, Ausgewählte), ISM je Fraktion/Haltung mittel, fern nichts/Verbandssymbol; Hysterese; Auswahl/HUD unverändert über Simulationspositionen | Unit-Test Stufenberechnung, Messung mit Kamerafahrt, Sichttest |
| P3-M4 Simulations-LOD | `MilSimLOD` (Core): 20/5/1 Hz nach **Gefechtsrelevanz** (Gegnernähe, Gefecht, befohlen) – nicht nach Kamera (reproduzierbar, servertauglich); Folgen/Navmesh-Prüfung/Zielsuche/Abstand seltener | deterministische Übergänge (Test), Messung |
| P3-M5 Aggregierte Verbände | `MilAggregate` (Core): Verbandsdatensatz, Aggregieren/Disaggregieren (Navmesh-Projektion der Plätze), Bedingung kein Gegner im Radius | Test: Summe Stärke/Munition konsistent |
| P3-M6 Kampf und Navigation skalieren | DDA im Raumraster, Sichtlinien-Budget je LOD, geteilte/asynchrone Pfade (Wirkung im festen Schritt), gebündelte Navmesh-Strahlen, `ParallelFor` wo jede Einheit allein schreibt | Messung vorher/nachher, Reproduzierbarkeitstest |
| P3-M7 Abschluss | Budgets in `PERFORMANCE.md`, Profiling-Leitfaden, STATUS/ROADMAP | Tag `phase-3` |

**Risiken:** Reproduzierbarkeit bei Parallelisierung/asynchronen Abfragen (Ergebnisse erst im nächsten festen Schritt, Reihenfolge nach ID); Navmesh-Abfragen als Hauptengpass; Mass-API-Änderungen; sichtbare Darstellungswechsel; Disaggregieren in Hindernisse.
**Entscheidungen:** Mass → **B** (eigener Store + `ParallelFor`, Begründung in `PERFORMANCE.md`, P3-M2; P3-M2b entfällt). StateTree erst in Phase 4.

## Phase 4 – Organisation und Taktik (abgeschlossen 2026-10-11, Tag `phase-4`)

**Freigegeben 2026-10-11; P4-M0 … P4-M9 umgesetzt, Budgets gehalten, Sichttest bestanden;** zusätzlich Spieltempo-Schalter (0 · 0,5 · 1 · 2 · 6). Formationen werden später noch überarbeitet. – mit allen Empfehlungen aus `docs/CONCEPT_PHASE4.md` §8 und zusätzlichem **P4-M0 (schnelle Kamerabewegung mit Shift + WASD)**. Maßgeblich ist das Konzept; die folgende Tabelle ist die ursprüngliche Grobplanung.

**Ziel:** vollständig konfigurierbare Hierarchie, Formationen, kontextabhängige Befehle, Befehlsketten, Moral und Einsatzbereitschaft, Deckungs- und Gefahrenbewertung.

| Meilenstein | Inhalt |
|---|---|
| P4-M1 Hierarchie und Führung | Kompanie-/Bataillons-Templates, Ebenenwechsel in der Auswahl (Doppelklick, Taste für „übergeordneter Verband“), Befehlshaber-Nachfolge im Modell, Anzeige „selbstständig“ |
| P4-M2 Formationen ausbauen | Reihe, Staffel, Doppelreihe, Formationswechsel in Bewegung mit Übergang, Abstände nach Gelände/Gefahr, Folgerplätze navmesh-geplant |
| P4-M3 Kontextbefehle | angreifen (vorrücken auf Ziel), verteidigen, Stellung halten, Deckung nutzen, beobachten, Rückzug; Rechtsklick kontextabhängig; Ausführbarkeit im UI |
| P4-M4 Befehlsketten | Befehl an einen Verband wird in Teilaufträge für Untereinheiten zerlegt (z. B. Angriff: Feuerunterstützung + Bewegung), Status/Ergebnis zurückgemeldet |
| P4-M5 Moral, Unterdrückung, Einsatzbereitschaft | Beschuss in der Nähe senkt Moral/erhöht Unterdrückung (Streuung, Bewegung), Verluste, Führerverlust, Erholung; Verbandsmoral |
| P4-M6 Deckung und Gefahr | Deckungspunkte (aus Geometrie/Navmesh berechnet), Gefahrenkarte (bekannte Gegner, Feuerrichtungen), Einheiten nutzen Deckung selbstständig; Feuerdisziplin (nicht durch eigene Leute schießen) |
| P4-M7 KI ausbauen | Angriff, Patrouille, Verteidigung, Unterstützung; Bewertung StateTree (GameplayStateTree) vs. eigener Automat |
| P4-M8 Abschluss | Tag `phase-4` |

**Risiken:** Kosten von Deckungs-/Gefahrenbewertung bei vielen Einheiten (nur auf Verbandsebene, LOD); Verständlichkeit für den Spieler (UI-Rückmeldung).
**Entscheidungen (getroffen):** eigener datengetriebener Automat statt StateTree; einfaches Moralmodell; automatisches Aufstehen über die Haltungs-Policy des Auftrags; Deckungspunkte zur Laufzeit; Budget Assault ≤ 5 / ≤ 10 ms.

## Phase 5 – Fahrzeuge

**Stand:** **abgeschlossen** (P5-M0 … P5-M9, Tag `phase-5`), maßgeblich ist `docs/CONCEPT_PHASE5.md`; die Tabelle unten ist die ursprüngliche Grobplanung. Jeep, Patrouillenboot und Transporthubschrauber spielbar; Mech-Budget im Mittel verfehlt (7,95 statt ≤ 6 ms, p99 erfüllt) – Entscheidung offen. Erstes Fahrzeug Jeep/Humvee, eigener Fahrzeugspeicher, Artillerie und detailliertes Schadensmodell später.

**Formationskapitel (später, gesammelt):** Überarbeitung der Infanterieformationen und Fahrzeugformationen Kolonne, 360°-Sicherung (nur im Stand), Gefechtsgliederung – eigener Abschnitt nach Phase 5 bzw. nach Absprache.

**Ziel:** erweiterbares gemeinsames Fahrzeugsystem, Ein-/Aussteigen, Sitzplätze und Besatzungsrollen, je ein Land-, Wasser- und Luftfahrzeug, Fahrzeugkampf und Schäden.

| Meilenstein | Inhalt |
|---|---|
| P5-M1 Fahrzeugdaten | `UMilVehicleDefinition`: Kategorie (Land/Wasser/Luft), Sitze mit Rollen (Fahrer, Kommandant, Waffensystembediener, Passagier), Treibstoff, Munition, Schadenszonen, Sensoren, Funkreichweite, Laderaum; Fahrzeug als Simulationseinheit im Store (eigene Fragmente) |
| P5-M2 Besatzung | Ein-/Aussteigen, Sitzwechsel als Befehle; Fähigkeiten nur mit passender Besatzung |
| P5-M3 Bewegungsmodelle | vereinfacht kinematisch: Rad/Kette (Wenderadius, Gelände), Boot (Wassernavigation), Hubschrauber (Höhe, Landen); getrennte Navigation je Medium |
| P5-M4 Fahrzeugkampf | Waffenstationen, Schadenszonen, Ausfall von Systemen, Insassen |
| P5-M5 Vertreter | je ein Land-, Wasser-, Luftfahrzeug spielbar (Platzhalter-Modelle) |
| P5-M6 Abschluss | Tag `phase-5` |

**Risiken:** Navigation für Wasser/Luft (eigene Navmesh-Agenten bzw. eigene Lösung); Physik bewusst vermeiden.
**Offene Entscheidungen:** Detailgrad Schadensmodell; Fahrzeuge in Formationen.

## Formationskapitel (nach Phase 5, vor Phase 6)

**Stand:** **abgeschlossen** (F-M1 … F-M7, Tag `formations`, `docs/CONCEPT_FORMATIONS.md`). Fahrzeuge: Kolonne, Gefechtsgliederung, 360°-Sicherung, verteilte Aufstellung; Trupp: Keil, Schützenreihe, Schützenrudel, Diamant, 360°, Linie; Zug: Kolonne 3 × x (Block), hintereinander, nebeneinander; Kompanie: hintereinander, nebeneinander; Anzeige der möglichen Formationen; Wasser/Ufer besser kennzeichnen.

## Vorgemerkt für spätere Kapitel (Benutzer, 2026-10-12)

- **Taktikkapitel:** Ausweichen, überschlagend ausweichen, Verzögern, Verteidigen, Angriff, überschlagend angreifen, Niederhalten, Unterdrücken, Beobachten. **Abgeschlossen** (T-M1 … T-M9, Tag `tactics`, `docs/CONCEPT_TACTICS.md`).
- **Soldatenfähigkeiten:** Nahkampfangriff (u. a.), Erfahrungsstufen. **Abgeschlossen** (N-M1 … N-M8, Tag `closecombat`, `docs/CONCEPT_CLOSECOMBAT.md`).
- Reihenfolge und Zuordnung zu Phasen nach Absprache.

## Kapitel Ausrüstung und Spezialisierung (vor Phase 6)

**Abgeschlossen** (E-M1 … E-M10, Tag `equipment`, `docs/CONCEPT_EQUIPMENT.md` §9): Stärkeanzeige, Körperschutz mit Trefferzonen, Ballistik für schwere Munition, Explosions- und Debug-Anzeige, Fahrzeugschaden je Waffenart (Totalverlust), Zusatzwaffen, 13 Spezialisierungen mit Sitzregel, Mörser und Feldgeschütz auf Feueranforderung, spezialisierte/gemischte Gruppierungen mit Doktrin-Rollen, KI fordert Steilfeuer an, Lastfall Combined; dazu Übungskarte `L_FireSupport_Test` und Minimap. Offen: Rauchwolke als Sichtsperre, geschützte Fahrzeuge (mit Panzern), Funknetz.

## Kapitel Korrekturen (Benutzer 2026-10-13)

**Abgeschlossen** (K-M1 … K-M7, Tag `corrections`, `docs/CONCEPT_CORRECTIONS.md` §9); Combined-Mittel 6,51 ms dem Benutzer vorgelegt. Inhalt: Kurvenlaufen nach dem Nachfolgerprinzip, Formationswechsel ohne Gewusel, Befehlsleiste unten (nur bei Auswahl, nur mögliche Aktionen), Reiter Verbände/Fahrzeuge, Feuerauftrag an eine gewählte Waffe, Einsatzregel je Verband mit Vererbung (K-M1 … K-M7).

## Phase 6 – Logistik

**Abgeschlossen** (P6-M1 … P6-M7, Tag `phase-6`, `docs/CONCEPT_PHASE6.md` §12): Güter, Depots, Nachschubfahrzeuge, Logistik- und Instandsetzungstrupp, Versorgen als Ablauf, Instandsetzung, Logistik-KI, Lastfall Supply, Übungskarte `L_Logistics_Test`. Offen für später: Sanität, Abschleppen, automatischer Nachschub für die Spielerseite, Fernsimulation (Phase 7). Die Tabelle unten ist die ursprüngliche Grobplanung.

## Kapitel Pioniere, Feldbefestigung und Sperren (nach Phase 6)

**Abgeschlossen** (ENG-M1 … ENG-M7, Tag `engineering`, `docs/CONCEPT_ENGINEERING.md` §9): Bauwerke mit Schutz, Bauen, Bunker/Gebäude, Sperren, Minen, IEDs, Pionier-KI, Lastfall Fortified, Übungskarte `L_Engineering_Test`. Konzept `docs/CONCEPT_ENGINEERING.md` (Benutzer 2026-10-13): Fähigkeitsprofil der Pioniere, Bauwerke (Schützenloch, Graben, Sandsack-/MG-/Fahrzeugstellung, Bunker, Gebäude, Beobachtungsposten), Sperren (Stacheldraht, Panzersperren, Barrikaden), Minen, IEDs; Meilensteine ENG-M1 … ENG-M7; Entscheidungen §8: nach Phase 6, Schützenminen und IEDs für den Spieler später.

**Ziel:** Versorgungsketten mit realen, mengenmäßig begrenzten Gütern.

| Meilenstein | Inhalt |
|---|---|
| P6-M1 Ressourcenmodell | Güterarten (Munition je Typ, Treibstoff, Ersatzteile, Sanität, Verpflegung) als Daten; Bestände an Einheiten, Fahrzeugen, Depots |
| P6-M2 Depots und Transport | zentrale/vorgeschobene Depots, Be-/Entladung, Transportaufträge mit Fahrzeugen |
| P6-M3 Verbrauch und Nachschub | Munitionsverbrauch (bereits je Magazin), Treibstoff, Nachschubaufträge mit Prioritäten, automatische Verteilung im Verband |
| P6-M4 Instandsetzung und Sanität | Reparatur, Bergung, Verwundetenversorgung und -abtransport (Zustand „verwundet/kampfunfähig“ ist vorhanden) |
| P6-M5 Fernsimulation | entfernte Transporte aggregiert (Position, Zeit, Kapazität, Verluste, Unterbrechungen) |
| P6-M6 Abschluss | Tag `phase-6` |

**Risiken:** UI-Komplexität; Balance.

## Reihenfolge nach dem Pionierkapitel (Benutzer 2026-10-13)

1. **Kapitel Leistung (klein)** – **abgeschlossen** (L-M1 … L-M5, Tag `performance`, `docs/CONCEPT_PERFORMANCE_CHAPTER.md` §7): alle Lastfälle 4–11 % schneller; Fight 5,5–6,0, Supply 6,4, Mech 7,7–8,0 ms knapp über den Zielen (dem Benutzer vorgelegt).
2. **Kapitel Zurückgestellte Punkte** – **abgeschlossen** (Z-M1 … Z-M7, Tag `deferred`, `docs/CONCEPT_DEFERRED.md` §8; Lastfall Armor 7,19 / 11,02 ms): Auswahl des Benutzers Panzer, Rauch als Sichtsperre, Minen verlegen/Schützenminen/IEDs für den Spieler, Bauvorschau (Z-M1 … Z-M7, Tag `deferred`). Weiter zurückgestellt: Sanität/Verwundetentransport, Abschleppen, automatischer Nachschub für die Spielerseite.
3. **Kapitel nach Z-M7** (Benutzer 2026-10-13) – Grobkonzept `docs/CONCEPT_FORCES.md`: A weitere Fahrzeugtypen der Landstreitkräfte, B See, C Luft, D höhere Kommandostrukturen, E Spezifizierung auf reale Modelle (z. B. Leopard 2, M1 Abrams), F Menü (ganz spät). **Reihenfolge (Entscheidung):** A → B → D → C → Phase 7 → Phase 8 (E reale Modelle + F Menü). **Ergänzt (Benutzer 2026-10-15):** G Funkkonzept, H Strukturen (Gebäude, Ortschaften, Häuserkampf), I Gliederungen (Templates aller Strukturen, z. B. Infanteriebataillon mit StVersKp, 3 Kampfkompanien, schwerer Kompanie); Einordnung vorgeschlagen: A → B → I → G → D → C → H → Phase 7 → Phase 8 (offen).
4. **Phase 7 – Große Sandbox** (unten; Einordnung siehe 3).

**Nach Kapitel Z (Benutzer 2026-10-19):** zuerst **Kapitel H Strukturen** – **abgeschlossen** (H-M1 … H-M7, Tag `structures`, Lastfall Urban 3,35 / 4,65 ms) (`docs/CONCEPT_STRUCTURES.md`: Gebäudekatalog mit Geschossen, Besetzen/Räumen, Schadensstufen, Verkehr/Brücken/Wald, Ortschaftsbausteine, Lastfall Urban), dann **Kapitel D Kommandostrukturen** – **abgeschlossen** (D-M1 … D-M8, Tag `command`, Lastfall Brigade 6,14 / 11,08 ms) (`docs/CONCEPT_COMMAND.md`: Steuerungsmittel, Aufträge Kompanie bis Brigade, Gefechtsstände und Befehlsverzug, Unterstellen, Meldungen und taktische Zeichen, Gegner-KI höherer Ebene, Lastfall Brigade). Danach **Kapitel A Landstreitkräfte** – **abgeschlossen** (A-M1 … A-M11, Tag `land`, Lastfall Mech2 7,35 / 12,79 ms) (`docs/CONCEPT_LAND.md`: 26 neue Fahrzeugtypen, Schützenpanzer mit Absitzen, Lenkflugkörper, Aufklärung, Anhänger und Fahrzeugartillerie, Sensoren und Flugabwehr, Fernmelde/ELOKA, Pionierfahrzeuge und Brücken, Bergen und Sanität). **Neue Reihenfolge (Benutzer 2026-10-19):** 1. Konzept Menü „Gefechtsaufstellung“ (`docs/CONCEPT_MENU.md`), 2. **Kapitel I Gliederungen** – **abgeschlossen** (I-M1 … I-M5, Tag `organizations`, `docs/CONCEPT_ORGANIZATIONS.md`: 91 Templates, 37 im Kräftekatalog, PzBtl bis PzGrenBrig, rote Gliederungen), danach Umsetzung des Menüs (F1-M1 … F1-M5), 3. **Kapitel H2 Strukturen** – **abgeschlossen** (H2-M1 … H2-M8, Tag `structures2`, Lastfall Urban2 4,47 / 8,19 ms, `docs/CONCEPT_STRUCTURES2.md`: Straßennetz, Furten/Schwimmen, Gebäudegenerator, begehbare Gebäude, Räumen Raum für Raum, Brand, 19 neue Typen, Bausteine 2.0); danach **Menü F1** – **umgesetzt** (F1-M1 … F1-M5, Tag `menu`, `docs/CONCEPT_MENU.md` §11: Menükarte, Kartenwahl, Kräfte aus Katalog und Baukasten, zusammenhängendes Aufstellen, Optionen/Siegbedingung, Pausemenü; Sichttest offen); **Kapitel C Luftstreitkräfte** – **abgeschlossen** (C-M1 … C-M9, Tag `air`, Lastfall Air 4,84 / 9,06 ms, `docs/CONCEPT_AIR.md` §11: Höhenstufen, Raketen und Bomben, Kampfhubschrauber, Luftnahunterstützung, Drohnen, Bomber und Abstandswaffen, Lasten und Fallschirm, Radar/Führung/Aufklärung, Luftkampf). Danach: **A-M12 Drohnenabwehr** – **abgeschlossen** (2026-10-21, `docs/CONCEPT_LAND.md` §10.1: Zielgröße kleiner Luftziele, Drohnenabwehrfahrzeug, tragbare Flugabwehr, Störgerät, Drohnenabwehrzug) und **Kapitel W Weltbau/-generierung** (`docs/CONCEPT_WORLD.md`, Entscheidungen getroffen 2026-10-20: bis Brigade 20 × 40 km, Generierung im Editor und zur Laufzeit, Flach-/Hügelland, PCG für Optik; **W-M1 bis W-M3 umgesetzt 2026-10-21** – Weltbeschreibung, Weltbauer, Übungskarte `L_World_Test`, Relief in der Simulation (§11); Karte 20 × 40 km `L_World_Brigade` mit Gelände-Streaming, Navmesh um Rufer und Fernwegplanung, World Partition offen (§12); **W-M4 2026-10-23** – Weltbau-Werkzeuge, Prüfung, Vorschaubild, hand gebaute Karte `L_World_Valley` (§13); **W-M5 2026-10-23** – Generator für Relief und Wasser mit Erosion, Abfluss, Flüssen, Seen und Furten, Karte `L_World_Generated` (§14); **W-M6 2026-10-23** – Siedlungsorte, Orte aus Bausteinen, Straßennetz als Spannbaum über ein Kostenfeld, Brücken (§15); **W-M7 2026-10-23** – Landnutzung (Wald, Felder mit Hecken, Sumpf, Schnee), Aufstellungsräume, Ziele, Kartenname; `GenerateWorld` erzeugt eine fertige Karte (§16); **W-M8/W-M9 2026-10-24** – „Karte generieren“ im Menü, Karteneditor auf dem Vorschaubild, Lastfall auf der 20 × 40 km-Karte (7,40 / 10,59 ms); **Kapitel W abgeschlossen, Tag `world`** (§17/§18)). **Danach als letztes Kapitel (Benutzer 2026-10-23): Kapitel S – Strukturen nutzbar und ansehnlich** (`docs/CONCEPT_STRUCTURES3.md`: Gebäude mit echten Öffnungen und Schussfeldern, Eindringen und Engstellen, Geschosse im Gefecht, Schnittansicht 2.0, nutzbare Stellungen und begehbare Gräben, Bauteilsatz statt Platzhalterquadern; Entscheidungen §9 offen) bzw. F1-M6 (Standardformationen, Platzierungsphase), 4. **Kapitel W Weltbau und Weltgenerierung** (`docs/CONCEPT_WORLD.md`) – alle vier Konzepte liegen vor, Entscheidungen offen. Offen außerdem: Sichttests Z/H/D/A, Fragen in `docs/CONCEPT_SEA.md`, `CONCEPT_AIR.md`. Detailkonzepte mit Fahrzeugtypen für A Land, B See, C Luft: `docs/CONCEPT_LAND.md`, `docs/CONCEPT_SEA.md`, `docs/CONCEPT_AIR.md`. **Reihenfolge ab 2026-10-24 (Benutzer):** 1. weitere Korrekturen und Spielertests, 2. **Kapitel B See** – **erste Stufe abgeschlossen 2026-10-25** (Tag `sea`, B-M1 … B-M8, `docs/CONCEPT_SEA.md` §11/§12: Küste und Wassertiefe, Kleinfahrzeuge und Anlanden, amphibische Landung, Schiffsschaden, Flugkörperabwehr, Fregatte und Landungsschiff, Seeminen und Sonar, Lastfall Naval 4,71 / 7,69 ms); **zweite Stufe B-M9 … B-M13 abgeschlossen** (Tag `sea2`; Großkampfschiffe, Minenkrieg, Träger, Hilfsschiffe, U-Boote), 3. **Kapitel S** – **abgeschlossen 2026-10-24** (Tag `structures3`, S-M1 … S-M8, `docs/CONCEPT_STRUCTURES3.md`
§11–§13; der Benutzer hat es vor Kapitel B vorgezogen). Entscheidungen getroffen 2026-10-24 – §10: eigener Platzhalter-Bauteilsatz, alle Gebäude in zwei Stufen, Keller und Dach, Türen schlank, Grabenanlagen mit Unterstand/Höhle/Bunker, Grafik zuerst).


## Kapitel KA (Kampf) und ST (Strategie) – beide abgeschlossen

Nach dem Kapitel UP hat der Benutzer nach dem **Kampfanteil** gefragt. Aus der vorgelegten Liste der offenen
Kampfpunkte hat er gewählt: **1, dann 3, dann 6** – Deckung und Gefahr in drei Dimensionen, Gefechts-KI nach
Kampfwert, Waffenwirkung im Detail. Konzept: `docs/CONCEPT_COMBAT.md` (Kapitel **KA**, KA-M1 … KA-M11).
Am 2026-11-04 hat er **Block KA-A freigegeben** („deine Vorschlaege nehmen, fang mit KA-A an"), damit gelten
die Vorschläge aus §8 als entschieden; am 2026-11-05 **Block KA-B** („ok, mache KA-B"). KA-M1 bis KA-M5 sind
umgesetzt und getestet (Commit `5bcdff8`; Stand und Messzahlen in §9 des Konzepts), **KA-M6 und KA-M7
ebenfalls** (Kampfwert statt Kopfzahl; Verzögern, Beobachten, Koordination, Feueranforderung gegen Deckung;
Stand in §10). Am 2026-11-05 hat er auch **KA-C** freigegeben („ok, mache KA-C“) und die Meilensteine einzeln bestaetigt
(„ok, mache KA-M10“, „KA-M11 machen“). **Kapitel KA ist damit vollstaendig abgeschlossen** (Tag `combat`,
KA-M1 bis KA-M11): KA-M8 Waffenwirkung C1 bis C4 (Batteriesalve `MilBattery`, Vorhalt, Flugabwehr gegen alle
Luftziele, Fallkurve), KA-M9 Raeumen Raum fuer Raum (Feuerkampf im Raum `MilRoomFight`, Sicherung geraeumter
Raeume), KA-M10 Brand im Gebaeude (Ausbreitung ueber den Raumgraph `MilRoomFire`, Rauch im Treppenhaus,
Raeume unbenutzbar, Loeschen durch Pioniere mit neuem Befehl „Loeschen“), KA-M11 Abschluss (fuenf Lastfaelle,
kein neuer Lastfall; Urban 5,07 / 8,77 und Urban2 6,26 / 9,87 ms sind die beiden Faelle, in denen der Block
ueberhaupt laeuft - Anstieg unter 0,2 ms). Stand in `docs/CONCEPT_COMBAT.md` §11.

Dazu hat er ein **Strategiekapitel** vorgegeben: Der Angreifer wählt vor dem Gefecht seine Angriffsstrategie,
danach der Verteidiger seine; die KI handelt nach ihrer Strategie und passt sie der Lage an. Zusätzlich eine
**Lagekarte im Vollbild (Taste M)** mit den taktischen Zeichen, auf der sich Angriff, verstärkter Angriff,
Stellung und Sammel-/Bereitstellungsräume einzeichnen lassen, um Aktionen zu planen. Konzept:
`docs/CONCEPT_STRATEGY.md` (Kapitel **ST**, ST-M1 … ST-M9, Entscheidungen §9 offen).

**Reihenfolge (entschieden 2026-11-04):** KA-A (Deckung) → KA-B (Kampfwert) → ST (Strategie und Lagekarte) →
KA-C (Waffenwirkung). ST-M5 hängt am Kampfwert aus KA-M6. Weitere Entscheidungen: Lagekarte pausiert nicht
(P bleibt die Pause), gezeichnete Grafik wird erst über den Knopf „ausführen" zum Auftrag, Räumen Raum für
Raum mit Verlusten.

**Kapitel ST ist abgeschlossen** (2026-11-05, Tag `strategy`, ST-M1 … ST-M9, Freigabe „ok, mache gesammtes
ST"; alle Vorschläge aus §9 gelten als entschieden): Strategie als Daten, Plan und Verteilung nach Kampfwert,
Führungsmittel und Vorgaben an die Führungs-KI, Strategiewahl in der Aufstellung, Lagebeurteilung mit
Hysterese, Lagekarte im Vollbild (Taste M), Planungsgrafik und „ausführen", Lastfall Strategy
**4,56 / 8,23 ms** (Ziel 8 / 12). Stand und Einschränkungen in `docs/CONCEPT_STRATEGY.md` §10. **Beide Kapitel sind
abgeschlossen** (Tags `strategy` und `combat`). Offen bleiben die **Sichttests des Benutzers** zu KA-A, KA-B,
KA-M9/KA-M10 und ST, der **Editor-Schritt** zu `DA_OrgAI_Default` (KA-M7) und die Untersuchung der
**Grundlast** (~1 ms seit Mitte Oktober, `docs/PERFORMANCE.md`).
## Kapitel GK Grabenkampf und FU Feuerunterstützung (Benutzer 2026-11-14)

Spieltest nach K7: Gräben als Bauwerk mit eigenem Grabenkampf und Stellungsmöglichkeiten, Einbau an jeder Stelle
der Linie, offene Kampfstände, Tunnel; sämtliche Feuerunterstützung in einem eigenen Panel. Konzept und
Entscheidungen: `docs/CONCEPT_TRENCHWARFARE.md`. Reihenfolge **FU-M1 → GK-M1 → GK-M4 → GK-M5 → GK-M2 → GK-M3**;
FU-M1 umgesetzt (2026-11-14), GK-M1 bis GK-M5 umgesetzt (2026-11-14). Abrundung (Benutzer 2026-11-14): Graeben
vollstaendig speichern, KI nutzt Graeben (besetzen, stuermen, abriegeln), Fahrzeugabzeichen auf der Oberflaeche.

## Vorgemerkt (Benutzer 2026-11-14): Oberflaeche ueberarbeiten - nach Kapitel GK und Block TO Ton

- Karteneditor-Menue und die uebrigen Menues umbauen
  - **Kapitel KE abgeschlossen 2026-11-15** (Tag `mapeditor`, `docs/CONCEPT_MAPEDITOR.md` §8): Karte rechts unverzerrt, Zoom/Verschieben, Befestigungen im Editor, vorbereitete Stellungen, Befestigen in der Aufstellungsphase mit Budget; als Naechstes EA Einheitenauswahl, dann FK
  - **Kapitel EA abgeschlossen 2026-11-15** (Tag `forceselect`, `docs/CONCEPT_FORCESELECT.md` §9): Einheitenauswahl Blau/Rot nacheinander, Staat -> TSK -> Gattung -> Groesse, vier Fenster, Gattungstabelle je Staat, nationale Gliederungen bis zur Brigade; Division zurueckgestellt; als Naechstes FK
- Oberflaeche im Gefecht nochmals anpassen
Reihenfolge: **GK (Abrundung) -> Block TO Ton -> Oberflaeche**. GK und TO sind abgeschlossen (TO: Tag `audio`, 2026-11-14) - als Naechstes die Oberflaeche.

**Vorgezogen (Benutzer 2026-11-14): Kapitel AN Soldaten-Animation** vor die Oberflaeche - Konzept `docs/CONCEPT_ANIMATION.md` (AN-M1 bis AN-M6) - **abgeschlossen 2026-11-14, Tag `animation`**. Als Naechstes die Oberflaeche.

## Phase 7 – Große Sandbox

**Ziel:** große zusammenhängende Karte mit Land, Küste und Meer; kombinierte Kräfte; Sandbox-Konfiguration; Speichern/Laden.

| Meilenstein | Inhalt |
|---|---|
| P7-M1 Große Karte | World Partition, Streaming-Konzept, Land/Küste/Meer, Navigation je Medium |
| P7-M2 Sandbox-Konfiguration | Fraktionen, Teams, Ausgangsverbände, Startpositionen, Siegbedingungen (optional), Platzierungsmodus |
| P7-M3 Speichern/Laden | `SaveGame`-Felder sind vorbereitet; Allokatoren nachführen (`ReserveUpTo`), ID→Index-Maps neu aufbauen |
| P7-M4 UI | echtes UI (CommonUI/UMG) statt Debug-Panel, Befehlsleiste, Minikarte, Rückmeldungen |
| P7-M5 Optimierung | große Schlachten, Budgets aus Phase 3 halten |
| P7-M6 Abschluss | Tag `phase-7` |

## Vorgemerkt (Benutzer, 2026-11-02) – noch nicht eingeplant

Vier Themen, die der Benutzer beim Spieltest genannt hat. Sie sind **aufgenommen, nicht terminiert**; die
Reihenfolge bestimmt er später.

| Thema | Was damit gemeint ist | Woran es anschließt |
|---|---|---|
| **Spezialisierung von Fahrzeugen und Soldaten** | unterschiedliche Modelle und Länder mit eigenen Werten, **aus JSON importierbar** | Data Assets gibt es (`UMilVehicleDefinition`, `UMilUnitDefinition`); neu ist der Import aus JSON und die Gliederung nach Ländern. Passt zum Grundsatz „datengetrieben ohne Sonderwerte im Kerncode" aus `docs/VISION_LONGTERM.md` |
| **Grafische Darstellung (Modelle)** | echte Modelle statt der heutigen Platzhalterkörper | Darstellungsschicht (`MilRepresentation*`), heute Quader und Zylinder |
| **Geräusche** | Schuss, Fahrzeug, Sprache, Umgebung | bisher nichts vorhanden |
| **Erfahrung von Soldaten** | über das heutige Maß hinaus | `MilExperience` gibt es seit N-M2 (fünf Stufen, Faktoren auf Reaktion, Treffsicherheit, Moral). **Was genau fehlt, ist beim Benutzer zu erfragen** |

**Drei dieser vier Themen haben seit 2026-11-05 ein Konzept: `docs/CONCEPT_CONTENT.md`.** Es deckt die
Spezialisierung von Fahrzeugen und Soldaten (Block **E Realdaten**, E-M1 bis E-M7 – Einfuhr aus CSV nach
`Data/Real/` statt aus handgeschriebenem Python, Nation und Typbezeichnung am Datenmodell, Umrechnung realer
Größen in Spielwerte, Prüfung über den Kampfwert aus KA-M6), die grafische Darstellung (Block **GR**, GR-M1
bis GR-M10 – `UMilVisualSet`, ein Austauschpunkt statt 14 Stellen mit `/Engine/BasicShapes/`, Platzhalter 2.0,
Vegetation aus der Landnutzung W-M7, eigener Grafik-Lastfall) und die Geräusche (Block **TO**, TO-M1 bis TO-M7 –
`UMilSoundSubsystem` mit Stimmenbudget, Zusammenfassung fernen Feuers und Schalllaufzeit). Das vierte Thema,
**Erfahrung von Soldaten**, bleibt offen, weil noch zu erfragen ist, was über `MilExperience` hinaus fehlt.

**Alle dreizehn Entscheidungen des Konzepts hat der Benutzer am 2026-11-05 getroffen** (§10), damit steht die
GR-M3 ist umgesetzt (zusammengesetzte Platzhalter fuer Soldat und Fahrzeug; Umfang berichtigt: Baum gehoert
zu GR-M5, Gebaeudebauteile zu GR-M6).
Reihenfolge fest: **GR-M1 → GR-M2 → GR-M3 (Platzhalter 2.0) → GR-M4 (Messung) → GR-M11 (Grafikeinstellungen)
→ GR-M5 (Vegetation) → Block E → Block TO**, danach alles, was fremde Inhalte braucht.

**GR-M1 und GR-M2 sind umgesetzt** (2026-11-05): der Austauschpunkt `UMilVisualSubsystem::Resolve` mit
Platzhalter-Rückfall, Ausweichen zwischen den Darstellungsstufen und Meldung fehlender Inhalte über
`LogMilSimVisual`; dazu `UMilVisualSet`, `UMilVisualCatalog`, 15 Schlüssel `MilSim.Visual.*` – und die
Umstellung **aller 14 Stellen** darauf, sodass im Spielmodul nur noch `MilVisualSubsystem.cpp`
`/Engine/BasicShapes` kennt. Der Darstellungskatalog ist Daten
(`Scripts/Python/create_visual_content.py`, 14 Sätze, `Config/DefaultGame.ini`). 351 Tests grün, Lastfälle
in der Messstreuung. **Das Bild ändert sich dadurch nicht – es soll sich nicht ändern**; der Sichttest
dafür lohnt zusammen mit **GR-M3** (Platzhalter 2.0), dem nächsten Meilenstein. Einzelheiten in
`docs/ARCHITECTURE.md`, Abschnitt „Darstellung: Austauschpunkt".

**Multiplayer** ist in keiner Phase vorgesehen; Vorbereitung und offene Arbeiten in `docs/MULTIPLAYER.md`.

## Langfristige Spielvision (Benutzer 2026-10-24) – `docs/VISION_LONGTERM.md`

Der Benutzer hat am 2026-10-24 eine **langfristige Spielvision mit Versionsplan** vorgegeben: aus dem heutigen
Sandbox-RTS wird eine zusammenhängende Militärsimulation aus drei Ebenen – taktisch (Gefechtskarte), operativ
(Bataillone und größere Verbände, Frontabschnitte) und strategisch (persistente Weltkarte mit Staaten, Politik,
Ressourcen und realer Infrastruktur). Die Ebenen teilen **einen** Zustand mit unterschiedlicher Auflösung; auf der
Weltkarte ist das **Bataillon die kleinste geführte Einheit** und wird für ein Gefecht entfaltet. Der Versionsplan
reicht von 0.1.0 (Schlachtensystem) über 0.2.0 (taktisch), 0.3.0 (operativ), 0.4.0 (Verbindung, Speichern/Laden,
Gefechtsauflösung), 0.5.0 (Menü- und Modusstruktur; das heutige Menü wird „Benutzerdefiniertes Gefecht") bis 0.6.0
(Weltkarte, Staaten, Politik, Ressourcen, Fronten) und 0.7.0 (Kampagnen).

**Aktualisierung 2026-10-30:** Die frühere Wartefolge ist überholt: Kapitel S und B sind abgeschlossen und der
Weltkarten-Vertical-Slice WK-M1 bis WK-M9 ist auf Branch `weltkarte` umgesetzt. Als nächste Weltkartenphase ist
WK2-M1 bis WK2-M7 für Version 0.5.1 konzipiert (`docs/CONCEPT_WORLDMAP2.md`): reale Regionen, getrennte Grenz-,
Anspruchs- und Kontrolllayer, strategische Infrastruktur, Importpipeline und skalierbare Darstellung.

**Aktualisierung 2026-11-02:** WK2-M1 bis WK2-M7 sind auf Branch `weltkarte` umgesetzt. Version 0.5.1 besitzt
damit einen regionalen technischen Daten-Vertical-Slice für Deutschland und seine direkten Nachbarstaaten:
reproduzierbarer Import, getrennte Verwaltungs-/Grenz-/Anspruchs-/Kontrollebenen, strategische Infrastruktur,
multimodaler Verkehr, 50 bedienbare Verbände, Sessionpersistenz und einen 500-Verbände-Lastfall. Der nächste
inhaltliche Weltkartenschritt ist Version 0.5.2 „Staaten und militärische Strukturen“; Umfang und Meilensteine
müssen vor der Umsetzung als eigenes Konzept festgelegt werden.

**Konzept 2026-11-02:** Die nächste Weltkartenphase ist als WK3-M1 bis WK3-M7 in
`docs/CONCEPT_WORLDMAP3.md` ausgearbeitet. Sie führt strategische Akteure, ein quellengebundenes
Streitkräftepaket, Division-/Brigade-/Bataillonshierarchien, groben persistenten Soll-/Istzustand und einen
technischen Akteurscontroller ein. Politik, Ressourcenfluss, belastbare reale Einheitenwerte und Gefechtsübergang
bleiben gemäß Versionsplan in 0.5.3 bis 0.5.6. Vor WK3-M1 sind die sechs Umfangsentscheidungen in §16 zu bestätigen;
ohne Abweichung gelten die empfohlenen sicheren Standardannahmen.

**Umsetzung 2026-11-02:** WK3-M1 „Datenvertrag und Migration“ ist abgeschlossen. Das versionierte
Streitkräftepaket, Quellen-/Qualitätsstatus, stabile IDs und Aliase, Bindung an das Kartenpaket, Sessionformat 4
und die verlustfreie WK2-Migration sind implementiert und automatisch geprüft. Als Nächstes folgt WK3-M2
„Strategische Akteure“: Pilotstaaten, Übungsseiten, Führung und Steuerungsart werden als dynamisch nutzbare
Akteursebene ergänzt, ohne Staatsgebiet und tatsächliche Kontrolle zu vermischen.

**Umsetzung 2026-11-02:** WK3-M2 „Strategische Akteure“ ist abgeschlossen. Zehn Pilotstaaten, Hauptstadt- und
Führungsreferenzen, erlaubte Steuerungsarten und dynamische Akteurszustände sind umgesetzt; Infrastrukturkontrolle
wird aus der Session abgeleitet. Als Nächstes folgt WK3-M3 „Gliederungsdefinitionen“ mit einem reproduzierbaren,
textbasierten Export der vorhandenen taktischen Organisationsvorlagen.

**Umsetzung 2026-11-02:** WK3-M3 „Gliederungsdefinitionen“ ist abgeschlossen. Alle 91 taktischen
Organisationsvorlagen besitzen eine normalisierte, reproduzierbar exportierte Weltkarten-Sollstruktur mit
geprüfter Hierarchie und stabiler Template-Referenz. Als Nächstes folgt WK3-M4 „Persistente
Streitkräftehierarchie“ mit tatsächlichen fiktiven Divisionen, Brigaden und Bataillonen, Standorten und
revisionierbaren Identitäten.

**Umsetzung 2026-11-02:** WK3-M4 „Persistente Streitkräftehierarchie“ ist abgeschlossen. Zwei fiktive
Übungsseiten bilden Divisionen, Brigaden und Bataillone mit stabilen IDs, Standorten, Alias und Revisionshistorie;
Karte und Baum materialisieren dieselben 14 Formationen. Als Nächstes folgt WK3-M5 „Personal, Ausrüstung und
Reserve“ mit grobem persistentem Soll-/Istzustand und zeitweiliger operativer Unterstellung.

**Umsetzung 2026-11-02:** WK3-M5 „Personal, Ausrüstung und Reserve“ ist abgeschlossen. Der revisionierte
Formationszustand unterscheidet unbekannte von fiktiven bekannten Werten und persistiert Personal, Hauptausrüstung,
Bereitschaft, Reserve/Mobilisierung sowie zeitweilige Unterstellung. Als Nächstes folgt WK3-M6 „Bedienung und
technischer Akteurscontroller“ mit gemeinsamer Auswahl, Suche/Filter, taktischen Zeichen und begrenzter
deterministischer Zielverlegung.

**Umsetzung 2026-11-02:** WK3-M6 „Bedienung und technischer Akteurscontroller“ ist abgeschlossen. Gemeinsame
Formations-IDs verbinden Suche, Hierarchie, Kartenfokus und Detailansicht; taktische Ebenenmodifikatoren sowie
Steuerungs- und Datenstatus sind sichtbar. Berechtigungsprüfungen trennen `Human`, `AI`, `Observer`, `Inactive`
und Reserve. Die KI ordnet nur deterministische Verlegungen an. Als Nächstes folgt WK3-M7 „Regionaler Staaten-/
Streitkräfte-Slice“ mit 50 Bedienverbänden, 500er Tick, 2.000er Hierarchie und End-to-End-Abnahme.

**Umsetzung 2026-11-03:** WK3-M7 und damit WK3 sind abgeschlossen. Der Regionaldatensatz umfasst zehn
Staatsakteure, zwei fiktive Übungsseiten und 50 bedienbare Formationen. End-to-End-Persistenz, 500er Tick,
2.000er Hierarchie und Sichttest-Checkliste sind abgenommen; die Budgets werden deutlich eingehalten. Die nächste
noch zu konzipierende Weltkartenphase ist Version 0.5.3 „Internationales Politiksystem“ mit Beziehungen,
Bündnissen, Neutralität, Spannungen, Konflikten, Krieg/Frieden sowie Zugangs- und Durchmarschrechten.

**Konzept 2026-11-03:** Version 0.5.3 ist als WK4-M1 bis WK4-M8 in `docs/CONCEPT_WORLDMAP4.md` ausgearbeitet.
Das Politiksystem trennt formale Beziehung, Vertrag, Gebietskontrolle und Kartenoverlay. Die Oberfläche erhält
links einen senkrechten Arbeitsdock mit Politik über Militär; rechts stehen ausschließlich die ebenfalls
senkrechten Overlay-Schalter und Legenden. Als Nächstes folgt WK4-M1 „Politischer Datenvertrag und Migration“.

**Umsetzung 2026-11-03:** WK4-M1 „Politischer Datenvertrag und Migration“ ist abgeschlossen. Das Politikpaket,
66 fiktive neutrale Beziehungspaare, Vertrags- und Zieldefinitionen, Sessionformat 8 und die verlustfreie
WK3-Migration sind implementiert. Als Nächstes folgt WK4-M2 mit dem verbindlichen vertikalen Fensterlayout.

**Umsetzung 2026-11-03:** WK4-M2 „Vertikale Politik-/Militär-Oberfläche“ ist abgeschlossen. Politik und Militär
stehen links übereinander, die Karte bleibt mittig und alle Overlays stehen rechts senkrecht. Gemeinsame
Akteursauswahl und reiner Overlay-View-Zustand sind automatisch geprüft. Als Nächstes folgt WK4-M3 „Beziehungen
und Spannungen“.

**Umsetzung 2026-11-03:** WK4-M3 „Beziehungen und Spannungen“ ist abgeschlossen. Autorisierte Human-/KI-
Anforderungen revisionieren Friedens-/Konfliktlage, Haltung und bekannte Kennzahlen; der Validator rekonstruiert
die lückenlose Historie. Beziehungsmatrix und Kartenkonturen verwenden denselben Sessionzustand, ohne
Verwaltungsgrenzen zu verändern. Als Nächstes folgt WK4-M4 „Verträge und Zugangsrechte“.

**Umsetzung 2026-11-04:** WK4-M4 „Verträge und Zugangsrechte“ ist abgeschlossen. Revisionierte Bündnis-,
Neutralitäts-, Nichtangriffs-, Zugangs- und Durchmarschverträge besitzen geprüfte Klauseln und Laufzeiten.
Zugriff folgt der tatsächlichen Infrastrukturkontrolle statt der Verwaltungsgrenze. Als Nächstes folgt WK4-M5
„Ziele, Angebote und Ereignisse“.

**Umsetzung 2026-11-04:** WK4-M5 „Ziele, Angebote und Ereignisse“ ist abgeschlossen. Ziele, offene Angebote,
Annahme/Ablehnung/Ablauf und append-only Ereignisse werden revisioniert persistiert; erst eine Annahme erzeugt
einen Vertrag. Als Nächstes folgt WK4-M6 „Krieg, Waffenstillstand und Frieden“.

**Umsetzung 2026-11-04:** WK4-M6 „Krieg, Waffenstillstand und Frieden“ ist abgeschlossen. Schutzverträge
blockieren Krieg; der vollständige formale Ablauf benötigt explizite Kriegserklärung sowie angenommene
Waffenstillstands- und Friedensverträge. Jede Revision ist ereignisgebunden, ohne taktische Gefechtsauslösung.
Als Nächstes folgt WK4-M7 „Deterministische politische KI“.

**Umsetzung 2026-11-04:** WK4-M7 „Deterministische politische KI“ ist abgeschlossen. Gestaffelte KI-Akteure
bewerten Angebote und Ziele mit persistierten Erklärungsfaktoren und nutzen ausschließlich die vorhandenen
Befehlsgrenzen; Krieg wird nicht automatisch geplant. Als Nächstes folgt WK4-M8 „Regionaler Politik-Slice“.

**Umsetzung 2026-11-05:** WK4-M8 „Regionaler Politik-Slice“ und damit WK4 / Version 0.5.3 sind abgeschlossen.
Ein gemeinsamer Initialisierer erzeugt die bedienbare fiktive Politiklage für zwölf Akteure und 50 Formationen;
End-to-End-Persistenz, Zugangsprüfung, politische KI und Leistungsbudgets sind abgenommen. Build, 8/8 WK4-,
40/40 Weltkarten- und 405/405 vollständige Tests sind grün. Als nächste Weltkartenphase wird Version 0.5.4
„Ressourcen und strategische Logistik“ zunächst konzipiert.

**Konzept 2026-11-05:** Version 0.5.4 ist als WK5-M1 bis WK5-M8 in `docs/CONCEPT_WORLDMAP5.md` ausgearbeitet.
Ortsgebundene Bestände, ganzzahlige Mengen, Bedarf/Verbrauch, politische Zugangsprüfung, zeitbezogene
Transportkapazität, aggregierte Transporte, begrenzte Produktion/Reparatur sowie ein deterministischer
Logistikplaner bilden einen gemeinsamen persistenten Zustand. Politik, Militär und Logistik bleiben links
senkrecht; Logistikoverlays stehen rechts. Als Nächstes folgt WK5-M1 „Logistikvertrag und Migration“.

**Umsetzung 2026-11-05:** WK5-M1 „Logistikvertrag und Migration“ ist abgeschlossen. Das vierte statische
Weltkartenpaket enthält acht Ressourcen, drei fiktive Logistikprofile, zwei Lager- und 50 Formationsseeds. Das
Sessionformat 9 bindet dieses Paket bei verlustfreier Format-8-Migration, ohne Bestände oder statische
Definitionen in den Spielstand zu erfinden. Als Nächstes folgt WK5-M2 „Bestände, Reservierungen und Bilanz“.

**Umsetzung 2026-11-05:** WK5-M2 „Bestände, Reservierungen und Bilanz“ ist abgeschlossen. Zwei Lager und 50
Formationsinventare werden aus fiktiven Seeds materialisiert. Reservierung, Freigabe, Transfer und Korrektur
laufen über autorisierte Befehle und eine lückenlos rekonstruierbare Buchungshistorie. Als Nächstes folgt WK5-M3
„Bedarf, Verbrauch und Versorgungswirkung“.

**Umsetzung 2026-11-05:** WK5-M3 „Bedarf, Verbrauch und Versorgungswirkung“ ist abgeschlossen. Profile leiten
Versorgungsstufe, logistische Bereitschaft, Reichweite und Bedarfe aus den freien Formationsbeständen ab. Der
stündlich gebündelte Zeitfortschritt bucht Verbrauch; strategische Märsche reservieren ihren berechneten
Treibstoff vor Auftragserteilung und geben ungenutzte Mengen bei Ende oder Blockade frei. Als Nächstes folgt
WK5-M4 „Routen und Transportkapazität“.

**Umsetzung 2026-11-05:** WK5-M4 „Routen und Transportkapazität“ ist abgeschlossen. Multimodale Routen prüfen
Infrastrukturzustand, Spurweite, Umschlaggrenze und WK4-Transitrecht. Kanten und akteursgebundene Transportpools
werden je Stunde in Masse und Volumen reserviert; konkurrierende Anforderungen folgen stabil Priorität, Zeit und
ID. Als Nächstes folgt WK5-M5 „Transporte und Störungen“.

**Umsetzung 2026-11-05:** WK5-M5 „Transporte und Störungen“ ist abgeschlossen. Persistente Aufträge bewegen
Ressourcen über ein eigenes Transportinventar von der Quelle zum Ziel. Sperren führen deterministisch zu
Umleitung oder Unterbrechung, ohne Ladung oder Fortschritt zu verlieren; Verluste und Lieferungen bleiben als
Gegenbuchungen prüfbar. Als Nächstes folgt WK5-M6 „Depots, Produktion und Reparatur“.

**Umsetzung 2026-11-09:** WK5-M6 „Depots, Produktion und Reparatur“ ist abgeschlossen. Zwei fiktive zentrale
Standorte führen begrenzte, vollständig bilanzierte Produktionsrezepte aus. Materialgestützte Reparaturaufgaben
pausieren bei Mangel und stellen Infrastrukturkapazität stündlich über dieselbe geprüfte Befehlsgrenze wieder
her. Als Nächstes folgt WK5-M7 „Logistikoberfläche und deterministischer Planer“.

**Umsetzung 2026-11-09:** WK5-M7 „Logistikoberfläche und deterministischer Planer“ ist abgeschlossen. Politik,
Militär und Logistik stehen links senkrecht; fünf neue Logistikoverlays stehen rechts. Der erklärbare Planer
bewertet Lieferung, Produktion und Infrastrukturreparatur deterministisch, persistiert Faktoren und
Ablehnungsgründe und nutzt dieselben autorisierten Befehlsgrenzen wie Spieleraktionen. Als Nächstes folgt
WK5-M8 „Regionaler Logistik-Slice“.

**Umsetzung 2026-11-11:** WK5-M8 „Regionaler Logistik-Slice“ und damit WK5 / Version 0.5.4 sind abgeschlossen.
Der gemeinsame Initialisierer verbindet zwölf Akteure und 50 Formationen mit fiktiver Lieferung, Produktion,
Reparatur und Störung. Format 14 aktiviert politische Zugangskontrolle auf realen Verkehrskanten; kompakte
Buchungshistorie, indizierter Transportfortschritt und prioritätsgebundene Planung halten alle Abschlussbudgets.
Build, 8/8 WK5-, 48/48 Weltkarten- und 328/328 reguläre Tests sind grün. Die nächste Weltkartenphase wird vor
der Umsetzung als eigenes Konzept festgelegt.

**Konzept 2026-11-11:** Version 0.5.5 ist als WK6-M1 bis WK6-M8 in `docs/CONCEPT_WORLDMAP6.md` ausgearbeitet.
Ein quellengebundenes Einheitenwertepaket, differenzierte Personal- und Ausrüstungszustände, ein erklärbarer
mehrdimensionaler Fähigkeitsvektor, Ausbildung/Moral/Bereitschaft sowie die atomare Kopplung an WK5 bilden den
gemeinsamen Zustand. Das bestehende Fensterlayout bleibt erhalten: Arbeitsfenster links, Overlays rechts
senkrecht. Frontabschnitte und Gefechtsauslösung bleiben WK7 / Version 0.5.6 vorbehalten. Als Nächstes folgt
WK6-M1 „Datenvertrag und Migration“.

**Umsetzung 2026-11-12:** WK6-M1 „Datenvertrag und Migration“ ist abgeschlossen. Das fünfte statische Paket
bindet Karte, Streitkräfte und Logistik, Faktmetadaten erhalten Quelle, Stichtag, Qualität und optionale
Bandbreite. Sessionformat 15 migriert Format 14 ohne erfundene Personal- oder Ausrüstungswerte. Als Nächstes
folgt WK6-M2 „Personal und Gliederungswerte“.

**Umsetzung 2026-11-12:** WK6-M2 „Personal und Gliederungswerte“ ist abgeschlossen. Sechs datengetriebene
Kategorien, explizite fiktive Seeds, revisionierte Änderungen und eine aus Seed plus Historie rekonstruierbare
Session trennen unbekannt von bekannt null. Die Blattaggregation vermeidet Doppelzählung zwischen Brigade und
Bataillonen und kennzeichnet unvollständige Unterverbände. Als Nächstes folgt WK6-M3 „Ausrüstung und
Waffensysteme“.

**Umsetzung 2026-11-12:** WK6-M3 „Ausrüstung und Waffensysteme“ ist abgeschlossen. Sieben Kategorien, acht
fiktive Systemvarianten und vier Formations-Seeds führen Soll, vorhanden, einsatzbereit, beschädigt,
Instandsetzung, Teilemangel und Ersatzanforderung ohne Doppelzählung. Änderungen sind autorisiert, revisioniert
und aus Seed plus Historie rekonstruierbar; die alte Kategorieansicht wird ausschließlich abgeleitet. Als
Nächstes folgt WK6-M4 „Abgeleitete militärische Fähigkeiten“.

**Umsetzung 2026-11-13:** WK6-M4 „Abgeleitete militärische Fähigkeiten“ ist abgeschlossen. Elf fest geordnete
Dimensionen werden deterministisch aus einsetzbarem Personal und operativen Systemen abgeleitet. Jeder Beitrag
bleibt mit Menge, Profilwert und Erklärung sichtbar; unbekannte Eingaben markieren das Ergebnis unvollständig.
Der begrenzte Vektor ist transient und wird nicht zusätzlich persistiert. Als Nächstes folgt WK6-M5
„Ausbildung, Erfahrung, Moral und Bereitschaft“.

**Umsetzung 2026-11-13:** WK6-M5 „Ausbildung, Moral und Einsatzbereitschaft“ ist abgeschlossen. Vier getrennte
Grundwerte sind revisioniert; vier weitere Faktoren werden aus Personal, Systemen, Versorgung und Führung
abgeleitet. Datengetriebene Dimensionszuordnung verhindert unpassende Engpasswirkungen, Teilwerte bleiben als
unvollständig markiert. Als Nächstes folgt WK6-M6 „Logistik- und Verlustkopplung“.

**Umsetzung 2026-11-13:** WK6-M6 „Logistik- und Verlustkopplung“ ist abgeschlossen. Personal- und
Systemeingliederung sowie Reparatur buchen Ressourcen und revisionierten Zustand atomar. Fehlschläge rollen über
die Arbeitskopie vollständig zurück, externe Vorgangs-IDs verhindern Doppelanwendung. Als Nächstes folgt WK6-M7
„Einheitenwerte-Oberfläche und Vergleich“.

**Umsetzung 2026-11-13:** WK6-M7 „Einheitenwerte-Oberfläche und Vergleich“ ist abgeschlossen. Detail,
Faktorhinweise und Vergleich liegen links im Militärdock; fünf reine View-Overlays liegen rechts. Als Nächstes
folgt WK6-M8 „Regionaler Einheitenwerte-Slice“.

**Umsetzung 2026-11-13:** WK6-M8 „Regionaler Einheitenwerte-Slice“ ist abgeschlossen. Alle 50 Formationen des
fiktiven Zwölf-Akteure-Slices besitzen reproduzierbare Personal-, System- und Bereitschaftswerte. Die lineare
Hierarchieaggregation verarbeitet 2.000 Formationen in 2,480 ms; Paketladen, 500 Ableitungen und Roundtrip
bleiben ebenfalls innerhalb der festgelegten Budgets. Build, 8/8 WK6-, 56/56 Weltkarten- und 336/336
MilSim-Tests sind grün. Der manuelle Sichttest ist in `docs/WK6_M8_SIGHT_TEST.md` beschrieben. WK6 / Version
0.5.5 ist abgeschlossen; als Nächstes wird WK7 / Version 0.5.6 „Fronten und Schlachtauslösung“ konzipiert.

**Konzept 2026-11-13:** Version 0.5.6 ist als WK7-M1 bis WK7-M8 in `docs/CONCEPT_WORLDMAP7.md` ausgearbeitet.
Fronten bleiben frei verlaufende, revisionierte Linien und dürfen administrative Regionen durchschneiden; es
entsteht keine Hex- oder Polygonkachelkarte. Zuweisungen und Operationsaufträge führen über Gefechtskandidaten
in ein gemeinsames Battle-Package. Taktisches Spiel, KI-Übergabe und aggregierte Auflösung liefern denselben
Gefechtsbericht, der Verluste, Verbrauch, Infrastruktur und Kontrolle atomar in die Weltkarte zurückführt.
Arbeitsfenster bleiben links und Overlays rechts jeweils senkrecht. Als Nächstes folgt WK7-M1
„Operationsvertrag und Migration“.

**Umsetzung 2026-11-13:** WK7-M1 „Operationsvertrag und Migration“ ist abgeschlossen. Ein sechstes statisches
Operationspaket bindet alle fünf vorhandenen Pakete und definiert neun Auftragstypen, eine fiktive
Gefechtskartenreferenz, drei Auflösungsverträge sowie Front- und Kontaktschwellen. Sessionformat 16 besitzt die
stabilen Vertragsdatensätze für Frontabschnitte bis Gefechtsbericht. Format 15 migriert vorhandene Front- und
Kontrollgeometrie verlustfrei, erzeugt jedoch keine Abschnitte, Aufträge oder Gefechte. Build, 1/1 WK7-, 57/57
Weltkarten- und 337/337 MilSim-Tests sind grün. Als Nächstes folgt WK7-M2 „Dynamische Fronten und Abschnitte“.

**Umsetzung 2026-11-16:** WK7-M2 „Dynamische Fronten und Abschnitte“ ist abgeschlossen. Frei verlaufende
Frontlinien werden ohne Hex- oder Polygonkachelzustand in lückenlose Entfernungsintervalle gegliedert.
Abschnitte referenzieren durchquerte Verwaltungsregionen und nahe Infrastruktur, sind aber nicht an deren
Grenzen gebunden. Überlappungszuordnung erhält IDs; Erzeugung, Verschiebung, Split, Merge und Entfernung sind
revisioniert. Unveränderte Neuberechnung ist idempotent und Fehlschläge sind atomar. Build, 2/2 WK7-, 58/58
Weltkarten- und 338/338 MilSim-Tests sind grün. Als Nächstes folgt WK7-M3 „Zuweisungen und
Operationsaufträge“.

**Umsetzung 2026-11-16:** WK7-M3 „Zuweisungen und Operationsaufträge“ ist abgeschlossen. Autorisierte,
revisionierte Befehlsgrenzen verwalten zeitgebundene Frontzuweisungen mit Schwerpunkt, Unterstützung, Reserve
oder Aufklärung und verhindern eine Doppelbelegung über 100 Prozent. Die neun datengetriebenen Auftragstypen
prüfen aktive Zuweisungen, Achse, Ziel, Zeit, Schwerpunkt, Einsatzregeln, Rückzugsweg und Abbruchbedingungen.
Statusübergänge verwenden Soll-Revisionen; Zuweisungs- und Auftragshistorien sind append-only und streng
validiert. Das linke Operationsfenster zeigt den neuen Zustand und bietet eine fiktive Bedienprobe. Build,
3/3 WK7-, 59/59 Weltkarten- und 339/339 MilSim-Tests sind ohne Fehlschlag abgeschlossen. Als Nächstes folgt
WK7-M4 „Kontakt und Gefechtskandidaten“.

**Umsetzung 2026-11-17:** WK7-M4 „Kontakt und Gefechtskandidaten“ ist abgeschlossen. Formale Kriegsbeziehung,
aktive Frontzuweisung und Kontakt innerhalb eines freien Frontkorridors oder eine gültige Angriffsachse
erzeugen erklärbare Kandidaten. Zusammenhängende Kontakte werden deterministisch gebündelt, behalten über
Kontaktverlust hinweg ihre stabile ID und besitzen eine append-only Revisionshistorie. Autorisierte
Modusentscheidungen verlangen eine Soll-Revision; laufende Gefechte werden nicht doppelt erzeugt. Build, 4/4
WK7-, 60/60 Weltkarten- und 340/340 MilSim-Tests sind grün. Als Nächstes folgt WK7-M5 „Battle-Package und
taktischer Übergang“.

**Umsetzung 2026-11-17:** WK7-M5 „Battle-Package und taktischer Übergang“ ist abgeschlossen. Ein entschiedenes
Gefecht wird mit Paket- und Quellrevisionen, Formationszuständen, getrenntem Feindbild, Karte, Profil und
Ressourcenobergrenzen atomar eingefroren. SHA-256 und ein zwingender JSON-Roundtrip schützen denselben
Manifesttyp vor taktischem Spieler-, taktischem KI- oder aggregiertem Übergang. Wiederholung ist idempotent,
Bestände werden nicht überschritten und Formationen nicht parallel doppelt gebunden. Build, 5/5 WK7-, 61/61
Weltkarten- und 341/341 MilSim-Tests sind grün; Materialisierung 7,47 ms. Als Nächstes folgt WK7-M6 „KI- und
aggregierte Auflösung“.

**Umsetzung 2026-11-19:** WK7-M6 „KI- und aggregierte Auflösung“ ist abgeschlossen. Sechs datengetriebene
Phasen vergleichen ihre Fähigkeitsdimensionen getrennt und erklären Werte, Gewichte, Seitenanteil und
deterministischen Zufallsfaktor; es gibt keine universelle Kampfstärke. Aggregat und taktische KI liefern
denselben gehashten Berichtvertrag mit begrenzten Personal-, System-, Ressourcen-, Moral-, Erfahrungs-,
Infrastruktur- und Raumwirkungen. Gleicher Seed ist reproduzierbar, Wiederholung idempotent und selbst neu
gehashte Überwirkung wird abgewiesen. Build, 6/6 WK7-, 62/62 Weltkarten- und 342/342 MilSim-Tests sind grün;
Resolver 1,78 ms. Als Nächstes folgt WK7-M7 „Gefechtsbericht und atomarer Rücklauf“.

**Umsetzung 2026-11-19:** WK7-M7 „Gefechtsbericht und atomarer Rücklauf“ ist abgeschlossen. Eine externe
Vorgangs-ID bindet den unveränderlichen Bericht an genau eine atomare Kopie-Prüfen-Commit-Transaktion.
Personal- und Systemverluste, reservierter Verbrauch, Moral, Erfahrung, Infrastruktur, Formationsposition und
freie Kontrollfront werden gemeinsam zurückgeführt; Verwaltungsregionen bleiben unverändert. Ungenutzte
Reservierungen werden freigegeben. Revisionskonflikt, fehlende Reservierung oder Manipulation bewirken
vollständigen Rollback; Wiederholung derselben Vorgangs-ID ist bitgenau idempotent. Build, 7/7 WK7-, 63/63
Weltkarten- und 343/343 MilSim-Tests sind grün; Rücklauf 10,15 ms. Als Nächstes folgt WK7-M8
„Operationsoberfläche und regionaler End-to-End-Slice“.

**Umsetzung 2026-11-19:** WK7-M8 „Operationsoberfläche und regionaler End-to-End-Slice“ ist abgeschlossen.
Politik, Militär, Operationsführung und Logistik stehen links senkrecht; Auftrag, Gefecht und auf die eigene
Kenntnis begrenzte Aufklärung ergänzen die rechte Overlayleiste. Aggregat, taktische KI und taktischer Spieler
durchlaufen denselben Paket-/Berichtvertrag; der Spielerweg besitzt JSON-Export und streng validierten
externen Berichtimport. Offene Pakete und abgeschlossene Rückläufe bestehen Save/Load. Build, 8/8 WK7-,
64/64 Weltkarten- und 344/344 MilSim-Tests sind grün. Sechs Pakete laden in 82,13 ms; der gültige
25-Berichte-Roundtrip benötigt 179,89 ms bei 0,999 MB, die Overlay-Ableitung 1,029 ms. WK7 / Version 0.5.6
ist abgeschlossen; als Nächstes wird WK8 konzipiert.

**Konzept und Umsetzung 2026-11-26:** WK8 „Freies Spiel und regionaler Sandbox-Abschluss“ ist als WK8-M1 bis
WK8-M8 in `docs/CONCEPT_WORLDMAP8.md` festgelegt. **WK8-M1** ist umgesetzt: ein versioniertes, textbasiertes
Szenariopaket bindet WK2–WK7 und definiert spielbare Akteure, Schwierigkeit, Zeitraum und Siegbedingungen.
Sessionformat 17 persistiert die konkrete Auswahl; Format 16 migriert ohne erfundenen Spielerzustand zur
Legacy-Sandbox. Build, 1/1 WK8- und 67/67 Weltkartentests sind grün. Als Nächstes folgt WK8-M2 „Neues Spiel und
Akteurswahl“.

**Umsetzung 2026-11-27:** WK8-M2 „Neues Spiel und Akteurswahl“ ist abgeschlossen. Der linke Arbeitsbereich
enthält die datengetriebene Wahl von Szenario, spielbarem Akteur und Schwierigkeit. Ein gemeinsamer atomarer
Startpfad erzeugt Politik, Logistik, Einheitenwerte und Operationslage reproduzierbar; nur die gewählte Seite
wird menschlich gesteuert, die übrigen spielbaren Seiten werden KI-gesteuert. Build, 1/1 WK8- und 67/67
Weltkartentests sind grün. Als Nächstes folgt WK8-M3 „Strategische Ziele und Siegbedingungen“.

**Umsetzung 2026-11-27:** WK8-M3 „Strategische Ziele und Siegbedingungen“ ist abgeschlossen. Acht
datengetriebene Ziele werten dynamische Gebietskontrolle, Infrastrukturcontroller, abgeleitete Bereitschaft und
Szenariozeit aus. Erklärbarer Fortschritt und der genau einmal eintretende Abschluss werden in Sessionformat 18
persistiert; Format 17 migriert ohne erfundene Ergebnisse. Build, 1/1 WK8- und 67/67 Weltkartentests sind grün.
Als Nächstes folgt WK8-M4 „Gemeinsamer strategischer Zeitschritt“.

**Umsetzung 2026-11-27:** WK8-M4 „Gemeinsamer strategischer Zeitschritt“ ist abgeschlossen. Der atomare
Phasenlauf verarbeitet Zeit/Bewegung, Politik, Logistik, Einheitenwerte, Frontabschnitte, Gefechtskandidaten und
Siegbedingungen in fester Reihenfolge. Sessionformat 19 persistiert eine lückenlose siebenphasige Schritthistorie;
identischer Zustand und Seed ergeben bytegleiches JSON. Build, 1/1 WK8- und 67/67 Weltkartentests sind grün.
Als Nächstes folgt WK8-M5 „Strategische KI und Prioritäten“.

**Umsetzung 2026-11-27:** WK8-M5 „Strategische KI und Prioritäten“ ist abgeschlossen. KI-Akteure bewerten
erklärbar Zielfortschritt, eigene Versorgung, eigene Bereitschaft, Frontbedarf und Reserven. Verstärkung und
Halteauftrag laufen atomar über die bestehenden autorisierten Operationsgrenzen; unbekannte gegnerische
Detailwerte bleiben unberührt. Sessionformat 20 persistiert die Entscheidungshistorie, Format 19 migriert ohne
erfundene KI-Vergangenheit. Build, 1/1 WK8- und 67/67 Weltkartentests sind grün. Als Nächstes folgt WK8-M6
„Ereignisse, Verstärkungen und Mobilisierung“.

**Umsetzung 2026-11-27:** WK8-M6 „Ereignisse, Verstärkungen und Mobilisierung“ ist abgeschlossen. Sechs
datengetriebene Ereignisse mobilisieren und aktivieren die Reserven beider Seiten und erzeugen autorisierte
Produktionsaufträge. Die Anwendungshistorie ist append-only, stabil sortiert und idempotent. Sessionformat 21
migriert Format 20 ohne erfundene Ereignisse. Build und WK8-Vertragstest sind grün. Als Nächstes folgt WK8-M7
„Freies-Spiel-Oberfläche“.

**Umsetzung 2026-11-27:** WK8-M7 „Freies-Spiel-Oberfläche“ ist abgeschlossen. Der linke Arbeitsbereich zeigt
Lage, Zeitfortschritt, Ziele, nächstes Ereignis, Anwendungshistorie und Abschlussbericht aus demselben
Sessionzustand. Die bestehende Fensterordnung bleibt unverändert: Arbeitsfenster links, 27 reine Overlays rechts.
Build und 67/67 Weltkartentests sind grün. Als Nächstes folgt WK8-M8 „Regionaler End-to-End-Sandbox-Slice“.

**Umsetzung 2026-11-27:** WK8-M8 „Regionaler End-to-End-Sandbox-Slice“ ist abgeschlossen. Der Automationstest
durchläuft 30 strategische Tage einschließlich Mid-Campaign-Save/Load, sechs Ereignissen und Abschluss. Eine
anschließende Periodenbuchung begrenzt den Zustand auf 4,187 MiB und den Lauf auf 1.744,18 ms. Die vollständige
Regression deckt aggregierte, Taktik-KI- und Spieler-Gefechte ab; 67/67 Weltkartentests sind grün. **WK8 ist
abgeschlossen.**

**Konzept 2026-11-29:** Nach dem abgeschlossenen WK8 beginnt die Kampagnenphase mit **WK9 – Kampagnenvertrag
und persistenter Kampagnenlauf**. `docs/CONCEPT_WORLDMAP9.md` legt WK9-M1 bis WK9-M8 fest: versioniertes
Kampagnenpaket, atomarer Start, Kapitelübergänge, verlustfreie Zustandsübernahme, Entscheidungen und
Verzweigungen, Kampagnenwertung, Oberfläche und fiktiver End-to-End-Pilot. Reale Konfliktpakete bleiben bis zu
einer gesonderten Quellen- und Neutralitätsprüfung zurückgestellt. Als Nächstes folgt WK9-M1.

**Umsetzung 2026-11-29:** WK9-M1 „Kampagnenpaket und Sessionvertrag“ ist abgeschlossen. Ein versioniertes
textbasiertes Kampagnenpaket bindet WK2–WK8 und kennzeichnet den regionalen Piloten ausdrücklich als fiktiv.
Sessionformat 22 persistiert eine bewusste Kampagnenauswahl im Zustand `Configured`; Format 21 migriert ohne
erfundene Kampagne. Build, 1/1 WK9-Test und 68/68 Weltkarten-Tests sind grün. Als Nächstes folgt WK9-M2
„Kampagnenstart und Prolog“.

**Umsetzung 2026-11-29:** WK9-M2 „Kampagnenstart und Prolog“ ist abgeschlossen. Der Start verwendet den
validierten WK8-Ausgangszustand, aktiviert Prolog und erstes Kapitel atomar und rekonstruiert erklärende Texte aus
dem revisionsgebundenen Paket. Format 23 bewahrt konfigurierte Format-22-Auswahlen. Build, 2/2 WK9-Tests und
69/69 Weltkarten-Tests sind grün. Als Nächstes folgt WK9-M3 „Kapitel, Phasen und Übergänge“.

**Umsetzung 2026-12-01:** WK9-M3 „Kapitel, Phasen und Übergänge“ ist abgeschlossen. Drei datengetriebene Kapitel
besitzen Phasen, Zeiträume, Ziele, Bedingungen und erlaubte Folgekanten. Atomare Übergänge schreiben eine
append-only Historie und verhindern doppelten Eintritt. Format 24 migriert nur den bereits belegten M2-Ersteintritt.
Build, 3/3 WK9-Tests und 70/70 Weltkarten-Tests sind grün. Als Nächstes folgt WK9-M4
„Zustandsübernahme zwischen Kapiteln“.

**Umsetzung 2026-12-01:** WK9-M4 „Zustandsübernahme zwischen Kapiteln“ ist abgeschlossen. Jeder neue
Kapitelübergang vergleicht einen kanonischen Fingerabdruck des vollständigen Nicht-Kampagnenzustands und wird bei
jeder unerwarteten Weltzustandsänderung verworfen. Der Erhaltungsbeleg wird persistiert; Format 24 migriert ohne
erfundene historische Prüfung auf Format 25. Build, 4/4 WK9-Tests und 71/71 Weltkarten-Tests sind grün. Als
Nächstes folgt WK9-M5 „Entscheidungen und Verzweigungen“.

Die vollständige Vorgabe samt Einordnung des heutigen Standes steht in `docs/VISION_LONGTERM.md`. Die dortigen
Grundsätze (dauerhafte IDs über alle Ebenen, ein Zustand in mehreren Auflösungen, datengetrieben ohne Sonderwerte im
Kerncode, See/Luft außerhalb des Gefechtsraums aggregiert, gekennzeichnete Platzhalter) gelten **ab sofort** für
jede Änderung.
