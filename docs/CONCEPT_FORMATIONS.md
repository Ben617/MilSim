# CONCEPT_FORMATIONS.md – Formationskapitel

Stand: 2026-10-12. **Abgeschlossen** (F-M1 … F-M7, Tag `formations`). Abweichungen: Fahrzeugformationen über **Strg** + Ziffernblock (Shift erzeugt unter Windows bei NumLock Navigationstasten); Blickrichtung je Platz wirkt nur auf die Darstellung; Fahrzeuge richten sich am Platz auf der Stelle aus; Fight-Mittel 4,52 ms vom Benutzer akzeptiert. Grundlage: Vorgaben des Benutzers (2026-10-12), Formationssystem aus P2-M2/P4-M3 (`docs/ARCHITECTURE.md`), Fahrzeuge aus Phase 5 (`docs/CONCEPT_PHASE5.md`).

## 1. Ziel

Formationen als **taktische Ordnungen je Führungsebene** für Soldaten und Fahrzeuge, dazu eine Anzeige, welche Formationen die Auswahl annehmen kann, und eine bessere Kennzeichnung von Wasser und Ufer.

Vorgaben des Benutzers:

| Ebene | Formationen (Benutzer, 2026-10-12) | Standardform |
|---|---|---|
| Trupp | **Keil**, **Diamant**, **Linie hintereinander**, **Linie nebeneinander**, **360°** | Keil |
| Gruppe | **Schützenreihe**, **Schützenrudel**, **Linie hintereinander**, **Linie nebeneinander**, **360°** | Schützenreihe |
| Zug | **Kolonne 3 × x** (Block), **hintereinander**, **nebeneinander** (Gruppen) | nebeneinander |
| Kompanie und höher | **hintereinander**, **nebeneinander** (Untereinheiten) | nebeneinander |
| Fahrzeuge | **hintereinander** (Kolonne), **nebeneinander** (Gefechtsgliederung) im Stand und in Fahrt; **360°-Sicherung**, **verteilte Aufstellung** nur im Stand | hintereinander |

Standardform = Form, die ein Verband ohne Befehl einnimmt (beim Erzeugen, ohne Vorgabe, bei nicht erlaubter Form aus alten Daten). Ersatzform in Bewegung für 360°/verteilt: Trupp Keil, Gruppe Schützenreihe, Fahrzeuge hintereinander.

Außerdem:
- Eine **Anzeige**, welche Formationsarten die ausgewählte Einheit annehmen kann.
- **Wasser und Ufer** besser kennzeichnen.

Nicht in diesem Kapitel, aber vorgemerkt: Taktiken und Nahkampf/Erfahrung, siehe `docs/ROADMAP.md`.

## 2. Ausgangslage (was schon trägt)

- **Anker/Versatz-Modell über die ganze Hierarchie** (`MilFormationLayout`):
  - Elemente sind Soldaten und Untereinheiten.
  - Nur die Wurzelanker laufen Pfade; die übrigen Soldaten folgen ihrem Platz und prüfen ihn am Navmesh.
  - Bei einem Wechsel nimmt jeder den nächstgelegenen Platz.
  - Nach Ausfällen werden nur die betroffenen obersten Verbände neu berechnet (P5-M0).
- **Formen bisher:** Linie, Kolonne, Keil, Block, Staffel links/rechts, Doppelkolonne. Abstände kommen aus den Daten, im Gefecht ×1,5 (`ContactSpacingFactor`).
- **Ebenenstandard** über `UMilEchelonDefinition::DefaultFormation`: Trupp Keil, Gruppe Kolonne, Zug und höher Linie.
- **Formation wählen:** Ziffernblock 1–7 mit fester Liste für alle Ebenen. Es wird nicht geprüft, ob die Form zur Ebene passt.
- **Fahrzeuge** haben keine Formation. Sie fahren nebeneinander zum Ziel, folgen einer abgesessenen Gruppe mit 20 m Abstand und weichen sich nicht aus.
- **Wasser** ist nur als Untergrund-Volumen vorhanden. Es ist nur über die Debug-Anzeige `MilSim.Debug.ShowSurfaces` sichtbar.
- Die **Blickrichtung** ist für alle Soldaten einer Formation gleich, nämlich die des Ankers. 360° und Beobachtungssektoren gibt es noch nicht.

## 3. Architektur

### 3.1 Formationskatalog je Ebene

