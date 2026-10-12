# CONCEPT_PHASE6.md – Konzept Phase 6: Logistik

Stand: 2026-10-12. **Entwurf, wartet auf Ideen und Freigabe** („ok“; offene Entscheidungen §8). Grundlage: `docs/VISION.md` Abschnitt 8 (Logistik), Grobplanung in `docs/ROADMAP.md`, vorhandene Bestände aus Phase 2–5 und den Kapiteln Taktik sowie Nahkampf und Erfahrung.

## 1. Ziel

**Versorgungsketten mit realen, mengenmäßig begrenzten Gütern** (VISION 8). Güter werden gelagert, transportiert, ausgegeben und verbraucht. Fehlt etwas, merkt man es im Gefecht:
- keine Munition;
- liegengebliebene Fahrzeuge;
- unversorgte Verwundete.

| Baustein | Kurzbeschreibung (Vorschlag) |
|---|---|
| **Güter** | Güterarten als Daten: <br>• Munition je Sorte (Gewehr, MG, Handgranaten, später weitere); <br>• Kraftstoff; <br>• Ersatzteile; <br>• Sanitätsmaterial; <br>• Verpflegung (vorerst nur Platzhalter, §8 Nr. 3). <br>Jede Güterart hat Einheit, Gewicht und Volumen. |
| **Bestände** | An Soldaten (Magazine, Handgranaten), Fahrzeugen (Kraftstoff, Munition der Waffenstationen, **Laderaum**) und **Depots**, also Orten mit Lager |
| **Depots** | Zentrale und vorgeschobene Depots als Szenario-Actors mit Startbestand und Kapazität. Sie lassen sich einnehmen (§8 Nr. 5). |
| **Transport** | Fahrzeuge laden im Depot und fahren zu Verbänden bzw. vorgeschobenen Depots. Be- und Entladen kosten Zeit, der Laderaum ist begrenzt. Transportaufträge laufen über den normalen Befehlsweg. |
| **Nachschub** | Verbände melden Bedarf (Munition, Kraftstoff unter Schwelle). Daraus werden Nachschubaufträge mit **Prioritäten**. Innerhalb des Verbandes wird automatisch verteilt: Soldaten geben Munition weiter, Fahrzeuge tanken aus dem Versorger. |
| **Instandsetzung** | Beschädigte Bereiche (Antrieb, Bewaffnung …) werden mit Ersatzteilen und Zeit repariert, vor Ort oder im Depot. Liegengebliebene Fahrzeuge werden geborgen. |
| **Sanität** | Verwundete und kampfunfähige Soldaten werden versorgt (Sanitäter, Sanitätsmaterial) und abtransportiert. Gefangene können zum Depot gebracht werden (Fortsetzung von N-M6). |
| **Fernsimulation** | Weit entfernte Transporte werden aggregiert gerechnet: Position, Zeit, Kapazität, Verluste. Unterbrechungen entstehen durch Gegner an der Route. |

## 2. Ausgangslage

- **Soldaten:**
  - Munition je Magazin (`FMilUnitWeaponState`: Magazine, Nachladen, Bestand) und Handgranaten (`FMilUnitCombat::Grenades`).
  - Zustände gesund, verwundet, kampfunfähig, gefallen, gefangen.
- **Fahrzeuge:**
  - Kraftstoff mit Verbrauch nach Strecke und Untergrund;
  - Munition je Sorte an den Waffenstationen;
  - Schadensbereiche (Antrieb, Bewaffnung, Rumpf, Besatzungsraum, Tank);
  - **Laderaum-Platzhalter** (`FMilVehicleCargoParams`).
- **Aufträge:**
  - Auftragsmodell mit Status, Abbruch bei Munition unter einer Grenze (P4-M1), Befehlsketten, Taktiken;
  - Fahrzeuge fahren in Formation;
  - Besatzung steigt ein und aus.
- **Bedarf und Kampfkraft:** Einsatzbereitschaft aus Stärke, Munition und Moral (P4-M6); aggregierte Verbände (P3-M5).
- **Noch nicht vorhanden:** Güterarten als Daten, Depots, Laden, Weitergeben, Reparatur, Versorgung von Verwundeten.

## 3. Architektur (Vorschlag)

### 3.1 Güter und Bestände

