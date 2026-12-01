# Kapitel GK – Grabenkampf und Stellungen, Kapitel FU – Feuerunterstützung

Stand: 2026-11-14. Spieltest siebte Runde (nach K7, Commit `9bfbbad`). Befunde und Wünsche des Benutzers, Plan und
Entscheidungen. Freigabe des Benutzers am 2026-11-14 (Antworten auf die drei offenen Fragen, siehe §4).

## 1. Punkte des Benutzers

| Nr. | Befund bzw. Wunsch | Teil |
|---|---|---|
| 1 | Das Einrücken in den Graben funktioniert nicht | GK-M1 |
| 2 | Kampfstände lassen sich nicht in den Graben bzw. an den Graben bauen | GK-M4 |
| 3 | Das Ausrichten der Zusatzbauten funktioniert noch nicht richtig | GK-M4 |
| 4 | Tunnel funktionieren nicht | GK-M5 |
| 5 | Gräben wie Gebäude ansehen, mit eigenem Grabenkampfsystem und anderen Stellungsmöglichkeiten | GK-M1 … GK-M3 |
| 6 | Kampfstände auch ohne Decke (beides: offen und überdacht) | GK-M4 |
| 7 | Feueranforderung in eine eigene Schaltfläche bei der Kampfunterstützung auslagern: sämtliche Feuerunterstützung in ein eigenes Panel | FU-M1 |
| – | Die Artillerie richtet sich jetzt aus (K7-2 bestätigt) | – |

## 2. Befunde aus dem Protokoll des Spieltests

