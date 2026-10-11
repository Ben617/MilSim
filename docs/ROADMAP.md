# ROADMAP.md – Grobplanung der Phasen 3–7

Stand: Ende Phase 2 (2026-10-11). **Grobplanung, keine Freigabe.** Jede Phase beginnt mit Bestandsaufnahme, Detailplan und Freigabe durch den Benutzer (`CLAUDE.md`). Reihenfolge laut `docs/VISION.md`, Abschnitt 10.

Leitlinien für alle Phasen: Kern in C++ und rein testbar in `MilSimCore`; jede Weltänderung über das Befehlssystem; feste Simulationsschritte; Daten über Data Assets und Gameplay Tags; je Meilenstein Build, Unit-Tests und mindestens ein PIE-Ende-zu-Ende-Test.

---

## Phase 3 – Skalierung

**Ziel:** mehrere Tausend gleichzeitig simulierte Soldaten mit messbaren Budgets; stufenweise Simulations- und Darstellungsqualität.

**Vorschlag Budgets (zu bestätigen):** 5 000 Soldaten, Simulation 20 Hz ≤ 4 ms/Schritt auf dem Entwicklungsrechner, 60 FPS in der Sandbox, Darstellung ≤ 3 ms Spielthread.

| Meilenstein | Inhalt | Nachweis |
|---|---|---|
| P3-M1 Messgrundlage | Belastungsszenario (Spawner für N Verbände, z. B. 500/1 000/2 500/5 000), Zeitmessung je Subsystem (`SCOPE_CYCLE_COUNTER`, Unreal Insights, eigene Statistik im Panel), Ausgangsmessung der jetzigen Architektur | Bericht mit Messwerten, automatisierter Lasttest (headless) |
| P3-M2 Mass-Prototyp | Mass Entity (Engine-Modul `MassEntity`, Plugin `MassGameplay`) einbinden; Fragmente aus `MilUnitData`/`MilCombatData`/`MilPosture`; `FMilUnitId` ↔ `FMassEntityHandle`-Zuordnung bleibt stabile Spiel-ID; zunächst Bewegung (`Movement::Step`) als Mass-Prozessor | gleiche Testergebnisse wie vorher (Integrationstests grün), Vergleichsmessung |
| P3-M3 Darstellungs-LOD | Mass Representation: Actor nah, ISM (Instanced Static Mesh) mittel/fern, nichts sehr fern; Wechsel ohne Zustandsverlust | Lasttest mit Kamerafahrt, keine sichtbaren Sprünge |
| P3-M4 Simulations-LOD | Aktualisierungsrate nach Entfernung/Bedeutung (z. B. 20/5/1 Hz), Folgeschritt/Navmesh-Prüfung/Zielsuche seltener für ferne Einheiten | deterministische Übergänge (Test), Messung |
| P3-M5 Aggregierte Verbände | sehr ferne Verbände als ein Datensatz (Position, Stärke, Bewegung, Kampfwert) statt Einzelsoldaten; Ent-/Aggregation verlustfrei für wichtige Zustände | Test: aggregieren → bewegen → disaggregieren ergibt konsistenten Zustand |
| P3-M6 Kampf und Navigation skalieren | Raster-Traversierung (DDA) für Schüsse, Sichtlinien-Budget je LOD, ggf. asynchrone Traces; Pfade je Verband teilen; Folger-Navmesh-Prüfung gebündelt | Messung vor/nach |
| P3-M7 Abschluss | Budgets dokumentiert, Lasttests in der Testsuite, Profiling-Leitfaden | Tag `phase-3` |

**Risiken:** Mass-API ändert sich zwischen Versionen (immer im Engine-Quelltext 5.7 prüfen); Determinismus bei Mass-Prozessor-Parallelisierung; Navmesh-Abfragen als Flaschenhals; Darstellungswechsel sichtbar.
**Offene Entscheidungen:** Mass vollständig vs. eigenes SoA + ISM (Messung in P3-M1/M2 entscheidet); Zielbudgets; ob StateTree hier schon eingeführt wird.

## Phase 4 – Organisation und Taktik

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
**Offene Entscheidungen:** StateTree ja/nein; Umfang Moralmodell; automatisches Aufstehen beim Bewegen.

## Phase 5 – Fahrzeuge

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

## Phase 6 – Logistik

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

**Multiplayer** ist in keiner Phase vorgesehen; Vorbereitung und offene Arbeiten in `docs/MULTIPLAYER.md`.
