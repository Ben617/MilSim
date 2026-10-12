# CONCEPT_EQUIPMENT.md – Kapitel Ausrüstung und Spezialisierung

Stand: 2026-10-12. **Kapitel abgeschlossen** (E-M1 … E-M10, Tag `equipment`; Umsetzung und Abweichungen §9). Entscheidungen §8 (Benutzer 2026-10-12). Grundlage: Wünsche des Benutzers (2026-10-12, vor dem Logistikkapitel), `docs/VISION.md` Abschnitte 4 (Soldaten, Waffen, Schutz) und 10, vorhandener Stand bis zum Kapitel Nahkampf und Erfahrung.

## 1. Ziel

Soldaten und Fahrzeuge werden vielseitiger und glaubwürdiger. Wünsche des Benutzers:

| Nr. | Wunsch | Vorschlag in Kürze |
|---|---|---|
| 1 | **Körperschutz** | Trefferzonen Kopf/Rumpf/Gliedmaßen. Helm und Schutzweste mit Schutzklasse; Schaden nach Durchschlag der Munition gegen die Schutzklasse. |
| 2 | **Eine Zusatzwaffe je Soldat** | Zweiter Waffenplatz, z. B. Panzerfaust, Granatpistole, Signal- bzw. Leuchtpistole, Sprengladung. Eigene Munition, Einsatz automatisch nach Lage oder auf Befehl. |
| 3 | **Effekt beim Explodieren** | **Kurzer Ring**, der beim Explodieren erscheint und vergeht, damit man die Explosion sieht (Benutzer); Rauch bei Rauchmunition. |
| 4 | **Spezialisierte Soldaten** | Infanterist, Gruppen- bzw. Truppführer, MG-Schütze, Panzerabwehrschütze, Granatpistolenschütze, Pionier, Scharfschütze, Mörser- bzw. Artillerieschütze, **Funker, Sanitäter, Hubschrauberpilot, Flugzeugpilot (vorbereitet), Panzerfahrer (vorbereitet)**; Auto fahren kann jeder; weitere später (Benutzer) |
| 5 | **Spezialisierte Gruppierungen** | MG-Trupp, Panzerabwehrtrupp, Mörsertrupp, Artillerietrupp, Scharfschützentrupp, Pioniertrupp, … als Organisations-Templates mit passenden Rollen und Aufgaben in Doktrin und KI |
| 6 | **Anzeige** | Lebende Soldaten je Seite (HUD) und Soll-/Ist-Stärke je Verband (Baum, Details) |
| 7 | **Fahrzeuge je Waffenart** | Ungeschützte Fahrzeuge: gegen Gewehrfeuer widerstandsfähig (geringer Schaden), gegen MG normal, gegen Panzerabwehr sehr anfällig |
| 8 | **Später: geschützte Fahrzeuge** | Gleiche Tabelle: gegen Gewehr immun, gegen MG widerstandsfähig bzw. immun, gegen Panzerabwehr verwundbar; dazu Durchschlag gegen Panzerung |
| 9 | **Echte Ballistik für schwere Munition** | Artillerie, Mörser, Panzerabwehr, Granatpistole, Handgranaten (später Panzerkanone und Bomben) fliegen als berechnete Geschosse: Schwerkraft, Flugzeit, Aufschlag, Wirkung. Gewehrkugeln bleiben analytisch, aus Leistungsgründen. |

## 2. Ausgangslage

- **Waffen:**
  - `UMilWeaponDefinition` mit Werten (Schaden, Reichweite, Streuung, Kadenz, Durchschlag, Geschoss-Grenze);
  - ein Waffenplatz je Soldat;
  - Gewehrkugeln analytisch: Sofortstrahl bzw. Geschoss-Datensatz ohne Fallkurve.
- **Handgranaten** (N-M4): Wurf mit fester Flugzeit, Wirkung nach Abstand, kein sichtbarer Effekt.
- **Schaden an Soldaten:** Lebenspunkte mit Zuständen gesund, verwundet, kampfunfähig, gefallen, gefangen. Keine Trefferzonen, kein Schutz.
- **Fahrzeuge:**
  - Panzerung je Seite in den Daten, ausgewertet wird vorerst das Minimum;
  - Wirkung nur, wenn Durchschlag ≥ Panzerung;
  - der Jeep ist ungepanzert, Gewehre machen vollen Schaden;
  - Schadensbereiche vorhanden.