- **Einbau (2, 3):** Die Gräben sind frei gezeichnet. Linie 0 hat 27 Stücke auf 28 m, Linie 1 21 Stücke auf 26 m –
  fast alles **Eckstücke**. `UMilEngineeringSubsystem::SnapToTrench` sucht nur gerade Grabenstücke
  (`TrenchVariant == 0`) und übergeht Ecken; darum rastete nichts ein, alle Kampfstände wurden frei gebaut
  (`Baustelle Kampfstand ...: 3 Arbeiter` ohne „am Graben") und richteten sich nur nach Truppe bzw. Mausrad aus.
  Seit K7-4 (durchgehendes Grabennetz) ist die Unterscheidung „gerade/Ecke" für den Einbau ohne Sinn.
- **Einrücken (1):** Die Zuordnung (`UpdateOccupancy`) prüft Stück für Stück den Grundriss. Bei vielen kurzen
  Eckstücken greift das unzuverlässig; die genaue Ursache wird in GK-M1 am Grabennetz selbst gelöst statt am Stück.
- **Tunnel (4):** Der erste Versuch wurde abgelehnt („braucht an beiden Enden ein eingegrabenes Bauwerk oder einen
  Graben"), der zweite verband zwei Stücke **derselben** Grabenlinie (8 m) – ohne Nutzen. Ein Bauauftrag brach ab,
  weil die Arbeiter fehlten.
- **Feueranforderung (7):** Die Schaltflächen „Feueranforderung" und „Feuer Nebel" stehen in der Befehlsleiste
  (Gruppe Kampf) und gehen nur mit einer Auswahl, die eine Waffe erreicht (Rufweite oder Funker). Luftunterstützung
  (`UMilAirSupportSubsystem::RequestStrike`, Kapitel C) hat **keine Bedienung** – sie wird nur im Lasttest
  angefordert, und kein Szenario setzt einen Vorrat.

## 3. Plan

| Meilenstein | Inhalt |
|---|---|
| **FU-M1 Panel Feuerunterstützung** | Eigene Schaltfläche **„Feuer [J]"** oben und Taste **J**; das Panel zeigt **alle** Steilfeuerwaffen der eigenen Seite (Mörser, Geschütze, Raketenwerfer) mit Zustand, Bestand und Entfernung, unabhängig von der Auswahl, dazu die Luftunterstützung (Vorrat, laufende Einsätze). Wahl von Waffe (oder automatisch), Munition (Spreng/Nebel) und Schusszahl, dann Ziel per Rechtsklick. Laufende Aufträge mit Fortschritt und **Feuer einstellen**. Die Feuerschaltflächen verschwinden aus der Befehlsleiste. Der Spieler fordert **direkt aus dem Panel** an (ohne Anfordernde, ohne Rufweite); die KI fordert weiter über ihre Einheiten an (Rufweite bzw. Funker). |
| **GK-M1 Graben als Bauwerk** | Eine gezeichnete Linie (mit Abzweigen) ist **ein** Bauwerk mit Plätzen entlang der Linie (`FMilTrenchLineState`). Rechtsklick auf den Graben = **„Graben besetzen"**: der Trupp verteilt sich um den angeklickten Punkt auf die Plätze, Blick zur Front. Einrücken und Bewegung im Graben auf der Linie statt Stück für Stück. Besetzung sichtbar. |
| **GK-M2 Stellungsmöglichkeiten** | Platzarten: Schützenauftritt (feuert über die Brustwehr), Deckung (geduckt, feuert nicht, voll geschützt), Beobachter, MG-Platz (größeres Schussfeld), rückwärtig (Front umgedreht). Befehle „In Deckung" und „Feuerbereit" für alle im Graben (z. B. unter Artilleriefeuer). |
| **GK-M3 Grabenkampf** | Abschnittsweise: Angreifer brechen an einer Stelle ein und kämpfen sich Abschnitt für Abschnitt (zwischen den Knicken) vor – Handgranate in den nächsten Abschnitt, dann Nahkampf; Verteidiger können abriegeln (Abschnitt aufgeben, nächsten halten); eroberte Abschnitte gehören den Angreifern. |
| **GK-M4 Einbau neu, offene Kampfstände** | Einrasten an jeder Stelle der Linie (auch in Kurven), Ausrichtung nach Linie und Front; **offene Kampfstände** (Schützen, MG, Panzerabwehr; eine Ausführung, ohne Decke) zusätzlich zu den überdachten; die Soldaten passen sich an (Haltung je nach Stand); hinein, davor, dahinter; Plätze der Kampfstände gehören zum Graben. |
| **GK-M5 Tunnel** | Enden rasten an Bauwerken bzw. Grabenlinien ein; nicht beide an derselben Linie; Vorschau und Meldung beim Zeichnen; Durchgang geprüft. |

Reihenfolge: **FU-M1 → GK-M1 → GK-M4 → GK-M5 → GK-M2 → GK-M3**.

## 4. Entscheidungen des Benutzers (2026-11-14)

| Frage | Entscheidung |
|---|---|
| Wer fordert Feuer an? | **Spieler direkt aus dem Panel, KI über ihre Einheiten** |
| Offene Kampfstände | **eine Ausführung**, die Soldaten passen sich an |
| Grabenkampf | **erst einmal abschnittsweise** |

## 5. Umsetzung

**FU-M1 umgesetzt (2026-11-14): Panel Feuerunterstützung.**

- **Bedienung:** Schaltfläche „Feuerunterstützung [J]" in der Leiste oben rechts bzw. Taste **J** öffnet
  `SMilFireSupportPanel` (oben in der Mitte). Inhalt: Munition (Spreng/Nebel), Schuss je Rohr (Vorgabe, 1, 3, 6, 12),
  „automatisch" bzw. gewählte Waffe, „Feuer anfordern" → Rechtsklick ins Gelände (Shift hält die Anforderung für
  weitere Ziele scharf); Liste **aller** Steilfeuerwaffen der eigenen Seite (Mörser, Geschütze, Raketenwerfer) mit
  Verband, Zustand, Bestand, Reichweite und laufendem Auftrag, laufende zuerst; Klick wählt die Waffe (erneut =
  automatisch), auch ein Klick auf die Waffe im Gelände; „Feuer einstellen" je Auftrag; Luftunterstützung mit Vorrat,
  „Luftunterstützung anfordern" und „Neues Ziel" für Einsätze über dem Gefechtsfeld; letzte Meldung.
- **Befehle ohne Einheiten:** `MilSim.Command.FireSupport`, `MilSim.Command.CeaseFire`, `MilSim.Command.AirStrike`
  (`MilSim::Commands::IsPanelType`) sind ohne Einheiten gültig und laufen ohne Befehlsverzug
  (`UMilCommandSubsystem::ExecutePanelCommand`); neue Felder `FMilCommandRequest::FireRounds` und
  `SupportMissionId`. Rückmeldung `GetLastPanelReport`, Ablehnungen zusätzlich als Meldung.
- **Steilfeuer direkt:** `UMilCombatSubsystem::RequestFireMission(..., bDirect)` bzw. `CollectFireSupport(..., bDirect)`
  ohne Anfordernde und ohne Ruf-/Funkweite; Reichweite, Bestand und Batteriesalve (KA-M8) gelten weiter.
  `GetAllFireSupport` (alle Waffen einer Seite), `CeaseFire` (Auftrag beenden). Die **KI** fordert unverändert über
  `MilSim.Command.FireMission` mit ihren Einheiten an (Funker oder 300 m Rufweite).
- **Luftunterstützung:** Kein Szenario setzte bisher einen Vorrat. Neu ein Vorgabevorrat in den Einstellungen
  (`DefaultAirSupportAircraft/Loadout/Missions/ApproachSeconds`, **PLATZHALTER: zwei Erdkampfeinsätze je Seite, 60 s
  Anflug**), gültig, solange Szenario bzw. Test keinen eigenen Vorrat setzen; beim ersten Abruf fest eingetragen.
- **Befehlsleiste:** „Feueranforderung" und „Feuer Nebel" entfernt, ebenso die Zeile „Waffe"; unter dem
  Einheitenbaum steht ohne Geschütz in der Auswahl nur noch die Zahl laufender Feueraufträge mit Hinweis auf [J].
- **Tests:** `MilSim.Core.Commands.FireSupportPanel` (Panelbefehle ohne Einheiten gültig, Feueranforderung der
  Einheiten nicht, nicht in der Leiste), `MilSim.Game.Integration.FireSupportPanel` (Mörser 2,5 km von jedem
  eigenen Soldaten: KI-Weg ohne Funker abgelehnt, Panel mit gewählter Waffe und drei Schuss angenommen, Liste zeigt
  den Auftrag, Feuer einstellen, Ziel außer Reichweite abgelehnt, automatisch, Luftunterstützung aus dem
  Vorgabevorrat samt neuem Ziel); `MilSim.Game.CommandBar.Layout` angepasst.
- **Grenzen:** Die KI fordert keine Luftunterstützung an (wie bisher); der Vorrat wird nicht gespeichert;
  Luftunterstützung zielt auf einen Ort (ein Fahrzeug nur, wenn der Mauszeiger auf einem gegnerischen Fahrzeug liegt).

**GK-M1 umgesetzt (2026-11-14): Graben als Bauwerk.**

- **Ursache „Einrücken geht nicht":** Seit K7-4 folgt die Grube der Zeichnung (Grabennetz), Zuordnung, Sohlenhöhe und
  Einrücken rechneten aber weiter mit dem Grundriss jedes Stücks. Bei frei gezeichneten Gräben (lauter kurze
  Eckstücke mit anderer Lage als das Netz) passte beides nicht zusammen. Jetzt rechnen alle drei über die Linie:
  `TrenchLocal` (Bogenlänge, Abstand quer mit Vorzeichen zur Front, Überstand am Ende), `InTrenchPiece`,
  `TrenchLineFloorDrop` (wie `FloorDrop`, aber quer zur Linie), Einrücken an die nächste Wand der Grube. Stücke
  stehen im Bauwerksraster auch dort, wohin ihr Bereich entlang der Linie reicht.
- **Graben besetzen:** Rechtsklick mit Soldaten zu Fuß auf einen eigenen Graben (Hinweis „Graben besetzen") bzw.
  Befehl Besetzen: `FindOccupiableAt` liefert ein Stück der Linie, wenn dort kein Gebäude bzw. eingegrabenes
  Bauwerk ist (liegt der Klick im Graben und nicht im Grundriss eines Bauwerks daneben, gilt der Graben);
  `StartOccupyTrench` verteilt die Soldaten um den angeklickten Punkt auf Plätze alle 2,5 m
  (`TrenchPostSpacing`), an der Brustwehr, Blick zur Front; Reihenfolge wie sie stehen (keiner kreuzt); überbaute
  Stücke, Baustellen und belegte Plätze werden ausgelassen. Jeder geht einzeln zu seinem Platz (interner
  Bewegungsbefehl mit Zielrichtung), hält ihn danach (Formation aus, Schussfeld ±80° nach vorn), Bewegen gibt ihn
  frei (`LeaveBuildings`). Gegnerische Gräben: abgelehnt (Grabenkampf folgt mit GK-M3).
- **Tests:** `MilSim.Game.Integration.TrenchOccupy` (frei gezeichneter Graben aus 1,3-m-Stücken: Einrücken neben
  einem Eckstück, Sohle entlang der ganzen Linie, sechs Soldaten besetzen, an der Brustwehr, auf der Sohle, Blick
  zur Front, verteilt um den Klick, Bewegen gibt frei).
- **Grenzen:** Grabenplätze werden nicht gespeichert (nach dem Laden stehen die Soldaten im Graben, halten aber
  keinen Platz mehr); Platzarten (Deckung, Beobachter, MG) folgen mit GK-M2.

**GK-M4 umgesetzt (2026-11-14): Einbau an jeder Stelle, offene Kampfstände.**

- **Ursache „Einbau geht nicht":** `SnapToTrench` suchte nur gerade Stücke (`LineSegmentLength > 0`) - ein frei
  gezeichneter Graben besteht fast nur aus Eckstücken. Neu `SnapToTrenchLine`: rastet an jedem fertigen,
  nicht überbauten Stück einer Linie ein; hinein/darüber am Mauszeiger (so, dass das Bauwerk auf der Linie liegt),
  davor/dahinter an der Mitte des Stücks (dort sitzt die Öffnung des Abzweigs); **Ausrichtung nach Linie und Front
  an dieser Stelle**; überbaut sind alle Stücke, deren Bereich unter den Grundriss reicht; Verbindungsgraben quer
  zur Linie. Das alte Einrasten gilt nur noch für Grabenstücke ohne Linie.
- **Offene Kampfstände** (eine Ausführung, `DA_Structure_FightPos{Rifle,MG,AT}Open`, Tags
  `MilSim.Structure.FightPos*Open`): Grube 0,8 m mit Bretterverschalung, Brustwehr aus Erde mit Sandsäcken, Wälle
  an den Seiten, Eingang mit Stufen hinten; keine Decke, keine Schnittansicht; Plätze an der Brustwehr mit weitem
  Schussfeld; Schutz nach vorn gegen Gewehr und Splitter, kaum gegen Steilfeuer (PLATZHALTER-Werte in
  `create_engineering_content.py`); die Soldaten knien darin (Regel der flachen Stellungen). Modelle
  `fight_pos_open` in `build_structures.py` samt Einbau-Varianten (`--gk4`), 15 Modelle.
- **Plätze der Kampfstände gehören zum Graben:** Beim Besetzen des Grabens bekommen angebaute besetzbare Bauwerke
  (Kampfstände, Bunker; `CollectTrenchAttachments`) in der Nähe zuerst Soldaten (`AssignOccupant`), die übrigen
  gehen auf Grabenplätze.
- **Tests:** `TrenchOccupy` (offener Kampfstand rastet an Eckstücken hinein ein, nach der Front ausgerichtet, auf der
  Linie, überbaut; dahinter mit Verbindungsgraben; Graben neben dem Kampfstand besetzen füllt ihn mit);
  `TrenchAttach` angepasst (hinein am Mauszeiger statt auf der Abschnittsmitte); `TrenchNet` an eine eigene Stelle
  der Talkarte verlegt (zwei Tests bauten ihren Graben an dieselbe Stelle). Bilder `MilSimPerf.Fw.Trenches`
  Fw_20–Fw_22 (`Offen_*`).
- **Dahinter zur Front** (Entscheidung des Benutzers 2026-11-14): Bauwerke mit Scharten bzw. Plätzen an der
  Brustwehr (Kampfstände, Bunker) schauen auch dahinter zur Front. Sie stehen dann vom Abzweig aus seitlich versetzt
  (halbe Länge + 1,1 m), der Verbindungsgraben führt erst quer nach hinten, knickt ab (Stirnwand am Knick) und
  läuft längs zum Eingang hinten. Unterstände (nur Innenplätze) drehen sich wie bisher mit dem Eingang zum Graben.
  `TrenchAttach` erwartet für den Bunker dahinter jetzt die Front des Grabens; `TrenchOccupy` prüft Blick, Lage hinter
  dem Graben, Knick und Ende am Eingang.

**GK-M5 umgesetzt (2026-11-14): Tunnel.**

- **Befund:** Die Enden mussten im Grundriss eines Bauwerks bzw. Grabenstücks liegen (bei frei gezeichneten Gräben
  kaum zu treffen), und zwei Stücke **derselben** Grabenlinie galten als verschiedene Enden - daher der 8-m-Tunnel
  im Spieltest, der den Graben mit sich selbst verband.
- **Einrasten** (`SnapTunnelEnd`): an einem eingegrabenen Bauwerk bis 6 m daneben (Mitte; der Gang beginnt an
  seinem Rand) bzw. an der Achse einer Grabenlinie bis 4,5 m daneben (Mundloch auf der Grabensohle); beim Planen,
  Bauen und Setzen gleich. `FindTunnelEnd` erkennt Stücke einer Linie über deren Bereich.
- **Verschiedene Ziele** (`SameTunnelEnd`): zwei Stücke derselben Linie sind dasselbe Ziel - abgelehnt mit dem
  Grund „Tunnel braucht zwei verschiedene Ziele".
- **Vorschau beim Zeichnen** (`DescribeTunnelLine`): am Mauszeiger „Tunnel von Graben 2 nach Bunker Holz, 25 m -
  loslassen: bauen" bzw. was fehlt.
- **Tests:** `MilSim.Game.Integration.TunnelSnap` (frei gezeichneter Graben und Bunker: zweimal derselbe Graben
  abgelehnt samt Grund, daneben angesetzte Enden rasten ein, Mundloch auf der Grabenachse, zwei Soldaten nehmen mit
  Bewegen den Tunnel und kommen am Bunker heraus); `MilSim.Game.Integration.Tunnel` unverändert grün.

**GK-M2 umgesetzt (2026-11-14): Stellungsmöglichkeiten im Graben.**

- **Platzarten nach Rolle** (`EMilTrenchPost`): MG-Schütze und Panzerabwehr an **MG-Plätze** (Schussfeld ±110°),
  Führer und Funker als **Beobachter** (±120°), alle übrigen am **Schützenauftritt** (±80°). Anzeige im Fenster
  unter dem Einheitenbaum („Graben: MG-Platz, feuerbereit").
- **Befehle** (Befehlsleiste, Gruppe Gebäude, nur für Soldaten auf Grabenplätzen): **In Deckung**
  (`MilSim.Command.TrenchCover`: liegend, kein Schussfeld, Schaden ×0,25 gegen Gewehr/Panzerabwehr, ×0,5 gegen
  Splitter/Steilfeuer - z. B. unter Artilleriefeuer), **Feuerbereit** (`TrenchReady`: zurück, kniend im flachen,
  stehend im tiefen Graben), **Front umkehren** (`TrenchReverse`: an die Rückwand, Blick, Schussfeld und
  Deckungssektor nach hinten).
- Der Deckungssektor eines Grabenstücks folgt jetzt der Linie (bzw. dem Platz), nicht mehr dem Grundriss des Stücks.
- **Test** `MilSim.Game.Integration.TrenchPosts`.

**GK-M3 umgesetzt (2026-11-14): Grabenkampf abschnittsweise.**

- **Abschnitte** von 10 m (`TrenchSectionLength`) je Linie mit Besitzer (`SectionOwner`, zuerst die bauende Seite)
  und Abriegelung (`SectionBlocked`).
- **Stürmen:** Graben besetzen (Rechtsklick, Hinweis „Graben stürmen") bzw. Gebäude räumen auf einen gegnerischen
  Abschnitt startet `StartTrenchAssault`: Die Angreifer laufen zum Einbruchspunkt, werfen Handgranaten in den
  Abschnitt (höchstens drei), dann Nahkampfrunden (alle 2 s, Überzahl je Verteidiger, Verteidiger ×1,2, abgeriegelt
  ×1,6). Ist der Abschnitt frei, gehört er den Angreifern; weiter in die Richtung mit mehr Verteidigern, bis keiner
  mehr im Graben ist - dann besetzen die Angreifer.
- **Abriegeln** (`MilSim.Command.TrenchBlock`): Soldaten auf Grabenplätzen geben ihren Abschnitt auf und halten den
  nächsten eigenen weg vom Angriff (nicht im aufgegebenen); der gilt als abgeriegelt. KI-Verteidiger riegeln selbst
  ab, wenn sie halb so viele sind wie die Angreifer vorn.
- **Test** `MilSim.Game.Integration.TrenchAssault` (roter Graben, vier Verteidiger, acht blaue Angreifer: Einbruch,
  Handgranaten, zwei Abschnitte genommen, kein Roter mehr im Graben, Blau besetzt; Abriegeln in den Nachbarabschnitt).
- **Grenzen:** Besitz der Abschnitte, Grabenplätze und laufende Grabenkämpfe werden nicht gespeichert; die KI greift
  Gräben nicht von sich aus mit dem Grabenkampf an (nur über Graben besetzen bzw. Räumen); der Kampf ist abstrakt
  (keine Bewegung Mann gegen Mann im Graben).

**Spieltest nach GK (2026-11-14), Korrekturen:**

| Befund | Ursache | Korrektur |
|---|---|---|
| Richtung des Grabens gelegentlich falsch, Unterstände falsch herum | Die Front einer Linie kam aus dem ersten **geraden** Abschnitt; frei gezeichnete Gräben haben keinen - die Front blieb dann immer links der Zeichnung (Protokoll: jede Linie „Front +1") | Front aus dem ersten Stück, das kein Ende/Verbindungsstück ist (auch Eckstücke); Test `TrenchFrontTunnel` (beide Zeichenrichtungen, Bauende vorn und hinten) |
| Kampfstand hat eine Tür ins Erdreich (blau) | Einbau „hinein": der Graben führt durch die Seitenwände, die Tür hinten führte ins Leere, die Grabmaske machte das Gelände dahinter unsichtbar | Einbau-Varianten „hinein" (`_InShallow/_InDeep`, alle Bauwerke): Tür bzw. Eingang mit Wand geschlossen, Stufen entfernt (84 Modelle neu) |
| Tunnel funktionieren nicht | Ein Klick setzte ein einzelnes Tunnelstück ohne Enden; bei zwei nahen Gräben rasteten beide Enden an derselben Linie ein; Ziele nur bis 4,5/6 m | Tunnel nur als Zug (Hinweis beim Klick); Einrasten am **nächsten** Ziel (Graben bis 6 m von der Grubenwand, Bauwerk bis 8 m vom Grundriss), das zweite Ende **schließt das Ziel des ersten aus**; Planen, Bauen und Anmelden nutzen dieselben Ziele; Test `TrenchFrontTunnel` (Tunnel zwischen zwei Gräben 6 m auseinander) |
| Depot hat viel zu wenig Beton | `EditorDepotStock` 300 Einheiten (Betonbunker braucht 40) | 3000 Einheiten (PLATZHALTER); der Pionier-Lkw trägt weiter 15 (2500 kg Zuladung) |

**Spieltest danach (2026-11-14), weitere Korrekturen:**

| Befund | Ursache | Korrektur |
|---|---|---|
| Farbfehler (eingebaute Kampfstände weiß) | Beim erneuten Einlesen blieb bei 88 Bauwerksmodellen „Eckpunktfarben ignorieren" stehen - mit neuer Geometrie kamen sie ohne Farbe an | `import_structure_models.py` legt solche Modelle neu an (Ausnahme `SM_Structure_TankTrap`, steht in `L_Land_Test`) |
| Übergang Bunker - Graben | „dahinter zur Front" mit geknicktem Verbindungsgraben passt bei großen Bauwerken nicht | nur noch für Kampfstände (Grundriss bis 2 x 2 m halbe Ausdehnung); Bunker dahinter wieder mit Eingang zum Graben |
| Übergang Tunnel - Graben | Das Tunnelende lag auf der Grabenachse - das erste Stück lag im Graben | Gang beginnt an der Grabenwand (Grube + 30 cm); das Mundloch zum Hineingehen bleibt im Graben |
| Fahrzeuge kreisen um ein unerreichbares Ziel | mit Mindesttempo 1 m/s und Wenderadius erreicht ein Rad-Fahrzeug ein Ziel im eigenen Wendekreis nie | `FMilVehicleMotion::ClosestToGoal/StallSeconds`: nahe am Ziel (3 Wenderadien, mind. 15 m) und 4 s ohne Annäherung in Fahrt - anhalten, angekommen; Test `MilSim.Core.Vehicle.NoCircling` |
| Platte über den Fahrzeugen | Platzhalter des Fraktionszeichens auf Turmdrehpunkt- bzw. Dachhöhe | ersetzt durch ein Decal von oben aufs Heck (`M_MilFactionMarker`, `create_vehicle_marker.py`): Quadrat in Fraktionsfarbe mit dunklem Rand, liegt auf der Oberfläche |

**Abrundung GK (2026-11-14):**

- **Speichern und Laden:** Grabenplätze (Art, Deckung, Front umgekehrt, angekommen), laufende Grabenkämpfe
  (`FMilSavedTrenchPost`, `FMilSavedTrenchAssault` im Spielstand) und der Besitz der Abschnitte (beim ersten Stück
  der Linie). Beim Laden bekommen die Linien neue Nummern - `RestoredLineIndex` übersetzt. Dabei gefunden: frei
  gezeichnete Linien (nur Eck- und Endstücke) wurden beim Laden **gar nicht** wieder angemeldet; jetzt wird die
  Grabenart über das Eckstück gefunden.
- **KI nutzt Gräben** (`UMilOrgAISubsystem`): Verbände, die halten bzw. im Gefecht stehen (Hold, Engage, Delay,
  Observe, Suppress), zu Fuß sind und noch keinen Grabenplatz haben, besetzen einen eigenen Graben mit freien
  Plätzen im Umkreis (`TrenchOccupyRange` 100 m); angreifende Verbände stürmen einen vom Gegner besetzten Graben am
  Ziel (`TrenchAssaultRange` 80 m, `FindEnemyTrenchNear`). Abriegeln tat die KI schon (GK-M3). Pausen 30 bzw. 60 s.
- **Fahrzeugabzeichen** auf der Oberfläche (siehe oben).
- **Test** `MilSim.Game.Integration.TrenchSaveAI` (Speichern/Laden mit Deckung und umgekehrter Front, Besitz;
  roter Feuertrupp ohne Kontakt besetzt den Graben neben sich).
- **Grenzen:** Gebäudebesetzer werden weiterhin nicht gespeichert (älter, nicht Teil von GK); das Stürmen durch die
  KI ist nur über die Abfrage abgedeckt, nicht durch einen eigenen Test.

**Abzweige (Benutzer 2026-12-01: „bei den Gräben will ich Abzweigungen machen können“):**

- **Bedienung:** Einen Graben wie bisher zeichnen und dabei am vorhandenen Graben beginnen bzw. enden (höchstens 3 m
  neben dessen Achse, `BranchSnapCm`). Der Hinweis am Mauszeiger nennt „Abzweig vom vorhandenen Graben“, „mündet als
  Abzweig in den Graben“ oder „Verbindungsgraben: Abzweig an beiden Enden“.
- **Was geschieht** (`UMilEngineeringSubsystem::SnapTrenchBranch`, in `PlanStructureLine` und `RegisterTrenchLine`):
  - Das Ende rastet an der Wand des vorhandenen Grabens ein, auf der Seite, zu der die Zeichnung führt.
  - Dort gibt es keine Stirnwand, und die Linie wird an diesem Ende nicht verlängert.
  - Der vorhandene Graben bekommt an der Stelle eine Öffnung in Brust- bzw. Rückenwehr. Die Öffnungen stehen als
    `FLine::Branches` in der Grabenlinie, die Stücke dort werden neu gezeichnet (`RefreshTrenchSlice`).
  - Die ersten Stücke am Abzweig dürfen den vorhandenen Graben überlappen.
  - Die Grube geht durch: Gleich hinter der Wand liegt die Sohle auf Grabentiefe.
- **Grenzen:**
  - Am Ende eines Grabens gibt es keinen Abzweig, weil dort die Stirnwand steht. Wer dort weiterzeichnet, legt wie
    bisher einen eigenen Graben an.
  - Eine Zeichnung, die nur am Graben entlang führt (weniger als 1 m quer weg), ist kein Abzweig.
  - Beim Laden werden die Abzweige aus der gespeicherten Zeichnung neu bestimmt. Dafür muss der Hauptgraben vor dem
    Abzweig angemeldet werden, was der Reihenfolge des Bauens entspricht.
  - Besetzen und Grabenkampf arbeiten weiter je Linie: Ein Trupp im Abzweig besetzt den Abzweig, nicht den
    Hauptgraben.
- **Test:** `MilSim.Game.Integration.TrenchBranch`. Er setzt einen Schützen, weil das Navmesh der Talkarte nur um
  Einheiten entsteht. Geprüft werden alle Stücke gültig, eine Stirnwand, Anfang an der Wand, Öffnung an der Stelle
  und auf der richtigen Seite, Sohle hinter der Wand, sowie ein Verbindungsgraben mit Öffnungen in beiden Gräben.
  Danach Speichern und Laden (`CaptureState`/`RestoreState`): Alle vier Linien liegen wieder an derselben Stelle,
  jede hat dieselben Öffnungen an Stelle und Seite, der Abzweig ist am Anfang nicht verlängert, und die Sohle hinter
  der Wand liegt weiter auf Grabentiefe.
- **Sichttest:** `docs/SIGHT_TEST_2026-12.md` A11.
