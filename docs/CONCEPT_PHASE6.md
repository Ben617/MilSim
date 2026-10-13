# CONCEPT_PHASE6.md – Konzept Phase 6: Logistik

Stand: 2026-10-13. **Abgeschlossen** (P6-M1 … P6-M7, Tag `phase-6`, Ergebnis §12). Entscheidungen §9 (Benutzer 2026-10-13).
Vorgaben des Benutzers (2026-10-13): Logistik für **Munition und Kraftstoff**, **Instandsetzung von Fahrzeugen**, **Nachschubfahrzeuge**; **Logistiktrupp** und **Instandsetzungstrupp** mit passenden Fahrzeugen; erste Idee eines **Versorgungsdepots**. Pioniere, Feldbefestigungen und Sperren: eigenes Konzept `docs/CONCEPT_ENGINEERING.md`.
Grundlage: `docs/VISION.md` Abschnitt 8, Grobplanung `docs/ROADMAP.md`, vorhandene Bestände aus Phase 2–5 und dem Ausrüstungskapitel.

## 1. Ziel

Güter sind **real und mengenmäßig begrenzt**: Sie liegen im Depot, werden auf Fahrzeuge geladen, zu den Verbänden gefahren, ausgegeben und verbraucht. Wer nicht versorgt wird, merkt es im Gefecht – leere Magazine, liegengebliebene Fahrzeuge, ausgefallene Waffen.

| Baustein | Kurzbeschreibung |
|---|---|
| **Güter** | Munition je Sorte, Kraftstoff, Ersatzteile (später Baumaterial und Sprengmittel für Pioniere, Sanitätsmaterial) als Daten mit Einheit, Gewicht, Volumen |
| **Bestände** | Soldaten (Magazine, Handgranaten, Zusatzwaffe – wie bisher), Fahrzeuge (Kraftstoff, Stationsmunition, **Laderaum**), **Depots** |
| **Versorgungsdepot** | Ort mit Lager (Bestand, Kapazität, Ladebereich); Fahrzeuge laden dort, Soldaten im Ladebereich füllen auf; einnehmbar |
| **Nachschubfahrzeuge** | Transport-Lkw (Munition, Ersatzteile), Tank-Lkw (Kraftstoff), Werkstattwagen (Instandsetzung, Abschleppen) – Platzhalter |
| **Logistiktrupp** | Truppführer + 2 Kraftfahrer mit Transport-Lkw und Tank-Lkw: lädt im Depot, versorgt Verbände, kehrt zurück |
| **Instandsetzungstrupp** | Truppführer + 2 Instandsetzer mit Werkstattwagen: repariert beschädigte Fahrzeuge vor Ort, schleppt bewegungsunfähige ab |
| **Nachschub** | Verbände melden Bedarf (unter Schwelle); Nachschubaufträge mit Priorität, automatisch oder per Befehl |

**Nicht in Phase 6 (Entscheidung §9):** Sanität/Verwundetentransport, Gefangenentransport, Verpflegung, **automatischer Nachschub**, **Abschleppen** – später; Fernsimulation entfernter Transporte mit der großen Karte in **Phase 7**.

## 2. Ausgangslage

- **Soldaten:** Magazine je Waffe (`FMilUnitWeaponState`), Handgranaten (`FMilUnitCombat::Grenades`), Zusatzwaffe mit Bestand (`FMilUnitSecondary::Ammo`).
- **Fahrzeuge:** Kraftstoff mit Verbrauch nach Strecke, Leerlauf und Untergrund; Stationsmunition je Sorte; Schadensbereiche (Antrieb, Bewaffnung, Rumpf, Besatzungsraum, Tank) mit Wirkung; Totalverlust; **Laderaum-Platzhalter** (`FMilVehicleCargoParams`, `FMilVehicleRuntime::CargoKg`).
- **Befehle und Aufträge:** Auftragsmodell mit Status, Befehlsketten, Taktiken, Sitz-/Besatzungslogik, Fahrzeugbewegung mit Wegfindung, KI über den Befehlsweg.
- **Fehlt:** Güterarten als Daten, Inventar, Depots, Laden/Ausgeben, Bedarf, Reparatur, Abschleppen.

## 3. Güter und Bestände