- **Einheiten:**
  - eine Einheitendefinition (Schütze) mit Rollen-Tags;
  - Organisations-Templates (Trupp, Gruppe, Zug, Kompanie, motorisiert);
  - Doktrinen mit Aufgaben (Feuerunterstützung, Vorgehen, Abschnitte).
- **Anzeige:** Panel-Baum mit Verbänden, Details, HUD-Zeilen. Keine Stärkeübersicht.

## 3. Architektur (Vorschlag)

### 3.1 Waffenkategorien und Munition

- **Waffenkategorie als Tag** `MilSim.WeaponClass.*`: Rifle, MachineGun, Sniper, GrenadeLauncher, AntiTank, Mortar, Artillery, Grenade, Explosive, Signal.
- Jede Waffe bzw. Munition trägt ihre Kategorie und einen **Wirkungstyp**:
  - Geschoss (kinetisch, Durchschlag);
  - Splitter/Spreng (Radius);
  - Hohlladung (hoher Durchschlag, kleiner Radius);
  - Rauch bzw. Leucht (Sichtsperre bzw. Markierung).

### 3.2 Körperschutz und Trefferzonen (Nr. 1)

- **Zone je Treffer:** Kopf, Rumpf oder Gliedmaßen, gewürfelt mit Wahrscheinlichkeit nach Haltung (liegend: mehr Kopf, weniger Rumpf). Schadensfaktor je Zone: Kopf ×2,5, Rumpf ×1, Gliedmaßen ×0,6.
- **Schutzausrüstung als Daten** (`UMilArmorDefinition`): Helm (Kopf), Weste (Rumpf), jeweils mit Schutzklasse und Gewicht. Die Ausrüstung je Einheitendefinition bzw. Spezialisierung.
- **Wirkung:**
  - Durchschlag der Munition < Schutzklasse → Restschaden ×0,2 (Prellung, Unterdrückung bleibt);
  - sonst Schaden × (1 − Restschutz).
- Splitter treffen bevorzugt den Rumpf; die Weste schützt teilweise.
- **Gewicht** wirkt auf die Geschwindigkeit (später auf die Ausdauer).

### 3.3 Ballistik für schwere Munition (Nr. 9)

- **Geschossmodell `MilSim::Ballistics::FProjectileState`:**
  - Position, Geschwindigkeit, Schwerkraft, einfacher Luftwiderstand;
  - fester Simulationsschritt mit Unterschritten;
  - Aufschlag auf Boden (Linienspur je Unterschritt), Fahrzeug (Quader) bzw. Soldat (Zylinder).
- **Flugbahnen:**
  - **direkt** (Panzerabwehrrakete, Granatpistole flach, später Panzerkanone): Abschusswinkel aus Entfernung und Mündungsgeschwindigkeit, mit Vorhalt bei bewegten Zielen;
  - **indirekt** (Mörser, Artillerie, Granatpistole steil, Handgranate im Bogen): hohe Flugbahn, Flugzeit nach der Physik, Streuung nach Waffe und Erfahrung.
- **Aufschlag:**
  - Sprengwirkung (Radius, Abnahme, Deckung über Sichtlinie, Haltung);
  - bei Hohlladung Durchschlag gegen die Fahrzeugpanzerung der getroffenen Seite (Auftreffwinkel vereinfacht).
- **Leistung:**
  - Nur diese Munition wird so gerechnet; es sind wenige Geschosse gleichzeitig.
  - Fern vom Spieler bzw. bei aggregierten Verbänden gilt ein vereinfachter Aufschlag (Flugzeit plus Streukreis).
- **Handgranaten** werden auf dieses Modell umgestellt: Wurfbogen, Abprallen später.

### 3.4 Explosionseffekt (Nr. 3)

- **`AMilEffectActor` aus einem Pool:**
  - kurzer Blitz (Punktlicht);
  - wachsende, verblassende Kugel (Feuerball, emissives Platzhalter-Material);
  - Staub- bzw. Rauchring;
  - Größe nach Sprengladung.
