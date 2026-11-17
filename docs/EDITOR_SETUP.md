# EDITOR_SETUP.md – Editor-Einrichtung

Stand: Phase 3 (P3-M3). Alle Phase-1-Assets werden per Skript erzeugt; manuelle Editor-Arbeit ist derzeit nicht nötig.

## Projekt starten

1. Projekt bauen (Editor geschlossen), siehe `CLAUDE.md` → Build.
2. `D:\MilSimClaude\MilSim.uproject` doppelklicken (verknüpft mit UE 5.7 unter `D:\UE_5.7`). Die Testkarte `L_Phase1_Test` öffnet automatisch.
3. **Play** (▶). Für Tests mit Escape besser **Standalone Game** (Pfeil neben ▶), da Escape im PIE die Sitzung beendet.

Visual Studio (optional, zum Debuggen): Projektdateien erzeugen (Befehl in `CLAUDE.md`), `MilSim.sln` öffnen, Konfiguration **Development Editor | Win64**, Startprojekt `MilSim`, F5.

**Vor jedem Build über die Kommandozeile den Editor schließen** (sonst Konflikt mit Live Coding).

## Voraussetzungen

- Unreal Engine 5.7.4 (Launcher) unter `D:\UE_5.7`
- Projekt gebaut (siehe `CLAUDE.md`, Abschnitt Build)
- Plugins (in `MilSim.uproject` aktiviert): EnhancedInput, PythonScriptPlugin, EditorScriptingUtilities

## Inhalte erzeugen

Skript: `Scripts/Python/create_phase1_content.py` (idempotent).

Kommandozeile (Editor geschlossen):

```
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_phase1_content.py" -unattended -nopause -nosplash
```

Alternativ im Editor: **Tools > Execute Python Script…** und die Datei wählen.

Verhalten:
- Data Assets werden angelegt oder mit den Skriptwerten **überschrieben** (Änderungen im Editor an diesen Assets gehen beim erneuten Ausführen verloren – dann die Werte im Skript anpassen).
- Die Karte wird nur angelegt, wenn sie fehlt (`RECREATE_MAP = True` erzwingt Neuaufbau).

Erzeugte Assets:

| Pfad | Inhalt |
|---|---|
| `/Game/MilSim/Data/Echelons/DA_Echelon_*` | Trupp, Gruppe, Zug, Kompanie, Bataillon, Brigade, Division, Armee (Rang + erlaubte Unterebene) |
| `/Game/MilSim/Data/Units/DA_Unit_Rifleman` | Schütze (Platzhalter): 150/350 cm/s, Radius 40 cm, 100 LP, Sturmgewehr, 7 Magazine; Haltungen Stehen (180 cm), Knien (120 cm, 50 %), Liegen (45 cm, 15 %) |
| `/Game/MilSim/Data/AI/DA_OrgAI_Default` | Verbands-KI: Knien bei Kontakt, Ausweichen 40 m nach 50 % Verlusten, Gefecht endet nach 8 s ohne Kontakt, Entscheidung jede Sekunde |
| `/Game/MilSim/Data/Weapons/DA_Weapon_Rifle` | Sturmgewehr (PLATZHALTER-Werte): 700 Schuss/min, 3er-Stoß, 30 Schuss/Magazin, 2,6 s Nachladen, 35 Schaden, wirksam 300 m, Geschossflug ab 200 m |
| `/Game/MilSim/Data/Organizations/DA_Org_Fireteam` | 1 Truppführer + 3 Schützen |
| `/Game/MilSim/Data/Organizations/DA_Org_Squad` | 1 Gruppenführer + 2 Trupps (9 Soldaten) |
| `/Game/MilSim/Data/Organizations/DA_Org_Platoon` | 1 Zugführer + 3 Gruppen (28 Soldaten) |
| `/Game/MilSim/Data/Formations/DA_Formation_*` | Linie, Kolonne, Keil, Block (Abstände 300–400 cm). Ebenenstandard: Trupp = Keil, Gruppe = Kolonne, Zug und höher = Linie |
| `/Game/MilSim/Maps/L_Phase2_Sandbox` | **Start-/Standardkarte.** PLATZHALTER-Sandbox 300×300 m: Gebäudeblock zwischen den Seiten (Start außer Sicht), niedrige Mauern, Kisten, lange Mauer, Navmesh (gebaut und gespeichert); Spawner Blau (Zug, West) und Rot (Gruppe, Ost) |
| `/Game/MilSim/Maps/L_Phase1_Test` | PLATZHALTER-Boden 400×400 m (WorldGrid), Sonne, SkyAtmosphere, SkyLight, PlayerStart, Spawner Blau (Zug, Blick +X) und Rot (Gruppe, Blick −X), NavMeshBoundsVolume 200×200×20 m (wird auch bei bestehender Karte ergänzt) |

### Ausrüstung und Spezialisierung (in dieser Reihenfolge, nach den Phase-/Kapitel-Skripten)

| Skript | Inhalt |
|---|---|
| `create_equipment_content.py` | Schutz des Schützen (Helm 3, Weste 4, 6 kg), Waffenkategorien Gewehr/Fahrzeug-MG, Fahrzeugfaktoren (ungeschützt) und Totalverlust 600, Zusatzwaffen `DA_Weapon_{Panzerfaust, GrenadePistol, SignalPistol, FlarePistol, DemolitionCharge}` |
| `create_specialization_content.py` | Waffen `DA_Weapon_{LMG, PrecisionRifle, Pistol}`, 13 Spezialisierungen `DA_Unit_*` (Kopien des Schützen), Sitzregel Hubschrauber, Luft-Gruppe mit Pilot (`DA_Org_FireteamAir`) |
| `create_firesupport_content.py` | `DA_Weapon_Mortar`, `DA_Weapon_FieldGun`, `DA_Ammo_HE`, `DA_Vehicle_FieldGun`, Ladeschütze, `DA_Org_TeamMortar`, `DA_Org_TeamArtillery` |
| `create_groupings_content.py` | Ebenenregel (Zug/Kompanie führen Trupps), `DA_Org_Team{MG, AT, Sniper, Observer, Pioneer}`, gemischte Gruppe, `DA_Org_PlatoonSupport`, `DA_Org_PlatoonCombined` (Lastfall), Doktrin-Rollen der Angriffsdoktrinen. **Nach `create_phase1_content.py` erneut ausführen** (Phase 1 setzt die Ebenenregeln zurück) |
| `create_firesupport_map.py` | Übungskarte `L_FireSupport_Test` (wird jedes Mal neu angelegt) |

### Pioniere (nach den Logistik-Skripten)

| Skript | Inhalt |
|---|---|
| `create_engineering_content.py` | Bauwerke `/Game/MilSim/Data/Structures/DA_Structure_*` (Schützenloch, Graben, Sandsack-/MG-Stellung, Bunker, Gebäude, Stacheldraht, Panzersperre, Barrikade; Kapitel FW: Gräben flach/tief mit Eckstücken, Bunker Beton, Kampfstände Schützen/MG/Panzerabwehr je Holz/Beton; FW-M5: Bunker/Unterstand eingegraben mit Eingangsgraben, Plätze an Scharten und innen; FW-M6: Tunnelabschnitt), Fähigkeitsprofil des Pioniers |
| `add_concrete.py` | Kapitel FW (FW-M3): Gut Beton `DA_Supply_Concrete`, Zulassung auf Transport- und Pionier-Lkw (Pionier-Lkw 15 Einheiten), Startbestand der Depots auf `L_Logistics_Test`/`L_Land_Test` (vor `create_engineering_content.py`, ergänzt nur) |
| `create_engineering_map.py` | Übungskarte `L_Engineering_Test` (Pioniertrupp, Zug, Gruppe mot.; Draht, Panzersperre, Minenfeld, IEDs; roter Bunker, Gräben, Gebäude; wird jedes Mal neu angelegt) |

