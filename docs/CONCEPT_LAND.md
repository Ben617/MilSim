# CONCEPT_LAND.md – Kapitel A: Landstreitkräfte (Fahrzeugtypen)

Stand: 2026-10-19. **Detailkonzept, Entscheidungen §8 offen.** Grundlage: `docs/CONCEPT_FORCES.md` §2 und §9 (Sanität und Abschleppen hier, Lenkflugkörper ja). Voraussetzung: Kapitel Z (Kettenfahrzeug, Turm/Kanone, Rauch).

Alle Typen sind **generisch** (Spielwerte, Platzhalterdarstellung). Reale Modelle folgen in Phase 8 (Kapitel E) als Ableitungen dieser Typen.

## 1. Typenkatalog

Spalten: Fahrwerk (R = Rad, K = Kette), Schutzklasse (L = leicht: Gewehr/Splitter, M = mittel: MK-Feuer von vorn, S = schwer: Panzergranate von vorn), Besatzung + Absitzende, Bewaffnung.

### 1.1 Kampf- und Schützenfahrzeuge

| Typ | Fahrwerk | Schutz | Besatzung / Plätze | Bewaffnung | Rolle |
|---|---|---|---|---|---|
| Kampfpanzer | K | S | 4 / – | Kanone (Panzer-/Sprenggranate), Koax-MG, Nebelwurf | aus Z-M4 übernommen |
| Schützenpanzer | K | M | 3 / 6 | Maschinenkanone (Panzerbrand-/Sprengmunition, Feuerstoß), Koax-MG, Panzerabwehr-Lenkflugkörper (2 Startbehälter), Nebelwurf | Panzergrenadiere transportieren, Absitzen unter Feuerschutz |
| Transportpanzer (Rad) | R (8×8) | L–M | 2 / 8–10 | fernbedientes MG bzw. Granatmaschinenwaffe | geschützter Transport |
| Leichtes geschütztes Fahrzeug | R (4×4) | L | 2 / 2–3 | MG | Führung, Verbindung, Aufklärung (Jeep geschützt) |
| Spähpanzer | R (4×4/6×6) | L | 3–4 / – | MG bzw. leichte MK | Aufklärung: große Sichtweite, Optik am Mast, leise Fahrt |
| Raketenjagdpanzer | R oder K | L–M | 3 / – | Lenkflugkörper (Werfer, 8–12 Flugkörper) | Panzerabwehr auf große Entfernung |

### 1.2 Unterstützung

| Typ | Fahrwerk | Schutz | Besatzung | Bewaffnung / Gerät | Rolle |
|---|---|---|---|---|---|
| Panzermörser | K oder R | L | 4 | 120-mm-Mörser im Fahrzeug | Steilfeuer, kurzer Stellungswechsel |
| Panzerhaubitze | K | M | 5 | 155-mm-Haubitze | Steilfeuer große Reichweite, Feuerkommando mit Salven |
| Raketenartillerie | K oder R | L | 3 | Raketenwerfer (12 Raketen je Salve, lange Nachladezeit) | Flächenfeuer |
| Flugabwehrpanzer (Kanone) | K | M | 3 | Zwillings-Maschinenkanone, Suchradar | Luftziele nah (Kapitel C) |
| Flugabwehrsystem (Flugkörper) | R | L | 3 | Flugabwehr-Flugkörper | Luftziele mittlere Entfernung |
| Pionierpanzer | K | S | 3 | Räumschild, Baggerarm, MG | Sperren räumen, Gräben ausheben (schneller als Trupp), Minengasse |
| Minenräumpanzer | K | S | 2 | Minenpflug/-walze | Gasse durch Minenfeld in Fahrt |
| Brückenlegepanzer | K | M | 2 | Faltbrücke (Spannweite ~25 m) | Gewässer/Gräben überbrücken (Bauwerk Brücke) |
| Bergepanzer | K | S | 3 | Kran, Seilwinde, MG | **Abschleppen**, Instandsetzung im Feld |
| Sanitätsfahrzeug | R oder K | L–M | 2 / 4 Liegende | – (Schutzzeichen) | **Verwundetentransport** |

### 1.3 Logistik und Führung

| Typ | Fahrwerk | Schutz | Besatzung / Plätze | Gerät | Rolle |
|---|---|---|---|---|---|
| Lkw Truppentransport | R | – | 1 / 12 | – | vorhanden (Ausbau) |
| Lkw Versorgung / Tankwagen | R | – | 1 | Laderaum bzw. Kraftstofftank | vorhanden (Phase 6) |
| Wechselladerfahrzeug | R | L | 2 | Ladeflächen tauschen (Container absetzen = Depot) | schnelles Depot |
| Führungsfahrzeug | R oder K | L–M | 2 / 4 | Fahrzeugfunk großer Reichweite | Gefechtsstand mobil (Kapitel D/G) |
| Pionier-Lkw | R | – | 1 / 4 | Baumaterial, Minen | vorhanden als Logistik, Ausbau |

