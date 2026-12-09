# CONCEPT_FIX_CROSSINGS.md – Fehlerkorrektur: Brückenquerung und Straßen

Stand: 2026-11-15, Auftrag des Benutzers. Antwort zu den Straßen (2026-11-15): „manchmal sinnlos und noch ein bisschen
verbuggt“ – §3 entsprechend erweitert; die genaue Liste entsteht aus dem Bildlauf FK-1.

> Nochmal die Straßen und die Brückenüberquerlogik anschauen: Bei Gefechtsgliederung passieren alle gleichzeitig,
> das sieht komisch aus.

---

## 1. Befund Brückenquerung

**Erwartung:** Ein Verband in Gefechtsgliederung (Linie, Keil, Reihe nebeneinander) schließt vor einer Brücke auf,
geht in eine Reihe bzw. Kolonne über und quert **nacheinander** mit Abstand. Auf der anderen Seite entfaltet er sich
wieder zur Gefechtsgliederung.

**Ist:** Alle queren gleichzeitig, nebeneinander gedrängt bzw. ineinander. Vermutete Ursache nach dem Code, noch mit
einem Test zu bestätigen:

1. In Bewegung liegt jeder Folger auf seinem Platz im Formationsraster neben dem Anker
   (`UMilFormationSubsystem`, Spur-Plätze `MilSim::Formation::TrailSlot`). Der Querversatz bleibt auch über dem
   Wasser erhalten.
2. Liegt der Platz im Wasser oder hinter dem Ufer, verwirft die Schrittprüfung den Schritt (`ValidateFollowerSteps`,
   Navmesh-Strahl) und fordert für **jeden Folger einzeln** einen Umweg an (`NeedsRoute`).
3. Jeder plant für sich über die nächste Querung (`PlanViaCrossing`). Alle kommen fast zur selben Zeit an der Brücke
   an und laufen gleichzeitig darüber. Es gibt keine Engstellen-Regel, nur den eigenen Abstand.
4. Bei Fahrzeugen gilt Ähnliches. Die Kolonne fährt hintereinander; ein Zug in Gefechtsgliederung plant aber je
   Fahrzeug über dieselbe Brücke.

**Gemessen (FK-1, 2026-11-15, Test `MilSim.Game.Integration.CrossingFormation`):** Ein Zug mit 28 Soldaten in
„Verbände nebeneinander“ quert die Straßenbrücke der Talkarte (24 × 6 m).
- **Alle 28 stehen zugleich auf der Brücke**, 19,8 s lang mindestens vier.
- **Kleinster Abstand dort 0,00 m**, die Soldaten stehen also übereinander.
- Die Querung dauert 21 s (77–98 s nach dem Befehl). Alle 28 kommen hinüber, **aber keiner am Ziel 120 m hinter der
  Brücke** (nach 108 s Ende der Messung): Der Zug sammelt sich offenbar nicht wieder; das wird in FK-3 mit geprüft.

Damit ist der Befund bestätigt; die Ursache aus Punkt 1 bis 3 ist die naheliegende.

**Wirkung:** Neben dem Bild leidet auch die Simulation:
- Soldaten stehen auf der Brücke übereinander.
- Ein Fahrzeug über Traglast wird umgeplant, die anderen nicht.
- Es gibt keinen Stau vor der Brücke, also auch kein lohnendes Ziel für den Gegner an der Engstelle.

## 2. Lösung: Engstellen im Verband

1. **Engstelle erkennen.**
   - Auf dem Weg des Ankers liegt eine Brücke, eine Furt oder ein Durchlass, der schmaler ist als die Front der
     Gliederung.
   - Die Querungen kennt `UMilEngineeringSubsystem` schon (Lage, Breite, Traglast).
   - Neu: `FindDefileOnPath(Path, Width)` liefert Einfahrt, Ausfahrt und nutzbare Breite.
2. **Vor der Engstelle verdichten.**
   - In einem Abstand von etwa 30 m (Einstellung) wechselt der Verband für die Dauer der Querung in die Ersatzform
     **Reihe** (Soldaten) bzw. **Kolonne** (Fahrzeuge).
   - Die Reihenfolge ergibt sich aus dem Platz. Wer der Einfahrt am nächsten ist, geht zuerst; der Führer geht wie
     vorgegeben.
   - Das ist derselbe Mechanismus wie die Ersatzform „nur im Stand“ (`GetMovingFormationTag`), hier nach Ort statt nach
     Bewegung.