- **`UMilSupplyDefinition`** (Data Asset je Güterart, Tag `MilSim.Supply.*`): Anzeigename, Einheit (Schuss, Liter, Stück, Kiste), Gewicht und Volumen je Einheit, **Zuordnung** zu Munitionsarten (`MilSim.Ammo.*`) bzw. Zusatzwaffen.
- **Güterarten (Vorschlag):**

| Tag | Inhalt | Verbraucher |
|---|---|---|
| `MilSim.Supply.Ammo.Rifle` | Gewehr- und MG-Munition (Platzhalter: eine Sorte) | Soldaten (Magazine) |
| `MilSim.Supply.Ammo.VehicleMG` | Fahrzeug-MG | Waffenstationen |
| `MilSim.Supply.Ammo.Grenade` | Handgranaten | Soldaten |
| `MilSim.Supply.Ammo.AntiTank` | Panzerfaust | Zusatzwaffe |
| `MilSim.Supply.Ammo.Launcher` | 40-mm-Granaten | Zusatzwaffe |
| `MilSim.Supply.Ammo.Mortar` | Mörsergranaten | Mörser |
| `MilSim.Supply.Ammo.Artillery` | Geschützmunition | Feldgeschütz |
| `MilSim.Supply.Fuel` | Kraftstoff (Liter) | Fahrzeuge |
| `MilSim.Supply.SpareParts` | Ersatzteile (Stück) | Instandsetzung |
| `MilSim.Supply.Explosives`, `…BuildMaterial` | Sprengmittel, Baumaterial | Pioniere (`CONCEPT_ENGINEERING.md`) |

- **`FMilInventory`**: kleine Liste (Güterart → Menge) mit Gewicht/Volumen-Summe; für Fahrzeug-Laderaum und Depots.
- **Soldaten** behalten ihre Felder; ein **Umrechner** übersetzt Bedarf und Auffüllen in Güter (z. B. 1 Magazin = 30 Schuss `Ammo.Rifle`). Keine doppelte Datenhaltung.
- **Fahrzeuge:** Laderaum als Fragment `FMilVehicleCargo` im Fahrzeugspeicher (Inventar, Kapazität kg/m³ aus der Definition).

## 4. Versorgungsdepot (erste Idee)

- **`AMilDepotActor`** im Szenario (Platzhalter: Kistenstapel, Zelt, Zaun): Fraktion, Startbestand (Liste), Kapazität, **Ladebereich** (Radius, Standard 30 m), Name.
- **Simulationsdaten** im Depotspeicher (`FMilDepotStore` im neuen `UMilLogisticsSubsystem`); der Actor ist nur Anker und Darstellung.
- **Funktionen:**
  - Fahrzeuge im Ladebereich **laden** (Befehl bzw. Nachschubauftrag), mit Ladezeit je Tonne;
  - Soldaten im Ladebereich **füllen auf** (Magazine, Handgranaten, Zusatzwaffe) mit Zeit je Soldat;
  - Fahrzeuge im Ladebereich **tanken** und erhalten **Stationsmunition**;
  - Instandsetzung im Depot schneller (Werkstatt).
- **Einnehmen:** Gegner im Ladebereich, keine handlungsfähigen Verteidiger → Depot wechselt die Fraktion samt Bestand (Meldung). Zerstören/Sprengen später (Pioniere).
- **Anzeige:** Minimap-Symbol, Panel-Abschnitt „Depot“ (Bestand je Gut, Ladebereich), Beschriftung im Spiel.
- **Später:** vorgeschobene Depots, die vom Logistiktrupp selbst angelegt werden (Fahrzeug entlädt → neues Feldlager).

## 5. Nachschubfahrzeuge und Trupps

| Fahrzeug (Platzhalter) | Laderaum | Besonderheit |
|---|---|---|
| **Transport-Lkw** | 5 t / 20 m³ | Munition, Ersatzteile, Baumaterial; 2 Sitze vorn, Ladefläche |
| **Tank-Lkw** | 6 000 l Kraftstoff | gibt Kraftstoff an Fahrzeuge ab (z. B. 20 l/s) |
| **Werkstattwagen** | 1 t Ersatzteile | Reparatur ×3 schneller (Abschleppen später) |

