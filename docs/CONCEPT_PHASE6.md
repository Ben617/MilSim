# CONCEPT_PHASE6.md – Konzept Phase 6: Logistik

Stand: 2026-10-13. **Entwurf nach den Vorgaben des Benutzers, wartet auf Freigabe** („ok“; offene Entscheidungen §9).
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

**Nicht in Phase 6 (Vorschlag, §9):** Sanität/Verwundetentransport, Gefangenentransport, Verpflegung – später; Fernsimulation entfernter Transporte als letzter Meilenstein oder später.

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
| **Werkstattwagen** | 1 t Ersatzteile | Reparatur ×3 schneller, **Abschleppen** eines bewegungsunfähigen Fahrzeugs (Geschwindigkeit begrenzt) |

| Trupp (Template) | Zusammensetzung | Aufgabe |
|---|---|---|
| **Logistiktrupp** | Truppführer, 2 Kraftfahrer (Infanterist-Werte); Transport-Lkw, Tank-Lkw | lädt im Depot, versorgt Verbände (Munition, Kraftstoff), kehrt zurück |
| **Instandsetzungstrupp** | Truppführer, 2 **Instandsetzer** (neue Spezialisierung, Fähigkeit `MilSim.Ability.Repair`); Werkstattwagen | repariert vor Ort, schleppt ab, holt Ersatzteile im Depot |

- Verbandsrolle `MilSim.OrgRole.Logistics` bzw. `…Maintenance`: gehen bei Doktrin-Aufträgen nicht mit vor (wie Steilfeuer in E-M9).

## 6. Abläufe

### 6.1 Versorgen im Feld

- **Ausgabe:** Ein Versorger (Transport-Lkw bzw. Tank-Lkw) hält bei einem Verband; Soldaten und Fahrzeuge im Umkreis (15 m) werden **über Zeit** aufgefüllt:
  - Soldaten: Magazine bis Sollbestand, Handgranaten, Zusatzwaffe (je Soldat einige Sekunden);
  - Fahrzeuge: Kraftstoff (l/s), Stationsmunition.
- Verbrauch aus dem Laderaum; ist er leer, endet die Ausgabe.
- **Weitergeben im Verband (optional, §9):** Soldaten mit viel Munition geben an Kameraden mit wenig ab (≤ 3 m, Zeit).

### 6.2 Nachschubaufträge

- **Bedarf je oberstem Verband** (1 Hz, gestaffelt): Munition < 40 % des Solls, Kraftstoff < 30 %, beschädigte Fahrzeuge.
- **Priorität:** im Gefecht vor Ruhe, Munition vor Kraftstoff, nah vor fern.
- **Zuteilung** an einen freien Logistik- bzw. Instandsetzungstrupp derselben Fraktion; Ablauf als **Auftragskette**: zum Depot → laden (fehlende Güter) → zum Verband fahren (vorhandene Fahrzeugbewegung) → ausgeben → zurück.
- **Automatik je Verband** schaltbar (Standard an, §9); manuell per Befehl.

### 6.3 Instandsetzung und Abschleppen

- **Reparatur:** beschädigter Bereich wird über Zeit wiederhergestellt, verbraucht Ersatzteile:
  - Besatzung allein: langsam, nur bis 50 % (Behelf), Antrieb nur, wenn nicht 0;
  - Instandsetzer am Fahrzeug: normal, bis 100 %;
  - mit Werkstattwagen bzw. im Depot: ×3.
- **Totalverlust** (zerstört): nicht reparierbar (Wrack) – Vorschlag §9.
- **Abschleppen:** Werkstattwagen koppelt ein bewegungsunfähiges Fahrzeug an und zieht es (z. B. zum Depot bzw. zum Instandsetzungstrupp); Insassen steigen vorher aus.

### 6.4 Befehle (Spieler)

| Befehl | Wer | Ziel |
|---|---|---|
| **Versorgen** | Logistiktrupp (bzw. Versorgungsfahrzeug) | eigener Verband (Rechtsklick) |
| **Laden / Entladen** | Transport-/Tank-Lkw | Depot (Rechtsklick), Güterauswahl im Panel (Standard: „auffüllen“) |
| **Auffüllen** | beliebiger Verband | Depot (Rechtsklick): hinfahren/-gehen und auffüllen |
| **Reparieren** | Instandsetzungstrupp bzw. Besatzung | eigenes Fahrzeug (Rechtsklick) |
| **Abschleppen** | Werkstattwagen | bewegungsunfähiges eigenes Fahrzeug, dann Zielort |

