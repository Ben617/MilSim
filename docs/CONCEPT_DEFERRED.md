# CONCEPT_DEFERRED.md – Kapitel Zurückgestellte Punkte

Stand: 2026-10-19. **Abgeschlossen** (Z-M1 … Z-M7, Tag `deferred`; Entscheidungen §7a, Ergebnis §8). Auswahl des Benutzers (2026-10-13): **Panzer**, **Rauch als Sichtsperre**, **Minen verlegen / Schützenminen / IEDs für den Spieler**, **Bauvorschau**. Weiter zurückgestellt: Sanität und Verwundetentransport, Abschleppen, automatischer Nachschub für die Spielerseite. Reihenfolge danach: Phase 7 (große Karte).

## 1. Panzer

**Ausgangslage:** Fahrzeuge sind Radfahrzeuge bzw. Boote/Hubschrauber; Schadensmodell mit Panzerung je Seite (Front/Seite/Heck/oben), Durchschlag, Waffenkategorien, Totalverlust; geschützte Klassen (leicht/schwer) und `bArmorRequiresPenetration` nur in den Daten; Spezialisierung Panzerfahrer (`MilSim.Ability.TankDriver`) vorbereitet.

**Vorschlag:**
- **Kettenfahrzeug** (neue Bewegungsart): Wenden auf der Stelle, geringer Wenderadius, langsamer auf Straßen als Radfahrzeuge, besser im Gelände (Untergrundfaktoren), höherer Kraftstoffverbrauch; **walzt Stacheldraht nieder** (Sperre zerstört beim Überfahren), Panzersperren bleiben Sperren.
- **Turm:** Waffenstation mit eigener Drehung unabhängig von der Wanne (vorhanden als Station mit Richtbereich 360°), **Hauptwaffe** (Kanone: Panzergranate mit hohem Durchschlag, Sprenggranate gegen Infanterie/Stellungen) und **Koaxial-MG**; Ladezeit der Kanone, Munitionswahl nach Ziel (Fahrzeug → Panzergranate, Soldaten/Bauwerk → Sprenggranate).
- **Panzerung:** schwer, `bArmorRequiresPenetration` (Gewehre/MG wirkungslos), Panzerfaust nur von der Seite/hinten sicher wirksam, Treffer auf Turm/Wanne; Ausfall von Kette (bewegungsunfähig), Kanone, Optik.
- **Besatzung:** Kommandant, Richtschütze, Ladeschütze, Fahrer (Fahrer braucht `TankDriver`); ohne Ladeschütze langsameres Nachladen.
- **Verbände:** Panzerzug (3–4 Panzer), gemischt mit Infanterie möglich; Fahrzeugformationen vorhanden.
- **KI:** Panzer bekämpfen bevorzugt Fahrzeuge und Stellungen, Infanterie mit Panzerfaust bevorzugt Panzer (Flanke).
- **Platzhalter:** Quader mit Turmquader.

## 2. Rauch als Sichtsperre

**Ausgangslage:** Signalpistole legt eine Signalmarke (Grünring), Leuchtkugel erhellt; Sichtlinien laufen über WorldStatic-Strahlen; keine Rauchwolke.

**Vorschlag:**
- **Nebelgranaten:** Handgranate „Nebel“ (Soldaten, Bestand), Mörser-/Geschütz-Nebelgeschoss (Feueranforderung mit Munitionsart „Nebel“), Nebelwurfanlage am Panzer (Selbstschutz bei Beschuss).
- **Rauchwolke** als Simulationsobjekt: Ort, Radius (wächst in ~3 s auf z. B. 10 m), Dauer (~40 s), Wind-Drift (Szenario-Wind), Dichte nimmt am Ende ab.
- **Wirkung:** Sichtlinien, die eine Wolke durchqueren, gelten als **verdeckt** (Zielsuche, Aufklärung, Wahrnehmung); Schüsse ins Ungewisse nur bei Niederhalten auf bekannte Orte; Erkennung von Einheiten **in** der Wolke stark verringert. Prüfung als 2D-Kreis gegen die Sichtstrecke (billig, vor dem Welt-Strahl).
- **Darstellung:** Platzhalter (halbtransparente Kugeln), Minimap-Kreis.
- **KI:** Rückzug und Verwundetenbergung (später) unter Nebel; Angriff mit Nebel vor dem Einbruch (Taktik-Phase).

