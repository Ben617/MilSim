# CONCEPT_FORCES.md – Kapitel nach Z-M7: Teilstreitkräfte, Führung, reale Modelle, Menü

Stand: 2026-10-13. **Grobkonzept, Entscheidungen §9 getroffen** (Benutzer 2026-10-13). Vorgabe des Benutzers (2026-10-13): nach dem Kapitel „Zurückgestellte Punkte“ (Z-M1 … Z-M7) folgen sechs neue Kapitel:

1. weitere Fahrzeugtypen der **Landstreitkräfte**
2. Fahrzeuge der **See**
3. Fahrzeuge der **Luft**
4. Ausarbeitung **höherer Kommandostrukturen**
5. **Spezifizierung der Fahrzeugtypen auf reale Modelle** (z. B. Typ „Kampfpanzer“ → Leopard 2, M1 Abrams …)
6. ein **Menü** (ganz spät)

Jedes Kapitel bekommt vor dem Start ein eigenes Detailkonzept (`docs/CONCEPT_<KAPITEL>.md`) mit Entscheidungen, wie bisher.

## 1. Ausgangslage

- **Fahrzeuge:** Kategorien Land/Wasser/Luft (`EMilVehicleCategory`); Land: Jeep, Nachschub-Lkw (Transport, Tank, Werkstatt), Feldgeschütz; nach Z-M3/Z-M4 Kettenfahrzeug und Kampfpanzer; Wasser: Patrouillenboot; Luft: Transporthubschrauber. Datengetrieben (`UMilVehicleDefinition`: Bewegung, Sitze, Waffenstationen, Zonen, Panzerung je Seite, Kraftstoff, Laderaum, Wahrnehmung, Geräusch).
- **Führung:** Ebenen Trupp … Armee (`UMilEchelonDefinition`), Templates bis Bataillon, Doktrinen für Befehlsketten (Zug, Kompanie), Verbands-KI je oberstem Verband, Logistik- und Pioniertrupps.
- **Karten:** bis 2,4 km (Stress-Karte); große Karte mit Küste und Meer ist Phase 7.

## 2. Kapitel A – Landstreitkräfte: weitere Fahrzeugtypen

**Ziel:** die Typenvielfalt eines mechanisierten Verbandes – zunächst als **generische Typen** (Kapitel E macht daraus reale Modelle).

| Typ | Rolle | Besonderheiten (neu gegenüber vorhandenen Systemen) |
|---|---|---|
| Schützenpanzer | Infanterie transportieren und unterstützen | Kette, Maschinenkanone + MG, Absitzen unter Feuerschutz, 6–8 Plätze |
| Transportpanzer (Rad) | geschützter Transport | Rad, MG, 8–10 Plätze, schwimmfähig optional |
| Spähpanzer | Aufklärung | hohe Sichtweite, leise, schnell; meldet Kontakte über große Entfernung |
| Panzerjäger / Raketenjagdpanzer | Panzerabwehr | Lenkflugkörper (Flugzeit, Lenkung bis Treffer, Mindestschussweite) |
| Panzermörser / Panzerhaubitze | Steilfeuer, selbstfahrend | Feuerauftrag aus dem Fahrzeug, Stellungswechsel |
| Raketenartillerie | Flächenfeuer | Salven, lange Nachladezeit |
| Flugabwehrpanzer / -system | Luftabwehr | Ziele in der Luft (Kapitel C), Radar/Erfassungsreichweite |
| Pionierpanzer / Brückenleger | Sperren räumen, Gräben überbrücken | nutzt Pionierkapitel (Sperren, Minen), Brücke als Bauwerk |
| Bergepanzer | Abschleppen | **Abschleppen** (zurückgestellter Punkt) wird hier umgesetzt |
| Sanitätsfahrzeug | Verwundetentransport | **Sanität** (zurückgestellter Punkt) kann hier mit aufgenommen werden |
| Lkw (Truppentransport), Führungsfahrzeug | Transport, Führung | Führungsfahrzeug als Funk-/Befehlsknoten (Kapitel D) |

**Systeme:** Lenkflugkörper (neue Geschossart), Flugabwehr gegen Luftziele, Brücken/Übergänge, Abschleppen, Sanität (optional), Führungsfahrzeug.

## 3. Kapitel B – Seestreitkräfte

**Ziel:** Kampf und Transport auf dem Wasser; braucht Küste und Meer (Phase 7, große Karte) bzw. eine eigene Übungskarte mit großem See.