### Logistik (Phase 6, nach den Skripten oben)

| Skript | Inhalt |
|---|---|
| `create_logistics_content.py` | Güterarten `/Game/MilSim/Data/Supply/DA_Supply_*` (11), Nachschubfahrzeuge `DA_Vehicle_{SupplyTruck, FuelTruck, Workshop}` (Kopien des Jeeps), Einheiten `DA_Unit_{Driver, Repairer}`, Templates `DA_Org_TeamLogistics`, `DA_Org_TeamMaintenance` |
| `create_logistics_map.py` | Übungskarte `L_Logistics_Test` (Depots Blau/Rot, Logistik- und Instandsetzungstrupp, Zug, Gruppe mot., rote Gruppen und roter Logistiktrupp; wird jedes Mal neu angelegt) |

## Konfiguration (Text)

- `Config/DefaultGame.ini` → `[/Script/MilSimGame.MilSimSettings]`: Ebenendefinitionen, Fraktionsfarben, optionale Darstellungsklasse (Projekteinstellungen > Game > MilSim)
- `Config/DefaultGame.ini` → `AssetManagerSettings`: Primary-Asset-Typen `MilUnitDefinition`, `MilEchelonDefinition`, `MilOrgTemplate` unter `/Game/MilSim/Data`
- `Config/DefaultEngine.ini`: Start-/Standardkarte `L_Phase1_Test`, GameMode `MilGameMode`
- `Config/DefaultGameplayTags.ini`: Projekt-Tags

## Neuen Verband anlegen (ohne Code)

1. Content Browser → `/Game/MilSim/Data/Organizations` → Rechtsklick → *Miscellaneous > Data Asset* → `MilOrgTemplate`.
2. `Echelon`, `Display Name` setzen; unter `Units` Einheiten-Slots (Definition, Rolle, Anzahl, ggf. `Is Commander`), unter `Children` Unter-Templates mit Anzahl eintragen.
3. Einen `MilScenarioSpawner` in die Karte ziehen (Place Actors → Suche „MilScenarioSpawner“), `Template` und `Faction` setzen, ausrichten.
4. Play: Verband erscheint; Hierarchie per Konsole `MilSim.Debug.DumpOrgs` im Log prüfen.

## Steuerung (Play)