## 3. Minen verlegen, Schützenminen, IEDs für den Spieler

**Ausgangslage:** Panzerminenfelder und IEDs nur aus dem Szenario; Wissen je Fraktion, Auslösung, Aufklären, Gasse räumen, Entschärfen vorhanden.

**Vorschlag:**
- **Gut „Minen“** (`MilSim.Supply.Mines.AntiTank`, `…AntiPersonnel`) im Laderaum (Pionier-Lkw) bzw. Trupp-Bestand.
- **Minenfeld verlegen:** Befehl „Minen verlegen“ (Pioniere mit `MineLaying`): Fläche per Rechtsklick (Vorschau §4), Zeit je Mine, Verbrauch aus dem Bestand; das Feld entsteht schrittweise, der Leger kennt es.
- **Schützenminen** (Entscheidung des Benutzers: aufnehmen; Hinweis: in vielen Staaten durch das Ottawa-Übereinkommen geächtet): Auslösung durch Soldaten nach Dichte je Meter Fußweg, Splitterwirkung (wie Handgranate), Räumen/Gasse wie bei Panzerminen; **abschaltbar** in den Szenario-Einstellungen.
- **IEDs für den Spieler:** Befehl „Sprengfalle legen“ (Pioniere mit `Demolition`/Sprengmittel): Ort, Auslöser **Druckplatte**, **Annäherung** oder **Fernzündung** (Befehl „Zünden“ durch den Leger in Sichtweite bzw. Funkreichweite); verdeckt für den Gegner.
- **KI:** verteidigende KI legt Minen/IEDs vor ihrer Stellung, wenn Zeit und Material da sind.

## 4. Bauvorschau

**Ausgangslage:** Rechtsklick setzt die Baustelle sofort; Ausrichtung vom Schwerpunkt der Bauenden zum Ziel.

**Vorschlag:**
- Nach Wahl eines Bauwerks in der Leiste folgt eine **Vorschau** dem Mauszeiger: Grundriss als halbtransparenter Quader, **grün** (gültig) bzw. **rot** (ungültig: außerhalb des Navmesh, überlappt Bauwerk/Hindernis, im Wasser).
- **Drehen:** Mausrad bzw. Q/E (während der Vorschau), Ausrichtung optional automatisch zur Feindrichtung; **Linien ziehen** für Graben/Stacheldraht (Linksklick halten → mehrere Abschnitte aneinander).
- **Setzen:** Rechtsklick; Shift = weitere Bauwerke derselben Art; Escape bricht ab.
- Dieselbe Vorschau für Minenfeld-Flächen und IED-Orte (§3).