3. **Nacheinander queren.**
   - Auf der Engstelle gilt der Marschabstand der Reihe.
   - Bei einer Traglast unter dem doppelten Fahrzeuggewicht quert **ein Fahrzeug nach dem anderen**; die übrigen
     warten vor der Einfahrt.
   - Das Warten ist sichtbar: Wer nicht dran ist, hält mit Abstand.
4. **Nach der Engstelle entfalten.**
   - Hinter der Ausfahrt sammelt sich der Verband auf einer Linie quer zur Marschrichtung.
   - Die Folger kehren auf ihre Plätze zurück, sobald der Letzte die Ausfahrt passiert hat oder nach spätestens
     x Sekunden.
   - Bis dahin ist die Gliederung „offen“. Das Panel zeigt das an (Rückmeldung UT-M10: „quert Brücke“).
5. **Ohne Brücke im Weg** bleibt alles wie heute. Schwimmen und Furten werden genauso behandelt, die Furt mit ihrer
   Breite.
6. **Feindberührung während der Querung:**
   - Die Einheiten auf und vor der Brücke reagieren wie sonst.
   - Der Verband bricht die Entfaltung nicht ab, sondern entfaltet am Ufer, auf dem er gerade ist.

**Kern-Funktion** (reine Funktion, testbar): `MilSim::Formation::PlanDefileCrossing(Slots, Entry, Exit, Width,
Spacing)` liefert Reihenfolge, Wartepunkte vor der Einfahrt und Sammelplätze hinter der Ausfahrt.

## 3. Straßen – zu prüfen

Aus dem Auftrag geht nicht hervor, was an den Straßen stört. Bekannt bzw. naheliegend sind:

- **S1 Straße in Gefechtsgliederung:** Die Fahrzeuge eines Zuges in Linie fahren nebeneinander, also neben der Straße.
  Der Straßenvorzug (`UMilNavFilter_Vehicle`) gilt nur für den Anker. Soll ein Verband auf der Straße automatisch in
  Kolonne gehen, wie an der Engstelle?
- **S2 Straße und Brücke:** Die Straße an der Brückenrampe (Höhe, Übergang). Nach Kapitel BR geprüft, im Sichttest noch
  offen.
- **S3 Ortsdurchfahrt:** Engstellen zwischen Häusern werden behandelt wie §2, mit der Breite der Ortsstraße.
- **S4 Darstellung:** Das Straßenband schneidet in Hängen ins Gelände bzw. schwebt; die Kreuzungen sind unsauber.

Nach der Antwort des Benutzers („manchmal sinnlos und noch ein bisschen verbuggt“) kommen zwei Punkte dazu, die den
**Straßengenerator** betreffen (`GeneratorTownBuildings`, Straßennetz als Spannbaum über ein Kostenfeld, W-M6):

- **S5 sinnlose Führung:** Stichstraßen ins Nichts, Umwege und Schleifen, doppelte Parallelführung nahe beieinander,
  Straßen, die einen Fluss ohne Brücke queren oder kurz vor dem Ufer enden.
- **S6 Fehler:** Lücken im Band, Knicke und Zacken, Straßen durch Gebäude oder Wald, falsche Klasse (Feldweg als
  Fernstraße).

Vorgehen:
- Der Bildlauf FK-1 erzeugt mehrere Welten mit verschiedenen Startwerten und zeigt Draufsicht und Nahbilder.
- Dazu kommt eine **automatische Prüfung des Netzes** als Test, mit Kennzahlen je Welt:
  - Sackgassen ohne Ziel (Ort, Kartenrand, Bauwerk),
  - Umwegfaktor zwischen Orten (Straßenlänge zur Luftlinie),
  - Abstand paralleler Straßen,
  - Querungen ohne Brücke,
  - Straßen durch Gebäude.
- Daraus entsteht eine bebilderte Liste. Zuerst behoben wird, was sich messen lässt.

## 4. Nachweis