| Eingabe | Wirkung |
|---|---|
| W/A/S/D, Pfeiltasten | Kamera schwenken |
| Shift + W/A/S/D, Pfeiltasten | Kamera schnell schwenken (3-fach, `FastPanMultiplier` am Pawn) |
| Bild auf / Bild ab | Auswahl auf übergeordneten Verband erweitern / auf Unterverband der ersten ausgewählten Einheit verkleinern |
| Doppelklick auf Einheit | alle sichtbaren eigenen Einheiten gleichen Typs auswählen |
| Rechtsklick (Boden) / Shift / Strg / Alt | Bewegen / schnell bewegen / Angreifen (Vorgehen auf den Ort) / **Niederhalten (Feuer auf den Ort)** – geändert im Taktikkapitel: Verteidigen jetzt als Taktik im Panel |
| Alt + Rechtsklick (Gegner) | Niederhalten des Gegners (anhaltendes Feuer, auch ohne Sicht) |
| Rechtsklick auf Gegner / Strg | Feuer auf Ziel / Angreifen (Vorgehen auf die Einheit) |
| G / O / U | Stellung halten / Beobachten (liegen, Feuer halten) / Rückzug (vom Gegner weg) |
| I / Shift+I / K | Aufsitzen auf die Fahrzeuge der eigenen Gruppe / Sitz wechseln / Absitzen (auch Insassen ausgewählter Fahrzeuge); Rechtsklick auf ein eigenes Fahrzeug = Einsteigen (P5-M3) |
| Num + / Num − / P | Spieltempo eine Stufe schneller / langsamer, Pause ein/aus (Stufen 0 · 0,5 · 1 · 2 · 6; auch per Buttons im Debug-Panel und Konsole `MilSim.TimeScale <x>`) |
| Maus an den Bildschirmrand | Kamera schwenken (Rand-Scrollen, am Pawn abschaltbar) |
| Mittlere Maustaste halten + ziehen | Kamera schwenken |
| Alt + mittlere Maustaste + ziehen | Drehen (X) und Neigen (Y) |
| Rechte Maustaste halten + ziehen (**ohne Auswahl**, kein Befehl scharf) | Drehen (X) und Neigen (Y) – Wunsch 2026-11-13; mit Auswahl bleibt rechts ziehen Zielausrichtung bzw. Grabenlinie |
| Mausrad | Zoomen |
| Q / E | Drehen |
| R / F | Neigen |
| Pos1 | Neigung und Zoom zurücksetzen |
| Linksklick | Einheit auswählen (auch gegnerische, zur Ansicht); Klick ins Leere hebt Auswahl auf |
| Linke Maustaste ziehen | Auswahlrahmen (nur eigene Fraktion) |
| Shift + Klick/Rahmen | Auswahl ergänzen |
| Strg + Klick/Rahmen | Aus Auswahl entfernen |
| Strg + Zahl (0–9) | Auswahl als Kontrollgruppe speichern |
| Shift + Zahl | Auswahl zur Kontrollgruppe hinzufügen |
| Zahl | Kontrollgruppe auswählen; zweimal schnell = Kamera dorthin |
| Leertaste | Kamera auf Auswahl fokussieren |
| Rechtsklick (mit Auswahl) | Kontextbefehl (siehe unten): Bewegen in Formation; auf einen Gegner: Feuer auf Ziel |
| H | Halt (Bewegung abbrechen) |
| Ziffernblock 1 … 5 | Formation des ausgewählten Verbandes in der Reihenfolge seines Katalogs (Formationskapitel; Liste mit Tasten im Panel-Abschnitt „Formation“). Verband vollständig auswählen, z. B. Klick im Baum. Nicht F1–F4: dort liegen im Editor die Ansichtsmodi |
| Strg + Ziffernblock 1 … 4 | Fahrzeugformation: Kolonne / Gefechtsgliederung / 360° / verteilt (nicht Shift: unter Windows macht Shift bei NumLock aus dem Ziffernblock Navigationstasten) |
| T | Aus der Auswahl einen neuen Trupp bilden |
| N | Nachladen |
| B | Einsatzregel der Auswahl umschalten: Feuer frei / Feuer halten (ganzer Verband gewählt → Regel des Verbandes, Unterverbände ohne eigene Regel übernehmen sie; einzelne Soldaten → eigene Einstellung) |
| **Befehlsleiste unten** (nur bei Auswahl) | Kopfzeile (Verband/Anzahl, Stärke, Einsatzregel „eigene/Verband/übernommen“, scharf geschalteter Befehl); Befehle, Haltung, Einsatzregel inkl. **„Übernehmen“**, Formation, Taktik/Feuer, Versorgen/Instandsetzen/Laden – nur was die Auswahl ausführen kann (Korrekturen K-M4) |
| **Bauvorschau** (Kapitel Z) | Bauwerk bzw. Minenart in der Leiste wählen → Quader folgt der Maus (grün gültig, rot ungültig mit Grund in der Kontextzeile); **Strg+Mausrad** dreht in 15°-Schritten; **Rechtsklick** setzt; **Shift+Rechtsklick** setzt und bleibt scharf, der nächste Abschnitt schließt an (Graben-/Drahtlinie); **Escape** bricht ab |
| **Nebel / Panzer / Minen / Sprengfallen** (Kapitel Z) | Leiste „Feuer“: „Nebelgranate“ (Rechtsklick auf den Ort, 35 m Wurfweite), „Nebel“ im Panel Feuerunterstützung (Taste J, seit FU-M1), „Panzerminen“/„Schützenminen“ (Schützenminen nur, wenn das Szenario sie erlaubt), „Sprengfalle (Druck/Annäherung/Fern)“, „Zünden“ (Rechtsklick an die eigene Sprengfalle; Sicht oder Funker nötig). Panzer kämpfen selbstständig (Kanone gegen Fahrzeuge, Koax gegen Soldaten, Nebelwurfanlage bei Beschuss) |
| **Gebäude** (Kapitel H) | Leiste „Feuer“: „Gebäude besetzen“ bzw. „Gebäude räumen“ → Rechtsklick auf das Gebäude. Ein Bewegungsbefehl holt die Besatzung am Eingang heraus; Feuer, Haltung, Halten nicht |
| **Luftstreitkräfte** (Kapitel C) | Alle Luftfahrzeuge, Luft-Boden-Waffen und Beladungen entstehen mit `create_air_content.py`. Neue Waffe: Eintrag in `MUNITIONS`, neue Beladung in `LOADOUTS`, neues Luftfahrzeug in der passenden Tabelle (Drohnen, Bomber, Transport, Unterstützung). Im Spiel: Höhenstufe über den Befehl „Höhenstufe“ (Tiefflug/normal/hoch), Luftunterstützung über den Vorrat des Szenarios (`FMilAirSupportStock`), Drohnen über `UMilDroneSubsystem` (Aufklären, Ziel zuweisen). Sichttest: Kampfhubschrauber hinter einem Gebäude aufstellen, Panzer dahinter – er steigt zum Pop-up, feuert und sinkt wieder |
| **Menü** (Kapitel F1) | Startkarte des Spiels ist `L_MainMenu` (im Editor: Karte öffnen und Play bzw. Standalone). Neue Karte fürs Menü: Karteninfo `DA_Map_*` (Paket der Karte, Aufstellungsräume je Seite) in `create_menu_content.py` ergänzen und in `DefaultGame.ini` unter `MenuMaps` eintragen. Aufstellungen liegen als JSON in `Saved/MilSim/Setups`, eigene Verbände in `Saved/MilSim/CustomForces`. Im Spiel: **F10** Pausemenü. Aufstellungsphase (Option im Menü): Simulation steht, Verband wählen und mit der rechten Maustaste im eigenen Raum versetzen (Umschalt + rechte Maustaste richtet nur aus), oben „Gefecht beginnen“ |
| **Strukturen 2** (Kapitel H2) | Straßen: `MilRoadActor` platzieren, Punkte (Widget im Viewport) und Klasse setzen (Navmesh danach neu bauen). Furt `DA_Terrain_Ford` quer über einen Fluss (lokale X-Achse = Querung). Neue Gebäude/Gelände und Bausteine über `create_structures2_content.py`; Übungskarte `L_Structures2_Test` über `create_structures2_map.py`. Sichttest: Gruppe ein Gebäude besetzen lassen und heranzoomen (Schnittansicht unter 40 m Kameraabstand, Soldaten laufen über Treppen), Gebäude räumen, Scheune mit Artillerie in Brand schießen |
| **Gliederungen** (Kapitel I) | Neue Verbände über `Scripts/Data/organizations.json` (Eintrag mit Einheiten, Fahrzeugen, Unterverbänden, Rolle, Kurzname, Gattung, Katalog) und `create_organizations_content.py`; Ergebnis prüfen in `Saved/OrgCatalog.csv`. Im Organisationsbaum erscheinen Kurzname und Gattungszeichen (Herauszoomen). Spawner bzw. Tests können jede Gliederung erzeugen (z. B. `DA_Org_PzBtl`, `DA_Org_PzGrenBrig`, `DA_Org_RedMotSchtzBtl`) |
| **Fahrzeuge** (Kapitel A) | Absitzen am Schützen-/Transportpanzer: Fahrer und Richtschütze bleiben, das Fahrzeug folgt der Gruppe 60 m dahinter, „Aufsitzen“ lässt es entgegenfahren. Feuerzeile: „Anhängen“ (Rechtsklick auf eigenen Anhänger bzw. – Bergepanzer – bewegungsunfähiges Fahrzeug), „Brücke legen“ (Rechtsklick ans Gewässer); Befehlszeile: „Abkoppeln“, „Brücke aufnehmen“, „Stellungswechsel an/aus“. Artilleriefahrzeuge über das Panel Feuerunterstützung (Taste J). Radar, Mast, Schüssel, Werfer bauen im Stand auf (Aufbauzeit), Fahren baut ab. Pionierpanzer an eine Sperre fahren (räumt in 8 s), Minenräumpanzer durch ein Minenfeld fahren (Gasse) |
| **Planung** (Kapitel D, Kopfleiste) | „PL“, „Streifen“, „Ziel“, „VR“, „SP“ schalten das Zeichnen scharf (auch ohne Auswahl): Phasenlinie und Streifen mit zwei Rechtsklicks (Anfang, Ende), Ziel/Verfügungsraum/Sammelpunkt mit einem; **Strg+Mausrad** ändert die Breite bzw. den Radius; „Löschen“ + Rechtsklick nahe einem Steuerungsmittel. Angriff/Verteidigung einer Kompanie oder eines Bataillons nutzt einen eigenen Streifen bzw. ein Ziel (Teilstreifen je Unterverband, Reserve folgt) |
| **Kommandostrukturen** (Kapitel D, Befehlsleiste) | „Bereitstellen“, „Sichern“, „Verzögern“ (scharf, Rechtsklick auf den Ort); „Unterstellen“ (scharf, Rechtsklick auf einen Soldaten des neuen Vorgesetzten); „Kampfgruppe bilden“ (zwei oder mehr selbstständige Verbände gewählt), „Rückführen“. Befehlsverzug nur mit `bCommandDelay` im Szenario-Actor; Kontextzeile „unterwegs (n s)“ |
| **Meldungen / taktische Zeichen** (Kapitel D) | Meldungen der letzten 30 s oben rechts (neueste gelb). Herauszoomen: ab ~150 m Zeichen je Zug, ab ~375 m je Kompanie, ab ~750 m je Bataillon; eigene blau (Rechteck, Größenzeichen darüber, Name und Stärke darunter), erkannte Gegner rot (Raute) |
| **Kopfleiste oben rechts** | „Alle: Feuer frei/halten“ (oberste eigene Verbände; manuell geänderte behalten ihre Regel), Tempo-Stufen |
| Panel: Reiter **Verbände / Fahrzeuge** | Fahrzeugbaum mit Zustand und Filter (eigene/einsatzbereit/beschädigt/alle); Klick wählt, Doppelklick fokussiert die Kamera (K-M5) |
| Leiste „Versorgen“, Rechtsklick auf eigene Einheit | Logistiktrupp (bzw. sein Fahrzeug) versorgt deren obersten Verband: Aufsitzen, ggf. Depot und Laden, Fahrt, Ausgabe, Rückkehr; Ablauf im Baum „[Versorgen: …]“ (P6-M4) |
| Leiste „Laden“ / „Entladen“ | Nachschubfahrzeug im Ladebereich eines eigenen Depots bis zur Sollbeladung beladen bzw. entladen (P6-M3) |
| Leiste „Bauen“ → Bauwerk, Rechtsklick | Baustelle am Ort (Front vom Schwerpunkt der Bauenden weg); Graben, Bunker, Sperren nur mit Pionieren (ENG-M2) |
| Leiste „Gasse räumen“, Rechtsklick hinter ein bekanntes Minenfeld | Pioniere räumen eine Gasse (grün auf der Minimap) (ENG-M5) |
| Leiste „Entschärfen“, Rechtsklick auf eine bekannte Sprengfalle | ein EOD-Pionier entschärft sie (20 s) (ENG-M6) |
| Zusatzwaffe „Sprengladung“, Rechtsklick auf Bunker/Sperre | Pionier legt die Ladung, geht zurück, Zündung – zerstört Bunker, Panzersperre, Draht |
| Leiste „Instandsetzen“, Rechtsklick auf eigenes Fahrzeug | Soldaten gehen zum Fahrzeug und reparieren: ohne Instandsetzer bis 25 %, mit Instandsetzer und Ersatzteilen bis 100 %, Werkstattwagen/Depot ×3 (P6-M5) |
| **Panel Feuerunterstützung** (Taste **J** bzw. „Feuerunterstützung [J]“ oben rechts, FU-M1) | alle Mörser, Geschütze und Raketenwerfer der eigenen Seite mit Zustand, Bestand und Reichweite, unabhängig von der Auswahl; Munition (Spreng/Nebel) und Schuss je Rohr wählen, Waffe anklicken (erneut = automatisch) oder im Gelände anklicken, „Feuer anfordern“, dann Rechtsklick auf das Ziel (Shift: weitere Ziele); „Feuer einstellen“ je laufendem Auftrag; Luftunterstützung anfordern bzw. „Neues Ziel“ für ein Flugzeug über dem Gefechtsfeld. Der Spieler braucht weder Auswahl noch Rufweite; die KI fordert weiter über ihre Einheiten an |
| Y / X / C | Haltung: Stehen / Knien / Liegen (mit Wechselzeit; liegend ≈ 15 % Geschwindigkeit) |
| Tab | Debug-Panel (Organisationsbaum + Auswahldetails) ein/aus; Klick auf einen Verband wählt dessen Einheiten |
| Panel „Taktik“ → Zusatzwaffe (z. B. „Panzerfaust (2)“), Rechtsklick | Zusatzwaffe einsetzen (Ort bzw. Feindfahrzeug); Panzerfaust und Granatpistole schießen bei „Feuer frei“ auch selbstständig |
| **Graben besetzen** (GK-M1) | Soldaten zu Fuß wählen, Rechtsklick auf einen eigenen fertigen Graben (Hinweis „Graben besetzen“): Verteilung alle 2,5 m um den Klick an der Brustwehr, Blick zur Front; angebaute Kampfstände und Bunker in der Nähe werden mitbesetzt; Bewegen gibt die Plätze frei |
| **Offene Kampfstände** (GK-M4) | Bauen: „Kampfstand Schützen/MG/Panzerabwehr (offen)“; rasten wie die überdachten an jeder Stelle eines Grabens ein (hinein, Alt: darüber, davor, dahinter); Kampfstände und Bunker schauen auch dahinter zur Front (Verbindungsgraben mit Knick zum Eingang) |
| **Im Graben** (GK-M2) | Soldaten auf Grabenplätzen: Leiste „In Deckung“ (liegend, feuert nicht, besser geschützt), „Feuerbereit“, „Front umkehren“ (Verteidigung nach hinten); MG-Schützen besetzen MG-Plätze, Führer und Funker beobachten; Anzeige unter dem Baum „Graben: …“ |
| **Grabenkampf** (GK-M3) | Rechtsklick mit Soldaten zu Fuß auf einen gegnerischen Graben (Hinweis „Graben stürmen“): Einbruch, Handgranaten, Nahkampf Abschnitt für Abschnitt (10 m); „Abriegeln“ gibt den eigenen Abschnitt auf und hält den nächsten |
| **Tunnel** (GK-M5) | „Tunnel“ wählen, mit gedrückter rechter Taste von einem Graben bzw. eingegrabenen Bauwerk zu einem anderen ziehen; die Enden rasten ein (Graben bis 4,5 m, Bauwerk bis 6 m daneben), der Hinweis am Mauszeiger nennt beide Enden bzw. den Grund; zweimal derselbe Graben geht nicht. Bewegen bzw. Besetzen zum anderen Ende führt hindurch |
| (bis FU-M1) Panel „Taktik“ → „Feueranforderung“ | ersetzt durch das Panel Feuerunterstützung (Taste J); die Feueranforderung der KI-Einheiten braucht weiter Funker oder ≤ 300 m Rufweite |
| Minimap (unten links): Linksklick/Ziehen, Rechtsklick | Kamera versetzen; Befehl an den Kartenort (auch scharf geschaltete Befehle) |
| Escape | Rahmen abbrechen bzw. Auswahl aufheben (**im PIE beendet Escape die Sitzung** – dort im Standalone-Modus testen oder Klick ins Leere nutzen) |