## 5. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| Z-M1 Bauvorschau | Vorschau-Actor, Gültigkeitsprüfung, Drehen, Linienbau, Shift-Mehrfach | Test der Gültigkeitsprüfung, Sichttest |
| Z-M2 Rauch | Rauchwolke (Wachsen, Drift, Dauer), Sichtlinien-Sperre in Zielsuche/Wahrnehmung, Nebelhandgranate und Nebelgeschoss | PIE: Gruppe hinter Nebel wird nicht beschossen; nach Auflösen wieder |
| Z-M3 Kettenfahrzeug | Bewegung (Wenden auf der Stelle, Gelände), Draht niederwalzen, Panzerfahrer-Sitzregel | PIE: Panzer wendet auf der Stelle, walzt Draht nieder |
| Z-M4 Panzer: Turm und Kanone | Turm, Kanone (Panzer-/Sprenggranate, Munitionswahl), Koax-MG, schwere Panzerung, Ausfälle, Panzerzug-Template | PIE: Panzer zerstört Jeep, Gewehrfeuer wirkungslos, Panzerfaust von der Seite wirkt |
| Z-M5 Minen verlegen | Gut Minen, Befehl „Minen verlegen“ (Fläche, Zeit, Verbrauch), Schützenminen (abschaltbar) | PIE: Pioniere verlegen ein Feld, gegnerischer Jeep bzw. Soldat löst aus |
| Z-M6 IEDs für den Spieler | Befehl „Sprengfalle legen“, Auslöser inkl. Fernzündung, Befehl „Zünden“; KI legt Minen/IEDs | PIE: ferngezündete Sprengfalle trifft Gegner |
| Z-M7 Abschluss | Lastfall **Armor** (Panzer- und Mech-Verbände mit Nebel), Übungskarte, Doku | Tag `deferred` |

## 6. Leistung

- Rauch: Prüfung Sichtstrecke gegen wenige Kreise (Raster der Wolken), nur vor einem Welt-Strahl.
- Panzer: wie Fahrzeuge (Stationsziel gestaffelt, L-M4); Kanone mit wenigen Schüssen.
- Schützenminen: Prüfung nur für Soldaten im Raster nahe einem Feld (wie Panzerminen).
- Budget-Vorschlag: Lastfall **Armor** ≤ 8 / ≤ 12 ms; übrige nicht schlechter.

## 7. Offene Entscheidungen

1. **Reihenfolge der Meilensteine:** wie vorgeschlagen (Vorschau zuerst, weil Minen/IEDs sie nutzen) oder Panzer zuerst?
2. **Panzer:** ein Typ (Kampfpanzer) zum Start oder zusätzlich ein Schützenpanzer (Infanterie an Bord, Maschinenkanone)?
3. **Kanone gegen Infanterie:** Sprenggranate automatisch gegen Soldatengruppen/Stellungen – ja?
4. **Rauch:** auch Nebelwurfanlage am Panzer (Selbstschutz automatisch bei Beschuss) – ja?
5. **Wind:** fester Szenario-Wind (Richtung/Stärke) für die Rauchdrift – reicht das?
6. **Schützenminen:** wie gewünscht aufnehmen, standardmäßig **eingeschaltet** oder **ausgeschaltet** (Szenario-Schalter)?
7. **IED-Fernzündung:** Leger muss das Ziel sehen (Sichtweite) bzw. Funker im Verband – passt das?
8. **Budget:** Lastfall Armor ≤ 8 / ≤ 12 ms – passt das? Und die Budgets aus dem Leistungskapitel (Fight 5,5–6,0, Supply 6,4, Mech 7,7–8,0 ms) als neue Grenzen annehmen?

## 7a. Entscheidungen (Benutzer 2026-10-19: „ok, mache Z“ mit den Vorschlägen)

1. Reihenfolge wie vorgeschlagen (Vorschau zuerst). 2. Nur Kampfpanzer; Schützenpanzer in Kapitel A. 3. Sprenggranate automatisch gegen Soldaten/Stellungen. 4. Nebelwurfanlage automatisch bei Beschuss. 5. Fester Wind je Szenario. 6. Schützenminen standardmäßig **aus** (Szenario-Schalter). 7. IED-Fernzündung braucht Sicht oder einen Funker. 8. Budget Armor ≤ 8 / ≤ 12 ms.

## 8. Ergebnis (Abschluss Z-M7, 2026-10-19)

