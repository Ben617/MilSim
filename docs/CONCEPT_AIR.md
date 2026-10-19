# CONCEPT_AIR.md – Kapitel C: Luftstreitkräfte (Fahrzeugtypen)

Stand: 2026-10-19. **Detailkonzept, Entscheidungen §8 offen.** Grundlage: `docs/CONCEPT_FORCES.md` §4 und §9 (Drohnen ja, Jagdflugzeuge ja, stark vereinfacht bis Phase 7). Vorhanden: Transporthubschrauber (Flugmodell schwebend, Landezonen, Ein-/Aussteigen). Gegenspieler: Flugabwehr aus Kapitel A (§2.5) und B (§2.4).

Alle Typen generisch, Platzhalterdarstellung.

## 1. Typenkatalog

### 1.1 Hubschrauber

| Typ | Besatzung / Plätze | Bewaffnung / Gerät | Rolle |
|---|---|---|---|
| Leichter Mehrzweckhubschrauber | 2 / 6 | Türschützen-MG | Verbindung, Verwundetentransport (Kapitel A Sanität), Beobachtung |
| Transporthubschrauber (mittel) | 3 / 12–16 | 2 Türschützen-MG | vorhanden; Luftlandung |
| Schwerer Transporthubschrauber | 4 / 30 oder Außenlast | MG | Lasten am Haken (leichte Fahrzeuge, Geschütze, Material) |
| Kampfhubschrauber | 2 | Bordkanone, Panzerabwehr-Lenkflugkörper (8), Raketen, Luft-Luft-Flugkörper (2) | Panzerabwehr, Luftnahunterstützung, Deckungsflug |
| Aufklärungs-/Verbindungshubschrauber | 2 | MG, Mastvisier | Aufklärung, Zielzuweisung |
| Bordhubschrauber (Marine) | 3 | Torpedo, Sonarboje | U-Jagd (Kapitel B) |

### 1.2 Drohnen

| Typ | Reichweite / Dauer | Gerät | Rolle |
|---|---|---|---|
| Kleindrohne (Trupp) | 2 km / 30 min | Kamera | Aufklärung auf Gruppen-/Zugebene, Start aus der Hand |
| Aufklärungsdrohne (taktisch) | gesamte Karte / 4 h | Tag-/Nachtkamera, Zielmarkierung | Aufklärung für Bataillon/Artillerie |
| Kampfdrohne | gesamte Karte / 6 h | 2–4 Lenkflugkörper | Präzisionsschlag, Aufklärung |
| Loitering Munition (Kamikazedrohne) | 10 km / 30 min | Gefechtskopf | kreist, greift zugewiesenes oder selbst erkanntes Ziel an |
| FPV-Drohne | 3 km / 10 min | Gefechtskopf klein | Einzelziel, vom Bediener gesteuert (Trupp) |

### 1.3 Flugzeuge

| Typ | Besatzung | Bewaffnung | Rolle |
|---|---|---|---|
| Erdkampfflugzeug | 1 | Bordkanone, Bomben, Raketen, Lenkflugkörper | Luftnahunterstützung (Anforderung) |
| Mehrzweckkampfflugzeug | 1–2 | Luft-Luft-Flugkörper, gelenkte Bomben | Luftüberlegenheit, Abriegelung |
| Transportflugzeug | 3 / 60 Fallschirmjäger oder Lasten | – | Fallschirmabsprung, Versorgungsabwurf |
| Aufklärungsflugzeug (optional) | 2 | Sensoren | großflächige Aufklärung |

## 2. Neue Systeme

### 2.1 Flugmodelle
- **Hubschrauber** (vorhanden) erweitert: Höhenstufen **Tiefflug** (Geländefolge, 15–30 m, schwer zu erfassen, hinter Deckung verborgen), **Normal** (100 m), **hoch** (500 m, außerhalb leichter Waffen, sichtbar für Radar); „Pop-up“-Angriff (aus der Deckung steigen, feuern, absinken).
- **Flugzeug** neu: Mindestgeschwindigkeit, Kurvenradius, kein Schweben; Bahnen als **Anflug – Waffeneinsatz – Abflug**; startet und landet außerhalb der Karte (Kartenrand = Flugplatz), da die Karte für Startbahnen zu klein ist.
- **Drohne:** langsam, Kreisbahn über einem Punkt, sehr leise/klein (geringe Erfassbarkeit), Bediener am Boden (Verbindung: mit Kapitel G Reichweite).

### 2.2 Luftziele in Wahrnehmung und Kampf
- Eigene Liste der Luftfahrzeuge (wenige) mit Höhe; Sichtlinien aus der Höhe (weit), Erfassung durch Bodenverbände nach Höhe, Geschwindigkeit, Geräusch.
- Waffen gegen Luftziele: Handwaffen (nur Hubschrauber/Drohnen tief, geringe Wirkung), MG, Flugabwehr (Kapitel A), tragbare Flugabwehr-Flugkörper (Infanterie, neuer Trupp).
- Schaden: Hubschrauber/Flugzeug mit Abteilungen (Triebwerk, Rotor, Waffen); schwerer Schaden → Notlandung (Hubschrauber) bzw. Absturz (Besatzung kann aussteigen, später).
- **Täuschkörper** (Flares/Chaff): Anzahl je Luftfahrzeug, verringern die Trefferwahrscheinlichkeit von Flugkörpern.

### 2.3 Luftnahunterstützung (CAS)
- **Anforderung** wie Feueranforderung (K-M6), Ziel = Ort oder markiertes Ziel (Rauch, Laser durch Aufklärer/Drohne), Verfügbarkeit je Szenario (z. B. 3 Einsätze), Anflugzeit (z. B. 60 s), Gefahr durch Flugabwehr im Zielgebiet.
- Flugzeug fliegt vom Kartenrand an, wirft/feuert, fliegt ab; Kampfhubschrauber bleiben (Hubschrauber als Einheit unter Spielerbefehl).