- **Integrationstest Brücke Infanterie:** Zug in Linie, Ziel jenseits eines Flusses mit einer 4-m-Brücke.
  - Zu keiner Zeit stehen mehr Soldaten auf der Brücke, als die Breite in Reihe zulässt.
  - Es gibt keine Überlappung.
  - Nach der Querung ist die Linie wieder eingenommen.
  - Alle sind angekommen, und das in höchstens 1,5-facher Zeit der Querung ohne Gliederung.
- **Integrationstest Brücke Fahrzeuge:** Panzerzug (4 Fahrzeuge) über eine Brücke mit 70 t Traglast. Höchstens ein
  Fahrzeug ist zugleich auf der Brücke, alle kommen an, die Reihenfolge stimmt.
- **Core-Test** `PlanDefileCrossing`: Reihenfolge, Wartepunkte, Sammelplätze; schmale und breite Engstelle; schräge
  Brücke.
- **Bilder** `MilSimPerf.Fix.Crossings` auf der Talkarte mit Zug, Panzerzug und Kolonne an der Brücke und im Ort. Sie
  dienen dem Sichttest und klären die Straßenpunkte S1 bis S4.
- **Lastfälle Mech und Fight:** Die Engstellenprüfung darf die Schrittzeit nicht messbar erhöhen. Geprüft wird nur,
  wenn der Weg des Ankers eine Querung enthält.

## 5. Schritte

| Schritt | Inhalt |
|---|---|
| FK-1 | Test baut den Befund nach (Ursache bestätigen), Bildlauf mit Brücke und Ort – **Test erledigt, Befund berichtigt 2026-11-30 (§5a); Bildlauf offen** |
| FK-2 | `PlanDefileCrossing` im Kern, Core-Test – **erledigt 2026-11-30** |
| FK-3 | Engstelle im Formationssystem: verdichten, nacheinander, entfalten (Soldaten) – **erledigt 2026-11-30** |
| FK-4 | Fahrzeuge: Kolonne an der Engstelle, Traglast „eins nach dem anderen“ – **erledigt 2026-11-30** (Einfädeln bestand schon) |
| FK-5 | Straßen: Netzprüfung als Test (Kennzahlen S5/S6), Generator-Korrekturen, S1-S4 nach Bildern – **S5/S6 erledigt 2026-12-01 (§5c), S4 erledigt 2026-12-03 (§5d); S1 nach Entscheidung, S2/S3 nach Sichttest** |
| FK-6 | Messung Mech/Fight, Doku, Sichttest – **Messung 2026-12-03 im Budget (`docs/PERFORMANCE.md`, „FK-6 / N-3“); Sichttest offen** |

## 5a. Umsetzung Brücken (FK-1 bis FK-4, 2026-11-30)

**Berichtigter Befund (FK-1):**
- Der erste Testlauf vom 2026-11-15 maß einen Sonderfall. Ohne Zuschauer fasst die Simulation den Zug zusammen
  (Aggregation) und führt ihn starr als Block mit. Daher kamen „alle 28 zugleich, Abstand 0 m“.
- Der Test schaltet die Aggregation jetzt aus und hat eine Gegenprobe ohne die neue Regel
  (`MilSim.Formation.Defile 0`).
- Der echte Befund war schlimmer: Nach 6 Minuten waren nur 11 von 28 Soldaten drüben. Soldaten blieben am Rand des
  Decks und am Übergang zur Rampe dauerhaft hängen. Die Schrittprüfung per Navmesh-Strahl traf dort die Kante des
  schmalen Decks bzw. die Ebene darunter und setzte sie jeden Schritt zurück.

**Umsetzung:**
- **FK-2 Kern:** `MilDefileCrossing.h/.cpp`.
  - `FDefile` mit `FromCrossing`, Einfahrt, Ausfahrt und Breite.
  - `PlanDefileCrossing` legt die Reihenfolge fest. Die Zahl der Reihen ergibt sich aus der Breite: alle 2,5 m eine
    Reihe, höchstens drei.
  - `DefileOffset` gibt den Platz in der Reihe, Abstand 3 m.
  - `FunnelToDefile` zieht die Reihen in den letzten 15 m vor der Einfahrt auf die Brückenachse. Der Führer läuft
    seinen Navmesh-Weg, auf der Brücke oft schräg nah am Rand.
  - Test `MilSim.Core.Formation.DefileCrossing`.
