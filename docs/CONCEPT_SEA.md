# CONCEPT_SEA.md – Kapitel B: Seestreitkräfte (Fahrzeugtypen)

Stand: 2026-10-26. **Detailkonzept, alle Entscheidungen getroffen (§9 Spiel, §10 Technik); umsetzungsreif.** Begonnen wird aber erst nach einer weiteren Runde Korrekturen und Spielertests (Benutzer 2026-10-24). Typenkatalog nach der Liste des Benutzers (2026-10-20) zusammengefasst (§1). Grundlage: `docs/CONCEPT_FORCES.md` §3 und §9 (U-Boote ja, auf heutiger Kartengröße stark vereinfacht). Vorhanden: Patrouillenboot, Wasserwege, Anlegen, Wasserflächen (Untergrund `Water`).

**Kartenproblem:** Die heutigen Karten haben nur kleine Gewässer. Kapitel B bekommt eine eigene **Küstenübungskarte** mit **4 × 4 km** Seeraum, Strand, Hafen und Flussmündung (Entscheidung §9 Nr. 1, B-M1). Die volle Wirkung (U-Boote, weite Seewege) erst mit der großen Karte (Kapitel W / Phase 7). Alle Typen generisch und als Platzhalter.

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
- **Seegang in drei Stufen** je Szenario (Entscheidung §9 Nr. 2): `Calm`, `Moderate`, `Rough` – wie Wind und Tageszeit eine
  Szenario-Einstellung. Wirkung: Geschwindigkeitsfaktor (1,0 / 0,85 / 0,6), Streuungsaufschlag der Schiffsgeschütze und
  Bordwaffen (1,0 / 1,3 / 2,0), Kleinfahrzeuge stärker betroffen als große Schiffe (Faktor nach Länge), Anlanden bei `Rough`
  nur an geschützten Abschnitten. Keine Wellendarstellung, kein Rollen des Rumpfes (reine Rechengröße).

### 2.2 Anlanden
- Befehl „Anlanden“: Ziel ist ein **Strandabschnitt** (Uferlinie mit flachem Wasser); Boot fährt auf, öffnet die Rampe, Fahrzeuge und Soldaten verlassen es (wie Absitzen), Boot legt wieder ab.
- Landungsschiff: setzt Landungsboote ab (Fahrzeug im Fahrzeug, Laderaum Phase 6 erweitert um Fahrzeuge), Hubschrauber starten vom Deck.
- Hafen: Anlegen an Kais, Laden/Entladen wie Depot.

### 2.3 Schiffsschaden
- Abteilungen statt einer Panzerungshülle: Treffer schaden **Antrieb**, **Waffen**, **Sensoren**, **Rumpf** (Wassereinbruch). Rumpfschaden → Krängung, Geschwindigkeit sinkt, über Schwelle **sinkt** das Schiff (Zeit).
- **Besatzung im Wasser** (Entscheidung §9 Nr. 3): Beim Sinken verlässt die Besatzung das Schiff – die Soldaten werden am Ort
  abgesetzt, schwimmen (Zustand `InWater`: keine Waffenwirkung, langsam, Ermüdung), treiben mit und gelten nach einer Frist
  als ausgefallen, wenn sie niemand aufnimmt. Jedes Schiff und Boot kann Schiffbrüchige aufnehmen (wie Aufsitzen),
  Hubschrauber mit Winde ebenso (Kapitel C); das Bergungs- und das Hospitalschiff (§1.7) sind dafuer gedacht. Verluste
  zählen wie Gefallene, Gerettete bleiben dem Verband erhalten.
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
  **Erst mit der großen Karte** (Entscheidung §9 Nr. 5): Die Übungskarte mit 4 × 4 km Seeraum ist für U-Boot-Krieg zu klein.
  In der ersten Stufe wird nur vorbereitet – Tauchtiefe als Feld, Sonar als Sensorart, Torpedo als Waffe; die Jagd-U-Boote
  selbst kommen mit Kapitel W/Phase 7 (B-M13).

