# CONCEPT_SEA.md – Kapitel B: Seestreitkräfte (Fahrzeugtypen)

Stand: 2026-10-19. **Detailkonzept, Entscheidungen §8 offen.** Grundlage: `docs/CONCEPT_FORCES.md` §3 und §9 (U-Boote ja, auf heutiger Kartengröße stark vereinfacht). Vorhanden: Patrouillenboot, Wasserwege, Anlegen, Wasserflächen (Untergrund `Water`).

**Kartenproblem:** Die heutigen Karten haben nur kleine Gewässer. Kapitel B braucht eine **Küstenübungskarte** (Meer ~4×4 km, Strand, Hafen, Flussmündung). Die volle Wirkung (Fregatten, U-Boote) erst mit der großen Karte (Phase 7). Alle Typen generisch und als Platzhalter.

## 1. Typenkatalog

### 1.1 Kleinfahrzeuge (Fluss, Küste)

| Typ | Länge | Besatzung / Plätze | Bewaffnung | Rolle |
|---|---|---|---|---|
| Schlauchboot | 5 m | 1 / 6 | – | Infanterie übersetzen, Kommandoeinsatz (leise) |
| Sturmboot | 8 m | 2 / 10 | MG | schnelles Übersetzen, Flusskampf (Ausbau des Patrouillenboots) |
| Patrouillenboot | 15 m | 4 | MK + MG | vorhanden; Küstensicherung |
| Schnellboot | 40 m | 20 | Schiffsgeschütz 76 mm, Seezielflugkörper (4) | Seezielbekämpfung küstennah |
| Minenjagdboot | 50 m | 30 | MG | Seeminen suchen und räumen (Sonar, Drohne) |

### 1.2 Amphibische Fahrzeuge

| Typ | Besatzung / Laderaum | Bewaffnung | Rolle |
|---|---|---|---|
| Landungsboot (klein) | 3 / 1 Fahrzeug oder 30 Soldaten | MG | Anlanden über Bugrampe am Strand |
| Landungsfahrzeug (Luftkissen) | 5 / 1 Kampfpanzer oder 3 leichte Fahrzeuge | MG | schnell, fährt aufs Land |
| Landungsschiff | 60 / 10 Fahrzeuge, 2 Landungsboote, Hubschrauberdeck | MK, Flugabwehr | Anlanden in Wellen, schwimmender Stützpunkt (Depot) |
| Amphibisches Kettenfahrzeug | 3 / 12 | MG/Granatmaschinenwaffe | schwimmt selbst ans Ufer |

### 1.3 Kampfschiffe

| Typ | Länge | Besatzung | Bewaffnung / Sensoren | Rolle |
|---|---|---|---|---|
| Korvette | 90 m | 60 | Geschütz 76 mm, Seezielflugkörper, Nahbereichsabwehr, Radar | Küstengewässer, Feuerunterstützung an Land |
| Fregatte | 140 m | 150 | Geschütz 127 mm, Seeziel- und Flugabwehrflugkörper, Bordhubschrauber, Sonar | Luftverteidigung, U-Jagd, Feuerunterstützung |
| U-Boot | 60 m | 30 | Torpedos, Seezielflugkörper (getaucht startbar) | verdeckte Seekriegsführung |

## 2. Neue Systeme

### 2.1 Bewegung auf dem Wasser
- Eigenes Bewegungsmodell **Schiff**: Trägheit, großer Wendekreis (abhängig von der Länge), Mindesttiefe (Tiefgang gegen eine Tiefenkarte; vereinfacht: Wasserflächen als „flach“/„tief“ markiert), Höchstgeschwindigkeit, kein Rückwärts nennenswert.
- Navigation: eigenes Navmesh-Profil (Agent „Ship“) bzw. Rasterpfad über Wasserflächen; Kleinfahrzeuge nutzen Flüsse.
- Seegang optional (Skalierung der Geschwindigkeit und Trefferlage) – zunächst aus.

### 2.2 Anlanden
- Befehl „Anlanden“: Ziel ist ein **Strandabschnitt** (Uferlinie mit flachem Wasser); Boot fährt auf, öffnet die Rampe, Fahrzeuge und Soldaten verlassen es (wie Absitzen), Boot legt wieder ab.
- Landungsschiff: setzt Landungsboote ab (Fahrzeug im Fahrzeug, Laderaum Phase 6 erweitert um Fahrzeuge), Hubschrauber starten vom Deck.
- Hafen: Anlegen an Kais, Laden/Entladen wie Depot.

### 2.3 Schiffsschaden
- Abteilungen statt einer Panzerungshülle: Treffer schaden **Antrieb**, **Waffen**, **Sensoren**, **Rumpf** (Wassereinbruch). Rumpfschaden → Krängung, Geschwindigkeit sinkt, über Schwelle **sinkt** das Schiff (Zeit) – Besatzung geht in Rettungsinseln (Soldaten im Wasser, später).
- Leckabwehr: Besatzung verringert Wassereinbruch über Zeit (Anteil der Besatzung gebunden).

### 2.4 Waffen
- **Schiffsgeschütz:** direkt gegen Seeziele, **Steilfeuer an Land** als Feueranforderung (wie Mörser/Panzerhaubitze, große Reichweite).
- **Seezielflugkörper:** Flugzeit, Zielsuche im Endanflug (trifft Schiff in Erfassungsreichweite), Abwehr durch Nahbereichsabwehr (Wahrscheinlichkeit) und Täuschkörper.
- **Flugabwehrflugkörper/Nahbereichsabwehr:** wie Kapitel A §2.5, mit großer Reichweite.
- **Torpedo:** langsames Unterwassergeschoss, Lenkung zum Ziel, schwerer Rumpfschaden.