| Trupp (Template) | Zusammensetzung | Aufgabe |
|---|---|---|
| **Logistiktrupp** | Truppführer, 2 Kraftfahrer (Infanterist-Werte); Transport-Lkw, Tank-Lkw | lädt im Depot, versorgt Verbände (Munition, Kraftstoff), kehrt zurück |
| **Instandsetzungstrupp** | Truppführer, 2 **Instandsetzer** (neue Spezialisierung, Fähigkeit `MilSim.Ability.Repair`); Werkstattwagen | repariert vor Ort, holt Ersatzteile im Depot |

- Verbandsrolle `MilSim.OrgRole.Logistics` bzw. `…Maintenance`: gehen bei Doktrin-Aufträgen nicht mit vor (wie Steilfeuer in E-M9).

## 6. Abläufe

### 6.1 Versorgen im Feld

- **Ausgabe:** Ein Versorger (Transport-Lkw bzw. Tank-Lkw) hält bei einem Verband; Soldaten und Fahrzeuge im Umkreis (15 m) werden **über Zeit** aufgefüllt:
  - Soldaten: Magazine bis Sollbestand, Handgranaten, Zusatzwaffe (je Soldat einige Sekunden);
  - Fahrzeuge: Kraftstoff (l/s), Stationsmunition.
- Verbrauch aus dem Laderaum; ist er leer, endet die Ausgabe.
- **Weitergeben im Verband** (Entscheidung: ja): Soldaten mit viel Munition geben an Kameraden mit wenig ab (≤ 3 m, Zeit) – automatisch innerhalb der Gruppe, sobald jemand unter dem Schwellwert liegt.

### 6.2 Nachschubaufträge

- **Bedarf je oberstem Verband** (1 Hz, gestaffelt): Munition < 40 % des Solls, Kraftstoff < 30 %, beschädigte Fahrzeuge.
- **Priorität:** im Gefecht vor Ruhe, Munition vor Kraftstoff, nah vor fern.
- **Ablauf als Auftragskette** für einen Logistik- bzw. Instandsetzungstrupp: zum Depot → laden (fehlende Güter) → zum Verband fahren (vorhandene Fahrzeugbewegung) → ausgeben → zurück.
- **Vorerst manuell** (Entscheidung §9): Der Spieler befiehlt „Versorgen“; der Bedarf wird angezeigt (Panel, HUD-Warnung), aber nicht selbst abgearbeitet. Automatische Zuteilung später.

### 6.3 Instandsetzung und Abschleppen

- **Reparatur:** beschädigter Bereich wird über Zeit wiederhergestellt, verbraucht Ersatzteile:
  - Besatzung allein: langsam, nur bis **25 %** (Behelf, Entscheidung §9), auch ein zerstörter Antrieb (0 %) wird so wieder fahrbereit;
  - Instandsetzer am Fahrzeug: normal, bis 100 %;
  - mit Werkstattwagen bzw. im Depot: ×3.
- **Totalverlust** (zerstört): nicht reparierbar (Wrack).
- **Abschleppen:** später (Entscheidung §9).

### 6.4 Befehle (Spieler)

| Befehl | Wer | Ziel |
|---|---|---|
| **Versorgen** | Logistiktrupp (bzw. Versorgungsfahrzeug) | eigener Verband (Rechtsklick) |
| **Laden / Entladen** | Transport-/Tank-Lkw | Depot (Rechtsklick), Güterauswahl im Panel (Standard: „auffüllen“) |
| **Auffüllen** | beliebiger Verband | Depot (Rechtsklick): hinfahren/-gehen und auffüllen |
| **Reparieren** | Instandsetzungstrupp bzw. Besatzung | eigenes Fahrzeug (Rechtsklick) |

Alle über den normalen Befehlsweg (`FMilCommandRequest`), Rückmeldung im HUD wie bei der Feueranforderung.

### 6.5 KI

- KI-Verbände: Die KI befiehlt „Versorgen“ für ihre Verbände selbst (über den Befehlsweg), da es noch keine Automatik gibt.
- Ohne Munition: Ausweichen bzw. Halten statt Angriff (vorhandener Zustand „Ausweichen“ um Munitionsmangel erweitern).

## 7. Anzeige

- **Panel:** Versorgungslage je Verband (Munition %, Kraftstoff %, beschädigte Fahrzeuge), Depotbestand, laufende Nachschubaufträge.
- **HUD:** Warnsymbole (Munition knapp, Kraftstoff knapp, Fahrzeug beschädigt) über dem Verband bzw. der Einheit (Platzhalter).
- **Minimap:** Depots, Versorgungsfahrzeuge, laufende Aufträge (Linie Depot → Verband).