| Typ | Rolle | Besonderheiten |
|---|---|---|
| Schlauch-/Sturmboot | Infanterie übersetzen | vorhanden als Patrouillenboot erweitert, Anlanden am Ufer |
| Patrouillen-/Schnellboot | Küstensicherung | Maschinenkanone, Geschwindigkeit |
| Landungsboot / Landungsschiff | Fahrzeuge anlanden | Laderaum für Fahrzeuge, Rampe, Anlanden an Stränden |
| Korvette / Fregatte | Seezielbekämpfung, Luftabwehr, Feuerunterstützung an Land | Schiffsgeschütz (Steilfeuer an Land), Seezielflugkörper, Luftabwehr |
| U-Boot (optional, spät) | verdeckte Seekriegsführung | Tauchen, Sonar statt Sicht – eigenes Wahrnehmungsmodell |

**Systeme:** Wasser-Navigation (vorhanden in Ansätzen: Wasserweg, Anlegen), Seegang (optional), Schiffsschaden (Abteilungen, Sinken), Laden/Entladen von Fahrzeugen, Feuerunterstützung von See, Radar.

## 4. Kapitel C – Luftstreitkräfte

**Ziel:** Hubschrauber und Flugzeuge mit eigener Wahrnehmung, Flugabwehr als Gegenspieler.

| Typ | Rolle | Besonderheiten |
|---|---|---|
| Transporthubschrauber | Luftlandung, Versorgung | vorhanden; Lasten am Haken (Fahrzeuge, Material) |
| Kampfhubschrauber | Panzerabwehr, Luftnahunterstützung | Lenkflugkörper, Bordkanone, Deckungsflug (Gelände) |
| Aufklärungsdrohne | Aufklärung | sehr hohe Sicht, leise, unbewaffnet; meldet Kontakte |
| Kampfdrohne / Loitering Munition | Präzisionsschlag | Flugzeit, Zielzuweisung, Selbstzerstörung |
| Erdkampfflugzeug | Luftnahunterstützung | Anflug, Waffeneinsatz, Abflug (kein Schweben), Anforderung wie Feueranforderung |
| Jagdflugzeug (spät) | Luftüberlegenheit | Luftkampf, sehr große Reichweiten – erst mit großer Karte sinnvoll |
| Transportflugzeug (spät) | Fallschirmabsprung, Versorgungsabwurf | |

**Systeme:** Flugmodelle (Hubschrauber vorhanden, Flugzeug neu: Mindestgeschwindigkeit, Kurvenradius), Luftziele für Wahrnehmung/Flugabwehr, Höhenstufen, Luftnahunterstützung als Anforderung, Flugplätze/Landezonen, Drohnensteuerung.

## 5. Kapitel D – Höhere Kommandostrukturen

**Ziel:** Kompanie bis Brigade/Division führbar machen – der Spieler befiehlt auf hoher Ebene, die Untergliederung führt selbst.

- **Templates:** Kompanie und Bataillon je Truppengattung (Infanterie, Panzer, Panzergrenadier, Artillerie, Logistik, Pioniere), **gemischte Kampfgruppen** (Bataillon + zugeordnete Teile), Brigade, Division (Ebenen sind vorhanden).
- **Stäbe und Gefechtsstände:** Führungsfahrzeug/Gefechtsstand als Knoten; Ausfall verlangsamt Befehle an Unterverbände.
- **Befehlswege mit Zeitverzug und Funk:** Befehle laufen über die Ebenen (Verzug je Ebene), Funkreichweite/Funker, Melder; Meldungen nach oben (Lage, Verluste, Versorgung).
- **Doktrinen höherer Ebene:** Bataillon/Brigade zerlegen Aufträge (Angriff, Verteidigung, Verzögerung) in Kompanieaufträge mit Abschnitten, Reserven, Feuerunterstützung (Doktrin-System vorhanden, erweitern).
- **Unterstellen/Zuordnen:** Teile zwischen Verbänden verschieben (Panzerzug zur Infanteriekompanie), Kampfgruppen bilden.
- **Bedienung:** Lagekarte mit taktischen Zeichen (NATO-Symbolik, APP-6 als Platzhalter-Zeichen), Abschnitte/Phasenlinien zeichnen, Befehle an Verbände statt an Soldaten.
- **KI:** Gegner-KI auf Bataillons-/Brigadeebene (Schwerpunkt, Reserven).

## 6. Kapitel E – Spezifizierung auf reale Modelle

**Ziel:** Aus generischen Typen werden **reale Fahrzeuge** mit eigenen Werten, z. B. „Kampfpanzer“ → Leopard 2A6/A7, M1A2 Abrams, Challenger 2, T-72B3, T-90; „Schützenpanzer“ → Puma, Marder, M2 Bradley, BMP-2/3; „Transportpanzer“ → Boxer, Fuchs, Stryker, BTR-82A usw.

