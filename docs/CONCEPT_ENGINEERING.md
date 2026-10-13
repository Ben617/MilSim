# CONCEPT_ENGINEERING.md – Konzept: Pioniere, Feldbefestigung und Sperren

Stand: 2026-10-13. **Abgeschlossen** (ENG-M1 … ENG-M7, Tag `engineering`, Ergebnis §9). Entscheidungen §8 (Benutzer 2026-10-13); Kapitel nach Phase 6.
Vorgaben des Benutzers (2026-10-13): **Fähigkeitsprofil der Pioniere**; erste **Gebäude, Gräben, normale Stellungen, Bunker** usw.; **Minen, Panzersperren, Stacheldraht, IEDs** usw. – jeweils als Konzept.

## 1. Ziel

Das Gelände wird **formbar**: Verteidiger graben sich ein und sperren, Angreifer räumen und sprengen. Pioniere sind die Spezialisten dafür. Alles bleibt datengetrieben und an die vorhandenen Systeme angebunden (Deckung, Wahrnehmung, Schaden, Navigation, Logistik).

## 2. Ausgangslage

- **Pionier** (E-M7): Infanterist mit Sprengladung (2), Fähigkeit `MilSim.Ability.Demolition`; Pioniertrupp (Führer + 3 Pioniere).
- **Deckung** (P4-M7): Deckungspunkte an statischen Hindernissen, Gefahrenkarte; Soldaten in Deckung erhalten weniger Treffer, Sprengwirkung prüft Sichtlinie.
- **Schaden:** Trefferzonen und Körperschutz, Sprengwirkung (`ApplyBlast`), Fahrzeugschaden je Waffenart, Totalverlust.
- **Navigation:** Navmesh mit zwei Agenten (Infanterie, Fahrzeug), Wasser per Area-Override, Freiraum-Cache.
- **Logistik** (Phase 6, geplant): Güter `Explosives`, `BuildMaterial`, Transport-Lkw.
- **Fehlt:** baubare/zerstörbare Bauwerke, Sperren, Minen, Bauaufträge.

## 3. Fähigkeitsprofil der Pioniere

| Fähigkeit | Tag (Vorschlag) | Inhalt | Werkzeug/Material |
|---|---|---|---|
| **Sprengen** | `Ability.Demolition` (vorhanden) | Sprengladung an Fahrzeuge (vorhanden), Bauwerke, Sperren, Brücken | Sprengmittel |
| **Feldbefestigung bauen** | `Ability.Fortify` | Schützenloch, Graben, Sandsackstellung, MG-/Fahrzeugstellung, Unterstand/Bunker schneller und größer als Infanterie | Baumaterial, Zeit |
| **Sperren anlegen** | `Ability.Obstacle` | Stacheldraht, Panzersperren (Höcker/Igel), Baumsperre | Baumaterial |
| **Minen verlegen** | `Ability.MineLaying` | Panzerminenfeld (später Schützenminen, §8), Markierung | Minen (Gut) |
| **Minen räumen / Gasse** | `Ability.MineClearing` | Minenfeld aufklären, Gasse räumen (Zeit), Markieren; schnell, aber gefährlich: Sprengen der Gasse | Räumgerät, Sprengmittel |
| **Sperren beseitigen** | `Ability.Breaching` | Draht schneiden/sprengen, Panzersperre sprengen | Sprengmittel |
| **Kampfmittel/IED aufklären und entschärfen** | `Ability.EOD` | IED in der Nähe mit Wahrscheinlichkeit erkennen, entschärfen bzw. kontrolliert sprengen | Zeit, Ausrüstung |
| **Bauwerke instand setzen** | `Ability.Fortify` | beschädigte Stellungen/Bunker reparieren | Baumaterial |
| *später:* Brücken/Übergänge, Wege, Pionierpanzer | – | Phase 7 (große Karte, Gewässer) | – |

- **Alle Soldaten** können einfache Stellungen anlegen (Schützenloch, behelfsmäßig, langsam); Pioniere bauen schneller, größere Bauwerke und Sperren, verlegen/räumen Minen.
- **Pioniertrupp** (vorhanden) erhält Fähigkeiten und Material; **Pionier-Lkw** (Transport-Lkw mit Baumaterial/Sprengmitteln/Minen) aus der Logistik.
- **Panel:** Abschnitt „Pionier“ mit Bauvorhaben (Auswahl → Platzieren mit Vorschau → Bauauftrag).

## 4. Bauwerke (Gebäude, Gräben, Stellungen, Bunker)

### 4.1 Modell