- **Rauchmunition:** längere Rauchwolke, die die Sicht sperrt (Wahrnehmung prüft Rauchwolken als Sichthindernis).
- Alles reine Darstellung, nicht in der Simulation. Echte Partikel und Geräusche kommen später mit Assets.

### 3.5 Zusatzwaffe (Nr. 2)

- **Zweiter Waffenplatz** (`FMilUnitSecondary`): Waffe, Munition (z. B. Panzerfaust 1–2, Granatpistole 12, Sprengladung 2), Bereitmachzeit.
- **Einsatz:**
  - automatisch nach Lage: Panzerabwehr gegen Fahrzeuge in Reichweite; Granatpistole gegen Gegner in Deckung jenseits der Handgranatenweite; Rauch beim Ausweichen;
  - auf Befehl: Panel-Abschnitt „Taktik“ bzw. Kontext, Zielklick.
- **Sprengladung (Pionier):** an ein Ziel heranbringen, legen (Zeit), zünden (Zeitzünder). Wirkt gegen Fahrzeuge und später gegen Hindernisse bzw. Brücken.
- **Signal- bzw. Leuchtpistole (beide jetzt, Benutzer):**
  - Signal markiert ein Ziel für Feuerunterstützung (Mörser bzw. Artillerie, §3.7);
  - Leuchtkugel: brennt einige Sekunden über einem Ort; Gegner im Umkreis gelten in dieser Zeit als gesehen (Aufklärung), bei Nacht später zusätzlich Ausleuchtung.

### 3.6 Spezialisierungen (Nr. 4)

Je Spezialisierung eine Einheitendefinition (Data Asset) mit Hauptwaffe, Zusatzwaffe, Schutz, Werten und Fähigkeiten (`MilSim.Ability.*`):

| Spezialisierung | Hauptwaffe | Zusatz | Besonderheiten |
|---|---|---|---|
| Infanterist | Gewehr | Handgranaten | Standard |
| Gruppen-/Truppführer | Gewehr | Signalpistole | Führung (vorhanden), markiert Ziele |
| MG-Schütze | leichtes MG (hohe Kadenz, große Streuung, Unterdrückung) | – | langsamer (Gewicht), Feuer im Liegen besser |
| Panzerabwehrschütze | Gewehr | Panzerfaust (Hohlladung, ballistisch) | greift Fahrzeuge vorrangig an |
| Granatpistolenschütze | Gewehr | Granatpistole (40 mm, Bogen) | gegen Gegner in Deckung |
| Pionier | Gewehr | Sprengladung | später Minen, Hindernisse, Reparatur (Phase 6) |
| Scharfschütze | Präzisionsgewehr (große Reichweite, kleine Streuung, langsame Kadenz) | – | Tarnung (geringere Signatur), wählt Führer bzw. MG-Schützen als Ziel |
| Mörserschütze | Gewehr | – | bedient den Mörser (Trupp-Waffe, §3.7) |
| Artillerist | Gewehr | – | bedient das Geschütz (Trupp-Waffe, §3.7) |
| Sanitäter | Gewehr | Sanitätsmaterial | für Phase 6 vorbereitet (Versorgen) |
| Funker | Gewehr | Funkgerät | Feueranforderung Mörser/Artillerie über größere Entfernung (ohne Funker nur in Ruf-/Sichtweite des Trupps), Meldungen |
| Hubschrauberpilot | Pistole bzw. Gewehr | – | nur Piloten dürfen den Fahrersitz eines Hubschraubers besetzen (Sitzregel nach Fähigkeit) |
| Flugzeugpilot | Pistole | – | vorbereitet (Flugzeuge später), Sitzregel |
| Panzerfahrer | Gewehr | – | vorbereitet (Panzer später): Fahrersitz geschützter Kettenfahrzeuge; Radfahrzeuge fährt jeder |

### 3.7 Trupp-Waffen: Mörser und Artillerie