## 8. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| P6-M0 Reserve | saubere Messung (erledigt 2026-10-13), Lastfall-Plan Supply | Lastfälle unverändert |
| P6-M1 Güter und Bestände | Güterarten (Data Assets), `FMilInventory`, Umrechner Soldat ↔ Güter, Fahrzeug-Laderaum | Core-Tests (Inventar, Gewicht/Volumen, Umrechnung) |
| P6-M2 Versorgungsdepot | Depotspeicher, `AMilDepotActor`, Ladebereich, Auffüllen von Soldaten/Fahrzeugen im Depot, Einnehmen, Anzeige | PIE: Gruppe ohne Munition füllt im Depot auf; Depot wechselt bei Einnahme |
| P6-M3 Nachschubfahrzeuge | Transport-Lkw, Tank-Lkw, Werkstattwagen (Platzhalter), Laden/Entladen, Ausgabe im Feld | PIE: Lkw lädt im Depot, versorgt eine Gruppe; Tank-Lkw betankt Jeeps |
| P6-M4 Logistiktrupp und Versorgen | Template, Bedarf je Verband (Anzeige), Befehl „Versorgen“ als Auftragskette (Depot → laden → Verband → ausgeben → zurück), Weitergeben im Verband | PIE: Logistiktrupp versorgt auf Befehl einen Zug im Gefecht; Soldaten tauschen Munition |
| P6-M5 Instandsetzung | Instandsetzer, Instandsetzungstrupp, Reparatur (Behelf bis 25 % / Instandsetzer / Werkstatt ×3), Befehl „Reparieren“ | PIE: Jeep mit zerstörtem Antrieb wird repariert und fährt wieder |
| P6-M6 KI und Anzeige | KI befiehlt Versorgen/Reparieren, Ausweichen bei Munitionsmangel; Panel/HUD/Minimap | PIE: KI-Verband ohne Munition weicht aus und wird versorgt |
| P6-M7 Abschluss | Lastfall **Supply** (Versorgen im Gefecht, 5 000 Soldaten, Logistiktrupps je Kompanie), Übungskarte Logistik, Doku | Tag `phase-6` |

Später: automatischer Nachschub, Abschleppen, Sanität; Fernsimulation mit der großen Karte (Phase 7).

## 9. Entscheidungen (Benutzer, 2026-10-13)

1. **Sanität:** später (nicht in Phase 6).
2. **Automatik:** erstmal **manuell** (Befehl „Versorgen“); automatischer Nachschub später.
3. **Weitergeben im Verband:** ja.
4. **Reparatur:** Behelfsreparatur durch die Besatzung bis **25 %**; Totalverlust bleibt Wrack (Vorschlag, nicht widersprochen).
5. **Abschleppen:** später.
6. **Depot einnehmen** mit Bestand: ja.
7. **Fernsimulation:** Phase 7.
8. **Mengen:** Lkw 5 t, Tank-Lkw 6 000 l, Werkstattwagen 1 t – ja.
9. **Budget:** wie vorgeschlagen (Lastfall Supply ≤ 6 / ≤ 12 ms, übrige nicht schlechter) – nicht ausdrücklich beantwortet, gilt bis auf Widerspruch.
10. **Reihenfolge:** erst Logistik (Phase 6), dann Kapitel Pioniere und Feldbefestigung.

## 10. Teststrategie und Leistung

- Core-Tests: Inventar, Umrechnung, Bedarf/Priorität, Reparaturzeiten, Kopplung.
- Je Meilenstein ein PIE-Test; Reproduzierbarkeitstest um Bestände und Transporte erweitern.
- Ohne Depots und Logistiktrupps verhält sich alles wie bisher (bestehende Tests grün).
- Leistung: Bestände ändern sich nur bei Ereignissen; Bedarfsprüfung 1 Hz gestaffelt; Ausgabe nur für Versorger in Ausgabe; Lastfall Supply ab P6-M4.

## 11. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Bedienung wird kompliziert | Automatik je Verband (Standard an), klare Panel-Übersicht, Rechtsklick-Befehle |
| Doppelte Datenhaltung Soldat ↔ Güter | Umrechner statt zweitem Speicher |
| Viele Versorgungsfahrten kosten Leistung | gestaffelte Prüfung, Lastfall früh, Fernsimulation |
| Balance (zu viel/zu wenig Nachschub) | Mengen und Zeiten als Daten, Szenario-Startbestände |

