# CONCEPT_COMMAND.md – Kapitel D: Höhere Kommandostrukturen

Stand: 2026-10-19. **Freigegeben** (Benutzer 2026-10-19: „mache … alle von D“) mit den Vorschlägen zu §14: Befehlsverzug als Szenario-Einstellung (Standard „Sofort“), taktische Zeichen angelehnt an NATO/APP-6 als eigene Platzhalterzeichnung, führbar bis Brigade (Division als Rahmen), Halt an Phasenlinien aus, Durchgriff mit summiertem Verzug, Taktik-Nacharbeit vor D-M2. Grundlage: `docs/CONCEPT_FORCES.md` §5, §9 Nr. 5 (Befehlsverzug/Funk und taktische Zeichen hier entscheiden), §10 (Kapitel G Funk), §12 (Kapitel I Gliederungen).

## 1. Ausgangslage

- **Organisation:** Baum mit Ebenen (`MilSim.Echelon.Soldier` … `Army`), Ebenenregeln (`FMilEchelonRules`), Templates mit Einheiten-, Fahrzeug- und Kind-Plätzen, Doktrin-Rolle je Verband (z. B. `OrgRole.FireSupport`).
- **Organisations-KI** (`UMilOrgAISubsystem`, `MilOrgAI`): Zustände je Verband (Halten, Angreifen, Ausweichen …), Doktrin auf Zug-/Gruppenebene (Feuer und Bewegung, Feuerunterstützung durch Rollen).
- **Befehle:** gelten für ausgewählte Einheiten bzw. Verbände, wirken sofort (Befehlsanforderung → Ausführung im nächsten Schritt), keine Zwischenebenen.
- **Bedienung:** Organisationsbaum, Auswahl über Baum oder Rahmen, Befehle an die Auswahl; keine taktischen Zeichen, keine Abschnitte/Phasenlinien.

## 2. Ziel

Der Spieler führt eine **Kompanie bis Brigade**, ohne jeden Zug selbst zu bewegen: Er gibt einem Verband einen **Auftrag** (z. B. „Bataillon greift Ortschaft X an, Angriffsstreifen, Phasenlinien“), die unteren Ebenen zerlegen ihn selbstständig. Direkter Durchgriff bis zum Soldaten bleibt möglich (Sandbox).

## 3. Aufträge (Auftragstaktik)

### 3.1 Auftragsarten je Ebene

| Auftrag | Kompanie | Bataillon | Brigade | Zerlegung (Beispiel) |
|---|---|---|---|---|
| Angreifen | ✓ | ✓ | ✓ | 2 Teile vorn, 1 Reserve; Feuerunterstützung durch schwere Teile; Angriffsstreifen je Teil |
| Verteidigen | ✓ | ✓ | ✓ | Abschnitte nebeneinander, Reserve dahinter, Stellungsbau (Pioniere), Sperren vor der Front |
| Verzögern | ✓ | ✓ | ✓ | Ausweichen von Linie zu Linie, Teile überschlagend |
| Sichern / Aufklären | ✓ | ✓ | – | Aufklärer vorn, Posten an Zugängen |
| Marsch | ✓ | ✓ | ✓ | Marschkolonne, Reihenfolge, Spitze/Schutz |
| Bereitstellen | ✓ | ✓ | ✓ | Verfügungsraum, Verteilung, Tarnung |
| Halten / Reserve | ✓ | ✓ | ✓ | bereit für Gegenangriff, Einsatz auf Befehl oder automatisch |

### 3.2 Steuerungsmittel (Grafik auf der Karte)
- **Angriffs-/Verteidigungsstreifen** (Polygon) je Verband, **Phasenlinien** (Linie mit Name), **Ziel** (Fläche), **Verfügungsraum**, **Sammelpunkt**, **Sperrlinie**.
- Werden mit der Maus gezeichnet und einem Auftrag zugeordnet; die KI hält Streifen ein, meldet das Erreichen einer Phasenlinie und wartet dort optional (**Halt an Phasenlinie**).