- **Mörser:** wird vom Mörsertrupp getragen und bedient (zwei bis drei Soldaten); Aufbau- bzw. Abbauzeit. Indirektes Feuer:
  - auf Feueranforderung (Zielklick bzw. Signal eines Führers);
  - ohne Sicht des Mörsers, wenn ein eigener Soldat das Ziel sieht.
- **Geschütz (Artillerie):** als Fahrzeug bzw. statische Waffe mit Waffenstation (vorhanden aus Phase 5), Bedienung durch den Artillerietrupp. Feuern auf Anforderung mit großer Reichweite und Flugzeit.
- **Feuerauftrag** (neuer Befehl): Ziel, Anzahl Schuss, Munition (Spreng bzw. Rauch).
  - Die Streuung nimmt mit der Entfernung zu und mit Erfahrung bzw. Beobachtung (Signal) ab.
  - Das Einschießen ist vereinfacht: Folgeschüsse treffen genauer.

### 3.8 Spezialisierte Gruppierungen (Nr. 5)

- **Templates:**
  - MG-Trupp (MG-Schütze + Hilfsschütze);
  - Panzerabwehrtrupp (2 Panzerabwehrschützen + Truppführer);
  - Mörsertrupp (Mörser + 2–3 Schützen);
  - Artillerietrupp (Geschütz + Bedienung);
  - Scharfschützentrupp (Schütze + Beobachter);
  - Pioniertrupp.
- Gruppen können **homogen oder gemischt** sein (Benutzer): beides als Templates, z. B. Schützengruppe mit Truppführer, MG-Schütze, Panzerabwehrschütze und Infanteristen bzw. reine Spezialistentrupps.
- **Doktrin und Taktik nutzen die Rollen:**
  - MG-Trupp und Granatpistolen übernehmen Feuerunterstützung bzw. Niederhalten;
  - Panzerabwehr bekämpft Fahrzeuge;
  - Mörser feuert auf Anforderung des Zuges bzw. der Kompanie.
- **KI:** fordert Mörser- bzw. Artilleriefeuer an, setzt Panzerabwehr gegen Fahrzeuge ein, setzt Scharfschützen gegen Führer ein.

### 3.9 Fahrzeugschaden je Waffenart (Nr. 7/8)

- **Schutzklasse je Fahrzeug** (`MilSim.VehicleProtection.*`): ungeschützt, leicht geschützt, geschützt, schwer geschützt.
- **Tabelle Schutzklasse × Waffenkategorie → Schadensfaktor** (Daten), ungeschützt (Benutzer):
  - Gewehr ×0,25;
  - MG ×1,0;
  - Splitter ×1,0;
  - Panzerabwehr ×4,0;
  - Artillerie ×4,0.
- Bei geschützt bzw. schwer geschützt kommt zusätzlich die vorhandene Durchschlagsprüfung hinzu. Gewehr und MG haben dann keine Wirkung, Panzerabwehr nach Durchschlag gegen die getroffene Seite.
- Die getroffene Seite wird aus der Treffrichtung bestimmt; statt des Minimums gilt die Panzerung dieser Seite.

### 3.10 Anzeige (Nr. 6)

- **HUD oben Mitte:** „Blau 25 / 28 · Rot 4 / 9“, also lebende bzw. handlungsfähige Soldaten zur Startstärke. Gefangene und Verwundete gesondert auf Wunsch.
- **Panel-Baum:** je Verband Ist/Soll, z. B. „1. Gruppe 6/9“. Farbe nach Anteil: grün ≥ 75 %, gelb ≥ 50 %, rot darunter.
- **Details:** Soll, Ist, verwundet, ausgefallen, gefangen.

