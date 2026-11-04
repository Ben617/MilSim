# CONCEPT_CORRECTIONS.md – Kapitel Korrekturen

Stand: 2026-10-13. **Abgeschlossen** (K-M1 … K-M7, Tag `corrections`, Ergebnis §9). Entscheidungen §6 (Benutzer 2026-10-13); Kapitel vor Phase 6. Sammelkapitel für Kleinigkeiten, die korrigiert bzw. ergänzt werden (Benutzer 2026-10-13). Weitere Punkte können jederzeit ergänzt werden (§5).

## 1. Punkte des Benutzers

| Nr. | Wunsch | Kurz |
|---|---|---|
| K1 | **Formationen laufen Kurven** | Formation schwenkt in Kurven geordnet statt um den Führer zu kreisen |
| K2 | **Bedien- und Auswahlelemente in eine Leiste unten** | Befehle, Formation, Taktik, Haltung, Einsatzregel, Zusatzwaffen, Tempo usw. aus dem Organisationsbaum in eine Befehlsleiste am unteren Bildrand |
| K3 | **Eigener Verzeichnisbaum für Fahrzeuge** | Fahrzeuge getrennt von den Verbänden auflisten, mit Zustand, Auswahl per Klick |
| K4 | **Leiste zeigt nur mögliche Aktionen** | nur Befehle/Schaltflächen, die die ausgewählten Einheiten tatsächlich ausführen können |
| K5 | **Feuerauftrag an eine bestimmte Waffe** | Spieler wählt den Mörser bzw. das Geschütz, das die Feueranforderung ausführt |
| K6 | **Formationswechsel ohne Gewusel** | beim Wechsel laufen die Soldaten heute „ziellos“ herum, weil sie ständig anderen, sich bewegenden Soldaten ausweichen |
| K7 | **Einsatzregel je Verband mit Vererbung** | verschiedene Verbände/Einheiten können unterschiedliche Feuerregeln haben (nicht nur global „Feuer frei/halten“); grundsätzlich gilt die Regel des übergeordneten Verbandes, solange sie nicht manuell geändert wurde |

## 2. K1 – Formationen laufen Kurven

**Ausgangslage:** Nur der Wurzelanker (Führer) läuft den Navmesh-Pfad. Die Plätze der übrigen hängen an **seiner aktuellen Blickrichtung** (`Anchor.Yaw`, Drehrate des Soldaten). An einem Pfadknick dreht der Führer in Bruchteilen einer Sekunde, die ganze Formation schwenkt um ihn: Außenflügel müssen weite Wege laufen, der Innenflügel weicht rückwärts aus, Elemente kreuzen sich. Pfade sind Polylinien mit scharfen Ecken.

**Entscheidung (Benutzer): dynamisches Kurvenlaufen nach dem Nachfolgerprinzip** statt starrem Schwenken.

**Umsetzung (Vorschlag):**
1. **Spur des Ankers:** Der Anker legt beim Laufen eine Spur ab (Punkte mit zurückgelegter Strecke s, wie die Fahrzeugkolonne seit F-M6), Länge ≥ Formationstiefe.
2. **Plätze in Spur-Koordinaten:** Jeder Platz (Versatz quer q, Tiefe t) liegt in Bewegung **auf der Spur bei s − t**, um q **quer zur Spurrichtung an dieser Stelle** versetzt. So biegt jedes Element dort ab, wo der Vordermann abgebogen ist; Linie und Keil krümmen sich in der Kurve (innen gestaucht, außen gedehnt), Kolonnen laufen genau auf der Spur.
3. **Glätten und begrenzen:** Spurrichtung über eine kurze Strecke gemittelt (keine Knicke), Querversatz in engen Kurven auf den Kurvenradius begrenzt (Innenflügel läuft nicht rückwärts); Anker **bremst in engen Kurven**, wenn Elemente zurückfallen.
4. **Stillstand:** Bleibt der Anker stehen, gehen die Plätze fließend in die normale Aufstellung (Blick in die letzte Marschrichtung bzw. das befohlene Ziel) über.
5. **Unterverbände:** Unteranker folgen der Spur ihres Elternankers; ihre eigenen Elemente wiederum ihrer Spur (Nachfolgerprinzip über die Ebenen).

**Prüfung:** Core-Test (Glättung, Drehrate, Spur), PIE: Zug in Linie bzw. Kolonne läuft eine L-Kurve, kein Element läuft rückwärts oder kreuzt, Abstände bleiben in Grenzen; Lastfälle unverändert.

## 3. K2 – Befehlsleiste unten

**Ausgangslage:** Das Debug-Panel rechts oben (`SMilOrgTreePanel`, Tab) enthält Organisationsbaum, Einsatzregel-Schalter, Kampf-/Leistungsstatistik, Formationswahl, Taktik/Feuerarten/Zusatzwaffen/Feueranforderung, Tempo und Details.

**Vorschlag:**
- **Befehlsleiste** am unteren Rand (Slate, Platzhalter-Optik), **nur bei Auswahl sichtbar** (Entscheidung), mittig neben der Minimap:
  - **Auswahl-Kopf:** Name des Verbandes bzw. „n Soldaten, m Fahrzeuge“, Stärke Ist/Soll, Munition, Haltung, Einsatzregel, laufender Auftrag/Taktik;
  - **Befehle:** Bewegen, Schnell, Angreifen, Halten, Beobachten, Rückzug, Halt; Auf-/Absitzen, Sitz wechseln;
  - **Haltung** (Stehen/Knien/Liegen), **Einsatzregel** (Feuer frei/halten);
  - **Formation** (Katalog des Verbandes, Fahrzeugformationen);
  - **Taktik und Feuer:** Taktiken, Niederhalten, Unterdrücken, Handgranate, Nahkampf, Zusatzwaffen mit Bestand, Feueranforderung;
  - Schaltflächen zeigen die **Taste** (z. B. „Halten [G]“) und sind gruppiert/zusammenklappbar.