- **`UMilStructureDefinition`** (Data Asset je Typ): Grundfläche/Form, **Plätze** (Position, Blickrichtung, Schussfeld, Haltung, für Soldat bzw. Fahrzeug), **Schutz je Bedrohung** (Gewehr, Splitter/Spreng, Artillerie/Steilfeuer, Panzerabwehr), Sichtbarkeit (Tarnung), Lebenspunkte und Schadensstufen, Bauzeit und Material, wer bauen darf (Fähigkeit).
- **`FMilStructureStore`** im neuen `UMilEngineeringSubsystem`: Instanzen (Typ, Ort, Ausrichtung, Fraktion bzw. neutral, Zustand, Baufortschritt, belegte Plätze). Darstellung über Actors bzw. ISM (Platzhalter-Würfel), getrennt von der Simulation.
- **Anbindung:**
  - **Deckung:** Plätze werden zu Deckungspunkten mit dem Schutz der Definition; Soldaten auf einem Platz gelten als „in Stellung“.
  - **Schaden:** Treffer/Sprengwirkung auf Soldaten in Stellung werden nach Schutz gemindert (z. B. Graben: Splitter ×0,3, Steilfeuer ×0,5 außer Volltreffer); Sprengladung/Artillerie beschädigen das Bauwerk.
  - **Wahrnehmung:** Sichtbarkeit × Tarnfaktor des Bauwerks.
  - **Navigation:** feste Bauwerke sperren bzw. verteuern Navmesh-Flächen (dynamische Navmesh-Bereiche, nur betroffene Kacheln).

### 4.2 Erste Typen (Vorschlag)

| Typ | Plätze | Schutz (Kurz) | Bau | Bemerkung |
|---|---|---|---|---|
| **Schützenloch** | 1–2 Soldaten | gut gegen Gewehr/Splitter, mäßig gegen Steilfeuer | jeder, kurz | Grundstellung |
| **Schützengraben** (Abschnitt, verbindbar) | 4–6 je Abschnitt, bewegen im Graben | gut gegen Gewehr/Splitter, Steilfeuer mäßig | Pioniere schnell, Infanterie langsam | Linie, Zick-Zack |
| **Sandsackstellung** | 2–3 | gut gegen Gewehr, mäßig Splitter | Material | schnell auf festem Grund |
| **MG-Stellung** | MG + Hilfsschütze, Schussfeld | wie Sandsack, Tarnung | Material | bevorzugt vom MG-Trupp |
| **Fahrzeugstellung** (Deckungswall) | 1 Fahrzeug | Rumpf geschützt (Treffer auf Bewaffnung/Turm) | Pioniere | später für Panzer wichtig |
| **Unterstand / Bunker** | 4–8, Schießscharten | sehr gut gegen Gewehr/Splitter/Steilfeuer; verwundbar gegen Panzerabwehr/Sprengladung an Scharten | Pioniere, lange, viel Material | Szenario-Platzierung zuerst |
| **Beobachtungsposten** | 2 | gering, gute Tarnung, Sichtweite + | jeder | für Beobachter/Funker |
| **Gebäude** (Platzhalter) | Fenster-/Dachplätze, Innenraum als Zone | gut gegen Gewehr; Einsturz-Stufen gegen Artillerie/Sprengung | Szenario | Innenwege später (mehrstöckige Navigation Phase 7) |

### 4.3 Bauen

- **Bauauftrag:** Typ wählen → Vorschau platzieren (Rechtsklick, Drehen) → Baustelle entsteht; Soldaten mit Fähigkeit im Umkreis arbeiten (Fortschritt je Arbeiter und Sekunde), Material wird aus dem Verband/Fahrzeug/Depot verbraucht.
- **Teilfertig** bietet anteiligen Schutz (z. B. Graben ab 50 % nutzbar).
- **KI:** Verteidigen-Taktik baut Schützenlöcher, wenn Zeit ist (später).

## 5. Sperren und Kampfmittel

| Sperre | Wirkung auf Infanterie | Wirkung auf Fahrzeuge | Räumen/Überwinden | Modell |
|---|---|---|---|---|
| **Stacheldraht** (Rolle/Feld) | stark verlangsamt bzw. gesperrt (Navmesh-Kosten hoch); im Draht ungeschützt | Radfahrzeuge werden langsamer, Kettenfahrzeuge (später) walzen ihn nieder | Draht schneiden (Zeit, Pionier/Infanterie), sprengen, Fahrzeug durchfahren | Linie mit Navmesh-Bereich je Agent |
| **Panzersperre** (Höcker, Igel, Graben) | passierbar | gesperrt (Fahrzeug-Navmesh) | sprengen (Pionier, Zeit), Pionierpanzer später | Punkt/Linie, Fahrzeug-Agent gesperrt |
| **Baumsperre/Barrikade** | verlangsamt | gesperrt bzw. verlangsamt | sprengen, wegräumen (Zeit) | wie Panzersperre |
| **Panzerminenfeld** | ungefährlich (Auslösedruck) | Auslösung je Fahrzeug im Feld nach Dichte; Schaden Antrieb/Totalverlust je Fahrzeugklasse | aufklären, Gasse räumen, sprengen; Markierung | Fläche mit Dichte, Auslösewahrscheinlichkeit je Meter |
| **Schützenminenfeld** (später, §8 Nr. 4) | Auslösung je Soldat nach Dichte, Splitterwirkung | – | wie oben | wie oben |
| **IED** (Sprengfalle) | Auslösung durch Annäherung bzw. Fahrzeugkontakt bzw. Fernzündung | starke Sprengwirkung, Totalverlust leichter Fahrzeuge | aufklären (Wahrscheinlichkeit nach Abstand, Geschwindigkeit, Fähigkeit EOD), entschärfen, kontrolliert sprengen | Punkt, verdeckt, Auslöser-Typ |

