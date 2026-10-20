# CONCEPT_SEA.md – Kapitel B: Seestreitkräfte (Fahrzeugtypen)

Stand: 2026-10-21. **Detailkonzept, Entscheidungen 7–10 getroffen (§9), Fragen 1–6 offen (§8).** Typenkatalog nach der Liste des Benutzers (2026-10-20) zusammengefasst (§1). Grundlage: `docs/CONCEPT_FORCES.md` §3 und §9 (U-Boote ja, auf heutiger Kartengröße stark vereinfacht). Vorhanden: Patrouillenboot, Wasserwege, Anlegen, Wasserflächen (Untergrund `Water`).

**Kartenproblem:** Die heutigen Karten haben nur kleine Gewässer. Kapitel B braucht eine **Küstenübungskarte** (Meer ~4×4 km, Strand, Hafen, Flussmündung). Die volle Wirkung (Fregatten, U-Boote) erst mit der großen Karte (Phase 7). Alle Typen generisch und als Platzhalter.

## 1. Typenkatalog

Der Benutzer hat (2026-10-20) eine umfangreiche Liste von Schiffstypen vorgegeben (Boote, U-Boote, Minenfahrzeuge, Kampfschiffe, Kreuzer, Panzer-/Großkampfschiffe, Träger, Zerstörer, Hilfsschiffe, Landungsfahrzeuge, Spezial-/Arbeitsschiffe) mit dem Hinweis „fasse gerne zusammen“. Daraus wird der folgende Katalog: **verwandte Typen sind zu einer generischen Klasse mit Rollenvarianten zusammengefasst**, rein historische Klassen (Linienschiff, Panzerschiff, Panzer-/Torpedo-/Hilfs-/Kolonialkreuzer, Monitor, Sperrbrecher, Dynamitkanonenkreuzer …) stehen unter §1.8 als Epochen-Erweiterung. Alles generisch, Platzhalterdarstellung.

### 1.1 Kleinfahrzeuge (Fluss, Küste)

| Typ | Länge | Besatzung / Plätze | Bewaffnung | Rolle | fasst zusammen |
|---|---|---|---|---|---|
| Schlauchboot | 5 m | 1 / 6 | – | Infanterie übersetzen, Kommandoeinsatz (leise) | – |
| Sturmboot | 8 m | 2 / 10 | MG | schnelles Übersetzen, Flusskampf | – |
| Patrouillenboot (PB) | 15 m | 4 | MK + MG | vorhanden; Küstensicherung, Flussüberwachung | Lotsen- und Festmacherboot als zivile Variante |
| Schnellboot (P) | 40 m | 20 | Geschütz 76 mm, 4 Seezielflugkörper **oder** 4 Torpedos | Seezielbekämpfung küstennah | Flugkörperschnellboot, Torpedoboot, Kanonenboot (Bewaffnungsvariante) |
| Luftkissenboot | 25 m | 5 / 1 Fahrzeug | MG | sehr schnell, fährt über Strand und Watt | Gleitflächen- und Tragflügelboot (Antriebsvariante: schnell, seegangsempfindlich) |
| Geleitboot | 60 m | 40 | Geschütz 57 mm, Wasserbomben, Sonar | Begleitschutz, U-Jagd im Flachwasser | Aviso, Flottendienstboot (Sensorvariante) |

### 1.2 Minenkriegführung

| Typ | Länge | Besatzung | Gerät | Rolle | fasst zusammen |
|---|---|---|---|---|---|
| Minenleger (ML) | 70 m | 40 | Minenschacht (bis 100 Seeminen) | Minensperren legen (Hafeneinfahrt, Fahrrinne) | Minenkreuzer |
| Minenjagdboot (MSW) | 50 m | 30 | Sonar, Räumdrohne, Räumgerät | Seeminen suchen, jagen und räumen | Minensuch- und Minenräumboot, Minenabwehrfahrzeug |

### 1.3 Kampfschiffe (Überwasser)