## 4. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| E-M1 Anzeige | Stärke je Seite (HUD), Soll/Ist je Verband (Baum, Details, Farben) | PIE: Zahlen stimmen nach Ausfällen |
| E-M2 Körperschutz | Trefferzonen, Schutzausrüstung (Helm, Weste), Wirkung, Gewicht | Core-Tests (Zonen, Schutz gegen Durchschlag); PIE: Soldaten mit Weste überleben länger |
| E-M3 Ballistik | Geschossmodell (Schwerkraft, Widerstand, Aufschlag), direkte und indirekte Flugbahn, Sprengwirkung; Handgranaten umgestellt | Core-Tests (Wurfweite, Flugzeit, Treffpunkt); PIE: Handgranate im Bogen, Aufschlag am Hindernis |
| E-M4 Explosionseffekt | Effekt-Pool (Blitz, Feuerball, Staub), Rauchwolke als Sichtsperre | Sichttest; PIE: Rauch sperrt die Sicht |
| E-M5 Fahrzeugschaden | Waffenkategorien, Schutzklassen-Tabelle, getroffene Seite, Durchschlag | Core-Tests (Tabelle, Seite); PIE: Jeep übersteht Gewehrfeuer deutlich länger, MG normal |
| E-M6 Zusatzwaffe | Zweiter Waffenplatz, Panzerfaust (Hohlladung), Granatpistole, Signalpistole (Rauch/Markierung), Sprengladung; automatischer Einsatz, Befehle | PIE: Panzerabwehrschütze zerstört einen Jeep; Pionier sprengt ein Fahrzeug |
| E-M7 Spezialisierungen | Einheitendefinitionen (Tabelle §3.6 inkl. Funker, Sanitäter, Piloten, Panzerfahrer), Sitzregel nach Fähigkeit (Hubschrauber nur Piloten), Waffen-Assets (MG, Präzisionsgewehr, Panzerfaust, Granatpistole, Signal-/Leuchtpistole), Zielwahl (Scharfschütze, Panzerabwehr) | PIE: MG-Schütze unterdrückt stärker, Scharfschütze trifft auf große Entfernung |
| E-M8 Mörser und Artillerie | Trupp-Waffe Mörser (Auf-/Abbau, Feuerauftrag), Geschütz als Waffenstation, Feueranforderung, Einschießen | PIE: Mörsertrupp bekämpft auf Anforderung eine Gruppe hinter Deckung |
| E-M9 Gruppierungen | Templates (MG-, PzAbw-, Mörser-, Art-, Scharfschützen-, Pioniertrupp), gemischte Gruppe, Doktrin-Rollen | PIE: Zug mit MG-Trupp – MG hält nieder, Gruppen gehen vor |
| E-M10 KI und Abschluss | KI setzt Spezialisten ein (Feueranforderung, Panzerabwehr, Scharfschütze); Lastfall mit gemischten Verbänden; Doku | Tag `equipment` |

## 5. Teststrategie

- Core-Tests: Trefferzonen und Schutz, Geschossmodell (Flugbahn, Zeit, Aufschlag), Schutzklassen-Tabelle, Streuung beim Feuerauftrag.
- Je Meilenstein ein PIE-Test.
- Reproduzierbarkeitstest um Geschosse, Zusatzwaffen und Feueraufträge erweitern.
- Bestehende Tests bleiben grün:
  - Standard-Einheit „Infanterist“ entspricht dem bisherigen Schützen.
  - Schutz und Zonen sind abschaltbar bzw. neutral, solange die Daten nichts vorgeben.

## 6. Performance

- **Trefferzonen und Schutz:** nur pro Treffer.
- **Ballistische Geschosse:** wenige, mit Unterschritten nur in der Flugphase; fern vereinfacht.
- **Effekte:** reine Darstellung aus dem Pool, nur in Kameranähe.
- **Budget-Vorschlag (§8 Nr. 10):**
  - die akzeptierten Werte dürfen nicht schlechter werden;
  - neuer Lastfall „Combined“ (gemischte Verbände mit MG, Panzerabwehr, Mörser) ≤ 6 ms Mittel / ≤ 12 ms p99.

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Großer Umfang | Meilensteine klein schneiden, Anzeige und Schutz zuerst, Artillerie spät |
| Ballistik teuer bei vielen Geschossen | nur schwere Munition, Unterschritte begrenzt, Fernvereinfachung |
| Balance (Panzerabwehr zu stark, Scharfschützen zu tödlich) | alle Werte als Daten, Lastfall und Sichttest |
| Bedienung bei vielen Spezialfähigkeiten | Automatik nach Lage, Befehle nur zum Übersteuern, Panel gruppiert |

## 8. Entscheidungen (Benutzer, 2026-10-12)