### 2.6 Seeminen
Aufgenommen (Entscheidung §9 Nr. 4): Ankertau- und Grundminen als Minenfeld auf dem Wasser – dasselbe Modell wie die
Landminen aus dem Pionierkapitel (Wissen um das Feld, Auslösewahrscheinlichkeit je Durchfahrt, Räumen, Gassen), nur mit
Tiefgang statt Bodendruck: Grundminen treffen nur Schiffe mit großem Tiefgang, Ankertauminen jedes Schiff. Gelegt werden sie
in der ersten Stufe von Booten und Hubschraubern (B-M7), der Minenleger und das Minenjagdboot folgen in B-M10.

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
| B-M7 Seeminen und Sonar | Seeminenfelder auf dem Wasser (legen, auslösen, räumen, Gassen), Sonar als Sensorart, Torpedo als Waffe (Vorbereitung U-Boot) | PIE: Boot läuft auf eine Sperre, geräumte Gasse ist sicher |
| B-M8 Abschluss der ersten Stufe | Seegangsstufen im Szenario, Lastfall **Naval** (Landung mit Schiffsunterstützung bei mittlerem Seegang), Doku | Tag `sea` |

Zweite Stufe (Entscheidung §9 Nr. 8), erst nach B-M8:

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| B-M9 Großkampfschiffe | Zerstörer und Kreuzer (Senkrechtstartanlage, Flottenluftverteidigung), **Generation** `Modern`/`ColdWar`/`Veteran`, reaktiviertes Großkampfschiff als Feuerunterstützung (§1.8) | PIE: Kreuzer hält einen Flugabwehrschirm; Veteran beschießt die Küste |
| B-M10 Minenkrieg | Minenleger, Minenjagdboot, Seeminen auf dem Wasser, Räumen | PIE: Sperre vor dem Hafen wird geräumt |
| B-M11 Träger | Hubschrauber-, Drohnen- und leichter Flugzeugträger als Schiffe; Start und Landung binden an Kapitel C | PIE: Hubschrauberwelle startet vom Hubschrauberträger |
| B-M12 Hilfsschiffe | Versorger, Werkstatt-, Hospital-, Bergungsschiff, Aufklärungsschiff an Kapitel P6 | PIE: Fregatte betankt auf See, Verwundete auf das Hospitalschiff |
| B-M13 U-Boote (mit der großen Karte) | Tauchen, Sonar-Wahrnehmung, U-Jagd durch Fregatte und Geleitboot; erst mit großem Seeraum (Kapitel W / Phase 7) | PIE: U-Boot versenkt ein ungeschütztes Schiff und wird gejagt |

## 6. Leistung

- Wenige Schiffe; teuer sind Radar/Sonar-Abfragen → gestaffelt (1–2 Hz), Luft-/Seeziele in eigener kleiner Liste.
- Flugkörper und Torpedos als Projektilliste.
- Budget-Vorschlag: Lastfall **Naval** ≤ 8 / ≤ 12 ms.

## 7. Abgrenzung

- Große Seegebiete, Hochsee: Phase 7. Flottenflugzeugträger nur außerhalb der Karte (Quelle der Luftunterstützung, Kapitel C); Hubschrauber-, Drohnen- und leichter Flugzeugträger sind als Schiffe spielbar und gehören zu Kapitel B (Entscheidung §9 Nr. 9), ihre Luftfahrzeuge zu Kapitel C; Umsetzung in B-M11. Bordhubschrauber nutzt Kapitel C (Reihenfolge B vor C: zunächst vorhandener Transporthubschrauber als Platzhalter).

## 8. Offene Entscheidungen

Keine mehr – die zehn Spielfragen sind in §9 beantwortet, die technischen Weichen in §10.

## 9. Getroffene Entscheidungen (2026-10-21)