| Typ | Länge | Besatzung | Bewaffnung / Sensoren | Rolle | fasst zusammen |
|---|---|---|---|---|---|
| Korvette | 90 m | 60 | Geschütz 76 mm, Seezielflugkörper, Nahbereichsabwehr, Radar | Küstengewässer, Feuerunterstützung an Land | – |
| Fregatte | 140 m | 150 | Geschütz 127 mm, Seeziel- und Flugabwehrflugkörper, Bordhubschrauber, Sonar | Luftverteidigung, U-Jagd, Feuerunterstützung | Geleitzerstörer (DE) |
| Zerstörer (DD/DDG/DDH) | 160 m | 250 | Geschütz 127 mm, Flugabwehr- und Seezielflugkörper in Senkrechtstartanlage, 2 Bordhubschrauber, Sonar | Flottenluftverteidigung, Landzielbeschuss, U-Jagd | Lenkwaffenzerstörer, Zerstörer mit Hubschrauber, Großzerstörer |
| Kreuzer | 180 m | 400 | wie Zerstörer, mehr Startzellen; Rollenvariante **Luftabwehr** (CLAA) oder **Mehrzweck** (CG) | schwimmender Flugabwehrschirm, Marschflugkörper gegen Landziele | Lenkwaffen-, Flak-, Flotten-, Aufklärungskreuzer, leichter und schwerer Kreuzer |
| Feuerunterstützungsschiff | 100 m | 80 | 2 Geschütze 155 mm, Raketenwerfer, flacher Tiefgang | Artillerie für die Landung dicht unter Land | Monitor, Küstenpanzerschiff, schwimmende Batterie (moderne Lesart) |

### 1.4 U-Boote

| Typ | Länge | Besatzung | Bewaffnung / Sensoren | Rolle | fasst zusammen |
|---|---|---|---|---|---|
| Jagd-U-Boot (konventionell) | 60 m | 30 | Torpedos, Seezielflugkörper (getaucht startbar), Sonar | verdeckte Seekriegsführung, Aufklärung, Kommandotrupps absetzen | U-Boot-Klasse X |
| Atom-Jagd-U-Boot (SSN) | 100 m | 100 | mehr Torpedos, Marschflugkörper gegen Landziele | lange Verweildauer, schnell; Landzielangriff aus der Tiefe | U-Kreuzer |
| Strategisches U-Boot (SSBN) | 150 m | 130 | ballistische Flugkörper | **nicht spielbar auf der Karte**: nur Szenariomittel (Abschuss von außerhalb) bzw. Hintergrund | – |

### 1.5 Träger und Luftfahrzeugschiffe

| Typ | Länge | Besatzung | Luftfahrzeuge | Rolle | fasst zusammen |
|---|---|---|---|---|---|
| Hubschrauberträger / amphibisches Angriffsschiff (LPH/LHD) | 230 m | 1 000 / 800 Soldaten | 12–20 Hubschrauber, Landungsboote im Dock | Kern der Landung: Luftlandung und Anlandung aus einer Hand (Kapitel C) | Flugdeckkreuzer, Flugzeugmutterschiff |
| Leichter Flugzeugträger (CVL) | 200 m | 700 | 10–15 Kampfflugzeuge (Senkrechtstarter) bzw. Hubschrauber | begrenzte Luftunterstützung von See | Geleitflugzeugträger (CVE) |
| Drohnenträger (UXV) | 150 m | 200 | 20–40 Drohnen | Aufklärung und Kampfdrohnen von See (Kapitel C) | – |
| Flottenflugzeugträger (CV/CVN) | 330 m | 5 000 | 60–80 Luftfahrzeuge | **außerhalb der Karte** als Quelle der Luftunterstützung (Anforderung, Kapitel C) | – |

### 1.6 Landungsfahrzeuge

| Typ | Besatzung / Laderaum | Bewaffnung | Rolle | fasst zusammen |
|---|---|---|---|---|
| Landungsboot (LCU/LCI/LCT) | 3 / 1 Fahrzeug oder 30 Soldaten | MG | Anlanden über Bugrampe am Strand | – |
| Landungsfahrzeug Luftkissen (LCAC) | 5 / 1 Kampfpanzer oder 3 leichte Fahrzeuge | MG | schnell, fährt aufs Land | Fahrzeuglandungsschiff (LSV) |
| Docklandungsschiff (LSD/LPD) | 300 / 10 Fahrzeuge, 4 Landungsboote, Hubschrauberdeck | MK, Flugabwehr | Anlanden in Wellen, schwimmender Stützpunkt (Depot) | Landungsschiff, amphibischer Transporter (LPA/APA) |
| Amphibisches Führungsschiff (LCC) | 400 / Stab | Flugabwehr | Gefechtsstand der Landung: senkt den Befehlsverzug (Kapitel D/G) | – |
| Landungsunterstützungsschiff (LSSL) | 60 | Raketenwerfer, MK | Feuerschlag auf den Strand unmittelbar vor dem Anlanden | LSM-R |
| Amphibisches Kettenfahrzeug | 3 / 12 | MG/Granatmaschinenwaffe | schwimmt selbst ans Ufer (Kapitel A) | – |

### 1.7 Hilfs- und Spezialschiffe