- **FK-3 Soldaten:** `UMilFormationSubsystem::UpdateDefiles`.
  - Alle 5 Schritte wird der Weg jedes Führers (oberster Anker mit mindestens zwei Folgern) 30 m voraus nach einer
    Querung abgesucht.
  - Wird eine gefunden, reihen sich alle Folger der Kette auf seiner Spur ein (`SlotFor`).
  - Sie kehren auf ihre Plätze zurück, sobald alle 3 m hinter der Ausfahrt sind, nach der Höchstdauer oder wenn der
    Führer umkehrt.
  - Auf einer Querung samt 4 m Rampe prüft `ValidateFollowerSteps` nicht per Navmesh-Strahl. Dort wird nur seitlich
    auf die nutzbare Breite begrenzt.
  - Abfrage `IsUnitInDefile`; Konsole `MilSim.Formation.Defile 0/1`.
- **FK-4 Fahrzeuge:**
  - Das Einfädeln und der Abstand in der Spur gab es schon (Spieltest 2026-11-20).
  - Neu ist die Traglast. Ein Fahrzeug fährt nur auf eine Brücke, wenn die Fahrzeuge darauf samt ihm die Traglast
    nicht überschreiten. Sonst wartet es vor der Einfahrt, höchstens 90 s (`BridgeOfVehicle`, `BridgeWaitSeconds`).
  - Daraus folgt: Bei einer Traglast unter dem doppelten Gewicht quert eins nach dem anderen.

**Gemessen (Talkarte, Straßenbrücke 24 × 6 m):**

| Lauf | drüben | Querung | zugleich auf der Brücke | kleinster Abstand dort | am Ziel |
|---|---|---|---|---|---|
| Zug 28 Soldaten, ohne Regel | 11 von 28 nach 6 min | – | 13 | 0,07 m | 9 |
| Zug 28 Soldaten, mit Regel (2 Reihen) | 28 von 28 | 47 s | 18 (zulässig 20) | 0,78 m | 28 |
| Panzerkompanie 14 Leopard, vorher | 14 von 14 | 230 s | 3 | 5,1 m | – |
| Panzerkompanie 14 Leopard, mit Traglast | 14 von 14 | 195 s | 1 | – | – |

**Offen:**
- ~~Traglast überschritten~~ – behoben in N-1 (§5b).
- ~~Rückmeldung „quert Brücke“~~ – N-1 (§5b).
- FK-5 Straßen.
- Sichttest.

## 5b. N-1 Brücken richtig (2026-12-01, `docs/CONCEPT_NEXT_STEPS.md`)

- **Ursache des Traglastfehlers:** Die Wegplanung prüfte die Traglast nur, wenn der Weg durch **Wasser** führt
  (`CrossesWater`). Die Talbrücke überspannt ein trockenes Tal; der Navmesh-Weg führte einfach über das Deck.
- **Brückendeck als eigene Navmesh-Fläche** `UMilNavArea_Bridge`:
  - Die Box `DeckBox` wird nur bei Brücken angelegt, liegt auf Deckhöhe ±1,5 m und ist nur an intakten, fertigen
    Brücken aktiv. Bei Einsturz geht sie aus, nach Instandsetzung wieder an.
  - Sie kostet wie die Straße, in allen Filtern, dazu 1 cm Eintrittskosten. Die Engine legt überlappende Flächen
    nach Kosten und Eintrittskosten aufsteigend an, die zuletzt angelegte gewinnt; so liegt das Deck über der Straße,
    die darüber führt.
  - Erster Versuch mit Kosten 1,01 veränderte `World.Mech` (Marschfilter der Infanterie). Mit gleichen Kosten ist
    die Simulation dort wieder bitgleich (35 537 / 763).
  - Schalter `MilSim.Bridges.DeckNav`.
- **Planung** (`UMilVehicleMovementSubsystem::PlanLandPath`):
  - `FindOverloadedBridgeOnPath` findet die erste Brücke auf dem Weg, die das Fahrzeug nicht trägt. Gezählt wird nur
    auf Deckhöhe; ein Weg unter der Talbrücke hindurch zählt nicht.
  - Dann gibt es zwei Kandidaten: einen Weg ohne Brückendecks (Filter `UMilNavFilter_VehicleNoBridge` bzw.
    `UMilNavFilter_NoBridge`) und einen Weg über eine tragfähige Querung (`PlanViaCrossing`, Zuwege ohne Decks).
    Der kürzere gilt.
  - Gibt es keinen der beiden, endet der Weg 15 m vor dem Deck. Die Seite bekommt die Meldung „Brücke trägt nur
    X t (Fahrzeug Y t), kein Umweg – Halt davor“, je Brücke höchstens alle 60 s.