- **`UMilSupplyDefinition`** (Data Asset je Güterart): Tag `MilSim.Supply.*`, Einheit (Schuss, Liter, Stück), Gewicht und Volumen je Einheit, Kompatibilität (Munition ↔ Waffe).
- **`FMilInventory`** als einfache Liste (Güterart → Menge) für Fahrzeug-Laderaum und Depots.
- **Soldaten** behalten ihre bisherigen Felder (Magazine, Handgranaten). Ein Umrechner liest und schreibt sie als Güter, damit nichts doppelt gespeichert wird.
- **Speicher:**
  - Depots: eigener kleiner Speicher (`FMilDepotStore`, wenige Objekte);
  - Fahrzeug-Laderaum: als Fragment im Fahrzeugspeicher.

### 3.2 Depots

- **`AMilDepotActor`** im Szenario: Fraktion, Startbestand, Kapazität, Ladeplätze.
- Die Simulationsdaten liegen im Depotspeicher; der Actor ist nur Darstellung und Anker.
- **Einnehmen:** Gegner ohne Verteidiger im Umkreis übernehmen das Depot samt Bestand (§8 Nr. 5).

### 3.3 Transport und Nachschub

- **Neue Befehle:**
  - „Laden“ (Fahrzeug am Depot, Güterliste);
  - „Entladen“;
  - „Versorgen“ (Fahrzeug fährt zum Verband und gibt aus);
  - „Munition aufnehmen“ (Soldat am Fahrzeug bzw. Depot).
- **Nachschubaufträge** (`UMilSupplySubsystem`):
  - Bedarf je Verband (unter Schwelle, nach Priorität: im Gefecht vor Ruhe, Munition vor Kraftstoff);
  - ein freier Transporter wird zugeteilt;
  - Laden, Fahrt (vorhandene Fahrzeugbewegung), Ausgabe, Rückkehr.
- **Verteilung im Verband:** Soldaten mit wenig Munition erhalten Magazine von Kameraden mit viel bzw. vom Gruppenfahrzeug (Zeit je Übergabe, Abstand ≤ 3 m).
- **Spieler:** Nachschub per Befehl; die automatische Versorgung lässt sich je Verband ein- und ausschalten (§8 Nr. 2).

### 3.4 Instandsetzung und Bergung

- **Reparatur:** Ein Bereich unter 100 % wird mit Ersatzteilen über Zeit repariert. Am Fahrzeug macht das die Besatzung (langsam), am Depot bzw. durch ein Instandsetzungsfahrzeug geht es schneller.
- **Bergung:** Ein bewegungsunfähiges Fahrzeug wird von einem Bergefahrzeug (Platzhalter: Lkw) zum Depot geschleppt.

### 3.5 Sanität

- **Versorgen:** Ein Sanitäter (Rolle `MilSim.Role.Medic`) bzw. ein Kamerad mit Sanitätsmaterial behandelt Verwundete. Das stoppt die Verschlechterung (§8 Nr. 6) und stellt Gesundheit teilweise wieder her.
- **Abtransport:** Kampfunfähige werden zum Sanitätsfahrzeug bzw. Depot gebracht und zählen dann als „versorgt“ (später: Rückkehr in die Einheit).
- **Gefangene** können zum Depot gebracht werden (Bewachung, Abtransport).

### 3.6 Fernsimulation und Unterbrechung

- **Transporte** außerhalb der Gefechtsrelevanz (Simulations-LOD Low) werden aggregiert: Strecke über die Zeit, kein Fahrzeug-Tick.
- **Unterbrechung:** Gegnerische Kontakte an der Route halten den Transport an bzw. führen zu einem Umweg oder Verlusten (Wahrscheinlichkeit nach Bedrohung, Gefahrenkarte P4-M7).

### 3.7 Anzeige

- **Panel:** Versorgungslage je Verband (Munition, Kraftstoff, Verwundete), Depotbestände, laufende Nachschubaufträge.
- **HUD:** Warnsymbole bei Munitionsmangel bzw. Kraftstoffmangel (Platzhalter).

