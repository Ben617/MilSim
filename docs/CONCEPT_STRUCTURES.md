# CONCEPT_STRUCTURES.md – Kapitel H: Strukturen (Gebäude, Ortschaften, Häuserkampf)

Stand: 2026-10-19. **Abgeschlossen** (H-M1 … H-M7, Tag `structures`, Ergebnis §14). **Freigegeben** (Benutzer 2026-10-19: „mache … alle von H“) mit den Vorschlägen zu §13: Stufe 1 (Plätze je Geschoss), Brand später, vier Schadensstufen, feste Brücken in H (Brückenleger in A), Wald als Struktur, Übungskarte „Ortschaft“. Grundlage: `docs/CONCEPT_FORCES.md` §11 (Kapitel H) und §13 Frage 3 (Innenräume ja/nein).

## 1. Ausgangslage

- **Bauwerksmodell** (Pionierkapitel, `UMilStructureDefinition`): Grundriss (`HalfExtent`), Höhe, **Plätze** (`Slots` mit Versatz und Blickrichtung), Schutz je Waffenart, Tarnung, Lebenspunkte, Schaden je Waffenart, **Einsturz** mit Schaden an der Besatzung, Bauzeit/Material, Navmesh-Sperrwirkung.
- **Gebäude** (`MilSim.Structure.Building`): ein Platzhalterquader mit Plätzen außen, ohne Innenräume, ohne Geschosse; Soldaten „im Gebäude“ = auf einem Platz mit Schutz.
- Sicht über WorldStatic-Strahlen (Gebäude verdecken vollständig), Navigation über ein Navmesh (eine Ebene).
- Keine Ortschaften als Bausteine, keine Straßenwirkung, keine Brücken auf der Karte (Brückenlegepanzer kommt in Kapitel A).

## 2. Ziel

Ortschaften als **taktisch bedeutsames Gelände**: Gebäude geben Schutz und Sicht, lassen sich besetzen, räumen und zerstören; Straßen, Brücken und Engstellen prägen die Bewegung von Fahrzeugen. Die Strukturen sind **Daten** (Katalog), Karten werden aus **Bausteinen** zusammengesetzt.

## 3. Strukturkatalog

### 3.1 Gebäude

| Typ | Grundriss | Geschosse | Plätze (Richtwert) | Schutz | Besonderheit |
|---|---|---|---|---|---|
| Einfamilienhaus | 10×8 m | 1–2 | 6–10 | mittel (Ziegel) | häufigster Baustein |
| Reihenhaus (Abschnitt) | 6×10 m | 2–3 | 6–9 | mittel | aneinandergereiht, Durchbruch zum Nachbarn |
| Mehrfamilienhaus | 20×12 m | 3–5 | 20–40 | hoch (Beton) | Dachplätze, gute Übersicht |
| Hochhaus | 25×25 m | 8–12 | 40+ | hoch | Beobachtungsposten, Scharfschützen; Einsturz gefährlich |
| Lagerhalle | 40×20 m | 1 | 8–12 | gering (Blech) | großer Innenraum, Fahrzeuge können hinein (Deckung) |
| Bauernhof / Scheune | 15×10 m + 20×12 m | 1–2 | 8–12 | mittel / gering | brennbar (Scheune) |
| Kirche | 30×15 m + Turm | 1 + Turm | 10 + 2 im Turm | hoch | Turm = Beobachtungsposten, weithin sichtbar |
| Industrieanlage | 60×40 m | 1–2 | 20+ | mittel | Schornstein, Tanks (explodieren) |
| Tankstelle | 15×10 m | 1 | 4 | gering | Kraftstoff (Depot-Gut, erbeutbar), explodiert bei Zerstörung |
| Bunker/Gefechtsstand (ortsfest) | 10×10 m | 1 | 6 | sehr hoch | vorhanden als Bauwerk, auch vorgefertigt |

### 3.2 Gelände- und Verkehrsstrukturen

| Typ | Wirkung |
|---|---|
| Straße (Asphalt), Weg (Schotter), Feldweg | Untergrundfaktor (vorhanden: Untergrund-Subsystem) – schneller auf Straße; Marschkolonnen bevorzugen Straßen |
| Brücke (Straße, Fußgänger, Eisenbahn) | Navmesh-Verbindung über Gewässer, **Traglast** (Gewichtsklasse), **sprengbar** (Pioniere), Engstelle |
| Mauer (niedrig / hoch) | niedrig: Deckung, überwindbar für Soldaten; hoch: Sperre, Durchbruch durch Sprengung/Panzer |
| Zaun, Hecke | Zaun: Sichtdurchlässig, Sperre für Soldaten (überwinden langsam), Panzer walzen nieder; Hecke: Sichtsperre, keine Deckung |
| Waldstück, Baumreihe | Sicht- und Tarnwirkung (Erkennung verringert), Fahrzeuge langsamer, schwere Fahrzeuge nur auf Schneisen |
| Bahndamm, Graben (Gelände) | Deckung, Hindernis für Radfahrzeuge |
| Strommast, Funkturm | Hindernis für Hubschrauber (Kapitel C), Funkrelais (Kapitel G) |