Hinweis: Der Mauszeiger ist im Spielfenster gefangen (für Rand-Scrollen). Im Editor mit **Shift+F1** freigeben.
`DefaultInput.ini`: `bEnableLegacyInputScales=False` (Mauswerte in Pixeln), `DefaultViewportMouseCaptureMode=CaptureDuringMouseDown`.

## Debug

- Konsole `MilSim.Debug.DumpOrgs` – Organisationshierarchie ins Log
- Konsole `MilSim.Debug.ShowPaths 1` – Bewegungspfade zeichnen
- Konsole `MilSim.Debug.ShowShots 0/1` – Leuchtspuren aus/an
- Konsole `MilSim.Debug.ShowImpacts 0/1` – Einschläge (grüner Zylinder ≥ 5 m), Abschüsse (gelb), Granaten im Flug (Standard an)
- HUD oben Mitte: Stärke je Seite (handlungsfähig / Soll); Panel-Baum: Ist/Soll je Verband mit Ampel
- Konsole `MilSim.Combat.Enabled 0/1` – Kampf aus/an
- Konsole `MilSim.AI.Enabled 0/1` – Gegner-KI aus/an
- HUD: Lebens- und Magazinbalken über ausgewählten Einheiten, Lebensbalken über verletzten Einheiten
- Panel: Schaltfläche „Eigene Einheiten: Feuer frei / Feuer halten“ (Standard der eigenen Seite), Schuss-/Trefferstatistik
- Konsole `MilDamageSelection 30` – (Debug-Cheat) Schaden auf die Auswahl
- Konsole `MilFireSelection` – (Debug-Cheat) ein Schuss ohne Ziel für die Auswahl (Munitionsverbrauch, Nachladen testen)
- Konsole `show Navigation` (bzw. Taste P im Editor-Viewport) – Navmesh anzeigen; im Spiel wird es zur Laufzeit erzeugt
- Log-Kategorien: `LogMilSim`, `LogMilSimOrg` (z. B. `Log LogMilSimOrg Verbose`)

