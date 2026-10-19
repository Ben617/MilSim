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