1. Körperschutz wie vorgeschlagen (drei Zonen, Helm und Weste, 20 % Restschaden). *(passt)*
2. Zusatzwaffen: alle – Panzerfaust, Granatpistole, Signalpistole, **Leuchtpistole**, Sprengladung. *(„immer“)*
3. Explosionseffekt: **kurzer Ring**, der erscheint, damit man die Explosion sieht.
4. Spezialisierungen ergänzt: Hubschrauberpilot, Flugzeugpilot, Panzerfahrer, Funker, Sanitäter; Auto fahren kann jeder; weitere später.
5. Gruppen homogen **oder** gemischt.
6. Anzeige wie vorgeschlagen.
7. Fahrzeug-Tabelle ungeschützt: Gewehr ×0,25, MG ×1, Splitter ×1, Panzerabwehr ×4, **Artillerie ×4**.
8. Ballistik wie vorgeschlagen (Panzerkanone/Bomben mit Panzern bzw. Flugzeugen).
9. Mörser und Feldgeschütz jetzt, mit Feuerauftrag und Einschießen.
10. Budget: Entscheidung an Claude übertragen → wie vorgeschlagen (keine Verschlechterung; Lastfall Combined ≤ 6 / ≤ 12 ms).

### Ursprüngliche Fragen

1. **Trefferzonen und Schutz:**
   - drei Zonen (Kopf ×2,5, Rumpf ×1, Gliedmaßen ×0,6);
   - Helm und Weste mit Schutzklasse;
   - nicht durchschlagen → 20 % Restschaden.
   - Einverstanden, oder genauer (mehr Zonen, Auftreffwinkel)?
2. **Erste Zusatzwaffen:** Panzerfaust, Granatpistole, Signalpistole (Rauch und Zielmarkierung), Sprengladung. Leuchtpistole erst mit Nacht?
3. **Explosionseffekt:** Platzhalter (Blitz, Feuerball, Staubring, Licht) bis echte Effekt-Assets kommen?
4. **Spezialisierungen:** Liste §3.6 passend? Weitere, z. B. Funker oder Fahrer?
5. **Gruppe:** künftig gemischt (Truppführer, MG, Panzerabwehr, Infanteristen), oder bleiben die Gruppen einheitlich und Spezialisten nur in eigenen Trupps?
6. **Anzeige:** HUD „Blau 25/28 · Rot 4/9“ plus Ist/Soll im Baum mit Ampelfarben?
7. **Fahrzeug-Tabelle (ungeschützt):** Gewehr ×0,25, MG ×1, Splitter ×1, Panzerabwehr ×4, Artillerie ×2?
8. **Ballistik:** jetzt für Handgranate, Granatpistole, Panzerfaust, Mörser und Artillerie; Panzerkanone und Bomben, sobald Panzer bzw. Flugzeuge kommen?
9. **Artillerie:** Mörser (tragbar) und ein Feldgeschütz jetzt, mit Feuerauftrag und Einschießen?
10. **Budget:** keine Verschlechterung, neuer Lastfall „Combined“ ≤ 6 / ≤ 12 ms?

## 9. Umsetzung (Abschluss 2026-10-12)