| Meilenstein | Umgesetzt |
|---|---|
| Z-M1 Bauvorschau | `AMilBuildPreviewActor` (halbtransparenter Quader, grün/rot), `CanPlaceStructure`/`CanPlaceArea` (Navmesh an Mitte und Ecken, Wasser, Überlappung), Strg+Mausrad dreht (15°), Shift+Rechtsklick setzt und bleibt scharf, Linienbau schließt an den letzten Abschnitt an, Escape bricht ab; `FMilCommandRequest::bHasTargetYaw/TargetYaw`; ungültige Plätze lehnt auch der Befehl ab |
| Z-M2 Rauch | `MilSmoke` (Core: Wachsen, Wind, Ausdünnen, Strecke gegen Kreis), `UMilSmokeSubsystem` (Wolken, Darstellung mit 5 Hz), `AMilScenarioSettingsActor` (Wind, Schützenminen); Sperre in Zielsuche, Stationen, Zusatzwaffen und Wahrnehmung (nicht in der Splitterdeckung); Nebelhandgranate (Befehl „Nebelgranate“, 1 je Soldat), Feueranforderung „Feuer Nebel“ |
| Z-M3 Kettenfahrzeug | `bTracked`: bei großer Abweichung auf der Stelle wenden (35°/s), walzt Stacheldraht beim Überfahren nieder (`UpdateCrushing`, `DestroyStructure`); Kampfpanzer und Panzerbesatzung, Fahrersitz nur mit `TankDriver` |
| Z-M4 Panzer | Kanone im Turm (Spreng-/Panzergranate, Fahrzeuge zuerst, Ladeschütze: ohne ihn halb so schnell), Koax-MG vom Richtschützen, Sprenggranate mit Splitterwirkung (auch an Bauwerken), Panzerung je Seite (Panzerfaust nur Seite/Heck/oben), Nebelwurfanlage (2 Salven), Panzerzug |
| Z-M5 Minen verlegen | `StartLayMines` (Feld 10 × 20 m, 4 s Arbeit je Mine, Gut aus Laderaum/Depot), Panzer- und Schützenminen (Soldaten lösen aus, Splitter; nur mit Szenario-Erlaubnis), Vorschau, Güter `MilSim.Supply.Mines.*`, Transport-Lkw führt Minen mit |
| Z-M6 Sprengfallen für den Spieler | `StartPlaceIED` (Druckplatte/Annäherung/Fern, 15 s, Sprengladung bzw. 10 kg Sprengmittel), `DetonateRemote` (Sicht ohne Rauch oder Funker), Befehle „Sprengfalle …“ und „Zünden“; Pionier-KI legt beim Halten ein Minenfeld 25 m vor der Stellung; die KI läuft jetzt auch ohne vorhandene Bauwerke (höchstens 8 neue Bauaufträge je Prüfung) |
| Z-M7 Abschluss | Lastfall **Armor**, Übungskarte `L_Deferred_Test`, Doku |

**Messung (5 040 bzw. 5 056 Soldaten, Mittel / p99 in ms):** Armor **7,19 / 11,02** (Ziel ≤ 8 / ≤ 12), Fight 5,36 / 8,49, Combined 5,36 / 12,55, Supply 5,87 / 10,22, Mech 7,23 / 10,45, Fortified 3,29 / 5,04, Idle 2,65 / 4,17 – kein Lastfall schlechter als zum Abschluss des Kapitels Leistung (Fight 5,95, Combined 6,22, Supply 6,40, Mech 8,03, Idle 2,48 bei ±5 % Streuung).

**Bekannte Einschränkungen:** Platzhalter-Darstellung (Panzer ohne Turmmodell, Rauch als Kugeln, Minenfelder nur auf der Minimap der wissenden Seite); der Pfadplaner meidet Draht (Kosten 25), Panzer walzen ihn nur, wenn sie darüber fahren; Ausfall der Optik nicht modelliert (nur Antrieb, Bewaffnung, Besatzung, Rumpf); Ladeschützenregel ungetestet im PIE (nur Code); Sprengfallen der KI nicht umgesetzt (nur Minenfelder); Fernzündung prüft Sicht vom Soldaten zur Sprengfalle, nicht zum Ziel.

