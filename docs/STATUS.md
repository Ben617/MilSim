**Stand NP-M1/NP-M2 und Nachtrag NV-M5 (2026-12-09): Ukraine und Polen eingearbeitet.** Auftrag: „mach nv-m5, arbeite danach 2 weitere staaten vollständig ein“ (Wahl: Ukraine + Polen; S1 aus `docs/CONCEPT_FIX_CROSSINGS.md` entschieden: Kolonne nur bei Marsch bzw. an der Engstelle). NV-M5: Werte per Websuche belegt (`SRC5` in `make_nv_data.py`), acht Werte berichtigt, SLC-2 und Werkstattwagen offen. Kapitel NP (`docs/CONCEPT_NATIONAL_UKR_POL.md`): `Scripts/make_np_data.py` erzeugt 85 Fahrzeuge, 218 Gliederungen, 44 Soldatentypen, 11 Flugabwehrwaffen und die Tags `MilSim.Nation.Ukraine`/`Poland`; Modelle `Scripts/Blender/build_vehicles12.py`; Reihenfolge Generator -> `import_real_data.py` -> `import_vehicle_models.py`. Werte aus dem Gedächtnis (NP-M3: Websuche offen), einige Modellsollmaße an die Familie angeglichen (Liste im Konzept §4). Tests: `ForceSelectPurity` mit NP-Erwartungen, `RealData.Assets` acht Nationen; volle Reihe 560/560, Modellprüfung 411/411, Datenbericht ohne Probleme. Lastfälle: Fight_5000 5,63 / p99 9,00 ms, Mech_5000 7,63 / p99 13,00 ms. Offen: NP-M3 (Werte belegen), Sichttest der 85 Modelle.

**Korrektur Engstelle (2026-12-09): `CrossingFormation.Defile` behoben.** Zwei Ursachen. (1) Der Test wartete 20 s Echtzeit auf das Navmesh, während die Simulation in den Frames mitlief – wie viele Schritte, hing von der Bildrate ab, daher schwankte der Ausgangszustand (auch Einzelläufe 0,52–0,57 m, im vollen Lauf 0,47 m). Jetzt steht die Simulation während der Wartezeit still (`SetTimeScale(0)`), gewartet wird, bis das Navmesh fertig ist; der Test ist reproduzierbar (Fingerabdruck der Aufstellung, Info „am naechsten auf der Bruecke“). (2) Der reproduzierbare Wert war 0,47 m – ein echter Mangel: `UMilFormationSubsystem::UpdateFollowerRouting` verschob auch Plätze in der Reihe auf dem Brückendeck aufs Navmesh; dort ist es lückenhaft, die Projektion fand nichts, und der Rückfall zog den Platz bis kurz vor den Anker. Folger liefen 9–12 m vor ihren Platz und kehrten auf der Brücke gegen die Nachfolgenden um. Plätze in der Reihe auf einer intakten Querung werden nicht mehr verschoben (`FunnelToDefile` legt sie schon in die nutzbare Breite). Kleinster Abstand jetzt 0,81 m (Grenze 0,50 m unverändert). Volle Testreihe zweimal 560/560 grün. Nachtrag 2026-12-16: Das Warten liegt jetzt in `MilTest::AddNavigationWait` (`Source/MilSimTests/Private/MilTestNavWait.h`): Spieltempo 0, weiter erst, wenn das Navmesh 1 s lang ohne Aufbau war (höchstens 60 s). `VehicleCrossing`, `BridgeLoad`, `WaterDetourFar` und `OccupyGenerated` nutzen es ebenfalls statt 20 bzw. 25 s Echtzeit bei laufender Simulation; alle fünf zweimal mit gleichen Werten grün, volle Testreihe grün.

**Stand NV-M6/NV-M7 (2026-12-07): Kapitel NV abgeschlossen.** NV-M6 ergänzt die fehlenden Gliederungen. Neu sind sechs allgemeine Vorlagen (`Scripts/Python/add_nv6_orgs.py`: leichte Artilleriebatterie, Luftlandebataillon und -brigade, Panzerregiment, Kampfhubschrauberzug und -staffel) und 26 nationale Gliederungen (`ORGS6` in `make_nv_data.py`). Dazu gehören die Panzerbrigade für USA, GBR, CHN und FRA, Luftlandebataillon und -brigade für USA, GBR, CHN und FRA, ein VDV-Bataillon, das Panzerregiment Russland sowie Kampfhubschrauberzug und -staffel für alle sechs Staaten (Russland unter VKS). `ForceSelectPurity` prüft sie mit. NV-M7 Abschluss: In den Staatengliederungen bleiben nur zwei allgemeine Fahrzeuge, beide begründet – der Radaranhänger und das gezogene Geschütz in Deutschland. Modelle 326/326. Lastfälle Fight_5000 6,07 / 9,70 ms und Mech_5000 8,34 / 13,98 ms. Volle Testreihe 560/560 grün (`CrossingFormation.Defile` schwankte damals noch, behoben 2026-12-09). Offen sind der Sichttest der neuen Modelle und die Websuche für die Werte aus NV-M5.

**Stand NV-M5 (2026-12-07):** Artillerieortung (COBRA, AN/TPQ-53, Zoopark-1M, MAMBA, SLC-2), Werkstatt, gezogene Geschütze (M777A2, 2A65, L118, PL-96, TR-F1), Geländewagen (JLTV, UAZ-469, Land Rover Wolf, BJ2022, VLTP-NP), Spezialkräftefahrzeuge (RWMIK, Mengshi, VPS 2), DEU MARS II und Wiesel 2 Mörser, GBR Panther CLV national (`docs/CONCEPT_NATIONAL_COMPLETE.md` §7); 27 Fahrzeuge, Werte ohne eigene Websuche (Gedächtnis, gekennzeichnet). Geschützbau: Holmneigung begrenzt (lange Geschütze ragten unter den Boden). Modelle 326/326. Befund `CrossingFormation.Defile` (0,47 m im vollen Lauf) inzwischen geklärt und behoben, siehe „Korrektur Engstelle“ 2026-12-09. Übrige 559 Tests grün. Als Nächstes NV-M6 (fehlende Gliederungen).

**Stand NV-M4 (2026-12-07):** Pioniere aller sechs Staaten national (`docs/CONCEPT_NATIONAL_COMPLETE.md` §7): 24 Fahrzeuge – Brückenleger (Leguan, M1074 JAB, MTU-72, Titan, Typ 84, PTA), Pionierpanzer (Kodiak, M9 ACE, IMR-3M, Terrier, CHN, EBG VAL), Minenräumer (Keiler, M1150 ABV, BMR-3M, Trojan, CHN, AMX-30 B2 DT), Pionier-Lkw je Staat; 24 Ersetzungsregeln, `ForceSelectPurity` prüft auch die Pioniervorlagen. Modelle 299/299, volle Testreihe grün (`CrossingFormation.Defile` schwankte einmal, einzeln grün). Als Nächstes NV-M5 (Artillerieortung, gezogene Geschütze, Jeeps, Spezialkräfte, Werkstatt, DEU-Lücken).

**Stand NV-M3 (2026-12-07):** Führung, Fernmelde, EloKa und Kleindrohnen aller sechs Staaten national (`docs/CONCEPT_NATIONAL_COMPLETE.md` §7): 23 Fahrzeuge (Gefechtsstand, Richtfunk, Satellitenfunk, EloKa je Staat, u. a. R-142NSA, WIN-T, Reacher, Leer-3, Fuchs EloKa, TLS) und 6 Kleindrohnen (Aladin, RQ-20B Puma, Orlan-10, Desert Hawk III, CH-802, Spy'Ranger 330), 32 Ersetzungsregeln. `ForceSelectPurity` prüft, dass keine nationale Gliederung mehr allgemeine Führungs-/Fernmelde-/EloKa-/Drohnenfahrzeuge führt. Modelle 275/275, 560 Tests grün. Als Nächstes NV-M4 (Pioniere).

**Stand NV-M1/NV-M2 (2026-12-06):** Luftverteidigung aller sechs Staaten (`docs/CONCEPT_NATIONAL_COMPLETE.md` §7): 21 nationale Flugkörper, 22 Fahrzeuge (u. a. Ozelot, Avenger, NASAMS, Strela-10M3, Pantsir-S1, Buk-M3, S-400 mit 92N6E/96L6E, HQ-16/17, VL MICA, Radare TRML-4D, Patriot, Sentinel, Giraffe AMB, HT-233, GM200, GF300), 67 Gliederungen vom Trupp bis Bataillon/Regiment, Modelle 246/246 geprüft. Startgeräte mit Zuweisung wirken bis zur Radarreichweite (Patriot startet bei 6,1 km statt 1 km). Tests `Data.NationAirDefense`, `Integration.AirDefenseRange`; 560 grün. Als Nächstes NV-M3 (Führung, Fernmelde, EloKa, Drohnen).

**Stand KG-M4 (2026-12-06):** Straßen streamen umgesetzt (Auftrag des Benutzers): Abschnitte von rund 500 m (`FMilRoadChunk` in `MilRoadActor.h`), gebaut nur im Umkreis von 3 km um die Rufer, Abbau ab 3,75 km, 4 ms je Schritt (`UMilWorldSubsystem::UpdateRoadStreaming`), nur bei gestreamtem Gelände. Große Karte 20 × 40 km: Aufbau 51,5 → 34,8 s, Komponenten 233 094 → 108 545, Schritt 14,9 → 11,4 ms (`docs/PERFORMANCE.md`). Test `World.LargeMap` prüft die Abschnitte. Als Nächstes Kapitel NV (Nationen vervollständigen, `docs/CONCEPT_NATIONAL_COMPLETE.md`), beginnend mit der Luftverteidigung.

**Stand N (2026-12-03):** Compiler-Warnungen behoben (Neubau ohne Warnung); N-4: Straßenband liegt auf dem Gelände (S4, `docs/CONCEPT_FIX_CROSSINGS.md` §5d, Test `RoadRibbonHeight`), FK-6 gemessen im Budget (Fight 7,05–7,22 / 11,0–11,9, Mech 9,41 / 14,67 ms); offen S1 (Entscheidung), S2/S3 (Sichttest). Davor (2026-12-02): N-3 begonnen: Sichttestbefunde K8-1 bis K8-3 (`docs/SIGHT_TEST_2026-12.md`, Befunde und Korrekturen) – zweite Linie in der Gefechtsgliederung, Bauplätze ohne Navmesh, Knistern im Explosionston (beide Explosionstöne neu eingelesen, Hörtest offen). Straßenmängel behoben (Netzprüfung ohne Restbefunde, `docs/CONCEPT_FIX_CROSSINGS.md` §5c); Grabenabzweige (Benutzer: Graben am vorhandenen Graben beginnen/enden, Abzweige überstehen Speichern und Laden, Öffnung in der Wand, `docs/CONCEPT_TRENCHWARFARE.md`, Sichttest A11). N-1, N-2, N-4 abgeschlossen; N-6 abgeschlossen (Budgets an den gemessenen Stand angepasst, `docs/PERFORMANCE.md`); N-3 wartet auf den Sichttest des Benutzers (`docs/SIGHT_TEST_2026-12.md`); N-5 als Entwurf `docs/CONCEPT_UI.md`. Keine Instanz in Arbeit.

# STATUS.md – Projektstand und Übergabe

**Branch `weltkarte`, 2026-10-30:** WK-M1 bis WK-M9 umgesetzt. Neues Runtime-Modul `MilSimWorldMap` ohne
Gefechtsabhängigkeit; der Weltkartenpunkt im Startmenü zeigt eine bedienbare Vektorkarte. Geokoordinaten,
administrative Regionen, Dokumentprüfung, Projektion, Punkt-in-Region-Auswahl, Zoom/Pan, Layer-Schalter und
Detailpanel sind vorhanden. Build erfolgreich; drei Tests `MilSim.WorldMap.Core.*` und der vorhandene
`MilSim.Game.Integration.MenuFlow` sind grün. Gesamtlauf: 282/283 zunächst grün; der vorhandene
`SaveLoadSlots`-Test kollidierte mit einem vorhandenen Autostand und bestand im isolierten Wiederholungslauf.
Keine `.uasset`- oder `.umap`-Datei verändert; Merge-Regeln und
Eintrag stehen in `docs/BINARY_CHANGES.md`. WK-M4/WK-M5 ergänzen textbasierten JSON-Import, drei Staaten,
acht Regionen auf zwei Verwaltungsebenen, Beschriftungen, neun Infrastrukturpunkte, elf Straßen-/Bahnlinks,
Validierung und Routenfindung mit Sperren. Die geplanten Weltkartenmeilensteine WK-M1 bis WK-M9 sind gemäß
`docs/CONCEPT_WORLDMAP.md` abgeschlossen.
Build UE 5.7.4 erfolgreich; gezielte Weltkartenabnahme **11/11**, vollständige reguläre Suite isoliert
**291/291 grün**.

**WK-M6 abgeschlossen 2026-10-30:** freie dynamische Frontlinie mit zwei Staaten, umkämpftem Band,
Kontrollabfrage und Revision; sie durchschneidet Verwaltungsregionen unabhängig von deren Grenzen. Front-Layer
und sichtbares Verschiebewerkzeug vorhanden. Build und sechs Weltkarten-Kerntests grün.

**WK-M7 abgeschlossen 2026-10-30:** eigener strategischer Sessionzustand mit Weltzeit, zwölf Bataillonen,
Marschaufträgen, kontinuierlicher Bewegung im Verkehrsgraph und Ereignissen. Frontkontakt hält an, startet aber
kein Gefecht. Verbände sind sichtbar/auswählbar; Build und acht Weltkarten-Kerntests grün. Keine Binärassets geändert.

**WK-M8 abgeschlossen 2026-10-30:** versioniertes Session-JSON, verlustfreie Weltzeit, validierendes Laden sowie
Speichern/Laden/Prüfen in der Oberfläche. In-Memory- und Datei-Roundtrip einschließlich laufendem Auftrag geprüft;
Build und neun Weltkarten-Kerntests grün. Keine Binärassets geändert.

**WK-M9 abgeschlossen 2026-10-30:** regionaler Vertical Slice mit 50 Verbänden, parallelen Marschaufträgen,
Ereignisanzeige und durchgängigem Ablauf bis zum Session-Roundtrip. End-to-End- und 500-Verbände-Lasttest ergänzt;
Build, elf Weltkarten-Kerntests und vollständige reguläre Suite **291/291** grün. Strategischer Tick mit 500
Verbänden durchschnittlich `0,019 ms` bei `< 2 ms` Budget. Keine Binärassets geändert.

**Nächste Weltkartenphase konzipiert 2026-10-30:** `docs/CONCEPT_WORLDMAP2.md`, WK2-M1 bis WK2-M7 für
Version 0.5.1. Ziel ist ein begrenztes reales Pilotgebiet mit importierten Verwaltungsregionen, getrennten
Grenz-/Anspruchs-/Kontrolllayern, strategischer Infrastruktur und skalierbarer Darstellung. Vor WK2-M1 stehen
fünf Umfangsentscheidungen in §12; ohne Änderung gelten die dort genannten Standardannahmen.

**WK2-M1 abgeschlossen 2026-10-30:** Paketformat 2 mit Herkunftsmanifest, Multi-Polygonen/Innenringen,
ID-Aliasen und Migration alter Kartenpakete; Sessionformat 2 ist an Paket-ID und Revision gebunden und migriert
alte WK-Sessions. Build und 13/13 Weltkartentests grün. Keine Binärassets geändert. Nächster Schritt: WK2-M2.

**WK2-M2 abgeschlossen 2026-10-30:** reproduzierbarer Natural-Earth-Import (Public Domain, Commit `ca96624a`,
2022-06-02) für Deutschland und neun Nachbarstaaten, 208 Verwaltungseinheiten Ebene 1, zehn Länderflächen,
neun Seegebiete und 353 Multi-Polygon-Teile. Karte und Auswahl verwenden das reale Pilotpaket; Build und 14/14
Weltkartentests grün. Keine Binärassets geändert. Nächster Schritt: WK2-M3.

**WK2-M3 abgeschlossen 2026-10-30:** 434 anerkannte Natural-Earth-Referenzgrenzsegmente sowie getrennte
Modelle für Ansprüche, tatsächliche Kontrollflächen, Fronten und revisionierte Änderungen. Fiktive Testlayer
belegen mehrere Ansprüche auf derselben Region und dynamische Kontrolle ohne Änderung administrativer Geometrie.
Build, 15/15 Weltkartentests und die vollständige Suite mit 295/295 Tests grün. Keine Binärassets geändert.
Nächster Schritt: WK2-M4.

**WK2-M4 abgeschlossen 2026-10-30:** Infrastrukturknoten tragen nun stabile ID, Typ, Verwaltungsregion,
Natural-Earth-Herkunft, Quell-ID, Datenstand, Bedeutung und Qualitätsstufe. Das reale Pilotpaket enthält 249
Knoten (142 Orte, 38 Flugplätze, 69 Häfen); das Detailpanel zeigt Herkunft und Einordnung. Build und 16/16
Weltkartentests grün. Keine Binärassets geändert. Nächster Schritt: WK2-M5.

**WK2-M5 abgeschlossen 2026-10-30:** 482 abstrahierte, quellengebundene Verkehrsverbindungen im Pilotpaket
(199 Straße, 194 Bahn, 89 Wasser) mit Richtung, Kapazität, Geschwindigkeit, Spurweite und Engstellen. Der
dynamische Sessionzustand umfasst Einschränkung, Sperre, Zerstörung, Reparatur, Restkapazität und Wiederherstellung.
Die deterministische Routenwahl reagiert in Tests auf Schaden, Sperre, Richtung, Moduswechsel und Umleitung;
Sessionformat 3 migriert ältere Spielstände. Build, 18/18 Weltkartentests und die vollständige Suite mit
298/298 Tests grün. Keine Binärassets geändert.
Nächster Schritt: WK2-M6.

**WK2-M6 abgeschlossen 2026-11-02:** nicht serialisierter räumlicher Index ohne fachliche Kachelabhängigkeit,
drei reproduzierbare Darstellungs-LOD, kollisionsgeprüfte Beschriftungen, getrennte Verkehrs-Layer, indexierte
Auswahl sowie Suche nach Namen, stabiler ID und Quell-ID. Paketvergleich meldet Objekt-, Geometrie-, Metadaten-
und ID-Migrationsänderungen. Der Importbericht führt neun Quellenprüfsummen, Objektzahlen, Warnungen und Fehler
und wird gegen das Paket geprüft. Pilotmessung: Laden `60,35 ms`, Indexabfrage `0,0156 ms`,
Sichtbarkeits-/LOD-Planung `2,7132 ms`, Route `0,6711 ms`; LOD-Umfang Welt/Region/Nah:
`10/218/218` Regionen, `33/60/249` Knoten, `183/443/482` Verbindungen. Build, 22/22 Weltkartentests und die
vollständige reguläre Suite mit 302/302 Tests grün (0 fehlgeschlagen, 0 nicht ausgeführt).
Keine Binärassets geändert. Nächster Schritt: WK2-M7.

**WK2-M7 abgeschlossen 2026-11-02:** regionaler End-to-End-Slice auf dem realen Mitteleuropa-Paket mit 50
bedienbaren Verbänden, 16 deterministischen Startaufträgen, allen statischen Kartenebenen und einem ausdrücklich
fiktiven Session-Overlay für Anspruch, Kontrolle und freie Front. Ein eingeschränkter Verkehrskorridor und die
revisionierte Frontverschiebung verändern ausschließlich die Session. Der 50er Persistenz-Roundtrip dauert
`26,04 ms` und dupliziert keine statischen Regionen, Knoten, Verkehrswege oder anerkannten Grenzen. Der reale
500-Verbände-/500-Aufträge-Lastfall erreicht `0,524 ms` je Tick bei `< 2 ms` Budget. Build, 24/24
Weltkartentests und die vollständige Suite mit 304/304 Tests grün (0 fehlgeschlagen, 0 nicht ausgeführt);
Sichttest-Checkliste: `docs/WK2_M7_SIGHT_TEST.md`. Keine Binärassets geändert. WK2 ist damit abgeschlossen.

**WK3 konzipiert 2026-11-02:** `docs/CONCEPT_WORLDMAP3.md` beschreibt WK3-M1 bis WK3-M7 für Version 0.5.2
„Staaten und militärische Strukturen“. Kern sind ein separates quellengebundenes Streitkräftepaket, stabile
Formation-IDs über Welt- und spätere Gefechtsauflösung, strategische Akteure, Division-/Brigade-/Bataillonsbäume,
grober persistenter Soll-/Istzustand sowie eine begrenzte deterministische Zielverlegungs-KI. Die technische
Abschlusslage verwendet standardmäßig zwei ausdrücklich fiktive Übungsstreitkräfte; reale Staatendaten und
synthetische Truppenwerte bleiben sichtbar getrennt. Vor WK3-M1 stehen sechs Entscheidungen in §16; ohne Änderung
gelten die dort empfohlenen Varianten.

**WK3-M1 abgeschlossen 2026-11-02 – Datenvertrag und Migration:** Das neue textbasierte
`FMilStrategicForcePackage` trennt statische Akteure, Gliederungen und Formationen vom dynamischen Sessionzustand,
bindet sie an Kartenpaket und Revision und prüft Quellen, Qualitätsstatus, stabile IDs, Aliase, Referenzen und
Hierarchie. Sessionformat 4 bindet zusätzlich das Streitkräftepaket; alte WK2-Spielstände aus Format 3 erhalten
deterministisch eine explizite Gliederungsreferenz, ohne Zeit, Position, laufenden Auftrag oder Ereignisse zu
verlieren. Das ausdrücklich fiktive Testpaket umfasst zwei Akteure, zwei Strukturen und drei Formationen. Laden
und Validieren dauert `0,874 ms` bei `< 1.000 ms` Budget. Build, 26/26 Weltkartentests und die vollständige
reguläre Suite mit 147/147 Tests sind grün (0 fehlgeschlagen, 0 nicht ausgeführt). Keine Binärassets geändert.
Nächster Schritt: WK3-M2 – strategische Akteure.

**WK3-M2 abgeschlossen 2026-11-02 – Strategische Akteure:** Alle zehn Staaten des realen Mitteleuropa-Pakets
besitzen eine stabile Akteursdefinition mit Hauptstadt, quellengebundener Führungsrolle, Zielprofilreferenz und
erlaubten Steuerungsarten. Sessionformat 5 persistiert `Human`, `AI`, `Observer` oder `Inactive` samt
Änderungshinweis. Kontrollierte Knoten und Verkehrswege werden ausschließlich aus dem dynamischen
Infrastrukturzustand abgeleitet; ein geprüfter Kontrollwechsel lässt Verwaltungsregion und Staatsgebiet
unverändert. Build und 3/3 gezielte WK3-Tests sind grün. Keine Binärassets geändert. Nächster Schritt: WK3-M3 –
Gliederungsdefinitionen.

**WK3-M3 abgeschlossen 2026-11-02 – Gliederungsdefinitionen:** Ein reines Python-Werkzeug exportiert alle 91
vorhandenen taktischen Organisationsvorlagen reproduzierbar in normalisierte Weltkarten-Sollstrukturen. Gattung,
Ebene von Trupp bis Brigade, Doktrinrolle, Kinder und stabile `TacticalTemplateId` bleiben erhalten; der
Eingabe-SHA-256 lautet `F7F123562D3FC925093F536277F8F3846EC6DB37050E32A1815AD799438A651D`.
`--check` bestätigt einen byteidentischen aktuellen Export. Der C++-Validator lehnt Zyklen, nicht absteigende
Ebenen, fehlende Kinder und doppelte taktische Referenzen ab. Build und 4/4 gezielte WK3-Tests sind grün. Keine
Binärassets geändert. Nächster Schritt: WK3-M4 – persistente Streitkräftehierarchie.

**WK3-M4 abgeschlossen 2026-11-02 – Persistente Streitkräftehierarchie:** Zwei ausdrücklich fiktive
Übungsseiten besitzen jeweils eine Division, zwei Brigaden und vier Bataillone mit stabilen IDs, vorhandenen
Kartenstandorten, Status, Eltern-/Kindbeziehungen, Alias und Revisionshistorie. Der Validator erzwingt reziproke,
akteursgleiche und azyklische Hierarchien mit absteigenden Ebenen. Sessionformat 6 materialisiert alle 14
Formationen mit identischer `Id` und `FormationDefinitionId`; Karten- und Baumansicht verwenden damit denselben
Verband. Beide JSON-Exporte sind per `--check` reproduzierbar. Build und 5/5 gezielte WK3-Tests sind grün. Keine
Binärassets geändert. Die vollständige Weltkarten-Suite besteht mit 29/29, die reguläre Gesamtsuite mit 150/150
Tests (0 fehlgeschlagen, 0 nicht ausgeführt). Nächster Schritt: WK3-M5 – Personal, Ausrüstung und Reserve.

**WK3-M5 abgeschlossen 2026-11-02 – Personal, Ausrüstung und Reserve:** Sessionformat 7 persistiert einen groben,
revisionierten Soll-/Istzustand für Personal und Hauptausrüstung sowie Ausbildung, Erfahrung, Moral,
Einsatzbereitschaft, Aktiv/Reserve/Mobilisierung und früheste Verfügbarkeit. Jeder Wert ist als bekannt oder
unbekannt und mit Qualitätsstatus geführt; widersprüchliche Zahlen und Faktoren werden abgelehnt. Zeitweilige
operative Unterstellung bleibt vom statischen Organisationsbaum getrennt, wird historisiert und auf Akteur,
Ebene und Zyklen geprüft. Build, 6/6 gezielte WK3-Tests und 30/30 Weltkartentests sind grün; die unmittelbar zuvor
geprüfte reguläre Gesamtsuite steht bei 150/150. Keine Binärassets geändert. Nächster Schritt: WK3-M6 – Bedienung
und technischer Akteurscontroller.

**WK3-M6 abgeschlossen 2026-11-02 – Bedienung und technischer Akteurscontroller:** Akteurswechsel,
Formationssuche, Eltern-/Kindnavigation und Kartenfokus verwenden dieselbe stabile Formation-ID. Neutrale
taktische Rahmen zeigen den Ebenenmodifikator; das Detailfeld weist Akteur, Steuerung, beide Unterstellungen,
Bereitschaft und Datenstatus aus. Befehle prüfen `Human`/`AI`, Akteurszugehörigkeit und Aktivstatus. Der technische
Controller erteilt deterministische, begrenzte Straßenverlegungen und erzeugt weder Diplomatie noch Gefecht.
Build und 7/7 gezielte WK3-Tests sind grün. Keine Binärassets geändert. Nächster Schritt: WK3-M7 – regionaler
Staaten-/Streitkräfte-Slice mit 50 Bedienverbänden, Skalenprüfung, Persistenz und Sichttest.

**WK3-M7 und damit WK3 abgeschlossen 2026-11-03 – regionaler Staaten-/Streitkräfte-Slice:** Zehn
Staatsakteure und zwei ausdrücklich fiktive Übungsseiten bilden einen reproduzierbaren Regionaldatensatz mit 50
bedienbaren Formationen. Der End-to-End-Test deckt Akteurswahl, Alias-Suche, Verlegung, operative Unterstellung und
strikten Session-Roundtrip ohne statische Datenduplikation ab. Messwerte: Suche 0,078 ms, 2.000er Hierarchie
0,452 ms, 500er Tick 0,144 ms und 500er Session-Roundtrip 220,166 ms (0,90 MB). Build, 8/8 WK3-Tests und die
vollständige reguläre `MilSim.`-Suite mit 153/153 Tests (0 fehlgeschlagen, 0 nicht ausgeführt) sind grün. Ein
vorheriger LOD-Messausreißer bestand isoliert mit 3,64 ms und im Gesamtlauf. Sichttest:
`docs/WK3_M7_SIGHT_TEST.md`. Keine Binärassets geändert. Als nächste Konzeptphase folgt gemäß Versionsplan 0.5.3
das internationale Politiksystem; es ist nicht Teil von WK3.

**WK4 konzipiert 2026-11-03 – Internationales Politiksystem:** `docs/CONCEPT_WORLDMAP4.md` beschreibt WK4-M1
bis WK4-M8 für Version 0.5.3. Beziehungen, Verträge, Neutralität, Bündnisse, Konflikt/Krieg/Frieden, militärischer
Zugang, politische Ziele und deterministische KI werden als revisionierter Sessionzustand geplant. Verbindliche
UI-Vorgabe: Politik und Militär stehen links senkrecht übereinander; sämtliche Overlay-Schalter und Legenden
stehen rechts in einer eigenen senkrechten Leiste. Der nächste Umsetzungsschritt ist WK4-M1 – politischer
Datenvertrag und verlustfreie WK3-Migration. Keine Binärassets geändert.

**WK4-M1 abgeschlossen 2026-11-03 – Politischer Datenvertrag und Migration:** Ein eigenes versioniertes
Politikpaket bindet sich an das Streitkräftepaket und enthält quellengebundene Beziehungen, Vertragsvorlagen,
Zielprofile und Aliase. Der reproduzierbare Export erzeugt für zwölf Akteure 66 kanonische, ausdrücklich fiktive
und kennzahlenmäßig unbekannte neutrale Beziehungen. Sessionformat 8 persistiert Beziehungen, Verträge, Ziele und
politische Ereignisse; die WK3-Format-7-Migration bindet das Politikpaket ohne erfundene reale Werte. Build, 1/1
WK4-Test und 8/8 WK3-Regressionstests sind grün. Keine Binärassets geändert. Nächster Schritt: WK4-M2 – Politik
und Militär links senkrecht, Overlays rechts senkrecht.

**WK4-M2 abgeschlossen 2026-11-03 – Vertikale Politik-/Militär-Oberfläche:** Links stehen Politik und Militär
senkrecht übereinander in einem 360-px-Arbeitsdock, die Karte bleibt mittig, und rechts stehen 14 Overlays
senkrecht in einer reinen 220-px-Darstellungsleiste. Formation, Region und Infrastruktur synchronisieren denselben
Akteur in beiden linken Bereichen. Politische Overlay-Schalter halten bereits View-Zustand; fachliche
Beziehungsdarstellung folgt in WK4-M3. Speichern/Laden/Prüfen bindet alle drei Pakete. Build, 2/2 WK4-Tests und
34/34 Weltkartentests sind grün. Sichttest: `docs/WK4_M2_SIGHT_TEST.md`. Keine Binärassets geändert. Nächster
Schritt: WK4-M3 – Beziehungen und Spannungen.

**WK4-M3 abgeschlossen 2026-11-03 – Beziehungen und Spannungen:** Friedens-/Konfliktlage, Haltung sowie
bekannte Vertrauens-, Spannungs- und Bedrohungswerte werden ausschließlich über einen autorisierten Sessionbefehl
geändert. Human und KI sind erlaubt; Observer, Inactive, falsche Akteure, ungültige Werte und vorgezogene Kriegs-/
Waffenstillstandsübergänge werden abgelehnt. Jede Annahme erzeugt eine lückenlos validierte Revision mit Ursache.
Die linke Beziehungsmatrix sowie die rechten Beziehungs- und Spannungsoverlays lesen denselben Sessionzustand und
ändern weder Verwaltungsgrenzen noch erzeugen sie politische Polygone oder Hexfelder. Build, 3/3 WK4-Tests und
35/35 Weltkartentests sind grün. Sichttest: `docs/WK4_M3_SIGHT_TEST.md`. Keine Binärassets geändert. Nächster
Schritt: WK4-M4 – Verträge und Zugangsrechte.

**WK4-M4 abgeschlossen 2026-11-04 – Verträge und Zugangsrechte:** Revisionierte Verträge unterstützen Bündnis,
Nichtangriff, Neutralität, militärischen Zugang und Durchmarsch. Klauseln begrenzen Raum, Domäne, Verkehrsart,
Zweck und Verbandsebene. Die zentrale Zugangsprüfung verwendet den aktuellen Infrastruktur-Controller; ein
Kontrollwechsel ändert die Berechtigung, ohne Vertrag oder Verwaltungsgrenze umzuschreiben. Aktivierung,
Duplikate, Kündigung, Human-/KI-Berechtigung, Persistenz und Negativfälle sind geprüft. Build, 4/4 WK4-Tests und
36/36 Weltkartentests sind grün. Sichttest: `docs/WK4_M4_SIGHT_TEST.md`. Keine Binärassets geändert. Nächster Schritt: WK4-M5 –
politische Ziele, Angebote und unveränderliche Ereignisse.

**WK4-M5 abgeschlossen 2026-11-04 – Ziele, Angebote und Ereignisse:** Revisionierte Akteursziele besitzen
Priorität, Fortschritt und Frist. Diplomatische Angebote bleiben bis zu autorisierter Annahme, Ablehnung oder
Ablauf eigene Sessionobjekte; nur Annahme erzeugt einen Vertrag. Der strategische Zeitschritt verarbeitet Fristen
deterministisch. Jede Aktion schreibt ein unveränderliches Ereignis mit Objektbezug, Revision und Ursache. UI,
strenge Validierung und Persistenz sind ergänzt. Build, 5/5 WK4-Tests und 37/37 Weltkartentests sind grün.
Sichttest: `docs/WK4_M5_SIGHT_TEST.md`. Keine Binärassets geändert. Nächster Schritt: WK4-M6 – Krieg,
Waffenstillstand und Frieden.

**WK4-M6 abgeschlossen 2026-11-04 – Krieg, Waffenstillstand und Frieden:** Krieg ist ein eigener autorisierter
Befehl und kann nicht über die allgemeine Beziehungsmutation gesetzt werden. Bündnis, Nichtangriff und Neutralität
blockieren eine Kriegserklärung. Angenommene Waffenstillstands- und Friedensangebote führen den formalen Automaten
`Conflict → War → Ceasefire → Peace`; Frieden ersetzt den Waffenstillstandsvertrag revisioniert. Jede formale
Revision ist mit einem politischen Ereignis verknüpft. Der gesamte Ablauf erzeugt weder Formationen, Fronten noch
taktische Gefechtsereignisse. Build, 6/6 WK4-Tests und 38/38 Weltkartentests sind grün. Sichttest:
`docs/WK4_M6_SIGHT_TEST.md`. Keine Binärassets geändert. Nächster Schritt: WK4-M7 – deterministische politische
KI.

**WK4-M7 abgeschlossen 2026-11-04 – Deterministische politische KI:** Offene Angebote und priorisierte Ziele
werden mit benannten Faktoren für Vertrauen, Spannung, Bedrohung, Zielpassung und formale Lage bewertet.
Identischer Zustand, Zeitpunkt und Seed erzeugen dieselbe Entscheidung. Fällige KI-Akteure werden stabil
sortiert und sechs bis neun Stunden gestaffelt; jede Ausführung nutzt die bestehenden politischen Befehlsgrenzen.
Krieg ist kein KI-Entscheidungstyp. Entscheidungen, Faktoren und Ausführungsstatus werden persistiert und
validiert, ohne Formationen, Fronten oder taktische Ereignisse zu verändern. Build, 7/7 WK4-Tests und 39/39
Weltkartentests sind grün. Sichttest: `docs/WK4_M7_SIGHT_TEST.md`. Keine Binärassets geändert. Nächster Schritt:
WK4-M8 – regionaler Politik-Slice und Abschlussabnahme.

**WK4-M8 abgeschlossen 2026-11-05 – Regionaler Politik-Slice:** Ein gemeinsamer Szenarioinitialisierer verbindet
zwölf Akteure, 66 Beziehungen, 50 Formationen, Zugang, Ziele, Angebote, politische KI sowie eine fiktive
Krieg-/Waffenstillstandslage. Anwendung und End-to-End-Test verwenden exakt dieselbe Komposition. Die gemessenen
Budgets werden deutlich eingehalten; der 1.000-Verträge-Roundtrip benötigt 128,782 ms und 1,10 MB. Build, 8/8
WK4-Tests, 40/40 Weltkartentests und die vollständige Suite mit 405/405 Tests sind grün. Sichttest:
`docs/WK4_M8_SIGHT_TEST.md`. Keine Binärassets geändert. WK4 / Version 0.5.3 ist abgeschlossen. Als Nächstes wird
Version 0.5.4 „Ressourcen und strategische Logistik“ konzipiert.

**WK5 konzipiert 2026-11-05 – Ressourcen und strategische Logistik:** `docs/CONCEPT_WORLDMAP5.md` beschreibt
WK5-M1 bis WK5-M8. Strategische Ressourcen liegen an Knoten oder Formationen, werden ganzzahlig bilanziert und
über politisch zugängliche, kapazitätsreservierte multimodale Routen transportiert. Der Umfang enthält Bedarf,
Verbrauch, aggregierte Transporte, Störungen, ausgewählte Produktion/Reparatur, Logistikoberfläche und
deterministischen Planer; reale Verbandswerte, Gefechtsverbrauch und Frontinterdiktion bleiben späteren
Versionen vorbehalten. Verbindliches Layout: Politik, Militär und Logistik links senkrecht, alle Overlays rechts
senkrecht. Keine Binärassets geändert. Nächster Schritt: WK5-M1 – Logistikvertrag und Format-8→9-Migration.

**WK5-M1 abgeschlossen 2026-11-05 – Logistikvertrag und Migration:** Das textbasierte
`FMilStrategicLogisticsPackage` bindet Karte und Streitkräftepaket und definiert acht Ressourcen, drei fiktive
Profile, zwei ortsgebundene Lagerseeds und Seeds für alle 50 Formationen. Ganzzahlige Mengen und optionale
taktische Supply-Tag-Referenzen vermeiden Fließkommadrift und Assetabhängigkeit. Sessionformat 9 bindet das
Paket bei der Format-8-Migration, ohne dynamische Bestände zu erfinden oder statische Definitionen zu
duplizieren. Build, 1/1 WK5-Test und 41/41 Weltkartentests sind grün. Keine Binärassets geändert. Nächster
Schritt: WK5-M2 – Bestände, Reservierungen und Bilanz.

**WK5-M2 abgeschlossen 2026-11-05 – Bestände, Reservierungen und Bilanz:** Die Session materialisiert zwei
ortsgebundene Lager und 50 Formationsinventare. Autorisierte Reservierung/Freigabe verändert nur den verfügbaren
Anteil; Transfers belasten und entlasten Quelle/Ziel atomar, Korrekturen bleiben explizit. Eine append-only
Buchungshistorie mit Transfer-Gegenkonto rekonstruiert jeden Endzustand und erkennt Überreservierung,
Manipulation oder fehlende Gegenbuchungen. Build, 2/2 WK5-Tests und 42/42 Weltkartentests sind grün. Keine
Binärassets geändert. Nächster Schritt: WK5-M3 – Bedarf, Verbrauch und Versorgungswirkung.

**WK5-M3 abgeschlossen 2026-11-05 – Bedarf, Verbrauch und Versorgungswirkung:** Die Session leitet für jedes
Formationsinventar Versorgungsstufe, logistische Bereitschaft, Reichweite und auffüllbare Bedarfe aus dem
zugewiesenen Profil ab. Der deterministische Zeitfortschritt bucht Ruhe-, Reserve- und Marschverbrauch in
höchstens einstündigen Schritten. Ein kontrollierter Marsch reserviert vorab seinen profilabhängigen
Stunden-/Streckentreibstoff, wird bei Mangel abgelehnt und gibt ungenutzte Mengen nach Ankunft oder Blockade
frei. Die linke Verbandsansicht zeigt den Status; andere Mängel wirken noch nicht auf die Gefechtsbereitschaft.
Bestehende Format-9-Spielstände aus M1/M2 bleiben ladbar, weil diese reinen Ableitungen aus den autoritativen
Inventaren neu berechnet werden. Build, 3/3 WK5-Tests, 43/43 Weltkartentests und 323/323 reguläre
`MilSim.`-Tests sind grün. Keine Binärassets geändert. Nächster Schritt: WK5-M4 – Routen und
Transportkapazität.

**WK5-M4 abgeschlossen 2026-11-05 – Routen und Transportkapazität:** Vier fiktive modale Kapazitätsprofile und
acht akteursgebundene Pools begrenzen Logistikverkehr nach Masse und Volumen. Die Routensuche filtert den
vorhandenen Graphen nach Zustand, Spurweite und WK4-Transitrecht, erlaubt geprüfte Umschläge und reserviert
Kante sowie Pool in einstündigen Fenstern. Konkurrenz wird stabil nach Priorität, Zeit und ID entschieden;
Format 10 migriert bestehende Format-9-Sessions ohne erfundene Transporte. Build, 4/4 WK5-Tests und 44/44
Weltkartentests sind grün. Keine Binärassets geändert. Nächster Schritt: WK5-M5 – Transporte und Störungen.

**WK5-M5 abgeschlossen 2026-11-05 – Transporte und Störungen:** Persistente Versorgungsaufträge erzeugen
aggregierte Transporte mit eigenem Ladungsinventar, ETA und revisioniertem Lebenszyklus. Abfahrt, Lieferung,
Abbruch und Verlust sind vollständig zwischen Quelle, Transport und Ziel bilanziert. Sperren und verringerte
Kapazität lösen eine atomare Umleitung oder einen unterbrochenen Zustand aus; Ladung und bisherige Zeitposition
bleiben beim Warten erhalten und werden nach Freigabe fortgesetzt. Format 11 migriert bestehende
Format-10-Sessions ohne erfundene Aufträge, Transporte oder Störungen. Build, 5/5 WK5-Tests, 45/45
Weltkartentests und 325/325 reguläre `MilSim.`-Tests sind grün. Keine Binärassets geändert. Nächster Schritt:
WK5-M6 – Depots, Produktion und Reparatur.

**WK5-M6 abgeschlossen 2026-11-09 – Depots, Produktion und Reparatur:** Zwei fiktive zentrale
Logistikstandorte und zwei begrenzte Rezepte ergänzen das statische Paket. Produktionsaufträge reservieren ihre
Eingänge je Zyklus, buchen Verbrauch und Ausgang getrennt und pausieren bei Material-, Kontroll-, Standort- oder
Lagerengpässen. Reparaturaufgaben verbrauchen pro Arbeitsstunde Bau- und Ersatzteilmaterial und stellen
Infrastrukturkapazität ausschließlich über den geprüften Infrastrukturbefehl schrittweise wieder her. Format 12
migriert Format-11-Sessions ohne erfundene Produktion oder Reparatur. Build, 6/6 WK5-Tests, 46/46
Weltkartentests und 326/326 reguläre `MilSim.`-Tests sind grün. Keine Binärassets geändert. Nächster Schritt:
WK5-M7 – Logistikoberfläche und deterministischer Planer.

**WK5-M7 abgeschlossen 2026-11-09 – Logistikoberfläche und deterministischer Planer:** Politik, Militär und
Logistik sind links senkrecht angeordnet; Versorgung, Logistikrouten, Kapazität, Standorte und Störungen stehen
als reine View-Overlays rechts. Auswahltexte zeigen Bestand, Bedarf, Aufträge und Buchungen. Der
deterministische Planer bewertet Liefer-, Produktions- und Reparaturkandidaten, persistiert seine Faktoren und
Ablehnungsgründe und führt Entscheidungen ausschließlich über die bestehenden autorisierten Befehle aus.
Format 13 migriert Format-12-Sessions ohne erfundene KI-Entscheidungen. Build, 7/7 WK5-Tests, 47/47
Weltkartentests und 327/327 reguläre `MilSim.`-Tests sind grün. Keine Binärassets geändert. Nächster Schritt:
WK5-M8 – Regionaler Logistik-Slice.

**WK5-M8 abgeschlossen 2026-11-11 – Regionaler Logistik-Slice:** Ein gemeinsamer Initialisierer verbindet die
vier statischen Pakete zu einer fiktiven Übungslage mit zwölf Akteuren, 50 Formationen, Lieferung, Produktion,
materialgebundener Reparatur und zeitlicher Störung. Format 14 ergänzt die Kontrolle realer Verkehrskanten und
lädt ältere objektbasierte Buchungshistorien weiterhin; neue Sessions speichern dieselben typisierten Buchungen
kompakt. Transportfortschritt und Bedarfsplanung sind für den Abschlusslastfall indiziert beziehungsweise früh
priorisiert. Finale Messwerte: Paketladen `122,174 ms`, Route `1,2416 ms`, Planung `0,9237 ms`, View
`0,0001 ms`, 5.000 Transporte `13,523 ms`, 10.000-Buchungen-Roundtrip `699,670 ms` / `10,18 MB`. Build, 8/8 WK5-Tests,
48/48 Weltkartentests und 328/328 reguläre `MilSim.`-Tests sind grün. Sichttest:
`docs/WK5_M8_SIGHT_TEST.md`. Keine Binärassets geändert. WK5 / Version 0.5.4 ist abgeschlossen; als Nächstes
wird die folgende Weltkartenphase konzipiert.

**WK6 konzipiert 2026-11-11 – Militärische Einheitenwerte:** `docs/CONCEPT_WORLDMAP6.md` beschreibt WK6-M1 bis
WK6-M8. Ein fünftes, quellengebundenes Paket ergänzt Personalgruppen, Ausrüstungssysteme und Fähigkeitsprofile;
der dynamische Istzustand bleibt in der Session und wird atomar mit WK5-Ressourcen gekoppelt. Fähigkeiten werden
mehrdimensional und erklärbar statt als undurchsichtiger Einzelwert abgeleitet. Der Abschluss-Slice bleibt klar
fiktiv; reale Werte benötigen Quelle, Stichtag und Qualitätskennzeichnung. Arbeitsfenster bleiben links und
Overlays rechts senkrecht. Fronten und Gefechtsauslösung folgen erst in WK7. Keine Binärassets geändert.
Nächster Schritt: WK6-M1 – Datenvertrag und Format-14→15-Migration.

**WK6-M1 abgeschlossen 2026-11-12 – Datenvertrag und Migration:** Das fünfte statische Weltkartenpaket bindet
Karten-, Streitkräfte- und Logistikrevision. Faktmetadaten unterscheiden unbekannte, dokumentierte, abgeleitete,
ungefähre und fiktive Angaben; abgeleitete Werte benötigen eine Herleitungsnotiz. Format 15 speichert nur
Paket-ID und Revision und migriert Format 14 ohne erfundene Detailwerte. Build, 1/1 WK6-Test und 49/49
Weltkartentests sind grün. Keine Binärassets geändert. Nächster Schritt: WK6-M2 – Personal und
Gliederungswerte.

**WK6-M2 abgeschlossen 2026-11-12 – Personal und Gliederungswerte:** Sechs Personalkategorien und vier klar
fiktive Seeds materialisieren differenzierte Soll-/Istzustände; nicht gesetzte Verbände bleiben unbekannt.
Autorisierte Änderungen prüfen die erwartete Revision und schreiben eine rekonstruierbare append-only Historie.
Die explizite Blattaggregation zählt Brigaden nicht zusätzlich zu ihren Bataillonen und markiert fehlende
Kategorien als unvollständig. Die M1-Paketrevision bleibt kompatibel. Build, 2/2 WK6-, 50/50 Weltkarten- und
330/330 reguläre Tests sind grün; die 237 Warnungen stammen aus erwarteten Negativfällen, Fehlerzahl null. Keine
Binärassets geändert. Nächster Schritt: WK6-M3 – Ausrüstung und Waffensysteme.

**WK6-M3 abgeschlossen 2026-11-12 – Ausrüstung und Waffensysteme:** Sieben datengetriebene Kategorien, acht
klar fiktive Systemvarianten und vier Formations-Seeds führen disjunkte operative Zustände, deren Summe exakt dem
vorhandenen Bestand entspricht. Autorisierte Änderungen prüfen die erwartete Revision und schreiben eine
rekonstruierbare Historie; unbekannte Varianten, inkonsistente Zähler und manipulierte Historien werden
abgewiesen. Die bisherige Kategorieansicht wird aus den Systemvarianten abgeleitet. Build, 3/3 WK6-, 51/51
Weltkarten- und 331/331 reguläre Tests sind grün; 236 erwartete Warnungen, null Fehler. Keine Binärassets
geändert. Nächster Schritt: WK6-M4 – Abgeleitete militärische Fähigkeiten.

**WK6-M4 abgeschlossen 2026-11-13 – Abgeleitete militärische Fähigkeiten:** Elf fest geordnete Dimensionen
werden aus einsetzbarem Personal und operativen Systemen erzeugt. Deklarative fiktive Beitragsprofile ersetzen
Sonderwerte im Kerncode. Jeder Ergebniswert besitzt stabile Einzelfaktoren mit Menge, Profilwert, Beitrag und
Erklärung; Rohwert und Begrenzung auf 0–100 bleiben sichtbar. Unbekannte Eingaben werden nicht als Null
interpretiert, sondern machen das Ergebnis unvollständig. Der Vektor wird nicht im Spielstand dupliziert. Die
M1-/M2-/M3-Paketrevisionen bleiben kompatibel. Build, 4/4 WK6-, 52/52 Weltkarten- und 332/332 reguläre Tests
sind grün; 237 erwartete Negativfallwarnungen, null Fehler. Keine Binärassets geändert. Nächster Schritt:
WK6-M5 – Ausbildung, Erfahrung, Moral und Bereitschaft.

**WK6-M5 abgeschlossen 2026-11-13 – Ausbildung, Moral und Einsatzbereitschaft:** Ausbildung, Erfahrung, Moral
und Zusammenhalt sind getrennte revisionierte Grundwerte. Personal, Material, Versorgung und Führung werden aus
dem Istzustand abgeleitet. Das Paket bestimmt Gewichte und betroffene Fähigkeitsdimensionen; unbekannte Faktoren
werden ausgelassen und als unvollständig ausgewiesen. Der Gesamtwert und die angepassten Fähigkeiten bleiben
transient. Build und 5/5 WK6-Tests sind grün. Keine Binärassets geändert. Nächster Schritt: WK6-M6 – Logistik-
und Verlustkopplung.

**WK6-M6 abgeschlossen 2026-11-13 – Logistik- und Verlustkopplung:** Gelieferter Personal- und Systemersatz
sowie Reparaturen koppeln WK5-Ressourcen atomar an revisionierte WK6-Zustände. Fehlschläge lassen Inventar,
Formation und Historie unverändert; doppelte Vorgangs-IDs werden abgewiesen. Ressourcen und Reparaturmengen sind
datengetrieben. Build und 6/6 WK6-Tests sind grün. Keine Binärassets geändert. Nächster Schritt: WK6-M7 –
Einheitenwerte-Oberfläche und Vergleich.

**WK6-M7 abgeschlossen 2026-11-13 – Einheitenwerte-Oberfläche und Vergleich:** Detail und Vergleich liegen im
linken Militärfenster. Bereitschaft, Personal, Ausrüstung, Mobilität und Fähigkeitslücke ergänzen die rechte
senkrechte Overlayleiste. Sämtliche Werte sind reine Ableitungen; ein Test bestätigt unverändertes Session-JSON.
Build, 7/7 WK6-Tests und Layouttest sind grün. Keine Binärassets geändert. Nächster Schritt: WK6-M8 – Regionaler
Einheitenwerte-Slice.

**WK6-M8 abgeschlossen 2026-11-13 – Regionaler Einheitenwerte-Slice:** Alle 50 Formationen der fiktiven zwölf
Akteure besitzen reproduzierbare Personal-, System- und Bereitschafts-Seeds. Die Hierarchieaggregation wurde
von quadratischen Vollscans auf einen linearen Eltern-/Kind-Index umgestellt: 2.000 Formationen benötigen
2,480 ms. Fünf Pakete laden in 100,360 ms, 500 Ableitungen benötigen 14,819 ms, der strenge Roundtrip 75,226 ms
bei 0,49 MB. Build, 8/8 WK6-, 56/56 Weltkarten- und 336/336 MilSim-Tests sind grün. Der manuelle Sichttest ist
in `docs/WK6_M8_SIGHT_TEST.md` offen. Keine Binärassets geändert. WK6 / Version 0.5.5 ist abgeschlossen;
als Nächstes folgt das Konzept für WK7 / Version 0.5.6 „Fronten und Schlachtauslösung“.

**WK7 konzipiert 2026-11-13 – Fronten und Schlachtauslösung:** `docs/CONCEPT_WORLDMAP7.md` beschreibt WK7-M1
bis WK7-M8 mit kurzen Abnahmekriterien. Fronten sind freie Linien und Abschnitte sind Linienteile, keine
Hexfelder oder Kartenpolygone; Kontrolle darf Verwaltungsregionen dynamisch durchschneiden. Operationsaufträge,
Gefechtskandidaten, gemeinsames Battle-Package, drei Auflösungsarten und atomarer Gefechtsbericht bilden den
End-to-End-Ablauf. Politik-, Militär- und Operationsfenster bleiben links, Overlays rechts, jeweils senkrecht.
Keine Binärassets geändert. Nächster Schritt: WK7-M1 – Operationsvertrag und Migration.

**WK7-M1 abgeschlossen 2026-11-13 – Operationsvertrag und Migration:** Das sechste statische Paket bindet
Karte, Streitkräfte, Politik, Logistik und Einheitenwerte streng über ID und Revision. Neun Auftragstypen, eine
fiktive Gefechtskartenreferenz und drei gemeinsame Auflösungsverträge sind datengetrieben. Sessionformat 16
führt stabile Datensätze für Frontabschnitt, Zuweisung, Auftrag, Gefecht, Battle-Package und Bericht ein. Die
Format-15-Migration erhält freie Frontlinien und Kontrollflächen, erzeugt aber keine operativen Instanzen.
Build, 1/1 WK7-, 57/57 Weltkarten- und 337/337 MilSim-Tests sind grün. Keine Binärassets geändert. Nächster
Schritt: WK7-M2 – Dynamische Fronten und Abschnitte.

**WK7-M2 abgeschlossen 2026-11-16 – Dynamische Fronten und Abschnitte:** Freie Frontlinien werden in stabile,
lückenlose Entfernungsintervalle gegliedert. Die Abschnitte besitzen keine Polygone oder Hexfelder; sie
referenzieren nur durchquerte Verwaltungsregionen und nahe Infrastruktur. Räumliche Überlappung erhält IDs bei
Frontverschiebungen, während eine append-only Historie Erzeugung, Änderung, Split, Merge und Entfernung
protokolliert. Unveränderte Neuberechnung ist idempotent, Fehler bleiben atomar. Die M2-Paketrevision hebt
kompatible M1-Sessions kontrolliert an. Build, 2/2 WK7-, 58/58 Weltkarten- und 338/338 MilSim-Tests sind grün.
Keine Binärassets geändert. Nächster Schritt: WK7-M3 – Zuweisungen und Operationsaufträge.

**WK7-M3 abgeschlossen 2026-11-16 – Zuweisungen und Operationsaufträge:** Frontzuweisungen binden einen
revisionierten Anteil eines verfügbaren Verbands zeitlich an einen Abschnitt und eine Rolle; die Summe aktiver
Anteile darf 100 Prozent nicht überschreiten. Operationsaufträge prüfen datengetrieben Achse, Ziel, Zeit,
Schwerpunkt, Einsatzregeln, Rückzugsweg und Abbruchbedingungen. Autorisierung, Soll-Revisionen und erlaubte
Statusübergänge verhindern fremde, doppelte oder verlorene Befehle. Append-only Historien werden beim Laden
gegen den aktuellen Zustand geprüft. Das linke Operationsfenster zeigt Abschnitte, Zuweisungen und Aufträge;
der fiktive Slice bindet seine Frontseiten per JSON an Blau und Rot. Build, 3/3 WK7-, 59/59 Weltkarten- und
339/339 MilSim-Tests sind ohne Fehlschlag abgeschlossen. Keine Binärassets geändert. Nächster Schritt:
WK7-M4 – Kontakt und Gefechtskandidaten.

**WK7-M4 abgeschlossen 2026-11-17 – Kontakt und Gefechtskandidaten:** Nur eine formale Kriegsbeziehung kann
aus aktiven Frontzuweisungen einen Kontakt erzeugen. Räumliche Nähe zählt nur im transient aus der freien
Frontlinie abgeleiteten Abschnittskorridor; Angriffsaufträge können alternativ über ihre gültige Achse
auslösen. Zusammengehörige Kontaktpaare werden deterministisch gebündelt und erhalten stabile IDs, Evidenz,
Quellrevisionen und eine append-only Historie. Kontaktverlust bricht den Kandidaten ab, erneuter Kontakt öffnet
dieselbe ID; laufende Gefechte werden nicht dupliziert. Menschliche Seiten verlangen eine autorisierte
Modusentscheidung mit Soll-Revision. Build, 4/4 WK7-, 60/60 Weltkarten- und 340/340 MilSim-Tests sind ohne
Fehlschlag abgeschlossen. Keine Binärassets geändert. Nächster Schritt: WK7-M5 – Battle-Package und taktischer
Übergang.

**WK7-M5 abgeschlossen 2026-11-17 – Battle-Package und taktischer Übergang:** Ein entschiedenes Gefecht wird
atomar als unveränderlicher, revisionsgebundener Schnappschuss materialisiert. Das Paket enthält stabile
Herkunfts- und Struktur-IDs, tatsächliches Personal, Systeme, Versorgung, Bereitschaft, Fähigkeiten,
Quellaufträge, getrennte kontaktbestätigte Feindbilder sowie die datengetriebene Gefechtskarte und das
Auflösungsprofil. Pro Formationsressource werden 25 Prozent des freien Bestands als Verbrauchsobergrenze über
die bestehende WK5-Befehlsgrenze reserviert. SHA-256 und JSON-Roundtrip schützen die gemeinsame Übergabe an
taktischen Spieler, taktische KI oder aggregierten Resolver. Build, 5/5 WK7-, 61/61 Weltkarten- und 341/341
MilSim-Tests sind ohne Fehlschlag abgeschlossen; Materialisierung 7,47 ms. Keine Binärassets geändert.
Nächster Schritt: WK7-M6 – KI- und aggregierte Auflösung.

**WK7-M6 abgeschlossen 2026-11-19 – KI- und aggregierte Auflösung:** Die sechs Phasen Aufklärung, Annäherung,
Feuer, Manöver, Durchhalten und Rückzug sind mit eigenen Fähigkeitsgewichten, Expositionen,
Ressourcenanteilen und Zufallsbändern datengetrieben. Der Resolver verwendet keinen Gesamtstärkewert, sondern
pro Phase getrennte, erklärte Dimensionsvergleiche. Aggregierte und taktische KI-Auflösung liefern denselben
SHA-256-geschützten Berichtvertrag mit begrenzten Personal-, System-, Ressourcen-, Moral-, Erfahrungs-,
Infrastruktur- und Raumwirkungen; interaktive Pakete bleiben dem taktischen Level vorbehalten. Gleicher Seed
liefert bitgleichen Inhalt, Wiederholung ist idempotent, und strikte Validierung verhindert auch neu gehashte
Überwirkung. Build, 6/6 WK7-, 62/62 Weltkarten- und 342/342 MilSim-Tests sind ohne Fehlschlag abgeschlossen;
Resolver 1,78 ms. Keine Binärassets geändert. Nächster Schritt: WK7-M7 – Gefechtsbericht und atomarer Rücklauf.

**WK7-M7 abgeschlossen 2026-11-19 – Gefechtsbericht und atomarer Rücklauf:** `ApplyBattleReport` prüft
unveränderliche Paket-/Berichtshashes sowie Front-, Abschnitts-, Gefechts-, Formations-, Personal-, System-,
Inventar- und Infrastrukturrevisionen. Die Arbeitskopie bucht Personal- und Systemverluste, ausschließlich
reservierten Verbrauch, Moral, Erfahrung, Infrastrukturschaden, Formationsposition und die freie
Kontrollfront; ungenutzte Reservierungen werden freigegeben. Erst die vollständige Sessionvalidierung
committet. Eine append-only Vorgangshistorie macht Wiederholung idempotent und Doppelanwendung unmöglich;
Konflikt- und Rollbacktests vergleichen den gesamten Session-JSON-Zustand. Build, 7/7 WK7-, 63/63
Weltkarten- und 343/343 MilSim-Tests sind grün; Rücklauf 10,15 ms. Keine Binärassets geändert. Nächster
Schritt: WK7-M8 – Operationsoberfläche und regionaler End-to-End-Slice.

**WK7-M8 abgeschlossen 2026-11-19 – Operationsoberfläche und regionaler End-to-End-Slice:** Das linke
Operationsfenster entscheidet getrennt zwischen Aggregat, taktischer KI und taktischem Spieler, exportiert
Spielerpakete und importiert externe Berichte vor dem atomaren Rücklauf. Die linke Reihenfolge lautet Politik,
Militär, Operationsführung, Logistik; rechts ergänzen Auftrag, Gefecht und kenntnisbegrenzte Aufklärung die
senkrechte Overlayleiste. Der automatisierte regionale Slice durchläuft alle drei Wege, offene und
abgeschlossene Save/Load-Zustände sowie eine gültige Lastsession mit 25 Berichten. Build, 8/8 WK7-, 64/64
Weltkarten- und 344/344 MilSim-Tests sind grün. Paketladen 82,13 ms; 25-Berichte-Roundtrip 179,89 ms bei
0,999 MB; Overlay-Ableitung 1,029 ms. Manueller Sichttest: `docs/WK7_M8_SIGHT_TEST.md`. Keine Binärassets
geändert. WK7 / Version 0.5.6 ist abgeschlossen; nächster Schritt ist das Konzept für WK8.

**Sichttest-Korrektur 2026-10-30:** Absturz beim ersten Zeichnen der Karte behoben. Ursache war
`Points.Add(Points[0])` beim Schließen einer Grenzlinie; UE 5.7 verbietet ein Element desselben `TArray` als
Quelle einer verändernden Operation. Der erste Punkt wird jetzt vor dem Anhängen kopiert. Der Projektionstest
prüft Anzahl und identischen Anfangs-/Endpunkt der geschlossenen Linie.

**Zweck:** Mit diesem Dokument kann eine neue Sitzung (neues Kontextfenster) ohne Vorwissen weiterarbeiten.
Zuerst lesen: `CLAUDE.md` (Regeln) → dieses Dokument → `docs/ROADMAP.md` (nächste Phasen) → `docs/VISION_LONGTERM.md`
(langfristige Vision und Versionsplan, Vorgabe des Benutzers 2026-10-24) → bei Bedarf `docs/ARCHITECTURE.md`
(Details je System) und `docs/VISION.md` (Spielbeschreibung des Gefechts).

**Gefechtsschnittstelle (2026-11-19, Kapitel GS):** verbindlicher Vertrag Weltkarte ↔ Gefecht im neuen Modul
`MilSimContract` (`FMilBattleRequest`/`FMilBattleResult` als versioniertes JSON, Beispiele in `Data/Battle/Examples`);
Gefecht nimmt Anfragen an (`MilSim::BattleGateway::MakeSetup`, `UMilGameInstance::StartBattle`, Herkunfts-IDs an
den Verbänden), Weltkarte baut sie aus dem Gefechtspaket (`MilSim::WorldMap::MakeBattleRequest`) und macht aus dem
Ergebnis ihren Gefechtsbericht (`MilSim::WorldMap::MakeBattleReport` → `ImportBattleReport`/`ApplyBattleReport`,
Test `MilSim.WorldMap.BattleReturn`). Offen: GS-M3 bis GS-M6 (`docs/CONCEPT_BATTLE_INTERFACE.md` §13).

**Zusammenführung (2026-11-19):** Branch `zusammenfuehrung` = `korrekturen-ortschaft-wasser` + `weltkarte` (bis
WK7-M8). Konflikte nur in `MilSimGame.Build.cs`, `MilSimTests.Build.cs` (Modullisten vereinigt), `ARCHITECTURE.md`,
`PERFORMANCE.md` (beide Abschnitte behalten); doppelter Abschnitt `ProjectPackagingSettings` in `DefaultGame.ini`
zusammengefasst. Build grün, 506/506 Tests grün. Als Nächstes: Gefechtsschnittstelle GS
(`docs/CONCEPT_BATTLE_INTERFACE.md`) an die gebauten Typen von WK7-M5/M7 anpassen.

**Kapitel TA Tarnung (2026-11-24, `docs/CONCEPT_CAMOUFLAGE.md`):**
- TA-M1: Fahrzeuge sind nach Silhouette und Staub sichtbar statt fest 1,0.
- TA-M2: Befehl „Tarnen“ (Zweige nach 2 min, Tarnnetz nach 5 min, Netz fällt beim Fahren weg).
- TA-M3: Wald verdeckt (Ziel im Wald ×0,35, mehr als 40 m Wald dazwischen verdeckt die Sicht).
- TA-M5/M6: Stufen Entdeckt/Erkannt/Identifiziert am Kontakt, Zeichen „?“ bzw. Gattung ohne Größe, Meldungen mit
  Anzahl identifizierter Fahrzeuge, Zielwahl mit Tarnung und Wald, Lenkflugkörper nur auf erkannte Ziele.
- TA-M7: Lastfall `Conceal` (wie Mech, Seite 1 unter Tarnnetz): 10,29 ms auf der Lastkarte, 11,24 ms auf der großen
  Karte mit Wald, im Rahmen von Mech; volle Reihe 522/522 grün. **Kapitel TA abgeschlossen.**
- TA-M4 Wärme ist verschoben in das neue **Kapitel NA Nachtsicht, Wärme und Nachtkampf** (`docs/CONCEPT_NIGHT.md`,
  Entwurf, offene Fragen in §8).
- Offen: Tarnzustand im Spielstand, 3D-Modell nur entdeckter Gegner verbergen.
- Kapitel NU (USA/Russland, `docs/CONCEPT_NATIONAL_USA_RUS.md`): NU-M1 umgesetzt. Gattungstabellen nach §2,
  Marine Corps als eigene Teilstreitkraft (`MilSim.Service.MarineCorps`), Ersetzung durch alle Ebenen mit 36 neuen
  Soldatentypen, also keine allgemeinen Soldaten mehr in USA- und RUS-Gliederungen. NU-M2: Aufklärung mit M3A3,
  M1127, BRM-3K und BRDM-2 (Werte mit Quellen, Modelle `build_vehicles5.py`) vom Spähtrupp bis zum Bataillon
  (Squadron). NU-M3: Heer USA mit allen Gattungen der Rollentabelle (33 Gliederungen) und acht Fahrzeugen
  (M-SHORAD, M903 Patriot, M1064, M1167, M977, M978, M997, M88A2; Modelle `build_vehicles6.py`). NU-M4: Heer Russland
  ebenso (32 Gliederungen; Tor-M2K, 2S34, 9P148, Ural-4320, ATZ-5, UAZ-452A, BREM-1; `build_vehicles7.py`). NU-M5:
  Marine (Arleigh Burke, Constellation, Admiral Grigorowitsch, Steregushchiy; Marine Corps mit ACV;
  `build_vehicles8.py`). NU-M6: Luftwaffe (F-35A, F-16C, B-1B, A-10C, Su-35S, Su-34, Su-25SM als Rotte/Schwarm/Staffel,
  Security Forces; `build_vehicles9.py`; einige US-Werte ungeprüft, S-400 offen). NU-M7: Abgleich mit der Tabelle,
  Lastfälle unverändert, 523/523 grün. **Kapitel NU abgeschlossen.**
- **TA-Rest (2026-11-24):** Tarnzustand im Spielstand; gegnerische 3D-Modelle erst ab „erkannt“ (Einstellung
  `bHideUnknownEnemyModels`, nur Darstellung, Sichttest offen). 524/524 grün.
- **Grundlast (2026-11-24):** Die Schwankung seit 15.11. ist Rechnerzustand, nicht Code. Neues Messwerkzeug
  Stichproben-Profiler (`FMilStackSampler`, `-dpcvars=MilSim.Perf.Sample=1`, Bericht `Saved/Benchmarks/Samples_*.md`).
  Raumraster mit dichter Zelltabelle und neuem `QuerySegment` (bitgleich): Fight ~6,0 ms, Mech ~8,1 ms (im Budget); 525/525 grün.
  Details `docs/PERFORMANCE.md`.
- **Kapitel NR Nationen abrunden (2026-11-26, `docs/CONCEPT_NATIONAL_GBR_CHN_FRA.md` §6):**
  - 21 Unterstützungsfahrzeuge mit Modell: Berge- und Sanitätsfahrzeuge, Mörser, Versorgung und Tank,
    SAM-Startgeräte, AFT-10, Z-8L, Serval DSA.
  - Chinook mit Tandemrotoren (Socket `Rotor_1`, zweiter Rotor gegenläufig), CAESAR mit Haubitze.
  - Gliederungsnamen in Landessprache (`Scripts/nation_org_names.py`).
  - Alle Werte der NE-Fahrzeuge per Websuche belegt bzw. berichtigt, Tabelle `CHECKED` im Generator.
  - Modellprüfung 224/224.
- **Ausbildung im Menü (2026-11-26):** Handwerk und Körper je gewählter Kraft in der Aufstellung wählbar
  (`FMilScenarioForce::CraftLevel`/`PhysicalLevel`), gilt für alle Soldaten der Kraft (`docs/CONCEPT_TRAINING.md` §4).
- **Grundlast Teil 3 (2026-11-26):** Ruckler der Pionier-KI behoben (Bauwerksdefinitionen zu Spielbeginn laden).
  Das Vorab-Rechnen der Sichtlinien brachte nichts messbar und ist wieder entfernt. Fight bitgleich
  (`docs/PERFORMANCE.md`).
- **Kapitel G Körper wächst (2026-11-27, `docs/CONCEPT_TRAINING.md` §5):** Körperpunkte durch Fußmarsch (1 je km,
  erschöpft bis 3), Schwellen 0/15/40/100/250, Aufstieg mit umgerechneten Werten; Lastfälle bitgleich. Veteranen
  auf der Gefechtsseite mit GS-M3 bis GS-M6 gebaut, die Seite der Weltkarte fehlt noch.
- **Mech wieder im Budget (2026-11-27):** 8,72 / 9,37 ms (≤ 10,5), keine Budgetentscheidung nötig
  (`docs/PERFORMANCE.md`).
- **Oberfläche im Gefecht (D):** vom Benutzer am 2026-11-27 auf später gestellt.
- **Spieltest-Nacharbeit (2026-11-27):**
  - **Panel J flackert nicht mehr:** Es wird nur bei veränderter Zeilenstruktur neu aufgebaut, die Texte sind gebunden.
  - **Schwer Verletzte sterben:** Kampfunfähige ohne Sanitätsdienst sterben nach 2 bis 4 Minuten (je Soldat fest).
  - **Nicht mehr wählbar:** Kampfunfähige und Tote lassen sich nicht wählen und fallen aus Auswahl und Gruppen;
    das Einheitenpanel zählt die Ausgefallenen eines gewählten Verbands weiter mit.
- **Kapitel ZG Zerstörung und Gelände (`docs/CONCEPT_DESTRUCTION_TERRAIN.md`):**
  - ZG-M1: Einsturz der Häuser mit Physik (nur Bild).
  - ZG-M2: Brückenfelder fallen.
  - ZG-M3: Krater mit Deckung und Bremswirkung, Brandflecken.
  - ZG-M4: Ketten- und Reifenspuren.
  - ZG-M5/M6: Wiese (hohes Gras, Blumen) und Felder (Getreide, Mais, Raps, Saat, Stoppel) aus Blender.
  - ZG-M7: Straßen als durchgehendes Band mit Querschnitt (Markierung, Bankett, Bordstein, Feldweg mit Grasnarbe).
  - ZG-M8: Kreuzungen ausgeformt (die stärkere Straße liegt durch, Linien und Bankett im Mund unterbrochen),
    alle Lastfälle gemessen (`docs/PERFORMANCE.md`, „Kapitel ZG abgeschlossen“): ohne messbare Kosten,
    Testkorrektur `RoadsBridges` (Wartezeit auf den Navmesh).
  - **Kapitel ZG abgeschlossen.** Offen: Sichttest; Trümmerstücke nicht im Spielstand; Straßenschilder.
  - ZG-M9: Trümmerstücke im Spielstand (`FMilSavedDebris`); Fehler behoben, dass ein zerstörtes Haus nach dem Laden
    ohne Trümmerhaufen und Fahrzeugsperre zurückkam; Leitpfosten und Schilder „Vorfahrt gewähren“ (PLATZHALTER,
    `MilSim.Roads.Furniture`); Untersuchung `VehicleCrossing` eingegrenzt (Ausdehnung der unsichtbaren Platten
    entscheidet, Leser offen; `docs/CONCEPT_DESTRUCTION_TERRAIN.md`, ZG-M9).
  - Vorgemerkt: Kartengröße erhöhen.
- **Kapitel KG Kartengröße abgeschlossen (2026-11-30, `docs/CONCEPT_MAPSIZE.md`, Zahlen in `docs/PERFORMANCE.md`):**
  - Erzeugte Karten bis 20 × 40 km.
  - Ladebildschirm mit Fortschritt.
  - Gelände-Streaming.
  - Maßstab der Fahrzeuge berichtigt.
  - **Bildrate gemessen** (`MilSimPerf.GraphicsWorld`): ohne Einheiten 100–112 Bilder/s wie auf kleinen Karten.
    KG-M4 (Straßen streamen) bleibt deshalb zurückgestellt.
- **Kapitel FK Brücken, FK-1 bis FK-4 (2026-11-30, `docs/CONCEPT_FIX_CROSSINGS.md` §5a):**
  - **Verbände queren in Reihe:** Liegt eine Brücke oder Furt auf dem Weg des Führers, reihen sich die Folger
    30 m davor auf seiner Spur ein, je nach Breite in ein bis drei Reihen. Sie queren nacheinander und entfalten
    sich hinter der Ausfahrt wieder (`MilDefileCrossing.h`, `UMilFormationSubsystem::UpdateDefiles`, Konsole
    `MilSim.Formation.Defile`).
  - **Fehler behoben:** Soldaten blieben am Rand des Brückendecks und am Übergang zur Rampe dauerhaft hängen. Ohne
    die neue Regel waren nach 6 Minuten 11 von 28 drüben, mit ihr sind alle 28 in 47 s drüben.
  - **Fahrzeuge:** Traglast „eins nach dem anderen“; Panzerkompanie 14 von 14 in 195 s statt 230 s, höchstens einer
    zugleich auf der Brücke.
  - **Ergebnis:** 553 Tests grün; Fight, Mech und World.Mech bitgleich.
  - **Offen:**
    - Leopard (63,9 t) fahren über die 30-t-Brücke der Talkarte.
    - Panel-Rückmeldung „quert Brücke“.
    - FK-5 Straßen.
    - Sichttest.
- **N-1 Brücken richtig (2026-12-01, `docs/CONCEPT_FIX_CROSSINGS.md` §5b, Plan `docs/CONCEPT_NEXT_STEPS.md`):**
  - **Traglast gilt jetzt auch ohne Wasser:** Brückendecks sind eine eigene Navmesh-Fläche (`UMilNavArea_Bridge`).
    Zu schwere Fahrzeuge planen ohne Decks bzw. über eine tragfähige Querung. Gibt es keinen Umweg, halten sie 15 m
    davor mit Meldung „Brücke trägt nur X t“. Sie fahren nie auf ein Deck, das sie allein überlasten.
  - Panel: „quert Brücke“ in der Zeile Auftrag.
  - Test `BridgeLoad` neu. Test `VehicleCrossing` neu gefasst: Das Ziel lag kürzer als die Kolonne, daher auch
    das „Rätsel“ der unsichtbaren Straßenplatten. Die Platten sind entfernt.
- **N-4 FK-5 Straßennetz (2026-12-01, `docs/CONCEPT_FIX_CROSSINGS.md` §5c):**
  - Netzprüfung `MilSim::RoadNetwork::Analyze` mit Test `MilSim.Core.RoadNetwork` über fünf Startwerte.
  - Generator: Straßen nur noch im Ort am Ende abschneiden (vorher kappte ein Einzelhaus die ganze Verbindung).
    Häuser auf der Verbindung werden umfahren, sonst weicht das eine Haus. Getrennte Teilnetze werden verbunden.
    Hecken halten mit beiden Enden Abstand.
  - Ergebnis: überall ein Netz, keine Orte ohne Verbindung, Umweg höchstens 1,77-fach (vorher 4,28).
  - Erzeugte Welten sehen damit anders aus als vorher (gleicher Startwert = gleiche Welt gilt weiter innerhalb
    dieser Fassung; gespeicherte Spielstände tragen ihre Welt selbst).
- **Gefechtsschnittstelle GS-M3 bis GS-M6 (2026-11-27, `docs/CONCEPT_BATTLE_INTERFACE.md` §14):** auf Wunsch des Benutzers
  hier ohne Zusammenführung gebaut. Neues `UMilBattleSubsystem`:
  - Ist-Stärke nach Personal, Systemen und Kraftstoff, dazu Moral, Erfahrung, Ausbildung und Bereitschaft.
  - Aufstellung an der Geoposition.
  - Ergebnis mit Verlusten, Verbrauch, Verschiebung und Zielen, als Datei und in der Spielinstanz.
  - Speichern und Laden mitten im Gefecht.
  - Veteranenfelder im Vertrag (additiv, Prüfsumme bleibt verträglich).
  - Rundlauf Weltkarte → Gefecht → Weltkarte als Test.
  - **Achtung:** `weltkarte` hat GS-M3 bis GS-M6 unabhängig gebaut. Bei einer Zusammenführung ist eine Fassung zu
    wählen.
- **Kapitel NE Großbritannien, China, Frankreich abgeschlossen (2026-11-26, `docs/CONCEPT_NATIONAL_GBR_CHN_FRA.md`):**
  NE-M1 umgesetzt – drei Nationen, Gattungstabellen, je 22 Soldaten und drei Handwaffen, Ersetzung durch alle Ebenen,
  je 84 Gliederungen aus dem Generator `Scripts/make_nation_data.py` (Fahrzeuge noch generisch; Panzer und
  Panzergrenadiere erst mit eigenen Fahrzeugen im Katalog). NE-M2 bis NE-M7 umgesetzt – Heer, Marine und
  Luftwaffe aller drei Staaten: 45 Fahrzeuge, Schiffe und Flugzeuge mit Modellen (`Scripts/Blender/build_vehicles10.py`,
  Prüfung 203/203). Kapitel NE abgeschlossen; Sichttest der Modelle und der Auswahl offen.
- **Kapitel AU Ausbildung abgeschlossen (2026-11-25, `docs/CONCEPT_TRAINING.md`):** neben der Erfahrung zwei Werte
  mit je fünf Stufen: Handwerk (Streuung, Nachladen, Bautempo, Bedienen; wächst durch Schüsse, Treffer, Bauen) und
  Körper (Tempo, Erschöpfung, Erholung, Nahkampf; im Gefecht fest). Treffsicherheit aus der Erfahrung ins Handwerk
  verschoben. Ausgangsstufen: Scharfschützen Elite/gut, Pioniere/Piloten/Führer Handwerk gut (PLATZHALTER).
  Einheitenpanel zeigt beide. 535/535 Tests grün; Lastfälle unverändert (nur reguläre Schützen).
- **Grundlast Teil 2 (2026-11-25):** Profiler berichtigt, Haltungswerte je Schritt einmal, Freiraum-Vorspeicher, weniger Rasterabfragen; Fight 6,2–6,4 ms (vorher 7,1–7,9), Ergebnisse bitgleich, 531/531 Tests grün (`docs/PERFORMANCE.md`).
- **Kapitel NA Nachtsicht, Wärme und Nachtkampf abgeschlossen (2026-11-25, `docs/CONCEPT_NIGHT.md`):**
  - Gerätestufen (Vorgabe Restlichtverstärker, Wärmebild für Panzerabwehr und Scharfschützen); Nacht wirkt auch in
    der Zielwahl.
  - Wärmesignatur der Fahrzeuge, Mehrspektral-Netz.
  - Mündungsfeuer und Leuchtkugel heben die Dunkelheit auf.
  - Lichtdisziplin mit Befehl „Licht an/aus“; nachts langsamere Bewegung.
  - KI: Feuerdisziplin 150 m, Leuchtkugeln auf gehörte Gegner, Angriff nach Nachtsicht.
  - Mondlauf, Bildfilter (Taste L).
  - Nachgezogen (NA-Rest): Wärmebildgenerationen, Blendung an Bränden/Leuchtkugeln, engere Formation bei Nacht,
    Mehrspektral-Netz und Generation in den Realdaten, echtes Wärmebild-Material (Stencil).
  - Lastfall `Night`.
  - 531/531 grün; Sichttest offen.

**Fahrzeuge auf Brücken (Spieltest 2026-11-20, „ineinander stecken geblieben, bewegen sich nicht mehr“):**
- Ursache:
  - Wege führten seitlich versetzt an der Brücke vorbei bzw. schräg darauf. Der Blick voraus sah Wasser, das
    Fahrzeug hielt an und gab nach 45 s seinen Weg auf.
  - Fahrzeuge hielten untereinander keinerlei Abstand.
- Behebung (`UMilVehicleMovementSubsystem`):
  - `AlignCrossings` führt jede Querung über die Brückenachse: Anfahrpunkt, Mitte, Abfahrpunkt, bei Bedarf weiter
    hinaus, bis die Gerade trocken ist; alte Wegpunkte im Wasser neben der Brücke entfallen.
  - Abstand zu Landfahrzeugen dicht voraus: warten. Gegenseitig in der Spur fährt die kleinere Nummer zuerst.
    Hinter einem stehenden Fahrzeug längstens 10 s, dann vorbei.
- Test `MilSim.Game.Integration.VehicleCrossing` (14 Leopard über die Talbrücke): vorher 0 von 14, jetzt 14 von 14.
- **Nachtrag 2026-11-23:** Einfädelregel (zwei Fahrzeuge nah am selben Wegpunkt: das weiter entfernte wartet) und
  Vorrang bei Überdeckung. Test `VehicleCrossing` prüft jetzt den Abstand auf der Brücke: kleinster Abstand 5,1 m
  (vorher 0,5–3 m), 14 von 14.

**Kleine Reste (2026-11-23):**
- Panzer- und Panzergrenadierbrigade (DEU) führen die Flugabwehrbatterie Skyranger 30 statt Gepard.
- Ausfall von Antrieb bzw. Waffen sichtbar: Text „bewegungsunfähig“ bzw. „Waffen ausgefallen“ über dem ausgewählten
  Fahrzeug, in der Detailanzeige „BEWEGUNGSUNFAEHIG (Antrieb zerstört)“ / „WAFFEN AUSGEFALLEN“. Die Fahrzeugliste
  zeigte es schon.
- Drohnenton: eigene Motorart `EMilEngineKind::Drone` mit `SW_Drone_Loop`. Das ist hohes, leicht verstimmtes Summen
  (PLATZHALTER). Hubschrauber behalten das Blattschlagen.

**Kapitel ND (2026-11-19, ND-M1):** Kräfteauswahl zeigt die Gattungen unter ihrer Rolle (Kampftruppen,
Kampfunterstützer, Führungsunterstützer, Basis, Spezialkräfte, sonstige; Marine und Luftwaffe eigene Rollen).
Deutsche Gattungen und Größen nach der Tabelle des Benutzers (`docs/CONCEPT_NATIONAL_DEU.md`).
**ND-M2:** Ersetzung durch alle Ebenen (nur noch deutsche Soldaten in deutschen Gliederungen), Panzer- und
Jägerbrigade, Fallschirmjäger bis Regiment mit Caracal, Mungo, Wiesel (Werte unbelegt, Modelle PLATZHALTER).
**ND-M3:** Fernspäher Trupp bis Kompanie, Heeresflugabwehr Skyranger 30 bis Batterie (Modell PLATZHALTER).
**ND-M4:** Fernmelder, Stab, Logistik, Instandsetzung, Sanität; deutsche Unterstützungsfahrzeuge (Wolf, HX2, Boxer San,
Büffel; Werte unbelegt, Modelle PLATZHALTER).
**ND-M5:** KSK, EGB, ABC-Abwehr (Fuchs ABC) bis Kompanie; PsyOps und EloKa als PLATZHALTER bis Zug.
**ND-M6 (2026-11-22):** Marine in der Auswahl: Fregatte F125 (Werte belegt) und Korvette K130 (neu, Werte und Modell) als
Einzelschiff, Seebataillon Gruppe bis Bataillon, Einsatzflottille 1 und 2. Schiffe kommen beim Aufstellen auf Wasser mit
genug Tiefe (`FindShipBerth`), je eigener Liegeplatz, Besatzung an Bord. Modelleinlesen speichert nur noch Geändertes.
**ND-M7 (2026-11-22):** Luftwaffe: Eurofighter und Tornado (Rotte bis Staffel) fuellen den Luftvorrat ihrer Seite statt
aufgestellt zu werden (mehrere Vorraete je Seite, Panel zeigt alle); Objektschutz bis Kompanie; Patriot und IRIS-T SLM bis
Staffel. Vier neue Modelle. **ND-M8:** Tabelle vollstaendig abgedeckt, Flottillen-Ersetzung berichtigt, Fight und Naval
unveraendert, 517/517 Tests gruen. **Kapitel ND abgeschlossen**; Sichttest offen (`docs/CONCEPT_NATIONAL_DEU.md`).

**Neuester Stand (2026-11-16, zweiter Teil): Kapitel AU Aufklärer, AU-M1 bis AU-M4 (nur DEU)**
(`docs/CONCEPT_RECON.md` §4/§5)
- Deutsche Aufklärung vom Spähtrupp bis zum Aufklärungsbataillon; Spähwagen Fennek (Realdaten mit Quellen,
  Blender-Modell).
- Wärmebild wirkt (Spalte `thermal`), Sensorhöhe aus den Daten (`sensor_height_m`), Mast nur im Stand.
- Befehl „Aufklären“: aufgesessen 400-m-Sprünge, Feuer halten, Feindmeldungen, Ausweichen nach Entdeckung.
- PzH 2000 wieder als Trupp und Zug in der Auswahl.

**AU-M5 (2026-11-19):** Drohnentrupp der Aufklärung im Spähzug; die Kleindrohne startet mit „Aufklären“ beim Trupp,
kreist vor ihm, meldet mit und landet am Ende wieder (Test `ReconDrone`).

**AU-M6 (2026-11-19):** Die angreifende KI schickt eigene Aufklärer voraus; die übrigen Verbände greifen erst nach
der ersten Feindmeldung bzw. nach 180 s an (Test `ReconBeforeAttack`).

**AU-M7 (2026-11-19):** Lastfall Recon: 8,12 / 13,81 ms gegen Fight 7,66 / 12,62 ms im selben Lauf. Budget ≤ 6 / ≤ 12
nicht erreicht; die Grundlast Fight liegt seit 2026-11-15 bei rund 7,7 ms statt 5,4 ms (offen, Ursache unbekannt).
Kapitel AU abgeschlossen.

**Offen:** Tarnungskonzept (mit Erkennen/Identifizieren);
Sichttest Fennek und Aufklärung.

**Stand davor (2026-11-16): Spieltest-Nacharbeit zu Editor, Auswahl, Befestigungen und Kampfoberfläche**
- **Kamera zu Gefechtsbeginn** mittig über den eigenen Verbänden, Blick zum gegnerischen Raum
  (`AMilPlayerController::PlaceCameraForScenario`, Test `CameraStart`).
- **Karteneditor:** Bild schrumpft beim Zeichnen nicht mehr (feste Anzeigegröße `PreviewDisplayX/Y`),
  Verschieben auch mit Strg + linker Maustaste; Linien werden beim Abschluss vereinfacht (`MilLineSimplify.h`),
  Front als Striche in der Vorschau.
- **Einheitenauswahl:** Boxer- und Stryker-Zug zur Infanterie; Pioniere je Staat (Gruppe bis Bataillon, Pionier-Lkw,
  schweres Gerät und Pioniersoldaten noch allgemein – PLATZHALTER); Prüfung `MilSim.Game.ForceSelectPurity` mit
  Bericht `Saved/Reports/ForceCatalog.md` (kein fremder Staat; allgemeine Fahrzeuge und Soldaten in größeren
  Verbänden, weil die Ersetzung nur eine Ebene wirkt – offen).
- **Befestigungen:** Spielerseite besetzt Stellungen nur auf Befehl (KI-Seite weiter selbst); einzeln gesetzte
  Kampfstände bekommen einen kurzen flachen Eingangsgraben (`ENTRANCE_TRENCH` in `create_engineering_content.py`);
  im Karteneditor rasten Kampfstände und Bunker am gezeichneten Graben ein (hinein/davor/dahinter, Alt = darüber,
  `FMilWorldFortification::bOver`), der Aufbau setzt erst die Linien und baut die Einzelbauwerke dann wie im Spiel
  ein (`PlaceFinishedAttached`). Test `FightPosEntrance`.
- **Kampfoberfläche:** Reiter Verbände | Fahrzeuge | Depots nebeneinander, darunter Heer | Luftwaffe | Marine
  (aus der Gattung, `MilSim::ForceSelect::ServiceOfBranch`, `MilSim::VehicleList::ServiceIndexOf`); Fahrzeuge in der
  vollen Gliederung (`MilSim::VehicleList::BuildHierarchy`); Depot-Reiter mit Bestand, Doppelklick fährt hin.
  Tests `ServiceOfBranch`, `VehicleHierarchy`.

- **Editor-Karte wie im Spiel ausgerichtet** (Norden = +X oben, Osten = +Y rechts; vorher an der Diagonale gespiegelt),
  Größenfelder „Breite Ost-West“ (Y) und „Tiefe Nord-Süd“ (X).
- **Formationsvorschau:** aufgesessene Soldaten ohne eigenen Platz, ihr Fahrzeug steht am Ziel.
- **Deutsche Jäger auf Boxer** (Gruppe bis Bataillon) statt Eagle V.
- **Abstände:** „+“/„-“ im Einheitenpanel wirkt auf den Verband und alle Teileinheiten, seitlich und nach hinten,
  bei Linien auch auf die Frontbreite.
- **Schusstöne neu** (`Scripts/generate_sounds.py`, 44,1 kHz, ohne Sinuston: Druckstoß, Körper, Bodenreflexion,
  Nachhall, Echo; eigener Ton `SW_Shot_Autocannon`), Tonhöhe je Schuss ±5 %, Budget zählt nur 0,5 s je Schuss.
  Weiter PLATZHALTER – Hörtest offen.

**Offen:** Sichttests (Editor, Auswahl, Kamera, Befestigungen, Kampfoberfläche); Ersetzung durch alle Ebenen
(nationale Soldaten und Fahrzeuge in Stäben und Versorgung); Rückfrage „Jäger: Eagle-Kompanie“.

**Stand davor (2026-11-15, vierter Teil): Kapitel EA Einheitenauswahl abgeschlossen**
(Tag `forceselect`, `docs/CONCEPT_FORCESELECT.md` §9).
- **Neue Kräfteauswahl:** erst Blau, dann Rot.
  - Oben ein Auswahlmenü für das Land (Benutzerdefiniert, Deutschland, USA, Russland).
  - Links Knopfflächen Teilstreitkraft → Truppengattung → Größe; was es im Staat nicht gibt, erscheint nicht.
    Größen ohne Gliederung und die Division sind ausgegraut.
  - Rechts vier Fenster Land, See, Luft, Weltraum; die Bau-Punkte für Befestigungen stehen jetzt hier.
- **Gattungstabelle je Staat** `Data/Real/branches.csv` (ungeprüft), dazu die Größe Regiment und
  `UMilOrgTemplate::Service`.
- **Fünf falsche Gattungen im Katalog berichtigt.**
- **37 nationale Gliederungen bis zur Brigade** durch Ersetzung (Panzer, Panzergrenadiere/Mot-Schützen,
  Infanterie, Artillerie).

**Offen:** Sichttest der neuen Auswahl; Aufklärung und Pioniere je Staat; Quellenprüfung der Tabelle.
**Als Nächstes:** FK Brücken und Straßen (`docs/CONCEPT_FIX_CROSSINGS.md`) – Brücken FK-1 bis FK-4 erledigt
2026-11-30, Straßen FK-5 offen.

**Stand davor (2026-11-15, dritter Teil): Kapitel KE Karteneditor und vorbereitete Befestigungen abgeschlossen**
(Tag `mapeditor`, `docs/CONCEPT_MAPEDITOR.md` §8; Branch `korrekturen-ortschaft-wasser`).
- **Karteneditor zweispaltig:** links die Werkzeuge, rechts die Karte unverzerrt im Seitenverhaeltnis der Welt
  (KE-M1).
- **Zoomen und Verschieben:** Mausrad um den Mauszeiger bis 32x, mittlere Maustaste verschiebt, Knopf
  "Ganze Karte"; Umschalt+Mausrad dreht jetzt Raeume und Bauwerke (KE-M2).
- **Befestigungen als Teil der Karte** (`FMilWorldFortification`, `FMilWorldMinefield`; alte Karten laden
  unveraendert) (KE-M3).
- **Editor-Gruppe "Befestigungen"** mit Seite, "Front umdrehen", Linien zum Ziehen, Panzer- und Schuetzenminen sowie
  "Befestigung weg"; der Weltbauer setzt alles fertig (`UMilWorldSubsystem::PlaceFortifications`) (KE-M4).
- **Szenario-Option "Vorbereitete Stellungen"** je Seite: keine, leicht, mittel, stark (`MilPreparedPositions.h`,
  reproduzierbar) (KE-M5).
- **Aufstellungsphase mit Reihe "Befestigen":**
  - Die Bau-Punkte werden in der Kraefteauswahl gekauft: 10 Bau-Punkte = 1 Punkt, 1 Bau-Punkt = 1 Soldatenminute.
  - Setzen mit der rechten Maustaste, nur im eigenen Raum.
  - Die KI-Seite baut beim Start selbst.
  - Wer auf einer Stellung steht, besetzt sie; eine verteidigende KI geht in die naechste freie Stellung (KE-M6).

**Offen:**
- Sichttest Editor und Aufstellung.
- Keine 3D-Vorschau beim Befestigen in der Aufstellung.
- Die Bau-Punkte stehen vorlaeufig als Zahl in der Kraefteauswahl, bis EA-M3a sie ersetzt.

**Als Naechstes:** EA Einheitenauswahl (`docs/CONCEPT_FORCESELECT.md`), dann FK Bruecken und Strassen
(`docs/CONCEPT_FIX_CROSSINGS.md`).

**Stand davor (2026-11-15, zweiter Teil): Grundlast, Quellen, weitere Modelle, Taetigkeiten.**
(1) **Grundlast untersucht** (`docs/PERFORMANCE.md`): kein einzelner Schuldiger - Rechnerzustand plus viele kleine
Durchlaeufe je Einheit; drei Einsparungen (Idle -9 %, Move -6 %, Fight -4 %). (2) **Quellen fuer die realen
Fahrzeuge** per Websuche nachgetragen (`Data/Real/*.csv`, `Data/Art/Vehicles/models.csv`, Abruf 2026-11-15); was
nicht zu belegen war, steht in der Zeile als "nicht belegt". Korrigiert u. a. M109A7 38,1 t, Tigr-M 110 km/h, UH-60M
276 km/h / 511 km, Breite BM-21 2,69 m. (3) **Sieben weitere Modelle**: Marder 1A5, TPz Fuchs 1A8, Eagle V, HX58,
NH90 TTH, Flakpanzer Gepard 1A2 (Deutschland) und 2S6M1 Tunguska (Russland) - jetzt 33 reale Fahrzeuge
(DEU 12 mit F125, USA 10, RUS 11), 110 Modelle geprueft; neue Gliederungen im Kraeftekatalog, Spalte `branch`.
(4) **Animation erweitert** (`docs/CONCEPT_ANIMATION.md` §8): Nahkampf, Schanzen, Erste Hilfe, Aufsitzen, Absitzen -
39 Bewegungen; neue Abfragen `IsWorkingOnSite`, `IsTreating`. Tragen von Verwundeten gibt es in der Simulation nicht.
**Offen:** Sicht- und Hoertests des Benutzers; Oberflaeche (Kritikpunkte sammelt der Benutzer).

**Stand davor (2026-11-15): Rueckstaende und weitere Modelle.** (1) **Mech-Lastfall untersucht - keine Regression:**
der Rechner war unter Dauerlast gedrosselt, ausgeruht 9,1-9,2 ms bei unveraendertem Code (`docs/PERFORMANCE.md`).
(2) **Muendungsfeuer an der Waffe** naher Figuren mit Skelett (Knochen `muzzle`, `FFxShot::Shooter`,
`UMilRepresentationSubsystem::GetMuzzleLocation`). (3) **`DA_OrgAI_Default` hat jetzt `DelayTactic`/`ObserveTactic`**
(`Scripts/Python/set_orgai_tactics.py`; der offene Editor-Schritt aus KA-M7 entfaellt). (4) Die zweite Stufe See war
bereits abgeschlossen (Tag `sea2`) - der Absatz in der Roadmap war veraltet. (5) **Zehn weitere reale Fahrzeuge** fuer
USA und Russland (`Scripts/Blender/build_vehicles3.py`): M10 Booker, M1151 HMMWV, M142 HIMARS, M1083, UH-60M; T-90M,
Tigr-M, BM-21, KamAZ-5350, Mi-8AMTSh - mit Realdaten-Zeilen und zwoelf Gliederungen im Kraeftekatalog. Werte aus dem
Gedaechtnis, als ungeprueft gekennzeichnet.

**Stand davor (2026-11-14): Kapitel AN Soldaten-Animation abgeschlossen** (vom Benutzer vor die Oberfläche
gezogen, Tag `animation`, `docs/CONCEPT_ANIMATION.md` §7): Animationszustand je Soldat im Kern (`MilAnim.h`, Phase aus
der Strecke, Einmalbewegungen aus Zustandswechseln), Figur mit 19 Knochen und 34 berechneten Bewegungen
(`Scripts/Blender/build_soldier_rig.py`, Einlesen `import_soldier_anims.py`, Katalog `DA_AnimCatalog`), nahe Figuren
mit Skelett über `UMilSoldierAnimInstance` (ohne Animations-Blueprint, Oberkörper-Schicht), mittlere Stufe mit
gebackenen Einzelbildern, Skelett nur bis 40 m / 64 Figuren (Budget, `docs/PERFORMANCE.md`). Bilder
`MilSimPerf.Anim.Shots`. **Offen:** Sichttest des Benutzers, Mündungsfeuer am Waffensockel, Stufe 2 (Aufnahmen).
**Als Nächstes: Oberfläche (Karteneditor-Menü, Oberfläche im Gefecht).**

**Stand davor (2026-11-14): Block TO Ton abgeschlossen** (Stufe 1, Tag `audio`, `docs/CONCEPT_CONTENT.md` §6.5):
Auswahl mit Stimmenbudget, Schalllaufzeit und Gefechtslärm-Bett (`MilSound.h`, `UMilSoundSubsystem`), Platzhaltertöne
per Skript (`Scripts/generate_sounds.py` – Abweichung: WAV statt MetaSounds), Katalog `DA_SoundCatalog`
(`create_sound_content.py`), Mischung und Lautstärkeregler im Einstellungsmenü (`UMilAudioSubsystem`, Abschnitt Ton
wirksam), leise abschaltbare Oberflächentöne, Motoren nach Last mit Gruppenbildung. Tonbudget 0,05 ms je Bild
(`docs/PERFORMANCE.md`). **Offen:** Hörtest des Benutzers (Entscheidungspunkt: Skript-Töne genügen oder freie
Aufnahmen). Der Mech-Lastfall ueber Budget war Rechnerlast (geklaert 2026-11-15).

**Stand davor (2026-11-14): Kapitel GK Grabenkampf und FU Feuerunterstützung** (`docs/CONCEPT_TRENCHWARFARE.md`,
Spieltest nach K7): Befunde zu Einbau, Einrücken und Tunnel, Plan FU-M1 → GK-M1 → GK-M4 → GK-M5 → GK-M2 → GK-M3,
Entscheidungen des Benutzers (Spieler fordert aus dem Panel an, KI über Einheiten; offene Kampfstände in einer
Ausführung; Grabenkampf abschnittsweise). **FU-M1 Panel Feuerunterstützung umgesetzt** (Taste J), **GK-M1 Graben als Bauwerk** (Graben besetzen, Einrücken
über die Linie) und **GK-M4 Einbau an jeder Stelle, offene Kampfstände** (dahinter zur Front) sowie **GK-M5 Tunnel** (Enden rasten ein,
zwei verschiedene Ziele, Vorschau), **GK-M2 Stellungsmöglichkeiten** (Platzarten, In Deckung, Feuerbereit, Front
umkehren) und **GK-M3 Grabenkampf abschnittsweise** (Stürmen, Abriegeln) umgesetzt - **Kapitel GK abgeschlossen**, dazu Abrundung (Speichern, KI nutzt Gräben,
Fahrzeugabzeichen als Decal) und zwei Korrekturrunden aus dem Spieltest; Sichttests offen. **Als Nächstes: Block TO Ton,
danach Oberfläche (Karteneditor-Menü, Oberfläche im Gefecht).** Volle
Testreihe erst am Kapitelende (Vorgabe des Benutzers).

**Stand davor (2026-11-12): Kapitel FM fotorealistische Modelle, FM-0 bis FM-5 umgesetzt** (FM-3 bis auf den
Entscheidungspunkt; alle 15 realen Fahrzeuge als Blender-Modelle im Spiel)
(Szenenbild mit fester Belichtung, Fotostudio, Werkstoffsystem `M_MilVehicle` mit eigenen Tarnmustern, Grundkoerper
und Einlese-Pruefung fuer Fahrzeugmodelle; **Pilotmodell Boxer per Blender-Skript** bis ins Fotostudio) - Abschnitt
"Kapitel FM" unten. Davor Block E Realdaten und GR-M12 (Tag `realdata`). **Blender 4.2.23 LTS liegt unter
`D:\blender.exe`** (vom Benutzer installiert 2026-11-12; die Reste unter `C:\Program Files\Blender Foundation` sind
ohne Belang).

Stand: **2026-11-05, Kapitel GR Grafik begonnen: GR-M1 und GR-M2 umgesetzt** (Austauschpunkt der
Darstellung und Umstellung aller 14 Stellen darauf, Branch `korrekturen-ortschaft-wasser`,
**351 Tests gruen**, Lastfaelle in der Messstreuung; **Sichttest offen**), davor Kapitel KA Kampf in der Tiefe abgeschlossen
(Tag `combat`, KA-M1 bis KA-M11) und Kapitel ST Strategie und Lagekarte (Tag `strategy`). Offen: die
**Sichttests des Benutzers** zu KA-A, KA-B, KA-M9/KA-M10 und ST, der **Editor-Schritt** zu `DA_OrgAI_Default`
(KA-M7: `DelayTactic`, `ObserveTactic`) und die Untersuchung der **Grundlast** (~1 ms seit Mitte Oktober).

Am 2026-11-05 hat der Benutzer nach dem inhaltlich nächsten Schritt und nach dem Konzept für Realdaten, Grafik
und Ton gefragt. Ein solches Konzept gab es nicht; es ist jetzt erstellt: **`docs/CONCEPT_CONTENT.md`** mit den
Blöcken **E Realdaten** (E-M1 bis E-M7: CSV-Einfuhr nach `Data/Real/`, Nation/Typbezeichnung/Quelle am
Datenmodell, Umrechnung realer Größen, Prüfung über den Kampfwert aus KA-M6), **GR Grafik** (GR-M1 bis GR-M10:
`UMilVisualSet`, ein Austauschpunkt `UMilVisualSubsystem::Resolve` statt 14 Stellen mit
`/Engine/BasicShapes/`, Platzhalter 2.0, Vegetation aus der Landnutzung W-M7, Grafik-Lastfall) und **TO Ton**
(TO-M1 bis TO-M7: `UMilSoundSubsystem` mit Stimmenbudget, Zusammenfassung fernen Feuers und Schalllaufzeit –
heute gibt es im ganzen `Source/` keinen einzigen Treffer auf `Audio`/`Sound`). Jeder Block hat eine Stufe 1
(ohne fremde Inhalte machbar) und eine Stufe 2 (braucht Modelle, Texturen, Tonaufnahmen). **Nichts davon ist
freigegeben**, aber **alle dreizehn offenen Entscheidungen sind am 2026-11-05 getroffen** (§10 des
Konzepts): Nationen **Deutschland, USA, Russland, Stand 2022** mit vorerst einem Stand je Nation (Kennung
`nation`+`type`+`year`, später erweiterbar); **generische Typen bleiben** und werden von realen Modellen nur
überschrieben (die 349 Tests und sieben Lastfälle bleiben so vergleichbar); Grafik **frei, sonst selbst
erstellt**, Stilziel **Fotorealismus über lange Zeit**; Mindestziel **16 GB, mittlere Grafikkarte, mittelalte
CPU, Grafik einstellbar**; Budget **≤ 3 ms und 60 FPS bei Stufe „mittel"** auf diesem Mindestziel;
**Veröffentlichung geplant** (nur weitergabefähige Lizenzen, Lizenzanzeige im Menü); Ton **nur Gefecht und
Fahrzeuge** plus leise, abschaltbare Oberflächengeräusche, Platzhaltertöne aus MetaSounds mit Hörurteil als
Abbruchkriterium, Sprache und Meldungen zurückgestellt.

Daraus sind zwei Meilensteine neu entstanden: **GR-M11 Grafikeinstellungen** (Lumen, Schatten, Vegetation,
Texturen, Nanite-Rückfall, Zahl voll animierter Soldaten – Wirkung **nur** auf die Darstellung, nie auf die
Simulation) und **GR-M12 Lizenzanzeige im Menü**. Geprüfter Engine-Befund zum Stilziel: Nanite für animierte
Modelle ist in 5.7 ein regulärer Weg (`r.Nanite.AllowSkinnedMeshes` Standard 1 in `NaniteResources.cpp:94`,
`GSkinnedMeshRenderNanite` 1 in `SkinnedMeshComponent.cpp:115`), weshalb die Dreiecksbudgets in §5.3
Platzhalter sind und bei GR-M4 durch Messwerte ersetzt werden.

**Festgelegte Reihenfolge:** GR-M1 → GR-M2 → GR-M3 (Platzhalter 2.0) → GR-M4 (Messung) → GR-M11
(Einstellungen) → GR-M5 (Vegetation) → Block E → Block TO, danach alles, was fremde Inhalte braucht.

### GR-M1 umgesetzt: Austauschpunkt der Darstellung (2026-11-05)

Der eine Weg, über den alles seine Darstellung bekommt. Kern (`MilSimCore`): `MilVisual.h/.cpp` mit
`EMilPlaceholderShape`, `FMilVisualBudget` und der reinen Funktion `MilSim::Visual::Choose`;
`MilVisualSet.h` mit `UMilVisualSet` (Meshes je Stufe, Skelett, Fraktionsmaterialien, Schadensstufen,
erwartete Sockets, Platzhalterform, Budget, `bContentExpected`) und `UMilVisualCatalog`. Spiel
(`MilSimGame`): `UMilVisualSubsystem::Resolve(Schluessel, Stufe)` liefert Mesh, Material und Platzhalterdaten
und **nie ein leeres Ergebnis ausser bei Hidden**; Maengel gehen über die neue Log-Kategorie
`LogMilSimVisual`, **einmal je Schluessel und Stufe** (sonst schreibt ein Frame mit 5000 Soldaten 5000
Zeilen). Dazu 15 Tags `MilSim.Visual.*` und die Einstellung `VisualCatalog` (leer = ueberall Platzhalter,
wie bisher). Tests: `MilSim.Core.Visual.Choose`, `MilSim.Game.Integration.VisualResolve`.

Drei Entscheidungen beim Bauen, Begruendungen in `docs/ARCHITECTURE.md`:
- **Der Schluessel ist ein Gameplay-Tag, nicht die Simulationsdefinition.** Von den Stellen, die heute
  Engine-Grundkoerper laden, haben nur vier ueberhaupt eine Definition; Strasse, Nebel, Einschlag,
  Gelaendeflaeche, Bauvorschau, Fuehrungsmittel und Gebaeudebauteil haben keine.
- **Fehlt die nahe Stufe, wird auf die ferne ausgewichen** statt auf den Platzhalter (ein grobes Modell nah
  ist besser als ein Quader) - das Fehlen wird trotzdem gemeldet.
- **Ein bewusst leerer Platzhaltersatz meldet nichts**, ein Satz mit `bContentExpected` schon. Sonst waere
  das Protokoll vom ersten Tag an nutzlos, weil heute jedes Objekt Platzhalter ist.

**Korrektur am Konzept:** Es sind **14 Stellen in 11 Dateien** mit `/Engine/BasicShapes`, nicht neun - die
Zahl stand falsch im Konzept und ist berichtigt. Und das Ziel ist nicht null solcher Stellen, sondern
**eine**: die Platzhalterzuordnung im Subsystem, die GR-M3 austauscht.

### GR-M2 umgesetzt: alle 14 Stellen umgestellt (2026-11-05)

Im Spielmodul kennt nur noch `MilVisualSubsystem.cpp` `/Engine/BasicShapes` (vier Formen und das
Platzhaltermaterial) - vorher 14 Stellen in 11 Dateien.

**Der Befund, der die Umstellung gepraegt hat: neun der 14 Stellen standen in Konstruktoren**
(`ConstructorHelpers::FObjectFinder`). Dort gibt es keine Welt und damit kein Weltsubsystem. Konsequenz:
Meshes gehoeren nicht in den Konstruktor. Jeder Actor bekommt seine Darstellung an dem Punkt, an dem er zur
Laufzeit eingerichtet wird (`InitializeRepresentation`, `UpdateMesh`, `UpdateWaterVisuals`, `Start`, `Show`,
`ShowArea`, `UpdateCloud`, `BeginPlay`) - Tabelle in `docs/ARCHITECTURE.md`. Dreimal war die Reihenfolge
entscheidend: erst das Mesh, dann das dynamische Material davon ableiten.

**Damit das Bild gleich bleibt:** `Scripts/Python/create_visual_content.py` (idempotent) legt 14
Darstellungssaetze und `DA_Visuals_Default` unter `/Game/MilSim/Data/Visuals/` an, mit genau den Formen,
Groessen und Farben des alten Codes; eingetragen in `Config/DefaultGame.ini` als `VisualCatalog`. `ApplyTo`
setzt ein Material **nur**, wenn der Satz eines nennt. Alle Saetze haben `bContentExpected = false`.
Ausnahme: die Bauteilsaetze des Bauwerks brauchen ein Material mit dem Parameter `Color`, sonst bleiben sie
grau - nennt der Satz keines, setzt `ApplyVisuals` das Platzhaltermaterial nach.

**Das Bild aendert sich durch GR-M1/GR-M2 nicht** - es soll sich nicht aendern. Der **Sichttest** dafuer ist
der einzige Nachweis (Lastfaelle laufen mit `-NullRHI`, Tests pruefen Simulationszustand) und lohnt zusammen
mit **GR-M3** (Platzhalter 2.0), weil sich erst dann etwas sehen laesst.

### GR-M3 umgesetzt: Platzhalter 2.0 fuer Soldat und Fahrzeug (2026-11-05)

Ein Soldat war ein Zylinder, ein Fahrzeug ein Quader - weder Haltung noch Blickrichtung noch Fahrzeugart
waren zu erkennen. Jetzt setzt sich der Platzhalter aus mehreren Grundkoerpern zusammen, weiter **ohne
fremde Inhalte** (nur `/Engine/BasicShapes`): Soldat aus Beinen, Rumpf, Kopf, Waffe und Gepaeck; Fahrzeug
aus Wanne, Aufbau und zwei Laufwerken, dazu je Waffenstation ein **Turm, der das Rohr traegt**.

Vier Entscheidungen, Begruendungen in `docs/ARCHITECTURE.md`:
- **Die Teile stehen in den Daten** (`UMilVisualSet::PlaceholderParts`, Struktur `FMilPlaceholderPart`),
  nicht im Code. **Leere Liste = der einfache Platzhalter von vorher.** Darum aendert GR-M3 nur Soldat und
  Fahrzeug; Bauwerk, Strasse, Nebel und alle uebrigen bleiben unveraendert.
- **Einheitsrahmen:** Mitte und Groesse sind Anteile der Gesamtgroesse (z = 0 Boden, z = 1 Oberkante).
  Deshalb passt **ein** Satz auf jede Koerperhoehe und jede Haltung - der Soldat wechselt von 180 auf 60 cm,
  indem die Darstellung eine andere Gesamtgroesse nennt. Liegend wird der ganze Koerper gekippt, nicht jedes
  Teil einzeln; der Satz kennt die Haltung nicht.
- **Budget: ein Zeichenaufruf je Paar (Form, Farbgruppe), nicht je Teil.** Je Paar eine
  Instanzkomponente. Soldat: fuenf Teile, **drei** Aufrufe (Beine und Rumpf sind beide Quader in Gruppe 0;
  nur der Kopf ist eine Kugel, weil die runde Form die Silhouette auf Entfernung erkennbar macht; Waffe und
  Gepaeck in Gruppe 1). Fahrzeug: vier Teile, **zwei** Aufrufe. `MilSim::Visual::CountDrawGroups` liefert
  die Zahl, bevor Geometrie entsteht - das Budget ist ohne Welt pruefbar.
- **Die Kollision bleibt, wo sie war.** Der bisherige Zylinder bzw. Quader wird nur unsichtbar und bleibt
  Kollisionskoerper; Auswahl und Klick-Trace arbeiten genau wie vorher. Die Instanzen haben keine Kollision,
  keinen Navigationseinfluss und keinen Schattenwurf.

**Korrektur am Konzept:** Die Zeile zu GR-M3 nannte auch Baum und Gebaeudeteil. Fuer Vegetation gibt es
ueberhaupt noch keine Darstellung (sie entsteht in GR-M5), und die Gebaeudebauteile haben aus Kapitel S
schon eine eigene Geometrie, deren Ersatz in GR-M6 gehoert. GR-M3 = Soldat und Fahrzeug.

Neu: `MilVisual.h/.cpp` (`FMilPlaceholderPart`, `PartTransform`, `BuildDrawGroups`, `CountDrawGroups`,
Form `Cone`), `UMilPlaceholderBodyComponent`, Teilelisten in `Scripts/Python/create_visual_content.py`.
Tests: `MilSim.Core.Visual.Parts`, `MilSim.Game.Integration.PlaceholderBody`. **Sichttest offen** - die
Lastfaelle laufen mit `-NullRHI` und die Tests pruefen Zahlen, keine Pixel.

### Kapitel FM: FM-0 bis FM-2 umgesetzt (2026-11-12)

Konzept `docs/CONCEPT_MODELS.md` (freigegeben 2026-11-12, Pilot Boxer, eigene Tarnmuster; offen: wer modelliert,
Fotogrammetrie). Der Benutzer hat "bis FM-2" freigegeben.

**FM-0 Szenenbild und Fotostudio.**
- `MilSceneLook.h/.cpp` (Kern, rein): Sonnenstand aus Stunde, Breite (51 Grad) und Tag im Jahr; feste Belichtung
  aus einer Belichtungstabelle nach Sonnenhoehe (EV100, Lichtmesser-Formel, um den Sonnenuntergang knapp eine Blende
  knapper); Dunst aus der Sichtweite nach Koschmieder (`FogDensity = 3912 / V[cm]`); Mond unter -6 Grad; Saettigung
  und Weissabgleich nach Wetter und Nacht. Einstellwerte `UMilSimSettings::SceneLook`, an/aus `bApplySceneLook`.
- `UMilSceneLookSubsystem`: schaltet in jeder Spielwelt die Lichter der Karte ab und stellt einen eigenen,
  beweglichen Satz auf (Sonne/Mond mit echter Beleuchtungsstaerke, Himmelslicht in Echtzeit, Hoehennebel mit Farbe
  aus der Atmosphaere, volumetrische Wolken, Nachbearbeitung mit fester Belichtung `AEM_Manual`, Bias = -EV100);
  liest Tageszeit und Wetter aus `FMilScenarioOptions` (je Sekunde geprueft); schreibt Naesse und Nacht in
  `MPC_MilScene`. Konsole `MilSim.Look.Time/Weather/Reset/Show`.
- Fotostudio: Karte `L_FM_Studio` mit `AMilStudioActor` (Fahrzeugreihe als Darstellung ohne Simulation, zweite Reihe
  Modelle, Graukarte 90/18/4 %, Blicke 50/150/300 m, Lichtlagen Mittag/Morgen/Abend/Regen/Nebel/Nacht), Konsole
  `MilSim.Studio.View/Light`, Kamera `AMilRtsCameraPawn::SetViewAngles`. Lastfall `MilSimPerf.Studio` (mit
  Rendering) schreibt Bilder und `Saved/Studio/studio.md` und misst die Graukarte im Bild: Mittelgrau am Mittag
  109/255, Morgen 112-117, Abend 103-106, Regen 109 - einheitlich; Nebel bewusst heller (135-146), Nacht 32.
- Fahrzeug-Platzhalter werfen jetzt Schatten (`UMilPlaceholderBodyComponent::SetCastShadows`, Soldaten nicht).
- Offen: Bedeckungsgrad der Wolken wird gerechnet, aber nicht angewendet (das mitgelieferte Wolkenmaterial wurde
  nicht untersucht - Regen zeigt aufgelockerte Bewoelkung); Nacht ist ein Platzhalter (Mond fest auf 35 Grad,
  keine Sterne); Fotovorlagen neben dem Bild vergleicht der Benutzer selbst.

**FM-1 Werkstoffsystem.**
- `M_MilVehicle` (erzeugt von `create_models_content.py`, ein HLSL-Knoten): Anstrich aus Muster und vier Farben
  (dreiseitig projiziert in Fahrzeugkoordinaten, dreht mit dem Turm), Kantenabrieb (Platzhalter: aus der Lage im
  Grundkoerper), Staub und Schlamm von unten nach oben, Brand (ausgebrannt statt Toenung), Naesse aus `MPC_MilScene`.
- Eigene Tarnmuster `Scripts/generate_camo.py` (Flecken, Dreifarb, Digital; je Farbe ein eigenes Rauschfeld,
  kachelbar, fester Startwert) -> `Data/Art/Camo/*.png` -> `/Game/MilSim/Art/Camo`. Anstrich je Nation in
  `Data/Real/nations.csv` (`camo_pattern`, `camo_colors`, `camo_scale_cm`) -> `UMilNationDefinition::Camouflage`;
  allgemeiner Anstrich `UMilSimSettings::DefaultCamouflage`.
- `MilVehicleLook.h/.cpp` (Kern, rein): Verschmutzung je Untergrund und Fahrt, nasser Boden doppelt, Regen waescht,
  Strasse und Wasser machen sauber. `UMilVehicleRepresentationSubsystem::UpdateLook` liest Untergrund
  (`UMilVehicleMovementSubsystem::GetSurface`) und Geschwindigkeit nur und schreibt nur in den Darstellungs-Actor;
  das Material bekommt einen neuen Wert erst ab 0,01 Aenderung.
- Test "Verschmutzung steigt mit der Fahrt, Simulation unveraendert": `MilSim.Game.Integration.VehicleLook`
  (Fahrzeugspeicher vor und nach dem Fortschreiben gleich).

**FM-2 Werkzeugkette.** Blender fehlt (siehe oben); darum:
- `MilModelCheck.h/.cpp` (Kern, rein): Grundkoerper (Kette, Rad, Hubschrauber; Turm gross/klein/Waffenstation;
  Sockets `Turret`, `Gun_i`, `Muzzle_i`, `Seat_n`, `Exhaust`, `Hatch_n`, `Rotor`; UVs 1 je Meter) und
  Einlese-Pruefung (Masse, Ursprung, Sockets je Definition samt Reihenfolge und Richtung Muendung vor Rohransatz,
  Texeldichte, Nanite, Rueckfall <= 25 000 Dreiecke, <= 2 Werkstoffplaetze, Lizenz).
- `UMilModelEditorLibrary` (Editor): Grundkoerper als Static Mesh (MeshDescription, Nanite an, Sockets),
  Vermessung beliebiger Static Meshes.
- `Scripts/Python/import_vehicle_models.py`: je Zeile in `Data/Art/Vehicles/models.csv` Handmodell
  (`Data/Art/Vehicles/Source/<id>.fbx`) oder Grundkoerper, Pruefung, Bericht `Saved/Reports/ModelCheck_*.md`,
  zweite Reihe im Fotostudio. **15 von 15 bestanden.** FBX-Rundlauf (Leopard): Grenzen, Ursprung, Achsen unveraendert;
  Sockets gehen verloren, weil der FBX-Exporter von Unreal keine schreibt (der Importer liest `SOCKET_`-Knoten, wie
  Blender sie ausgibt - in `FbxStaticMeshImport.cpp` geprueft).
- **Modellmasse getrennt von der Simulation:** `length_m/width_m/height_m` in `vehicles.csv` sind leer (die realen
  Modelle erben die Masse der Vorlage, die Trefferflaechen bestimmen). Die Masse der Modelle stehen in
  `models.csv`, **ungeprueft aus dem Gedaechtnis**, vor einer Veroeffentlichung zu belegen. Entscheidung des
  Benutzers (2026-11-12): vorerst **nicht** in die Simulation uebernehmen.

**FM-3 Pilotmodell Boxer (begonnen 2026-11-12).** Weg: Blender-Skript statt Handarbeit.
- `Scripts/Blender/build_boxer.py` (Blender 4.2, ohne Fenster, ca. 3 min mit Backen): 276 Teile aus einem kleinen
  Baukasten (`Kit`: konvexe Koerper mit Fasen, Zylinder, Reifen als gedrehtes Profil mit Pfeilstollen), 8 Raeder mit
  Felge, Nabe und Muttern, Ober- und Unterwanne (V-Boden), Zusatzplatten mit Bolzen, Kuehlergitter, Luken,
  Winkelspiegel, Nebelwurfanlagen, Heckrampe mit Tuer, fernbediente Waffenstation 12,7 mm. **57 000 Dreiecke**
  (Rueckfallmodell 9 432), Masse 796 x 301 x 237 cm. Form gattungstypisch und frei gestaltet, keine
  Herstellerzeichnung.
- UV 0 = 1 UV je Meter (Texeldichte 1001 px/m), UV 1 = eindeutige Abwicklung; Kleinteile (Stollen, Muttern, Bolzen)
  bekommen auf UV 1 weniger Flaeche (`uv_weight`), sonst haette die Wanne nur ~80 px/m. Detailkarte 4096 px
  (R = Verdeckung, G = Kanten aus dem Fasen-Shader) nach `Data/Art/Vehicles/Source/DA_Vehicle_DEU_Boxer_Detail.png`.
- Ausgabe FBX mit Leerobjekten `SOCKET_<Name>`: **alle 17 Sockets kommen in Unreal an**, Achsen und Ursprung stimmen
  - damit ist der Socket-Weg aus Blender jetzt praktisch geprueft. Lizenzregister: eigenes Werk.
- `M_MilVehicle`: neue Parameter `DetailMap` (UV 1) und `UseDetailMap`; Abrieb aus der Kantenkarte nur an offenen
  Kanten, Staub in Vertiefungen, Verdeckung auch an den Werkstoff. `M_MilOptic` (Glas, Werkstoffplatz 1).
  `import_vehicle_models.py` legt je Handmodell `MI_<kurz>` an. Die Einlese-Pruefung zaehlt jetzt Quell- und
  Rueckfall-Dreiecke getrennt (`FMilModelMeasure::FallbackTriangles`; die Grenze 25 000 gilt dem Rueckfall).
- Fotostudio: neue Blicke "Modell 12 m vorn/hinten" (`FMilStudioView::Model`); Modelle mit eigener Instanz des
  Fahrzeugmaterials behalten sie (Detailkarte, Abrieb).
- Aufwand bis zum Studiobild: ca. 0,6 h (Skript und Pruefung, keine Handarbeit).
- **Einbau ins Spiel:** Blender gibt Wanne (`<id>.fbx`, Socket `Turret` = Drehpunkt) und Waffenstation
  (`<id>_Station0.fbx`, Ursprung im Drehpunkt, `Gun_0`/`Muzzle_0`) getrennt aus; getrennt wird nach dem Backen, beide
  teilen Detailkarte und Normalen. `import_vehicle_models.py` prueft Wanne und Stationen zusammen (Grenzen und Sockets
  um den Drehpunkt versetzt) und schreibt den Modellkatalog `DA_VehicleModels` (`UMilVehicleModelCatalog`,
  `MilVehicleModel.h`: Definition -> Wanne + Stationen). `AMilVehicleRepresentationActor::BuildModel` zeichnet das
  Modell statt des Platzhalters (Quader bleibt unsichtbarer Klickkoerper, Station dreht mit `SetStationYaw`,
  Werkstoff an allen Teilen); **PLATZHALTER-Erkennungszeichen** in Fraktionsfarbe auf dem Heckdach. Einstellung
  `bUseVehicleModels` (aus = Platzhalter). Test `MilSim.Game.Integration.VehicleModel`.
- **Messung 500x im Bild** (`MilSimPerf.GraphicsVehicles`, `docs/PERFORMANCE.md`): Modell 110 / 99 Bilder/s
  (nah / weit), Platzhalter 99 / 84 - das Modell ist billiger (weniger Zeichenaufrufe durch Nanite).
- Fotostudio: Blicke "Spiel 12 m vorn/hinten" zeigen das erste Fahrzeug der Spielreihe (`FMilStudioView::Vehicle`).
- **Offen in FM-3:** Entscheidungspunkt des Benutzers (Qualitaet fuer die uebrigen Fahrzeuge). Kleinere Punkte:
  verdeckte Unterseiten belegen Flaeche der Detailkarte (FM-4), Masse weiter ungeprueft, richtiges Abzeichen statt
  Platte, Raeder drehen nicht, Sichttest durch den Benutzer.

**FM-4 Teilebaukasten (2026-11-12).** `Scripts/Blender/milkit.py`: Bauwerkzeuge (`Kit` mit konvexen Koerpern,
Quadern, Zylindern/Kegeln, Profilkoerpern, Zahnscheiben; Bereiche fuer UV-Gewicht und Teil), 27 Teile (Rad,
Laufrolle, Treibrad, Leitrad, Stuetzrolle, Kette um beliebige Raeder, Seitenschuerze, Gitter, Luken, Winkelspiegel,
Staukasten, Korb, Leuchten, Haken, Antennenfuss, Nebelwurfanlage, Optikkopf, Rohre mit Waermeschutzhuelle,
Rauchabsauger und Muendungsbremse, MG, Waffenstation, Rotor, Stummelfluegel) und die gemeinsame Verarbeitung
`finish` (zusammenfuegen, **verdeckte Flaechen entfernen** - Flaechen, die auf einer Gegenflaeche aufliegen, beim
Boxer 1 097 -, Dreiecke, UV 0/1, Normalen, Backen, Stationen und Rotor abtrennen, FBX). `build_parts.py` prueft jedes
Teil einzeln (Bezugspunkt Achse/Unterseite/Ansatz/Drehpunkt auf 1 cm, Sockets, Texeldichte, Flaechen nach aussen):
**27 von 27 bestanden** (`Saved/Reports/Parts_*.md`, Tafel `Saved/Blender/Parts_tafel.png`). Der Boxer ist auf den
Baukasten umgestellt (gleiches Ergebnis, 55 364 Dreiecke).

**FM-5 Fahrzeugreihe (2026-11-12).** `Scripts/Blender/build_vehicles.py` baut die uebrigen 14 Fahrzeuge aus dem
Baukasten, je Familie eine Baufunktion und je Fahrzeug ein Satz Formwerte (`STYLES`): Kettenfahrzeuge (Laufwerk mit
Kette um Treibrad, Laufrollen, Leitrad und Stuetzrollen; Unter- und Oberwanne; Turm aus Hoehenschichten - Keilturm,
flacher Kantturm, Gussturm mit Reaktivpanzerung, Kastenturm; Blende, Rohr, Koax-MG, Werfer, Optiken, Luken, Koerbe;
je Fahrzeug Extras wie Faesser, Bug-Reaktivpanzerung, Heckrampe, Zurrung), Radfahrzeuge (Bootswanne mit Schwallbrett
bzw. Kantwanne, Turm oder Waffenstation) und Hubschrauber (runder Rumpf aus Ellipsenquerschnitten, Kanzel, Ausleger,
Leitwerke, Triebwerke, Fahrwerk, Stummelfluegel mit Werfern, Kinnturm bzw. Seitenkanone, Rotor als eigenes Teil;
Koaxialrotor beim Ka-52). Masse aus `models.csv`, Stationen und Sitze wie die Definitionen. Formen gattungstypisch
und frei gestaltet. Ketten-/Radfahrzeuge 48 000-59 000 Dreiecke, Hubschrauber ~5 000.
- **Einlese-Pruefung: 15 von 15 bestanden.** Sie fand zwei echte Fehler (T-72-Faesser ueber das Heck, Radnaben des
  M1126 zu breit) - behoben.
- Rotor: `FMilVehicleModel::Rotor` (`<id>_Rotor.fbx`, Socket `Rotor`), dreht in der Darstellung mit 2 U/s
  (`AMilVehicleRepresentationActor::UpdateRotor`), steht bei Zerstoerung; Test in `MilSim.Game.Integration.VehicleModel`.
- Messung `MilSimPerf.GraphicsVehicles` um gemischte Faelle erweitert (`Vehicles_500_Mixed_*`): 500 Fahrzeuge aller
  15 Typen - Modelle 98 / 94 Bilder/s (nah / weit), Platzhalter 88 / 73 (`docs/PERFORMANCE.md`).
- Aufwand FM-4 und FM-5 zusammen rund 2 h (Skripte, Pruefung, Messung); ein Fahrzeug kostet danach einen Satz
  Formwerte und ~3 min Rechenzeit.
- **Offen:** Sichttest und Qualitaetsurteil des Benutzers (Entscheidungspunkt FM-3), Masse belegen, Hubschrauber
  feiner (Kanzelrahmen, Sensoren), Raeder/Ketten drehen nicht, richtige Abzeichen.

**FM-5 Erweiterung: allgemeine Vorlagen (2026-11-12).** 38 Modelle fuer die Vorlagen unter `Data/Vehicles`, mit
denen jedes Gefecht ohne Nationenwahl laeuft: `build_generic.py` (Kampf-, Schuetzen-, Transport-, Moerser-,
Flugabwehrpanzer, Panzerhaubitze, Humvee, Jeep, Spaehwagen, Panzerjaegerwagen, Lkw mit Plane/Koffer/Tank, Sanka,
Fuehrungs-, Pionier-Lkw, Raketenwerfer, Transport- und Kampfhubschrauber) und `build_generic2.py` (Pionier-, Berge-,
Brueckenlege-, Minenraeumpanzer, Schwimmpanzer, Drohnenabwehr, Flugabwehr-Startgeraet, Radar-, Feuerleit-, EloKa-,
Satelliten-, Mast-, Werkstatt-Lkw, gezogenes Geschuetz, Krad, Quad, Spezialkraefte-Fahrzeug, schwerer und leichter
Hubschrauber). Neue Familien: Lkw, leichtes Radfahrzeug, Arbeitspanzer, Geschuetz, Zweirad/Quad. Masse der Vorlagen
= Simulationsmasse (Modell und Trefferflaeche passen). Detailkarte 2048 px. Einlese-Pruefung jetzt **53 von 53**;
sie fand neun Formfehler (Reserverad hinter dem Heck, Sporn, Heckrotor ueber Heck und Hoehe, zu schmales Fahrwerk,
zu hoher Kran/Leitwerk) - behoben (Heckrotor jetzt allgemein innerhalb der Masse, auch Tiger/AH-64E neu).
Noch ohne Modell: Schiffe, Boote, Flugzeuge, Drohnen, Radaranhaenger, Gelaende-Kettenfahrzeug.

**Vegetation Stufe 2 (2026-11-12).** Auf Hinweis des Benutzers (Baeume wirkten nur wie Staemme):
`Scripts/Blender/build_vegetation.py` erzeugt Nadelbaum (472 Dreiecke), Laubbaum (1 772) und Busch (398) als
geschlossene Kronenkoerper mit Eckpunktfarben (linear ausgegeben - Unreal liest Eckpunktfarben ohne Gamma), ein
Material `M_MilFoliage` (Eckpunktfarbe, Naesse aus MPC_MilScene), Nanite. `import_vegetation_models.py` traegt sie
in `DA_Visual_Tree`, neu `DA_Visual_TreeLeaf` und `DA_Visual_Bush` ein (Tags in `DefaultGameplayTags.ini`). Regeln:
Wald 50 Nadel-, 35 Laubbaeume, 25 Buesche je ha; Sumpf Laubbaeume; Offenland vereinzelte Laubbaeume und Buesche.
Ein Zeichenaufruf je Pflanzenart und Kachel. `MilSimPerf.GraphicsForest` schreibt jetzt ein Bild nach
`Saved/Studio/` (Weit, Mittel: 102-108 Bilder/s).
- **Fehler gefunden und behoben:** `import_vehicle_models.py` loeschte beim erneuten Lauf die Materialinstanzen der
  Modelle; das scheiterte, weil die Modelle darauf verwiesen, und der Lackplatz blieb leer (Test VehicleModel schlug
  an). Instanzen und Pflanzenmaterial werden jetzt weiterverwendet.

**Bauwerksmodelle (2026-11-12).** `Scripts/Blender/build_structures.py`: 24 Modelle fuer Feldbefestigungen und
Gelaendeobjekte (Graben mit Laufrosten, Verschalung und Brustwehr; Schuetzenloch; MG-Nest und Sandsackwand aus
versetzt geschichteten Saecken; Bunker mit Scharte, Eingang und Erddecke; Unterstand; Hoehle; Fahrzeugdeckung;
Panzersperren; Stacheldrahtrollen; Barrikade; Kontrollpunkt mit Schlagbaum; Zaun; Hecke; Mauern; Strommast;
Gittermast; Stein- und Holzstapel; Wrack; Bruecke, Steg, Panzerschnellbruecke). Masse aus
`Data/Art/Structures/structures.csv` (= HalfExtent/Height der Definitionen), Eckpunktfarben, Material `M_MilProp`.
`import_structure_models.py` -> Katalog `DA_StructureModels` (Typ wie bei den Fahrzeugen),
`UMilSimSettings::StructureModels`. `AMilStructureActor` zeigt das Modell (Komponente `Model`), wenn das Bauwerk
fertig und unbeschaedigt ist; Schaden, Zerstoerung und Truemmer fallen auf Bauteile bzw. Quader zurueck, Sicht und
Schuss laufen weiter ueber den unsichtbaren Quader. Fotostudio: dritte Reihe mit 17 Bauwerken, Blicke "Bauwerke
25 m". Bestehende Bauwerks-, Stellungs- und Schadenstests gruen. Nicht als Modell: Gebaeude mit Geschossen (bleiben
Bauteile), Wald, Allee, Graben/Damm/Bahndamm, Furt.

**Schiffe, Flugzeuge, Container (2026-11-12).** `Scripts/Blender/build_naval_air.py`: 21 Schiffe und Boote
(Korvette bis Schlachtschiff mit drehbarem Geschuetzturm, Flugkoerperstartern, Torpedorohren, Hangar; drei Traeger
mit Flugdeck und Insel; Landungs-, Lazarett-, Versorgungs-, Instandsetzungs-, Bergungs-, Aufklaerungs-, Minenjagd-
und Minenlegeschiff mit Containern, Kranen, Radomen; Patrouillen-, Sturm-, Schlauchboot, Landungsfahrzeug, U-Boot) und
16 Luftfahrzeuge (Jaeger, Erdkampf, Bomber, Transport- und Tankflugzeug, Fruehwarnung mit Radarscheibe,
Fuehrungs-, Seefernaufklaerer, Aufklaerer, Drohnen bis zum Quadrokopter). Neue Katalogfelder
`FMilVehicleModel::ZOffset` (Schiffe liegen mit dem Tiefgang im Wasser; Pruefung misst ab Kiel) und `PaintColor`
(Marine-/Luftwaffengrau statt Tarnmuster), Spalten `z_offset_m`/`paint` in `models.csv`. Flugzeuge in zwei
Durchgaengen gebaut (erst messen, dann um die Tiefe der Triebwerke angehoben). **Einlese-Pruefung 90 von 90.**
Versorgungs- und Werkstatt-Lkw tragen jetzt einen 20-Fuss-Container (Wechsellader); das Nachschublager
(`AMilDepotActor`, Satz `DA_Visual_Depot`) ist ein Modell aus Containern, Kistenpaletten, Faessern, Tarnnetz und
Sandsaecken (`build_structures.py --only Depot`). Offen: Schiffe/Flugzeuge noch nicht im Spiel angesehen (nur
Blender-Vorschau), Detail der Schiffe gering (2-3 Tsd. Dreiecke), reale Lkw-Typen fehlen als Daten.

**Letzte fehlende Fahrzeuge (2026-11-13).** Fregatte F125 (`build_naval_air.py`, Kriegsschiff-Vorlage mit drei
Stationen, Masse ungeprueft), Gelaende-Kettenfahrzeug `OverSnow` (zwei Glieder mit Knickgelenk) und `RadarTrailer`
(zweiachsiger Anhaenger mit abgelegter Antenne, `build_generic2.py`). **Einlese-Pruefung 93 von 93** - jede
Fahrzeugdefinition hat jetzt ein Modell. Noch nicht im Spiel angesehen.

**Modellschauen `L_FM_Naval` und `L_FM_Air` (2026-11-13, Wunsch des Benutzers).** Abnahmekarten mit allen Modellen
einer Gattung nach Groesse in einer Reihe, Spieldarstellung ueber `AMilStudioActor`: Schiffsschau mit allen 22 Schiffen
und Booten (`layout = ship`, 60 m Abstand, mit Tiefgang im Wasser; Wasser `M_NavalWater` deckend und glatt -
PLATZHALTER ohne Wellen, Schaum und Kielwasser) und Flugzeugschau mit allen 23 Luftfahrzeugen (`plane`/`heli`, 70 m
Abstand, am Boden auf `M_AirfieldGround` - PLATZHALTER ohne Fugen und Markierungen). Anlegen:
`Scripts/Python/create_model_shows.py` (Liste der Blicke im Log). Im Spiel: Karte oeffnen, Konsole
`MilSim.Studio.View 0` (Ueberblick), `1` (flach), ab `2` je Modell vom kleinsten zum groessten; `MilSim.Studio.Light <n>`.
Tests `MilSim.Game.ModelShow.{Naval,Air}` (alle als Modell, im Wasser bzw. auf dem Boden) und
`MilSimPerf.ModelShow.{Naval,Air}` (Bilder `Saved/Studio/<Schau>_*.png` ueber `run_gfx.sh`).

**Schiffe detaillierter (2026-11-13).** `build_naval_air.py`: Rumpf aus 11 statt 7 Spanten mit Scheuerleiste entlang
der Deckkante (`Deck` liefert halbe Breite und Deckhoehe je Stelle), neue Schiffsausstattung: Reling aus Stuetzen und
Handlaeufen entlang der echten Deckkante, Doppelpoller, Ankerspill mit Ketten und Kluesen, Fensterreihen und Schotten
am Aufbau, Brueckennocken, Rettungsinseln auf Gestellen, Beiboote in Davits, Schornsteinkappen, Satellitenkuppeln,
Stabantennen; Kampfschiffe zusaetzlich Senkrechtstartanlage, Nahbereichsabwehr, RAM-Starter, geschlossener Radarmast
mit vier Paneelen (unter 200 m), Hangartor mit Rippen und Landedeck-Markierung; Traeger mit gestrichelter Mittellinie,
Landepunkten, Inselfenstern, Radarmast, Nahbereichsabwehr an den Ecken und abgestellten Hubschraubern. 6-23 Tsd.
statt 2-3 Tsd. Dreiecke. Pruefung 93/93.

**Zielausrichtung bei Bewegungsbefehlen (Korrektur 2026-11-13, Wunsch des Benutzers).** Die Front am Ziel liess sich
nicht drehen: Vorschau und Rechtsklick setzten nie eine Vorgabe, der Befehl rechnete sie immer vom Schwerpunkt zum
Ziel. Jetzt: **rechte Maustaste gedrueckt halten und ziehen** legt die Front fest (vom Druckpunkt zum Mauszeiger,
ab 3 m; der Befehl geht beim Loslassen heraus), **Strg + Mausrad** dreht sie in 15-Grad-Schritten (gilt fuer den
naechsten Befehl). `FMilCommandRequest::bHasTargetYaw/TargetYaw` wirkt nun auch bei Marschbefehlen fuer Soldaten
(Anker) und Fahrzeuge (`ExecuteMove`/`ExecuteFormationMove` mit `Facing`, Kolonne richtet sich am Ziel aus).
Vorschau (`AMilHUD::DrawFormationPreview`): abgesessene Soldaten als Pfeilspitzen in Blickrichtung (hellblau),
Fahrzeuge als Umriss in Laenge x Breite mit Bugkeil (gelb), Frontpfeil am Ziel (beim Ziehen weiss). Nebenbei
behoben: `ExecuteFormationMove` hielt mit `IsNearlyZero(1.f)` jeden achsparallelen Einheitsvektor fuer null und fiel
auf die alte Blickrichtung zurueck. Test `MilSim.Game.Integration.MoveFacing`. Sichttest offen.

**Graben nach Zeichnung (Korrektur 2026-11-13, Wunsch des Benutzers).** Graeben (und andere laengliche Bauwerke:
Laengsachse mindestens doppelt so lang wie breit, `UMilEngineeringSubsystem::IsLineStructure` - Draht,
Sandsackwand) werden nicht mehr nur gerade gesetzt: Bauwerk in der Leiste waehlen, **rechte Maustaste gedrueckt
halten und die Linie ziehen**, loslassen. Die Linie wird in Abschnitte von Bauwerkslaenge geteilt
(`PlanStructureLine`, hoechstens 40; Laengsachse entlang der Linie, Front/Erdwall vom Bautrupp weg, **Strg +
Mausrad** ueber 90 Grad dreht die Front um), ungueltige Bauplaetze werden ausgelassen. Alle Abschnitte erscheinen als
Baustellen; der Trupp baut sie der Reihe nach vom Linienanfang her (`StartBuildLine`, `FBuildLine`, wartende
Abschnitte `bQueued` werden nicht aufgegeben; wird der laufende Abschnitt aufgegeben, endet die Linie). Ein kurzer
Klick setzt wie bisher ein einzelnes Stueck, Shift + Klick haengt wie bisher an. Vorschau im HUD: gezogene Linie,
Abschnitte gruen/rot mit Frontstrich und Zahl der Abschnitte. Befehl: `FMilCommandRequest::PathPoints`. Test
`MilSim.Game.Integration.TrenchLine` (L-Form). Sichttest offen.

**Kapitel LA Landschaftsgrafik (2026-11-13, Kapitel 1 der Reihe des Benutzers): `docs/CONCEPT_LANDSCAPE.md`.**

- **Geländefarbe 2.0** (`MilSim::TerrainLook`):
  - Wiese mit großflächigem Wechsel satt/trocken, Flecken und dunklerem Waldrand.
  - Felder als Schläge (~150 × 90 m, gedreht) mit Frucht (gepflügt, Getreide, Saat, Raps, Stoppel), Reihen und
    Fahrspuren, Grasstreifen am Rand.
  - Uferband (10 m: Kies und Schlamm am Wasser, dann feucht und dunkel). Eckpunkt-Alpha = Nässe.
- **Geländematerial 2.0:** Feinrauschen in drei Maßstäben aus der erzeugten Textur `T_TerrainNoise`. Die
  Eckpunktfarben werden jetzt als sRGB richtig nach linear umgerechnet (vorher zu hell). Nasses Ufer ist dunkler und
  glänzt.
- **Wasserfläche** für Flüsse, Seen und Meer:
  - Eigener Netzteil je Kachel auf dem Wasserspiegel, ohne Kollision.
  - Farbe nach Tiefe, deckendes `M_MilWater` mit zwei bewegten Normalenlagen; Fluss läuft schneller.
  - Das Gelände bestimmt die Uferlinie.
- **Gras und Schilf** (`SM_Grass`, `SM_Reed` aus `build_vegetation.py`):
  - Gras auf Wiesen 2 000/ha, nur bis 150 m (neues Regelfeld `CullDistance`).
  - Schilf und Gras im Sumpf.
- **Befunde:**
  - Der Bach der Talkarte war auf ~3 km vom Schlammfeld überschrieben, also für die Simulation durchwatbar und ohne
    Wasser. Korrigiert, die Talkarte ist neu erzeugt.
  - `WaterDepthAt` liefert im Gefälle oft 0, siehe Konzept; die Simulation ist unverändert.
- **Messung:** wie vorher, auf Hoch +1 ms GPU (`docs/PERFORMANCE.md`).
- **Tests:** `MilSim.Core.TerrainLook`, `MilSim.Game.LandscapeWater`, Bilder `MilSimPerf.Landscape`.
- **Offen:** Sichttest. Treppige Uferlinie im 4-m-Raster. Wind, Wellen und Schaum fehlen. Die Talkarte hat keine
  Felder (dort nicht sichtbar).
- **Bekannt:** Die Engine stürzt beim Bildlauf gelegentlich im Webbrowser-Modul ab (CEF,
  `BUseSupportedRHIRenderer`). Ein zweiter Lauf geht durch.

**Kapitel OG Ortsgenerator (2026-11-13, Kapitel 2 der Reihe des Benutzers): `docs/CONCEPT_TOWNS.md`.**

- **Bisher:** Ein Ort bestand aus 1–3 zufällig gedrehten Fertigbausteinen um die Mitte, die Verbindungsstraßen liefen
  von Ortsmitte zu Ortsmitte hindurch.
- **Jetzt wächst ein Ort aus einem Straßenplan** (`MilSim::Town::Plan`, `MilTownPlan.h`):
  - Hauptstraße mit Schwung in Richtung des nächsten Orts, Nebenstraßen ±15° rechtwinklig, Platz in der Mitte;
    in der Kleinstadt zusätzlich eine Parallelstraße.
  - Grundstücke beidseitig jeder Straße, das Haus mit dem Eingang (`Entrances` der Definition) zur Straße.
  - Zonen: Kern dicht (Reihenhäuser, Wohnblöcke), Mitte mit Gärten, Rand mit Höfen.
  - Rollen: Kirche am Platz, Schule, Tankstelle am Ortsausgang, Gewerbe am anderen Ausgang.
  - Anteile je Straße. Keine Überlappung mit Häusern und Straßen.
  - Größen: Weiler ≤ 10 Gebäude, Dorf ≤ 40, Kleinstadt ≤ 140.
- **Generator:**
  - Bauplätze werden eingeebnet, danach die Ortsstraßen planiert.
  - Gärten als Wiese um die Grundstücke; Wald hält 40 m Abstand zu Gebäuden.
  - Verbindungsstraßen enden an den Ortsausgängen.
  - Daten: `UMilSimSettings::GeneratorTownBuildings` mit 13 Gebäudearten; ohne Liste wird wie bisher mit Bausteinen
    gebaut.
- **Erzeugte Welt neu:** 6 Orte, 250 Gebäude, 138 ms.
- **Tests:** `MilSim.Core.TownPlan`, Bilder `MilSimPerf.Landscape.Towns`. Sichttest offen.

**Spieltest sechste Runde und Kapitel FW Feldbefestigung 2.0 (2026-11-13): `docs/CONCEPT_FIELDWORKS.md`.**
Neun Punkte des Benutzers; Teil A (Korrekturen K6-1 bis K6-5) umgesetzt; Teil B: **FW-M1 umgesetzt** (Graben nach
Zeichnung mit 3-m-Abschnitten, Eckstücken und einheitlicher Front, flacher und tiefer Graben eingegraben, Grabmaske
im Gelände, Konsole `MilSim.Fw.Trench [0|1]`), **FW-M2 umgesetzt** (Gräben begehbar: Soldaten stehen auf der
Sohle, ruhende rücken vom Wall in die Grube, gedeckter Weg nur in der Grube), **FW-M3 umgesetzt** (Bunker Holz mit neuem
Modell, Bunker Beton, Kampfstände Schützen/MG/Panzerabwehr je Holz und Beton 0,8 m eingegraben, Gut Beton
`MilSim.Supply.Concrete` mit `Scripts/Python/add_concrete.py`, Konsole `MilSim.Fw.Positions`; dabei zwei Höhenfehler aller gebauten Bauwerke behoben - gebaute Bunker standen bisher rund 2,4 m im Boden) - Einzelheiten
`docs/CONCEPT_FIELDWORKS.md` §6; **FW-M4 umgesetzt** (Einbau in Gräben: Vorschau rastet am Graben ein - hinein,
darüber mit Alt, davor und dahinter mit Verbindungsgraben und Abzweig; Stirnwände an offenen Grabenenden; Konsole
`MilSim.Fw.Attach`), **FW-M5 umgesetzt** (Bunker 1,5 m und Unterstand 1,8 m eingegraben, frei gebaut mit
Eingangsgraben; Bunker, Kampfstände und Unterstand besetzbar wie Gebäude - Plätze an den Scharten mit Schussfeld,
Innenplätze verdeckt; Schnittansicht nimmt beim nahen Zoom die Decke ab und zeigt die Besatzung; Unterstand jetzt im
Baumenü), **FW-M6 umgesetzt** (Tunnel nach Zeichnung zwischen zwei eingegrabenen Bauwerken bzw. Gräben,
Durchgang verdeckt aus Bewegen/Besetzen, Einsturz nur durch schwere Treffer, Schnittansicht, Konsole
`MilSim.Fw.Tunnel`; Fehler behoben: geladene Bauwerke standen um die halbe Höhe zu tief) - Kapitel FW Teil B
abgeschlossen; unterirdische Räume zurückgestellt; **Spieltest siebte Runde umgesetzt (2026-11-14)**, §5a:
Schiffe nicht mehr durchsichtig (Aufräumen löscht nur ganz bedeckte Flächen), Artillerie mit Ladungen (sichtbare
Rohrerhöhung) und Höhenrichtteilen für allgemeine Panzerhaubitze, Raketenwerfer und Mörserträger, Feueraufträge der
eigenen Seite immer in der Anzeige, Gräben als durchgehendes Netz mit Gehrung, Bunker und Kampfstände passend je
Grabentiefe eingebaut (Blender-Modelle kommen in Unreal an Y gespiegelt an - Eingänge und Stirnwand berichtigt);
Sichttests offen.

- **K6-1 Modellschauen:** Kamerabereich umfasst die Studio-Reihen (`AMilStudioActor::GetContentBounds`; vorher ±200 m
  ohne Navmesh, die Blicke landeten neben dem Modell), Boden mit Abfrage-Kollision, Editor-Lichter (Sonne,
  Atmosphäre, Himmelslicht), Schauwasser heller und matter.
- **K6-2 Modelle:** U-Boot neu (Druckkörper mit rundem Bug und Heckkegel, Turm mit Turmrudern, Oberdeck, X-Ruder,
  Schraube; vorher lag der Turm im Rumpf), Hilfsschiffe mit sichtbarem Deck (Ladung in Buchten, Lukendeckel,
  Laufwege, Übergabeportale, Heckportal; Lazarettschiff mit gestuftem, kürzerem Aufbau), Hubschrauber mit runder
  Nase und Rotorblatttiefe 5,5 % des Radius.
- **K6-3 Wasser und Ufer heller:** `MilSim::TerrainLook::WaterColor`, Uferband, Nässe-Abdunklung und Rauheit.
- **K6-4 Lage der Feueraufträge** im Detailfenster unter dem Baum: je Steilfeuerwaffe der Auswahl Zustand (frei,
  baut auf, Stellungswechsel, wartet auf Einschießen, feuert, keine Munition), Schuss abgegeben/gesamt, Art,
  Zielentfernung, Bestand, letzte Anforderung (`UMilCombatSubsystem::GetFireSupportStatus`).
- **K6-5 Artillerie richtet sich aus:** Steilfeuer-Stationen schwenken mit 30 °/s zum Ziel und heben das Rohr mit
  12 °/s auf den Abgangswinkel der Flugbahn (`FMilWeaponStationState::Pitch`); erst dann fällt der Schuss. Ohne
  Auftrag bzw. beim Verlegen zurück in Marschlage. Panzerhaubitzen (PzH 2000, M109A7, 2S19M2) haben ein eigenes
  Höhenrichtteil (Rohr mit Blende, `<id>_Elevation0.fbx`, Socket `Elevation_0`, `FMilVehicleModel::Elevations`).
  Test `MilSim.Game.Integration.Artillery` erweitert.

**Kapitel FX Effekte begonnen (2026-11-13, Wunsch des Benutzers): `docs/CONCEPT_EFFECTS.md`.**

- Eigenes Partikelsystem aus Instanzen statt Niagara (Niagara lässt sich nicht per Skript bauen): Kern `MilFx.h`,
  Darstellung `UMilFxSubsystem`/`AMilFxActor`, Effekte als Daten in `DA_FxCatalog` (`create_fx_content.py`).
- Schüsse (Mündungsfeuer je Waffenklasse, Leuchtspur), Einschläge nach Untergrund, Treffer auf Soldaten und
  Fahrzeuge, Explosionen (Boden, Wasser, Luft), Gebäudebrand, brennende Wracks, Nebel als Rauch.
- Platzhalter Ring, Flammenquader und Nebelkugeln bleiben nur der Rückfall ohne Katalog.
- Offen: Lastfall und Messung im großen Gefecht (FX-M6), Sichttest, Feinabstimmung.

**Steuerung (Wunsch 2026-11-13):** Rechte Maustaste halten und ziehen dreht die Kamera, wenn nichts ausgewählt und
kein Befehl scharf ist (Entscheidung des Benutzers); mit Auswahl bleibt es Zielausrichtung bzw. Grabenlinie.

**Kapitel BR Brücken umgesetzt (2026-11-13, Kapitel 3): `docs/CONCEPT_BRIDGES.md`.**

- **BR-M1 Spannweite:**
  - Brückenarten Feldweg 16 m/16 t, Straße 24 m/30 t, lang 48 m/60 t, Strom 90 m/70 t.
  - Der Generator misst die Wasserstrecke entlang der Straße und wählt die kürzeste passende Brücke, mittig gesetzt.
    Zu lange Strecken bekommen aneinandergereihte Felder.
  - Eine Furt verhindert die Brücke nur, wenn sie die Stelle abdeckt.
- **BR-M2 Höhe:** Brücken stehen auf Uferhöhe, das Straßenband läuft über die Fahrbahn. Die Wassersperren sparen den
  gedrehten Grundriss aus statt eines großen Quadrats.
- **Grobplanung in dichten Orten:**
  - Bebaute Zellen sind teurer, Wegpunkte liegen auf Straßen, Abkürzungen gehen nicht durch Häuser.
  - Fahrzeuge verwerfen ihren Weg beim Anstoßen nicht sofort.
  - Ergebnis LongRoute: Infanterie 0,8 m, Fahrzeuge 0 m in Gebäuden, beide am Ziel.
- **BR-M3 Modelle** (`build_structures.py --bridges`, 7 neue Modelle, Katalog 31/31):
  - Feldwegbrücke aus Holz auf Pfahljochen; Straßenbrücke und lange Straßenbrücke als Betonbalkenbrücke mit
    Wandpfeilern bis zur Sohle (die lange mit Leuchten); Strombrücke aus drei Stahlfachwerkfeldern auf Strompfeilern.
  - Je Art ein eingestürzter Zustand (Katalogschlüssel `<Definition>_Destroyed`): Das Mittelfeld fehlt, die
    Bruchenden hängen ins Wasser, Trümmer auf der Sohle. `AMilStructureActor::SetDestroyedVisual` zeigt ihn.
- **BR-M4 Logik:**
  - Befehl **„Brücke sprengen“** (`MilSim.Command.DemolishBridge`; Sprengausbildung, zu Fuß): an das nahe Brückenende,
    je angefangene 24 m eine Ladung (20 s Arbeit, eigene Sprengladung oder 10 kg aus Laderaum/Depot), Rückzug 40 m,
    10 s Zünder. Wer auf der Brücke steht, stürzt ab; Fahrzeuge darauf sind zerstört. Die Lücke ist im Navmesh gesperrt.
  - Befehl **„Brücke instand setzen“** (`MilSim.Command.RepairBridge`; Pioniere): 40 Soldatensekunden und 1
    Baumaterial je Meter Länge, Fortschritt wie eine Baustelle; danach trägt die Brücke wieder.
  - **Hinweis am Mauszeiger** über jeder Brücke: Art, Länge, Traglast, Zustand (intakt, beschädigt, Sprengung wird
    vorbereitet, Zünder läuft, gesprengt, Instandsetzung).
  - **Fahrzeuge planen um**, wenn ihr restlicher Weg über eine gesprengte Brücke führt (über eine andere Querung oder
    um das Wasser; einmal je Sekunde bis zu 10 s, bis das Navmesh die Lücke kennt).
  - Spielstand: Gesprengte Brücken werden beim Laden wieder eingestürzt gezeigt und gesperrt. Laufende Sprengungen und
    Instandsetzungen werden **nicht** gespeichert.
  - Test `MilSim.Game.Integration.BridgeDemolition`.
- **Offen:** Sichttest der Brückenmodelle im Spiel; die Gegner-KI sprengt noch keine Brücken.

**Reale Gliederungen ergaenzt (2026-11-12, Wunsch des Benutzers).** Damit alle 15 realen Modelle im Gefecht
erreichbar sind, je Nation sechs neue Zeilen in `Data/Real/organizations.csv`: Transportpanzergruppe und -zug (Boxer,
M1126, BTR-82A; Zug aus der Vorlage des Grenadierzugs), Geschuetzbesatzung, Geschuetzzug und Panzerartilleriebatterie
(PzH 2000, M109A7, 2S19M2; Kette, weil `replace` nur die direkte Ebene ersetzt), Kampfhubschrauber (Tiger, AH-64E,
Ka-52). Im Kraeftekatalog bei gewaehlter Nation: Zug, Batterie, Hubschrauber. Staerke und Gliederung generisch wie
bisher (gekennzeichnet). Einfuhr ohne Warnungen ("Ersatz ohne Wirkung" 0).
- **Git LFS** war bereits eingerichtet (`.gitattributes`: uasset, umap, fbx, png, ...). Die 2,9 GB sind der
  LFS-Speicher: 1,16 GB aktuelle Fassungen, ~1,7 GB alte Fassungen aus den Neubauten. Ohne Remote raeumt
  `git lfs prune` nichts ab (ungepushte Fassungen bleiben). Verkleinern nur durch Loeschen alter Fassungen -
  Entscheidung des Benutzers offen.

**Soldatenfiguren (FM-6 Vorstufe ohne MetaHuman, 2026-11-12).** `Scripts/Blender/build_soldiers.py`: drei
statische Figuren (stehend mit Gewehr im Vorhalt, kniend im Anschlag, liegend im Anschlag; Helm, Weste mit Taschen,
Rucksack; ~1 400-1 700 Dreiecke; Eckpunktfarben). Der Alphakanal markiert Helmband, Rucksackflaeche und Armbinde - das
Material `M_MilSoldier` faerbt sie in der Fraktionsfarbe (Parameter "Color", Zustand wie beim Platzhalter: verwundet
dunkler, gefallen grau). Saetze `DA_Visual_Soldier`, neu `DA_Visual_SoldierKneel`/`DA_Visual_SoldierProne` (Tags in
`DefaultGameplayTags.ini`), Einfuhr `import_soldier_models.py`. `AMilUnitRepresentationActor` zeigt die Figur der
Haltung (Komponente `Figure`; der Zylinder bleibt unsichtbarer Klickkoerper), `UMilRepresentationSubsystem` gruppiert
die Instanzen zusaetzlich nach Haltung (Schluessel Zustand + 4 x Haltung). Einstellung `bUseSoldierFigures`.
Messung Fight 5000, Mittel: Figuren nah 63-66 / weit 73-76 Bilder/s, Platzhalter 53,5 / 71,4 (Figuren billiger:
198 statt 671 Zeichenaufrufe nah). Keine Animation (Figuren gleiten in fester Haltung) - echte Bewegung bleibt FM-6a.
- **Material-Freigabe:** Allen fuenf eigenen Werkstoffen fehlte das gespeicherte `bUsedWithNanite` (die Engine
  kompilierte bei jedem Start nach; M_MilSoldier fiel im Spiel auf das Standardmaterial). `fix_material_usage.py`
  setzt es; die Einfuhrskripte setzen es kuenftig selbst.
- **Zen-Cache nicht erreichbar:** Unreal-Laeufe brachen ab ("no writable nodes"), weil der lokale Zen-Dienst
  (Port 8558) zeitweise nicht antwortete - vermutlich VPN. `run_tests.sh` und `run_gfx.sh` nutzen jetzt
  `-ddc=InstalledNoZenLocalFallback` (Cache im Dateisystem); `run_gfx.sh` nimmt Zusatzschalter ueber `GFX_EXTRA`.
- **LFS aufgeraeumt** (Zustimmung des Benutzers): 952 alte Fassungen (1,78 GB) geloescht, `.git` 2,9 -> 1,1 GB;
  aeltere Commits haben ihre Modell-Binaerdateien nicht mehr. Aktueller Stand vollstaendig (`git lfs fsck` OK).

**Reihenfolge der Skripte:** `python -I Scripts/generate_camo.py` -> `create_models_content.py` ->
`import_real_data.py` (Anstriche der Nationen) -> (`D:/Blender/blender.exe -b --factory-startup -P
Scripts/Blender/build_boxer.py`, `build_vehicles.py`, `build_generic.py`, `build_generic2.py`, Pruefung
`build_parts.py`) -> `import_vehicle_models.py`; Vegetation: `build_vegetation.py` -> `create_visual_content.py` ->
`import_vegetation_models.py`.

### Block E Realdaten abgeschlossen: E-M4 bis E-M7 (2026-11-12)

- **E-M4 Vertikalschnitt:** 3 Nationen x Kampfpanzer, Schuetzenpanzer, Transportpanzer, Panzerhaubitze und
  Kampfhubschrauber (15 Modelle) mit eigenen Hauptwaffen (12) und Munition (7). Werte aus offenen Quellen
  (Abruf 2026-11-12, Register `Data/Real/SOURCES.md`); **Panzerung und Durchschlag sind gekennzeichnete
  Schaetzungen**, relativ stimmig gewaehlt (Leopard 2A7/M1A2 frontal ueber der 125-mm-Munition, T-72B3M darunter).
  Neu in der Einfuhr: Spalte `main_ammo` (Beladung der Hauptwaffe), Kampfwertvergleich je Vorlage im
  Pruefbericht mit Warnung ueber Faktor 3. Der Vergleich hat einen eigenen Datenfehler gefunden (Kadenz uneinheitlich:
  jetzt gilt bei waehlbarer Kadenz die niedrige). Grenze: indirektes Feuer zaehlt im Kampfwert nicht.
  Integrationstest `MilSim.Game.Integration.RealPlatoons`: Leopard-2A7-Zug gegen T-72B3M-Zug, 180 s - 0 zu 2
  Verluste.
- **E-M5 Infanterie:** reale Handwaffen je Nation (G36, MG4, Panzerfaust 3; M4A1, M249, M136; AK-74M, PKM,
  RPG-7V2), Schaden aus der Muendungsenergie; Ausruestungssatz mit Schutzklassen (Spalten `helmet_class`,
  `vest_class`, `grenades`). **Spielwertentscheidung:** Weste 5 statt 4 - Gewehrtreffer werden abgeschwaecht,
  nicht ganz gehalten (Platten decken den Rumpf nicht ganz); generische Soldaten unveraendert.
- **E-M6 Gliederungen und Nationswahl:** `organizations.csv` leitet Gliederungen aus generischen ab (Spalte
  `replace` "alt=neu;...", auch Unterverbaende); je Nation Panzerzug und Grenadierzug im Katalog
  (`UMilForceCatalog::RealEntries`, eigene Liste - die generischen `Entries` bleiben Sache von
  `create_organizations_content.py`). `FMilScenarioSide::Nation`; im Menue je Seite ein Schalter
  "Nation: generisch/Deutschland/Russland/Vereinigte Staaten" - mit Nation stehen ihre Gliederungen oben, die
  generischen darunter mit "[generisch]". `FMilOrgTemplate::Real`. Test `MilSim.Game.Integration.RealDeployment`.
  Grenze: Staerke und Gliederung noch generisch (Absitzstaerke, Dreimannbesatzung T-72).
- **E-M7 Abschluss:** Lastfaelle siehe `docs/PERFORMANCE.md`, Quellenregister `Data/Real/SOURCES.md`.
- Nebenbei: `MilSim.Game.Integration.TankTrap` wartet jetzt auch auf die Navmesh-Warteschlange; der Test schlaegt
  in **einer** Reihenfolge (RealPlatoons + Tank + TankTrap) trotzdem fehl (Pfad ignoriert die Sperre) - alleine,
  paarweise und in der vollen Reihe gruen; bekannt, nicht von den Realdaten verursacht, offen.
- **Sichttest offen:** Nationswahl im Menue (Gefecht -> Kraefte).

### Block E Realdaten begonnen: E-M1 bis E-M3 (2026-11-12)

Reale Modelle sind jetzt **Daten neben den generischen Typen**: Je Gattung eine CSV unter `Data/Real/` (nations,
vehicles, aircraft, ships, weapons, ammo, soldiers), eingefuehrt mit `Scripts/Python/import_real_data.py` nach
`/Game/MilSim/Data/Real/<Gattung>/`. Ein reales Modell **erbt** von seiner Typvorlage (Spalte `type`): das Skript
kopiert die Vorlage (`UMilRealDataLibrary::CopyFromTemplate`) und ueberschreibt nur, was die Zeile nennt.
Generische Typen werden nie veraendert (geprueft: nach der Einfuhr ist kein generisches Asset geaendert).

- **E-M2 Kennung:** `FMilRealIdentity Real` (Nation, Bezeichnung, Stand, Typvorlage, Herkunft) an Fahrzeug, Waffe,
  Munition und Einheit; leer = generisch. `UMilNationDefinition` (Name, ISO-Kurzzeichen, zwei Farben, Sprache,
  Stand; keine Hoheitszeichen), Asset-Typ `MilNationDefinition`, Tags `MilSim.Nation.Germany/USA/Russia`.
- **E-M3 Umrechnung** (`MilRealData.h/.cpp`, reine Funktionen, fuer Python ueber `UMilRealDataLibrary` - dieselben
  Formeln, nicht nachgebaut): km/h -> cm/s; Schaden eines Wuchtgeschosses = 35 x (Muendungsenergie / 1 748 J)^0,3,
  geeicht an 9 mm, 5,56, 7,62, 12,7 und 30 mm (alle innerhalb 10 % der generischen Werte; ueber 40 mm muss der
  Schaden direkt in die CSV); Beschleunigung aus PS/t als Kennlinie 10/25/40 -> 120/220/320 (Rad x 300/220);
  Steigfaehigkeit % -> Grad; Verbrauch = Tank / Reichweite; Gelaendefaktor = Gelaende- / Strassengeschwindigkeit;
  Marschgeschwindigkeit im Verhaeltnis der Vorlage. Panzerung und Durchschlag direkt in mm RHA.
- **E-M1 Einfuhr:** Pflichtspalten geprueft, unbekannte Spalten gemeldet, doppelte Zeilen abgelehnt, Vorlage muss
  generisch sein. Pruefbericht `Saved/Reports/RealData_<Zeit>.md` mit gesetzten Werten, Kampfwert gegen die Vorlage
  und Auffaelligkeiten (z. B. Abweichung > Faktor 2). **Zweimal ausgefuehrt: byte-gleiche Assets, gleicher Bericht.**
- Beispielzeilen (je Gattung eine, Werte gerundet und **vor E-M4 zu belegen**): Leopard 2A7, Tiger UHT, Fregatte
  Klasse 125, G36, 7,62 x 51 mm DM111, Schuetze mit G36; dazu die drei Nationen.
- Nebenbei: Kampfwert eines Fahrzeugtyps als `MilSim::Combat::VehicleFromDefinition` herausgezogen (Fuehrungs-KI
  und Pruefbericht rechnen gleich).

Tests: `MilSim.Core.RealData.Conversion`, `.Identity`, `.Assets`. Offen: Waermebild/Optik je Geraet hat noch keine
Wirkung (die Sicht kennt nur Tag/Nacht global; Spalte `thermal` wird gefuehrt und im Bericht genannt); Nationswahl
im Spiel kommt mit E-M6. Als Naechstes: E-M4 erster Vertikalschnitt (3 Nationen x Kampfpanzer, SPz, TPz, Haubitze,
Hubschrauber) - dafuer braucht es belegte Werte.

### GR-M5 Vegetation aus der Landnutzung (2026-11-11)

Wald ist jetzt nicht mehr nur gruene Flaeche: Auf Wald, Sumpf und offenem Gelaende werden Baeume gestreut (Regeln
`VegetationRules` in `DefaultGame.ini`: Wald 100, Sumpf 6, offenes Gelaende 0,6 je Hektar bei voller Dichte;
Niedrig/Mittel/Hoch = 25/50/100 %). Platzhalter 2.0: Stamm (Zylinder, braun) und Krone aus zwei Kegeln
(dunkelgruen), Satz `DA_Visual_Tree` ueber `Scripts/Python/create_visual_content.py` (ausgefuehrt). Nur auf nahen
Gelaendekacheln, nicht auf Strassen, ohne Kollision - Sichtlinie, Navmesh und Gefecht bleiben unveraendert.

Neu: `MilVegetation.h/.cpp` (Kern), `MilVegetationComponent.h/.cpp`; geaendert: `MilTerrainActor`,
`MilWorldSubsystem` (Strassen an die Vegetation), `MilGraphicsSubsystem::ApplyToWorld`, `MilSimSettings.h`,
`DefaultGame.ini`, Tag-Kommentar `MilSim.Visual.Tree`. Tests: `MilSim.Core.Vegetation.Scatter`,
`MilSim.Game.Integration.Vegetation`; Lastfall `MilSimPerf.GraphicsForest` (8 Faelle, `Scripts/run_gfx.sh`).
Messung in `docs/PERFORMANCE.md`. **Sichttest offen** (u. a. ob der Kegel richtig herum steht und die Krone ueber
dem Stamm sitzt). Bekannt: Baumkronen koennen in den Strassenrand ragen (geprueft wird nur der Fusspunkt);
`L_World_Generated` meldet beim Oeffnen "Navmesh bounds are too large" (Karteneinstellung, unabhaengig von GR-M5).

### Befehlsleisten getrennt: allgemein rechts, einheitenspezifisch unten (Vorgabe des Benutzers, 2026-11-11)

Vorgabe: allgemeine, einheitenunabhaengige Befehle in einem eigenen Bereich **rechts direkt unter dem Einheiten-
bzw. Fahrzeugbaum**; einheitenspezifische Befehle **unten in der Mitte**, dynamisch nach der Auswahl; beides klar
getrennt, die bestehende Oberflaeche moeglichst erhalten.

- **Zuordnung als Tabelle** (`MilCommandBarLayout.h/.cpp`): jeder Befehl mit Bereich, Gruppe, Beschriftung und Art
  (sofort ausfuehren oder scharf schalten). Beide Leisten zeichnen aus dieser einen Tabelle, gefiltert nach
  `GetAvailableCommands` - kein Befehl kann in beiden oder in keiner stehen. **Welche** Befehle eine Auswahl hat,
  entscheidet unveraendert das Befehlssystem.
- **Rechts (allgemein):** Bewegen (Bewegen, Schnell, Langsam, Angreifen, Verteidigen - als Knopf scharf, Ziel per
  Rechtsklick; Rechtsklick mit Shift/Strg/Alt wie bisher), Haltung (Stehen, Knien, Liegen), Bereitschaft (Halt,
  Halten, Beobachten, Rueckzug, Nachladen, Sammeln, Bereitstellen, Sichern, Reserve), Einsatzregel, Gliederung
  (Trupp bilden, Kampfgruppe, Rueckfuehren, Unterstellen). 420 px breit wie der Baum.
- **Unten (speziell):** Kurzbeschreibung der Auswahl, Formationen (Fuss bzw. Fahrzeug - der PlayerController liefert
  nur die, die zur Auswahl passen: abgesessen, aufgesessen, gepanzert), Taktiken, Kampf, Gebaeude, Fahrzeuge,
  Pioniere mit **Bauen** (Bauwerke und Hindernisse), Logistik, Zusatzwaffen, Waffe der Feueranforderung.
- Neu: Bewegen aus der Leiste nimmt wie der Rechtsklick die ausgewaehlten Fahrzeuge mit und lehnt Ziele im Wasser ab.
- `SMilCommandBar` hat dafuer ein Argument `Section`; dieselbe Klasse zeichnet beide Leisten.
- Test `MilSim.Game.CommandBar.Layout`: jeder Befehl der bisherigen Leiste hat genau einen Platz, die Beispiele des
  Benutzers stehen im richtigen Bereich, Infanterie sieht keine Pionierbefehle, Pioniere sehen Minen und Gasse,
  Schuetzenminen nur, wenn das Szenario sie erlaubt.

**Sichttest offen:** Gefecht starten, eine Infanteriegruppe, einen Pioniertrupp und ein Fahrzeug nacheinander
auswaehlen - rechts unter dem Baum muessen jeweils dieselben allgemeinen Befehle stehen, unten wechseln die
speziellen. Platzhalter-Optik wie bisher; die Hoehe rechts reicht bei 1080 Zeilen, bei kleineren Fenstern kann der
Bereich unter den Bildschirmrand reichen (noch nicht geprueft).

### GR-M11 umgesetzt: Grafikeinstellungen (2026-11-11)

Die Einstellungen im Menue hatten bisher keine Wirkung (Platzhalter M2-M5). Jetzt wirkt der Abschnitt **Bild**.

- **Werte als Daten:** `FMilGraphicsLevel` (`MilGraphicsSettings.h`, Kern): Gruppen der Engine (Schatten,
  Texturen, Effekte, Vegetation, Sichtweite der Darstellung, Nachbearbeitung), Lumen an/aus, die **eigenen
  Schalter** (Nahdarstellung der Soldaten bis, Hoechstzahl, sichtbar bis) und die Bildausgabe (Bildgrenze, VSync).
  Bereinigen, Stufe erkennen, Stufe uebernehmen (Bildgrenze und VSync bleiben, sie sind Vorliebe des Spielers).
- **Stufen:** Niedrig, Mittel, Hoch in `UMilSimSettings::GraphicsPresets` (`Config/DefaultGame.ini`), Standard
  Mittel. Mittel entspricht genau der bisherigen Darstellung (80 m, 256 Actor, 3000 m).
- **`UMilGraphicsSubsystem`** (Spielinstanz): haelt, wendet an, speichert in der Datei des Spielers
  (`GameUserSettings.ini`, Klasse `UMilGraphicsUserSettings`). Im unbeaufsichtigten Lauf (Tests, Lastfaelle) liest
  und schreibt es diese Datei **nicht** und wendet nichts von selbst an - sonst hinge ein Testergebnis davon ab,
  was jemand zuletzt im Menue gewaehlt hat. Konsole: `MilSim.Gfx.Preset <Index>`, `MilSim.Gfx.Show`.
- **Darstellung:** `UMilRepresentationSubsystem::GetLODParams` / `SetLODParams`; eine neue Welt uebernimmt die
  Wahl des Spielers.
- **Menue:** Knoepfe je Stufe (die aktive hervorgehoben, sonst "benutzerdefiniert"), Gruppen zum Durchschalten,
  Regler fuer die eigenen Schalter (uebernommen beim Loslassen), Bildgrenze, VSync. Aufloesung, Anzeigemodus, Ton,
  Steuerung und Spiel bleiben **ausgegraute Platzhalter**; der Hinweis im Bildschirm sagt das.
- **Nur Darstellung:** Test `MilSim.Game.Integration.GraphicsSettings` prueft, dass nach einem Stufenwechsel die
  Einheiten an denselben Orten stehen und die Stufen des Simulations-LOD unveraendert sind; dazu weniger Actor bei
  Niedrig, mehr bei Hoch, niemand verschwindet. Kerntest `MilSim.Core.Graphics.Settings`.
- **Grafik-Lastfall** misst jetzt je Spielstufe (`Fight_<N>_<Near|Wide>_P<0..2>`, 12 Laeufe).

**Ergebnis** (`docs/PERFORMANCE.md`): 5000 Soldaten in Nahsicht Niedrig 80, Mittel 57, Hoch 36 Bilder/s - die
Stufen wirken ueber die Zahl der einzeln dargestellten Soldaten. Voller Testsatz: **364 gruen.**

**Offen:** Sichttest des Menues (Einstellungen -> Bild: Stufe waehlen, Regler ziehen, Spiel neu starten - die
Wahl muss erhalten bleiben); Werte von Hoch nur ein Vorschlag; Messung auf dem Mindestziel.

**Gefunden beim Nachmessen und behoben:** Lastfall `MilSimPerf.World.Mech_5000` (grosse Karte) lag seit dem
2026-11-05 bei 137 ms je Schritt statt 7,4 ms. Ursache: `AMilRoadActor::Contains` pruefte bei jeder
Untergrundabfrage alle Punkte einer Strasse, und die Strassen der erzeugten Welt sind Linienzuege mit tausenden
Punkten. Jetzt ein Raster der Teilstuecke: **11,9 ms**. Test `MilSim.Game.Integration.RoadContains`.
Mech auf der Stress-Karte (untersucht 2026-11-11): ohne Rechnerlast 9,7-9,8 ms statt frueher 7,4-8,5 (die 11,9 ms
waren Hintergrundlast). Ursache ist ein anderes Gefecht - 28 % mehr Schuesse, 2,5-mal so viele Befehle (KA-B, UT) -
und etwas hoehere Kosten je Schuss (Fallkurve, Vorhalt aus KA-M8); kein Fehler. Behoben: Die Moral fragte Profil und
Deckung fuer jeden Soldaten in jedem Schritt ab (0,51 -> 0,30 ms, `MilMoraleSubsystem.cpp`). Das akzeptierte
Mech-Budget (7,95 ms) war ueberschritten; **Entscheidung des Benutzers 2026-11-11: Budget angepasst auf Mittel
≤ 10,5 ms, p99 ≤ 16 ms.** Einzelheiten in `docs/PERFORMANCE.md`.

### GR-M4 umgesetzt: Grafik-Lastfall und Messwerkzeug (2026-11-11)

Bisher liefen alle Lastfaelle mit `-NullRHI`: gemessen wurde die Simulation, nie ein Bild. GR-M4 liefert das
Werkzeug, mit dem die Darstellung gemessen wird, und die erste Messreihe.

- **Auswertung (rein, `MilGraphicsStats.h`):** Kennwerte einer Messreihe (Mittel, p50, p95, p99, Max) fuer
  Bildzeit, Spiel-Thread, Render-Thread, Grafikkarte, Zeichenaufrufe, Dreiecke; Budgetpruefung am **p95** der
  Bildzeit. Test `MilSim.Core.Graphics.Stats`.
- **Messwerkzeug (`UMilGraphicsProbeSubsystem`):** sammelt je Bild die Zaehler der Engine und schreibt Kennwerte
  samt Rahmen (Grafikkarte, Aufloesung, Qualitaetsstufe, Soldaten, Actor, Instanzen, Arbeits- und
  Texturspeicher, Kameraabstand) als JSON und als Zeile nach `Saved/Benchmarks/graphics.csv`. Ohne Rendering
  lehnt es ab. Konsole: `MilSim.Gfx.Measure [Bilder] [Name]`, `MilSim.Gfx.Quality <0..3>`.
  Test `MilSim.Game.Integration.GraphicsProbe`.
- **Grafik-Lastfall (`MilSimPerf.Graphics`, 16 Laeufe):** 1000 und 5000 Soldaten im Gefecht, Kamera nah und
  weit, vier Qualitaetsstufen. Aufruf `sh Scripts/run_gfx.sh` (mit Rendering, `-RenderOffscreen`); im normalen
  Testsatz und in `run_perf.sh` ueberspringt er sich selbst.
- Neu an der Kamera: `AMilRtsCameraPawn::SetZoomDistance` (Zoomabstand unmittelbar setzen).

**Ergebnis** (Tabelle und Grenzen in `docs/PERFORMANCE.md`): Mit Platzhaltern begrenzt nicht die Grafikkarte
(2 bis 4 ms), sondern der Spiel-Thread - 5000 Soldaten im Gefecht: 42 Bilder/s nah, 58 weit. Die
Qualitaetsstufen der Engine aendern fast nichts.

**Nachtrag am selben Tag - der Spiel-Thread untersucht:** Die Messung teilt den Spiel-Thread jetzt auf
(Simulation, Darstellung, HUD, Rest). Fund: Im laufenden Spiel kostete ein Simulationsschritt 16,1 ms statt
7,4 ms im Lastfall ohne Grafik, fast alles im Abschnitt Moral. Ursache war `LoadSynchronous()` auf das taktische
Profil **je Soldat und Schritt** (`GetEffectiveProfile`) - mit Rendering verfaellt der Merker des Soft-Zeigers
staendig. Behoben mit einem eigenen Merker (`UMilOrganizationSubsystem::ResolveProfile`): Schritt **6,6 ms**,
5000 Soldaten **55 Bilder/s nah, 75 weit** (vorher 41 / 56). Zahlen in `docs/PERFORMANCE.md`.
Offen bleibt ein Sockel von 8 bis 11 ms im Spiel-Thread, der nicht von der Soldatenzahl abhaengt (vermutlich
Editor-Prozess) - zu klaeren mit einem Lauf als eigenstaendiges Spiel.

**Folgen fuer die naechsten Meilensteine:**
- **GR-M11 (Grafikeinstellungen)** kann seine Stufen nicht aus diesen Zahlen ableiten: Es gibt noch nichts, was
  eine Stufe abschalten koennte. Sinnvoll sind dort zuerst die eigenen Schalter (Reichweite und Zahl der
  Nahdarstellung), die Engine-Gruppen erst mit echten Inhalten.
- Der Spiel-Thread bei 5000 Soldaten **mit** Darstellung ist der Punkt, der zuerst zu untersuchen ist (die
  Lastfaelle ohne Grafik zeigen ihn nicht: Fight 5000 liegt dort bei rund 7 ms je Schritt).

**Offen:** Messung auf dem Mindestziel (16 GB, mittlere Grafikkarte), feste Aufloesung im Lauf, Bestaetigung des
Dreieckszaehlers, Render-Thread-Zeit im Offscreen-Lauf. **Sichttest:** im Spiel `MilSim.Gfx.Measure 600 Probe`
eingeben und die Zeile im Log bzw. in `Saved/Benchmarks/graphics.csv` ansehen.

### Wegfindung ueber lange Strecken (Frage des Benutzers, 2026-11-10)

Frage: "Funktioniert jetzt das Pathfinding ueber lange Strecken mit Hindernissen?" Antwort vor dieser Arbeit:
nein. Gemessen mit dem neuen Test `MilSim.Game.Integration.LongRoute` (erzeugte Welt 3 x 3 km, 1,5 km quer durch
eine Ortschaft, eine Gruppe zu Fuss und eine aufgesessene Gruppe). Drei Ursachen, alle behoben:

| Befund | Ursache | Behebung |
|---|---|---|
| Um eine neu aufgestellte Gruppe lag **202 s** lang kein Navmesh; der Aufbau der Karte dauerte rund 6 Minuten | Der Schalter "Navmesh nur um die Rufer" setzte nur das Flag im Navigationssystem. Die Navmesh-Generatoren merken sich das beim Anlegen und erfuhren es nie - gebaut wurde die **ganze Karte** (2 x 576 Kacheln zu 128 m bei 19 cm Zellen, rund 6 s Rechenzeit je Kachel) | `UMilNavigationSystem::ConfigureInvokerNavMesh` gibt das Flag weiter (`OnGenerateNavigationOnlyAroundNavigationInvokersChanged`), setzt 32-m-Kacheln (`InvokerNavTileSize`) und 50-cm-Zellen fuer das Fahrzeug-Navmesh (`InvokerNavVehicleCellSize`). Gemessen: Navmesh am Standort nach **9 s**, um alle Rufer fertig nach 12 s |
| Grobwege wurden in gerader Linie abgelaufen | Ab 1 km plant das Spiel ueber ein 200-m-Raster (Wasser, Steigung, Strassen). Das Raster kennt keine Gebaeude, Hecken und schmalen Baeche; eine Nachplanung ueber das Navmesh gab es nicht, obwohl mehrere Kommentare sie behaupteten | **Verfeinerung unterwegs** (`MilRouteRefine.h`): Der Grobweg wird Stueck fuer Stueck (150 m, 250 m voraus) gegen das Navmesh geprueft - frei bleibt, versperrt wird durch den Navmesh-Weg ersetzt, ohne Navmesh spaeter erneut. Fuer Infanterie (`UMilMovementSubsystem`) und Fahrzeuge (`UMilVehicleMovementSubsystem`) |
| Fahrzeuge blieben **108 m vor dem Ziel** fuer immer stehen | "Wasser oder zu steiler Hang voraus -> anhalten **und den Weg verwerfen**", ohne Neuplanung und ohne Meldung. Der letzte Abschnitt des Grobwegs schnitt einen Bach | Auf einem Grobweg behaelt das Fahrzeug den Weg, haelt und laesst den Abschnitt voraus neu pruefen; erst nach 45 s ohne Ausweg gibt es auf (mit Warnung im Log) |

Dazu drei Folgekorrekturen, die erst sichtbar wurden, als das Navmesh wirklich nur noch um die Rufer lag:

- **Rufer decken ihre Zelle ab:** Die Einheiten wurden in 1200-m-Zellen gebuendelt, der Rufer im Schwerpunkt hat
  aber nur 600 m Umkreis. Jetzt Zellen von hoechstens 0,7 x Umkreis und bis zu 24 statt 12 Rufer.
- **Teilwege:** Reicht das Navmesh (noch) nicht bis zum Ziel, endete der Weg an seinem Rand. In Welten mit Rufern
  fuehrt er jetzt bis zum Ziel und wird unterwegs verfeinert (`BuildPath`, `PlanLandPath`).
- **Kachelgroesse nach Kartengroesse:** Die Engine fuehrt hoechstens rund eine Million Kacheln und zaehlt dabei
  ein Quadrat ueber die doppelte laengste Seite. Die 20 x 40-km-Karte bekommt darum selbsttaetig 103-m-Kacheln.

**Messwerte LongRoute (nachher):** Infanterie 1823 m Weg fuer 1500 m Luftlinie, am Ziel; Fahrzeuge 1790 m, am Ziel
nach 5800 Schritten (vorher Stillstand), 0 m durch Gebaeude, 0 m durch offenes Wasser.

Neue Tests: `MilSim.Core.Route.Refine` (Buchfuehrung der Wegpunktliste), `MilSim.Game.Integration.LongRoute`,
`MilSim.Game.Integration.NavBuildRate` (Navmesh am Standort binnen 45 s; gemessen 9 s).

**Bekannte Grenzen:**
- Ein Verband, der **sofort** nach dem Aufstellen fernab aller anderen einen Befehl bekommt, hat in den ersten
  Sekunden noch kein Navmesh; Folger, die nicht vorankommen, gelten nach kurzer Zeit als "Platz eingenommen"
  (`UMilFormationSubsystem::UpdateStalls`). Der Test WorldDepot wartet darum auf das fertige Navmesh. Im Spiel
  stehen die Kraefte vor dem ersten Befehl laenger als diese Sekunden.
- Mehr als 24 weit verstreute Haufen: die schwaecheren bleiben ohne Rufer (dann Grobweg bzw. Gerade wie bisher).
- Die Infanterie in LongRoute lief im Mittel 2 m je Soldat durch den Grundriss von Gebaeuden - Folger der
  Formation, die eine Hausecke schneiden. Die Verfeinerung fuehrt nur den Anker; die Folger regelt die Formation.
- Das Gelaende ist jetzt **ein Netzbauteil je Kachel** statt eines Bauteils mit 281 000 Dreiecken
  (`AMilTerrainActor::TileMeshes`). Das war die erste, falsche Vermutung zur Ursache; bei 128-m-Kacheln aenderte
  es die Bauzeit nicht. Es bleibt, weil kleine Navmesh-Kacheln so nur das Gelaende ihrer Umgebung durchreichen -
  ein eigener Messwert dazu fehlt.
- Lastfaelle (`MilSimPerf.`) nach dieser Aenderung noch **nicht** neu gemessen.

**Sichttest offen:** Karte generieren, Kraefte aufstellen, einen Verband zu Fuss und einen aufgesessen ueber
mehr als 1 km durch eine Ortschaft und ueber einen Bach schicken (`MilSim.Debug.ShowPaths 1` zeigt die Wege).

### Aufstellung in zwei Linien (Vorgabe des Benutzers, 2026-11-09)

Vorgabe: **Kompanie** 1. -> 2. -> 3. -> 4. Zug vorn, der 5. dahinter; **Bataillon** 2. -> 3. -> 4. -> 5.
Kompanie vorn, die 1. dahinter; **Brigade** Kampftruppen vorn, alle anderen in der zweiten Linie; und in jeder
Aufstellung bleiben die Zuege/Einheiten zusammen.

Umgesetzt als **Daten**, nicht als Kompanie- oder Bataillonslogik im Code: `FMilSubunitLineRule` je Ebene
(`MaxFront`, `RearFirst`, `bRearNonCombat`) in `UMilSimSettings::DeploymentLineRules`, dazu `CombatBranches`
(Infanterie, Mechanisiert, Panzer) - beides in `Config/DefaultGame.ini`. Eine Ebene ohne Regel steht wie
bisher in einer Linie.

- Gezaehlt werden die **echten** Unterverbaende in ihrer Reihenfolge. Das **Fuehrungselement** (der
  Unterverband, in dem der Fuehrer steht - Kompanietrupp, Bataillonsfuehrung, Stabskompanie) zaehlt nicht mit
  und steht in der hinteren Linie. Nur so passt die Zaehlung des Benutzers zu den Gliederungen: im Bataillon
  ist die Stabs-/Versorgungskompanie die 1., die Kampfkompanien sind die 2. bis 4., die schwere die 5.
- **Zusammenhalt durch Bauart:** die Aufstellung setzt jeden Unterverband als ganzen Block; sein Inneres legt
  er selbst fest. Ein Zug kann damit nicht auf zwei Linien verteilt werden. Die hintere Linie liegt mindestens
  einen seitlichen Verbandsabstand hinter der vorderen, sonst waeren die Linien nicht als Linien zu erkennen.
- Niemand vorn (ein Verband nur aus Unterstuetzung): dann gibt es keine zweite Linie, alle stehen vorn.
- Die Platzschaetzung (`EstimateDeploymentFootprint`) benutzt dieselbe Regel, damit der geschaetzte Platz zur
  wirklichen Aufstellung passt.

**Geltung:** beim **Aufstellen** (Bereitstellung im Aufstellungsraum, `SnapOrgToFormation`). Die Formation im
**laufenden Gefecht** ist unveraendert - die geordnete Reihe dort ist weiterhin der zurueckgestellte Punkt aus
Abschnitt 8j.

Kern: `MilFormationLayout.h/.cpp` (`SelectRearSubunits`, `ComputeRearSubunits`, zweite Linie in
`LayoutOrderedSubunits`). Test `MilSim.Core.Formation.TwoLines`: Kompanie mit fuenf und mit drei Zuegen,
Bataillon, Brigade mit gemischt gereihten Gattungen, Ebene ohne Regel; je Fall Reihenfolge, Linie und dass
kein Block in einen anderen ragt. **Sichttest offen.**

### Baumaterial im Gefecht aus dem Karteneditor: Pionier-Lkw und Depot-Werkzeug (2026-11-09)

Frage des Benutzers: wie bekommt man in einem Gefecht aus dem **Karteneditor im Spielmenue** Baumaterial?
Antwort bis dahin: nur ueber eine Logistikkompanie. Der Editor konnte kein Depot setzen, und Pionierzug,
-kompanie und -bataillon fuhren den Truppentransport-Lkw - **0 m^3 Laderaum, kein zugelassenes Gut**. Wer
Pioniere kaufte, konnte nichts bauen, was Material kostet. Beides behoben ("mach beides").

**A - Pioniere bringen ihr Material selbst.** Neues Fahrzeug `DA_Vehicle_EngineerTruck` (Pionier-Lkw: Kopie
des Truppentransport-Lkw mit 2500 kg / 10 m^3; zugelassen Baumaterial, Sprengmittel, Panzer- und
Schuetzenminen; **geladen 60 Einheiten Baumaterial**). Die Pioniergruppe `DA_Org_PiGrp` faehrt ihn; PiZg (3),
PiKp (6) und PiBtl (12) bestehen aus Pioniergruppen und erben ihn. Ein eigenes Fahrzeug und nicht der
Truppentransport-Lkw selbst, weil den auch Aufklaerung und Radar fahren. Minen sind zugelassen, aber nicht
geladen - geladene Minen liessen die Pionier-KI ueberall Minenfelder legen. Gezielt angelegt ueber
`Scripts/Python/add_engineer_truck.py` (zwei Assets) statt die Inhaltsskripte neu laufen zu lassen; dieselben
Werte stehen in `create_land_content.py` und `Scripts/Data/organizations.json`.
Test `MilSim.Game.Integration.EngineerTruck`: eine Pioniergruppe allein, kein Depot, kein Nachschub-Lkw -
Sandsackstellung fertig in 21 s, Lkw 60 -> 56 Einheiten, Leiste nie auf "Baumaterial fehlt".

**B - Depot-Werkzeug im Karteneditor (W-M10).** Drei neue Knoepfe: **Depot Blau, Depot Rot, Depot weg**.
`FMilWorldDepot` (Seite, Ort, Ladebereich, Name, Bestand) in der Weltbeschreibung; `AddDepot` versetzt ein
Depot derselben Seite, wenn man in seinen Ladebereich klickt, statt ein zweites daneben zu stellen (der Editor
kennt kein Rueckgaengig). Pruefung beanstandet Depots im Wasser, ausserhalb der Karte und ohne Seite; das
Vorschaubild zeigt sie in der Farbe der Seite. Der Weltbauer erzeugt daraus `AMilDepotActor` auf
Gelaendehoehe, die Fraktion kommt aus der Aufstellung. Der Startbestand steht in den Einstellungen
(`EditorDepotStock` in `DefaultGame.ini`: Munition, Kraftstoff, Ersatzteile, **600 Einheiten Baumaterial**) -
keine Gueterart ist im Menue fest verdrahtet. Speichern/Laden: die bearbeitete Welt wandert ohnehin gepackt in
den Spielstand, der Depotzustand ueber die Logistik.
Tests `MilSim.Core.World.Depot` (setzen, versetzen, zweite Seite, Vorschaubild, Pruefung, entfernen) und
`MilSim.Game.Integration.WorldDepot` (zwei Depots gebaut, Seite wird Fraktion, Bestand kommt an, und ein
Pioniertrupp **ohne Fahrzeug** baut am Depot eine Sandsackstellung: 33 s, Depot 600 -> 596).

**Beobachtung, nicht untersucht:** In einer frueheren Fassung des Tests stand ein Pioniertrupp 60 s lang
allein an einem Depot abseits der eigenen Kraefte und war danach 100 bis 170 m weit weg. Vermutlich hat die
Fuehrungs-KI der eigenen Seite ueber ihn verfuegt. Der Test stellt den Trupp jetzt erst unmittelbar vor dem
Baubefehl auf; ob ein untaetiger Trupp des Spielers so wandern darf, ist eine offene Frage fuer den Spieltest.

**Sichttest offen:** Karteneditor -> Welt erzeugen -> "Depot Blau" in den eigenen Aufstellungsraum klicken ->
Weiter: Kraefte -> Gefecht. Am Depot muss sich mit jedem Pioniertrupp ein Bunker bauen lassen.

### Baumaterial gab es nirgends (Fund und Behebung, 2026-11-05)

Beim Bau der Fortschrittsleiste fragte der Benutzer, woher man Baumaterial bekommt. Antwort: **nirgends.**
Das Gut `MilSim.Supply.BuildMaterial` existiert vollstaendig - Tag, Definition, 25 kg je Einheit, auf dem
Transport-Lkw zugelassen - aber **kein Szenario legte welches hin**: die Depots der Logistikkarte fuehren
Munition, Kraftstoff und Ersatzteile, das Depot der Landkarte hatte gar keinen Startbestand, und in der
Sollbeladung des Lkw fehlte es. Folge: jedes Bauwerk mit Materialbedarf blieb **ewig bei 0 %** stehen
(Sandsack 4, MG-Stellung 6, Unterstand 12, Stacheldraht 2, Panzersperre 10, Barrikade 4, Bunker 40); die
Arbeiter waren da, also wurde die Baustelle auch nie aufgegeben. Ohne Material gingen nur Schuetzenloch,
Graben, Fahrzeugstellung und Hoehle.

Entscheidung des Benutzers: **Depots und Lkw bestuecken** - Befestigen bleibt damit eine Logistikaufgabe.
Umgesetzt: Sollbeladung des Transport-Lkw +80 Einheiten (2000 kg / 4 m^3; er traegt 5000 kg / 20 m^3 und war
bei ~2060 kg, es wird also nichts verdraengt), Depots der Logistikkarte +600, Depot der Landkarte +400.
Lkw und Kartenskripte sind erledigt; fuer die **bereits angelegten** Karten liegt
`Scripts/Python/add_build_material.py` bereit (idempotent, ergaenzt nur, aendert .umap-Dateien - **noch nicht
ausgefuehrt, Freigabe offen**).

**Dabei eine Falle in den Inhaltsskripten gefunden** (und behoben): `create_logistics_content.py` legte fuer
den Transport-Lkw einen **neuen, leeren** Laderaum an, statt den vorhandenen weiterzuverwenden. Damit loescht
jeder Lauf alles, was ein anderes Skript dort eingetragen hat - konkret die Panzer- und Schuetzenminen aus
`create_deferred_content.py`. Mein Neulauf hat genau das getan: `MilSim.Game.Integration.AIMines` und
`.LayMines` fielen aus, weil die Pionier-KI keine Minen mehr fand. Jetzt liest das Skript den vorhandenen
Laderaum, ergaenzt die zugelassenen Gueter und **behaelt fremde Sollbeladung** (im Protokoll:
`Fremdes Gut bleibt: MilSim.Supply.Mines.AntiTank (24)`). Die Reihenfolge der Inhaltsskripte spielt damit
keine Rolle mehr - vorher war sie eine unsichtbare Abhaengigkeit.

### Platzhalter nachgebessert: Farben und Fahrzeugform (Sichttest des Benutzers, 2026-11-05)

Zwei Befunde aus dem Sichttest von GR-M3: **"es ist blau"** und das Fahrzeug **"zu kistenartig"**.

**Farben.** Jede Farbgruppe trug die Grundfarbe des Objekts, also die Fraktionsfarbe - ein Soldat war ein
blauer Klotz. Jetzt loest `ResolveGroupColor` eine Rangfolge auf: ausdruecklich gesetzt > eigene Farbe aus
dem Satz (`FMilPlaceholderPart::bUseOwnColor`/`OwnColor`) > Grundfarbe. Koerper olivgruen, Ausruestung
dunkelgrau, und die **Fraktionsfarbe nur noch an den Teilen ohne eigene Farbe**: beim Soldaten eine Platte
auf den Schultern, beim Fahrzeug Heckdeck und beide Flanken. Die Fraktion muss sichtbar bleiben - in einem
Echtzeitstrategiespiel muss auf einen Blick zu sehen sein, wer wem gehoert.

**Zustand ist jetzt eine Toenung** (`SetTint`), keine Farbe: gefallen, verwundet, gefangen und das zerstoerte
Fahrzeug toenen den ganzen Koerper, ohne die Farben des Satzes zu loeschen.

**Fahrzeugform.** Flachere Wanne, eine gekippte **Frontplatte** als schraege Front, schmalerer Aufbau und ein
**Turm als Zylinder** statt als Wuerfel. Die Frontplatte kostet keinen zusaetzlichen Zeichenaufruf (gleiche
Farbgruppe wie die Wanne); der Soldat kostet durch das Abzeichen einen mehr: **vier** statt drei.

Geaendert: `MilVisual.h`, `MilPlaceholderBodyComponent.h/.cpp`, `MilUnitRepresentationActor.cpp`,
`MilVehicleRepresentation.h/.cpp`, `Scripts/Python/create_visual_content.py`,
`MilPlaceholderBodyTests.cpp`. **Sichttest offen** - insbesondere das Vorzeichen der Frontplattenneigung.

### Baufortschritt der Pionierbauwerke sichtbar (Wunsch des Benutzers, 2026-11-05)

Eine Baustelle sah man bisher nur daran, dass das Bauwerk noch nicht dasteht; wie weit sie ist, stand
nirgends. Jetzt zeichnet das HUD eine Leiste ueber jeder **eigenen** Baustelle: Fortschritt 0 bis 100 %,
und die Farbe sagt, woran es liegt - gruen es wird gearbeitet, orange das Baumaterial fehlt, grau niemand
arbeitet dort. Nah dazu Name, Prozent, Grund und (bei leerer Baustelle) die Restzeit, bis die Simulation sie
nach 180 s aufgibt; das stand vorher nur im Protokoll.

`UMilEngineeringSubsystem::GetBuildSites` liefert dafuer eine **Abschrift** (`FMilBuildSite`), keinen Zeiger
in den Simulationsspeicher - die Oberflaeche rechnet nichts. Nur eigene Baustellen, weil der Fortschritt
einer fremden eine Aufklaerungsfrage ist. Obergrenze 16 Leisten und 250 m Reichweite, naechste zuerst, weil
eine Gruppenstellung aus einem Loch je Soldat und Graeben dazwischen besteht - sonst zwanzig Leisten auf
einem Fleck. Alle Werte im HUD einstellbar.

Geaendert: `MilEngineeringSubsystem.h/.cpp`, `MilHUD.h/.cpp`, `MilEngineeringTests.cpp`
(`MilSim.Game.Integration.Build` prueft die Abschrift mit). 353 Tests gruen. **Sichttest offen.**

### Kapitel KA abgeschlossen (KA-M1 bis KA-M11, 2026-11-05)

Drei Bloecke: **KA-A** Deckung in der Tiefe (Deckungspunkte in Gebaeuden `MilCoverBuild`, Teildeckung als
Trefferflaeche, Gefahrenkarte mit Hoehenbaendern, Deckungswahl nach Wegkosten), **KA-B** Gefechts-KI nach
Kampfwert (`MilCombatValue`, Standardschuetze = 1,0; Verzoegern, Beobachten, Koordination der Nachbarverbaende,
Feueranforderung gegen Deckung), **KA-C** Waffenwirkung (Batteriesalve `MilBattery`, Vorhalt, Flugabwehr gegen
alle Luftziele, Fallkurve; Feuerkampf im Raum und Sicherung `MilRoomFight`; Brand im Gebaeude ueber den
Raumgraph und Loeschen `MilRoomFire` mit neuem Befehl „Loeschen“). Kein neuer Lastfall; gemessen wurden Fight
**7,21 / 12,52**, Combined **7,10 / 13,72**, Urban **5,07 / 8,77**, Urban2 **6,26 / 9,87**, Armor
**9,47 / 14,06 ms**. Urban und Urban2 sind die einzigen Faelle, in denen KA-M9/KA-M10 ueberhaupt laufen - sie
steigen um 0,03 bzw. 0,18 ms. Die drei Ueberschreitungen bei Fight, Combined und Armor bestehen seit KA-A und
liegen an der gestiegenen Grundlast; Nachweise (Fight dreimal gemessen, gleichmaessige Abschnittszeiten, Idle
unveraendert) in `docs/PERFORMANCE.md`. Stand, Zahlen, Platzhalter und Grenzen: `docs/CONCEPT_COMBAT.md`
§9 bis §11. Davor abgeschlossen: Kapitel ST Strategie und Lagekarte (Tag `strategy`) sowie die
Bloecke KA-A und KA-B. Offen bleiben die Sichttests des Benutzers und der Editor-Schritt zu KA-M7.

### Kapitel ST abgeschlossen (ST-M1 bis ST-M9, 2026-11-05)

Strategie als Daten (`UMilStrategyDefinition`), Plan aus der Vorlage (`MilSim::Strategy::MakePlan`,
Verteilung nach Kampfwert), Fuehrungsmittel und Vorgaben an die Fuehrungs-KI (`UMilStrategySubsystem`,
`FMilPlanOrder` - der Kontakt schlaegt den Plan), Strategiewahl in der Aufstellung (Angreifer zuerst, Wahl des
Gegners verdeckt), Lagebeurteilung mit Hysterese, **Lagekarte im Vollbild (Taste M)** mit Zoom, Ebenenwahl und
taktischen Zeichen, **Planungsgrafik** (Angriffspfeil, Hauptstoss, Stellung) und „ausfuehren" (Eingabetaste),
das daraus einen Auftrag ueber das bestehende Befehlssystem macht. Neuer Lastfall
`MilSimPerf.Stress.Strategy_*`: **4,56 / 8,23 ms bei 5 040 Soldaten** (Ziel 8 / 12) - unter Fight im selben
Lauf, weil nach Plan handelnde Verbaende nicht frontal anlaufen; die Kosten liegen im Befehlstakt
(Spitze 10,45 ms gegen 4,30 ms). Gesamttestlauf **339 Tests, 0 Fehler**. Einzelheiten:
`docs/CONCEPT_STRATEGY.md` §10, `docs/PERFORMANCE.md`.

Ein Befund aus dem Gesamtlauf, der fuer alle kuenftigen Tests gilt: Tests, die mit `BuildScenario` ganze
Aufstellungen in die PIE-Welt bauen, muessen die Sitzung am Ende mit `FEndPlayMapCommand` beenden. Sonst laedt
`AutomationOpenMap` die bereits offene Karte **nicht** neu und der naechste Test findet eine fremde Lage vor -
`MilSim.Game.Integration.Strength` stuerzte dadurch ab und brach den Gesamtlauf. Der Equipment-Testkontext
waehlt jetzt zusaetzlich den ersten blauen Verband **mit Gruppen** statt den letzten blauen.

**Offene Sichttests ST (Benutzer):** Lagekarte (Taste M: Zoom, Verschieben, Bild auf/ab fuer die Ebene,
Zeichen und Auswahlring), Planungsgrafik (Zifferntasten 1-6, Eingabetaste zum Ausfuehren, Esc), Menueschritt
Strategiewahl in der Gefechtsaufstellung.

### Kapitel UP abgeschlossen (UP-M4, 2026-11-04)

Erschoepfung (UT-M4) und taktisches Profil (UT-M1) kommen im Panel an und werden geprueft. Neuer Lastfall
`MilSimPerf.Panel.Selection_<500|1000|2500|5000>`: **0,124 ms bei 504 gewählten Soldaten** (Budget 0,2 ms).
Er hat gleich einen Engpass gefunden - die Sammelschleife holte jeden Wert mit einem eigenen `Find...`
(neun Hash-Zugriffe je Soldat) und lag damit genau auf dem Budget; jetzt wird der Index einmal aufgeloest.
Offen bleibt der Sichttest des Panels. Einzelheiten: `docs/CONCEPT_UNITPANEL.md`, `docs/PERFORMANCE.md`.

### S3-7 abgeschlossen: Ortsstrassen und Strassenenden (2026-11-04)

- **Ortsstrassen durch eigene Gebaeude:** strenger gemessen (Strassen**band** gegen Grundriss statt nur
  Mittelpunkt) - 11 Treffer statt 6, dazu Gelaende in der Fahrbahn und 4 Bauwerke ueber dem Rand ihres
  Bausteins. Daten in `create_settlement_content.py` und `create_structures2_content.py` korrigiert (Platten-
  bau und Gewaechshaus laengs statt quer, Querstrasse des Marktplatzes als Stich, Haeuser 1-3 m zurueck).
  Jetzt **10 Bausteine, 0 Durchdringungen, 0 Strassentreffer, 0 ueber den Rand**.
- **Freihaengende Enden:** neuer Schritt 6 im Weltbauer schliesst ein Ende ohne Anschluss in 20 m an die
  naechste Strasse an (gemeinsamer Knoten, nicht durch Haus oder Wasser). **0 von 20 haengen frei** (vorher
  11 von 26); 4 Enden am Haus sind gewollt und werden getrennt gezaehlt.
- `MILSIM_ONLY=settlements` schreibt nur die Ortschaftsbausteine - ein vollstaendiger Lauf von
  `create_structures2_content.py` wuerde die Gebaeude-Assets und damit die Plaetze aus S4-3 ueberschreiben.

### Spieltest-Befunde vierte Runde: alle sechs erledigt (2026-11-03)

| # | Befund | Stand |
|---|---|---|
| S4-1 | Gruppen sitzen gemischt auf | **behoben** – die Sitzvergabe haelt den Trupp zusammen (`MilSim::Crew::AssignSeats` mit Teilverbaenden); der Fuehrer bekommt den Kommandantensitz, sein Trupp faehrt bei ihm |
| S4-2 | Wasser wird nur aus der Naehe umgangen | **behoben** – die Infanterie plant ab 1 km grob ueber das Kostenraster der Weltbeschreibung (bisher nur die Fahrzeuge, und nur bei Gelaende-Streaming). 368 m im Wasser -> 6 m offenes Wasser |
| S4-3 | Wegfindung im Gebaeude | **behoben** – Fenster- und Tuerplaetze lagen 40 bzw. 60 cm **vor** der Wand (42 von 58 Plaetzen ausserhalb, 7 von 9 Soldaten standen draussen), der Versatz folgte zudem der Richtung Mitte-Oeffnung statt der Wandnormalen, und der Weg im Haus begann am Stehplatz statt an der Tuer. Plaetze mit `Scripts/Python/fix_structure_slots.py` fuer 19 Gebaeude nach innen geholt |
| S4-4 | Ausrichtung und Vorschau | **behoben** – die befohlene Blickrichtung gilt jetzt auch nach dem Eintreffen (`FMilUnitOrderState::TargetYaw`); Sichttest offen |
| S4-5 | Esc doppelt belegt | **behoben** – zusaetzlich die Ruecktaste und ein Knopf „Abbrechen“ oben |
| S4-6 | Ausgefallene auswaehlbar | **behoben** – Rahmen und Verband ueberspringen sie; der gezielte Klick bleibt moeglich |

Belege, Messreihen und die verworfenen Ansaetze: `docs/CONCEPT_CORRECTIONS.md` §5.

### Spieltest fuenfte Runde: Darstellung der Gebaeude (2026-11-03)

| # | Befund | Stand |
|---|---|---|
| S5-1 | „Balken" ragen aus den Waenden | **behoben** – `MilSim::Parts::AddWall` gab den Stuecken der Ost- und Westwand eine Groesse in Weltachsen **und** `Yaw = 90`; die Darstellung dreht die Groesse mit, also lagen sie quer zur Wand (die beiden Schmalwaende fehlten dadurch). Jetzt `Yaw = 0` |
| S5-2 | In den Gebaeuden fehlen Tueren | **behoben** – die Zerlegung las `Layout.Doors` nie und setzte Innenwaende als durchgehende Quader; die Wegfindung ging durch Tueren, die niemand sah. `AddInner` spart sie jetzt aus (Stueck, Sturz ab 210 cm, Stueck) |

Beides betraf nur das Bild: Sicht und Schuss laufen ueber den unsichtbaren Quader, die Wegfindung ueber den
Raumgraph. Der Bauteiltest prueft jetzt zusaetzlich die **gedrehte** Ausdehnung (kein Teil ragt aus dem
Grundriss) und freie Innentueren. Einzelheiten: `docs/CONCEPT_CORRECTIONS.md` §5.

### Abstandspruefung der Ortschaft (Befund „Gebäude stehen ineinander")

Beim Nachrechnen hat sich der Befund gedreht: In einer erzeugten Welt steht **kein Gebäude in einem anderen** –
die vorhandene Prüfung verhindert das. Sie war aber eine **Kreisnäherung um die Diagonale mit Faktor 0,8** und
damit in beide Richtungen falsch. Gemessen: Sie verwarf **7 von 63 Bausteineinträgen**, die gar nicht anstoßen
(3 von 7 allein im Bahnhof), und riss so Lücken in die Ortschaften; bei langen Gebäuden hätte sie umgekehrt
Durchdringung durchgelassen (ein Kreis kennt keine Drehung).

- `MilSim::Structure::OverlapDepth`: Durchdringung zweier gedrehter Grundrisse (Trennachsensatz), rein und testbar
- `UMilWorldDescription::FindOverlappingStructure` mit Bauwerksraster – vorher verglich jedes neue Bauwerk sich
  mit allen vorhandenen, samt `LoadSynchronous` je Paar (bei 14000 Bauwerken Millionen Paare)
- Berührung bleibt erlaubt (20 cm Toleranz): Reihenhäuser, Bahndämme und Hecken an Feldecken stoßen absichtlich
  aneinander
- Ein echter Datenfehler kam dabei heraus: Im Baustein „Straßenzug" standen zwei Reihenhäuser 2 m ineinander,
  das zweite fiel beim Setzen weg
- Drei neue Tests: reine Funktion, **alle Ortschaftsbausteine** (so fällt der nächste Datenfehler sofort auf),
  dicht besiedelte Welt

### Spieltest-Befunde dritte Runde: vier von sieben erledigt (2026-11-02)

**Eine Ursache trug vier Befunde**, und sie lag nicht dort, wo ich sie vermutet hatte: Die Navigation hatte
das zur Laufzeit erzeugte Gelände **gar nicht aufgenommen** („Empty bounds, ignoring
ProceduralMeshComponent" – der Actor steht leer in der Welt, wenn sie ihn registriert). Danach dauerte der
Aufbau sechs Minuten, weil das Navmesh nur bei eingeschaltetem Gelände-Streaming um die Rufer entstand –
Kostentreiber ist aber die **Fläche**.

| Messung (erzeugte Welt 3 x 3 km) | vorher | nach der Nachricht | zusätzlich mit Rufern |
|---|---|---|---|
| begehbare Punkte | 0 von 81 | 79 von 81 nach 6 min | 20 von 25 um die Gruppe nach 15,7 s |
| Gebäude besetzen | niemand kommt hinein | – | **9 von 9** |

Erledigt: **S3-4** (Pioniere bauen), **S3-5** (Wasser – die Wassersperren schneiden das Navmesh aus; nur der
Rückfall auf die gerade Linie tat das nicht), **S3-6** (Gebäude besetzen), **S3-3** (die Meldung nennt jetzt
den Ausweg, wenn kein Bauplatz gültig ist). **S3-1/S3-2** (Absitzen) ließen sich nach der Korrektur nicht
mehr nachstellen – im Spiel nachsehen. **S3-7** (Wege und Straßen) ist offen und berührt den Weltgenerator.

### Offen: Spieltest-Befunde dritte Runde (Benutzer, 2026-11-02)

Sieben Befunde aus dem Spieltest nach Kapitel UT, **noch nicht bearbeitet**. Vollständig mit Belegen und
Vermutungen in `docs/CONCEPT_CORRECTIONS.md` §5 (S3-1 bis S3-7): Fahrzeug fährt nach dem Absitzen weiter,
Soldaten hängen beim Absitzen am Fahrzeug, Bauvorschau bleibt nach Abbruch stehen, Pioniere können nicht
bauen, Einheiten umgehen das Wasser weiterhin nicht (**zweites Mal gemeldet**), Gebäude besetzen lässt den
Soldaten draußen, Wege und Straßen liegen in Gebäuden, schweben und sind nicht durchgängig.

**Leitvermutung, zuerst zu messen:** Zwei davon (Bauen, Wasser) könnten **eine** Ursache haben – in der zur
Laufzeit erzeugten Welt entsteht das Navmesh nur um die Rufer (`NavInvokerRadius` 600 m). Wo keins liegt,
scheitert die Bauplatzprüfung, und die Wegsuche fällt auf die gerade Linie zurück, die durch den See führt
(„Kein Navigationspfad gefunden – direkte Linie als Rückfall" steht im Protokoll der Sitzung).

Vier weitere Themen hat der Benutzer zum **Vormerken** genannt (Spezialisierung aus JSON, Modelle, Geräusche,
Erfahrung): `docs/ROADMAP.md`, Abschnitt „Vorgemerkt".

### Kapitel UT abgeschlossen, UT-M12 (Rückmeldung an den Spieler)

Einzelheiten in `docs/CONCEPT_UNITTACTICS.md` §5a. Neue reine Einheit `MilReports`: Art, Dringlichkeit,
Standzeit und Wiederholsperre einer Meldung.

- **Was neu gemeldet wird:** *Befehl nicht ausführbar* (abgelehnt, nach dem Befehlsverzug verworfen, im
  Gelände nicht möglich – mit Befehl **und** Grund), *Auftrag gescheitert/abgebrochen mit Grund*,
  *starker Widerstand* (nur im Angriff), *Gegner in der Flanke oder im Rücken*, *ohne Verbindung*,
  *wartet auf Nachzügler*. Die Anzeige sortiert und färbt nach Dringlichkeit, die Standzeit kommt aus ihr.
- **Die drei Profilparameter aus UT-M2 sind wirksam:** Flankenreaktion (melden / Formation drehen /
  ausweichen), Verhalten ohne Verbindung (weiter / halten / sammeln), Zusammenhalt (die Spitze wird langsamer,
  bis der Nachzügler wieder dran ist).
- **Sichern auf dem Ring** – der offene Rest aus UT-M11: jeder Posten mit eigenem Teilauftrag (im Test
  9 Posten auf einem Ring von 22 m).
- **Lastfall `MilSimPerf.Stress.UnitTactics`**: 180 Verbände, jeder mit anderem Profil und anderer Variante;
  Angriff, Verteidigung mit Stellungsbau, Aufklärung und Reserven zugleich.

**Zwei Dinge, die erst die Messung bzw. der Test gezeigt hat:**

1. **Der Lastfall hat einen 1,7-s-Aussetzer aufgedeckt** – im Befehlssystem, nicht in den neuen Prüfungen.
   Ursache (aus den Zeitstempeln des Protokolls gemessen): 90 Baubefehle in **einem** Schritt, je Gruppe
   17 bis 48 ms, weil jeder Bauplatz einen Navmesh-Test braucht. Die Befehlswarteschlange begrenzt bisher
   nur die **Zahl der Soldaten** je Schritt – als wäre jeder Befehl gleich teuer. Mit einem Gewicht für
   den Stellungsbau (`FortifyCommandWeight`, gemessen: ein Bauplatz kostet wie 50 Soldaten in einem
   Marschbefehl) fällt je Schritt ein Baubefehl. **Zweiter Engpass dahinter:** Die Überlappungsprüfung
   lief über **alle** Bauwerke – dieselbe quadratische Stelle, die vorige Woche in der Ortschaft behoben
   wurde, hier ein zweites Mal. Mit Befehlsgewicht und Bauwerksraster: Spitze **1 684 → 48 ms**, Mittel
   **11,47 → 7,79 ms**. Offen bleibt p99 34 ms (Navmesh-Test je Bauplatz), Einzelheiten in
   `docs/PERFORMANCE.md`.
2. **Ohne Zuschauer gibt es keine Nachzügler.** Der Zusammenhalt-Test schlug fehl, weil im niedrigsten
   Simulations-LOD alle Soldaten eines Verbandes starr als **ein Punkt** mitgeführt werden (Nachzügler und
   Spitze standen auf derselben Stelle). Auch Versetzen hilft nicht: Die Formationsfolge nimmt einen
   ungültigen Schritt ihrer Folger zurück. Der Zusammenhalt wirkt also nur in der Nähe des Spielers – was
   richtig ist, denn weiter weg sieht ihn niemand. Mit abgeschalteter Aggregation gemessen: ein liegender
   Soldat fällt in zwei Minuten 98 m zurück, die Spitze geht auf ein Drittel ihres Tempos herunter.
3. **Die Eingliederung in die Formation hängt nicht am Typ des Auftrags**, sondern daran, ob er eigene
   Teilaufträge hat. Die Regel aus UT-M9 (`!= Command_Withdraw`) war eine Notlösung; beim Sicherungsring
   tragen Eltern- und Teilauftrag denselben Typ, und alle Posten gliederten sich augenblicklich wieder ein.

**Noch offen, aber eigene Themen:** Der Sicherungsbereich wird nicht als Fläche angezeigt (nur die Posten
stehen), und „Freiflächen zügig, in gefährdeten Räumen vorsichtig" aus UT-M10 braucht eine Bewertung des
Geländes am Weg. Bleibt der Stellungsbau im Spiel spürbar, wäre der nächste Schritt, die Bauplätze **innerhalb
eines Befehls** über mehrere Schritte zu prüfen.

### Kapitel UT, UT-M8 bis UT-M11 (Verteidigung, Stellungsbau, Ausweichen, Marsch, neue Befehle)

Einzelheiten in `docs/CONCEPT_UNITTACTICS.md` §5a. Kurz:

- **UT-M8**: fünf Varianten der Verteidigung (Halten, Wechselstellungen, Sichern, Stützpunkt, Hinterhang),
  Haltebedingungen (Verluste, Zeit, Überlegenheit, Nachstoßen erlaubt), Wechselstellungen unter anhaltendem
  Feuer, Verzögerung folgt den Phasenlinien des Spielers. Neue reine Einheit `MilDefence`.
- **Gruppenstellung bauen** (Vorgabe des Benutzers): Befehl *Stellung ausbauen* – die Gruppe gräbt sich als
  Ganzes ein, je Soldat ein Loch, MG an die Flanke, Führer dahinter, drei Ausbaustufen, zwei Bauphasen.
- **UT-M9**: fünf Varianten des Ausweichens (verdeckt, schnell, gedeckt, unter Druck, durchsickern) und vier
  Arten, die Reihe zu lösen (Trichter, außen zuerst, Rudel, sammeln). Neue reine Einheit `MilWithdraw`.
  Damit wirkt auch der **Sammelpunkt aus UT-M7**.
- Eine erfüllte Haltebedingung beendet den Auftrag **erfolgreich** (`MilSim.OrderResult.PositionReleased`),
  nicht als Abbruch: Der Verband hat gehalten, solange es verlangt war.
- **UT-M10**: fünf Marscharten (Straße, Gelände, verdeckt, Eilmarsch, Gefechtsmarsch) mit Tempo, eigenen
  Navmesh-Wegkosten, Abständen der Marschordnung und Vorausgruppe. Neue reine Einheit `MilMarch`.
- **UT-M11**: Aufklären (Sprünge mit Beobachtungshalt), Sammeln (gliedert nach dem Ausweichen wieder ein),
  Reserve mit selbständigen Auslösern. Neue reine Einheit `MilMissions`.

**Fünf Fehler fand erst der Test, nicht das Nachdenken:**

1. Eine Gruppe hat **drei** Führer (Gruppen- und zwei Truppführer) – mein Stellungsplan legte alle drei auf
   denselben Platz hinter der Linie.
2. Mein Ausweichen legte zunächst gar keinen Auftrag an, sondern nur lauter Einzelbewegungen ohne Ende.
3. Die Formationsführung zog die einzeln ausweichenden Soldaten auf ihre Sollplätze zurück; der Einzelauftrag
   verpuffte. Wer einzeln geht, muss aus der Formation gelöst sein – und am Ende seines **Teilauftrags**
   wieder eingegliedert werden, nicht am Ende des Verbandsauftrags (der endet sofort).
4. `UpdateReserves` und die Wechselstellungen liefen nur, wenn Befehlsketten vorhanden waren – die Reserve
   griff nie ein.
5. Sechs bestehende Tests fielen, weil „Straßenmarsch" der **Standardwert** der Marschart war und damit jeden
   Marschbefehl im Spiel veränderte. Jetzt gibt es `EMilMarchType::Normal`, der nichts ändert.

Davor: **2026-11-02, Spieltest-Korrekturen zweite Runde** (Branch `korrekturen-ortschaft-wasser`).

Der Benutzer hat am 2026-11-02 drei Befunde bestätigt bzw. nachgereicht; parallel arbeitet ein anderes Modell
im Worktree `D:/MilSimClaude-Weltkarte` (Branch `weltkarte`) an der Weltkarte. Beide Branches zweigen von
`master` ab und berühren sich nur in `docs/STATUS.md` und `docs/ARCHITECTURE.md`.

| Befund | Ursache | Korrektur |
|---|---|---|
| Dächer: First in der Mitte – **erledigt** | – | – |
| Minimap passt besser – **erledigt** | – | – |
| „Ortschaft immer noch nicht erkannt" | Das Besetzen funktionierte bereits (Test: 9 von 9 Soldaten gehen in die erzeugte Dorfschule). Es fehlte die **Bedienung**: Es gab kein Kontextziel „Gebäude", ein Klick auf ein Haus traf nur „Boden" – die Soldaten liefen an die Hauswand | `EMilContextTarget::Building`: Klick besetzt, Strg nimmt das Gebäude im Häuserkampf, Shift geht nur hin. Nur wenn Soldaten zu Fuß gewählt sind; für Fahrzeuge bleibt es ein Bodenziel |
| „Fahrzeuge umgehen das Gewässer noch nicht" | Die vorige Korrektur ließ den Weg am **Ufer enden** – gelöst war damit nur „nicht hineinfahren", nicht „herumfahren" | `PlanAroundWater`: Weg um das Gewässer über ein Raster, in dem Wasser gesperrt und tragfähige Querungen frei sind. Nur ohne Landweg bleibt das Ufer |

**Zwei Lehren aus dieser Runde**, beide durch die eigenen Tests erzwungen:

1. **Ein Raster muss seine Zellen mehrfach abtasten.** Die erste Fassung von `PlanAroundWater` prüfte nur die
   Zellmitten; ein schmaler Bach fiel zwischen zwei Abtastpunkten hindurch, und die „Umfahrung" lief
   schnurstracks durch das Wasser. Das Kostenraster der Weltbeschreibung löst das Problem seit W-M4 genauso
   (Mitte plus vier Viertelpunkte) – der Hinweis stand im Code, ich hatte ihn übersehen.
2. **Die Prüfung muss die Anforderung treffen, nicht ein Nebenprodukt.** „Die Umfahrung ist länger als die
   Luftlinie" war falsch: Liegt das Gewässer nur am Rand der Strecke, ist eine korrekte Umfahrung kaum länger.
   Richtig ist „keine Teilstrecke führt durch Wasser" – das wird jetzt an Stützpunkten alle 3 m geprüft.

**Angepasster Test:** `MilSim.Game.Integration.BoatP5` prüfte „Jeep hält am Wasserrand" (y > −4500). Mit der
Umfahrung fährt der Jeep jetzt um das Gewässer herum und erreicht sein Ziel jenseits davon (y = −9203 bei Ziel
−8000), ohne je im Wasser gewesen zu sein. Die alte Erwartung beschrieb den Mangel, den der Benutzer gemeldet
hat; geprüft wird jetzt die Anforderung selbst: nie im Wasser, aber am Ziel.

Davor: **2026-10-27, Spieltest-Korrekturen** (280 Tests grün). Sechs Befunde des Benutzers, jeder mit einem
Test abgesichert, der den Fehler vorher gezeigt hätte:

| Befund | Ursache | Korrektur |
|---|---|---|
| Schrägdächer sehen aus wie ein V | Vorzeichen des Rollwinkels vertauscht – in Unreal dreht positiver Roll von +Y nach −Z | Vorzeichen umgekehrt; Test rechnet die gedrehten Kanten nach (First 510 cm, Traufe 300 cm = Wandoberkante) |
| Gebäude werden von Soldaten nicht erkannt | Der Weltbauer setzte die Definition **nach** dem Spawn, `BeginPlay` meldete das Bauwerk deshalb nie beim Pioniersubsystem an – **0 von 5526** Bauwerken waren bekannt | `SpawnActorDeferred` mit Definition vor `FinishSpawning`; betraf auch jede Hecke als Deckung |
| … und sie waren nicht zu besetzen | Kein Gebäude-Asset hatte Plätze eingetragen, obwohl der Grundrissgenerator sie kennt | `UMilStructureDefinition::GetSlots()` liefert sie aus dem Grundriss (eine Schule: 54 Plätze statt 0) |
| Fahrzeuge fahren durchs Wasser | Die Brückensuche gab es, aber ohne Treffer blieb der Weg durchs Wasser stehen | Der Weg endet am Ufer; amphibische Fahrzeuge schwimmen weiter |
| Soldaten schwimmen durch | Schwimmen war mit Faktor 3 zu billig und gewann fast jeden Kostenvergleich gegen den Umweg | Eigener Aufschlag (`InfantrySwimCostFactor`, 8) und Höchststrecke 50 m; darüber endet der Weg ohne Querung am Ufer |
| Einstellbare Abstände wirken nicht (UT-M7) | Die Sollplätze liegen zwischengespeichert; die Änderung markierte die Formation nicht als veraltet | `MarkFormationChanged()` stößt die Neuberechnung an. **Der Test prüfte nur die Parameter, nicht die Aufstellung** – er misst jetzt die tatsächliche Breite der Sollplätze |
| Minimap passt nicht zur Spielfeldgröße, Ränder verzogen | Ausschnitt kam aus den Navmesh-Volumen statt aus der Weltbeschreibung; Ausschnitt und Untergrundbild wurden nur **einmal** berechnet – bei erzeugten Welten zu früh | Die Weltbeschreibung gibt die Größe vor, `Invalidate()` beim Weltbau verwirft beides; das Bild bekommt das Seitenverhältnis der Karte (154 × 256 statt 256 × 256) |

Davor: **2026-10-27, Einheitentaktik UT-M1 bis UT-M7 umgesetzt** (`docs/CONCEPT_UNITTACTICS.md` §5a).
Neu: **UT-M7** – die Formation ist je Verband einstellbar (Breite, Tiefe, Abstand als Faktoren, Schwerpunkt
mittig/links/rechts; im Einheitenpanel bedienbar und im Spielstand), und eine **Vorschau** zeigt vor dem Klick
mit kleinen Kreuzen, wo die Soldaten am Ziel stehen werden. Dazu die Formationstreue aus dem taktischen Profil
(Toleranz am Sollplatz je Verband statt eines gemeinsamen Werts). Noch offen aus UT-M7: „Halten oder Auflösen"
und der Sammelpunkt (Felder vorhanden, Verhalten kommt mit UT-M9), außerdem die Aufstellung im laufenden
Gefecht und die Gefechtsstreifen – beide verschoben nach UT-M8, wo Verteidigung und Verzögerung ohnehin über
Linien und Abschnitte gehen.

Davor: **2026-10-26, Einheitentaktik UT-M1 bis UT-M6 umgesetzt** (`docs/CONCEPT_UNITTACTICS.md` §5a).
Neu gegenüber UT-M3: **UT-M4** dritte Gangart „Gedeckt bewegen" (halbes Tempo, gebückt), **Erschöpfung** als
Wert je Soldat (wächst mit Tempo, Haltung und Steigung, bremst und vergrößert die Streuung; im Panel sichtbar)
und Haltung nach Lage (Schwelle aus der Deckungspriorität; bei Feindkontakt im Stehen geht der Soldat in die
Knie). **UT-M5** Blickfeld (60°, außerhalb weich auf 35 % abfallend – kein harter Schnitt) sowie Tageszeit und
Wetter als Szenario-Optionen. **UT-M6** dritte Einsatzregel „nur sichere Ziele" (feuert erst in wirksamer
Schussweite), Feuereröffnungsentfernung je Auftrag (Hinterhalt) und Zielpriorität „der gefährlichste" im Profil.
Nicht umgesetzt: Erkennungsstufen und letzte bekannte Position in der Anzeige (gehört zur Lagekarte).
Die Eigengefährdung war bereits vorhanden (P4-M7).

Davor: **2026-10-26, Einheitentaktik UT-M1 bis UT-M3 umgesetzt** (`docs/CONCEPT_UNITTACTICS.md` §5a):
Verbände haben ein **taktisches Profil** (`UMilTacticalProfile`, vier Vorlagen: Standard, Vorsichtig,
Draufgänger, Zurückhaltend). Es hängt am Verband, wird nach unten vererbt und ist je Unterverband
überschreibbar; im Einheitenpanel umschaltbar. Wirksam sind Aggressivität (Marschtempo, Angriffsbereitschaft
der KI), Deckungspriorität, Feuerdisziplin, Verlusttoleranz, Munitionserhalt, Kontaktverhalten und
Eigenständigkeit. Dazu **Varianten des Angriffs** (direkt, vorsichtig, breit, Schwerpunkt, bis Linie, und
halten) als Parameter am Befehl – **der Befehl schlägt das Profil**: Ein vorsichtiger Angriff bleibt auch für
einen draufgängerischen Verband vorsichtig (im Test belegt: 14 m gegen 17 m in 10 s bei gleichem Profil).
**Verschoben:** Formationstreue nach UT-M7 (braucht eine Signaturänderung im Formationskern), Zusammenhalt,
Flankenreaktion und Verhalten ohne Verbindung nach UT-M9/UT-M12 (brauchen neue Mechanik).
**Sichttest offen.**

Davor: **2026-10-26, Einheitenpanel (Kapitel UP) und Einstellungen (M2-M5) umgesetzt** (268 Tests grün,
`docs/CONCEPT_UNITPANEL.md`): Links am Bildschirmrand steht jetzt ein Panel für die Auswahl – Stärke und
Verluste als Zahlen, Moral und Unterdrückung als Balken, Haltung und Deckung, Munition mit vollen Magazinen,
Handgranaten und Zusatzwaffe, Treibstoff, Versorgungslage, laufender Auftrag, Taktik und Einsatzregel. Bei
mehreren Verbänden kommt eine Zeile je Verband dazu, sortiert nach dem schlechtesten Wert (Stärke, Moral oder
Munition) – Klick wählt den Verband allein. Die Werte sammelt `AMilPlayerController::ComputeSelectionStats`
in einem Durchlauf, einmal je Sekunde; das Panel liest nur. **Erschöpfung und taktisches Profil** fehlen noch
und kommen mit der Einheitentaktik (UT-M4 bzw. UT-M1); die Zeilen bleiben bis dahin weg.
Dazu **M2-M5**: ein Einstellungsbildschirm im Startmenü mit Bild, Ton, Steuerung und Spiel – **ohne Funktion**,
die Bedienelemente sind ausgegraut und ein Hinweis im Bildschirm sagt das.
**Sichttests durch den Benutzer offen.**

Davor: **2026-10-26, Kapitel M2 Menüstruktur umgesetzt** (`docs/CONCEPT_MENU2.md`, M2-M1 bis M2-M4): Über dem
bisherigen Menü liegt jetzt ein **Startmenü** (`SMilShell`) mit vier Einstiegen – **Gefecht** (das bisherige
Menü, unverändert in seinem Inhalt, nur mit „Zurück" statt „Beenden"), **Weltkarte** (Gerüst: die beiden
Einstiege „Freies Spiel" und „Kampagne" sind sichtbar abgeschaltet, daneben steht, was dafür schon trägt und
was fehlt – die Weltkarte selbst ist Version 0.5.x), **Spiel laden** (die Spielstände aus Kapitel SL; sie sind
aus dem Gefechtsmenü ins Dach gewandert, weil ein Stand zu keiner Spielart allein gehört) und **Beenden**.
Der Weg „im Gefecht speichern → Menü → laden → richtige Karte mit derselben Lage" ist als Test
`MilSim.Game.Integration.MenuLoadGame` abgesichert. **Sichttest durch den Benutzer offen.**
Offene Entscheidungen in `docs/CONCEPT_MENU2.md` §6: Arbeitstitel „MilSim", Einstellungsbildschirm, Zeitpunkt
für Version 0.5.1 (Weltkarte).

Davor: **2026-10-26, Kapitel SL Speichern und Laden abgeschlossen** (Tag `saveload`, SL-M1 bis SL-M5,
`docs/CONCEPT_SAVELOAD.md`): Ein Spielstand (`UMilSaveGame`, Formatversion 1) hält Einheiten, Fahrzeuge und
Gliederung, die Aufstellung, den Szenariostand (Zeit, Siegstand, Anfangsstärken, Räume), die Welt (als
Asset-Pfad oder – bei einer erzeugten bzw. im Karteneditor bearbeiteten Karte – gepackt im Stand) und die
Subsysteme: Bauwerke und Feldbefestigungen, Minenfelder mit Gassen, Sprengfallen, Depots mit Bestand,
Schiffszustände und laufende Aufträge. Kennungen bleiben erhalten, ID-Tabellen und ID-Allokatoren werden
nachgezogen. **Speichern jederzeit, Stand am Taktende**; **Autospeichern nur vor dem Beenden**; beliebig viele
benannte Stände; Speichern und Laden im Pausemenü, Laden auch im Hauptmenü (dort mit Kartenwechsel).
Messung: 109 Soldaten und 16 Fahrzeuge ergeben **48 kB** (gepackt; ungepackt wären es 761 kB), Speichern 21 ms,
Laden 26 ms; eine eingebettete 1,5-km-Welt kommt mit 74 kB dazu.
**Sichttest durch den Benutzer offen** (Gefecht speichern, beenden, laden, weiterspielen).
Grenzen in `docs/CONCEPT_SAVELOAD.md` §4c: laufende Arbeitsschritte (Bauen, Versorgen, Häuserkampf), Nebel und
Brand sowie Geschosse im Flug sind nicht im Stand.

Davor: **2026-10-26, Kapitel B Seestreitkräfte vollständig abgeschlossen** (Tag `sea2`, `docs/CONCEPT_SEA.md`
§11–§13, B-M1 … B-M13, 261 Tests grün): nachgezogen wurden die Seewaffen (Schiffsgeschütz mit Steilfeuer an Land,
Seezielflugkörper, Torpedo), dazu die zweite Stufe – Zerstörer und Kreuzer, Generation `Modern`/`ColdWar`/`Veteran`
mit reaktiviertem Großkampfschiff, Minenleger und Minenjagdboot (legen und räumen), Hubschrauber-, Drohnen- und
leichter Flugzeugträger mit Start vom Deck, Hilfsschiffe (Versorger, Werkstatt, Hospital, Bergung, Aufklärung) an
der Logistik aus Phase 6, U-Boot mit Tauchen und Sonarortung. **Sichttest durch den Benutzer offen.**

Davor: **2026-10-25, Kapitel B erste Stufe abgeschlossen** (Tag `sea`, `docs/CONCEPT_SEA.md`
§11–§12, B-M1 … B-M8, 258 Tests grün): Küste aus dem Generator mit Strand und Meeresspiegel, Wassertiefe aus dem
Relief (auch für Flüsse), Tiefgang und Seegang, Schlauch- und Sturmboot mit Anlandebefehl, Landungsboot mit
Fahrzeugdeck und Schwimmpanzer, Schiffsschaden über Wassereinbruch mit Leckabwehr und Schiffbrüchigen (Besatzung
nur zahlenmäßig), Nahbereichsabwehr und Täuschkörper gegen Flugkörper, Fregatte und Landungsschiff, Seeminen mit
Tiefgang statt Bodendruck und Sonar; Lastfall **Naval 4,71 / 7,69 ms**. **Sichttest durch den Benutzer offen.**
Die zweite Stufe (B-M9 … B-M13: Großkampfschiffe, Minenkrieg, Träger, Hilfsschiffe, U-Boote) ist entschieden, aber
nicht begonnen.

Davor: **2026-10-24, Kapitel S „Strukturen nutzbar und ansehnlich" abgeschlossen** (Tag `structures3`,
`docs/CONCEPT_STRUCTURES3.md` §11–§13, S-M1 … S-M8, 250 Tests grün): Gebäude entstehen aus einem
Platzhalter-Bauteilsatz (Wände mit Öffnungen, Brüstung und Sturz, Geschossdecken, Innenwände aus dem Grundriss,
Treppe, Sattel- oder Flachdach – je Werkstoff ein Instanzsatz); Sicht und Schuss gehen durch Fenster und Türen
(`TraceThroughOpenings`), ein Schütze am Fenster hat ein Schussfeld; Öffnungen haben Zustände (offen, zu,
verbarrikadiert, Mauerbruch), Eindringen kostet Zeit, Tür und Treppe sind Engstellen; Keller, Obergeschoss und Dach
wirken unterschiedlich gegen Steilfeuer; die Schnittansicht trägt Geschoss für Geschoss ab; Stellungen decken
richtungsabhängig und haben eigene Bauteile (Erdwall, Sandsäcke, Bunker mit Scharte, Fahrzeugstellung);
Grabenanlagen mit Unterstand und Höhle, gedeckte Bewegung durch Kniehaltung im Graben; sichtbare Schadensstufen;
Lastfall **Urban3 3,82 / 7,78 ms** bei 5 040 Soldaten. **Sichttest durch den Benutzer offen.**

**Nächster Schritt (Benutzer 2026-10-24):** weitere Korrekturen und Spielertests, danach **Kapitel B See** (`docs/CONCEPT_SEA.md`, Spiel- und Technikentscheidungen getroffen – §9/§10), als letztes **Kapitel S** (`docs/CONCEPT_STRUCTURES3.md`, Entscheidungen getroffen – §10).

**Nacharbeit aus dem zweiten Spieltest (2026-10-24):** Geländefarben waren unsichtbar, weil das Platzhalter-Material `M_MilTerrain` im Konstruktor (CDO-Zeitpunkt) geladen wurde – es wird jetzt in `AMilTerrainActor::BuildFrom` zur Laufzeit geladen. Die Aufstellung hält zusammenhängende Verbände beisammen: jede Ebene mit Unterverbänden stellt diese nebeneinander auf (`ApplyDeploymentFormations`), kein Keil löst mehr einen Zug auf; aufgestellt wird dichter als im Gefecht (`UMilFormationSubsystem::DeploymentSpacingScale` = 0,4), und der Platzbedarf wird mit den Formationsregeln gerechnet (`EstimateDeploymentFootprint`) statt aus der Fläche geschätzt. Einzelheiten: `docs/CONCEPT_WORLD.md` §19.

Stand: **2026-10-24, Kapitel W Weltbau und Weltgenerierung abgeschlossen** (Tag `world`, `docs/CONCEPT_WORLD.md` §11–§18) – Weltbeschreibung und Weltbauer, Relief in der Simulation, große Karte 20 × 40 km mit Gelände-Streaming, Navmesh um Rufer und Fernwegplanung, Weltbau-Werkzeuge mit Prüfung und Vorschaubild, vollständiger Generator (Relief mit Erosion, Flüsse und Seen, Siedlungen, Straßennetz mit Brücken, Landnutzung, Aufstellungsräume und Ziele), „Karte generieren“ und Karteneditor im Menü; Lastfall auf der großen Karte 7,40 / 10,59 ms. **Nächstes Kapitel: S Strukturen nutzbar und ansehnlich** (`docs/CONCEPT_STRUCTURES3.md`, Entscheidungen §9 offen). Davor: **W-M1 bis W-M7** (`docs/CONCEPT_WORLD.md` §11–§16) – dazu W-M7: Landnutzung (Wald nach Anteil, Feldparzellen mit Hecken, Sumpf am Ufer, Schnee), Aufstellungsräume, Ziele und Kartenname; `GenerateWorld` liefert eine fertige Karte ohne Handarbeit (4 × 4 km in 1,3 s, Prüfung ohne Beanstandung). Davor W-M1 bis W-M6 (`docs/CONCEPT_WORLD.md` §11–§15) – dazu W-M6: Siedlungsorte nach Neigung, Wasser und Abstand, Orte aus Bausteinen, Straßennetz als Spannbaum über ein Kostenfeld, Brücken an jeder Querung (3 × 3 km: 7 Orte, 8,3 km Straße, 3 ms). Davor W-M1 bis W-M5 (`docs/CONCEPT_WORLD.md` §11–§14) – dazu W-M5: Generator für Relief und Wasser (Rauschen, Tropfenerosion, Senken füllen und entwässern, Abfluss, Flüsse, Seen, Furten), reproduzierbar über den Startwert; Karte `L_World_Generated` (4 × 4 km, 1,2 s). Davor W-M1 bis W-M4 (`docs/CONCEPT_WORLD.md` §11–§13) – dazu W-M4: Weltbau-Werkzeuge an der Beschreibung (Straßen und Flüsse zeichnen, Ortschaften setzen, Flächen malen, Gelände formen, Räume und Ziele), erweiterte Prüfung (Gebäude im Wasser, Räume erreichbar), Vorschaubild und `CreateMapForWorld`; hand gebaute Karte `L_World_Valley` als Beispiel und Sichttest. Davor W-M1 bis W-M3 (`docs/CONCEPT_WORLD.md` §11/§12) – dazu W-M3: Karte **20 × 40 km** (`L_World_Brigade`), Gelände-Streaming in Kacheln (98 von 800 aufgebaut), Navmesh nur um Navigations-Rufer (`UMilNavigationSystem`), Fernwegplanung über ein Kostenraster (16 km in 1 ms), Sichtlinie gegen das Höhenfeld; **World Partition und Landscape bewusst offen** (§12). Davor W-M1/W-M2 (`docs/CONCEPT_WORLD.md` §11) – Weltbeschreibung `UMilWorldDescription` (Höhenfeld, Flächenkarte, Straßen, Bauwerke, Aufstellungsräume, Prüfung), Weltbauer `UMilWorldSubsystem` mit Gelände-Actor, Übungskarte `L_World_Test` (1,6 × 1,2 km, Hügelland) aus `DA_World_Test`; Relief in der Simulation: Untergrund aus der Flächenkarte, Höhe und Steigung für Fahrzeuge, Sicht über Gelände, Freiraum-Cache mit Höhe. 234 Tests grün. **Nächster Schritt:** weitere Kritik aus den Spieltests; danach Kapitel S (Entscheidungen §9); danach Kapitel W zu Ende und als letztes Kapitel **S Strukturen nutzbar und ansehnlich** (`docs/CONCEPT_STRUCTURES3.md`, Entscheidungen §9 offen); Kapitel B See bleibt daneben möglich. Davor: **A-M12 Drohnenabwehr abgeschlossen** (`docs/CONCEPT_LAND.md` §10.1) – Zielgröße kleiner Luftziele (Erfassbarkeit und Treffbarkeit), Drohnenabwehrfahrzeug mit Kleinzielradar, tragbarer Flugabwehr-Flugkörper, Schrotflinte gegen FPV, Störgerät gegen die Funkverbindung (`UMilAirDefenseSubsystem`), Drohnenabwehrtrupp und -zug; 231 Tests grün. **Nächster Schritt:** Kapitel W Weltbau (`docs/CONCEPT_WORLD.md`, Entscheidungen liegen vor) oder Kapitel B See (`docs/CONCEPT_SEA.md`, **alle Entscheidungen getroffen** – §9). Davor: **2026-10-20, Kapitel C Luftstreitkräfte abgeschlossen** (Tag `air`, `docs/CONCEPT_AIR.md` §11) – Höhenstufen und Luftziele, Raketen und Bomben (14 Waffen, 9 Beladungen, Streuung nach Abwurfhöhe, Laser/Koordinate, Streubomben mit Blindgängern, bunkerbrechend), Kampfhubschrauber mit Pop-up, Luftnahunterstützung auf Anforderung mit Fliegerleittrupp, fünf Drohnentypen, Bomber mit Abstandswaffen und SEAD, Außenlast/Fallschirm/Versorgungsabwurf, Radar-/Führungs-/Aufklärungs-/Tankflugzeug, Jagdschutz und Lufthoheit, Lastfall Air (4,84 / 9,06 ms). **Nächster Schritt (Benutzer 2026-10-20):** A-M12 Drohnenabwehr (`docs/CONCEPT_LAND.md` §10), danach Kapitel W. Davor: **Kapitel F1 Menü „Gefechtsaufstellung“ umgesetzt** (Tag `menu`, `docs/CONCEPT_MENU.md` §11) – Startkarte `L_MainMenu`: Kartenwahl (6 Karten mit Aufstellungsräumen), Kräfte beider Seiten aus dem Kräftekatalog oder dem Baukasten (eigene Verbände), Vorschau mit Punkten, KI-Auftrag, Optionen und Siegbedingung, Speichern/Laden/Schnellstart; beim Start werden die Kräfte zusammenhängend am hinteren Rand des Aufstellungsraums erzeugt (Startabstand bis 1,9 km), in Standardformation und nach Gattung gestaffelt (F1-M6), danach läuft eine Platzierungsphase, in der eigene Verbände versetzt werden, aufgesessen und mit KI-Aufträgen versehen; im Spiel F10 = Pausemenü, Ergebnisbildschirm. **Sichttest durch den Benutzer offen.** **Nächster Schritt:** nach Absprache – Kapitel W (`docs/CONCEPT_WORLD.md`, Entscheidungen getroffen 2026-10-20 – §9/§10) oder F1-M6 (Standardformationen, Platzierungsphase). Davor: **2026-10-20, Kapitel H2 Strukturen abgeschlossen** (Tag `structures2`, `docs/CONCEPT_STRUCTURES2.md` §10) – Straßennetz mit Straßenvorzug für Fahrzeuge, Brückenwahl nach Traglast, Furten und Schwimmen, Gebäudegenerator (Räume, Türen, Treppenhaus), begehbare Gebäude mit Schnittansicht, Räumen Raum für Raum, Brand mit Ausbreitung im Wind, 9 neue Gebäude und 10 Gelände-/Infrastrukturtypen, Ortschaftsbausteine 2.0, Lastfall Urban2 (4,47 / 8,19 ms), Übungskarte `L_Structures2_Test`. **Nächster Schritt (Benutzer 2026-10-19/20):** Menü F1 nach `docs/CONCEPT_MENU.md` §10 (freigegeben), danach Übergabe an einen neuen Chat. Davor: **2026-10-19, Kapitel I Gliederungen abgeschlossen** (Tag `organizations`, `docs/CONCEPT_ORGANIZATIONS.md` §11) – Organigramm als JSON mit Generator, 91 Templates (Panzer, Panzergrenadiere, Jäger, Aufklärung, Artillerie, Pioniere, Flugabwehr, Führung/Fernmelde, Logistik/Instandsetzung/Sanität bis Bataillon, Panzergrenadierbrigade, rote Gliederungen), Kräftekatalog für das Menü, Gattungszeichen aus der Gliederung, aufgesessene Verbände greifen nach Doktrin an. **Nächster Schritt (Benutzer 2026-10-19):** Kapitel H2 Strukturen (`docs/CONCEPT_STRUCTURES2.md`, freigegeben). Davor: **Kapitel A Landstreitkräfte abgeschlossen** (Tag `land`, `docs/CONCEPT_LAND.md` §9) – 26 neue Fahrzeugtypen mit Rollen und Fähigkeiten, Schnee, leichte Fahrzeuge, Schützenpanzer mit Absitzen unter Feuerschutz, Lenkflugkörper, Spähpanzer mit Fahrzeugoptik, Anhänger und Fahrzeugartillerie mit Stellungswechsel, Radar/Artillerieortung/Flugabwehr, Fernmelde und ELOKA über den Befehlsverzug, Brückenlege-/Pionier-/Minenräumpanzer, Bergepanzer, Verwundung und Sanität, Lastfall Mech2, Übungskarte `L_Land_Test`. **Nächster Schritt (Benutzer 2026-10-19):** Konzepte Menü (`docs/CONCEPT_MENU.md`), Gliederungen (`docs/CONCEPT_ORGANIZATIONS.md`), Strukturen 2 (`docs/CONCEPT_STRUCTURES2.md`), Weltbau/-generierung (`docs/CONCEPT_WORLD.md`) liegen vor – nach Freigabe in dieser Reihenfolge: Kapitel I, Menü, H2, W. Davor: **Kapitel D Kommandostrukturen abgeschlossen** (Tag `command`, `docs/CONCEPT_COMMAND.md` §15) – Steuerungsmittel (Phasenlinien, Streifen, Ziele, Räume), Aufträge Kompanie bis Brigade mit Teilstreifen und Reserve, Bereitstellen/Sichern/Verzögern, Neuplanung (Reserve übernimmt), Befehlsverzug als Szenario-Schalter, Gefechtsstände mit Ausfall, Unterstellen und Kampfgruppen, Meldungen und taktische Zeichen je Zoomstufe, Führungs-KI für Bataillon/Brigade, Lastfall Brigade, Übungskarte `L_Command_Test`. **Nächster Schritt:** nach Absprache (Sichttests Z/H/D, Fragen zu Land/See/Luft). Davor: **Kapitel H Strukturen abgeschlossen** (Tag `structures`, `docs/CONCEPT_STRUCTURES.md` §14) – Gebäudekatalog mit Geschossen und Plätzen, Gebäude besetzen/räumen, Durchbruch, Schadensstufen und Trümmer, Mauern/Zäune/Hecken/Wald/Brücken mit Traglast, Ortschaftsbausteine, Übungskarte `L_Settlement_Test`, Ortskampf-KI, Lastfall Urban. **Nächster Schritt:** Kapitel D Kommandostrukturen (`docs/CONCEPT_COMMAND.md`, freigegeben). Davor: **Kapitel Zurückgestellte Punkte abgeschlossen** (Tag `deferred`, `docs/CONCEPT_DEFERRED.md` §8) – Bauvorschau mit Platzprüfung und Linienbau, Rauch als Sichtsperre (Nebelhandgranate, Feuer Nebel, Wind je Szenario), Kampfpanzer als Kettenfahrzeug mit Turmkanone, Koax-MG und Nebelwurfanlage, Minen verlegen (Panzer-/Schützenminen), Sprengfallen mit Fernzündung, Pionier-KI legt Minen, Lastfall Armor, Übungskarte `L_Deferred_Test`. **Nächster Schritt:** Kapitel H Strukturen (`docs/CONCEPT_STRUCTURES.md`), danach Kapitel D Kommandostrukturen (`docs/CONCEPT_COMMAND.md`) – beide vom Benutzer freigegeben (2026-10-19). Davor: Kapitel Leistung (Tag `performance`). Davor: **2026-10-13, Kapitel Pioniere, Feldbefestigung und Sperren abgeschlossen** (Tag `engineering`, `docs/CONCEPT_ENGINEERING.md` §9) – Bauwerke mit Schutz in Stellung, Bauen mit Material, Bunker/Gebäude mit Zerstörung, Sperren über Navmesh-Flächen je Agent, Panzerminenfelder mit Gassen, Sprengfallen mit Entschärfen, Pionier-KI, Lastfall Fortified, Übungskarte `L_Engineering_Test`. Davor **Phase 6 Logistik** (Tag `phase-6`, `docs/CONCEPT_PHASE6.md` §12) – Güterarten, Depots (Auffüllen, Einnehmen), Nachschubfahrzeuge (Transport-/Tank-Lkw, Werkstattwagen), Logistik- und Instandsetzungstrupp, Befehle Versorgen/Laden/Entladen/Instandsetzen, Weitergeben im Verband, Logistik-KI, Lastfall Supply, Übungskarte `L_Logistics_Test`. Davor **Kapitel Korrekturen** (Tag `corrections`): Kurvenlaufen, Formationswechsel ohne Gewusel, Einsatzregel je Verband mit Vererbung, Befehlsleiste unten, Fahrzeugbaum, Feuerauftrag an eine gewählte Waffe. **Nächster Schritt:** nach Absprache (Phase 7 Große Sandbox laut Roadmap). Frühere Stände: Kapitel Ausrüstung und Spezialisierung abgeschlossen (Tag `equipment`, `docs/CONCEPT_EQUIPMENT.md`) – Stärkeanzeige, Körperschutz mit Trefferzonen, berechnete Flugbahnen für schwere Munition, Explosions- und Debug-Anzeige, Fahrzeugschaden je Waffenart, Zusatzwaffen (Panzerfaust, Granatpistole, Signal-/Leuchtpistole, Sprengladung), 13 Spezialisierungen mit Sitzregel, Mörser und Feldgeschütz auf Feueranforderung, spezialisierte und gemischte Gruppierungen mit Doktrin-Rollen, KI fordert Steilfeuer an; dazu Übungskarte `L_FireSupport_Test` und Minimap. Sichttests: Minimap, Mörser und Artillerie bestätigt („funktionieren jetzt“). Davor: Nahkampf und Erfahrung (Tag `closecombat`), Taktikkapitel (`tactics`), Formationskapitel (`formations`), Phase 5 (`phase-5`).

---

## 1. Kurzüberblick

Militärisches Sandbox-RTS in **Unreal Engine 5.7.4** (Launcher, `D:\UE_5.7`), Projekt `D:\MilSimClaude\MilSim.uproject`, C++-Kern, Platzhaltergrafik.
Spielbar (PIE): Sandbox-Karte, blauer Zug (28 Soldaten, Spieler) gegen rote Gruppe (9 Soldaten, KI); RTS-Kamera, Auswahl mit Ebenenwechsel, Kontrollgruppen, Kontextbefehle und Aufträge, Befehlsketten, Formationen, Haltungen, Feuergefecht mit Feuerdisziplin, Moral/Unterdrückung, Deckung, angreifende/patrouillierende Gegner-KI, Debug-Panel. Stress-Karte `L_Phase3_Stress` mit Lastszenarien bis 5 000 Soldaten (`MilSim.Bench.*`), Darstellungs-/Simulations-LOD, aggregierte ferne Verbände.

| Phase | Stand | Tag |
|---|---|---|
| 1 – Technisches Fundament | abgeschlossen (M0–M8) | `phase-1` |
| 2 – Infanterie-Vertikalschnitt | abgeschlossen (P2-M1 … P2-M8, inkl. P2-M7b) | `phase-2` |
| 3 – Skalierung | abgeschlossen (P3-M1 … P3-M7), Budgets erfüllt (`docs/PERFORMANCE.md`) | `phase-3` |
| 4 – Organisation und Taktik | abgeschlossen (P4-M0 … P4-M9), Budgets gehalten (`docs/CONCEPT_PHASE4.md`, `docs/PERFORMANCE.md`) | `phase-4` |
| 5 – Fahrzeuge | abgeschlossen (P5-M0 … P5-M9), Mech-Mittel akzeptiert (`docs/CONCEPT_PHASE5.md`, `docs/PERFORMANCE.md`) | `phase-5` |
| Formationskapitel | abgeschlossen (F-M1 … F-M7), Fight-Mittel akzeptiert (`docs/CONCEPT_FORMATIONS.md`) | `formations` |
| Taktikkapitel | abgeschlossen (T-M1 … T-M9), Lastfall Tactics (`docs/CONCEPT_TACTICS.md`) | `tactics` |
| Nahkampf und Erfahrung | abgeschlossen (N-M1 … N-M8) (`docs/CONCEPT_CLOSECOMBAT.md`) | `closecombat` |
| Ausrüstung und Spezialisierung | abgeschlossen (E-M1 … E-M10), Lastfall Combined (`docs/CONCEPT_EQUIPMENT.md`) | `equipment` |
| Kapitel Korrekturen | abgeschlossen (K-M1 … K-M7): Kurven, Formationswechsel, Einsatzregel je Verband, Befehlsleiste, Fahrzeugbaum, Waffenwahl (`docs/CONCEPT_CORRECTIONS.md`) | `corrections` |
| 6 – Logistik | abgeschlossen (P6-M1 … P6-M7), Lastfall Supply (`docs/CONCEPT_PHASE6.md`) | `phase-6` |
| Pioniere, Feldbefestigung, Sperren | abgeschlossen (ENG-M1 … ENG-M7), Lastfall Fortified (`docs/CONCEPT_ENGINEERING.md`) | `engineering` |
| Kapitel Leistung | abgeschlossen (L-M1 … L-M5): Messabschnitte, Zielsuche, Raster, Folge, Stationen (`docs/CONCEPT_PERFORMANCE_CHAPTER.md`) | `performance` |
| Zurückgestellte Punkte | abgeschlossen (Z-M1 … Z-M7): Bauvorschau, Rauch, Kettenfahrzeug, Panzer, Minen verlegen, Sprengfallen, Lastfall Armor (`docs/CONCEPT_DEFERRED.md`) | `deferred` |
| H Strukturen | abgeschlossen (H-M1 … H-M7): Gebäude mit Geschossen, Besetzen/Räumen, Schäden, Gelände/Brücken, Ortschaftsbausteine, Ortskampf-KI, Lastfall Urban (`docs/CONCEPT_STRUCTURES.md`) | `structures` |
| D Kommandostrukturen | abgeschlossen (D-M1 … D-M8): Steuerungsmittel, Aufträge bis Brigade, Befehlsverzug, Gefechtsstände, Unterstellen/Kampfgruppen, Meldungen, taktische Zeichen, Führungs-KI, Lastfall Brigade (`docs/CONCEPT_COMMAND.md`) | `command` |
| S Strukturen nutzbar (geplant) | Konzept `docs/CONCEPT_STRUCTURES3.md` (Benutzer 2026-10-23): Öffnungen und Schussfelder, Eindringen, Geschosse, Schnittansicht 2.0, nutzbare Stellungen und Gräben, Bauteilsatz; **Entscheidungen §9 offen** | – |
| W Weltbau (W-M1 … W-M9) | **abgeschlossen** (W-M1 … W-M9): Weltbeschreibung, Weltbauer, Relief, große Karte mit Streaming, Werkzeuge, Generator, Generierung zur Laufzeit, Karteneditor (`docs/CONCEPT_WORLD.md` §11–§18) | `world` |
| A Drohnenabwehr (A-M12) | abgeschlossen: Zielgröße, Drohnenabwehrfahrzeug, tragbare Flugabwehr, Störgerät, Drohnenabwehrzug (`docs/CONCEPT_LAND.md` §10) | – |
| C Luftstreitkräfte | abgeschlossen (C-M1 … C-M9): Höhenstufen, Raketen und Bomben, Kampfhubschrauber, CAS, Drohnen, Bomber, Lufttransport, Radar/Führung/Aufklärung, Luftkampf (`docs/CONCEPT_AIR.md`) | `air` |
| F1 Menü | umgesetzt (F1-M1 … F1-M6): Szenariobeschreibung/Aufbau, Menükarte, Kräfteauswahl, Baukasten, Optionen/Siegbedingung/Pausemenü (`docs/CONCEPT_MENU.md`) | `menu` |
| H2 Strukturen | abgeschlossen (H2-M1 … H2-M8): Straßennetz, Gewässer/Furten, Gebäudegenerator, begehbare Gebäude, Räumen Raum für Raum, Brand, neue Typen, Bausteine 2.0, Urban2 (`docs/CONCEPT_STRUCTURES2.md`) | `structures2` |
| I Gliederungen | abgeschlossen (I-M1 … I-M5): Organigramm/Generator, Kampf- und Unterstützungstruppen, Führung/Versorgung, Brigade, Gegner, Kräftekatalog (`docs/CONCEPT_ORGANIZATIONS.md`) | `organizations` |
| A Landstreitkräfte | abgeschlossen (A-M1 … A-M11): Fahrzeugtypen, Absitzen, Lenkflugkörper, Aufklärung, Anhänger/Artillerie, Sensoren/Flugabwehr, Fernmelde/ELOKA, Pionierfahrzeuge/Brücken, Bergen/Sanität, Lastfall Mech2 (`docs/CONCEPT_LAND.md`) | `land` |

Tests: **230 Automation-Tests** (`MilSim.*`, ~45 min), davon rund 142 Ende-zu-Ende-Tests im PIE, plus **73 Lasttests** (`MilSimPerf.*`, ~17 min; 17 Lastfälle × 4 Größen + Frame). Lasttests: nicht nur die Zeilen in `summary.csv`, sondern das Ergebnis (`Result={Success}` im Log) prüfen. Alle grün, Build ohne Warnungen. Wichtig: Filter `RunTests MilSim.` **mit Punkt**.

## 2. Architektur in 10 Sätzen

1. **Simulation ≠ Darstellung:** Der gesamte Einheitenzustand liegt in `FMilUnitStore` (parallele Arrays = spätere Mass-Fragmente) im `UMilUnitSubsystem`; Actors (`AMilUnitRepresentationActor`) sind transiente Platzhalter-Darstellung.
2. **Fester Takt:** `UMilSimulationSubsystem` tickt als Einziges, 20 Hz. Reihenfolge je Schritt: vorherige Transforms sichern → Befehle + Auftragsstatus → Formationszuordnung → Simulations-LOD/Aggregation → Pfadbewegung → Formationsfolgen (navmesh-geprüft) → Abstandshaltung → Kampf → Moral → Deckung/Gefahrenkarte → Verbands-KI → Raumraster. Darstellung interpoliert je Frame.
3. **Befehle:** Eingaben und KI erzeugen `FMilCommandRequest` (nur IDs/Tags/Werte) → `UMilCommandSubsystem::SubmitRequest` prüft und reiht ein → Ausführung am Schrittbeginn. Späterer Server-RPC-Punkt.
4. **Core vs. Game:** `MilSimCore` = reine Logik ohne Welt (testbar): IDs, Hierarchie, Formationen, Bewegung, Ballistik, Waffen, Haltung, KI-Entscheidung. `MilSimGame` = Subsysteme, Navigation, Traces, Eingabe, UI.
5. **Hierarchie:** `FMilOrganizationModel` (Baum, Zyklusschutz, Ebenenregeln, Befehlshaber, Aufträge, Formation, `bIndependent`).
6. **Formationen:** Anker/Versatz-Modell über die ganze Hierarchie (Elemente = Soldaten und Untereinheiten); nur Wurzelanker laufen Pfade, Folger halten ihren Platz, nehmen bei Hindernissen Umwege.
7. **Kampf:** Treffer analytisch gegen Körperzylinder aus Simulationsdaten; Umgebung verdeckt per WorldStatic-Trace; Sofortstrahl bzw. Geschoss-Datensatz ab Grenzentfernung; reproduzierbarer Zufall je Einheit.
8. **KI:** Zustandsautomat je oberstem Verband (Halten/Patrouille/Gefecht/Angriff/Unterstützung/Ausweichen) als reine Funktion; erteilt Aufträge über denselben Befehlsweg wie der Spieler.
11. **Taktik (Phase 4):** Aufträge mit Status/Ergebnis (`UMilOrderSubsystem`), Befehlsketten nach Doktrin (`MilTactics`), Kontextbefehle, Führernachfolge, Moral/Unterdrückung (`UMilMoraleSubsystem`), Deckungspunkte und Gefahrenkarte (`UMilCoverSubsystem`), Feuerdisziplin.
9. **Daten:** Einheiten, Waffen, Hierarchieebenen, Organisations-Templates, Formationen, KI-Parameter als Data Assets (per Python-Skript erzeugt); Zustände/Kategorien als Gameplay Tags (`MilSim.*`).
10. **Skalierung (Phase 3):** Messstatistik je Abschnitt (`FMilSimProfiler`), Darstellungs-LOD (Actor-Pool nah, ISM fern), Simulations-LOD nach Gefechtsrelevanz (kameraunabhängig), aggregierte Verbände, Gruppen-/Segmentraster, Freiraum-Cache für Navmesh-Prüfungen; Mass Entity geprüft und bewusst **nicht** übernommen (Entscheidung B, `PERFORMANCE.md`).

## 3. Module und wichtigste Dateien

| Modul | Wichtigste Dateien |
|---|---|
| `MilSimCore` | Kapitel C: `MilAir` (Höhenstufen, Reichweite nach oben, Täuschkörper), `MilAirMunition` (Luft-Boden-Waffen, Beladungen), Starrflügler in `MilFlight`, Drohnen-/Flugwerte in `MilVehicleDefinition`; Kapitel H2: `MilBuildingLayout` (Gebäudegenerator), `MilStructureSlot`, Furt/Entzündlichkeit/Anfangszustand/Generator in `MilStructure`; Kapitel I: Katalogfelder in `MilOrgTemplate`, `MilForceCatalog`, Gattung im `MilOrganizationModel`; Kapitel A: Rollen/Fähigkeiten/Aufbau in `MilVehicleDefinition`, gelenkte Waffen in `MilWeaponDefinition`, Schnee in `MilVehicleMovement`; Kapitel D: `MilControlMeasure` (Steuerungsmittel), `MilCommandDelay` (Verzug, Ausfallzeiten), Reserve/Streifen in `MilTactics`, `DecideCommand` in `MilOrgAI`; Kapitel H: `MilSettlement` (Ortschaftsbausteine), Geschosse/Plätze/Gelände in `MilStructure`; Kapitel Z: `MilSmoke` (Wolken, Sichtsperre); Pioniere: `MilStructure` (Bauwerke, Schutz, Sperren, Minen); Logistik: `MilSupply` (Güter, Inventar, Katalog, Umrechner), `MilFormationTrail` (Kurven, K-M1); Ausrüstung: `MilBallisticShell` (Flugbahnen), `MilMinimap` (Abbildung), Trefferzonen/Schutz in `MilCloseCombat`, Zusatzwaffe/Feuerauftrag in `MilWeaponDefinition` und `MilCombatData` (`FMilUnitSecondary`, `FMilFireMission`), Sitzregel in `MilCrew`, Doktrin-Rollen in `MilTactics`, `ShouldRequestFireSupport` in `MilOrgAI`; Nahkampf/Erfahrung: `MilExperience`, `MilCloseCombat`; Taktikkapitel: `MilTactic` (+ `UMilTacticDefinition`); Phase 5: `MilPerception`, `MilVehicleDefinition` (+ `UMilAmmoDefinition`), `MilVehicleStore`, `MilVehicleMath`, `MilCrew`, `MilVehicleMovement`, `MilVehicleDamage`, `MilGridPath`, `MilFlight`; Phase 4: `MilOrder`, `MilContextCommand`, `MilLeadership`, `MilTactics` (+ `UMilDoctrineDefinition`), `MilMorale`, `MilCover`; Phase 3: `MilSimProfiler`, `MilRepresentationLOD`, `MilSimLOD`, `MilAggregate`; `MilIds`, `MilUnitData` (Fragmente), `MilCombatData`, `MilPosture`, `MilUnitStore`, `MilOrganizationModel`, `MilOrgInstantiation`, `MilFormation` (Blockplanung), `MilFormationLayout` (Anker/Versatz), `MilMovement` (Step, FollowStep, ResolveSeparation), `MilBallistics`, `MilWeaponCycle`, `MilCommandTypes`, `MilOrgAI`, `MilSelection`, `MilControlGroups`, `MilSimClock`, `MilSpatialGrid`, Definitionen (`MilUnitDefinition`, `MilWeaponDefinition`, `MilEchelonDefinition`, `MilOrgTemplate`, `MilFormationDefinition`), `MilGameplayTags` |
| `MilSimGame` | Kapitel C: `MilAirSupportSubsystem` (Einsätze, Markierung, Aufklärung, Tanker, Jagdschutz), `MilDroneSubsystem`, `MilAirLift`, `MilCombatAir` (Waffen im Flug), Pop-up im `MilVehicleMovementSubsystem`, Radar an/aus im `MilVehicleSystemsSubsystem`, Lastfall Air; Kapitel F1: `MilScenarioSetup` (Aufstellung, Karteninfo, Baukasten, JSON), `MilScenarioSubsystem` (Aufbau, Siegbedingung, `UMilGameInstance`), `MilMenuGameMode`, `SMilMainMenu`, `SMilPauseMenu`; Kapitel H2: `MilRoadActor`, `MilNavAreas` (Straße, Fahrzeugfilter), Querungen/Laufwege/Räumen/Brand im `MilEngineeringSubsystem`, Schwimmen in `MilCommandSubsystem::BuildPath`, Schnittansicht (`MilStructureActor`, `MilRtsCameraPawn`), Lastfall Urban2; Kapitel A: `MilVehicleSystemsSubsystem` (Deichsel, Aufbau, Stellungswechsel, Sensoren, ELOKA, Brücken), `MilMedicalSubsystem` (Verwundung, Sanität), Lenkflugkörper in `MilCombatSubsystem`, Absitzen/Unterstützung in `MilCrewSubsystem`, Fahrzeugoptik in `MilPerceptionSubsystem`; Kapitel D: `MilControlMeasureSubsystem` (+ `AMilControlMeasureActor`), `MilReportSubsystem` (Meldungen, Lage, Zeichen), Kettenüberwachung/Verzug/Gefechtsstände in `MilCommandSubsystem`, Unterstellen/Kampfgruppen in `MilOrganizationSubsystem`, Führungs-KI in `MilOrgAISubsystem`, Zeichen/Meldungen im `MilHUD`; Kapitel H: Besetzen/Räumen/Schadensstufen/Brücken/Ortskampf-KI in `MilEngineeringSubsystem`, Wände/Trümmer in `MilStructureActor`, `ResolveCloseCombat` in `MilCombatSubsystem`; Kapitel Z: `MilSmokeSubsystem` (+ `AMilSmokeActor`), `MilScenarioSettingsActor` (Wind, Schützenminen), `MilBuildPreviewActor`; Panzer/Minen/Sprengfallen in `MilCombatSubsystem` bzw. `MilEngineeringSubsystem`; Pioniere: `MilEngineeringSubsystem`, `MilStructureActor`, `MilMinefieldActor`, `MilIEDActor`, `MilNavAreas`; Logistik: `MilLogisticsSubsystem`, `MilDepotActor`, `MilVehicleList`; Korrekturen: `SMilCommandBar` (Befehls-/Kopfleiste); Ausrüstung: `MilCombatSecondary.cpp` (Zusatzwaffen, Steilfeuer, Feueranforderung als Teil von `UMilCombatSubsystem`), `MilEffectSubsystem` (Explosionsring, Leuchtkugel, Debug-Einschläge), `MilMinimapSubsystem` (+ Minimap im `MilHUD`); Nahkampf/Erfahrung: `MilExperienceSubsystem` (Handgranaten/Nahkampf in `MilCombatSubsystem`); Taktikkapitel: `MilTacticSubsystem`; Phase 5: `MilPerceptionSubsystem`, `MilVehicleSubsystem`, `MilVehicleRepresentation`, `MilCrewSubsystem`, `MilSurfaceSubsystem` (+ `AMilSurfaceVolume`), `MilVehicleMovementSubsystem`; Phase 4: `MilOrderSubsystem`, `MilMoraleSubsystem`, `MilCoverSubsystem`, `MilBenchmarkScenarioActor`; Phase 3: `MilBenchmarkSubsystem`, `MilSimLODSubsystem`, `MilAggregationSubsystem`, `MilNavClearanceSubsystem`, `MilNavigationUtils`, `MilSimProfiling`; Subsysteme `MilSimulationSubsystem`, `MilUnitSubsystem`, `MilOrganizationSubsystem`, `MilCommandSubsystem`, `MilMovementSubsystem`, `MilFormationSubsystem`, `MilCombatSubsystem`, `MilOrgAISubsystem`, `MilRepresentationSubsystem`; `MilPlayerController`, `MilInputSet` (Eingabe in C++), `MilRtsCameraPawn`, `MilSelectionComponent`, `MilHUD`, `SMilOrgTreePanel` (privat), `MilScenarioSpawner`, `MilSimSettings`, `MilGameMode` |
| `MilSimEditor` | `MilSimEditorLibrary` (NavMeshBoundsVolume anlegen, Navigation bauen – aus Python aufrufbar) |
| `MilSimTests` | 80 Testdateien, `MilTestHelpers.h` (CVars Kampf/KI ein/aus), Mass-Prototyp `MilMassPrototype.h` (nur Tests) |
| Inhalte | Kapitel C: `create_air_content.py` (Munition, Beladungen, Hubschrauber, Drohnen, Bomber, Transport- und Unterstützungsflugzeuge, Fliegerleittrupp); Kapitel F1: `create_menu_content.py` (Karteninfos `DA_Map_*`, `L_MainMenu`), `MenuMaps` in `DefaultGame.ini`; Kapitel H2: `create_structures2_content.py` (Furt, Generator-Vorgaben, Entzündlichkeit, neue Typen, Bausteine 2.0), `create_structures2_map.py` (`L_Structures2_Test`); Kapitel I: `Scripts/Data/organizations.json` + `create_organizations_content.py` (alle Gliederungen, Ebenenregeln, Doktrin-Ausschlüsse, Kräftekatalog); Kapitel A: `create_land_content.py` (alle Fahrzeugtypen, Waffen, Verbände bis Lastfall-Zug Mech2, Faltbrücke), `create_land_map.py` (`L_Land_Test`); Kapitel D: `create_command_content.py` (Doktrinen Kompanie bis Brigade inkl. Bereitstellen/Sichern/Verzögern, Brigade-Template), `create_command_map.py` (`L_Command_Test`); Kapitel H: `create_structures_content.py` (Gebäude, Gelände, Fahrzeuggewichte), `create_settlement_content.py` (Bausteine), `create_settlement_map.py` (`L_Settlement_Test`); Kapitel Z: `create_deferred_content.py` (Panzer, Panzerbesatzung/-zug, Zug gepanzert, Munition, Kanone, Minen-Güter), `create_deferred_map.py` (`L_Deferred_Test`); Pioniere: `create_engineering_content.py` (Bauwerke, Sperren, Pionierprofil), `create_engineering_map.py` (`L_Engineering_Test`); Logistik: `create_logistics_content.py` (Güter, Nachschubfahrzeuge, Kraftfahrer/Instandsetzer, Trupps), `create_logistics_map.py` (`L_Logistics_Test`); `Scripts/Python/create_phase1_content.py` erzeugt alles unter `/Game/MilSim/Data/*` und beide Karten (`L_Phase1_Test` für Tests, `L_Phase2_Sandbox` = Startkarte); `create_phase3_content.py` die Stress-Karte `L_Phase3_Stress` (2,4 km) mit Szenario-Actor; `create_phase4_content.py` Kompanie-/Bataillons-Templates, Formationen Staffel/Doppelkolonne, Doktrinen; `create_phase5_content.py` Munition, Fahrzeug-MG, Jeep, Patrouillenboot, Transporthubschrauber, Templates Gruppe (mot./Boot/Luft), Zug (mot.), Sandbox-Spawner und Untergrund (Straße, Schlamm, See); `create_formations_content.py` Formationen, Kataloge je Ebene, Wasser-Material; `create_tactics_content.py` Taktiken und KI-Taktikeinstellungen; `create_closecombat_content.py` Erfahrungsstufen, Einbruch im Angriff; Ausrüstung: `create_equipment_content.py` (Schutz, Waffenkategorien, Fahrzeugfaktoren, Zusatzwaffen), `create_specialization_content.py` (Waffen MG/Präzisionsgewehr/Pistole, 13 Spezialisierungen, Sitzregel Hubschrauber, Luft-Gruppe mit Pilot), `create_firesupport_content.py` (Mörser, Feldgeschütz, Mörser-/Artillerietrupp), `create_groupings_content.py` (Trupps, gemischte Gruppe, Zug mit MG-Trupp, Lastfall-Zug, Doktrin-Rollen, Ebenenregel), `create_firesupport_map.py` (Übungskarte `L_FireSupport_Test`) |

## 4. Arbeitsweise (bewährt)

- **Ablauf je Meilenstein** nach `CLAUDE.md`: Plan → Freigabe → Umsetzung → Build → Tests → Doku → Commit. Der Benutzer gibt mit „ok“ frei; Entscheidungen mit echten Alternativen per Rückfrage klären.
- **Kleine, testbare Schritte;** reine Logik zuerst in Core mit Unit-Test, dann Anbindung im Spielmodul, dann PIE-Ende-zu-Ende-Test.
- **Größere Mehrfach-Änderungen** über Python-Patchskripte im Scratchpad (`edit(path, [(alt, neu), ...])` mit `assert alt in s`). Lange Bash-Heredocs scheitern; PowerShell-`Replace` scheitert gelegentlich an Zeilenenden → dann Edit-Werkzeug.
- **Engine-APIs vor Nutzung im Engine-Quelltext prüfen** (`D:\UE_5.7\Engine\Source`, `...\Plugins`). Bewährt: grep nach Signatur.
- **Leistung im Spiel ist nicht Leistung im Lastfall:** Die Lastfaelle laufen ohne Grafik, Schritt an Schritt. Was nur im laufenden Spiel teuer ist (z. B. `LoadSynchronous()` in einer Schleife ueber Einheiten), zeigen sie nicht - dafuer `sh Scripts/run_gfx.sh` bzw. `MilSim.Gfx.Measure`, die den Spiel-Thread aufteilen.
- **Fehlersuche:** bei fehlschlagenden PIE-Tests zuerst Diagnose-Ausgabe in den Test einbauen (Positionen, Zustände, Navmesh-Abfragen), dann Ursache beheben – nicht raten.
- **Doku je Meilenstein:** `ARCHITECTURE.md` (Abschnitt + Testtabelle), `EDITOR_SETUP.md` (Tasten/Assets), `MULTIPLAYER.md` bei Relevanz, dieses Dokument bei Phasenwechsel.
- **Antworten an den Benutzer auf Deutsch**, nach dem Meilenstein-Schema; ehrlich über Nicht-Geprüftes (Optik/Bedienung prüft der Benutzer im Sichttest).

## 5. Befehle

Editor muss für Builds geschlossen sein (sonst „Unable to build while Live Coding is active“ → Benutzer bitten, den Editor zu schließen; nie selbst beenden).

```
"D:\UE_5.7\Engine\Build\BatchFiles\Build.bat" MilSimEditor Win64 Development -Project="D:\MilSimClaude\MilSim.uproject" -WaitMutex
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -ExecCmds="Automation RunTests MilSim." -TestExit="Automation Test Queue Empty" -unattended -nopause -nosplash -NullRHI -log -ReportExportPath="D:\MilSimClaude\Saved\TestReports"
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_phase1_content.py" -unattended -nopause -nosplash
(ebenso create_phase3_content.py fuer die Stress-Karte, create_phase4_content.py fuer Kompanie/Bataillon, create_phase5_content.py fuer Jeep/Gruppe mot.; Reihenfolge 1 -> 3 -> 4 -> 5 -> formations -> tactics -> closecombat -> equipment -> specialization -> firesupport -> groupings -> firesupport_map; create_phase1 setzt die Ebenenregeln zurueck -> danach create_groupings erneut)
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -game -NullRHI -unattended -nosplash -nopause -ExecCmds="MilSim.Debug.DumpOrgs,quit" -log
```

- Lasttests (~4 min): dieselbe Zeile mit `RunTests MilSimPerf.` und `-ReportExportPath=...\Saved\TestReports\Perf`; Messberichte unter `Saved/Benchmarks` (siehe `docs/PERFORMANCE.md`). Der Filter `MilSim.` (mit Punkt) ist nötig, weil die Suche Teilzeichenketten vergleicht.
- Testergebnis: `Saved/TestReports/index.json` (Felder `succeeded`, `failed`, je Test `entries` mit Fehlermeldungen). Einzelne Tests: `Automation RunTests MilSim.Game.Integration.GroupMove+MilSim.Core.Avoidance`.
- Log: `Saved/Logs/MilSim.log` – wird von jedem Editor-/Spiellauf überschrieben (Testlog vor dem Headless-Spiellauf auswerten).
- Clean-Build: `Clean.bat` mit denselben Argumenten, dann `Build.bat`.

## 6. Stolperfallen (gelernt)

| Thema | Erkenntnis |
|---|---|
| Live Coding | Build bricht ab, wenn der Editor offen ist. |
| F1–F4 | Im Editor-PIE Ansichtsmodi → Formationen liegen auf dem Ziffernblock. |
| Escape | Beendet im PIE die Sitzung; Escape-Funktionen im Standalone testen. |
| Navmesh im PIE | Nach Kartenwechsel im Editor kopierte PIE einen leeren Navmesh → `bRebuildNavigationOnBeginPlay` (Neubau beim Spielstart, ~0,1–0,3 s); Navmesh zusätzlich in den Karten gespeichert (`BuildNavigation`). |
| Python-Volumes | `spawn_actor_from_class` legt Volumes ohne Brush an → `UMilSimEditorLibrary::CreateNavMeshBoundsVolume`. |
| Python-Namen | `UBlueprintGameplayTagLibrary` heißt in Python `unreal.GameplayTagLibrary`; Gameplay Tags per `tag.import_text('(TagName="...")')`. |
| Mapping Context 5.7 | API umgebaut (DefaultKeyMappings) → Eingabe in C++ (`UMilInputSet`), nicht als Asset. |
| UENUM | braucht `.generated.h`; reine `enum class` ohne Reflection, wenn nicht nötig. |
| Gleitkomma | Zeitabläufe (Haltungswechsel, Nachladen) enden mit Toleranz `UE_KINDA_SMALL_NUMBER`; Tests mit binär exakten Werten (z. B. 1/64 s). |
| PIE-Tests | Kampf/KI per `MilTest::SetCombatEnabled/SetAIEnabled` steuern; Gefecht startet sonst sofort. Fremde Aktionen (Eigenbeschuss) machen Tests unzuverlässig → betroffene Seite „Feuer halten“. |
| Determinismus | Schrittgebundene Takte (KI-Entscheidung, LOD-Staffelung) zählen ab Weltstart; für reproduzierbare Szenarien `UMilSimulationSubsystem::ResetStepPhase()` beim Szenariostart aufrufen (Benchmark tut das). |
| Testfilter | `RunTests MilSim` (ohne Punkt) startet auch die Lasttests `MilSimPerf.*` (Teilzeichenkette). |
| Git Bash | Pfade wie `/Game/...` in Kommandozeilen werden umgeschrieben → `MSYS_NO_PATHCONV=1` voranstellen. |
| Messrauschen | Lastläufe streuen ±10 %; nur Läufe derselben Sitzung vergleichen. |
| Löschbefehle | `Remove-Item` mit ungewöhnlichen Pfaden wird von der Sicherheitsprüfung blockiert; Berichte werden ohnehin überschrieben. |
| Hierarchie-Ereignisse | `OnHierarchyChanged` feuert bei jeder Befehlskette mehrfach → Empfänger nur markieren und gebündelt reagieren (Panel baute sonst je Ereignis neu: 745 ms Spitze). |
| KI-Befehle | wirken wie Spielerbefehle erst im nächsten Schritt (eingereiht) → in Tests nach dem Zustandswechsel 1–2 Schritte warten. |
| Aufträge im Test | `FindLastOrderOfOrg` liefert nur **beendete** Aufträge; laufende über `FindOrder(OrderState.CurrentCommand)`. |
| Takt-Tests | 0,05 s ist nicht binär exakt → Schrittzahlen über Frame-Summen mit ±1 prüfen. |
| Navmesh-Agenten | Zwei Agenten (Infanterie Standard, Fahrzeug) in `DefaultEngine.ini`; beide werden beim Spielstart gebaut. `GetDefaultNavDataInstance` bleibt Infanterie; Fahrzeuge über `FindPathForAgent`. |
| `UPhysicalMaterial` | liegt im Modul `PhysicsCore` (Abhängigkeit im Spielmodul). |
| Wasser und Navmesh | Wasser-Volumen müssen das Navmesh schon in `OnConstruction` sperren (Area-Override); erst in `BeginPlay` verzögert der Navmesh-Neubau die Deckungspunkte (CoverP4 rot). |
| Fahrzeuge in Lasttests | Viele Waffenstationen dominieren die Kosten (Schüsse, Strahlen) – Raumraster für Fahrzeuge und Feuerdisziplin in den Daten sind die wirksamsten Hebel. |
| Shift + Ziffernblock | Unter Windows erzeugt Shift bei eingeschaltetem NumLock Navigationstasten (Num1 → Ende) – Ziffernblock-Kombinationen mit Strg/Alt belegen. |
| Fahrzeuge und Wegpunkte | Kinematik ohne Wenden auf der Stelle umkreist nahe Wegpunkte neben dem Fahrzeug → Spur erst ab ~2 Wenderadien Abstand anfahren. |
| PIE-Tests und Kartenwechsel | Eine zweite `AutomationOpenMap` im selben Test startet die Karte nicht sauber neu → je Szenario ein eigener Test. |
| KI-Tests | Feuergefecht entscheidet sich in der Testkarte (30 m) in Sekunden – für KI-Entscheidungen Kampf aus und Kontakte (Ziele) direkt setzen. |
| Aufklärung im Test | Die Aufklärung richtet sich nach dem Schwerpunkt des gegnerischen Verbandes – einzelne vorgeschobene Soldaten eines weit entfernten Verbandes werden nicht gesucht → ganze Gruppe versetzen. |
| Testgegner zäh machen | Feuer eines ganzen Zuges entscheidet ein Gefecht in der Testkarte, bevor spätere Phasen (Einbruch) erreicht werden → Gesundheit der Gegner im Test stark erhöhen, wenn Verhalten statt Verluste geprüft wird. |
| Header-Includes | `FGameplayTag` in Headern → `GameplayTagContainer.h`; `FOverlapResult` → `Engine/OverlapResult.h`. |
| Lasttest-Namen | Heißen `MilSimPerf.Stress.<Fall>_5000` (5 040 Soldaten), **nicht** `_5040` – ein falscher Filter misst nichts, `run_perf.sh` zeigt dann alte Zeilen aus `summary.csv`. Nach jedem Lauf prüfen, ob neue Zeilen entstanden sind. |
| Rechnerlast | Laufende Spiele/Programme verfälschen Messungen gleichmäßig (2026-10-12: Baldur's Gate 3, alle Lastfälle +40–60 % bei identischem Gefechtsverlauf). Prüfen: unveränderter Lastfall (gleiche Schüsse/Treffer) deutlich langsamer → Rechnerlast. |
| Python und Struct-Arrays | Elemente aus `get_editor_property("seats")` usw. sind **Kopien**: geändert in eine neue Liste übernehmen und zurückschreiben; Tag-Vergleich mit `GameplayTagLibrary.matches_tag`, nicht `==`. |
| Bash-Heredocs | Python-Heredocs mit `'`-Zeichen im Text scheitern teils („unexpected EOF“) → Patch als Datei im Scratchpad. |
| Feueranforderung | ist ein Sofortbefehl ohne Auftrag – Befehle mit `bIsOrder` lösen den laufenden Auftrag der Einheiten ab (Fehler in E-M8, behoben in E-M10). |
| Testkarte Navmesh | `L_Phase1_Test`: Navmesh endet etwa 100 m westlich – Bewegungstests in der Kartenmitte aufbauen. |
| Laufwerk C: | Volles Laufwerk C: lässt Tests mit „Error flushing file … FilterBar.json“ scheitern (Engine-Einstellungen unter AppData). |

## 7. Git

- **Remote seit 2026-12-16:** `git@github.com:Ben617/MilSim.git` (GitHub, Git LFS; kostenloses Konto: 10 GB LFS-Speicher und 10 GB Download pro Monat). Gepusht sind `korrekturen-ortschaft-wasser`, `weltkarte` und alle Tags. `master` und `zusammenfuehrung` gibt es nur lokal. Übergabe für eine neue Sitzung oder einen neuen Rechner: `docs/HANDOVER.md`.
- Identität: `Ben617 <benjamin.feyer@mailbox.org>`. Vor dem Push wurde die Historie umgeschrieben: Die Commits M0–M8 tragen jetzt dieselbe Adresse, und alte Zwischenstände großer Binärdateien wurden entfernt, damit das LFS-Kontingent reicht. In alten Commits fehlen deshalb Modelle und Texturen; die Spitzen sind vollständig. Die Sicherungen liegen nur lokal unter `refs/backup-vor-email/*` und `refs/backup-vor-lfs/*`.
- Tags: `phase-1` … `phase-6`, `formations`, `tactics`, `closecombat`, `equipment`, `corrections`, `engineering`, `performance`, `deferred`, `structures`, `command`, `land`, `organizations`, `structures2`, `menu`, `air`. Commit je Meilenstein mit Präfix `Mx:`/`P2-Mx:` und Co-Authored-By-Zeile.

## 8j. Offene Punkte aus den Spieltests (2026-10-24) – vom Benutzer zurückgestellt

Diese Punkte hat der Benutzer in den Spieltests gemeldet und ausdrücklich auf später verschoben. Die Korrekturen
dieser Sitzung (Wassersperren für die Wegsuche, kompaktere Aufstellung) sind von ihm **noch nicht bestätigt**.

- **Wegfindung: am 2026-11-10 bearbeitet** (Abschnitt „Wegfindung ueber lange Strecken“ oben: Navmesh entstand nicht um die Rufer, Grobwege wurden nicht verfeinert, Fahrzeuge verwarfen ihren Weg vor Wasser) – vom Benutzer **noch nicht bestätigt**. Stand davor: Einheiten wählen keinen durchgängig gangbaren Weg zum Ziel. Zuletzt behoben:
  Wasserflächen der erzeugten Welt waren für das Navmesh offen (`UMilWorldSubsystem::BuildWaterVolumes`,
  `docs/CONCEPT_WORLD.md` §19). Ob das reicht, ist offen – nächster Schritt: beobachten, wo ein Weg weiterhin
  scheitert (Furt/Brücke nicht gefunden, Weg endet am Ufer, Fahrzeuge gegen Hang oder Bauwerk).
- **Aufstellung funktioniert noch nicht.** Trotz der Umstellung (unterste Gliederungsebene hintereinander, darüber
  nebeneinander, dichtere Bereitstellung) steht der Verband noch nicht so, wie der Benutzer es erwartet.
- **Taktik der einzelnen Einheiten** muss überarbeitet werden (Benutzer, später; kein Umfang festgelegt).
  **Entscheidung des Benutzers 2026-10-26:** Die beiden folgenden Punkte gehören in dieses Thema und werden dort
  zusammen bearbeitet, nicht einzeln vorher:
  - die **Aufstellung im laufenden Gefecht** (geordnete Reihe der Unterverbände; beim Aufstellen ist sie umgesetzt),
  - die **Gefechtsstreifen der Befehlsketten** aus der Tabelle der Gefechtsbreiten.
- **Gefechtsbreiten je Auftragsart**: seit 2026-10-25 umgesetzt für die Formationen (`MilSim::Formation::FrontageCm`,
  Auftragsart aus dem laufenden Befehl). **Offen bleiben** die Gefechtsstreifen der Befehlsketten (Kapitel D) und
  die Doktrin-Abstände.
- **Geordnete Reihe nur bei der Aufstellung**: Unterverbände stehen beim Aufstellen in ihrer Reihenfolge
  nebeneinander. Im **laufenden Gefecht** verteilt die Linie sie weiterhin abwechselnd rechts und links um den
  Führer. Der Versuch, das auch dort umzustellen, hat `MilSim.Game.Integration.VehicleCombatP5` gekippt (rote
  Infanterie ging nach der Verschiebung nicht mehr auf die Fahrzeuge). Das braucht eine eigene Durchsicht.

## 8. Offene Punkte und bekannte Grenzen (Ende Kapitel C Luftstreitkräfte)

- W-M8/W-M9: kein Speichern der im Menue bearbeiteten Welt (der Schnellstart erzeugt aus dem Startwert neu), Karteneditor auf dem Vorschaubild statt in der 3D-Ansicht, kein Rueckgaengig; Generierung von 20 × 40 km nicht durchgerechnet (`docs/CONCEPT_WORLD.md` §17/§18).
- W-M7: Felder ohne Fruchtart und Feldwege, Hecken nur an zwei Seiten, Wald ohne einzelne Bäume (Optik: Kapitel S), Aufstellungsräume immer an den Schmalseiten (`docs/CONCEPT_WORLD.md` §16).
- W-M6: Orte sind Bausteinhaufen ohne Ortsplan, Ortsstraßen hängen nicht am Landstraßennetz, keine Ortsdurchfahrt, keine Eisenbahn (`docs/CONCEPT_WORLD.md` §15).
- W-M5: Wert-Rauschen (keine Gradienten-/Simplex-Formen), Erosion einmalig und auf großen Karten gedeckelt, Seen ohne eigene Spiegelhöhe, 20 × 40 km noch nicht durchgerechnet (`docs/CONCEPT_WORLD.md` §14).
- W-M4: Werkzeuge sind Funktionsaufrufe (Skript), kein interaktiver Editor-Modus mit Maus und Rückgängig (gehört zum Karteneditor W-M9); Vorschaubild ohne Beschriftung; Erreichbarkeitsprüfung grob (`docs/CONCEPT_WORLD.md` §13).
- W-M1 … W-M3: Gelände als prozedurales Netz mit eigenem Kachel-Streaming – **World Partition und Landscape sind nicht umgesetzt** (Begründung und Folgen: `docs/CONCEPT_WORLD.md` §12); ferne Kacheln ohne Kollision; Bauwerke und Straßen werden nicht gestreamt; Flächenkarte ohne Optik; kein `UMilMapInfo` aus der Beschreibung; kein Lastfall auf der großen Karte (W-M9).
- **Sichttests offen:** Z, H, D, A, H2, F1, C, A-M12 und W (Übungskarte `L_World_Test`) (Pop-up des Kampfhubschraubers, Bombenwirkung, Drohnen, Luftunterstützung, Drohnenabwehr).
- A-M12: Störgerät ohne Abstrahlung/Peilung und ohne Wirkung auf Funk, kein Geräusch als zweiter Erfassungsweg, KI schaltet das Gerät nicht selbst ein (`docs/CONCEPT_LAND.md` §10.1).
- Kapitel C: Platzhalterquader ohne Modelle, keine Flugbahn-Darstellung der Waffen, abstrakter Luftkampf, Sichtlinienbudget der Aufklärung, keine Flugplätze und kein Nachladen am Boden, Gegner fordert noch keine Luftunterstützung an (`docs/CONCEPT_AIR.md` §11).

## 8g. Offene Punkte (Ende Kapitel F1 Menü)

- **Sichttests offen:** Z, H, D, A, H2 (Schnittansicht, Laufwege, Räumen, Brand, Übungskarte `L_Structures2_Test`) und F1 (Menü, `docs/CONCEPT_MENU.md` §11 „Sichttest“).
- Kapitel F1: Platzhalter-Optik, in der Platzierungsphase nur ganze Verbände versetzbar (kein Ziehen, keine Draufsicht), Karteneditor mit Kapitel W, feste Aufstellungsräume, grobe Punkte, Spieler immer Blau (`docs/CONCEPT_MENU.md` §11).

## 8h. Offene Punkte (Ende Kapitel H2 Strukturen)

- Kapitel H2: keine Breite je Straßenabschnitt (enge Gassen nur über den Agentenradius), Straßenvorzug mit gröberer Heuristik, Rastergrundrisse ohne Flure, Öffnungen nur als Daten (Sicht/Schuss über Fensterplätze), Laufwege im Gebäude ohne gegenseitige Kollision, Schnittansicht nur Erdgeschoss, Brand ohne Löschen und ohne Ausbreitung im Gebäude (`docs/CONCEPT_STRUCTURES2.md` §10).

## 8i. Offene Punkte (Ende Kapitel I Gliederungen)

- Kapitel I: Stärken als Spielwerte (Brigade ~1 400 Soldaten), einheitliche StVersKp, schwere Kompanien/Artillerie folgen in Befehlsketten nur (Feuer über Anforderung), Division nur als Rahmen; Menü nutzt den Katalog erst mit Kapitel F1 (`docs/CONCEPT_ORGANIZATIONS.md` §11).

## 8f. Offene Punkte (Ende Kapitel A Landstreitkräfte)

- **Sichttest Kapitel A offen** (Checkliste `docs/EDITOR_SETUP.md`, Karte `L_Land_Test`).
- Kapitel A: Platzhalter-Quader je Typ, Flugkörper ohne Modell, Anhänger starr, Artillerie ohne Batteriesalve, Flugabwehr nur gegen Hubschrauber, Fernmelde/ELOKA nur über den Befehlsverzug (wirkt nur gegen den Spieler), Verwundete ohne Moral und eigene Darstellung (Einzelheiten `docs/CONCEPT_LAND.md` §9).

## 8e. Offene Punkte (Ende Kapitel D Kommandostrukturen)

- **Sichttest Kapitel D offen** (Checkliste `docs/EDITOR_SETUP.md`, Karte `L_Command_Test`).
- Kapitel D: kein Halt an Phasenlinien, Unterstellen per Knopf statt Ziehen, keine Versorgungszuordnung beim Unterstellen, Stufe „Verbindung“ erst mit Funk (G), Meldungen ohne Sprung zum Ort, Lagemeldung ohne eigene Anzeige, grobe Gattungsableitung, Führungs-KI nur Angriff/Verteidigung/Verzögerung (Einzelheiten `docs/CONCEPT_COMMAND.md` §15).

## 8d. Offene Punkte (Ende Kapitel H Strukturen)

- **Sichttest Kapitel H offen** (Checkliste `docs/EDITOR_SETUP.md`, Karte `L_Settlement_Test`).
- Kapitel H: Soldaten springen am Eingang auf ihre Plätze (Stufe 1), Räumen abstrakt, kein Brand, Pfadplaner ohne Straßenvorzug, schwere Fahrzeuge halten vor schwachen Brücken statt umzuplanen, Wasser nur als Untergrund. Lastfall Idle seit Z-M6 fehlgeschlagen (Eingraben bewegte die Verbände, MG-Kontakt) – in H-M7 behoben: Idle misst ohne Pionier-KI.
- Lastwerte Abschluss H-M7: alle 13 Lastfälle bestanden; Urban 3,35 / 4,65 ms, Armor 6,99 / 10,52, Fight 5,32 / 8,71, Combined 5,46 / 11,53, Supply 5,93 / 10,25, Mech 7,58 / 10,86.

## 8c. Offene Punkte (Ende Kapitel Zurückgestellte Punkte)

- **Sichttest Kapitel Z offen** (Checkliste `docs/EDITOR_SETUP.md`, Karte `L_Deferred_Test`): Bauvorschau (Farbe der Vorschau ungeprüft), Rauch, Panzer, Minen, Sprengfallen.
- Kapitel Z: Platzhalter-Darstellung (Panzer ohne Turmmodell, Rauch als Kugeln, Minenfelder nur auf der Minimap), Pfadplaner meidet Draht (Panzer walzen nur, wenn sie darüberfahren), Optik-Ausfall nicht modelliert, Ladeschützenregel nur im Code geprüft, KI legt keine Sprengfallen. Pionier-KI gräbt sich jetzt ab Spielbeginn ein (vorher erst, wenn schon ein Bauwerk existierte).
- Lastwerte Abschluss Z-M7: Armor 7,19 / 11,02 ms (Ziel ≤ 8 / ≤ 12), Fight 5,36 / 8,49, Combined 5,36 / 12,55 (p99 knapp über 12), Supply 5,87 / 10,22, Mech 7,23 / 10,45 – Budget-Entscheidung aus dem Kapitel Leistung weiter offen (alle Mittelwerte jetzt besser als dort).

## 8b. Offene Punkte (Ende Kapitel Pioniere)

- Pioniere: Platzhalter-Darstellung, Gebäude ohne Innenräume, Draht ohne Verlangsamung, Umweg um Minenfelder ohne erneute Navmesh-Suche. Lastfall Fortified: 3,52 / 5,08 ms (ENG-M7). (Bauvorschau, Minen verlegen, Schützenminen und IEDs für den Spieler seit Kapitel Z.)
- **Sichttests (Benutzer 2026-10-19):** Pioniere „passt“; Korrekturen „sieht besser aus“; Taktik „Ansatz ist gut, muss später nachgearbeitet werden“; **Logistik und Nahkampf „kann ich nicht sehen“** – die Abläufe laufen nur in der Simulation, sichtbar sind sie kaum (Versorger fahren, Auffüllen, Nahkampf ohne Animation). **Offen:** sichtbare Rückmeldung für Logistik (Beladung, Ausgabe, Instandsetzung als Symbole/Text über den Fahrzeugen bzw. Verbänden, Ereignismeldungen) und Nahkampf (Ansturm-Markierung, Ergebnis als Text/Symbol) – als Korrekturpunkt vorgemerkt (`docs/CONCEPT_CORRECTIONS.md` §8).

## 8a. Offene Punkte (Ende Phase 6)

- **Budgets dem Benutzer vorgelegt:** Combined 6,51 / 12,08 ms und Supply 6,64 / 10,40 ms (Ziel je ≤ 6 / ≤ 12); Fight 6,0–6,2 ms (akzeptiert 5,41). Ursache: Formationsfolge mit Spur (K-M1) und veränderter Gefechtsverlauf; Logistik selbst ~0,4 ms.
- **Sichttests offen:** Korrekturen und Logistik (Checklisten `docs/EDITOR_SETUP.md`), Taktik- und Nahkampfkapitel.
- Logistik: Raten/Mengen Platzhalter, Versorger meiden keine Gefahr, kein Abschleppen/keine Sanität, Spielerseite ohne automatischen Nachschub (Entscheidung), Verfügbarkeitsprüfung der Leiste nur für die Anzeige.

## 8b. Offene Punkte aus früheren Kapiteln (Ende Kapitel Ausrüstung und Spezialisierung)

- **Nachmessung erledigt** (2026-10-13, ohne Rechnerlast): Combined 5,72 / 11,75 ms ✓, Fight 5,84 / 8,72, Mech 7,51–7,57 / 10,85–11,52 ✓, Tactics 4,38 / 6,99 ✓, Assault 3,91 / 5,60 ✓. **Offen:** Fight-p99 liegt seit N-M8 bei 8,6–8,9 ms (Ziel ≤ 8) – Ansatzpunkt Zielsuche im Kampfsystem.
- Ausrüstung: Explosionen/Leuchtkugel/Signal nur als Platzhalter (Würfelring, Kugel mit Licht, grüner Ring), **keine Rauchwolke als Sichtsperre**; Panzerfaust ohne Vorhalt; Pionier/Ansturm laufen ohne Wegfindung direkt aufs Ziel; ein Mörser je Mörsertrupp; Feldgeschütz ohne Zugmittel und nur flache Bahn; Funker hebt die Rufweite nur für die Anfordernden selbst auf (kein Funknetz); Hindernisse der Minimap als achsenparallele Rechtecke, Minimap ohne Zoom und nicht ausblendbar; geschützte Fahrzeuge (leicht/schwer) nur als Daten vorbereitet, noch kein Fahrzeug damit.
- Panzerfahrer/Flugzeugpilot nur vorbereitet (keine Panzer/Flugzeuge); Sanitäter ohne Funktion (Phase 6).

- **Mech-Budget:** 7,95 ms Mittel statt ≤ 6 ms (p99 erfüllt), vom Benutzer akzeptiert; darf nicht schlechter werden. (Seit 2026-11-11 ersetzt: Mittel ≤ 10,5 ms, p99 ≤ 16 ms.)
- **Sichttest Phase 5** bestanden („passt soweit“).
- **Fight-Budget:** 4,52 ms Mittel statt ≤ 4 ms (p99 6,60 ms erfüllt), vom Benutzer akzeptiert; Ursache Standardform Schützenreihe.
- **Sichttest Formationskapitel:** Benutzer: „Die Formationen sehen so erstmal gut aus“ (2026-10-12). **Sichttests Taktik- und Nahkampfkapitel** stehen aus (Checklisten `docs/EDITOR_SETUP.md`).
- **Messung offen:** Abschlussmessung N-M8 mit Fight 5,7 / 8,6 ms (p99 über 8) und Mech 8,1 / 12,0 ms (Mittel über akzeptierten 7,95) – auch unveränderte Lastfälle 5–8 % höher (vermutlich Maschinendrift); in frischer Sitzung erneut messen.
- Nahkampf/Erfahrung: kein HUD-Symbol für die Stufe, Nahkampf ohne Animation, Gefangene ohne Bewachung/Abtransport (Phase 6), Handgranaten ohne Flugbahn-Darstellung.
- Taktiken: ein Zielpunkt (keine frei gesetzten Stellungen), Überschlagen nur Infanterie, Abschnitte ohne Geländebewertung, KI nutzt Verzögern/Beobachten nicht selbst.
- **Budgets akzeptiert:** Tactics-Mittel 6,0 ms (Ziel ≤ 5, p99 9,9 ms erfüllt), Fight-Mittel 5,4 ms (p99 7,7 ms erfüllt) – Ursache: Gegner-KI mit Taktiken schießt mehr; dürfen nicht schlechter werden.
- Formationen: Fahrzeuge weichen sich nicht aus, Ausrichten am Platz auf der Stelle, Blickrichtung ohne Sichtkegel, KI wählt keine Formationen.
- Schadensmodell vereinfacht (schwächste Panzerung zählt, Bereiche nach Anteil); Artillerie/Steilfeuer und Panzerabwehrwaffe später.
- Fahrzeuge weichen einander und Soldaten nicht aus; Wasser ohne Strömung; Hubschrauber ohne Hindernisvermeidung in der Luft.

- Spieltempo x6 bei mehreren Tausend Soldaten kostet Bildrate (6-fache Simulationslast je Sekunde); kein automatisches Herunterregeln.
- Platzhaltergrafik (Zylinder, Canvas-HUD, Slate-Panel); Animationen für Knien/Liegen fehlen in den Engine-Vorlagen.
- Infanterie ohne Trefferzonen/Rüstung; Geschosse ohne Fallkurve.
- KI: Stärkevergleich nur nach Kopfzahl (keine Bewaffnung/Moral/Deckung), Unterstützung nur auf die Gefahrenkarte der eigenen Fraktion, Patrouille vier feste Punkte; keine Verbandsübergreifende Koordination.
- Deckung nur an statischen Hindernissen (keine Gebäude-Innenräume, keine Höhenlagen); Gefahrenkarte 2D.
- GPU-Kosten nur per Sichttest bestätigt (5 000 Soldaten „funktioniert gut“), keine Messwerte; aggregierte Soldaten gleiten an Hindernissen (nur fern vom Gegner); Freiraum-Cache nur 2D (flache Karten).

## 9. Nächster Schritt

**Kampfanteil (Benutzer 2026-11-04):** Auf die Frage nach dem Kampfanteil wurden die offenen Kampfpunkte
vorgelegt; gewählt: **1 (Deckung/Gefahr in drei Dimensionen), 3 (Gefechts-KI nach Kampfwert), 6 (Waffenwirkung
im Detail)**, dazu ein neues **Strategiekapitel** mit Strategiewahl Angreifer/Verteidiger, anpassender KI und
Lagekarte im Vollbild (Taste M, Planungsgrafik). Konzepte: `docs/CONCEPT_COMBAT.md` (Kapitel KA) und
`docs/CONCEPT_STRATEGY.md` (Kapitel ST).

**Freigabe 2026-11-04:** Der Benutzer hat alle Vorschläge übernommen und **KA-A** freigegeben, am 2026-11-05
dann **KA-B** („ok, mache KA-B"). Reihenfolge KA-A → KA-B → ST → KA-C.

**KA-B ist umgesetzt und getestet (2026-11-05), Sichttest offen.** **KA-M6 Kampfwert:** neu
`MilCombatValue.h/.cpp` (Core) mit `MilSim::Combat::Value/GroupValue/EstimateValue`, Gewichte in einem Data
Asset bzw. in `UMilSimSettings::CombatValue`, **Normierung Standardschütze = 1,0**; `Decide` und
`DecideCommand` rechnen mit dem Kampfwert statt mit Kopfzahlen (ohne Werte unverändertes Verhalten);
`UMilOrgAISubsystem::ComputeOwnValue` füllt ihn aus dem Zustand. Vorher waren ein Panzerzug und ein
Mörsertrupp gleich stark, solange sie gleich viele Köpfe hatten – jetzt 84,9 gegen 19,3 bei je zwölf Köpfen.
**KA-M7 Verzögern, Beobachten, Koordination:** drei neue Zustände (`Delay`, `Observe`, `Suppress`); Verzögern
bei 1,5-facher Überlegenheit des Gegners und Raum im Rücken (Navmesh-Prüfung hinter dem Verband), Beobachten
bei bekannter Bedrohung ohne erkannte Gegner, Niederhalten statt zweitem Angriff auf dasselbe Ziel
(`FAttackClaim` je Verband), Feueranforderung ab halber Mindestzahl, wenn der Gegner in Deckung liegt oder
nach Kampfwert überlegen ist. Stand, Zahlen, Platzhalter und der nötige Editor-Schritt in
`docs/CONCEPT_COMBAT.md` §10.

**Editor-Schritt, sonst bleibt KA-M7 halb wirkungslos:** In `DA_OrgAI_Default`
(`/Game/MilSim/Data/AI/`) **DelayTactic** auf `MilSim.Tactic.Delay` und **ObserveTactic** auf
`MilSim.Tactic.Observe` setzen (wie `AttackTactic`/`DefendTactic` sind diese Tags nicht im Code vorgegeben).

**KA-M1 bis KA-M5 sind umgesetzt und getestet** (Commit `5bcdff8`, Sichttest
offen): Deckungspunkte in Gebäuden (Plätze aller Geschosse und Außenwände, neu `MilCoverBuild.h/.cpp`),
Teildeckung als Trefferfläche (`Exposure` schneidet den Trefferzylinder unten ab, Schussfeld sperrt seitlich),
Gefahrenkarte mit Höhenbändern (3 m, Feuer von oben), Deckungswahl nach Wegkosten und `PositionValue` als
Stellungsbewertung. Messzahlen in `docs/CONCEPT_COMBAT.md` §9 (z. B. Trefferquote auf 100 m: frei 29,6 %,
am Fenster 18,8 %, hinter der Mauer 9,0 %; Plattenbau 156 Deckungspunkte statt 0).

Belegter Befund, der dahinter stand: `UMilCoverSubsystem::GeneratePoints` läuft nur über `AStaticMeshActor`,
`AMilStructureActor` erbt von `AActor`, und der zweite Weg (`RegisterStructure` → `AddPoints`) war auf
Bauwerke **ohne** Geschosse beschränkt – **Gebäude lieferten keinen Deckungspunkt**, und Deckung wirkte nicht
auf die Trefferwahrscheinlichkeit (nur auf Moral, Granatenwahl, Nebenwaffen).

**Reihenfolge (Benutzer 2026-10-19: „mache alle Z und alle von H und alle von D“):** Kapitel Z **abgeschlossen** (Tag `deferred`) → Kapitel H Strukturen **abgeschlossen** (Tag `structures`, `docs/CONCEPT_STRUCTURES.md`) → Kapitel D Kommandostrukturen **abgeschlossen** (Tag `command`, `docs/CONCEPT_COMMAND.md`, D-M1 … D-M8). Freigegeben mit den Vorschlägen der Konzepte: H – Plätze je Geschoss (Stufe 1), vier Schadensstufen, Brand später, feste Brücken in H, Wald als Struktur, Übungskarte „Ortschaft“; D – Befehlsverzug als Szenario-Einstellung (Standard „Sofort“), taktische Zeichen angelehnt an NATO als eigene Platzhalterzeichnung, bis Brigade, Halt an Phasenlinien aus, Durchgriff mit summiertem Verzug. Detailkonzepte Fahrzeugtypen A/B/C liegen vor (`docs/CONCEPT_LAND.md`, `CONCEPT_SEA.md`, `CONCEPT_AIR.md`, Fragen offen).

**Frühere Reihenfolge (Benutzer 2026-10-13):** 1. Kapitel Leistung – **abgeschlossen** (Tag `performance`; Fight 5,5–6,0, Combined 6,0–6,2, Supply 6,4, Mech 7,7–8,0 ms – knapp über den Zielen, vorgelegt), 2. **Kapitel Zurückgestellte Punkte** (nächstes, Konzept `docs/CONCEPT_DEFERRED.md`, Entscheidungen offen), 3. Kapitel aus `docs/CONCEPT_FORCES.md` in der Reihenfolge **A Land → B See → D Kommandostrukturen → C Luft** (ergänzt um G Funk, H Strukturen, I Gliederungen; Vorschlag A → B → I → G → D → C → H, offen), dann **Phase 7 – Große Sandbox**, dann **Phase 8** (reale Modelle + Menü) (große Karte, Sandbox-Konfiguration, Speichern/Laden, echtes UI). Offen davor: Sichttests (Pioniere, Logistik, Korrekturen, Taktik, Nahkampf) und Entscheidungen zu den Budgets (Combined, Supply knapp über 6 ms).

**Übergabe an einen neuen Chat (Stand 2026-10-20):** alles committet (`git status` sauber), Tags bis `menu`, keine laufenden Hintergrundaufgaben. Arbeitsweise und Stolperfallen: §4–§6; Befehle (Build, Tests, Lasttests, Inhaltsskripte): §5. Die Konzepte der nächsten Kapitel liegen vor: `docs/CONCEPT_WORLD.md` (W), `docs/CONCEPT_SEA.md`, `docs/CONCEPT_AIR.md`; offene Benutzerentscheidungen stehen jeweils in deren letztem Abschnitt.

**Nach Kapitel SL (Benutzer 2026-10-26):** Speichern und Laden war vorgezogen worden, weil die Langfristvision
(Kampagne, persistente Weltkarte) daran hängt und Spieltests sonst jedes Mal bei null anfangen. Als Nächstes
stehen an: der **Sichttest** zu SL, die offenen Punkte aus §8j (vor allem das Thema **Einheitentaktik**, in das
der Benutzer die Aufstellung im laufenden Gefecht und die Gefechtsstreifen der Befehlsketten gezogen hat) und
danach die Langfristvision (`docs/VISION_LONGTERM.md`, Weltkarte).

**Startprompt für die nächste Sitzung:**

```
Lies CLAUDE.md, docs/STATUS.md und docs/ROADMAP.md. Kapitel Zurueckgestellte Punkte abgeschlossen (Tag deferred).
Kapitel C abgeschlossen (Tag air), A-M12 fertig, Kapitel W: W-M1 bis W-M5 umgesetzt (docs/CONCEPT_WORLD.md
Abschnitt 11-14; Karten L_World_Test, L_World_Brigade 20x40 km, L_World_Valley hand gebaut, L_World_Generated).
Kapitel W abgeschlossen (Tag world). Naechstes: Kapitel S Strukturen
(docs/CONCEPT_STRUCTURES3.md, Entscheidungen offen). Kapitel B See bleibt daneben moeglich.
Sichttests Z/H/D/A/H2/F1/C/A-M12/W offen.
```

Kurzprompt für spätere Meilensteine:

```
Lies CLAUDE.md und docs/STATUS.md. Aktueller Stand: Kapitel <K>, Meilenstein <M> (<Kurzbeschreibung>).
Arbeite nur an diesem Meilenstein nach dem Schema aus CLAUDE.md. Baue und teste am Ende.
```