| Nr. | Frage | Entscheidung | Folge im Konzept |
|---|---|---|---|
| 1 | Küstenübungskarte | **Ja**, eigene Karte mit 4 × 4 km Seeraum, Strand, Hafen, Flussmündung. | B-M1 |
| 2 | Seegang | **Drei Stufen** je Szenario (ruhig/mittel/rau): Geschwindigkeits- und Streuungsfaktor, Kleinfahrzeuge stärker betroffen; keine Wellendarstellung. | §2.1, B-M1/B-M8 |
| 3 | Sinkende Schiffe | **Ja**, mit Besatzung im Wasser: Schiffbrüchige schwimmen, können von Schiffen und Hubschraubern aufgenommen werden, sonst Ausfall nach einer Frist. | §2.3, B-M4 |
| 4 | Seeminen | **Ja**, als Minenfeld auf dem Wasser nach dem Modell der Landminen (Tiefgang statt Bodendruck). | §2.6, B-M7, B-M10 |
| 5 | U-Boot | **Erst mit der großen Karte** – 4 × 4 km sind zu klein. In der ersten Stufe nur vorbereitet (Tauchtiefe, Sonar, Torpedo), Boote als **B-M13**. | §2.5, §5 |
| 6 | Fregatte und Korvette | **Beide** – Korvette küstennah mit Feuerunterstützung, Fregatte mit Flugabwehr und Bordhubschrauber. | §1.3, B-M4/B-M6 |
| 7 | Historische Klassen | **Weglassen**, keine Epochen-Erweiterung. Aber: alte Schiffe stehen real noch im Dienst (USS *Missouri* im Golfkrieg 1991). Daher **Generation** (`Modern`/`ColdWar`/`Veteran`) als Eigenschaft jeder Klasse und ein **reaktiviertes Großkampfschiff** als Variante des Feuerunterstützungsschiffs. | §1.8 neu gefasst, §3 Feld `Generation`, B-M9 |
| 8 | Umfang der ersten Stufe | **Ja:** B-M1 … B-M8 wie in §5. Zerstörer, Kreuzer, Träger, Minenkrieg, Hilfsschiffe und das reaktivierte Großkampfschiff erst als **B-M9 ff.** | §5 um B-M9 … B-M13 ergänzt |
| 9 | Träger | **Kapitel B**, soweit sie im Wasser liegen: Hubschrauber-, Drohnen- und leichter Flugzeugträger sind Schiffe in Kapitel B, ihre Luftfahrzeuge sind Kapitel C. Der Flottenflugzeugträger bleibt außerhalb der Karte und damit reine Quelle der Luftunterstützung (Kapitel C). | §1.5, §7, B-M11 |
| 10 | Hilfsschiffe | **Ja**, Versorger, Werkstatt- und Hospitalschiff docken an Kapitel P6 (Logistik) an: schwimmendes Depot, Betankung auf See, Instandsetzungsplatz, Verwundetensammelstelle. | §1.7, B-M12 |

Damit ist Kapitel B entschieden und umsetzungsreif; die erste Stufe umfasst B-M1 … B-M8, die zweite B-M9 … B-M13.


## 10. Technische Entscheidungen (2026-10-24)

Vor B-M1 gestellte Fragen zur Umsetzung; Antworten des Benutzers.