### 2.5 Sensoren
- **Radar:** Erkennung von Schiffen und Luftzielen über große Entfernung unabhängig von Sicht (Erdkrümmung vernachlässigt; Gelände/Inseln verdecken).
- **Sonar:** erkennt U-Boote/Seeminen nur aus der Nähe, laut fahrende Schiffe weiter; eigenes Wahrnehmungsmodell (Geräusch statt Sicht).
- **U-Boot getaucht:** für Sicht und Radar unsichtbar, nur Sonar; Periskoptiefe = kleine Radarsignatur; Auftauchen zum Laden/Fahren schnell.

### 2.6 Seeminen (optional)
- Ankertau-/Grundminen als Minenfeld auf dem Wasser (Pionierkapitel: Wissen, Auslösung, Räumen), Minenjagdboot räumt.

## 3. Datenmodell

- `UMilVehicleDefinition` mit `Domain` (`Land`, `Water`, `Air`), Rolle (`MilSim.VehicleRole.Boat`, `.FastAttack`, `.MineCountermeasure`, `.LandingCraft`, `.LandingShip`, `.Corvette`, `.Frigate`, `.Submarine`, `.Amphibious`), `Draft` (Tiefgang), `TurnRadius`, `Compartments` (Liste mit Trefferanteil und Wirkung).
- Laderaum für Fahrzeuge: `VehicleBays` (Anzahl/Gewichtsklasse), Hubschrauberdeck als Landeplatz.
- Sensoren als Komponenten-Daten: Radar (Reichweite, Luft/See), Sonar (Reichweite aktiv/passiv), Signaturen (Radarquerschnitt, Geräusch) je Fahrzeug.

## 4. KI

- Schiffe: Seeraum-Patrouille, Angriff auf erkannte Seeziele mit Flugkörpern aus maximaler Entfernung, Ausweichen bei Flugkörperwarnung.
- Feuerunterstützung an Land über die Feueranforderung (Bodenverbände fordern an).
- Amphibische KI: Anlanden in Wellen (erst Infanterie, dann Fahrzeuge), Strandkopf halten (Taktik-Phase).
- U-Boot: schleicht, greift Schiffe ohne U-Jagd-Begleitung an.

## 5. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| B-M1 Küstenübungskarte und Schiffsbewegung | Karte mit Meer/Strand/Hafen, Bewegungsmodell Schiff, Tiefgang, Wasser-Navigation | PIE: Schiff fährt Kurs, hält Wendekreis, läuft nicht auf |
| B-M2 Kleinfahrzeuge | Schlauch-/Sturmboot, Übersetzen über Flüsse, Anlanden am Ufer | PIE: Gruppe setzt über und landet an |
| B-M3 Amphibische Landung | Landungsboot/-fahrzeug, Fahrzeuge im Laderaum, Anlanden über Rampe, amphibisches Kettenfahrzeug | PIE: Panzer landet am Strand an |
| B-M4 Schiffsschaden und Geschütz | Abteilungen, Sinken, Leckabwehr, Schiffsgeschütz direkt und Feueranforderung an Land | PIE: Korvette beschießt Küstenstellung; Schnellboot sinkt nach Treffern |
| B-M5 Flugkörper und Radar | Seezielflugkörper, Radar, Nahbereichsabwehr, Täuschkörper | PIE: Flugkörperduell Korvette gegen Schnellboot |
| B-M6 Landungsschiff und Fregatte | Landungsschiff (Landungsboote, Deck), Fregatte mit Flugabwehr und Bordhubschrauber | PIE: Landungswelle aus dem Landungsschiff |
| B-M7 U-Boot und Sonar | Tauchen, Sonar-Wahrnehmung, Torpedo, U-Jagd durch Fregatte | PIE: U-Boot versenkt ungeschütztes Schiff, wird von Fregatte gefunden |
| B-M8 Abschluss | Seeminen (optional), Lastfall **Naval** (Landung mit Schiffsunterstützung), Doku | Tag `sea` |

## 6. Leistung

- Wenige Schiffe; teuer sind Radar/Sonar-Abfragen → gestaffelt (1–2 Hz), Luft-/Seeziele in eigener kleiner Liste.
- Flugkörper und Torpedos als Projektilliste.
- Budget-Vorschlag: Lastfall **Naval** ≤ 8 / ≤ 12 ms.

## 7. Abgrenzung

- Große Seegebiete, Hochsee: Phase 7. Flugzeugträger nicht vorgesehen (passt nicht zur Kartengröße). Bordhubschrauber nutzt Kapitel C (Reihenfolge B vor C: zunächst vorhandener Transporthubschrauber als Platzhalter).

## 8. Offene Entscheidungen

1. **Küstenübungskarte** neu anlegen (Python-Skript, Landschaft mit Meer) – ja? Größe 4×4 km ausreichend?
2. **Seegang:** weglassen oder als einfache Stufe (ruhig/mittel/rau je Szenario)?
3. **Schiffe sinken lassen** mit Besatzung im Wasser (Rettung) oder nur „Totalverlust“ wie Fahrzeuge?
4. **Seeminen** aufnehmen?
5. **U-Boot** auf der Übungskarte sinnvoll (sehr klein für ein U-Boot) oder erst mit Phase 7, hier nur vorbereitet?
6. **Fregatte/Korvette:** beide oder zunächst eine (Korvette passt besser zur Kartengröße)?