Headless-Prüfung der Karte:

```
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" /Game/MilSim/Maps/L_Phase1_Test -game -NullRHI -unattended -nosplash -nopause -ExecCmds="MilSim.Debug.DumpOrgs,quit" -log
```

## Phase 3: Darstellung und Lasttests

- **Darstellungs-LOD:** Einheiten nahe der Kamera (bis 80 m, höchstens 256) erscheinen als eigener Actor, alle anderen als Instanzen (gleiche Platzhalter-Zylinder), ab 3 km gar nicht. Einstellbar unter Projekteinstellungen → Game → MilSim → Representation. Auswahl und Angriffsziel per Klick funktionieren für beide Stufen.
- **Lastszenario im Spiel ansehen:** Karte `L_Phase3_Stress` öffnen, PIE starten – der Actor `BenchmarkScenario_Fight5000` erzeugt sofort 5 000 Soldaten und erteilt die Gefechtsbefehle (Soldatenzahl/Lastfall im Details-Panel; in automatisierten Tests inaktiv). Weitere Szenarien per Konsole (`^`): `MilSim.Bench.Spawn <N>`, `MilSim.Bench.Orders <Move|Fight|Order|Far>`; `stat unit`, `stat MilSim`; Messwerte auch im Debug-Panel (Tab). `MilSim.Bench.Report` schreibt die Statistik ins Log.
- **Kamera:** Bewegungsbereich wird beim Spielstart aus den Navmesh-Volumen der Karte bestimmt (+ 100 m Rand; Stress-Karte 2,4 × 1,2 km, Sandbox 500 × 500 m), Zoom bis 1,5 km.
- **Aufträge (P4-M1):** Das Debug-Panel zeigt für den ausgewählten Verband den laufenden Auftrag (Status, Dauer, verbliebene Einheiten) bzw. den letzten mit Ergebnis (erfüllt, abgebrochen …). Einheiten stehen zum Marschieren automatisch auf.
- **Führung (P4-M2):** Fällt ein Befehlshaber, übernimmt automatisch ein Nachfolger (Rollenpriorität unter Projekteinstellungen → MilSim → Organization). Das Panel zeigt je Verband den Führer und „selbstständig“. Kompanie-/Bataillons-Templates: `create_phase4_content.py`.
- **Formationen (P4-M3):** Ziffernblock 5 = Staffel links, 6 = Staffel rechts, 7 = Doppelkolonne (zusätzlich zu 1–4). Wechsel ist auch während des Marsches möglich (Einheiten nehmen den nächstgelegenen Platz). Im Gefecht spreizt sich die Formation (Faktor am Formations-Asset).
- **Kontextbefehle (P4-M4):** Neben dem Mauszeiger zeigt eine grüne Vorschau, was ein Rechtsklick jetzt bewirkt und für wie viele Einheiten (bzw. warum nicht).
- **Befehlsketten (P4-M5):** Angreifen (Strg+Rechtsklick) oder Verteidigen (heute Taktik im Panel; bis zum Taktikkapitel Alt+Rechtsklick) für einen ganzen Zug/eine Kompanie wird automatisch verteilt – beim Angriff gibt eine Gruppe Feuerschutz, die anderen gehen gestaffelt vor; das Panel listet die Teilaufträge. Doktrinen: `/Game/MilSim/Data/Doctrines` (per `create_phase4_content.py`).
- **Moral (P4-M6):** Soldaten unter Beschuss werden unterdrückt (schlechter zielen, langsamer, ab 60 % werfen sie sich hin und kriechen), Verluste und Führerausfall senken die Moral; gebrochene Soldaten brechen ab und bleiben liegen, bis sie sich erholt haben. Werte je Einheitentyp im Asset `DA_Unit_Rifleman` → Stats → Morale. Panel: Moral/Unterdrückung je Soldat, Einsatzbereitschaft je Verband.
- **Deckung (P4-M7):** Unter Beschuss oder bei Feindkontakt suchen nicht marschierende Soldaten selbst Deckung an Mauern, Kisten und Gebäuden (bis 15 m) und knien hinter niedriger Deckung; ein Marschbefehl holt sie heraus. Konsole `MilSim.Debug.ShowCover 1` zeigt die Deckungspunkte. Soldaten schießen nicht mehr durch die eigenen Reihen.
- **Gegner-KI (P4-M8):** Die rote KI greift an, wenn sie mindestens doppelt so viele Soldaten hat wie Gegner erkannt sind (Angriffsauftrag), kämpft sonst aus der Stellung, bricht einen Angriff bei Unterlegenheit ab, rückt ohne eigenen Kontakt auf bekannte Bedrohungen im Umkreis von 300 m vor und weicht nach 50 % Verlusten aus. Patrouille ist im KI-Asset (`DA_OrgAI_Default`, `bPatrol`) abschaltbar/einschaltbar. Zustände im Log `LogMilSimOrg`.
- **Lastfall Assault (P4-M9):** Auf `L_Phase3_Stress` am Szenario-Actor `Scenario = Assault` wählen (oder Konsole `MilSim.Bench.Spawn 5000`, dann `MilSim.Bench.Orders Assault`): jeder Zug erhält einen Angriffsauftrag, der nach Zugdoktrin auf die Gruppen verteilt wird; Messung mit `MilSim.Bench.Run Assault 5000`.
- **Spieltempo (Phase-4-Abschluss):** Num +/− wechselt die Stufe, P pausiert (und setzt das vorherige Tempo fort), das Debug-Panel hat eine Button-Zeile „Tempo: II x0.5 x1 x2 x6“. Oben rechts erscheint „PAUSE“ bzw. „Tempo xN“, solange nicht Echtzeit. Kamera, Auswahl und Befehle funktionieren auch in der Pause (Befehle wirken beim Weiterlaufen). Stufen änderbar unter Projekteinstellungen → MilSim → Simulation → Time Scale Presets. Bei x6 mit mehreren Tausend Soldaten sinkt die Bildrate (6-fache Simulationslast je Sekunde).
- **Wahrnehmung (P5-M1):** Soldaten erkennen Gegner nur bis zur Sichtweite (400 m stehend; liegend etwa ein Drittel, bewegt/feuernd weiter) und schießen nur innerhalb der Waffenreichweite (300 m). Schüsse sind 500 m weit hörbar (ungefährer Ort, kein Feuer darauf). Konsole `MilSim.Debug.ShowPerception 1`: grüner Sichtkreis der ausgewählten Soldaten, rote Kästchen = gesehene, orange Kreise = gehörte Kontakte; Panel zeigt Kontakte je Fraktion. Werte im Einheiten-Asset unter Stats → Perception bzw. Waffe → Shot Noise Range.
- **Fahrzeuge (P5-M2):** In der Sandbox steht links hinten eine blaue „Gruppe (mot.)“ mit zwei Jeeps (Platzhalter-Quader mit MG). Jeeps lassen sich anklicken, per Rahmen und Doppelklick (alle Jeeps) auswählen; Klick im Panel-Baum auf die Gruppe wählt Soldaten und Jeeps. HUD: Rahmen mit Zustands- und Kraftstoffbalken; Panel zeigt Besatzung, Kraftstoff, Schadensbereiche und Munition. Fahren und Einsteigen folgen in P5-M3/M4. Inhalte: `create_phase5_content.py` (nach Phase 1, 3, 4).
- **Besatzung (P5-M3):** Gruppe (mot.) auswählen (Klick im Panel-Baum) und **I** drücken: die Soldaten laufen zu ihren Jeeps und steigen nacheinander ein (Fahrer zuerst, Gruppenführer als Kommandant, MG-Schütze bleibt im Dachring sichtbar). **K** lässt aussteigen. Fremde Soldaten dürfen nicht einsteigen (Vorschau „nicht die eigene Gruppe“). Fällt der Fahrer aus, rückt ein Mitfahrer nach. Bewegungsbefehle an Eingestiegene wirken erst ab P5-M4 (Fahren).
- **Fahren (P5-M4):** Aufgesessene Gruppe (oder Jeeps direkt) auswählen und Rechtsklick auf den Boden: die Jeeps fahren nebeneinander zum Ziel (Shift = schnell), die Insassen fahren mit. Sitzt nur der Fahrer und die Gruppe ist abgesessen, folgt der Jeep der Gruppe mit etwa 20 m Abstand. In der Sandbox liegt im Süden eine Straße und ein Schlammfeld (Konsole `MilSim.Debug.ShowSurfaces 1`); im Schlamm fährt der Jeep deutlich langsamer und verbraucht mehr. Panel zeigt den Kraftstoff, HUD-Balken orange. Motorgeräusch ist für den Gegner hörbar (300–700 m).
- **Fahrzeugkampf (P5-M5):** Das Jeep-MG schießt nur, wenn ein Soldat auf dem MG-Sitz sitzt und dieser „Feuer frei“ hat; es schwenkt zum Ziel (sichtbar am Lauf) und trifft auf bis zu 600 m. Gegner schießen auf sichtbare Soldaten und sonst auf den Jeep (ungepanzert); Treffer schwächen Antrieb, Bewaffnung, Rumpf, Besatzungsraum oder Tank (Panel). Ist der Rumpf zerstört, wird der Jeep grau und die Insassen steigen verwundet aus. Panel: Fahrzeugtreffer je Fraktion.
- **Boot (P5-M6):** In der Sandbox liegt ein See (`MilSim.Debug.ShowSurfaces 1`), am Ufer steht die blaue „Gruppe (Boot)“. Gruppe auswählen, **I** (aufsitzen), dann Rechtsklick ans andere Ufer: das Boot fährt nur über Wasser und legt am nächsten Wasserpunkt an; **K** setzt die Gruppe an Land ab. Soldaten und Jeeps meiden das Wasser.
- **Hubschrauber (P5-M7):** Auf der freien Fläche im Osten steht die „Gruppe (Luft)“. Aufsitzen mit **I**, Rechtsklick auf ein Ziel: der Hubschrauber steigt senkrecht, fliegt in etwa 30 m Höhe, sucht am Ziel einen ebenen freien Platz (bis 75 m daneben) und landet; aussteigen (**K**) nur am Boden.
- **Fahrzeug-KI (P5-M8):** KI-Gruppen mit Fahrzeugen sitzen für Wege über 150 m auf, fahren und sitzen bei Feindkontakt ab (Fahrer und MG-Schütze bleiben drin, das MG unterstützt). Fällt ein Fahrzeug aus, steigen alle aus.
- **Lastfall Mech (P5-M9):** Konsole `MilSim.Bench.Run Mech 5040` (Stress-Karte): motorisierte Züge mit je drei Jeeps, aufgesessen; zeigt Last und Verhalten mit rund 540 Fahrzeugen.
- **Formationskapitel:** Panel-Abschnitt „Formation“ zeigt die erlaubten Formationen der Auswahl (aktive gelb, Klick setzt sie; „– jetzt …“ = Ersatzform in Bewegung), HUD-Zeile „Formation: …“. Trupp: Keil, Diamant, Linie hintereinander/nebeneinander, 360°. Gruppe: Schützenreihe (Standard; Führer nach dem ersten Drittel, Stellvertreter hinten, Seiten gesichert), Schützenrudel (Führer Mitte), Linie hintereinander/nebeneinander, 360° (nur im Stand: in Bewegung Schützenreihe, am Ziel wieder Ring). Zug: Kolonne 3 × n, hintereinander, nebeneinander (Standard); Kompanie und höher: hintereinander, nebeneinander. Fahrzeuge (Strg + Num): Kolonne (Standard, Spur des ersten, ~25 m), Gefechtsgliederung (~50 m), 360° und verteilt (unterwegs Kolonne, am Ziel Plätze, bei 360° Front nach außen). Der See ist als blaue Fläche mit Sandufer sichtbar; Rechtsklick ins Wasser mit Soldaten/Jeeps: „Ziel im Wasser (nicht erreichbar)“.
- **Taktikkapitel:** Panel-Abschnitt „Taktik“: Angriff, überschlagend angreifen, Ausweichen, überschlagend ausweichen, Verzögern, Verteidigen, Beobachten, dazu Niederhalten und Unterdrücken. Schaltfläche klicken (gelb = scharf), dann Rechtsklick auf das Ziel (Ort; bei Unterdrücken einen Gegner). HUD: „Taktik: <Taktik>: <Phase> – <was geschieht>“. Überschlagen: Trupps (bzw. Gruppen) springen im Wechsel ~40 m, der stehende Teil hält bekannte Gegner nieder. Verteidigen: Abschnitte nebeneinander in Deckung, Feuer erst ab 250 m bzw. unter Beschuss. Verzögern: Stellungen alle 150 m zum Ziel, Wechsel bei Gegner unter 200 m oder 25 % Verlusten. Beobachten: liegen, Feuer halten, Kontakte werden gemeldet (Log), Feuer erst bei Entdeckung. Die Gegner-KI nutzt überschlagend angreifen/ausweichen, Verteidigen und Niederhalten. Lastfall: `MilSim.Bench.Run Tactics 5040`.
- **Nahkampf und Erfahrung:** Panel-Details zeigen Erfahrung (Rekrut, Regulär, Erfahren, Veteran, Elite; Punkte) und Handgranaten. Panel „Taktik“: „Handgranate“ + Rechtsklick auf einen Ort (die zwei nächsten Soldaten werfen, bis 30 m, nie mit Eigenen im Splitterradius), „Nahkampf“ + Rechtsklick auf einen Gegner (Ansturm bis 30 m, Ergebnis im Log). Im Angriff wirft der Zug ab 25 m Handgranaten auf Gegner in Deckung und stürmt unter 5 m in den Nahkampf. Gebrochene Gegner ergeben sich (blass dargestellt, „gefangen“). Soldaten gewinnen Erfahrung durch Treffer, Zeit unter Beschuss und überstandene Gefechte.