## 12. Ergebnis (Abschluss P6-M7, 2026-10-13)

| Meilenstein | Umsetzung | Tests |
|---|---|---|
| P6-M1 Güter | `UMilSupplyDefinition` (11 Güterarten `MilSim.Supply.*`, Gewicht/Volumen, Zuordnung Munitionsart bzw. Waffenkategorie), `FMilInventory`, `FMilSupplyCatalog` (`MaxAddable`), `MilSim::Supply` (Bedarf je Soldat, Magazine auffüllen); Laderaum `FMilVehicleCargoParams` (kg, m³, zulässige Güter, Sollbeladung = Startladung), `FMilVehicleRuntime::Cargo` | Core `MilSim.Core.Logistics.Supply` |
| P6-M2 Depot | `UMilLogisticsSubsystem` (0,5-s-Takt), `FMilDepotState`, `AMilDepotActor`; Auffüllen im Ladebereich (Soldaten je Durchgang 60 Patronen, 1 Handgranate, 1 Zusatzmunition; Fahrzeuge 20 l/s, Stationsmunition), Einnehmen samt Bestand, Minimap, Panel | PIE `Depot` |
| P6-M3 Nachschubfahrzeuge | Transport-Lkw (5 t/20 m³), Tank-Lkw (6 000 l), Werkstattwagen (1 t Ersatzteile); `MilSim.Command.Load/Unload` (100 kg/s); Ausgabe im Feld durch stehende Versorger (15 m) | PIE `SupplyVehicles` |
| P6-M4 Logistiktrupp | Templates Logistik-/Instandsetzungstrupp; `MilSim.Command.Resupply` als Ablauf (Aufsitzen → Depot/Laden → Verband → Ausgabe 40 m mit Nachrücken → Rückkehr); Versorgungslage je Verband (Bedarf < 40 % Munition bzw. < 30 % Kraftstoff); Weitergeben im Verband | PIE `Resupply` |
| P6-M5 Instandsetzung | `MilSim.Command.Repair`: Behelf bis 25 % (1 HP/s je Soldat), Instandsetzer bis 100 % (1,5 HP/s, 1 Ersatzteil je 50 HP), Werkstattwagen/Depot ×3, Wrack nicht reparierbar | PIE `Repair` |
| P6-M6 KI und Anzeige | Org-KI: Ausweichen bei Munitionsmangel (< 15 %) im Gefecht, kein Angriff; Logistik-KI (5 s) befiehlt Versorgen/Instandsetzen für KI-Seiten; HUD-Warnung, Minimap-Linie, Baum zeigt Versorgungslage | Core `OrgAI.LowAmmo`, PIE `AILogistics` |
| P6-M7 Abschluss | Lastfall **Supply**, Übungskarte `L_Logistics_Test`, Doku | `MilSimPerf.Stress.Supply_*`, PIE `LogisticsMap` |

**Lastfall Supply** (5 040 Soldaten, 46 Logistiktrupps, 2 Depots): 6,64 / 10,40 ms (Ziel ≤ 6 / ≤ 12 ms). Das Mittel liegt über dem Ziel, aber nur ~0,4 ms über Fight im selben Lauf (6,22 ms): die Logistik selbst (Auffüllen über das Raumraster, Versorgungsabläufe, 92 Nachschubfahrzeuge) kostet wenig; der Grund ist der seit dem Kapitel Korrekturen höhere Fight-Grundwert. **Dem Benutzer vorgelegt.**

**Grenzen:** Raten und Mengen sind Platzhalter; Versorger kennen keine Gefahr (fahren auch ins Gefecht); kein Abschleppen, keine Sanität, kein automatischer Nachschub für die Spielerseite (Entscheidung §9); Werkstattwagen = Fahrzeug mit Laderaum nur für Ersatzteile; Verfügbarkeit „Instandsetzen“ immer, wenn Soldaten gewählt sind (das Ziel prüft erst der Befehl); Kolonnen der Versorger halten mit Abstand (Ankunft gilt, sobald ein Versorger am Ziel steht).

**Sichttest:** Checkliste in `docs/EDITOR_SETUP.md` („Sichttest Logistik“).