- **Wissen je Fraktion:** Sperren und Minenfelder sind für den Leger bekannt; der Gegner kennt sie erst nach Aufklärung (Sicht bei offenen Sperren, Auslösung bzw. Aufklären bei Minen/IEDs). Bekannte Minenfelder meidet die Wegfindung der eigenen Seite (Navmesh-Kosten nur für die Fraktion, die sie kennt → Wegfindung je Fraktion: Kostenaufschlag statt Navmesh-Änderung, §6).
- **Markierung:** bekannte Minenfelder/IEDs werden angezeigt (Minimap, Gelände) – nur für die wissende Fraktion.
- **Verlegen/Anlegen:** Pioniere mit Material, Zeit je Meter bzw. Stück; Szenario-Platzierung (Actors) für vorbereitete Verteidigung.

## 6. Technik und Leistung

- **Navmesh:** Sperren/Bauwerke über dynamische Navmesh-Bereiche (NavModifier je Agent: gesperrt bzw. Kosten); nur betroffene Kacheln werden neu gebaut – beim Anlegen, nicht je Schritt. Bei vielen Änderungen gebündelt. **Fraktionsabhängiges Wissen** (Minen) nicht im Navmesh, sondern als Kostenaufschlag im eigenen Pfad-Nachbearbeiten bzw. Umweg-Wegpunkte (Navmesh ist für alle gleich).
- **Minenfelder/IEDs:** Prüfung nur für Einheiten im Raster nahe einem Feld (Raumraster), Auslösung reproduzierbar über den Zufall der Einheit.
- **Bauwerke:** wenige Objekte (Hunderte), Schutzwirkung nur bei Treffern/Explosionen; Plätze als Deckungspunkte im vorhandenen Deckungssystem.
- **Budget-Vorschlag:** keine Verschlechterung der Lastfälle; Lastfall **Fortified** (Verteidiger in Stellungen hinter Draht/Minen, Angreifer mit Pionieren) ≤ 6 / ≤ 12 ms.

## 7. Meilensteine (Vorschlag für das spätere Kapitel)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| ENG-M1 Bauwerksmodell | Definition, Speicher, Darstellung, Plätze als Deckung, Schutz bei Treffern/Explosionen; Szenario-Platzierung | PIE: Gruppe im Graben überlebt Mörserfeuer deutlich besser |
| ENG-M2 Bauen | Bauauftrag mit Vorschau, Baustelle, Fortschritt, Material; Schützenloch, Graben, Sandsack-/MG-Stellung | PIE: Pioniertrupp baut einen Graben, Infanterie ein Schützenloch |
| ENG-M3 Bunker und Gebäude | Bunker mit Scharten, Gebäude mit Fensterplätzen und Einsturzstufen; Zerstörung durch Sprengladung/Artillerie | PIE: Bunker hält Steilfeuer, fällt durch Sprengladung |
| ENG-M4 Sperren | Stacheldraht, Panzersperre, Barrikade (Navmesh-Bereiche je Agent), Überwinden/Beseitigen | PIE: Jeep umfährt Panzersperre bzw. ist gesperrt; Pionier sprengt sie |
| ENG-M5 Minen | Panzerminenfeld, Wissen je Fraktion, Auslösung, Aufklären/Gasse räumen, Markierung (Schützenminen später) | PIE: Fahrzeug fährt auf Minenfeld, Pioniere räumen eine Gasse |
| ENG-M6 IEDs | verdeckte Sprengfallen (Szenario/KI), Auslöser, Aufklären/Entschärfen (Legen durch den Spieler später) | PIE: IED zerstört Jeep; EOD-Pionier entschärft ein zweites |
| ENG-M7 KI und Abschluss | KI baut bei Verteidigung, räumt Sperren im Angriff, meidet bekannte Minen; Lastfall Fortified; Übungskarte; Doku | Tag `engineering` |