| Nr. | Frage | Entscheidung | Folge im Konzept |
|---|---|---|---|
| 1 | Meer in der Weltbeschreibung | **Meeresspiegel je Karte** (`SeaLevel`), Wassertiefe = Meeresspiegel − Höhenfeld. Keine zweite Datenschicht: der Meeresboden steht im Relief. **Gilt ausdrücklich auch für Flüsse** – jedes Gewässer hat damit eine Tiefe, und die Tiefe entscheidet über die Befahrbarkeit: flache Flüsse nehmen nur Boote mit kleinem Tiefgang (und Landfahrzeuge können sie furten), tiefere tragen größere Boote, sperren dafür das Durchfahren an Land. | §2.1, §2.6, B-M1/B-M2 |
| 2 | Küstenkarte | **Generator** (Kapitel W) um eine Küste erweitern: Meer an einer Kartenseite, Strand, Flussmündung, Hafen. Keine hand gebaute Karte. Dabei kommt **Strand** als neue Untergrundart (gelb) in die Flächenkarte – damit ist der offene Punkt aus dem Spieltest („gelb Strand“) erledigt. | B-M1, `docs/CONCEPT_WORLD.md` §19 |
| 3 | Größe des Seeraums | **8 × 8 km aufwärts** statt der in §9 Nr. 1 genannten 4 × 4 km – Schiffe bleiben im Maßstab 1:1 (Fregatte 140 m, Wendekreis rund 500 m), dafür braucht der Seeraum Platz. Die große Karte (W-M3) kann es. | §9 Nr. 1 erweitert, B-M1 |
| 4 | Eigener Schiffsspeicher? | **Nein** – Schiffe sind Fahrzeuge im vorhandenen `FMilVehicleStore` (Kategorie `Water`) mit neuem Bewegungsmodell (Trägheit, Wendekreis, Tiefgang, Seegang) und Abteilungsschaden als Zusatzdaten. Sichtbarkeit, Waffen, Schaden, Besatzung, Auswahl und Fahrzeugliste gelten damit sofort. | §3 |
| 5 | Besatzung | **Nur zahlenmäßig**, nicht als einzelne Soldaten gerechnet: eine Besatzungsstärke je Schiff, die Verluste nimmt (Treffer, Sinken) und Leckabwehr, Geschwindigkeit und Waffenbedienung bestimmt. Echte Soldaten entstehen erst, wenn jemand **absitzt** – eingeschiffte Landtruppen beim Anlanden, Bordtrupps beim Einsatz. Schiffbrüchige der reinen Schiffsbesatzung bleiben eine Zahl (Gerettete/Verluste), abgesetzte Landtruppen sind echte Soldaten. | §2.3, §3 |
| 6 | Seenavigation | **Eigenes Wasser-Kostenraster** (wie die Fernwegplanung aus W-M3), Tiefgang sperrt zu flache Zellen; kein Navmesh-Agent „Ship“. | §2.1 |
| 7 | Darstellung | **Platzhalter** (Quader auf einer Wasserebene, `M_WaterPlaceholder`). Das Water-Plugin der Engine bleibt wie Landscape und World Partition einer späteren Optikstufe vorbehalten. | §7 |
| 8 | Reihenfolge | **Weder B noch S zuerst:** vor Kapitel B kommen noch einmal **Korrekturen und Spielertests** (Benutzer 2026-10-24). | `docs/ROADMAP.md` |

Damit ist auch die Umsetzung entschieden. Offen bleibt nur der Zeitpunkt: zuerst Korrekturen aus den Spieltests.


## 11. Ergebnis B-M1 (2026-10-25): Küste, Wassertiefe, Tiefgang und Seegang

**Ziel:** Eine Küste, auf der Schiffe fahren können – mit Wassertiefe, Tiefgang und Seegang.

| Datei | Inhalt |
|---|---|
| `MilWorldDescription.h/.cpp` | `SeaLevel` je Karte, `HasSea()`, `WaterDepthAt(Ort)` |
| `MilWorldGenerator.h/.cpp` | Küstenparameter (`SeaFraction`, `SeaDepthMeters`, `BeachWidthMeters`), Relief und Flächen der Küste, Bericht (`SeaCells`, `BeachCells`, `SeaLevelCm`) |
| `MilVehicleDefinition.h` | `DraftCm` (Tiefgang) |
| `MilVehicleMovementSubsystem` | Wasserweg beachtet den Tiefgang, Seegang bremst |
| `MilScenarioSetup.h` / `MilScenarioSubsystem` | `EMilSeaState` als Szenario-Einstellung, `SeaStateSpeedFactor` |
| `MilWorldPreview.cpp` | Strandfarbe (sandgelb) |
| `MilSeaTests.cpp` | **neu** – `MilSim.Core.Sea.Coast`, `MilSim.Core.Sea.SeaState` |