## Sichttest Kapitel A Landstreitkräfte

Karte `L_Land_Test` (Fluss bei x = 0, feste Brücke im Süden, Schneefeld im Nordwesten, Minenfeld und Panzersperren vor dem Fluss, Verbandsplatz), Play:
1. Fahrzeuge als Quader in ihren Abmessungen (Schützenpanzer, Haubitze, Radar, Anhänger …); Panzergrenadierzug wählen → Absitzen: Absitzende hinten heraus, Fahrzeuge folgen beim Vorgehen dahinter.
2. Überschnee-Fahrzeug und Humvee ins Schneefeld (weiße Fläche): Humvee deutlich langsamer.
3. Raketenjagdpanzer gegen den roten Panzerzug: Flugkörper (Debug-Spur `MilSim.Debug.ShowShots 1`), Nebelgranate des Ziels lässt ihn fehlgehen.
4. Lkw → „Anhängen“ → Radar-Anhänger; fahren, „Abkoppeln“, Aufbau abwarten. Panzerhaubitze → Feueranforderung, danach Stellungswechsel.
5. Roter Hubschrauber: Flugabwehr feuert, Radar meldet ihn; roter Mörser feuert → Meldung „Artillerieortung“.
6. ELOKA: Meldung „Peilung“; Szenario-Actor `bCommandDelay` an → roter Störsender verlängert den Verzug.
7. Brückenlegepanzer → „Brücke legen“ an den Fluss im Norden; Panzer fahren hinüber; „Brücke aufnehmen“. Minenräumpanzer durchs Minenfeld, Pionierpanzer an eine Panzersperre.
8. Verwundung ist an: Verwundete liegen; Sanitätstrupp stabilisiert, Sanitätsfahrzeug nimmt sie auf und bringt sie zum Verbandsplatz.