### 3.3 Zerlegung
- Jede Ebene hat eine **Auftragsdoktrin** (Daten-Asset, erweitert das vorhandene Doktrin-System): Verteilung der Kinder nach Doktrin-Rolle (Kampf, Feuerunterstützung, Reserve, Aufklärung, Pioniere, Logistik), Breite je Teil, Reihenfolge.
- Zerlegung oben → unten bis zur Zugebene, darunter wirkt die vorhandene Zug-/Gruppen-KI.
- **Neuplanung** bei Ereignissen: Teil fällt aus (Stärke < 50 %) → Reserve einsetzen; Ziel erreicht → nächster Abschnitt; Feind stärker als erwartet → Meldung, je nach Auftrag halten oder ausweichen.

## 4. Stäbe und Gefechtsstände

- **Gefechtsstand** je Ebene ab Kompanie: Kompanietrupp (Kompaniechef, Funker), Bataillonsgefechtsstand (Führungsfahrzeuge), Brigadegefechtsstand (ortsfest, Zelte/Container als Bauwerk).
- Wirkung: Zerlegung und Neuplanung laufen **am Gefechtsstand**; fällt er aus (Führer gefallen, Fahrzeug zerstört), übernimmt der Stellvertreter nach Zeit (z. B. 60 s Kompanie, 3 min Bataillon) – bis dahin führen die Teile ihren letzten Auftrag weiter.
- **Führer** als Rolle (`Role.Leader`) mit Erfahrung (vorhanden: Erfahrung je Soldat) → schnellere Planung.

## 5. Befehlsverzug und Verbindung (Entscheidung offen, §9 Nr. 1)

Drei Stufen, als **Szenario-Einstellung** wählbar:

| Stufe | Befehle | Lagebild |
|---|---|---|
| **Sofort** (heute) | wirken sofort | alle eigenen Kontakte gemeinsam |
| **Verzug** | Laufzeit je Ebene (z. B. Kompanie 10 s, Bataillon 30 s, Brigade 60 s, Planungszeit eingeschlossen) | gemeinsam |
| **Verbindung** (mit Kapitel G) | nur über bestehende Funkverbindung bzw. Melder (Laufzeit nach Entfernung) | nur über verbundene Wege |

- Befehle **direkt an Soldaten/Gruppen** (Durchgriff) gelten als Befehl über alle Zwischenebenen (Verzug summiert) – Anreiz, auf hoher Ebene zu führen.
- Anzeige: Befehl „unterwegs“ (Uhr-Symbol am Verband), „angekommen“, „in Ausführung“.

## 6. Unterstellen und Kampfgruppen

- **Unterstellen:** Verband per Ziehen im Baum einem anderen Verband unterstellen (z. B. Panzerzug an Infanteriekompanie); Ebenenregeln prüfen (Zug unter Kompanie ja, Bataillon unter Kompanie nein).
- **Kampfgruppe** bilden: neuer Knoten (Ebene Bataillon/Kompanie, Typ „gemischt“) aus ausgewählten Verbänden; **Rückführen** stellt die ursprüngliche Gliederung wieder her (Herkunft je Knoten merken).
- **Versorgungszuordnung:** Unterstellte Teile werden durch die Logistik des neuen Verbandes versorgt (Phase 6: Logistiktrupp sucht Verbände im Teilbaum).

## 7. Meldungen

- **Lagemeldung** je Verband (Stärke %, Munition %, Kraftstoff %, Moral, Feindkontakt ja/nein) – zusammengefasst nach oben (Bataillon zeigt seine Kompanien).
- **Ereignismeldungen** im HUD: „2./Btl erreicht PL BLAU“, „Kp 3 unter starkem Feuer“, „Zug 1 hat Verluste 50 %“ (verbindet sich mit dem Korrekturpunkt Sichtbarkeit Logistik/Nahkampf).
- Meldungen mit Ortsbezug: Klick springt zur Stelle.