## 4. Innenräume und Geschosse (Entscheidung offen, §10 Nr. 1)

Zwei Ausbaustufen:

**Stufe 1 – Plätze je Geschoss (Vorschlag für den Start):**
- Ein Gebäude hat **Geschosse** mit Plätzen an **Fenstern**, **Türen** und auf dem **Dach**; jeder Platz hat Höhe (Geschoss × 3 m), Blickrichtung und Schussfeld (Kegel).
- Soldaten „betreten“ das Gebäude über eine Tür (Navmesh-Punkt außen) und werden **logisch** auf Plätze gesetzt (kein Laufen im Innern); Wechsel zwischen Plätzen kostet Zeit (Treppe 5 s je Geschoss).
- Sicht und Schuss gehen vom Platz durch die Öffnung (Strahl von der Fensterposition), Schutz nach Wandmaterial; Gegner sieht nur, wer an einem Fenster ist.
- Innen geschützte **Ruheplätze** (nicht am Fenster): unsichtbar, nicht beschießbar außer durch Steilfeuer/Einsturz/Panzerfaust in die Wand.
- Vorteil: geringer Aufwand, gute Leistung, kein mehrstöckiges Navmesh.

**Stufe 2 – begehbare Innenräume (später):**
- Räume als Graph (Raum – Tür – Raum, Treppen zwischen Geschossen), Soldaten bewegen sich im Graphen (nicht im Navmesh), Nahkampf und Handgranaten je Raum.
- Echte mehrstöckige Navigation nur, wenn Darstellungsmodelle vorhanden sind (Phase 8).

## 5. Häuserkampf

- **Gebäude besetzen:** Befehl am Gebäude, Verband verteilt sich auf die Plätze nach Feindrichtung (Fenster zur Feindseite zuerst, MG an Ecken mit großem Schussfeld, Rest auf Ruheplätze).
- **Gebäude räumen:** Angreifer am Eingang, Raum für Raum bzw. (Stufe 1) Geschoss für Geschoss: je Geschoss ein **Nahkampf** (vorhandenes Nahkampfsystem) zwischen Angreifern am Eingang und Verteidigern im Geschoss; Handgranaten vorab senken die Verteidigerstärke.
- **Durchbruch:** Sprengladung (Pioniere) in eine Wand → neuer Eingang; Panzer/Panzerfaust schießt eine Öffnung.
- **Gebäude verlassen:** Ausweichen durch die feindabgewandte Tür.
- **KI:** Verteidiger nutzen Gebäude in ihrem Abschnitt automatisch (Verteidigen-Auftrag), Angreifer räumen Gebäude auf dem Angriffsweg, Unterstützung durch Fahrzeuge (Feuer auf Fenster).

## 6. Zerstörung

- **Schadensstufen** je Gebäude: intakt → **beschädigt** (Fensterplätze teils unbrauchbar, Schutz −25 %) → **teilweise eingestürzt** (oberste Geschosse weg, Plätze dort entfallen, Verluste) → **Trümmer** (keine Geschosse, Trümmerhaufen als Deckung für Soldaten und Sperre für Radfahrzeuge im Navmesh).
- Geschossweiser Schaden: Steilfeuer trifft das Dach/oberste Geschoss, Direktfeuer das getroffene Geschoss.
- **Brand** (später, optional): Scheune/Tankstelle/Industrie entzünden sich, Rauch (aus Z-M2) als Sichtsperre, Besatzung muss raus.
- Einsturzschaden an der Besatzung wie heute (`CollapseDamageFraction`), je Geschoss.

## 7. Ortschaften als Bausteine

- **Baustein-Daten:** Straßenzug (4–8 Häuser mit Straße), Kreuzung, Dorfkern (Kirche + Platz), Gehöft, Industriegebiet, Brückenstelle – als Daten-Asset mit relativen Positionen der Strukturen.
- Python-Skript setzt Bausteine auf Karten (wie heute die Übungskarten), **Szenario-Editor** (Phase 7) nutzt dieselben Bausteine.
- Platzhalter: Quader je Geschoss mit Fenster-Markierungen, Dachkante; echte Modelle in Phase 8 (Bausteine bleiben, Modelle tauschen).