- **Datenmodell:** `UMilVehicleDefinition` je Modell (Kindwerte von einer Typ-Vorlage), Waffen und Munition je Modell, Panzerung je Seite, Gewicht/Leistung, Besatzung, Optik/Wärmebild (Sichtweite nachts – späteres Tag/Nacht), Nationen/Fraktionen.
- **Werte:** aus **öffentlich zugänglichen Angaben** näherungsweise abgeleitet und als Spielwerte gekennzeichnet (keine Geheimhaltungsdaten; Balance vor Genauigkeit).
- **Organisation je Nation:** Gliederungen (z. B. deutscher Panzergrenadierzug, US-Mechanized-Platoon) als Templates.
- **Auswahl im Szenario:** Fraktion wählt Nation/Ausstattung; Platzhalterdarstellung bleibt, bis Modelle vorhanden sind.
- **Rechtliches:** Typbezeichnungen als Beschreibung sind üblich; **3D-Modelle, Logos, Hoheitszeichen** nur aus eigener Erstellung bzw. mit passender Lizenz (vor einer Veröffentlichung prüfen).
- **Infanterie** analog möglich (reale Handwaffen statt „Sturmgewehr Platzhalter“).

## 7. Kapitel F – Menü (ganz spät)

- Hauptmenü (Szenario wählen/erstellen, Laden, Einstellungen, Beenden), Pausemenü im Spiel, Einstellungen (Grafik, Ton, Steuerung/Tastenbelegung, Spieltempo-Standard), Szenario-Editor/-Konfiguration (aus Phase 7), Ladebildschirm.
- Umsetzung mit UMG/CommonUI; zusammen mit dem „echten UI“ aus Phase 7 (P7-M4) planen.

## 8. Reihenfolge und offene Entscheidungen

**Vorschlag Reihenfolge:** Z-Kapitel → **A Landstreitkräfte** → **D Kommandostrukturen** → **Phase 7 große Karte** (Küste/Meer, Speichern/Laden) → **B See** → **C Luft** → **E reale Modelle** → **F Menü** (mit dem echten UI).
Begründung: See und Jets brauchen die große Karte; höhere Führung lohnt sich, sobald viele Typen da sind; reale Modelle zuletzt, wenn alle generischen Typen und Systeme stehen.

1. **Reihenfolge:** wie vorgeschlagen oder in der Reihenfolge deiner Liste (A, B, C, D, E, F; Phase 7 dann wohin)?
2. **Sanität und Abschleppen** im Kapitel A (Bergepanzer, Sanitätsfahrzeug) mit erledigen?
3. **Lenkflugkörper und Drohnen:** in A/C aufnehmen (moderne Gefechtsführung) – ja?
4. **U-Boote und Jagdflugzeuge:** aufnehmen oder weglassen (beide brauchen sehr große Karten und eigene Modelle)?
5. **Kommandostrukturen:** Befehlsverzug und Funk (Realismus) oder sofortige Befehle wie bisher (Bedienbarkeit)? Taktische Zeichen auf der Karte – ja?
6. **Reale Modelle:** welche Nationen zuerst (z. B. Deutschland, USA, Russland)? Gegenwart (Kalter Krieg später)?
7. **Menü:** erst mit dem echten UI (Phase 7) oder ganz am Ende?

## 9. Entscheidungen (Benutzer, 2026-10-13)

1. **Reihenfolge:** Z-Kapitel → **A Landstreitkräfte** → **B See** → **D Kommandostrukturen** → **C Luft** → **Phase 7** (große Karte) → **Phase 8**: **E reale Modelle** zusammen mit **F Menü**.
2. **Sanität und Abschleppen** werden in Kapitel A erledigt (Sanitätsfahrzeug, Bergepanzer).
3. **Lenkflugkörper und Drohnen:** ja (A bzw. C).
4. **U-Boote und Jagdflugzeuge:** ja (B bzw. C); Hinweis: auf der heutigen Kartengröße stark vereinfacht, volle Wirkung erst mit der großen Karte (Phase 7).
5. **Befehlsverzug/Funk und taktische Zeichen:** später entscheiden (im Detailkonzept zu Kapitel D).
6. **Reale Modelle:** Gegenwart; Nationen später festlegen (Detailkonzept Phase 8).
7. **Menü:** später, in **Phase 8** zusammen mit den realen Fahrzeugen.