- Neu in **`UMilEchelonDefinition`**:
  - `AllowedFormations` (Infanterie);
  - `AllowedVehicleFormations` (Fahrzeuge des Verbandes).
- **Prüfung im Befehlsweg:** `SetFormation` prüft gegen den Katalog. Ist die Form nicht erlaubt, wird abgelehnt (neuer Grund `FormationNotAllowed`).
- **Gilt für Spieler, KI und Szenario-Daten.**
  - Ein Verband mit einer nicht erlaubten Form (z. B. aus einem alten Template) nimmt den Ebenenstandard ein.

### 3.2 Neue Formationseigenschaften (`UMilFormationDefinition`)

| Feld | Bedeutung |
|---|---|
| `bStationaryOnly` | nur im Stand (360°, verteilt). Bei einem Bewegungsbefehl gilt die Ersatzform `MovingFormation` (z. B. 360° → Schützenreihe, Fahrzeuge → Kolonne). Nach Ankunft wird wieder die gewählte Form eingenommen |
| `FacingMode` | Blickrichtung je Platz: **Front** (wie bisher), **Außen** (vom Mittelpunkt weg, 360°), **Sektor wechselnd** (Schützenreihe: Erster nach vorn, Letzter nach hinten, dazwischen abwechselnd rechts/links) |
| `Jitter` | Versatz in Zentimetern; für die verteilte Aufstellung reproduzierbar aus der Verbands-ID |
| `Domain` | Infanterie oder Fahrzeug (für Katalog und Anzeige) |

- Die **Blickrichtung je Platz** wird neben dem Versatz gespeichert (`FFollowAssignment::FacingOffset`).
- Stehende Soldaten drehen sich in ihren Sektor. Das wirkt auf die Darstellung und bei der Zielwahl auf die bevorzugte Richtung.
- Die Wahrnehmung bleibt rundum. Einen Sichtkegel gibt es erst, wenn er in einem späteren Kapitel gebraucht wird.

### 3.3 Neue Formen (`EMilFormationShape`)

| Form | Aufbau (Formationsrahmen X = vorn) | Standardabstände |
|---|---|---|
| **Schützenreihe** | hintereinander, abwechselnd leicht links/rechts versetzt („Zickzack“); **Führer nach dem ersten Drittel** (Benutzer), Stellvertreter hinten; Sektor wechselnd | 5 m Tiefe, ±1 m seitlich |
| **Schützenrudel** | breit, zwei versetzte Reihen; **Führer in der Mitte** (Benutzer); alle nach vorn, die Äußeren sichern seitlich | 6 m seitlich, 4 m Tiefe |
| **Keil** (überarbeitet) | Führer vorn, Elemente abwechselnd schräg links/rechts hinten | 5 m / 4 m |
| **Diamant** | ein Element vorn, je eines links und rechts, eines hinten; bei mehr Elementen ein zweiter Ring | 5 m |
| **360°** | Ring um den Mittelpunkt, Blick nach außen, gleichmäßig verteilt; Radius nach Anzahl | Bogenabstand 5 m; nur im Stand |
| **Linie nebeneinander** | nebeneinander (vorhanden), Führer in der Mitte | 5 m |
| **Linie hintereinander** | gerade Reihe hintereinander (vorhandene Kolonne), Führer vorn | 5 m |
| **Zug-Kolonne 3 × x** | alle Soldaten des Zuges in drei Reihen hintereinander als ein Block, Zugführer vorn | 2 m seitlich, 3 m Tiefe |
| **Hintereinander / Nebeneinander** (Zug, Kompanie) | Untereinheiten hintereinander bzw. nebeneinander, jede in ihrer eigenen Form (vorhandene Kolonne/Linie auf Verbandsebene) | 10 m / 20 m Zwischenraum |
| **Fz-Kolonne** | Fahrzeuge hintereinander auf dem Pfad des ersten (Spur folgen statt Versatz, damit Kurven gefahren werden) | 25 m |
| **Fz-Gefechtsgliederung** | Fahrzeuge nebeneinander, Front zum Ziel | 50 m |
| **Fz-360°** | Kreis, Front nach außen | Radius 30 m; nur im Stand |
| **Fz-verteilt** | unregelmäßig in der Fläche, Mindestabstand, reproduzierbar | 50–100 m; nur im Stand |