## Sichttest Kapitel D Kommandostrukturen

Karte `L_Command_Test` (Blau West, Rot Ost, Ortschaft in der Mitte), Play:
1. Kopfleiste „Planung“: Phasenlinie quer vor dem blauen Bataillon zeichnen (zwei Rechtsklicks), Streifen in Angriffsrichtung (Breite mit Strg+Mausrad), Ziel bei der Ortschaft; Beschriftungen „PL …“ sichtbar; „Löschen“ entfernt eines.
2. Blaues Bataillon im Baum wählen → Angriff (Rechtsklick auf das Ziel): zwei Kompanien gehen in ihren Teilstreifen vor, die dritte folgt als Reserve.
3. Herauszoomen: Zeichen je Zug, Kompanie, Bataillon (blau), erkannte rote Verbände als rote Rauten.
4. Meldungen oben rechts: „… erreicht PL …“, „Feindkontakt“, „Verluste …“, später „Reserve eingesetzt …“.
5. Rotes Bataillon (Führungs-KI): verteidigt zunächst; bei Überlegenheit Angriff auf die schwächste erkannte Gruppe; nach starken Verlusten weicht es aus (Log `Fuehrungs-KI`).
6. Panzerzug wählen → „Unterstellen“ → Rechtsklick auf einen Soldaten einer Kompanie: im Baum unter der Kompanie; „Rückführen“ holt ihn zurück. Zwei Züge → „Kampfgruppe bilden“ → im Baum als Kampfgruppe.
7. Optional: Szenario-Actor mit `bCommandDelay` → Befehle an das Bataillon starten erst nach rund 30 s („unterwegs“).

## Sichttest Kapitel H Strukturen

Karte `L_Settlement_Test` (Fluss im Westen, Dorf im Osten), Play:
1. Gebäude als Quader mit dunklen Fenster-/Türmarken; Mehrfamilienhaus, Kirche, Hallen, Tankstelle, Mauern, Hecken, Zäune, Wald (grün), zwei Brücken.
2. Roter Verband im Dorf besetzt nach einiger Zeit ein Gebäude (Soldaten an den Fenstern in Geschosshöhe).
3. Blauen Zug über die Straßenbrücke schicken; Panzerzug: hält vor der Brücke? (Straßenbrücke 30 t, Panzer 60 t → hält am Ufer); Jeeps fahren hinüber.
4. Blaue Gruppe → „Gebäude besetzen“ → Rechtsklick auf ein Haus: Soldaten gehen zum Eingang und erscheinen an den Fenstern zur Feindseite; Bewegungsbefehl → sie kommen am Eingang heraus.
5. Blaue Gruppe → „Gebäude räumen“ auf ein rot besetztes Haus: Handgranaten, Nahkampf, danach besetzt Blau das Haus.
6. Panzer/Mörser auf ein Haus: wird kleiner (teilweise eingestürzt), dann Trümmerhaufen; Tankstelle explodiert.
7. Pionier → Sprengladung an eine Hauswand: neuer Eingang (Räumen von dort).

## Sichttest Kapitel Zurückgestellte Punkte

Karte `L_Deferred_Test` (Wind 2 m/s nach Osten, Schützenminen erlaubt), Play:
1. **Bauvorschau:** Pioniertrupp (Süden) → „Bauen“ → Graben: Quader folgt der Maus, grün bzw. rot über dem Draht; Strg+Mausrad dreht; Shift+Rechtsklick mehrmals → Grabenlinie; Escape bricht ab.
2. **Rauch:** Zug (Norden) → „Nebelgranate“ nach Osten: graue Wolke wächst, treibt nach Osten, löst sich nach ~40 s auf; Mörsertrupp → „Feuer Nebel“ vor den roten Graben: große Wolke; dahinter kein Beschuss.
3. **Panzer:** Panzerzug wählen, Ziel hinter den Panzern: sie wenden auf der Stelle; über den Draht fahren: Draht verschwindet. Gegen den roten Panzer bzw. die Jeeps: Kanonenschüsse, Jeeps fallen nach einem Treffer, Gewehrfeuer ohne Wirkung; bei Beschuss legt ein Panzer eine Nebelwand.
4. **Minen:** Pioniertrupp → „Panzerminen“ → Vorschau (10 × 20 m) setzen: die Pioniere gehen hin, das Feld erscheint auf der Minimap und füllt sich (Lkw des Logistiktrupps in der Nähe); rote Jeeps hindurch: Auslösung. „Schützenminen“ ebenso, rote Soldaten lösen aus.
5. **Sprengfalle:** Pioniertrupp → „Sprengfalle (Fern)“ an eine Straße, zurückziehen, wenn Rote dort sind → „Zünden“ (Rechtsklick an die Sprengfalle); hinter Nebel: „keine Sicht“.
6. **Pionier-KI (rot, Norden):** nach einiger Zeit ein rotes Minenfeld vor der Stellung (nur für Rot bekannt; erst nach Auslösung auf der blauen Minimap).

## Sichttest Pioniere

Karte `L_Engineering_Test`, Play:
1. Roter Bunker, Gräben, Gebäude, Draht und Panzersperre als Würfel sichtbar; Minenfeld und Sprengfallen unsichtbar.
2. Gruppe mot. auf die Straße (Süden) nach Osten schicken: die Jeeps umfahren die Panzersperre; auf der Strasse detoniert eine Sprengfalle bzw. ein Jeep löst im Minenfeld aus (danach rot auf der Minimap).
3. Pioniertrupp → Zusatzwaffe Sprengladung → Rechtsklick auf die Panzersperre: Sperre fällt, Jeeps fahren gerade.
4. Pioniertrupp → „Gasse räumen“ → Rechtsklick hinter das Minenfeld: grüne Gasse, Jeeps können hindurch.
5. Zug nach Norden: Pioniere erkennen die Sprengfalle (orange Raute) → „Entschärfen“.
6. Pioniertrupp → „Bauen“ → Graben → Rechtsklick: Baustelle wächst; Zug → „Bauen“ → Schützenloch.
7. Mörser/Feueranforderung auf den Bunker: hält; Sprengladung an den Bunker: fällt (flach), Besatzung verwundet.