- **Tempo** (0/0,5/1/2/6) und Spielerseite „Feuer frei/halten“: kleine Leiste oben rechts.
- **Rechts bleibt** nur der Baum (Verbände bzw. Fahrzeuge, K3) mit kurzen Details; Statistik und Leistungswerte in einen einklappbaren Debug-Abschnitt (Tab).
- Gleiche Logik wie bisher (Befehle über den Befehlsweg, scharf schalten + Rechtsklick); nur die Anordnung ändert sich.
- **Nur mögliche Aktionen (K4):** Schaltflächen erscheinen nur, wenn mindestens eine ausgewählte Einheit sie ausführen kann: Auf-/Absitzen nur mit Fahrzeugen bzw. Insassen, Formation nur mit vollständig gewähltem Verband, Fahrzeugformation nur mit Fahrzeugen, Zusatzwaffen nur vorhandene mit Bestand, Nahkampf/Handgranate nur Infanterie mit Bestand, Feueranforderung nur, wenn eine Steilfeuerwaffe erreichbar ist, Taktiken nur passend zur Ebene; Reparieren/Versorgen später für die Logistik. Gleiche Prüfung wie bei der Befehlsannahme (keine doppelte Regel).

**Prüfung:** Sichttest (Benutzer); vorhandene Tests unverändert grün (die Bedienlogik liegt im PlayerController).

## 4. K3 – Verzeichnisbaum für Fahrzeuge

**Vorschlag:**
- Rechts zwei **Reiter: „Verbände“ | „Fahrzeuge“, in jedem ein Baum** (Entscheidung).
- **Fahrzeugbaum:** gruppiert nach Fraktion → oberstem Verband → Fahrzeug (Name, Typ); je Fahrzeug Zustand: Besatzung (Fahrer/Schütze/Plätze), Kraftstoff %, Munition, Schaden (Ampel, „bewegungsunfähig“, „Wrack“), Auftrag (fährt/steht).
- **Klick** wählt das Fahrzeug (Fahrzeugauswahl wie bisher), **Doppelklick** fokussiert die Kamera; Mehrfachauswahl mit Shift/Strg.
- Filter: nur eigene / nur einsatzbereit / nur beschädigt (vorbereitet für die Instandsetzung in Phase 6).

**Prüfung:** Sichttest; ein PIE-Test, der die Fahrzeugliste des Panels gegen den Fahrzeugspeicher prüft (Anzahl, Zustände).

## 5. K5 – Feuerauftrag an eine bestimmte Waffe

**Ausgangslage:** Die Feueranforderung wählt automatisch die nächste freie erreichbare Waffe.

**Vorschlag:**
- Bei scharf geschalteter Feueranforderung zeigt die Befehlsleiste die **erreichbaren Steilfeuerwaffen** (Mörser/Geschütze mit Name, Entfernung zum Ziel bzw. Reichweite, Bestand, Zustand „baut auf / feuert / bereit“); Klick wählt eine Waffe (Standard: „automatisch“).
- Alternativ **Klick auf den Mörserschützen bzw. das Geschütz** im Gelände, auf der Minimap oder im Baum, bevor das Ziel per Rechtsklick gesetzt wird.
- Der Befehl trägt die gewählte Waffe (Einheit bzw. Fahrzeug) mit; geprüft werden Reichweite, Erreichbarkeit (Funker/Rufweite), Bestand; Rückmeldung wie bisher.

**Prüfung:** PIE: mit zwei Mörsern feuert der gewählte (nicht der nächste).

## 6. K6 – Formationswechsel ohne Gewusel

**Ausgangslage:** Beim Formationswechsel erhält jeder einen neuen Platz; alle laufen gleichzeitig los und die Abstandshaltung (Ausweichen) schiebt die Soldaten gegenseitig weg – sie pendeln, umkreisen sich und kommen spät an.

**Vorschlag:**
1. **Platzzuordnung ohne Kreuzungen:** neue Plätze so verteilen, dass die Summe der Wege minimal ist und sich Wege nicht kreuzen (vorhandene Zuordnung nach Lage prüfen/verbessern).
2. **Ausweichen unter Kameraden beim Umgliedern abschwächen:** Soldaten desselben Verbandes, die ihren Platz anlaufen, weichen einander nur noch schwach aus (Vorrang nach Restweg: wer fast da ist, bleibt stehen; wer weit weg ist, läuft vorbei).
3. **Ankommen mit Halteband:** am Platz innerhalb eines kleinen Radius stehen bleiben (Hysterese), nicht erneut nachkorrigieren, solange niemand drängt.
4. **Gestaffelter Aufbruch** bei großen Wechseln (vorderste/nächstgelegene zuerst), optional.

**Prüfung:** PIE: Zug wechselt Linie → Kolonne → Keil; Wegstrecke je Soldat höchstens ~1,5 × Luftlinie, alle innerhalb weniger Sekunden am Platz, keine Pendelbewegung (Richtungswechsel je Soldat gezählt).

## 7. K7 – Einsatzregel je Verband mit Vererbung

**Ausgangslage:** Die Einsatzregel liegt je Soldat (`FMilUnitCombat::ROE`); der Befehl setzt sie für die übergebenen Soldaten, der Panel-Schalter „Eigene Einheiten: Feuer frei/halten“ für alle Soldaten der Spielerseite. Es gibt keine Regel am Verband und keine Vererbung.