- **Sonderform Zug-Kolonne:** Sie ordnet die Soldaten **flach**, also ohne Gruppen-Unterformationen. Dafür bekommt die Formationsberechnung eine neue Option „Untereinheiten auflösen“. Für Trupp-Formen auf Gruppenebene ist dieselbe Option denkbar, siehe §8.
- **Fahrzeugformationen:**
  - Sie gelten für alle Fahrzeuge im Teilbaum des Verbandes. Ein Zug (mot.) ordnet also seine drei Jeeps.
  - Fahrbefehle ersetzen das bisherige „nebeneinander zum Ziel“ durch die gewählte Form bzw. die Ersatzform in Fahrt.
  - Bei einer abgesessenen Gruppe beziehen die Fahrzeuge ihre Stellung **in ihrer Form** hinter der Infanterie, statt einzeln mit 20 m Abstand zu folgen.

### 3.4 Anzeige der möglichen Formationen

- **Panel**, Abschnitt „Formation“, für die Auswahl:
  - Liste der erlaubten Infanterie- und Fahrzeugformationen.
  - Die aktuelle Form ist hervorgehoben.
  - Jede Form zeigt ihre Taste.
  - Formen „nur im Stand“ sind in Bewegung grau, mit dem Hinweis auf die Ersatzform.
  - Jeder Eintrag ist **anklickbar**.
- **Tasten:** Sie richten sich nach dem Katalog der gewählten Ebene.
  - Ziffernblock 1 … n wählt die n-te erlaubte Infanterieform.
  - Shift + Ziffernblock wählt die Fahrzeugform.
- **HUD:** Kurzzeile mit der Form des gewählten Verbandes, z. B. „Gruppe: Schützenreihe · Fz: Kolonne“.
- **Mehrere Verbände verschiedener Ebenen:** Die Anzeige zeigt die Schnittmenge, oder je Ebene eine Zeile, falls die Schnittmenge leer ist.

### 3.5 Wasser und Ufer

- **`AMilSurfaceVolume` mit Untergrund Wasser** zeigt eine sichtbare **Wasserfläche**:
  - halbtransparentes Blau, eigenes Material per Python;
  - erzeugt in `OnConstruction`, also auch im Editor sichtbar.
- Dazu ein **Uferstreifen**: sandfarbener Rand, 5 m breit, um die Fläche.
- **Fehlermeldungen** werden eindeutiger, etwa bei einem Ziel im Wasser für Infanterie oder Landfahrzeuge („Ziel im Wasser“). Für Boote mit Ziel an Land meldet die HUD-Rückmeldung den Anlegepunkt.
- Optional: Wasser bekommt in der Übersichtskarte bzw. im Debug-Raster eine eigene Farbe (vorhandene Anzeige).

## 4. Meilensteine

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| F-M1 Katalog und Daten | `AllowedFormations`/`AllowedVehicleFormations`, Prüfung `FormationNotAllowed`, neue Felder (`bStationaryOnly`, `MovingFormation`, `FacingMode`, `Jitter`, `Domain`), Blickrichtung je Platz, Ersatzform in Bewegung | Core-Tests (Katalog, Ablehnung, Ersatzform, Blickrichtung); bestehende Formationstests grün |
| F-M2 Trupp-/Gruppenformen | Trupp: Keil (überarbeitet), Diamant, Linie hintereinander/nebeneinander, 360°; Gruppe: Schützenreihe, Schützenrudel, Linie hintereinander/nebeneinander, 360° (Soldaten beider Trupps gemeinsam geordnet); Daten-Assets und Kataloge | Core-Tests je Form (Plätze, Abstände, Blickrichtung); PIE: Trupp wechselt durch alle Formen, 360° nur im Stand, in Bewegung Schützenreihe |
| F-M3 Zug und Kompanie | Zug-Kolonne 3 × x (Untereinheiten auflösen), hintereinander/nebeneinander für Zug und Kompanie | Core-Tests; PIE: Zug marschiert als Block, wechselt auf nebeneinander ohne Kreuzungen |
| F-M4 Fahrzeugformationen | Fz-Kolonne (Spur folgen), Gefechtsgliederung, 360°, verteilt; Fahrbefehle und abgesessene Gruppe nutzen die Form | Core-Tests; PIE: Zug (mot.) fährt in Kolonne, hält und bildet 360°, Gefechtsgliederung beim Anfahren auf den Feind |
| F-M5 Anzeige | Panel-Abschnitt mit Liste, Hervorhebung, Klick, Tasten nach Katalog, HUD-Zeile | PIE: Anzeige wechselt mit der Auswahl, Klick setzt die Form, nicht erlaubte Form nicht angeboten |
| F-M6 Wasser/Ufer | Wasserfläche und Uferstreifen am Volumen, Meldungen | Sichttest; PIE-Tests unverändert grün (Wasserfläche ohne Kollision, sperrt weiter das Navmesh) |
| F-M7 Abschluss | Lasttests (Budgets unverändert), Reproduzierbarkeit, Doku, Sichttest | Tag `formations` |