## 8. Wirkung auf Fahrzeuge und Bewegung

- Straßen: Untergrundfaktor (schneller), Wegfindung bevorzugt Straßen bei Märschen (Kosten im Navmesh über Flächenarten).
- Enge Gassen: Navmesh-Fläche „schmal“ für große Fahrzeuge gesperrt (wie `UMilNavArea_VehicleBlocked`).
- Brücken: Traglast je Brücke, schwere Fahrzeuge planen um, gesprengte Brücke trennt die Navmesh-Verbindung.
- Fahrzeuge in Ortschaften: Erkennung auf kurze Entfernung, Panzerfaust-Gefahr aus Gebäuden (KI-Bewertung).

## 9. Datenmodell

- `UMilStructureDefinition` erweitern: `Floors` (Liste: Höhe, Plätze, Wandmaterial-Schutz), `Entrances` (Positionen), `DamageStages` (Schwellen, entfallende Geschosse, Trümmer-Navwirkung), `bFlammable`, `ExplosionOnDestroy` (Tankstelle), `LoadClass` (Brücke).
- Plätze erhalten `Floor`, `Kind` (Window/Door/Roof/Interior), `FieldOfFire` (Kegel).
- Neue Strukturtags: `MilSim.Structure.House`, `.Rowhouse`, `.Apartment`, `.Highrise`, `.Warehouse`, `.Farm`, `.Barn`, `.Church`, `.Industry`, `.FuelStation`, `.Bridge`, `.Wall`, `.Fence`, `.Hedge`, `.Woods`.
- `UMilSettlementBlock` (Baustein): Liste von Struktur-Typ + relativer Transform + Straßenstücke.

## 10. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| H-M1 Gebäudekatalog und Geschosse | Datenmodell Geschosse/Plätze/Eingänge, Katalog der Gebäudetypen, Platzhalter je Geschoss | Test: Definitionen; Sichttest |
| H-M2 Besetzen und Sicht aus Gebäuden | Befehl „Gebäude besetzen“, Platzverteilung nach Feindrichtung, Sicht/Schuss vom Fenster, Ruheplätze | PIE: Gruppe besetzt Haus, beschießt Gegner aus Fenstern |
| H-M3 Räumen und Durchbruch | Gebäude räumen geschossweise (Nahkampf, Handgranaten), Durchbruch per Sprengung/Panzerfaust | PIE: Angreifer räumen ein zweistöckiges Haus |
| H-M4 Schadensstufen und Trümmer | Schadensstufen, geschossweiser Schaden, Trümmer als Deckung/Sperre, Tankstelle explodiert | PIE: Haus stürzt teilweise ein, Trümmer sperren Straße |
| H-M5 Verkehr und Gelände | Straßen/Wege (Untergrund), Brücken mit Traglast und Sprengung, Mauern, Zäune, Hecken, Wald | PIE: schwerer Panzer meidet schwache Brücke; Brücke gesprengt |
| H-M6 Ortschaftsbausteine | Bausteine, Skript zum Setzen, Übungskarte „Ortschaft“ | Sichttest der Karte |
| H-M7 Abschluss | KI im Ortskampf (Verteidiger besetzen, Angreifer räumen), Lastfall **Urban**, Doku | Tag `structures` |

## 11. Leistung

- Plätze statt Innen-Navigation (Stufe 1) – keine zusätzliche Wegfindung.
- Sicht aus Fenstern: ein Strahl je Platz und Ziel wie heute; Gebäude im Raster, Besetzung gestaffelt.
- Viele Strukturen auf der Karte: Bauwerke im Raumraster (vorhanden), statische Strukturen ohne Takt.
- Budget-Vorschlag: Lastfall **Urban** ≤ 8 / ≤ 12 ms.

## 12. Abhängigkeiten

- Brücken überschneiden sich mit Kapitel A (Brückenlegepanzer, A-M7): gemeinsames Bauwerk „Brücke“ – wer zuerst kommt, legt es an.
- Rauch (Z-M2) für Brände; Nahkampf (vorhanden) für das Räumen; Aufträge (Kapitel D) nutzen „Besetzen/Räumen“ bei Verteidigen/Angreifen.
- Szenario-Editor (Phase 7) nutzt die Bausteine.

## 13. Offene Entscheidungen