## 8. Bedienung und Darstellung

- **Taktische Zeichen** (Entscheidung offen, §9 Nr. 2): Rahmen nach Zugehörigkeit (blau Rechteck / rot Raute, angelehnt an APP-6/NATO), Truppengattungszeichen (Infanterie ✕, Panzer Oval, Artillerie Punkt …), Größenzeichen über dem Rahmen (•, ••, ••• Zug, | Kompanie, || Bataillon, ✕ Brigade), Kurzbezeichnung. **Eigene Platzhalterzeichnung** (keine fremden Grafiken), als Daten pro Gattung.
- **Kartenansicht** (Zoom weit): Verbände als taktische Zeichen am Schwerpunkt, Größe nach Ebene, Zusammenfassung nach Zoom (weit: Bataillone, näher: Kompanien, nah: Züge/Einheiten).
- **Auftragsleiste** je nach gewählter Ebene (Auftragsarten aus §3.1), Zeichenwerkzeuge für Steuerungsmittel.
- **Gliederungsbaum** mit Zeichen, Stärke und Auftrag je Knoten.

## 9. Gegner-KI höherer Ebene

- **Bataillons-/Brigade-KI:** wählt Auftrag nach Lage und Kräfteverhältnis (Angreifen bei Überlegenheit 3:1 im Schwerpunkt, sonst Verteidigen/Verzögern), bildet Schwerpunkt, hält Reserve, setzt Artillerie auf erkannte Ziele, fordert Luftunterstützung an (Kapitel C).
- Nutzt dieselbe Zerlegung wie der Spieler (eine Implementierung für beide Seiten).

## 10. Datenmodell

- `UMilMissionDefinition` (Auftragsart, erlaubte Ebenen, Zerlegungsregeln nach Doktrin-Rollen, Breite, Reservenanteil).
- `FMilMission` je Verband (Art, Steuerungsmittel-IDs, Phase, Vorgänger-Auftrag), stabil per ID (Multiplayer).
- `FMilControlMeasure` (Typ, Name, Polygon/Linie, Fraktion) in einem `UMilControlMeasureSubsystem`.
- Befehlsweg: `FMilCommandRequest` mit Ziel-Verband und Auftrag; Verzug als Warteschlange mit Ausführungszeitpunkt im Befehlssystem.
- Knoten erhalten `OriginalParent` (Rückführen), `CommandPost` (Einheit/Fahrzeug/Bauwerk).

## 11. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| D-M1 Steuerungsmittel | Streifen, Phasenlinien, Ziele, Räume zeichnen, speichern, anzeigen | Test: Steuerungsmittel anlegen/ändern; Sichttest |
| D-M2 Aufträge Kompanie | Auftragsdatenmodell, Angreifen/Verteidigen/Marsch für Kompanien, Zerlegung auf Züge | PIE: Kompanie greift in zwei Streifen an, Reserve folgt |
| D-M3 Aufträge Bataillon/Brigade | Zerlegung über mehrere Ebenen, Verzögern, Sichern, Bereitstellen, Neuplanung | PIE: Bataillon verteidigt, Reserve tritt zum Gegenangriff an |
| D-M4 Gefechtsstände und Befehlsverzug | Gefechtsstand, Ausfall und Übernahme, Szenario-Stufe Sofort/Verzug | PIE: Ausfall des Gefechtsstands verzögert Neuplanung |
| D-M5 Unterstellen und Kampfgruppen | Unterstellen per Ziehen, Kampfgruppe bilden/rückführen, Versorgungszuordnung | Test: Ebenenregeln, Rückführen |
| D-M6 Meldungen und taktische Zeichen | Lage- und Ereignismeldungen, taktische Zeichen, Kartenansicht nach Zoom | Sichttest |
| D-M7 Gegner-KI höherer Ebene | Bataillons-/Brigade-KI mit Schwerpunkt und Reserve | PIE: KI-Bataillon greift mit Schwerpunkt an |
| D-M8 Abschluss | Lastfall **Brigade** (zwei Bataillone gegeneinander, ~3000 Einheiten), Übungskarte, Doku | Tag `command` |