| Typ | Rolle | fasst zusammen |
|---|---|---|
| Versorgungsschiff (AK/AO) | Nachschub auf See und an Land (Kapitel P6: schwimmendes Depot, Betankung) | Bunkerschiff, Truppentransporter (AP) als Variante |
| Werkstattschiff (AR) | Instandsetzung von Schiffen und Fahrzeugen (Kapitel P6) | U-Boot-, Schnellboot- und Räumbootbegleitschiff |
| Hospitalschiff (AH) | Verwundetensammelstelle auf See (Kapitel A Sanität) | – |
| Bergungsschiff / Schlepper | havarierte Schiffe schleppen, Wracks bergen | Festmacherboot, Schubboot |
| Aufklärungsschiff | Funk- und Radaraufklärung (Kapitel G) | Flottendienstboot, Nachtjagdleitschiff |
| Netzleger (AN) | Hafensperre aus Netzen gegen U-Boote und Kampfschwimmer | – |
| Zivile Schiffe (Kulisse) | Frachter, Fähre, Fischerboot, Ponton, Bagger-, Lotsen-, Feuer-, Forschungsschiff, Eisbrecher, Seenotrettungskreuzer: Ziele, Hindernisse und Leben im Hafen (Kapitel W Weltbau) | alle übrigen Arbeitsschiffe |

### 1.8 Historische Klassen: nicht aufgenommen – aber reaktivierte Veteranen als Variante

**Entscheidung (2026-10-21):** Reine Epochenklassen – Linienschiff, Panzerschiff (Ironclad), Schlachtkreuzer (BC), Monitor, Küstenpanzerschiff, schwimmende Batterie, Panzerkreuzer (CA), geschützter und ungeschützter Kreuzer, Torpedo-, Dynamitkanonen-, Auslands-, Kolonial- und Hilfskreuzer, Sperrbrecher, Minenkreuzer – **entfallen**. Sie brauchen ein anderes Gefechtsbild (Artillerieduell auf Sicht, Panzerdeck, keine Flugkörper) und passen nicht zum Regelwerk. Keine Epochen-Erweiterung geplant.

**Einschränkung des Benutzers (2026-10-21):** Alte Schiffe stehen durchaus noch im Einsatz – das bekannteste Beispiel ist das 1944 in Dienst gestellte Schlachtschiff USS *Missouri*, das im Zweiten Golfkrieg 1991 mit 406-mm-Geschützen und Marschflugkörpern Küstenziele bekämpfte; ebenso fahren weltweit alte Zerstörer, Fregatten, Minenjagd- und Landungsboote weiter. Das Konzept bildet das so ab:

- **Alter als Eigenschaft, nicht als eigene Klasse.** Jede Klasse aus §1.1–1.7 bekommt in `UMilVehicleDefinition` eine **Generation** (`Modern`, `ColdWar`, `Veteran`). Die Generation ändert Werte, nicht Systeme: älteres Radar (kürzere Reichweite, schlechtere Zielzuweisung), weniger oder keine Senkrechtstartzellen, mehr Rohrartillerie, größere Besatzung, höherer Instandsetzungsbedarf, dafür dickere Panzerung (höhere Trefferschwelle der Abteilungen).
- **Reaktiviertes Großkampfschiff** als Rollenvariante des **Feuerunterstützungsschiffs** (§1.3), Generation `Veteran`: 270 m, schwere Rohrartillerie (3 Geschützgruppen, sehr große Reichweite, große Streuung), nachgerüstete Marschflugkörper und Nahbereichsabwehr, sehr hohe Trefferschwelle, langsam und träge, große Besatzung. Das ist der *Missouri*-Fall – gleiche Systeme wie jedes andere Schiff, nur andere Zahlen. Umsetzung erst in **B-M9** (§5), nicht in der ersten Stufe.
- Damit entfällt der Monitor endgültig als eigene Klasse: flacher Tiefgang mit schwerer Rohrartillerie ist das Feuerunterstützungsschiff, die Zähigkeit ist die Generation `Veteran`.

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

- `UMilVehicleDefinition` mit `Domain` (`Land`, `Water`, `Air`), Rolle (`MilSim.VehicleRole.Boat`, `.FastAttack`, `.MineCountermeasure`, `.LandingCraft`, `.LandingShip`, `.Corvette`, `.Frigate`, `.Submarine`, `.Amphibious`), `Draft` (Tiefgang), `TurnRadius`, `Compartments` (Liste mit Trefferanteil und Wirkung), `Generation` (`Modern`/`ColdWar`/`Veteran`, §1.8: ändert Sensorreichweite, Waffenmischung, Besatzungsstärke und Trefferschwelle).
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
| B-M8 Abschluss der ersten Stufe | Seeminen (optional), Lastfall **Naval** (Landung mit Schiffsunterstützung), Doku | Tag `sea` |