1. **Innenräume:** Start mit **Stufe 1** (Plätze je Geschoss, kein Laufen im Innern) – ja? Stufe 2 später/Phase 8?
2. **Brand** aufnehmen (H-M4) oder später?
3. **Zerstörung:** vier Schadensstufen wie vorgeschlagen oder nur intakt/Trümmer?
4. **Brücken:** feste Kartenbrücken in H, Brückenlegepanzer in A – so aufteilen?
5. **Wald als Struktur** (Fläche mit Tarnwirkung) in H oder als Teil des Untergrunds (Untergrund-Subsystem)?
6. **Übungskarte „Ortschaft“** neu (Dorf mit ~30 Gebäuden, Fluss, Brücke) – ja?

## 14. Ergebnis (Abschluss H-M7, 2026-10-19)

| Meilenstein | Umgesetzt |
|---|---|
| H-M1 Gebäudekatalog und Geschosse | `EMilSlotKind` (Open/Window/Door/Roof/Interior), `FMilStructureSlot::Floor`, `UMilStructureDefinition::Floors/FloorHeight/bSolid/Entrances`, Wände als WorldStatic-Kollision (Sicht, Schüsse) und Navmesh-Loch, Fenstermarken; zehn Gebäude (`DA_Building_*`); Fensterplätze 40 cm vor der Wand |
| H-M2 Besetzen | Befehl „Gebäude besetzen“: Plätze nach Feindrichtung (vom Schwerpunkt weg), MG/Panzerabwehr an die besten Fenster, dann innen, dann Rückseite; Eintritt am Eingang (bzw. angehalten nahe dem Gebäude), Platz mit Geschosshöhe, aus Bewegung/Formation genommen, Innenplätze verdeckt; Bewegungsaufträge holen heraus |
| H-M3 Räumen und Durchbruch | Befehl „Gebäude räumen“: geschossweise Handgranaten und Nahkampf (`ResolveCloseCombat`, Verteidiger ×1,5), danach besetzen; Sprengung/Panzerfaust an der Wand = neuer Eingang, Verteidiger unten niedergehalten |
| H-M4 Schadensstufen | beschädigt (jedes dritte Fenster verschüttet), teilweise eingestürzt (obere Hälfte der Geschosse fällt, Besatzung verletzt/hinaus), Trümmer (Sicht frei, Deckung, Fahrzeuge gesperrt, Infanterie passiert); Tankstelle explodiert (20 m) |
| H-M5 Verkehr und Gelände | niedrige/hohe Mauer, Zaun (Panzer walzen), Hecke (nur Sichtsperre), Wald (Tarnung 0,5, Radfahrzeuge 0,4/Kette 0,7), Straßen- (30 t) und Fußgängerbrücke (0,5 t), Fahrzeuggewichte; Tarnfaktor der Bauwerke wirkt jetzt in Zielsuche, Stationen und Wahrnehmung |
| H-M6 Ortschaftsbausteine | `UMilSettlementBlock` (Bauwerke + Straßen), `SpawnSettlementBlock`; sechs Bausteine; Übungskarte `L_Settlement_Test` (rund 30 Gebäude, Fluss, zwei Brücken) |
| H-M7 Abschluss | Ortskampf-KI (Halten → Gebäude besetzen, Angriff/Gefecht → besetztes Gebäude räumen), Lastfall **Urban**, Doku |

**Messung (5 040 Soldaten, Mittel / p99 in ms):** Urban **3,35 / 4,65** (Ziel ≤ 8 / ≤ 12); alle 13 Lastfälle bestanden: Idle 2,30, Move 2,85, Fight 5,32 / 8,71, Order 3,45, Far 1,96, Assault 3,66 / 5,60, Mech 7,58 / 10,86, Tactics 4,15 / 8,39, Combined 5,46 / 11,53, Supply 5,93 / 10,25, Fortified 3,18 / 4,48, Armor 6,99 / 10,52.

**Bekannte Einschränkungen:** Stufe 1 – Soldaten werden am Eingang logisch auf ihre Plätze gesetzt (kein Laufen im Gebäude, Sprung sichtbar); Räumen ist abstrakt (Geschoss als Einheit, Angreifer bleiben am Eingang); Brand nicht umgesetzt; der Pfadplaner bevorzugt Straßen nicht; schwere Fahrzeuge halten vor zu schwachen Brücken, statt umzuplanen; Wasser ist nur Untergrund (Soldaten können durch Flüsse gehen, wie bisher); Ortskampf-KI-Räumen im Test nicht eigens belegt (die Besatzung fiel vorher durch Feuer); Idle-Lastfall misst ohne Pionier-KI (`MilSim.AI.Engineering 0`).