- **Fahrschutz:** Ein Fahrzeug, das die Brücke allein schon überlastet, fährt nie auf das Deck, auch nicht mit
  einem noch unverfeinerten Grobweg. Es hält, sein Weg endet, und es kommt dieselbe Meldung.
- **Panel:** In der Zeile „Auftrag“ steht „quert Brücke“, solange ein Verband an einer Engstelle in Reihe quert
  (`IsUnitInDefile`).
- **Test `MilSim.Game.Integration.BridgeLoad`:** Die Panzerkompanie (Leopard 63,9 t) bekommt den Befehl über die
  30-t-Brücke der Talkarte. Ergebnis:
  - kein Fahrzeug auf dem Deck,
  - 1 Umweg,
  - 2 Halte mit Meldung (für diese Fahrzeuge kein Weg durch das Tal).
- **Test `VehicleCrossing` neu gefasst, „Rätsel“ der Platten gelöst:**
  - Der Test misst das Queren in Reihe. Dafür trägt die Brücke im Test 70 t; danach wird der Wert zurückgesetzt.
  - Mit der richtigen Traglast schien er zu scheitern (6 von 14, 8 „ohne Weg“). Die „Gestrandeten“ standen aber
    auf ihren Kolonnenplätzen: Die Kolonne ist 14 × 25 m lang, das Ziel lag nur 132 m hinter der Brücke.
  - Grün war er bisher nur, weil die Planung mit 30 t über den Wasserzweig lief, der einen längeren Weg ergab.
    Genau das hatten die unsichtbaren Straßenplatten (ZG-M9) zufällig umgekippt.
  - Das Ziel liegt jetzt 454 m hinter der Brücke auf der Straße: 14 von 14 in 115 s, höchstens eines zugleich auf
    der Brücke, mit und ohne Platten gleich.
  - **Die unsichtbaren Platten unter dem Straßenband sind entfernt**, der Untersuchungsschalter
    `MilSim.Roads.Planes` ebenso.

## 5c. N-4 / FK-5 Straßennetz (2026-12-01)

**Netzprüfung als Test** – `MilSim::RoadNetwork::Analyze` (`MilRoadNetworkCheck.h/.cpp`, Kernmodul, nur Daten),
Test `MilSim.Core.RoadNetwork`: fünf Welten wie im Menü (Startwerte 1, 7, 42, 1234, 9001). Kennzahlen je Welt:

| Kennzahl | Bedeutung |
|---|---|
| Sackgassen | Enden ohne andere Straße (15 m), Ort (Haus in 150 m) oder Kartenrand (100 m) |
| Wasser ohne Brücke | Straße über Wasser außerhalb des Grundrisses einer Brücke bzw. Furt (plus 40 m) |
| Gebäude bzw. Hecken auf der Straße | Fahrbahn reicht mehr als 1 m in den Grundriss |
| Doppelführung | Straßen nah (50 m) und parallel (20°) nebeneinander, ohne Ortsstraßen |
| Zacken | Knick über 70° zwischen zwei kurzen Abschnitten (unter 40 m) |
| Teilnetze | zusammenhängende Teile des Netzes |
| Umweg | Straßenweg zwischen Orten (Gebäudehaufen) durch Luftlinie, 1 bis 5 km |

**Gefunden und behoben** (Generator `UMilWorldGenerator::GenerateSettlementsAndRoads`):
1. **Straßen am Einzelhaus gekappt:**
   - „Am ersten Haus abschneiden“ lief von jedem Ende über die **ganze** Straße.
   - Ein Gehöft mitten auf der Verbindung kappte sie bis dorthin. Das Netz zerfiel (Startwert 42: zwei Teilnetze,
     21 Ortspaare ohne Verbindung), oder es entstanden Umwege bis 4,3-fach (Startwert 7).
   - Jetzt wird nur 300 m vom Ende geschnitten (der Ort am Ende).