## 4. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| P6-M0 Reserve | Messung, ggf. Leistungsreserve für die neuen Systeme | Lastfälle unverändert |
| P6-M1 Güter und Bestände | Güterarten (Data Assets), Inventar, Umrechnung Soldat ↔ Güter, Fahrzeug-Laderaum | Core-Tests (Inventar, Gewicht/Volumen, Umrechnung) |
| P6-M2 Depots | Depotspeicher, Actor, Startbestand, Anzeige, Einnehmen | PIE: Depot mit Bestand, wird bei Einnahme übernommen |
| P6-M3 Laden und Weitergeben | Befehle Laden/Entladen/Munition aufnehmen, Verteilung im Verband | PIE: Gruppe ohne Munition erhält Magazine vom Fahrzeug bzw. von Kameraden |
| P6-M4 Nachschubaufträge | Bedarf, Prioritäten, Transporterzuteilung, Fahrt, Ausgabe, Rückkehr; Lkw-Platzhalter | PIE: Zug im Gefecht wird automatisch mit Munition versorgt, Kraftstoff für Jeeps |
| P6-M5 Instandsetzung und Bergung | Reparatur mit Ersatzteilen, Bergung | PIE: Jeep mit zerstörtem Antrieb wird geborgen und repariert |
| P6-M6 Sanität | Versorgen, Abtransport, Gefangene zum Depot | PIE: Verwundete werden versorgt, Kampfunfähige abtransportiert |
| P6-M7 Fernsimulation | aggregierte Transporte, Unterbrechung durch Gegner | PIE: Transport in der Ferne kommt an bzw. wird an einer feindbesetzten Route unterbrochen |
| P6-M8 KI | KI fordert Nachschub an, versorgt Verwundete, reagiert auf Mangel (z. B. Ausweichen bei Munitionsmangel) | PIE: KI-Verband zieht sich ohne Munition zurück und wird versorgt |
| P6-M9 Abschluss | Lastfall „Supply“ (Nachschub im Gefecht bei 5 000 Soldaten), Budgets, Doku | Tag `phase-6` |

## 5. Teststrategie

- Core-Tests für Inventar, Bedarf/Prioritäten, Reparatur- und Versorgungszeiten.
- Je Meilenstein ein PIE-Test.
- Reproduzierbarkeitstest um Bestände und Transporte erweitern.
- Bestehende Tests bleiben grün. Ohne Depots und Transporter verhält sich alles wie bisher.

## 6. Performance

- **Bestände:** werden nur bei Ereignissen geändert (Schuss, Übergabe, Laden).
- **Nachschub:** Bedarfsprüfung je Verband gestaffelt (1 Hz).
- **Fernsimulation:** spart Fahrzeug-Ticks.
- **Budget-Vorschlag (§8 Nr. 8):**
  - Lastfall Supply ≤ 6 ms Mittel / ≤ 12 ms p99;
  - die akzeptierten Werte der übrigen Lastfälle dürfen nicht schlechter werden.

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Bedienung wird kompliziert | Automatik je Verband (Standard an), Spieler greift nur bei Bedarf ein; klare Panel-Übersicht |
| Doppelte Datenhaltung Soldat ↔ Güter | Umrechner statt zweiter Speicher |
| Viele Transporter kosten Leistung | Fernsimulation, gestaffelte Prüfung, Lastfall von Anfang an |
| Balance (zu viel/zu wenig Nachschub) | Mengen und Zeiten als Daten, Szenario-Startbestände |

## 8. Offene Entscheidungen (bitte Ideen ergänzen)

1. **Umfang:** Alle Bausteine aus §1 in Phase 6, oder zuerst Munition und Kraftstoff (P6-M1 bis P6-M4) und Instandsetzung bzw. Sanität danach?
2. **Automatik:** Nachschub und Verteilung im Verband standardmäßig automatisch, der Spieler kann eingreifen bzw. abschalten?
3. **Verpflegung:** vorerst nur als Platzhalter-Gut ohne Wirkung, oder schon mit Wirkung (Moral bzw. Ausdauer über die Zeit)?
4. **Transportfahrzeug:** neuer Lkw-Platzhalter mit großem Laderaum, oder zunächst Jeeps mit kleinem Laderaum?
5. **Depots einnehmen:** ja, mit Bestand? Zerstören bzw. Sprengen später?
6. **Verwundete:** Sollen sich unversorgte Verwundete mit der Zeit verschlechtern (verwundet → kampfunfähig)?
7. **Gefangene:** Abtransport zum Depot in Phase 6?
8. **Budget:** Lastfall Supply ≤ 6 / ≤ 12 ms?
9. **Ihre Ideen:** Gibt es weitere Wünsche zur Logistik, z. B. Feldküche, Funk bzw. Meldewege, Pioniere oder Brückenbau?