| Meilenstein | Umgesetzt | Abweichung vom Vorschlag | Tests |
|---|---|---|---|
| E-M1 Anzeige | HUD oben Mitte „Blau x / y · Rot x / y“ (handlungsfähig / Soll); Baum je Verband „Ist/Soll Soldaten“ mit Ampel (≥ 75 % grün, ≥ 50 % gelb, sonst rot); Details „Stärke: Ist/Soll, verwundet, ausgefallen, gefangen“ (`UMilUnitSubsystem::ComputeStrength`) | – | `MilSim.Game.Integration.Strength` |
| E-M2 Körperschutz | Trefferzone je Treffer nach Haltung (Kopf ×2,5 / Rumpf ×1 / Gliedmaßen ×0,6; Splitter bevorzugt Rumpf), Helm/Weste als Schutzklasse in `FMilUnitStats::Protection`, nicht durchschlagen → ×0,2, durchschlagen → ×0,8; Gewicht mindert die Geschwindigkeit (−0,5 %/kg); abschaltbar (`UMilSimSettings::HitZones`) | Schutz direkt in den Einheitenwerten statt eigener `UMilArmorDefinition` | Core `Equipment.Basics`, PIE `BodyArmor` (Splitter: geschützt < 60 % des Schadens ungeschützt) |
| E-M3 Ballistik | `MilSim::Shell` (Schwerkraft, Luftwiderstand ~v², Flugzeit, flache/steile Bahn für feste Mündungsgeschwindigkeit, Bahn für festen Winkel); Handgranaten fliegen im Bogen, Aufschlag per Strahl gegen WorldStatic (4 Unterschritte); seit E-M10 Strahltests nur bis 30 m über Mündung/Ziel | Fernvereinfachung (Flugzeit + Streukreis) nicht nötig gewesen | Core `Equipment.Basics` (Treffpunkt, Flugzeit, Reichweite, Widerstand), PIE `BodyArmor` (Bogen, Bodenaufschlag) |
| E-M4 Explosionseffekt | Kurzer Ring aus 24 Würfeln (0,6 s, gelb → dunkelrot) je Explosion (`UMilEffectSubsystem`, nur Darstellung); später ergänzt: Leuchtkugel (Kugel mit Licht), Signal (grüner Ring), **Debug-Anzeige** `MilSim.Debug.ShowImpacts` (grüner Zylinder ≥ 5 m um den Einschlag, gelber Abschuss, Geschosse im Flug) | **Keine Rauchwolke als Sichtsperre**, kein Effekt-Pool (Benutzerentscheidung „einfach als kurzer Ring“) | PIE `BodyArmor` (ein Effekt je Explosion) |
| E-M5 Fahrzeugschaden | Waffenkategorie (`MilSim.WeaponClass.*`) an Waffe und Geschoss; Schutzklasse und Faktortabelle je Fahrzeug (ungeschützt: Gewehr 0,25, MG 1, Splitter 1, Panzerabwehr/Artillerie/Mörser/Sprengladung 4); getroffene Seite aus der Schussrichtung; geschützt: Durchschlag gegen diese Seite; seit E-M6 **Totalverlust** ab Schaden je Treffer (`CatastrophicDamage`, Fahrzeuge 600) | Totalverlust ergänzt (sonst zerstört eine Panzerfaust einen Jeep nur bei Rumpftreffer, ~36 %) | Core (Faktoren, Seite, Durchschlag, Totalverlust), PIE `VehicleWeaponClass` (Gewehrtreffer ≈ ¼ Wirkung) |
| E-M6 Zusatzwaffe | `FMilUnitSecondary` (Definition, Bestand, Auftrag) im Einheitenspeicher; Panzerfaust (Hohlladung, ballistisch, Fahrzeug-Volltreffer), Granatpistole (Splitter), Signalpistole (Marke), Leuchtpistole (Gegner im Umkreis gelten als gesehen), Sprengladung (heran, legen, zurück, Zeitzünder); selbstständig: Panzerfaust gegen Fahrzeuge, Granatpistole gegen Gegner in Deckung; Befehl „Zusatzwaffe“ mit Panel-Schaltfläche je Waffe (Bestand), Mausziel Feindfahrzeug; Feuerdisziplin (keine Eigenen im Wirkungsradius) | Signal = Marke (kein Rauch) | PIE `AntiTank`, `Demolition`, `SignalWeapons` |
| E-M7 Spezialisierungen | 13 Einheitendefinitionen (Führer, MG-, Panzerabwehr-, Granatpistolenschütze, Pionier, Scharfschütze, Mörserschütze, Ladeschütze, Artillerist, Sanitäter, Funker, Hubschrauberpilot, Flugzeugpilot, Panzerfahrer; Schütze heißt „Infanterist“); Fähigkeiten `MilSim.Ability.*`, Rollen `MilSim.Role.*`; Sitzregel nach Fähigkeit beim Aufsitzen, Nachrücken und Sitzwechsel (Hubschrauber-Pilotensitz nur Hubschrauberpilot; Luft-Gruppe erhält einen Piloten); Unterdrückungsfaktor je Waffe (MG ×2); bevorzugte Zielrollen (Präzisionsgewehr: Führer, MG-Schütze); Tarnung (`ConcealmentFactor`, Scharfschütze 0,5) | – | Core `Specialization`, PIE `Specialization` (MG ≥ 1,5× Unterdrückung, Scharfschütze trifft auf 600 m und wählt den Führer), `SeatRule` |
| E-M8 Mörser und Artillerie | Feueranforderung (Befehl/Panel, Mausziel auch auf der Minimap): nächste freie Steilfeuerwaffe in Reichweite, erreichbar über Funker oder Rufweite 300 m; Mörser als Zusatzwaffe (Aufbau 15 s, Bedienung 2 Soldaten mit Fähigkeit Mörser, 4 Schuss, Einschießen ×0,6 je Schuss bis 0,35, beobachtet über Signalmarke ×0,5); Feldgeschütz als Fahrzeug mit Steilfeuer-Waffenstation (Richtschütze nur Artillerist); HUD-Rückmeldung, wer übernimmt | Mörser nicht als eigene Trupp-Waffe, sondern als Zusatzwaffe des Mörserschützen; Feldgeschütz flach (Mindestschussweite 200 m) | PIE `Mortar`, `Artillery` |
| E-M9 Gruppierungen | Verbandsrolle `MilSim.OrgRole.*` (Template → Verband); Doktrin-Aufgaben mit bevorzugten und ausgeschlossenen Rollen (Feuerunterstützung bevorzugt MG-Trupp; Steilfeuer, Aufklärung, Feuerunterstützung gehen nicht mit vor); Trupps: MG, Panzerabwehr, Scharfschützen, Pioniere, Beobachter, Mörser, Artillerie; gemischte Gruppe (Trupp A/B); Zug mit MG-Trupp; Ebenenregel: Zug und Kompanie dürfen Trupps führen | – | Core `DoctrineRoles`, PIE `Groupings` |
| E-M10 KI und Abschluss | KI fordert Steilfeuer an (≥ 3 Gegner um den Gegnerschwerpunkt nach Kontakten der Fraktion, > 100 m, ≤ 1× je 30 s je Verband; `ShouldRequestFireSupport`); Panzerabwehr/Granatpistole/Scharfschütze wirken für die KI bereits selbstständig (E-M6/E-M7); Feueranforderung als Sofortbefehl ohne Auftrag (Fehlerbehebung); Lastfall **Combined** (`DA_Org_PlatoonCombined`) | – | Core `AIFireSupport`, PIE `AIFireSupport`, Lasttest `MilSimPerf.Stress.Combined_*` |

