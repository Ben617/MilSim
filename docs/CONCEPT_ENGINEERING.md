# CONCEPT_ENGINEERING.md – Konzept: Pioniere, Feldbefestigung und Sperren

Stand: 2026-10-13. **Konzeptentwurf** nach den Vorgaben des Benutzers, wartet auf Entscheidungen (§8). Zeitpunkt der Umsetzung offen (Vorschlag: eigenes Kapitel nach Phase 6, siehe `docs/CONCEPT_PHASE6.md` §9 Nr. 10).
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
| **Schützenminenfeld** (§8 Nr. 4) | Auslösung je Soldat nach Dichte, Splitterwirkung | – | wie oben | wie oben |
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
| ENG-M5 Minen | Panzerminenfeld (ggf. Schützenminen), Wissen je Fraktion, Auslösung, Aufklären/Gasse räumen, Markierung | PIE: Fahrzeug fährt auf Minenfeld, Pioniere räumen eine Gasse |
| ENG-M6 IEDs | verdeckte Sprengfallen, Auslöser, Aufklären/Entschärfen | PIE: IED zerstört Jeep; EOD-Pionier entschärft ein zweites |
| ENG-M7 KI und Abschluss | KI baut bei Verteidigung, räumt Sperren im Angriff, meidet bekannte Minen; Lastfall Fortified; Übungskarte; Doku | Tag `engineering` |

## 8. Offene Entscheidungen

1. **Zeitpunkt:** eigenes Kapitel nach Phase 6 (Vorschlag) oder Teile vorziehen (z. B. Bauwerke/Stellungen vor der Logistik)?
2. **Fähigkeitsprofil:** Liste §3 passend? Darf jeder Soldat einfache Schützenlöcher bauen?
3. **Bauwerke:** erste Typen §4.2 passend? Gebäude zunächst nur mit Fenster-/Dachplätzen (ohne begehbare Innenräume)?
4. **Schützenminen:** aufnehmen (verbreitetes Spielelement) oder nur Panzerminen? (Hinweis: Schützenminen sind durch das Ottawa-Übereinkommen in vielen Staaten geächtet – für eine Simulation trotzdem denkbar.)
5. **IEDs:** auch für den Spieler legbar oder nur für Szenario/KI?
6. **Material:** Bauen und Verlegen verbrauchen Güter aus der Logistik (`BuildMaterial`, `Explosives`, Minen) – ja?
7. **Navigation:** Sperren als echte Navmesh-Änderung (dynamisch, kostet beim Anlegen) – einverstanden?
8. **Budget:** Lastfall Fortified ≤ 6 / ≤ 12 ms?