**Wassertiefe ohne zweite Datenschicht** (Entscheidung §10 Nr. 1). Am Meer ist die Tiefe der Abstand zum
Meeresspiegel – der Meeresboden steht im Relief. An Flüssen und Seen gibt es keinen eigenen Spiegel; dort wird er
aus der **niedrigsten Uferhöhe ringsum** geschätzt (das Bett ist ins Höhenfeld geschnitten, also ist die Uferhöhe
der Wasserspiegel). Findet sich in vier Ringen kein Ufer – breiter Fluss, großer See –, gilt eine Mindesttiefe von
1,5 m. Damit hat **jedes** Gewässer eine Tiefe, wie gefordert.

**Küste aus dem Generator** (Entscheidung §10 Nr. 2). Das Meer liegt im Westen, die Küstenlinie ist mit einer
Rauschwelle gebrochen, damit sie nicht schnurgerade verläuft. Der Meeresboden fällt **überlinear** ab
(`Tiefe = Höchsttiefe · Abstand^1,8`): Vor dem Strand liegt ein breiter flacher Saum zum Anlanden, das tiefere
Fahrwasser beginnt weiter draußen. Die ersten 1,2 m über dem Wasser werden **Strand**
(`MilSim.Surface.Beach`, sandgelb) – damit ist auch der offene Punkt „gelb Strand" aus dem Spieltest erledigt.
Messwerte einer 4 × 3 km-Karte mit einem Drittel Meer: 14 182 Meereszellen, 888 Strandzellen, Tiefe draußen 28 m,
Erzeugung 0,9 s.

**Tiefgang** (`DraftCm`): Die Wegsuche über Wasser nimmt nur Zellen, in denen das Wasser tief genug ist. Im Test
erreicht ein Boot mit 0,4 m Tiefgang 38 Zellen Richtung Ufer, ein Schiff mit 3 m nur 32.

**Seegang** (Entscheidung §9 Nr. 2): drei Stufen als Szenario-Einstellung. Geschwindigkeitsfaktor ruhig 1,0 /
mittel 0,85 / rau 0,6; kleine Boote trifft es stärker (ab 500 t gilt der Grundwert, ein 2-t-Schlauchboot verliert
noch einmal die Hälfte des Abzugs: rau 0,4). Streuung der Bordwaffen folgt mit B-M4, Anlanden bei rauer See mit B-M3.