Alle über den normalen Befehlsweg (`FMilCommandRequest`), Rückmeldung im HUD wie bei der Feueranforderung.

### 6.5 KI

- KI-Verbände melden Bedarf wie der Spieler (Automatik immer an).
- Ohne Munition: Ausweichen bzw. Halten statt Angriff (vorhandener Zustand „Ausweichen“ um Munitionsmangel erweitern).

## 7. Anzeige

- **Panel:** Versorgungslage je Verband (Munition %, Kraftstoff %, beschädigte Fahrzeuge), Depotbestand, laufende Nachschubaufträge, Automatik ein/aus.
- **HUD:** Warnsymbole (Munition knapp, Kraftstoff knapp, Fahrzeug beschädigt) über dem Verband bzw. der Einheit (Platzhalter).
- **Minimap:** Depots, Versorgungsfahrzeuge, laufende Aufträge (Linie Depot → Verband).

## 8. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| P6-M0 Reserve | saubere Messung (erledigt 2026-10-13), Lastfall-Plan Supply | Lastfälle unverändert |
| P6-M1 Güter und Bestände | Güterarten (Data Assets), `FMilInventory`, Umrechner Soldat ↔ Güter, Fahrzeug-Laderaum | Core-Tests (Inventar, Gewicht/Volumen, Umrechnung) |
| P6-M2 Versorgungsdepot | Depotspeicher, `AMilDepotActor`, Ladebereich, Auffüllen von Soldaten/Fahrzeugen im Depot, Einnehmen, Anzeige | PIE: Gruppe ohne Munition füllt im Depot auf; Depot wechselt bei Einnahme |
| P6-M3 Nachschubfahrzeuge | Transport-Lkw, Tank-Lkw, Werkstattwagen (Platzhalter), Laden/Entladen, Ausgabe im Feld | PIE: Lkw lädt im Depot, versorgt eine Gruppe; Tank-Lkw betankt Jeeps |
| P6-M4 Logistiktrupp und Nachschubaufträge | Template, Bedarf, Priorität, Auftragskette, Automatik, Befehl „Versorgen“ | PIE: Zug im Gefecht wird automatisch versorgt |
| P6-M5 Instandsetzung | Instandsetzer, Instandsetzungstrupp, Reparatur (Behelf/Instandsetzer/Werkstatt), Befehl „Reparieren“ | PIE: Jeep mit zerstörtem Antrieb wird repariert und fährt wieder |
| P6-M6 Abschleppen | Kopplung, Ziehen, Abkoppeln | PIE: liegengebliebener Jeep wird zum Depot geschleppt |
| P6-M7 KI und Anzeige | KI-Bedarf, Ausweichen bei Munitionsmangel; Panel/HUD/Minimap | PIE: KI-Verband ohne Munition weicht aus und wird versorgt |
| P6-M8 Abschluss | Lastfall **Supply** (Nachschub im Gefecht, 5 000 Soldaten, Logistiktrupps je Kompanie), Übungskarte Logistik, Doku | Tag `phase-6` |

Fernsimulation entfernter Transporte (VISION 8) als **P6-M9** oder mit der großen Karte in Phase 7 (§9).

## 9. Offene Entscheidungen

1. **Sanität:** VISION nennt medizinische Versorgung in Phase 6. In diese Phase (eigener Meilenstein) oder später?
2. **Automatik:** Nachschub standardmäßig automatisch, Spieler kann je Verband abschalten und manuell befehlen?
3. **Weitergeben im Verband** (Soldaten tauschen Munition): ja oder nur über Fahrzeug/Depot?
4. **Reparatur:** Totalverlust bleibt Wrack (nicht reparierbar)? Behelfsreparatur durch die Besatzung bis 50 %?
5. **Abschleppen** in Phase 6 (P6-M6) oder später?
6. **Depot einnehmen** mit Bestand: ja?
7. **Fernsimulation:** P6-M9 oder Phase 7?
8. **Mengen** (Platzhalter): Lkw 5 t, Tank-Lkw 6 000 l, Werkstattwagen 1 t; Depot-Startbestand je Szenario – passt als Anfang?
9. **Budget:** Lastfall Supply ≤ 6 ms Mittel / ≤ 12 ms p99; übrige Lastfälle nicht schlechter.
10. **Reihenfolge mit den Pionieren:** Logistik zuerst (Phase 6), danach Kapitel „Pioniere und Feldbefestigung“ (`CONCEPT_ENGINEERING.md`) – oder Teile davon (Pionier-Fähigkeiten, Stellungen bauen) vorziehen?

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