## 12. Leistung

- Zerlegung und Neuplanung ereignisgesteuert bzw. gestaffelt (Kompanie 1 Hz, Bataillon 0,2 Hz) – kein Aufwand je Schritt.
- Taktische Zeichen: Zusammenfassung nach Zoom (wenige Zeichen statt tausender Einheiten).
- Budget-Vorschlag: Lastfall **Brigade** ≤ 10 / ≤ 15 ms (mehr Einheiten als die bisherigen Lastfälle).

## 13. Abhängigkeiten

- **Kapitel I** (Gliederungen): vollständige Bataillons-/Brigade-Templates mit Doktrin-Rollen – Voraussetzung für D-M3.
- **Kapitel G** (Funk): Stufe „Verbindung“ aus §5 kommt mit G; D funktioniert ohne G mit Sofort/Verzug.
- Taktik-Nacharbeit (Sichttest): die Zug-/Gruppen-KI ist die unterste Ebene der Zerlegung – Nacharbeit sinnvollerweise vor D-M2.

## 14. Offene Entscheidungen

1. **Befehlsverzug:** Stufen Sofort / Verzug / Verbindung als Szenario-Einstellung – ja? Standard?
2. **Taktische Zeichen** angelehnt an NATO/APP-6 als eigene Platzhalterzeichnung – ja?
3. **Höchste führbare Ebene:** Brigade (Division nur als Rahmen) oder auch Division?
4. **Halt an Phasenlinien** standardmäßig an (Teile warten aufeinander) oder aus?
5. **Durchgriff** auf Soldaten bei Verzug: Verzug summiert (Vorschlag) oder Durchgriff immer sofort?
6. **Reihenfolge:** Taktik-Nacharbeit vor D-M2 einschieben – ja?

## 15. Ergebnis (Abschluss D-M8, 2026-10-19)