**Vorschlag:**
- **Regel am Verband:** `FMilOrgNode::ROE` (leer = „übernimmt vom Vorgesetzten“). **Regel am Soldaten:** eigene Einstellung nur, wenn manuell gesetzt (`bROEOverride`).
- **Wirksame Regel eines Soldaten:** eigene Einstellung, sonst die des nächsten Verbandes darüber mit eigener Regel, sonst der Standard der Fraktion (Einstellungen). Gespeichert bleibt sie wie bisher in `FMilUnitCombat::ROE` (Kampfsystem unverändert); neu berechnet nur bei Änderungen.
- **Befehl „Einsatzregel“:** Verbände, die die Auswahl vollständig umfasst, erhalten die Regel als eigene; einzeln gewählte Soldaten eine eigene Einstellung. Untergeordnete Verbände und Soldaten **ohne** eigene Regel folgen; manuell geänderte behalten ihre.
- **„Übernehmen“** (neue Wahl in der Befehlsleiste, Tag `MilSim.ROE.Inherit`): löscht die eigene Regel der Auswahl – sie folgt wieder dem Vorgesetzten.
- **Spielerseite:** Der bisherige globale Schalter setzt die Regel der obersten eigenen Verbände (alle übernehmen sie, außer manuell geänderten).
- **Aufträge** mit eigener Regel (Angreifen → Feuer frei, Beobachten → Feuer halten) setzen wie bisher die wirksame Regel ihrer Soldaten für den Auftrag.
- **Anzeige:** Baum und Befehlsleiste zeigen je Verband „Feuer frei/halten“ und ob übernommen oder eigene.

**Prüfung:** Core-Test der Auflösung (eigene → Verband → Fraktion), PIE: Zug „Feuer halten“, eine Gruppe „Feuer frei“ → nur diese schießt; Zug auf „Feuer frei“ und wieder „halten“ → manuell geänderte Gruppe bleibt „frei“; „Übernehmen“ → sie folgt dem Zug.

## 8. Weitere Kleinigkeiten (Sammelliste, offen)

- **Sichtbarkeit Logistik und Nahkampf** (Sichttest 2026-10-19: „kann ich nicht sehen“): Beladung/Ausgabe/Instandsetzung als Symbole oder Text über Fahrzeugen und Verbänden, Ereignismeldungen im HUD (z. B. „Logistiktrupp versorgt Zug 1“), Fortschrittsbalken; Nahkampf: Markierung des Ansturms (Linie Angreifer → Ziel), Ergebnis als kurze Einblendung.
- **Taktik nacharbeiten** (Sichttest 2026-10-19: „Ansatz ist gut, muss später nachgearbeitet werden“) – Details beim Benutzer erfragen.

### Spieltest-Befunde dritte Runde (Benutzer, 2026-11-02) – noch nicht bearbeitet

Sieben Befunde mit Bildern. Was aus dem Protokoll der Sitzung (`Saved/Logs/MilSim.log`, 19:18–19:49) schon
belegt ist, steht dabei; alles andere ist **Vermutung** und muss erst gemessen werden.