## 5. Teststrategie

- Je Form ein Core-Test: Anzahl und Lage der Plätze, Abstände, Blickrichtung, ungerade Anzahl, Ausfälle.
- PIE-Tests für Wechsel, Bewegung (Ersatzform), Fahrzeuge, Anzeige.
- Bestehende Formations-, Gefechts- und Reproduzierbarkeitstests müssen grün bleiben. Die Standardformen der Ebenen ändern sich nur, wo §8 es so entscheidet.

## 6. Performance

- **Formationsberechnung:** Sie bleibt je oberstem Verband und nur bei Wechsel oder Ausfall. Neue Formen sind gleich teuer.
- **Spur folgen in der Fz-Kolonne:** kostet je Fahrzeug einen Ringpuffer der Ankerspur, also sehr wenig.
- **Budgets unverändert:**
  - Fight ≤ 4 / ≤ 8 ms;
  - Assault ≤ 5 / ≤ 10 ms;
  - Mech: Ergebnis 7,95 ms vom Benutzer akzeptiert, darf nicht schlechter werden.

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Ring- und Rudelformen geraten an Hindernisse | vorhandene Navmesh-Prüfung je Platz, Folger nehmen Umwege; 360° nur im Stand |
| Fz-Kolonne in engen Kurven | Spur folgen statt starrer Versatz |
| Viele Tasten/Formen verwirren | Tasten nach Katalog der Ebene, Anzeige mit Namen und Taste |
| Alte Szenarien mit nicht erlaubter Form | automatischer Rückfall auf den Ebenenstandard, Log-Hinweis |

## 8. Offene Entscheidungen (vor Freigabe)

1. **Trupp-Formen auch für die Gruppe:** **ja** *(Benutzer)*. Bisherige Überlegung:
   - Schützenreihe und Schützenrudel sind laut Bundeswehr Gruppenformationen.
   - Vorschlag: Die Trupp-Formen gelten für **Trupp und Gruppe**.
   - In der Gruppe werden die Soldaten beider Trupps gemeinsam geordnet („Untereinheiten auflösen“), damit z. B. eine echte Schützenreihe der ganzen Gruppe entsteht.
2. **Bisherige Formen:** **ja** *(Benutzer)*.
   - Block, Staffel links/rechts und Doppelkolonne werden nicht mehr angeboten.
   - Die Assets bleiben erhalten und werden nicht gelöscht.
   - Vorschlag: so übernehmen.
3. **Zug-Kolonne 3 × x:** **ja** *(Benutzer)*.
   - Verständnis: alle Soldaten in **drei Reihen** hintereinander als geschlossener Block, Zugführer vorn.
   - Bitte bestätigen oder korrigieren.
4. **Standardformen:** **wie vorgeschlagen** *(Benutzer)*; Kataloge je Ebene siehe §1 (Trupp ohne Schützenreihe/-rudel, Gruppe ohne Keil/Diamant, beide mit Linie hintereinander/nebeneinander). Vorschlag war
   - Trupp: Keil;
   - Gruppe: Schützenreihe;
   - Zug: nebeneinander;
   - Kompanie: nebeneinander;
   - Fahrzeuge: Kolonne.
5. **Abstände:** **ja** *(Benutzer)*. Standardwerte siehe §3.3, je Asset anpassbar. Bitte bestätigen oder Werte nennen.
6. **Tasten:** **ja** *(Benutzer)*.
   - Ziffernblock nach Katalog der Ebene (1 … n), Shift + Ziffernblock für Fahrzeuge, zusätzlich Klick im Panel.
   - Vorschlag: so übernehmen.
7. **Wasser:** **ja** *(Benutzer)*. halbtransparente blaue Fläche plus sandfarbener Uferstreifen. Vorschlag: so übernehmen.