**Noch nicht in B-M1:** eigene Küstenkarte als Asset (die Küste entsteht über den Generatorparameter, im Menü als
„Küste" wählbar – ein fertiges `L_World_Coast` gibt es noch nicht), Hafen und Flussmündung, Wendekreis und Trägheit
der großen Schiffe (bisher gilt der Wendekreis der Fahrzeugbewegung), Anlanden über eine Rampe (B-M3).


## 12. Ergebnis B-M2 bis B-M8 (2026-10-25)

### B-M2 Kleinfahrzeuge, Übersetzen und Anlanden

- **Schlauchboot** (1 Bootsführer, 6 Mitfahrer, 30 cm Tiefgang) und **Sturmboot** (1 + 10, 60 cm, schneller) als
  Platzhalterfahrzeuge.
- **Befehl „Anlanden"** (`MilSim.Command.Beach`): Das Boot fährt zur Wasserstelle, die dem Ziel an Land am nächsten
  liegt – wie dicht es herankommt, entscheidet der Tiefgang –, richtet sich zur Küste aus und setzt dort ab. Der
  Bootsführer bleibt an Bord, damit das Boot zurückfahren kann. Den Ausstiegspunkt an Land sucht die vorhandene
  Logik aus P5-M6 (nächste Landzelle, auf das Infanterie-Navmesh projiziert).

### B-M3 Amphibische Landung

- **Fahrzeugdeck**: `VehicleBays` und `MaxVehicleWeightTons` an der Fahrzeugdefinition, `Carrier` im Fahrzeugzustand.
  Ein geladenes Fahrzeug fährt nicht selbst, steht auf dem Träger und kommt über `UnloadVehicles` vor der Rampe
  heraus (und fährt von dort zum Ziel weiter).
- **Landungsboot** (20 Mitfahrer **oder** ein Fahrzeug bis 30 t, 1,2 m Tiefgang).
- **Schwimmpanzer**: `bAmphibious` am Landfahrzeug – es fährt im Wasser weiter, mit 30 % der Landgeschwindigkeit.
  Ein Kampfpanzer kann das nicht und ist mit seinem Gewicht auch für das Landungsboot zu schwer (im Test geprüft).

### B-M4 Schiffsschaden und Besatzung

Neues `UMilSeaSubsystem`. Ein Schiff geht **nicht an Lebenspunkten** unter, sondern an **Wassereinbruch**:

- Ein beschädigter Rumpf nimmt laufend Wasser (0,012/s bei ganz zerschossenem Rumpf), die Besatzung hält mit
  **Leckabwehr** dagegen (0,008/s bei voller Mannschaft). Ein halbes Leck hält die Besatzung also, ein volles nicht.
- Über der Schwelle **sinkt** das Schiff in 60 s; danach ist es zerstört und die Besatzung treibt im Wasser.
- **Schiffbrüchige** halten sich 5 min über Wasser; wer bis dahin nicht aufgenommen ist, zählt als Verlust
  (Entscheidung §9 Nr. 3). `RescueFrom` nimmt sie auf.
- **Besatzung nur zahlenmäßig** (Entscheidung §10 Nr. 5): `CrewComplement` je Schiff (Korvette 60, Fregatte 150,
  Landungsschiff 120); Sitze gibt es nur für die wenigen spielbaren Plätze (Kommandant, Rudergänger, Geschütz).
- Im Test sinkt eine Korvette mit zerschossenem Rumpf nach rund fünf Minuten und hinterlässt Schiffbrüchige, ein
  unbeschädigtes Schiff daneben nimmt kein Wasser.

### B-M5 Flugkörper, Radar, Nahbereichsabwehr, Täuschkörper

- `FMilShipDefenseParams` je Schiff: **Nahbereichsabwehr** (Wahrscheinlichkeit, den anfliegenden Flugkörper
  abzuschießen), **Täuschkörper** (Vorrat und Ablenkwahrscheinlichkeit), **Seeradar** und **Sonar**.
- Der vorhandene Lenkflugkörper-Schritt (A-M4/C-M1) fragt bei einem Wasserziel zuerst die Nahbereichsabwehr, dann
  die Täuschkörper – abgeschossene Flugkörper zählt `NumInterceptedMissiles`.

### B-M6 Landungsschiff und Fregatte

- **Fregatte**: Besatzung 150, Nahbereichsabwehr 60 %, 12 Täuschkörper, Radar 80 km, **Sonar** 6 km,
  Hubschrauberdeck, 4,5 m Tiefgang.
- **Landungsschiff**: 4 Plätze im Dock bis 100 t (ein Landungsboot passt hinein), 20 Mann Landungstruppe,
  Hubschrauberdeck, Besatzung 120.
- Der Tiefgang staffelt sich über alle Typen: Schlauchboot 0,3 m < Sturmboot 0,6 < Landungsboot 1,2 < Korvette 3,0 <
  Fregatte 4,5.

### B-M7 Seeminen und Sonar

- **Seeminensperre** (`AddNavalMinefield`): dasselbe Modell wie die Landminen (Dichte, Auslösung je Fahrstrecke,
  Räumen, Gassen, Kenntnis je Fraktion), nur mit **Tiefgang statt Bodendruck** (Entscheidung §9 Nr. 4):
  Grundminen wirken erst ab einem Mindesttiefgang, Ankertauminen treffen jedes Boot. Landminen treffen weiterhin
  nur Landfahrzeuge und umgekehrt.
- **Sonar**: Schiffe mit Sonar klären Seeminensperren in Reichweite auf; danach kennt die eigene Seite sie.

### B-M8 Abschluss

- **Seegang** ist eine Szenario-Einstellung (B-M1), der **Lastfall Naval** nutzt mittleren Seegang.
- **Lastfall Naval** (`MilSimPerf.Stress.Naval_5000`): Landgefecht plus Seekrieg – ein Küstenstreifen hinter der
  Front von Seite 0, je Seite ein Kampfschiff, vier Landungsboote laufen die Küste an, zwei Seeminensperren im
  Fahrwasser. Gemessen **4,71 ms Mittel / 7,69 ms p99** bei 5 040 Soldaten (Budget ≤ 8 / ≤ 12 ms).

### Bekannte Grenzen am Ende der ersten Stufe

- Es gibt **keine eigene Küstenkarte als Asset**; die Küste entsteht über den Generatorparameter `SeaFraction`.
  Hafen, Kai und Flussmündung fehlen.
- **Schiffsgeschütz und Feueranforderung** nutzen die vorhandenen Waffen- und Feuerunterstützungssysteme; eigene
  Schiffsgeschütze mit großer Reichweite und eigene Seezielflugkörper sind als Waffen **noch nicht angelegt** –
  B-M5 liefert bisher die **Abwehr**, nicht die Angriffswaffe.
- **Torpedo und U-Boot** sind wie entschieden erst für die zweite Stufe vorgesehen (B-M13).
- Der **Wendekreis** großer Schiffe ist gesetzt (Korvette 250 m, Fregatte 450 m), aber es gibt kein eigenes
  Trägheitsmodell – es gilt die normale Fahrzeugbewegung.
- Das **Hubschrauberdeck** ist bisher nur eine Eigenschaft; Starten und Landen an Bord laufen über Kapitel C.
- Das **Laderaum-Laden von Fahrzeugen** gibt es als Funktion (`LoadVehicle`/`UnloadVehicles`), aber **ohne Befehl in
  der Oberfläche**.


## 13. Seewaffen nachgezogen und zweite Stufe B-M9 bis B-M13 (2026-10-26)

### Nachgezogen: die Waffen zur See

Am Ende der ersten Stufe fehlten die **Angriffswaffen** – es gab nur die Abwehr. Jetzt gibt es drei Waffen und
ihre Munition (alles Platzhalter):

| Waffe | Reichweite | Eigenschaft |
|---|---|---|
| Schiffsgeschütz 76/127 mm | 16 km | direkt gegen Seeziele **und** Steilfeuer an Land (Feueranforderung, Splitterwirkung 12 m) |
| Seezielflugkörper | 80 km | gelenkt, feuern und vergessen, Mindestschussweite 500 m |
| Torpedo | 12 km | gelenkt, langsam (40 m/s), schwerster Rumpfschaden |

Die Bedrohungsart für Bauwerke ist eingeordnet: Das Schiffsgeschütz wirkt wie **Steilfeuer**, Flugkörper und
Torpedo wie **Panzerabwehr**. Korvette (Geschütz, 4 Flugkörper) und Fregatte (Geschütz, 8 Flugkörper, 6 Torpedos)
tragen sie.

### B-M9 Großkampfschiffe und Generation

- **Zerstörer** (Besatzung 250, Radar 120 km, Sonar 9 km, 32 Startzellen, 2 Bordhubschrauber) und **Kreuzer**
  (400, Radar 180 km, 64 Startzellen) als schwimmender Flugabwehrschirm.
- **Generation** (`EMilShipGeneration`, Entscheidung §9 Nr. 7): `Modern` / `ColdWar` / `Veteran` als Eigenschaft
  jeder Klasse. Sie wirkt als Faktor auf die Sensorreichweite (1,0 / 0,7 / 0,45).
- **Reaktiviertes Großkampfschiff**: drei schwere Türme für die Feuerunterstützung, Besatzung 1 500, aber nur
  30 km Radar mal 0,45 – die alte Anlage sieht wenig. Genau die Lesart, die du vorgegeben hattest: keine
  Epochen-Erweiterung, sondern ein alter Veteran im heutigen Dienst.

### B-M10 Minenkrieg

- **Minenleger** mit 100 Seeminen an Bord: `LayNavalMines` legt daraus eine Sperre (höchstens 40 je Sperre) und
  zieht sie vom Vorrat ab.
- **Minenjagdboot** (Sonar, Räumgerät): `HuntNavalMines` räumt die Sperre, in der es steht – 0,25 Minen je Sekunde,
  Bruchteile sammeln sich. Die Dichte der Sperre sinkt mit jeder geräumten Mine, die eigene Seite kennt sie danach.
  Ein Schiff ohne Räumgerät räumt nichts (im Test geprüft).

### B-M11 Träger

- **Hubschrauberträger** (6 Flugdeckplätze), **Drohnenträger** (12) und **leichter Flugzeugträger** (10).
- `EmbarkAircraft` nimmt ein Luftfahrzeug an Bord (es fährt dann nicht selbst und steht auf dem Träger),
  `LaunchAircraft` lässt alle starten: Sie heben über dem Deck ab und fliegen zum Ziel. Das nutzt dieselbe
  Träger-Mechanik wie das Fahrzeugdeck aus B-M3.

### B-M12 Hilfsschiffe

Versorger (2 000 t Ladung – schwimmendes Depot), Werkstattschiff (`MilSim.Ability.Repair`), Hospitalschiff
(Verwundetentransport), Bergungsschiff (Schleppen) und Aufklärungsschiff (Radar 60 km). Sie docken über die
vorhandenen Fähigkeiten an die Logistik aus Phase 6 an – es war kein neuer Code nötig.

### B-M13 U-Boote

- **U-Boot**: taucht (`SetSubmerged`), Sonar 15 km – das beste im Katalog –, 18 Torpedos, keine Nahbereichsabwehr.
- **Getaucht** ist es für Sicht und Radar weg; `DetectSubmarines` findet nur mit Sonar und nur gegnerische Boote,
  mit der Reichweite nach Generation. Aufgetaucht ist es kein Sonarkontakt mehr.

### Bekannte Grenzen der zweiten Stufe

- Die **Senkrechtstartanlage** ist eine Waffenstation mit vielen Schuss, kein eigenes Startzellen-Modell;
  Flottenluftverteidigung heißt: Der Kreuzer schießt mit Flugkörpern auf Luftziele, es gibt keinen eigenen
  Schirm-Algorithmus über mehrere Schiffe.
- **Minen legen, räumen, Starten vom Deck und Tauchen** sind Funktionen des Seesubsystems **ohne Befehl in der
  Oberfläche** – im Spiel ruft sie bisher nur der Lastfall bzw. der Test.
- **U-Jagd** ist Ortung, kein eigenes Verhalten: Eine Fregatte wirft keine Wasserbomben und verfolgt den Kontakt
  nicht selbstständig.
- Die **Tauchtiefe** ist ein Schalter (getaucht/aufgetaucht), keine Tiefe in Metern; Periskoptiefe gibt es nicht.
- Hilfsschiffe sind **Ladung und Fähigkeiten**, kein eigenes Verfahren für Betanken auf See.
- Alle Schiffe bleiben **Platzhalterquader** mit Werten.