### 2.4 Drohnensteuerung
- Befehl „Aufklären über Ort“: Drohne kreist, Kontakte in ihrem Sichtkegel werden dem Lagebild gemeldet.
- Kampfdrohne/Loitering Munition: „Ziel zuweisen“ oder „Raum überwachen und Ziele der Art X angreifen“ (Freigabe nach ROE).
- Abwehr: Flugabwehr, **Störsender** (später, mit Kapitel G elektronische Kampfführung).

### 2.5 Luftlandung und Fallschirm
- Schwerer Hubschrauber: **Außenlast** (Fahrzeug hängt am Seil, Hubschrauber langsam, Absetzen am Ziel).
- Transportflugzeug: Absprung über Absprungzone (Fallschirmjäger verteilen sich mit Streuung, sammeln sich am Boden), Versorgungsabwurf (Gut landet als Depot).

### 2.6 Luftkampf (vereinfacht)
- Jagdflugzeuge: Luft-Luft-Flugkörper auf große Entfernung, Bordkanone nah; auf der heutigen Karte ein „Luftraum“ über der Karte mit Lufthoheit je Seite (Abstrakt: bei gegnerischer Lufthoheit sind CAS-Einsätze gefährdet).

## 3. Datenmodell

- `UMilVehicleDefinition` mit `Domain = Air`, Rolle (`MilSim.VehicleRole.UtilityHelo`, `.TransportHelo`, `.HeavyHelo`, `.AttackHelo`, `.ScoutHelo`, `.NavalHelo`, `.SmallUAV`, `.ReconUAV`, `.CombatUAV`, `.LoiteringMunition`, `.FPV`, `.CAS`, `.Fighter`, `.Transport`), `FlightModel` (Hover/FixedWing/Drone), `MinSpeed`, `TurnRadius`, `AltitudeBands`, `Countermeasures`, `Endurance`.
- Szenario: verfügbare Luftunterstützung (Art, Anzahl Einsätze, Anflugzeit), Lufthoheit.
- Infanterietrupps: Flugabwehrtrupp (tragbare Flugkörper), Drohnentrupp (Kleindrohne/FPV).

## 4. KI

- Kampfhubschrauber: Deckungsflug, Pop-up-Angriff auf Fahrzeuge, Rückzug bei Flugabwehr-Erfassung.
- Drohnen: Aufklärungsrouten über vermuteten Feind; Kampfdrohnen greifen Fahrzeuge an.
- Gegner fordert CAS an, wenn er unter Druck ist und Einsätze hat.

## 5. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| C-M1 Luftziele und Höhenstufen | Liste der Luftfahrzeuge, Höhenstufen, Erfassung/Bekämpfung von Luftzielen, Schaden/Notlandung | PIE: MG trifft tieffliegenden Hubschrauber, nicht den hohen |
| C-M2 Kampfhubschrauber | Bordkanone, Lenkflugkörper (aus A-M3), Deckungsflug, Pop-up, Täuschkörper | PIE: Kampfhubschrauber zerstört Panzer aus der Deckung |
| C-M3 Drohnen Aufklärung | Kleindrohne, taktische Drohne, Kreisbahn, Meldung ins Lagebild | PIE: Drohne deckt Gegner auf |
| C-M4 Kampfdrohnen | Kampfdrohne, Loitering Munition, FPV, Zielzuweisung, Freigabe nach ROE | PIE: Loitering Munition trifft Fahrzeug |
| C-M5 Flugzeuge und CAS | Flugmodell Flugzeug, Anflug vom Kartenrand, CAS-Anforderung, Verfügbarkeit | PIE: CAS-Einsatz auf markiertes Ziel |
| C-M6 Lasten und Fallschirm | Außenlast, schwerer Hubschrauber, Transportflugzeug, Absprung, Versorgungsabwurf | PIE: Jeep als Außenlast, Fallschirmjäger sammeln sich |
| C-M7 Luftkampf und Abschluss | Jagdflugzeug, Lufthoheit (vereinfacht), Lastfall **Air** (Luft-Boden-Gefecht mit Flugabwehr), Doku | Tag `air` |

## 6. Leistung

- Luftfahrzeuge sind wenige (≤ 50); Abfragen Boden → Luft über die kleine Liste, nicht übers Raster.
- Sichtlinien aus großer Höhe: gestaffelt (2 Hz), Erkennung über den vorhandenen Wahrnehmungsablauf.
- Budget-Vorschlag: Lastfall **Air** ≤ 8 / ≤ 12 ms.

## 7. Abgrenzung

- Flugplätze, Startbahnen, echte Luftkriegsführung über große Räume: Phase 7. Bordhubschrauber (Marine) braucht Kapitel B.

## 8. Offene Entscheidungen

1. **Flugzeuge vom Kartenrand** (kein Flugplatz auf der Karte) – ja?
2. **FPV-Drohnen** direkt steuerbar (eigene Steuerung, viel Aufwand) oder nur als „Ziel zuweisen“ wie Loitering Munition?
3. **CAS:** begrenzte Einsätze je Szenario (z. B. 3) – ja?
4. **Luftkampf:** abstrakt (Lufthoheit als Szenario-Wert) bis Phase 7 – ja?
5. **Tragbare Flugabwehr** für Infanterie (neuer Trupp) in C aufnehmen?
6. **Abstürze:** Besatzung kann überleben/aussteigen oder Totalverlust?