2. **Haus mitten auf der Verbindung:**
   - Die Straße führt seitlich darum herum (flache Knicke, bei Nachbarhäusern weiter ausholend).
   - Gibt es keinen freien Umweg (dicht bebaut, Wasser), weicht dieses eine Haus.
   - Gebäude zählen jetzt auch ohne Plätze (Scheune, Gewächshaus).
   - Geprüft wird mit der halben Straßenbreite statt nur der Mittellinie.
3. **Getrennte Teilnetze:** Nach dem Anschluss freier Enden wird der Zusammenhang geprüft. Das kürzeste Teilnetz
   bekommt eine Landstraße über das Kostenfeld zum nächsten Punkt eines anderen, ohne Wasser.
4. **Spannbaum:** Findet die Wegsuche für eine Verbindung nichts, wird auf die nächste befahrbare Zelle bzw. von
   Ortsmitte zu Ortsmitte ausgewichen. Bleibt ein Teil getrennt, wird er über die nächstkürzeren Kanten verbunden.
5. **Hecken:** Auch die Enden eines Heckenstücks halten Abstand zur Straße, vorher nur die Mitte.

**Ergebnis** (5 Welten):

| | vorher | nachher |
|---|---|---|
| Teilnetze | Startwert 42: 2 | überall 1 |
| Ortspaare ohne Verbindung | 21 | 0 |
| größter Umweg | 4,28 | 1,77 |
| Wasser ohne Brücke | 2* | 0 |
| Hecke / Landstraße im Haus | 1 / 2 | 0 / 0 |
| Sackgassen | 2 | 1 |

\* Die beiden Stellen lagen an einer langen Brücke aus 90-m-Feldern; die Prüfung maß zuerst nur 40 m um die
Feldmitte. Das war ein Fehler der Prüfung, nicht des Generators.

**Grenzwerte im Test:**
- Je Welt: ein Netz, kein Ort ohne Verbindung, kein Wasser ohne Brücke, keine Hecke auf der Straße, Umweg
  höchstens 2,5-fach.
- Über alle fünf Welten: keine Sackgasse, kein Gebäude auf der Straße, keine Zacke (seit den Restkorrekturen unten).

**Restkorrekturen (Benutzer „mache die Straßenmängel“, 2026-12-01):** Die drei Restbefunde hatten andere Ursachen
als vermutet. Gefunden mit einer vorübergehenden Ausgabe der Straßenpunkte um jeden Befund.
- **Sackgasse (Startwert 1):** Das Abschneiden am ersten Haus warf den ganzen getroffenen Abschnitt weg. Bei einem
  langen Abschnitt der Wegsuche endete die Straße dadurch 260 m vor dem Ort, zu weit für das Anschlussstück (150 m).
  Jetzt endet sie am freien Prüfpunkt auf der Außenseite des äußersten Hauses in diesem Abschnitt.
- **Haus auf der Straße (Startwert 9001):** Kein Fehler im Ortsbaustein. Das Anschlussstück einer 9 m breiten
  Ortsstraße prüfte die Häuser nur mit 2 m Rand und streifte ein Gehöft. Abschneiden und Anschließen halten jetzt die
  halbe Fahrbahnbreite Abstand (`MilSim::RoadNetwork::HalfWidthOf`, jetzt öffentlich).
- **Teilnetze an den Häusern vorbei:** Nach der ersten Korrektur lief bei Startwert 42 die Verbindung zweier Teilnetze
  (Schritt 7) mitten durch eine Halle. Sie prüft jetzt bis zu 24 Paare nach Abstand und nimmt das erste, dessen Weg
  frei ist.
- **Zacke (Startwert 42):** Ein Haken am Anschluss (die Wegsuche lief am Anschlusspunkt vorbei und zurück). Er
  verschwand schon mit der neuen Abschneideregel. Zusätzlich glättet Schritt 8 solche Haken: Ein Punkt mit mehr als
  70° Knick zwischen zwei Stücken unter 40 m fällt weg, wenn die Abkürzung frei ist und er kein Knoten einer anderen
  Straße ist. In den fünf Testwelten greift das derzeit nicht. Es ist eine Absicherung.