## 2. Neue Systeme

### 2.1 Maschinenkanone
- Feuerstoß (z. B. 3–5 Schuss), zwei Munitionsarten mit Wahl nach Ziel (wie Kanone in Z-M4): Panzerbrand gegen Fahrzeuge (Durchschlag mittel), Spreng gegen Infanterie/leichte Ziele (Splitterradius klein).
- Wirksam gegen L/M-Schutz, gegen S nur von Seite/Heck auf kurze Entfernung.

### 2.2 Lenkflugkörper (Panzerabwehr)
- Neue Geschossart **gelenkt**: Flugzeit (z. B. 200 m/s), Lenkung bis zum Treffer, solange der Schütze Sicht hat und nicht getroffen/niedergehalten wird (Drahtlenkung) bzw. Feuern und Vergessen (Option je Typ).
- Mindestschussweite, lange Nachladezeit, wenige Flugkörper; **Abfangen** durch Nebel (Sicht weg → Fehlschuss).
- Auch für Infanterie (Panzerabwehrtrupp), Hubschrauber (Kapitel C).

### 2.3 Absitzen unter Feuerschutz
- Befehl „Absitzen“ am Schützenpanzer: Fahrzeug hält, Absitzende verlassen es auf der feindabgewandten Seite (Heckrampe), das Fahrzeug bekämpft bis dahin aktiv erkannte Ziele, danach folgt es seiner Gruppe als **Unterstützung** (Abstand 50–150 m hinter der Gruppe).
- Aufsitzen: Gruppe läuft zum Fahrzeug, Fahrzeug fährt ihr entgegen.

### 2.4 Artillerie aus dem Fahrzeug
- Feuerauftrag wie Mörser (K-M6), zusätzlich: **Stellungswechsel nach Feuer** (Gegenbatterie-Schutz, abschaltbar), Salvenzahl, Munition Spreng/Nebel/Leucht.
- Raketenartillerie: Salve mit großer Streuung, danach Nachladen am Versorgungsfahrzeug (Phase 6).

### 2.5 Flugabwehr
- Wahrnehmung von **Luftzielen** (Hubschrauber vorhanden, Flugzeuge/Drohnen aus C): Suchradar mit großer Reichweite unabhängig von der Sichtlinie (Höhe über Gelände).
- Kanone: hohe Kadenz, Treffer nach Entfernung und Zielgeschwindigkeit; Flugkörper: Flugzeit, Treffwahrscheinlichkeit, Täuschkörper (später).
- Bodenziele mit der Kanone möglich (leicht geschützt).

### 2.6 Brücken und Übergänge
- Bauwerk **Brücke** (Pionierkapitel-Bauwerk) mit Navmesh-Verbindung über Gewässer/Gräben (NavLink bzw. Bauwerks-Mesh); Brückenlegepanzer legt sie in ~30 s, nimmt sie wieder auf.
- Traglast: Brücke trägt bis zur Gewichtsklasse; zerstörbar (Sprengen).

### 2.7 Abschleppen (Bergepanzer)
- Befehl „Abschleppen“: Bergepanzer fährt zu einem **bewegungsunfähigen** eigenen Fahrzeug, koppelt an (Fahrzeug folgt mit fester Deichsellänge, beide langsam), bringt es zum Instandsetzungsort; dort Instandsetzung wie P6-M5, schneller.
- Bergen eines zerstörten Fahrzeugs (Totalverlust) nicht – nur bewegungsunfähig/beschädigt.

### 2.8 Sanität
- **Verwundung** als neuer Zustand zwischen gesund und gefallen: Ein Teil der Treffer, die heute töten, verwundet (Soldat kampfunfähig, liegt, verliert über Zeit; ohne Versorgung stirbt er nach z. B. 10 min).
- Erste Hilfe durch Kameraden/Sanitäter (Fähigkeit `Medic`) stabilisiert; Sanitätsfahrzeug nimmt Verwundete auf und bringt sie zum Verbandsplatz (Bauwerk/Depotart), wo sie nach Zeit zurückkehren oder ausfallen.
- Moral: Verwundete in der Gruppe drücken die Moral, versorgte weniger; Verwundetenbergung bindet Soldaten.
- **Schalter im Szenario** (Verwundung an/aus), damit Lastfälle und einfache Szenarien unverändert bleiben.

### 2.9 Aufklärung
- Spähpanzer: Sichtweite × 1,5, Mast-Optik (Sicht über Hecken/niedrige Deckung, Höhe +3 m), **leise Fahrt** (Erkennbarkeit verringert), Meldung von Kontakten an die übergeordnete Führung (Lagebild; mit Kapitel G nur über Funk).

## 3. Datenmodell