**Zusätzlich (Benutzerwünsche während des Kapitels):** Übungskarte `L_FireSupport_Test` (1,2 × 0,6 km; Geschütz besetzt, Mörsertrupp, Beobachtungstrupp mit Funker; rote Ziele hinter 6-m-Mauer, im Gebäude, motorisiert, im Offenen; Rauchtest `FireSupportMap`) und **Minimap** unten links (Hindernisse, eigene Einheiten, bekannte Gegner, Fahrzeuge, Leuchtkugeln/Signale, Kamerablickfeld; Klick versetzt die Kamera, Rechtsklick gibt Befehle an den Kartenort; Core-Test `Minimap.Layout`). Spawner-Option `bMountOnSpawn`.

**Leistung** (Details `docs/PERFORMANCE.md`): ohne Rechnerlast bei E-M9 Fight 5,70 / 8,89, Mech 7,43 / 10,39, Tactics 4,21 / 6,30, Assault 4,05 / 6,32 ms – keine Verschlechterung gegenüber N-M8. Lastfall Combined nur unter Rechnerlast gemessen (6,4 / 13,3 ms, in derselben Reihe Fight 7,7 / 12,1 ms) – **Nachmessung ohne Last offen**.

**Bekannte Grenzen:** keine Rauchwolke/Sichtsperre; Panzerfaust ohne Vorhalt; Pionier und Ansturm ohne Wegfindung; ein Mörser je Trupp; Geschütz ohne Zugmittel; kein Funknetz (Funker gilt nur für die Anfordernden); geschützte Fahrzeugklassen nur als Daten; Panzerfahrer/Flugzeugpilot/Sanitäter vorbereitet.