- **Ergebnis über die fünf Welten:** Sackgassen, Gebäude auf der Straße und Zacken alle 0. Der mittlere Umweg bei
  Startwert 1 fiel von 1,69 auf 1,26, weil die Landstraße wieder bis in den Ort reicht.

**Offen aus §3:** S1 (Kolonne auf der Straße), S2 bis S4 nach Bildern und dem Sichttest
(`docs/SIGHT_TEST_2026-12.md`, A3/A4).

## 5d. S4 Straßenband auf dem Gelände (2026-12-03)

Gemessen am gebauten Band selbst (`MilSim.Game.Integration.RoadRibbonHeight`, Talkarte): an jeder Ecke, jeder
Kantenmitte und jeder Dreiecksmitte die Höhe gegen das Gelände, Brücken samt 15 m Rampe ausgenommen.

| | vorher | nachher |
|---|---|---|
| Messpunkte mehr als 50 cm über dem Gelände | 2 816, schlimmster 2,55 m | **0**, schlimmster 31 cm |
| Messpunkte tiefer als 10 cm im Gelände | rund 280, schlimmster 51 cm | **42 von rund 84 000**, schlimmster 21 cm |
| Dreiecke des Bandes (6 Straßen) | 9 348 | 12 286 |

Ursachen und Korrekturen (`AMilRoadActor::BuildRibbon`):
- **Schweben:** Jede Ecke des Bandes übernahm die Höhe der Mittellinie und ging nur nach oben aufs Gelände. Am
  Querhang schwebte der talseitige Rand, in Mulden das gerade Stück zwischen zwei Stützpunkten (10 m). Jetzt liegt
  jede Ecke auf dem Gelände an ihrer eigenen Stelle. Nur wo die Mittellinie mehr als 1,5 m über dem Gelände liegt
  (`DeckAboveGroundCm`, Brücke), trägt sie das Band wie bisher. Die Leitpfosten und Schilder folgen derselben Regel.
- **Im Hang quer:** Ein 3,3 m breiter Fahrstreifen spannte sich unter einem Grat von 50 cm durch. Im Relief werden
  breite Streifen in Teilstreifen von höchstens 1,2 m geteilt (`MaxStripCm`).
- **Im Hang längs:** Wo sich das Gelände zwischen zwei Reihen (6 m) an einer Streifenkante um mehr als 4 cm über die
  Gerade wölbt (`BulgeToleranceCm`), kommt eine Zwischenreihe dazu, bis 75 cm Abstand (`MinRowStepCm`).
- **Rest:** Die übrigen Stellen bis 21 cm liegen an den Knicken zwischen den 8-m-Zellen des Geländes, quer durch ein
  Viereck des Bandes. Eine Prüfung auch der Diagonalen brachte mehr Dreiecke (18 000) ohne Gewinn und ist verworfen.
- Ohne Relief (hand gebaute Karten) bleibt das Band wie bisher.

**Grenzwerte im Test:** kein Belag mehr als 50 cm über dem Gelände, nirgends tiefer als 25 cm, höchstens 0,1 % der
Messpunkte tiefer als 10 cm.

**S1 entschieden (Benutzer 2026-12-09, „passt“):** Kolonne auf der Straße nur bei Marsch bzw. an der Engstelle; in
Gefechtsgliederung bleibt der Verband im Gelände – so bereits umgesetzt, keine Änderung.
**Noch offen:** keine Entscheidung mehr, S2 und S3 nach dem Sichttest (`docs/SIGHT_TEST_2026-12.md` A3/A4), Bilder FK-1.

## 6. Fragen an den Benutzer

1. **Straßen:** Was genau sieht falsch aus bzw. verhält sich falsch? Die Liste S1 bis S4 ist eine Vermutung. Am besten
   mit einem Bild oder einer Beschreibung der Lage.
2. **S1:** Soll ein Verband auf einer Straße **von selbst** in Kolonne gehen, oder nur, wenn man „Marsch“ befiehlt?
   Empfehlung: nur auf Befehl bzw. bei Marsch. In Gefechtsgliederung bleibt er im Gelände.
3. **Wartezeit an der Brücke:** Darf ein Verband wegen der Querung merklich langsamer ankommen? Empfehlung: ja, das
   ist gewollt und taktisch richtig.