## Sichttest Logistik

Karte `L_Logistics_Test`, Play:
1. Depot Blau (Würfel mit Beschriftung) und Depot Rot sichtbar, auf der Minimap als Quadrate mit Ladebereich; Panel zeigt die Bestände.
2. Zug gegen die rote Gruppe kämpfen lassen, bis der Baum „Mun …%!“ zeigt; oben links erscheint „Versorgung knapp“.
3. Logistiktrupp wählen → „Versorgen“ → Rechtsklick auf den Zug: Trupp sitzt auf, fährt zum Zug (gelbe Linie auf der Minimap), gibt aus, kehrt zurück; Baum zeigt die Phasen.
4. Transport-Lkw wählen, im Depot „Entladen“, dann „Laden“: Ladung in der Fahrzeugliste ändert sich.
5. Jeep der Gruppe mot. beschädigen (Gefecht) → Instandsetzungstrupp → „Instandsetzen“ → Rechtsklick auf den Jeep.
6. Rote Seite: roter Verband mit wenig Munition wird vom roten Logistiktrupp selbst versorgt; mit eigenen Soldaten im roten Depot (ohne rote Verteidiger) wird es blau.

## Sichttest Korrekturen

Karte `L_Phase2_Sandbox` bzw. `L_FireSupport_Test`, Play:
1. Zug wählen, 40 m geradeaus und während der Fahrt ein Ziel zur Seite: die Formation biegt nach dem Nachfolgerprinzip ab (kein Kreisen um den Führer).
2. Formation wechseln (Linie → Kolonne → Block): kurze Wege, kein Umherirren.
3. Zug „Feuer halten“, eine Gruppe „Feuer frei“ → nur sie schießt; Zug „frei“, dann „halten“ → die Gruppe bleibt „frei“; Gruppe „Übernehmen“ → folgt dem Zug. Baum zeigt „(eigene)“.
4. Befehlsleiste erscheint nur bei Auswahl und zeigt nur Mögliches (z. B. Absitzen nur mit Eingestiegenen, Feueranforderung nur mit erreichbarem Mörser).
5. Reiter „Fahrzeuge“: Zustände, Filter, Klick/Doppelklick.
6. `L_FireSupport_Test`: Beobachtungstrupp → Feueranforderung → in der Zeile „Waffe“ das Feldgeschütz wählen → Rechtsklick: das Geschütz feuert, nicht der Mörser.

## Sichttest Ausrüstung und Spezialisierung

Karte `L_FireSupport_Test` (Content Browser → `/Game/MilSim/Maps`), Play:
1. Minimap unten links: Klick versetzt die Kamera; eigene Einheiten blau, erkannte Gegner rot. *(bestätigt)*
2. Beobachtungstrupp wählen (Tab → Baum) → „Feueranforderung“ → Rechtsklick auf die rote Gruppe hinter der Mauer (+150 m): Rückmeldung „Mörser … übernimmt“, nach ~15 s Aufbau gelbe Abschüsse beim Mörser, grüne Granaten, grüne Einschlag-Zylinder. *(bestätigt)*
3. Dasselbe auf die Gruppe ganz im Osten (+450 m), während der Mörser beschäftigt ist → Feldgeschütz schießt. *(bestätigt)*
4. Leuchtpistole/Signalpistole/Panzerfaust/Sprengladung: Verband mit der Spezialisierung wählen (z. B. eigenes Template auf der Sandbox) → Schaltfläche im Panel → Rechtsklick. *(offen)*
5. HUD-Stärke und Ampel im Baum nach Verlusten. *(bestätigt: „Stärkeanzeige passt“, 2026-10-13)*


## Ton (Block TO, 2026-11-14)

Alles per Skript, keine Handarbeit im Editor:

1. Platzhaltertöne erzeugen: `python -I Scripts/generate_sounds.py` (13 WAV nach `Data/Audio/Placeholder`).
2. Editor schließen, dann einlesen und Katalog anlegen:
   `UnrealEditor-Cmd.exe "D:/MilSimClaude/MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_sound_content.py" -unattended -nopause -nosplash -ddc=InstalledNoZenLocalFallback`
   – legt `/Game/MilSim/Audio/Placeholder/*`, `SA_MilSpatial`, `SC_MilCombat`/`SC_MilVehicles`/`SC_MilUI`,
   `SM_MilVolumes` und `DA_SoundCatalog` an. Ein `Ensure condition failed: Factory` (SoundWave.cpp) im Commandlet ist
   harmlos (kein Tongerät).
3. Der Katalog ist in `Config/DefaultGame.ini` eingetragen (`SoundCatalog=`). Echte Aufnahmen ersetzen später nur die
   Einträge im Katalog (Lizenzregister `Content/MilSim/Credits/CREDITS.md` vorher ausfüllen).

Lautstärken: Startmenü → Einstellungen → Ton (gespeichert in `GameUserSettings.ini`, Abschnitt `MilAudioUserSettings`).
Konsole: `MilSim.Sound.Enabled 0` schaltet den Ton ganz ab (Gegenprobe in Lastfällen).

**Hörtest (offen):** Gefecht starten, nah heranzoomen und weit herauszoomen – nahe Schüsse einzeln, fernes Feuer
als Rauschen aus der Richtung, Explosionen kommen verzögert, Fahrzeuge brummen nach Fahrt, Oberflächenklick leise.

## Soldaten-Animation (Kapitel AN, 2026-11-14)

Alles per Skript:

1. Figur, Bewegungen und Einzelbilder erzeugen (Blender 4.2):
   `D:/Blender/blender.exe -b --factory-startup -P Scripts/Blender/build_soldier_rig.py`
   (Vorschau ohne Ausgabe: `-- --preview [--only=Walk,Run]` -> `Saved/Blender/Rig/*.png`)
2. Editor schließen, dann erst `import_soldier_models.py` (statische Haltungsfiguren), dann `import_soldier_anims.py`
   (Commandlet wie beim Ton, `-ddc=InstalledNoZenLocalFallback`). Legt `/Game/MilSim/Art/Soldiers/Anim/SK_Soldier`
   (+ Skelett), 34 `AS_Soldier_*`, 32 Einzelbilder unter `/Game/MilSim/Art/Soldiers/Frames` und `DA_AnimCatalog` an.
3. Katalog in `Config/DefaultGame.ini` (`AnimCatalog=`). Leer = statische Figuren wie vorher.

Regler (Projekteinstellungen, Graphics|Soldiers): `Anim` (Schwellen, Strecke je Schleife, Dauern), `AnimFrameDistance`
(Einzelbilder bis 300 m), `AnimSkeletonDistance` (Skelett bis 40 m), `MaxAnimSkeletons` (64).

**Sichttest (offen):** Gefecht starten, ganz nah heranzoomen (unter 40 m): Soldaten gehen, laufen, knien, liegen,
kriechen, gehen in Anschlag, schießen mit Rückstoß, laden nach, werfen, zucken bei Treffern, fallen; weiter weg
wechseln bewegte Figuren die Einzelbilder. Bilder ohne Spiel: `sh Scripts/run_gfx.sh "MilSimPerf.Anim.Shots"`.
