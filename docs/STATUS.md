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

Stand: **2026-10-27, Spieltest-Korrekturen** (280 Tests grün). Sechs Befunde des Benutzers, jeder mit einem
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

- Lokales Repo, **kein Remote** (Benutzerwunsch). Branch `master`. Git LFS für `*.uasset`/`*.umap`.
- Identität lokal: `Ben617 <benjamin.feyer@mailbox.org>` (seit P2-M1). Commits M0–M8 tragen noch `Benjamin Feyer <benjamin.feyer@unibw.de>` – **offen**, ob umgeschrieben wird (Benutzer: „wird später gelöst, vielleicht bleibt das auch“).
- Tags: `phase-1` … `phase-6`, `formations`, `tactics`, `closecombat`, `equipment`, `corrections`, `engineering`, `performance`, `deferred`, `structures`, `command`, `land`, `organizations`, `structures2`, `menu`, `air`. Commit je Meilenstein mit Präfix `Mx:`/`P2-Mx:` und Co-Authored-By-Zeile.

## 8j. Offene Punkte aus den Spieltests (2026-10-24) – vom Benutzer zurückgestellt

Diese Punkte hat der Benutzer in den Spieltests gemeldet und ausdrücklich auf später verschoben. Die Korrekturen
dieser Sitzung (Wassersperren für die Wegsuche, kompaktere Aufstellung) sind von ihm **noch nicht bestätigt**.

- **Wegfindung funktioniert noch nicht.** Einheiten wählen keinen durchgängig gangbaren Weg zum Ziel. Zuletzt behoben:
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

- **Mech-Budget:** 7,95 ms Mittel statt ≤ 6 ms (p99 erfüllt), vom Benutzer akzeptiert; darf nicht schlechter werden.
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