| Meilenstein | Umgesetzt |
|---|---|
| D-M1 Steuerungsmittel | `MilControlMeasure` (Core: Phasenlinie, Streifen, Ziel, Verfügungsraum, Sammelpunkt; Umriss, Seite, Abstand, Teilstreifen, Namen „PL BLAU/ROT …“), `UMilControlMeasureSubsystem` (Anlegen, Größe, Löschen, Suche), `AMilControlMeasureActor` (Balken und Beschriftung, nur für die eigene Fraktion sichtbar); Kopfleiste „Planung“: PL, Streifen, Ziel, VR, SP, Löschen; Strg+Mausrad ändert die Größe |
| D-M2 Aufträge Kompanie | Rolle `Reserve`, `UMilDoctrineDefinition::ReserveDistance`, Teilstreifen je Unterverband (`FMilTacticalLane`); Doktrinen Kompanie/Bataillon/Brigade „zwei vorn, eine Reserve“; Befehlskette nutzt den Streifen bzw. das Ziel der Fraktion; Brigade-Template |
| D-M3 Aufträge Bataillon/Brigade | Befehle Bereitstellen, Sichern, Verzögern (Zug bis Brigade); Kettenüberwachung alle 2 s: Verzögern – Teil unter 75 % weicht hinter die Reserve aus; Neuplanung – erforderlicher Teil unter 50 % → Reserve übernimmt dessen Auftrag |
| D-M4 Gefechtsstände und Befehlsverzug | `MilCommandDelay` (Zug 5 s, Kompanie 10 s, Bataillon 30 s, Brigade 60 s, Durchgriff summiert); Szenario-Schalter `bCommandDelay` (Standard aus = sofort); Gefechtsstand fällt mit dem Führer aus (Kompanie 60 s, Bataillon 180 s, Brigade 300 s): Verzug länger, Neuplanung ruht |
| D-M5 Unterstellen und Kampfgruppen | `AttachOrg` (Ebenenregel), `FormTaskForce` (Kampfgruppe auf der nächsthöheren Ebene), `RestoreOrg` (zurück zum Herkunftsverband, Kampfgruppe aufgelöst); Befehle „Unterstellen“ (scharf, Ziel anklicken), „Kampfgruppe bilden“, „Rückführen“ |
| D-M6 Meldungen und taktische Zeichen | `UMilReportSubsystem` (1 Hz): Phasenlinie erreicht, Verluste 50/75 %, starkes Feuer, Feindkontakt, Auftrag erfüllt, Gefechtsstand ausgefallen, Reserve eingesetzt, weicht aus; Lagemeldung je Verband (Stärke, Munition, Moral, Unterdrückung, Kontakt); taktische Zeichen ab 150 m Kameraabstand (Zug, ab 375 m Kompanie, ab 750 m Bataillon): eigene blau als Rechteck mit Gattung, Größenzeichen und Stärke, erkannte Gegner rot als Raute |
| D-M7 Gegner-KI höherer Ebene | Führungs-KI für oberste Verbände ab Bataillon (`MilSim::OrgAI::DecideCommand`, alle 30 s, neue Verbände sofort): Feindgruppen aus der Kontaktliste, Verzögern unter 50 % Stärke, Angriff ab 2 : 1 auf den Schwerpunkt (schwächste nahe Feindgruppe) bzw. auf das Szenarioziel ohne Feindlage, sonst Verteidigen; der Auftrag wird nach Doktrin mit Reserve zerlegt |
| D-M8 Abschluss | Lastfall **Brigade** (Bataillone je Seite, Angriff nach Doktrin gegen die Führungs-KI), Übungskarte `L_Command_Test` (2 km × 1,5 km, Bataillon gegen Bataillon, Ortschaft in der Mitte), Doku |

**Messung (Lastfall Brigade, 5 120 Soldaten in 20 Bataillonen, Mittel / p99 in ms):** **6,14 / 11,08** (Ziel ≤ 10 / ≤ 15). Alle 14 Lastfälle mit 5 000 Soldaten bestanden: Armor 7,21 / 10,59, Mech 7,40 / 11,52, Supply 5,93 / 10,53, Combined 5,70 / 11,96, Fight 5,38 / 9,04, Tactics 4,09 / 6,14, Assault 3,85 / 6,17, Urban 3,50 / 5,77, Order 3,48 / 5,25, Fortified 3,28 / 5,08, Move 3,04 / 4,58, Idle 2,44 / 3,77, Far 2,08 / 3,57.

**Bekannte Einschränkungen:** Halt an Phasenlinien nicht umgesetzt (Entscheidung „aus“); Unterstellen über scharfen Knopf und Klick statt Ziehen im Baum; keine eigene Versorgungszuordnung beim Unterstellen (Logistik folgt dem Organisationsbaum wie bisher); Stufe „Verbindung“ (Funk) erst mit Kapitel G; Meldungen nur als Textliste oben rechts (kein Klick zum Springen), Lagemeldung nur über die Schnittstelle (`GetSituation`, keine eigene Anzeige); Gattungszeichen grob abgeleitet (Kette → Panzer, Räder → mechanisiert, Mörser/Geschütz → Artillerie, Pioniere, Logistik, sonst Infanterie); die Führungs-KI kennt nur Angriff, Verteidigung, Verzögerung (kein Umfassen, kein gezielter Reserveeinsatz über die Doktrin hinaus) und befiehlt bei Verteidigung neu, wenn der Verband mehr als 50 m abgedrängt wurde; Lastfall Brigade mit Bataillonen (Brigade-Template wäre zu breit für die Stress-Karte).