Zweite Stufe (Entscheidung §9 Nr. 8), erst nach B-M8:

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| B-M9 Großkampfschiffe | Zerstörer und Kreuzer (Senkrechtstartanlage, Flottenluftverteidigung), **Generation** `Modern`/`ColdWar`/`Veteran`, reaktiviertes Großkampfschiff als Feuerunterstützung (§1.8) | PIE: Kreuzer hält einen Flugabwehrschirm; Veteran beschießt die Küste |
| B-M10 Minenkrieg | Minenleger, Minenjagdboot, Seeminen auf dem Wasser, Räumen | PIE: Sperre vor dem Hafen wird geräumt |
| B-M11 Träger | Hubschrauber-, Drohnen- und leichter Flugzeugträger als Schiffe; Start und Landung binden an Kapitel C | PIE: Hubschrauberwelle startet vom Hubschrauberträger |
| B-M12 Hilfsschiffe | Versorger, Werkstatt-, Hospital-, Bergungsschiff, Aufklärungsschiff an Kapitel P6 | PIE: Fregatte betankt auf See, Verwundete auf das Hospitalschiff |

## 6. Leistung

- Wenige Schiffe; teuer sind Radar/Sonar-Abfragen → gestaffelt (1–2 Hz), Luft-/Seeziele in eigener kleiner Liste.
- Flugkörper und Torpedos als Projektilliste.
- Budget-Vorschlag: Lastfall **Naval** ≤ 8 / ≤ 12 ms.

## 7. Abgrenzung

- Große Seegebiete, Hochsee: Phase 7. Flottenflugzeugträger nur außerhalb der Karte (Quelle der Luftunterstützung, Kapitel C); Hubschrauber-, Drohnen- und leichter Flugzeugträger sind als Schiffe spielbar und gehören zu Kapitel B (Entscheidung §9 Nr. 9), ihre Luftfahrzeuge zu Kapitel C; Umsetzung in B-M11. Bordhubschrauber nutzt Kapitel C (Reihenfolge B vor C: zunächst vorhandener Transporthubschrauber als Platzhalter).

## 8. Offene Entscheidungen

1. **Küstenübungskarte** neu anlegen (Python-Skript, Landschaft mit Meer) – ja? Größe 4×4 km ausreichend?
2. **Seegang:** weglassen oder als einfache Stufe (ruhig/mittel/rau je Szenario)?
3. **Schiffe sinken lassen** mit Besatzung im Wasser (Rettung) oder nur „Totalverlust“ wie Fahrzeuge?
4. **Seeminen** aufnehmen?
5. **U-Boot** auf der Übungskarte sinnvoll (sehr klein für ein U-Boot) oder erst mit Phase 7, hier nur vorbereitet?
6. **Fregatte/Korvette:** beide oder zunächst eine (Korvette passt besser zur Kartengröße)?
Die Fragen 7–10 sind am 2026-10-21 entschieden – siehe §9.

## 9. Getroffene Entscheidungen (2026-10-21)

| Nr. | Frage | Entscheidung | Folge im Konzept |
|---|---|---|---|
| 7 | Historische Klassen | **Weglassen**, keine Epochen-Erweiterung. Aber: alte Schiffe stehen real noch im Dienst (USS *Missouri* im Golfkrieg 1991). Daher **Generation** (`Modern`/`ColdWar`/`Veteran`) als Eigenschaft jeder Klasse und ein **reaktiviertes Großkampfschiff** als Variante des Feuerunterstützungsschiffs. | §1.8 neu gefasst, §3 Feld `Generation`, B-M9 |
| 8 | Umfang der ersten Stufe | **Ja:** B-M1 … B-M8 wie in §5. Zerstörer, Kreuzer, Träger, Minenkrieg, Hilfsschiffe und das reaktivierte Großkampfschiff erst als **B-M9 ff.** | §5 um B-M9 … B-M12 ergänzt |
| 9 | Träger | **Kapitel B**, soweit sie im Wasser liegen: Hubschrauber-, Drohnen- und leichter Flugzeugträger sind Schiffe in Kapitel B, ihre Luftfahrzeuge sind Kapitel C. Der Flottenflugzeugträger bleibt außerhalb der Karte und damit reine Quelle der Luftunterstützung (Kapitel C). | §1.5, §7, B-M11 |
| 10 | Hilfsschiffe | **Ja**, Versorger, Werkstatt- und Hospitalschiff docken an Kapitel P6 (Logistik) an: schwimmendes Depot, Betankung auf See, Instandsetzungsplatz, Verwundetensammelstelle. | §1.7, B-M12 |

**Offen bleiben die Fragen 1–6 in §8** (Küstenübungskarte, Seegang, Sinken mit Besatzung im Wasser, Seeminen, U-Boot jetzt oder später, Fregatte und Korvette beide).