- `UMilVehicleDefinition` erweitern statt neuer Klassen: `Role`-Tag (`MilSim.VehicleRole.IFV`, `.APC`, `.Recon`, `.ATGM`, `.SPG`, `.MLRS`, `.AirDefense`, `.Engineer`, `.Bridge`, `.Recovery`, `.Medical`, `.Command`), `ProtectionClass`, `bTracked`, `MastHeight`, `NoiseFactor`.
- Waffen: Stationen wie vorhanden, neue Waffenarten `Autocannon`, `ATGM`, `AAGun`, `SAM`, `Howitzer`, `RocketLauncher` als Waffen-Definitionen (Daten-Assets), Munitionsarten als Güter (Phase 6).
- Fähigkeiten-Tags für Fahrzeuge: `CanBridge`, `CanTow`, `CanClearObstacles`, `CanClearMines`, `MedicalTransport`.
- Templates: Panzergrenadierzug (3–4 Schützenpanzer + 3 Gruppen), Spähtrupp, Panzerabwehrzug, Batterie (Panzerhaubitze/Raketenartillerie), Flugabwehrzug, Pionierpanzerzug, Instandsetzungs- und Sanitätstrupp (Gliederungen vollständig in Kapitel I).

## 4. KI

- Schützenpanzer: bleibt hinter der abgesessenen Gruppe in Deckung, bekämpft Ziele, die die Gruppe niederhalten.
- Panzerabwehr: bevorzugt Kampfpanzer auf großer Entfernung, Stellungswechsel nach Schuss.
- Artillerie: Feuer auf gemeldete Kontakte (über Feueranforderung), Stellungswechsel.
- Bergen/Sanität: Logistik-KI (Phase 6) erweitert um Abschleppen und Verwundetentransport.

## 5. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| A-M1 Fahrzeugrollen und Datenmodell | Rollen-Tags, Schutzklassen, neue Waffenarten als Daten, Platzhaltermodelle | Test: Definitionen vollständig, Schutzklasse wirkt |
| A-M2 Schützenpanzer und Absitzen | Maschinenkanone, Absitzen/Aufsitzen unter Feuerschutz, Panzergrenadierzug | PIE: Gruppe sitzt ab, SPz deckt |
| A-M3 Lenkflugkörper | gelenkte Geschosse, Raketenjagdpanzer, PzAbw-Trupp, Nebel bricht Lenkung | PIE: Flugkörper trifft Panzer, Nebel lässt ihn fehlgehen |
| A-M4 Transport- und Spähpanzer | Rad-Transportpanzer, Spähpanzer (Mast, leise) | PIE: Spähpanzer erkennt früher, wird später erkannt |
| A-M5 Fahrzeugartillerie | Panzermörser, Panzerhaubitze, Raketenartillerie, Stellungswechsel | PIE: Salve, Stellungswechsel |
| A-M6 Flugabwehr | Luftziel-Wahrnehmung, Kanone und Flugkörper gegen Hubschrauber | PIE: Hubschrauber wird abgeschossen |
| A-M7 Pionierfahrzeuge und Brücken | Pionierpanzer, Minenräumpanzer, Brückenlegepanzer, Brücke als Bauwerk | PIE: Fahrzeuge überqueren Gewässer über die Brücke |
| A-M8 Bergen und Sanität | Bergepanzer/Abschleppen, Verwundung (Schalter), Sanitätsfahrzeug, Verbandsplatz | PIE: Fahrzeug abgeschleppt, Verwundeter versorgt |
| A-M9 Abschluss | Führungsfahrzeug, Lastfall **Mech2** (gemischter mechanisierter Verband), Übungskarte, Doku | Tag `land` |

## 6. Leistung

- Lenkflugkörper und Artilleriegeschosse als wenige Projektile (Liste, kein Actor je Geschoss).
- Radar: Luftziele sind wenige; Abfrage je Flugabwehrsystem gestaffelt (2 Hz).
- Verwundung: Zustand im SoA-Speicher, Ablauf gestaffelt (1 Hz).
- Budget-Vorschlag: Lastfall **Mech2** ≤ 9 / ≤ 13 ms; übrige nicht schlechter.

## 7. Abgrenzung

- Reale Modelle, Nationen: Phase 8. Gliederungen vollständig: Kapitel I. Funkknoten des Führungsfahrzeugs wirkt erst mit Kapitel G.
- Wärmebild/Nacht: mit Tag/Nacht später.

## 8. Offene Entscheidungen

1. **Typenumfang:** alle Typen aus §1 oder zunächst ohne Raketenartillerie, Minenräumpanzer, Wechsellader?
2. **Lenkflugkörper:** Drahtlenkung (Schütze muss Sicht halten) als Standard, Feuern und Vergessen nur für einzelne Typen – ja?
3. **Verwundung:** mit Szenario-Schalter, standardmäßig **an** oder **aus**? Sterbezeit ohne Versorgung (10 min) passend?
4. **Stellungswechsel der Artillerie** automatisch nach jedem Feuerauftrag – ja?
5. **Brücken:** nur Brückenlegepanzer oder zusätzlich feste, sprengbare Brücken auf der Karte (überschneidet sich mit Kapitel H)?
6. **Reihenfolge der Meilensteine** wie vorgeschlagen?