| # | Befund | Was das Protokoll zeigt | Vermutung |
|---|---|---|---|
| S3-1 | Nach dem Absitzen fährt das Fahrzeug sinnlos umher | – | Das Fahrzeug behält seinen Fahrauftrag, obwohl die Besatzung abgesessen ist |
| S3-2 | Soldaten bleiben beim Absitzen am Fahrzeug hängen | – | Absitzpunkt liegt in der Fahrzeugkollision oder außerhalb des Navmesh |
| S3-3 | Abgebrochener Bau: die Bauvorschau bleibt stehen | – | Der Abbruch löscht den Vorschauzustand im Spieler-Controller nicht |
| S3-4 | Pioniere können nicht bauen – „ungültig: außerhalb des begehbaren Geländes" auf freiem Feld | im Spieltest kein einziger Bauauftrag angekommen (nur Vorschau) | In der zur Laufzeit erzeugten Welt entsteht das Navmesh **nur um die Rufer** (`bStreamTerrain`, `NavInvokerRadius` 600 m); wo keiner ist, gibt es keins – und `CanPlaceArea` verlangt es für Mitte **und** vier Ecken |
| S3-5 | Einheiten umgehen das Wasser weiterhin nicht (**zweites Mal gemeldet**) | „Kein Navigationspfad gefunden – direkte Linie als Rückfall" | Dieselbe Wurzel wie S3-4: Ohne Navmesh greift der Rückfall auf die gerade Linie, und die geht durch den See. `PlanAroundWater` hängt am Weg, nicht am Rückfall |
| S3-6 | Gebäude besetzen: der Soldat bleibt draußen stehen; der Suchalgorithmus für den Platz im Gebäude ist nicht nachvollziehbar | Befehl **wird angenommen** („Bauernhaus (34): 1 Soldaten besetzen, 19 Plätze frei gewesen"), dreimal hintereinander versucht | Der Platz wird vergeben, aber der Weg dorthin scheitert (Eingang, Navmesh im Gebäude) |
| S3-7 | Wege und Straßen: in Gebäuden erzeugt, nicht auf Bodenhöhe, nicht durchgängig | – | Weltgenerator: Straßen werden vor den Gebäuden gesetzt und nicht gegeneinander geprüft; Höhe aus dem Relief fehlt oder wird nach dem Setzen nicht nachgezogen |

**Gemessen und behoben (2026-11-02):** Es war **eine** Ursache für vier Befunde, und sie lag nicht dort,
wo ich sie vermutet hatte (das Navmesh-Volumen der Karte ist 10 x 10 km groß, Streaming war aus).

| Messung auf einer erzeugten Welt (3 x 3 km) | Ergebnis |
|---|---|
| vorher | **0 von 81** Punkten begehbar, auch nach zwei Minuten; keine einzige Navmesh-Kachel |
| Navigation über das Gelände unterrichtet | 79 von 81 nach **sechs Minuten** |
| zusätzlich Navmesh nur um die Rufer | 20 von 25 im Umkreis der Gruppe nach **15,7 s** |
| Gebäude besetzen in der erzeugten Welt | **9 von 9** Soldaten kommen hinein (vorher keiner) |

1. **Die Navigation hatte das Gelände verworfen**: „FNavigationOctree::AddNode: Empty bounds, ignoring
   ProceduralMeshComponent". Der Geländeactor steht schon leer in der Welt; ohne Ausdehnung nimmt die
   Navigation ihn nicht auf, und dass später das Netz dazukommt, erfährt sie nie.
2. **Danach dauerte der Aufbau sechs Minuten.** Kostentreiber ist die Fläche, nicht das Gelände-Streaming –
   bisher hingen beide am selben Schalter. Ab 1 km² entsteht das Navmesh nur noch um Einheiten und Kamera.

Damit sind **S3-4** (Bauen), **S3-5** (Wasser – die Wassersperren schneiden das Navmesh aus, nur der Rückfall
auf die gerade Linie tat das nicht) und **S3-6** (Gebäude besetzen) erledigt. **S3-1 und S3-2** ließen sich
nach der Korrektur **nicht mehr nachstellen**: Gemessen steht kein Abgesessener im Fahrzeugumriss, und das
Fahrzeug fährt in 60 s keinen Meter, weder bei stehender Gruppe noch nach dem Absitzen aus der Fahrt. Ohne
Navmesh dagegen nimmt die Formationsführung jeden Schritt ihrer Folger zurück (`ValidateFollowerSteps`
prüft mit einem Navmesh-Strahl) – das passt zu „hängen am Fahrzeug fest". **Im Spiel nachsehen.**
**S3-3** war eine Folge: Ein ungültiger Klick lässt den Befehl bewusst scharf; wenn keine Stelle geht, wird
man die Vorschau nie los. Die Meldung nennt jetzt den Ausweg („Esc bricht ab").

**S3-7 Wege und Straßen (2026-11-02, abgeschlossen 2026-11-04).** Zuerst geprüft, ob der Zweig `weltkarte` den
Weltgenerator berührt: **nein** – er baut ein eigenes Modul `MilSimWorldMap`; gemeinsam sind nur die
Dokumente. Dann gemessen (Test `MilSim.Core.GeneratedRoads`, Welt 3 x 3 km wie im Spieltest):

| Messung | vorher | nachher |
|---|---|---|
| Strassenband über/unter dem Boden | längster Abschnitt **1088 m**, bis **6,69 m** unter dem Boden | Stützpunkte alle 10 m: **0,59 m** |
| Straße durch ein Gebäude | 3 von 28 Gebäuden (nach Klasse: 6 Landstraßen-, 3 Ortsstraßentreffer) | Landstraßen abgeschnitten, **kein Gebäude entfernt** |
| freihängende Straßenenden | **11 von 26** | **0 von 20** (2026-11-04); 4 Enden am Haus sind gewollt |

- **Schwebende Straßen:** Das Band läuft zwischen seinen Stützpunkten gerade, die Höhe kam aber nur an den
  Punkten aus dem Gelände. `UMilWorldSubsystem` tastet jetzt alle 10 m ab (`RoadSampleCm`).
- **Straße durch Häuser:** Die Ortschaften stehen zuerst, die Verbindungsstraßen werden danach gelegt, und
  das Kostenfeld rechnet in Zellen von 100 m – es kann einem einzelnen Haus gar nicht ausweichen. Die
  Landstraße endet jetzt am ersten Haus; im Ort übernehmen die Ortsstraßen, die der Baustein mitbringt.
  **Erste Fassung ließ die Häuser ausweichen** – das kostete 9 von 28 Gebäuden (ein Drittel der Ortschaft),
  und nur 2 fanden überhaupt einen freien Platz. Verworfen.
- **Datenfehler in den Bausteinen (erledigt 2026-11-04).** Zuerst strenger gemessen: Der alte Test prüfte
  nur, ob der **Mittelpunkt** eines Gebäudes auf der Straßenachse liegt – damit 6 Treffer. Gerechnet man das
  **Band** der Straße gegen den Grundriss (Rechteck gegen Rechteck), sind es **11**, dazu 4 Gelände­teile in
  der Fahrbahn (zwei Strommasten, Allee, Wrack) und 4 Bauwerke, die über den Rand ihres Bausteins ragen –
  der zählt beim Abstand der Bausteine nicht mit, Nachbarn stoßen also hinein.

  | Baustein | Befund | Änderung |
  |---|---|---|
  | Plattenbausiedlung | 3 Plattenbauten quer, je 11 m in der Straße (und über den Rand) | längs gestellt (`yaw 0`) – eine Zeile an der Straße |
  | Marktplatz | Querstraße 24 m in der Schule, 14 m in der Kirche; Reihenhaus 2 m, Haus 1 m im Band; Allee quer über die Straße | Querstraße ist ein Stich nach Norden `(0, 9.5, 4, 9.5)`, Allee längs der Hauptstraße, Häuser 2–3 m zurück |
  | Bahnhof | Lagerhalle 5 m im Band, Bahndamm 2 m über den Rand | Halle auf y −14, Bahndämme auf ±40 (schließen jetzt aneinander an) |
  | Ortseingang | Gewächshaus (30 m lang) quer, 4 m in der Straße | längs gestellt, Graben auf die Nordseite, Böschung in den Baustein |
  | Dorfkern | Mehrfamilienhaus 4 m, Bauernhaus 1,5 m im Band; niedrige Mauer mitten auf der Nordstraße | Häuser 3 m zurück, Mauer auf y 11 |
  | Straßenzug | Mehrfamilienhaus 1 m über den Rand | auf y 15 |

  Ziel überall: **1 m Luft** zwischen Straßenrand und Grundriss. Geändert sind die Daten in
  `create_settlement_content.py` und `create_structures2_content.py`; die Assets wurden damit neu
  geschrieben. Weil ein vollständiger Lauf von `create_structures2_content.py` auch die **Gebäude** neu
  anlegen und dabei die von Hand nachgezogenen Plätze aus S4-3 überschreiben würde, schreibt
  `MILSIM_ONLY=settlements` nur die Ortschaftsbausteine. Der Test wertet Treffer in **Gebäuden** jetzt als
  Fehler (Gelände nur als Meldung) und prüft zusätzlich den Rand: **10 Bausteine, 0 Durchdringungen,
  0 Straßentreffer, 0 über den Rand**.
- **Freihängende Straßenenden (erledigt 2026-11-04).** Die Verbindungsstraßen laufen von Ortsmitte zu
  Ortsmitte, die Ortsstraßen eines Bausteins liegen aber bis zu 30 m daneben (Industriegebiet, Bahnhof,
  Gehöft) – und das Abschneiden am ersten Haus setzt weitere Enden ins Freie. Neuer Schritt 6 im
  Weltbauer: Ein Ende ohne Anschluss in 20 m und nicht am Kartenrand bekommt ein Anschlussstück auf die
  nächste Straße, mit **gemeinsamem Knoten** (sonst wäre es eine Berührung, keine Kreuzung). Das Stück darf
  weder durch ein Haus noch durch Wasser laufen (die Brücken stehen zu dem Zeitpunkt schon).

  **Erste Fassung nahm nur den nächsten Punkt je Abschnitt** – bei einem am Haus abgeschnittenen Ende liegt
  der genau hinter diesem Haus: 6 angeschlossen, 5 versperrt. Jetzt werden Anschlussstellen alle 20 m
  gesammelt und von nah nach fern probiert: **7 angeschlossen, 0 ohne Straße in Reichweite, 4 versperrt**.
  Diese 4 enden an einem Haus – gewollt, denn genau dort wird die Landstraße abgeschnitten. Der Test zählt
  sie deshalb getrennt: **0 von 20 Enden hängen frei, 4 enden an einem Haus** (vorher 11 von 26), und er
  schlägt fehl, wenn mehr als ein Viertel der Enden wirklich frei hängt.

### Spieltest-Befunde vierte Runde (Benutzer, 2026-11-03) – noch nicht bearbeitet

Nach den Korrekturen von S3-… im Spiel nachgesehen. Fünf Befunde, noch **nichts davon gemessen**; die
rechte Spalte ist Vermutung.

| # | Befund | Erste Vermutung |
|---|---|---|
| S4-1 | Gruppen sitzen **gemischt** auf den Fahrzeugen auf (Soldaten eines Trupps verteilen sich über mehrere Fahrzeuge) | Die Sitzvergabe nimmt den nächsten freien Platz, ohne den Trupp zusammenzuhalten – Sitzplätze werden je Soldat statt je Teilverband vergeben |
| S4-2 | Das Umgehen von Gewässern wirkt **nur nahe am Wasser**, nicht von der Ausgangsposition aus | Folge der Navmesh-Rufer (S3-4): Über große Entfernung liegt am Start kein Netz, die Wegsuche scheitert und der Rückfall nimmt die gerade Linie. Erst in Rufernähe greift sie. `PlanAroundWater` müsste auch ohne Navmesh um das Wasser planen |
| S4-3 | Die Wegfindung **im Gebäude** arbeitet nicht | Der Weg zum Platz läuft über das Navmesh des Geländes; im Inneren fehlt es oder es endet an der Wand. S3-6 war nur gemessen „kommt hinein", nicht „findet den Platz" |
| S4-4 | Die **Ausrichtung** der Einheiten stimmt nicht, ebenso die **Vorschau** dazu | Formationsvorschau (UT-M6) und tatsächliche Aufstellung rechnen die Blickrichtung verschieden; beim Ausrichten am Platz dreht sich nur der Soldat, nicht die Aufstellung |
| S4-5 | **Esc ist doppelt belegt**: Die Bauvorschau der Pioniere bricht mit Esc ab – im Editor beendet Esc aber das Spiel | Belegt: `MilInputSet.cpp:95` bindet `Cancel` auf `EKeys::Escape`, und die Engine nimmt Esc im PIE für „Spiel beenden". Zweite Taste nötig (und ein Knopf in der Leiste) |
| S4-6 | **Ausgefallene Soldaten lassen sich auswählen** (Bild der vierten Runde: „4 Soldaten · 0/4 einsatzfähig · ausgefallen 4“, dazu „Befehle ausführbar: nein (keine eigenen Einheiten)“) | Die Auswahl filtert nicht nach Zustand; die Verfügbarkeitsprüfung merkt es erst hinterher und meldet dann irreführend „keine eigenen Einheiten“ statt „alle ausgefallen“ |

Dazu zwei Punkte aus der dritten Runde, die **weiter offen** sind: sechs Ortsstraßen laufen durch ein Gebäude
ihres eigenen Bausteins (Datenfehler) und 11 von 26 Straßenenden hängen frei.

**Gemessen und behoben (2026-11-03).**

| Befund | Messung vorher | nachher |
|---|---|---|
| S4-1 Trupps gemischt | zwei Trupps zu vier Mann verteilten sich **beide** über beide Fahrzeuge (Sitzprioritäten gehen fahrzeugweise vor: erst beide Fahrer, dann beide Schützen …) | jeder Trupp in **einem** Fahrzeug, beide Fahrzeuge mit Fahrer; der Führer bekommt den Kommandantensitz, sein eigener Trupp fährt bei ihm |
| S4-2 Wasser aus der Ferne | geplanter Weg über 2,4 km: **ein** Wegpunkt (gerade Linie), **368 m im Wasser** | 10 Wegpunkte, 171 m im Wasser – davon **6 m offenes Wasser**, der Rest sind Brücken und Furten |
| S4-3 Wegfindung im Gebäude | – | **nicht nachstellbar**: 9 von 9 Soldaten laufen durch das erzeugte Haus (32 Räume, 42 Türen, 4 Treppen) und stehen nach 36 s **auf ihrem Platz**, Abweichung 0,0 m |
| S4-4 Ausrichtung | nach dem Eintreffen behielt jeder die Richtung seines letzten Schrittes | der Anker dreht sich am Ziel in die befohlene Richtung, die Folger stehen zu ihm – dieselbe Richtung, die die Vorschau zeigt |
| S4-5 Esc | Esc war die einzige Taste und beendet im Editor das Spiel | zusätzlich die Rücktaste, dazu ein Knopf „Abbrechen" oben, sobald etwas scharf geschaltet ist |
| S4-6 Ausgefallene auswählbar | Rahmen- und Verbandsauswahl nahmen Gefallene mit; das Panel meldete dann „keine eigenen Einheiten" | Rahmen und Verband überspringen Ausgefallene (der gezielte Klick auf einen Gefallenen bleibt möglich), das Panel nennt den wahren Grund |

**S4-2 im Einzelnen.** Die Ursache war nicht die Wasserumgehung, sondern das fehlende Navmesh: Es entsteht
seit S3-5 nur um die Rufer, ein Ziel 2 km weiter liegt auf keinem Netz, die Wegsuche scheitert und der
Rückfall nimmt die gerade Linie – quer durch den See. Die **Fahrzeuge** hatten dafür seit W-M3 die
Fernwegplanung über das Kostenraster der Weltbeschreibung, die Infanterie nicht; und ihr Tor hing am
Gelände-Streaming statt am Navmesh. Vier Korrekturen, jede einzeln gemessen:

1. Die Infanterie plant ab 1 km ebenfalls grob über das Kostenraster (`UMilCommandSubsystem::BuildPath`), und
   das Tor fragt jetzt `IsStreaming() || UsesNavInvokers()`.
2. Start und Ziel nehmen die **nächste passierbare Zelle** (`FindNearestPassable`). Ohne das scheiterte die
   Grobplanung genau am Ufer – dort berührt jede Zelle Wasser –, und der Rückfall lief wieder gerade.
3. Eine Brücke zählt nur noch in **ihrer eigenen** Zelle (vorher im Umkreis von zwei Zellbreiten: die Zelle
   galt als passierbar, obwohl die Brücke 400 m entfernt lag). Der Weg nimmt die **beiden Enden** des
   Übergangs als Wegpunkte, nicht die Brückenmitte – die liegt im Wasser, und der Weg dorthin führte am Ufer
   entlang durch den Fluss (gemessen 108 m auf 122 m).
4. Ausgedünnt wird nur, wo die Abkürzung trocken bleibt; sonst bleiben die Zwischenzellen stehen. Das Ziel
   wird angehängt statt getauscht, sonst knickte der letzte Abschnitt aus der Zellenkette ins Wasser.

Die Zellen sind 200 m groß und werden mit 5 x 5 Punkten bis auf drei Viertel des Randes abgetastet. Ein
feineres Raster (9 x 9 bis in die Ecken) sperrte jede Zelle, die Wasser nur berührt – am Ufer war damit alles
im Umkreis von 800 m gesperrt und die Grobplanung scheiterte **immer**. Verworfen.

**S4-3 gefunden, nachdem der Benutzer es genauer beschrieben hat** („die Soldaten gehen durch Wände und
gehen dann auf ihre Position, aber außerhalb der Wände", 2026-11-03). Der erste Test maß nur, *ob* sie
ankommen – nicht *wo*. Mit der richtigen Messgröße standen **42 von 58 Plätzen außerhalb des Grundrisses**
(bis 0,60 m) und **7 von 9 Soldaten draußen**. Drei Fehler:

1. **Fenster- und Türplätze lagen vor der Wand.** `MilSim::Building::Generate` verschob sie um 40 bzw. 60 cm
   nach **außen** (`WindowOutset`, `DoorOutset`) – gedacht als „knapp vor der Wand, Sicht nach außen",
   tatsächlich im Freien. Jetzt nach innen (`WindowInset`, `DoorInset`).
2. **Die Richtung war obendrein falsch:** verschoben wurde entlang der Verbindung Mitte → Öffnung. Für eine
   Tür nahe einer Ecke zeigt die schräg; der Platz landete neben der Tür. Jetzt entlang der **Wandnormalen**,
   die auch den Schusssektor des Platzes bestimmt (S-M2).
3. **Der Weg im Haus begann dort, wo der Soldat stand.** Die nächste Außentür galt nur im Umkreis von 6 m,
   und das Eintreten lässt einem Stehengebliebenen 25 m Spielraum – er lief also quer durch die Wand zum
   ersten Raum. Jetzt beginnt der Weg **immer** an der nächsten Außentür: Der Soldat geht erst zur Tür und
   dann hinein. **Den Spielraum beim Eintreten auf 5 m zu kürzen war der falsche Weg** – dann kam ein Teil
   der Gruppe gar nicht mehr hinein (gemessen 2 von 4, 3 von 4, 8 von 9), und das ist genau Befund S3-6.
   Verworfen.

**Editor-Schritt (ausgeführt):** Die Plätze stehen als Daten im Asset. Die Korrektur am Generator wirkt erst,
wenn die vorhandenen Plätze mitgezogen werden – dafür gibt es jetzt `Scripts/Python/fix_structure_slots.py`.
Es verschiebt **nur** Fenster- und Türplätze, die außerhalb des Grundrisses liegen, an dieselbe Stelle der
Wand nach innen und setzt ihre Blickrichtung auf die Wandnormale; die Verteilung entlang der Wand bleibt.
Ausgeführt für **19 Gebäude** (von 1 bis 81 Plätzen je Gebäude), Platzzahl überall unverändert.

**Erster Versuch verworfen:** alle Plätze mit `apply_generated_slots()` neu erzeugen. Das überschrieb die
**von Hand gesetzten** Plätze der zehn Gebäude aus `create_structures_content.py` mit Generatorausgabe – der
Katalogtest fiel danach an der Fensterzahl auf (Scheune 3 statt 4 je Geschoss, Reihenhaus 11 statt 12).

Gemessen danach: 0 von 61 Plätzen außerhalb, 9 von 9 Wegen beginnen an einer Außentür, 0 von 9 Soldaten
stehen am Ende draußen. Der Katalogtest prüft jetzt das Gegenteil von vorher: Fenster- und Türplätze liegen
**hinter** der Wand.

**Noch nicht gemessen:** ob die Vorschau im Spiel nun zur Aufstellung passt (S4-4) – das ist ein Sichttest.

**Was daran zusammenhängt:** S3-4 und S3-5 haben vermutlich **eine** Ursache – ein Navmesh, das nur um die
Rufer herum entsteht. Das ist kein Fehler des Streamings (es soll so sein), sondern einer der Annahme: Bauen,
Wegsuche und Wasserumgehung verlassen sich darauf, dass überall ein Navmesh liegt. Das ist zuerst zu messen –
wenn es stimmt, ist es **eine** Korrektur statt zweier.

### Spieltest fünfte Runde (Benutzer, 2026-11-03): Darstellung der Gebäude – beide behoben

Der Benutzer hat die Korrektur von S4-3 im Spiel nachgesehen („die Soldaten funktionieren im Haus jetzt
besser") und dabei zwei Fehler der **Darstellung** gefunden. Beide betreffen nur das Bild: Sicht, Schuss und
Wegfindung laufen über den unsichtbaren Quader bzw. den Raumgraph, nicht über diese Bauteile.

| # | Befund | Ursache | Behebung |
|---|---|---|---|
| S5-1 | „Balken", die aus den Wänden ragen | `MilSim::Parts::AddWall` rechnet die Kantenlängen in **Weltachsen** (`bAlongX ? (Länge, 25, Höhe) : (25, Länge, Höhe)`), gab den Stücken der Ost- und Westwand aber zusätzlich `Yaw = 90`. Die Darstellung setzt die Größe im **lokalen** System (`AMilStructureActor::BuildParts`: `FTransform(FRotator(Pitch, Yaw, Roll), Centre, Size/100)`) und drehte sie damit ein zweites Mal – jedes Stück lag quer zur Wand. Folge: Die beiden Schmalwände fehlten, ihre Stücke, Brüstungen, Stürze und Scheiben standen als Balken im Freien | `Yaw = 0` in `AddWall`; die Quader sind achsparallel, die Drehung trug keine Information |
| S5-2 | In den Gebäuden fehlen Türen | Der Grundriss **hat** Innentüren (`FMilBuildingDoor`, `MilBuildingLayout.cpp:111`), und die Wegfindung benutzt sie (`UMilEngineeringSubsystem`, Raumgraph). Die Zerlegung in Bauteile las `Layout.Doors` jedoch nie: `AddInner` setzte je Raumseite **einen durchgehenden Quader** über die volle Geschosshöhe. Ausgespart wurden nur die Öffnungen der Außenwände (`FMilBuildingOpening` – Fenster und Eingänge). Die Soldaten gingen also durch echte Türen, zu sehen war dort Wand – ein Teil dessen, was in der vierten Runde als „durch Wände laufen" auffiel | `AddInner` spart die Türen des Geschosses aus, wie die Außenwand: Stück davor, Sturz ab 210 cm, Stück dahinter. Die Zusammenfassung doppelter Wände zwischen Nachbarräumen (Raster `Seen`) bleibt, sonst entstünde die Tür zweimal |

**Warum die Tests das nicht gesehen haben:** `MilSim.Core.Structures3.Parts` prüfte `Center` und `Size` und
ließ die Drehung außer Acht – also genau die Annahme „Größe in Weltachsen", mit der die Rechenseite recht hatte
und die Darstellung nicht. Innentüren prüfte er gar nicht. Beides ist jetzt im Test:

- **kein Bauteil ragt aus der Wand**: für die aufrechten Teile (Wand, Innenwand, Brüstung, Sturz, Füllung) wird
  die Ausdehnung **mit** der Drehung gerechnet und muss im Grundriss bleiben (Dach und Treppe sind geneigt und
  bleiben außen vor). Mit dem alten Stand schlägt das fehl.
- **Innentüren bleiben frei**: an jeder Tür des Erdgeschosses steht in Durchgangshöhe keine Innenwand.

Messwerte nach der Korrektur: Haus 123 Bauteile (20 Wand, 48 Innenwand), 7 Innentüren im Erdgeschoss, 0
zugemauert; Wohnblock 359 Bauteile (58/128), 10 Türen, 0 zugemauert; Scheune und Kirche sind Hallen ohne
Innentüren. Kein Bauteil ragt mehr aus dem Grundriss.

**Nicht angefasst:** Die Treppe ist weiterhin eine schräge Platte (Platzhalter seit S-M1), Türen haben kein
Türblatt im Inneren (an der Außenwand gibt es eines), und die Innentüren kennen keinen Zustand (offen/zu/
verbarrikadiert gibt es nur an der Außenwand, S-M3).

S3-7 berührt den Weltgenerator und damit möglicherweise den Zweig `weltkarte`; vor dem Anfassen abstimmen.

Hier werden weitere Korrekturwünsche gesammelt, z. B. aus den noch ausstehenden Sichttests
(Taktik- und Nahkampfkapitel) oder bekannten Grenzen (Fahrzeuge weichen sich nicht aus, Ausrichten am Platz auf der Stelle, Minimap ohne Zoom/ausblenden, Fight-p99 knapp über 8 ms).

## 6. Meilensteine und offene Entscheidungen

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| K-M1 Kurven | Spur des Ankers, Plätze in Spur-Koordinaten (Nachfolgerprinzip), Glättung, Bremsen in engen Kurven, Übergang in den Stillstand | Core-Test, PIE L-Kurve (kein Element rückwärts/kreuzend), Lastfälle unverändert |
| K-M2 Formationswechsel | kreuzungsfreie Platzzuordnung, abgeschwächtes Ausweichen unter Kameraden, Halteband (K6) | PIE Wechsel Linie → Kolonne → Keil ohne Pendeln |
| K-M3 Einsatzregel je Verband | Regel am Verband, Soldaten-Einstellung, Vererbung, „Übernehmen“, globaler Schalter über die obersten Verbände (K7) | Core-Test Auflösung, PIE Vererbung |
| K-M4 Befehlsleiste | Leiste unten nur bei Auswahl, nur mögliche Aktionen (K4), Einsatzregel mit „Übernehmen“, Tempo oben rechts, Panel rechts entschlackt | Sichttest; Test der Verfügbarkeitsprüfung |
| K-M5 Fahrzeugbaum | Reiter „Verbände | Fahrzeuge“ mit je einem Baum, Fahrzeugzustand, Auswahl, Fokus, Filter | Sichttest, PIE-Test Liste |
| K-M6 Feuerauftrag an Waffe | Auswahl der Steilfeuerwaffe in der Leiste bzw. per Klick (K5) | PIE: gewählter Mörser feuert |
| K-M7 Abschluss | weitere Punkte aus §8 nach Absprache, Lastfälle, Doku | Tag `corrections` |

**Entscheidungen (Benutzer, 2026-10-13):**
1. **Zeitpunkt:** vor Phase 6.
2. **K1:** dynamisches Kurvenlaufen nach dem Nachfolgerprinzip.
3. **K2:** Leiste nur bei Auswahl.
4. **K3:** Reiter mit Bäumen darin.
5. **Weitere Punkte:** K4 (nur mögliche Aktionen), K5 (Waffe für die Feueranforderung wählen), K6 (Formationswechsel ohne Gewusel), K7 (Einsatzregel je Verband mit Vererbung, ergänzt 2026-10-13).

## 9. Ergebnis (Abschluss K-M7, 2026-10-13)

| Meilenstein | Umsetzung | Tests |
|---|---|---|
| K-M1 Kurven | `MilSim::Formation::FTrail` (Spur je Anker: Punkte alle 1 m, höchstens 200, beim Losgehen 60 m entlang der Marschrichtung vorbelegt), `TrailSlot` (Plätze in Spur-Koordinaten, Querrichtung über den doppelten Seitenabstand geglättet, Innenflügel auf 80 % des Kurvenradius begrenzt, Elemente vor dem Anker geradlinig); `ISlotProvider` im `FollowStep`, Spur nur auf dem Marsch (Wurzel läuft einen Pfad), gerade Spur → einfache Formel (Leistung); im Stand starre Aufstellung | Core `MilSim.Core.Corrections.FormationTrail`, PIE `MilSim.Game.Integration.FormationCurve` (Rückwärtsanteil < 5 %) |
| K-M2 Formationswechsel | Platzzuordnung mit Paartausch (Summe der Wege minimal, kreuzungsfrei), Vorrang nach Restweg beim Ausweichen zweier laufender Soldaten (der mit mehr Restweg weicht seitlich aus) | PIE `MilSim.Game.Integration.FormationChange` (Wegverhältnis Mittel < 1,3) |
| K-M3 Einsatzregel je Verband | `FMilOrgNode::ROE` (leer = übernimmt), `FMilUnitCombat::bROEOverride`, `FMilOrganizationModel::ResolveROE`; Befehl: vollständig gewählte Verbände erhalten die Regel als eigene, einzeln gewählte Soldaten eine eigene Einstellung, `MilSim.ROE.Inherit` („Übernehmen“) löscht sie; manuell geänderte Unterverbände behalten ihre Regel; Taktik/KI setzen die Regel nur vorübergehend (`FMilCommandRequest::bTemporaryROE`), nach einer Taktik `RefreshROE`; Anzeige „eigene / Verband / übernommen“ | PIE `MilSim.Game.Integration.ROEInheritance` |
| K-M4 Befehlsleiste | `SMilCommandBar` (unten rechts neben der Minimap, nur bei Auswahl), nur verfügbare Befehle (`UMilCommandSubsystem::GetAvailableCommands`), Haltung, Einsatzregel mit „Übernehmen“, Formation, Taktik/Feuer; `SMilTopBar` oben rechts (alle Feuer frei/halten, Tempo); Panel: Statistik/Leistung einklappbar, Einsatzregel je Verband im Baum | PIE `MilSim.Game.Integration.CommandAvailability` |
| K-M5 Fahrzeugbaum | Reiter „Verbände | Fahrzeuge“, `MilSim::VehicleList::Build` (Zustand je Fahrzeug: Besatzung, Fahrer/Schütze, Kraftstoff, Munition, Schaden, bewegungsunfähig, Wrack; Filter eigene/einsatzbereit/beschädigt/alle), Klick wählt, Doppelklick fokussiert | PIE `MilSim.Game.Integration.VehicleList` |
| K-M6 Feuerauftrag an Waffe | `UMilCombatSubsystem::CollectFireSupport` (erreichbare Steilfeuerwaffen, gleiche Reihenfolge wie die Vergabe), Wahl in der Leiste bzw. Klick auf Mörser/Geschütz; der Befehl trägt die Waffe in `TargetUnit`/`TargetVehicle` | PIE in `CommandAvailability` (gewählter, entfernterer Mörser feuert) |

**Lastfälle** (5 040 Soldaten, nach K-M6): Combined 6,51 / 12,08 ms, Fight 6,01 / 8,73, Mech 7,78 / 10,88, Tactics 4,60 / 7,10, Move 3,10 ms (`docs/PERFORMANCE.md`). Combined liegt im Mittel knapp über dem Ziel 6 ms (vorher 5,72): Formationsfolge mit Spur (+0,35 ms) und veränderter Gefechtsverlauf; **dem Benutzer vorgelegt**.

**Grenzen:** Plätze außerhalb des Navmesh lassen Soldaten an der Kante pendeln; die Verfügbarkeitsprüfung steuert nur die Anzeige (die Befehlsannahme lehnt nicht ab, um Taktiken/KI nicht zu brechen); Leiste ohne Tastenbelegung für neue Schaltflächen; Fahrzeugbaum ohne Sortierung.

**Sichttest:** Checkliste in `docs/EDITOR_SETUP.md` („Sichttest Korrekturen“).