## 8. Entscheidungen (Benutzer, 2026-10-13)

1. **Zeitpunkt:** eigenes Kapitel nach Phase 6.
2.–3., 6.–7. **Fähigkeitsprofil, Bauwerke, Material aus der Logistik, Sperren als Navmesh-Änderung:** „vorerst passt das“ (wie in §3–§6 beschrieben; jeder Soldat baut einfache Schützenlöcher; Gebäude zunächst ohne begehbare Innenräume).
4. **Schützenminen:** auf später verschoben (Hinweis: durch das Ottawa-Übereinkommen in vielen Staaten geächtet).
5. **IEDs für den Spieler:** auf später verschoben (zunächst Szenario/KI).
8. **Budget:** Lastfall Fortified ≤ 6 / ≤ 12 ms – wie vorgeschlagen, bis auf Widerspruch.

## 9. Ergebnis (Abschluss ENG-M7, 2026-10-13)

| Meilenstein | Umsetzung | Tests |
|---|---|---|
| ENG-M1 Bauwerksmodell | `UMilStructureDefinition` (Grundriss, Plätze, Schutz je Bedrohung, Volltreffer, Tarnung, LP, Bauarbeit, Material, Fähigkeiten), `UMilEngineeringSubsystem` (Bauwerksspeicher, Soldat → Bauwerk alle 0,5 s über das Raumraster), Schutzfaktor bei Treffern und Explosionen im Kampfsystem, Plätze als hohe Deckungspunkte, `AMilStructureActor`; Fähigkeitsprofil Pionier (Fortify, Obstacle, MineLaying, MineClearing, Breaching, EOD) | Core `Engineering.Structure`, PIE `Trench` (Graben 44 % des Schadens im Freien) |
| ENG-M2 Bauen | `MilSim.Command.Build`: Baustelle, Arbeit je Soldat 1/s bzw. 2,5/s mit Fortify, Pflicht-Fähigkeiten, Material aus Laderaum/Depot, Darstellung wächst; Zeile „Bauen“ in der Befehlsleiste | PIE `Build` |
| ENG-M3 Bunker und Gebäude | Bauwerksschaden durch Explosionen je Bedrohung, Schadensstufe (halber Schutz), Zerstörung mit Einsturzschaden; Bunker hält Steilfeuer, fällt durch eine Sprengladung; Gebäude als Platzhalter | PIE `Bunker` |
| ENG-M4 Sperren | Stacheldraht (teure Navmesh-Fläche), Panzersperre und Barrikade (Navmesh nur für Fahrzeuge gesperrt, `UMilNavArea_VehicleBlocked`), Wirkung ab Fertigstellung, beseitigt durch Sprengung | PIE `TankTrap` |
| ENG-M5 Minen | Panzerminenfelder (Szenario), Auslösung nach Dichte beim Durchfahren, Wissen je Fraktion, Aufklären durch Pioniere, `MilSim.Command.ClearLane` (Gasse), Minimap | PIE `Minefield` |
| ENG-M6 IEDs | Sprengfallen (Druckplatte/Annäherung, Szenario), Erkennen mit Wahrscheinlichkeit (EOD vierfach), `MilSim.Command.Defuse` | PIE `IED` |
| ENG-M7 KI und Abschluss | Fahrzeugpfade umfahren bekannte Minenfelder; KI gräbt sich im Halten ein (Schützenloch), KI-Pioniere sprengen gegnerische Sperren in 60 m; Org-KI entscheidet nicht neu, während eine Sprengladung gelegt wird; Lastfall **Fortified**, Übungskarte `L_Engineering_Test` | PIE `EngineeringAI`, `EngineeringMap`, `MilSimPerf.Stress.Fortified_*` |

**Lastfall Fortified** (5 040 Soldaten, Seite 1 in Grabenabschnitten je Unterverband, Seite 0 greift nach Doktrin an): 3,52 / 5,08 ms ✓ (Ziel ≤ 6 / ≤ 12 ms); Assault im selben Lauf 4,13 / 6,44 ms.

**Grenzen:** Platzhalter-Darstellung (Würfel); Gebäude ohne begehbare Innenräume; keine Bauvorschau (Rechtsklick setzt die Baustelle sofort, Ausrichtung vom Schwerpunkt der Bauenden zum Ziel); Minen nur aus dem Szenario (Verlegen durch Pioniere und Schützenminen später, §8); IEDs nur Szenario/KI, keine Fernzündung; Stacheldraht verlangsamt nicht (nur Wegkosten); Umweg um Minenfelder über zwei Eckpunkte ohne erneute Navmesh-Suche; KI baut nur Schützenlöcher und sprengt nur Sperren in der Nähe.

**Sichttest:** Checkliste in `docs/EDITOR_SETUP.md` („Sichttest Pioniere“).

