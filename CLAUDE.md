# CLAUDE.md – Projektregeln

Diese Datei enthält die dauerhaften Regeln für die Arbeit an diesem Projekt.
Sie gilt in jeder Sitzung. Die Spielbeschreibung steht in `docs/VISION.md`.

## Rolle

Du arbeitest als leitender Unreal-Engine-Entwickler und Softwarearchitekt.
Wir entwickeln schrittweise ein militärisches 3D-Echtzeitstrategiespiel (Sandbox-RTS) in Unreal Engine 5.
Erste Version: Einzelspieler. Architektur muss späteren serverautoritativen Multiplayer ermöglichen.

## Umgebung (ermittelt am 2026-10-10)

- Unreal-Engine-Version: `5.7.4` (CL 51494982)
- Engine-Installation: Launcher-Build
- Engine-Pfad: `D:/UE_5.7`
- Projektname: `MilSim` (Klassenpräfix `Mil`, Module `MilSimCore`, `MilSimGame`, `MilSimTests`)
- Projektpfad: `D:/MilSimClaude` (`D:/MilSimClaude/MilSim.uproject`)
- Betriebssystem: Windows 10
- IDE: Visual Studio 2022 Community 17.14 (`D:/vsccode alles`), MSVC 14.44.35228, Windows SDK 10.0.26100

Wenn ein Wert fehlt oder nicht zur tatsächlichen Installation passt: ermitteln, nicht raten, und den Benutzer informieren.

## Build und Tests

Vor einem Build muss der Unreal Editor geschlossen sein (sonst Konflikte mit Live Coding).

Projektdateien (Visual Studio) erzeugen:

```
"D:\UE_5.7\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -projectfiles -project="D:\MilSimClaude\MilSim.uproject" -game -rocket -progress
```

Build:

```
"D:\UE_5.7\Engine\Build\BatchFiles\Build.bat" MilSimEditor Win64 Development -Project="D:\MilSimClaude\MilSim.uproject" -WaitMutex
```

Automatisierte Tests headless (alle Tests liegen unter `MilSim.*`; der Punkt im Filter schließt die Lasttests `MilSimPerf.*` aus, die separat mit `RunTests MilSimPerf.` laufen):

```
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -ExecCmds="Automation RunTests MilSim." -TestExit="Automation Test Queue Empty" -unattended -nopause -nosplash -NullRHI -log -ReportExportPath="D:\MilSimClaude\Saved\TestReports"
```

- Wenn ein Build möglich ist, führe ihn aus.
- Behebe eigene Compilerfehler, bevor ein Meilenstein als abgeschlossen gilt.
- Ist ein Build wegen fehlender Werkzeuge nicht möglich, sage das ausdrücklich und liefere genaue manuelle Prüfschritte.

## Arbeitsweise

- Arbeite niemals gleichzeitig an allen Systemen. Immer nur ein kleiner, vollständig testbarer Abschnitt.
- Nach jedem Abschnitt muss das Projekt kompilieren und vorhandene Funktionen müssen weiter laufen.
- Keine riesigen, ungetesteten Codeblöcke. Bearbeite die tatsächlichen Projektdateien.
- Gib bei jeder Änderung präzise an, welche Dateien erstellt oder verändert wurden.
- Ändere keine funktionierenden oder vom Benutzer bearbeiteten Systeme unnötig.
- Lösche keine Dateien und führe keine destruktiven Änderungen ohne vorherige Bestätigung durch.
- Arbeite nur an der aktuell freigegebenen Phase (siehe `docs/VISION.md`, Entwicklungsreihenfolge). Keine Phase überspringen.

### Schema für jeden Meilenstein

1. Ziel des Meilensteins
2. Betroffene Dateien und Systeme
3. Architekturentscheidung mit kurzer Begründung
4. Implementierung
5. Notwendige Editor-Schritte
6. Build- und Testanweisungen
7. Erwartetes Ergebnis
8. Bekannte Einschränkungen
9. Nächster sinnvoller Schritt

## Git

- Nach jedem abgeschlossenen, kompilierenden Meilenstein einen Commit vorschlagen bzw. erstellen (nach Freigabe).
- `.gitignore` muss mindestens `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` und IDE-Dateien ausschließen.

### Mehrere Claude-Instanzen (Benutzer 2026-12-01, `docs/CONCEPT_NEXT_STEPS.md` §5)

- Ein Branch, eine Instanz zur Zeit. Eine zweite Instanz arbeitet in einem eigenen Arbeitsordner (git worktree) mit
  eigenem Branch.
- Vor jedem Meilenstein `git log` und `git status` prüfen; sind fremde Commits dazugekommen, zuerst `docs/STATUS.md`
  lesen.
- Belegt-Vermerk: Ganz oben in `docs/STATUS.md` steht während der Arbeit eine Zeile „In Arbeit: <Kapitel>, seit
  <Datum>“; sie wird mit dem Commit des Meilensteins wieder entfernt bzw. fortgeschrieben.
- Lastfälle nur messen, wenn keine andere Instanz baut oder testet (sonst misst man den Rechner).

## Assets und Editor-Schritte

- `.uasset`-Dateien (Data Assets, Input Actions, Maps, Blueprints, Widgets) können nicht direkt als Text erzeugt werden.
- Bevorzugt in dieser Reihenfolge:
  1. Textbasiert lösen, wo sinnvoll (Config-`.ini`, z. B. `DefaultGameplayTags.ini`; Data Tables aus CSV/JSON).
  2. Python-Editor-Skripte, die Assets per Commandlet anlegen (nur wenn das Python-Plugin aktiv ist).
  3. Genaue manuelle Editor-Schritte für den Benutzer, nummeriert und vollständig.
- Behaupte nie, Modelle, Animationen, Sounds oder Effekte erstellt zu haben, die nicht tatsächlich vorhanden sind. Platzhalter klar als Platzhalter kennzeichnen.

## Architekturregeln

- Kernsysteme fast vollständig in C++.
- Blueprints nur für Daten, Konfiguration, Assets, Animationen, Effekte, UI und schnelles Balancing. Keine verteilte Spiellogik in Blueprints.
- Komponenten statt tiefer Vererbung.
- Datengetriebene Definitionen mit Data Assets oder Data Tables.
- Gameplay Tags für Zustände, Kategorien und Fähigkeiten.
- Lose Kopplung über Interfaces, Delegates und Subsysteme.
- Keine unnötigen globalen Singletons.
- Keine hart codierten Einheiten-, Waffen-, Fahrzeugtypen oder Hierarchiegrößen.
- Keine Tick-Funktion pro Objekt, wenn Ereignisse, Timer oder gebündelte Updates ausreichen.
- Trennung zwischen Simulationsdaten, Darstellung und Benutzeroberfläche.
- Simulationsdaten von Anfang an so vom Actor trennen, dass ein späterer Wechsel auf Mass Entity (Phase 3) kein Komplettumbau wird.
- Automatisierte Tests für kritische, unabhängig testbare Systeme.
- Logging (eigene Log-Kategorien) und Debug-Darstellungen für wichtige Simulationssysteme.

## Keine erfundenen APIs

- Prüfe Modulnamen, Header, Build-Abhängigkeiten und Unreal-APIs anhand der tatsächlich installierten Engine-Version.
- Durchsuche dafür bei Bedarf den Engine-Ordner (z. B. `Engine/Source`, `Engine/Plugins/Runtime/MassEntity`, `Engine/Plugins/Runtime/MassGameplay`, `Engine/Plugins/Runtime/StateTree`, `Engine/Plugins/Runtime/ZoneGraph`).
- Mass-Entity-APIs ändern sich zwischen UE5-Versionen deutlich – hier besonders sorgfältig prüfen.

## Performance-Grundsätze

- Ziel langfristig: mehrere Tausend gleichzeitig simulierte Soldaten und Fahrzeuge.
- Datenorientiert denken. Kein vollständiger Character Actor (Skeletal Mesh, AnimBP, Tick, komplexe Navigation) für entfernte Einheiten.
- Stufenweise Simulations- und Darstellungsqualität (Details in `docs/VISION.md`, Abschnitt Massensimulation).
- Messbare Performance-Budgets festlegen und früh mit Belastungstests prüfen.

## Multiplayer-Vorbereitung

Kein Multiplayer implementieren, aber nichts verbauen:

- Stabile IDs statt direkter UI-Abhängigkeit von Actor-Zeigern.
- Klare Trennung von Befehlsanforderung und Befehlsausführung.
- Zustandsänderungen serverautoritativ geeignet gestalten.
- Reproduzierbare Simulation, wo sinnvoll.
- Keine wesentliche Spiellogik ausschließlich in Widgets.
- Lokale Eingaben verändern den Weltzustand nicht direkt, sondern erzeugen Befehlsanforderungen.
- Replizierbare Datenmodelle.
- Spätere Relevanz- und Netzwerk-LOD für große Einheitenzahlen einplanen.
- Dokumentieren, welche Systeme für Multiplayer später erweitert werden müssen (`docs/MULTIPLAYER.md`).

## Dokumentation

- **Übergabe an eine neue Sitzung bzw. einen neuen Rechner (zuerst lesen): `docs/HANDOVER.md`** – Arbeitsregeln des
  Benutzers, Einrichtung samt festen Pfaden in `Scripts/`, Branches/Remote, Startprompt.
- Projektstand und Übergabe (bei jeder neuen Sitzung zuerst lesen): `docs/STATUS.md`
- **Langfristige Spielvision und Versionsplan (Vorgabe des Benutzers 2026-10-24): `docs/VISION_LONGTERM.md`** – drei
  Ebenen (taktisch, operativ, strategisch) auf einem gemeinsamen Zustand, Weltkarte mit Staaten und realer
  Infrastruktur, Bataillon als kleinste Einheit der Weltkarte. Verbindlich für die Planung; begonnen wird sie erst
  nach den laufenden Punkten (Korrekturen und Spielertests, danach Kapitel B See). Ihre Grundsätze gelten aber ab
  sofort: dauerhafte IDs über alle Ebenen, ein Zustand in mehreren Auflösungen (kein zweiter Datenbestand je Ebene),
  datengetrieben ohne staaten- oder einheitenspezifische Sonderwerte im Kerncode, See und Luft außerhalb des
  Gefechtsraums aggregiert, Platzhalter klar gekennzeichnet.
- Grobplanung der nächsten Phasen: `docs/ROADMAP.md` (Phase 4 abgeschlossen: `docs/CONCEPT_PHASE4.md`; Phase 5 abgeschlossen: `docs/CONCEPT_PHASE5.md`; Formationskapitel abgeschlossen: `docs/CONCEPT_FORMATIONS.md`; Taktikkapitel abgeschlossen: `docs/CONCEPT_TACTICS.md`; Nahkampf/Erfahrung abgeschlossen: `docs/CONCEPT_CLOSECOMBAT.md`; Ausrüstung/Spezialisierung abgeschlossen: `docs/CONCEPT_EQUIPMENT.md`; Kapitel Korrekturen abgeschlossen: `docs/CONCEPT_CORRECTIONS.md`; Phase 6 abgeschlossen: `docs/CONCEPT_PHASE6.md`; Pioniere/Feldbefestigung/Sperren abgeschlossen: `docs/CONCEPT_ENGINEERING.md`; Kapitel Leistung abgeschlossen: `docs/CONCEPT_PERFORMANCE_CHAPTER.md`; Zurückgestellte Punkte abgeschlossen: `docs/CONCEPT_DEFERRED.md`; Strukturen abgeschlossen: `docs/CONCEPT_STRUCTURES.md`; Kommandostrukturen abgeschlossen: `docs/CONCEPT_COMMAND.md`; Landstreitkräfte abgeschlossen: `docs/CONCEPT_LAND.md`; Gliederungen abgeschlossen: `docs/CONCEPT_ORGANIZATIONS.md`; Strukturen 2 abgeschlossen: `docs/CONCEPT_STRUCTURES2.md`; Menü umgesetzt: `docs/CONCEPT_MENU.md`; **Menüstruktur mit Startmenü, Gefecht und Weltkarte umgesetzt: `docs/CONCEPT_MENU2.md`** (M2-M1 bis M2-M5, Einstellungen als Platzhalter); **Einheitenpanel abgeschlossen: `docs/CONCEPT_UNITPANEL.md`** (UP-M1 bis UP-M4, Lastfall `MilSimPerf.Panel`; Sichttest offen); **Kapitel Einheitentaktik abgeschlossen** (Tag `unittactics`, UT-M1 bis UT-M12): `docs/CONCEPT_UNITTACTICS.md` (taktisches Profil am Verband, Varianten des Angriffs, Gangarten und Erschöpfung, Blickfeld/Tageszeit/Wetter, Feuerführung, einstellbare Formation mit Vorschau, Verteidigungsvarianten mit Haltebedingungen und Gruppenstellung, Varianten des Ausweichens, Marscharten, neue Befehle Aufklären/Sammeln/Reserve/Sichern auf dem Ring, Rückmeldung an den Spieler mit Dringlichkeit, Flankenreaktion, Verhalten ohne Verbindung, Zusammenhalt, Lastfall UnitTactics); Luftstreitkräfte abgeschlossen: `docs/CONCEPT_AIR.md`; Drohnenabwehr abgeschlossen: `docs/CONCEPT_LAND.md` §10; Weltbau W-M1 bis W-M4 umgesetzt: `docs/CONCEPT_WORLD.md` §11–§13; **Kapitel W abgeschlossen** (Tag `world`, W-M1 bis W-M9, §11–§18: Weltbeschreibung, Weltbauer, Relief, große Karte mit Streaming, Werkzeuge, Generator, Generierung zur Laufzeit, Karteneditor); **Kapitel S abgeschlossen** (Tag `structures3`, S-M1 bis S-M8, `docs/CONCEPT_STRUCTURES3.md` §10–§13: Bauteilsatz, Öffnungen in Sicht und Schuss, Eindringen und Engstellen, Geschosse im Gefecht, Schnittansicht 2.0, Stellungen mit Deckungssektor, Grabenanlagen, sichtbare Schäden, Lastfall Urban3); **Kapitel B See vollstaendig abgeschlossen** (Tag `sea2`, B-M1 bis B-M13; erste Stufe Tag `sea`, `docs/CONCEPT_SEA.md` §11/§12: Küste und Wassertiefe, Kleinfahrzeuge und Anlanden, amphibische Landung, Schiffsschaden mit Wassereinbruch, Flugkörperabwehr, Fregatte und Landungsschiff, Seeminen und Sonar, Lastfall Naval); als Nächstes: weitere Korrekturen und Spielertests, danach zweite Stufe B-M9 bis B-M13 oder die Langfristvision; **Kapitel SL Speichern und Laden abgeschlossen** (Tag `saveload`, SL-M1 bis SL-M5, `docs/CONCEPT_SAVELOAD.md`: Kernzustand, Welt und Szenario, Subsysteme, Oberflaeche, Formatversion und Messwerte); Seestreitkräfte `docs/CONCEPT_SEA.md`; Fahrzeugtypen See/Luft `docs/CONCEPT_SEA.md`, `docs/CONCEPT_AIR.md`; **Kapitel KA Kampf in der Tiefe abgeschlossen** (Tag `combat`, KA-M1 bis KA-M11, `docs/CONCEPT_COMBAT.md` §9/§10: Deckungspunkte in Gebäuden, Teildeckung als Trefferfläche, Gefahrenkarte mit Höhenbändern, Deckungswahl nach Wegkosten; Kampfwert statt Kopfzahl `MilCombatValue.h/.cpp` (Standardschütze = 1,0), Verzögern, Beobachten, Koordination der Nachbarverbände, Feueranforderung gegen Deckung – `DA_OrgAI_Default` hat `DelayTactic` und `ObserveTactic` seit 2026-11-15 über `set_orgai_tactics.py`; KA-C Waffenwirkung noch Konzept); **Kapitel ST Strategie und Lagekarte abgeschlossen** (Tag `strategy`, ST-M1 bis ST-M9, `docs/CONCEPT_STRATEGY.md` §10: Strategie als Daten, Plan und Verteilung nach Kampfwert, Fuehrungsmittel und Vorgaben an die Fuehrungs-KI, Strategiewahl in der Aufstellung, Lagebeurteilung mit Hysterese, Lagekarte im Vollbild (Taste M), Planungsgrafik und „ausfuehren", Lastfall `Strategy` 4,56 / 8,23 ms; Sichttests offen); **KA-C in Arbeit**: KA-M8 (Waffenwirkung C1-C4: Batteriesalve `MilBattery.h`, Vorhalt, Flugabwehr, Fallkurve) und KA-M9 (C5 Raeumen Raum fuer Raum: Feuerwechsel beim Eintritt `MilRoomFight.h`, Sicherung geraeumter Raeume) umgesetzt, `docs/CONCEPT_COMBAT.md` §11; KA-M10 (C6 Brand im Gebaeude: Ausbreitung ueber den Raumgraph `MilRoomFire.h`, Rauch im Treppenhaus, Raeume unbenutzbar, Loeschen durch Pioniere, Befehl `MilSim.Command.Extinguish`) und KA-M11 (Abschluss: Lastfaelle Fight 7,21/12,52, Combined 7,10/13,72, Urban 5,07/8,77, Urban2 6,26/9,87, Armor 9,47/14,06 ms, Tag `combat`) umgesetzt; offen: Sichttests, Untersuchung der Grundlast; Grobkonzept Teilstreitkräfte/Führung/reale Modelle/Menü: `docs/CONCEPT_FORCES.md`; **Kapitel GR Grafik begonnen**: GR-M1 (Austauschpunkt der Darstellung `MilVisual.h`, `MilVisualSet.h`, `UMilVisualSubsystem::Resolve` mit Platzhalter-Rueckfall und Meldung fehlender Inhalte ueber `LogMilSimVisual`, 15 Tags `MilSim.Visual.*`, Einstellung `VisualCatalog`) und GR-M2 (alle 14 Stellen mit `/Engine/BasicShapes` umgestellt – im Spielmodul kennt sie nur noch `MilVisualSubsystem.cpp`; Darstellungskatalog als Daten ueber `Scripts/Python/create_visual_content.py`; Meshes gehoeren **nicht** in Konstruktoren, weil es dort keine Welt und kein Subsystem gibt) und GR-M3 (Platzhalter 2.0: zusammengesetzte Platzhalter aus Grundkoerpern fuer **Soldat und Fahrzeug**, Teileliste als Daten im Darstellungssatz `FMilPlaceholderPart`, Einheitsrahmen als Anteil der Gesamtgroesse, Budgetregel **ein Zeichenaufruf je Paar (Form, Farbgruppe)** in `UMilPlaceholderBodyComponent`, Turm traegt das Rohr; Umfang berichtigt: Baum gehoert zu GR-M5, Gebaeudebauteile zu GR-M6) umgesetzt; Tests gruen, Lastfaelle in der Messstreuung, **Sichttest offen**; GR-M4 (Grafik-Lastfall und Messwerkzeug: `MilGraphicsStats.h`, `UMilGraphicsProbeSubsystem`, `MilSimPerf.Graphics` ueber `Scripts/run_gfx.sh` **mit** Rendering, Konsole `MilSim.Gfx.Measure`; erste Messreihe in `docs/PERFORMANCE.md`: mit Platzhaltern begrenzt der Spiel-Thread, nicht die Grafikkarte) umgesetzt; GR-M11 (Grafikeinstellungen: `FMilGraphicsLevel`, `UMilGraphicsSubsystem`, Stufen Niedrig/Mittel/Hoch als Daten in `GraphicsPresets`, Menue-Abschnitt Bild wirksam, nur Darstellung; Messung je Stufe in `docs/PERFORMANCE.md`) umgesetzt; GR-M5 (Vegetation aus der Landnutzung: Streuung `MilVegetation.h` reproduzierbar und unabhaengig von der Kachelung, `UMilVegetationComponent` auf den nahen Gelaendekacheln ohne Kollision, Regeln `VegetationRules`, Baum aus Stamm und zwei Kegeln, Lastfall `MilSimPerf.GraphicsForest`; nur Darstellung; Sichttest offen) umgesetzt; **Block E Realdaten abgeschlossen** (E-M1 bis E-M7): CSV unter `Data/Real/` (Quellen `Data/Real/SOURCES.md`), Einfuhr `Scripts/Python/import_real_data.py` mit Erben von der Typvorlage, Gliederungen durch Ersetzung, Kraeftekatalog `RealEntries`, Pruefbericht `Saved/Reports/RealData_*.md` mit Kampfwertvergleich, Kennung `FMilRealIdentity Real`, `UMilNationDefinition`, Tags `MilSim.Nation.*`, Umrechnungen `MilRealData.h` (Python ueber `UMilRealDataLibrary`), Nationsschalter im Menue; 3 Nationen x 5 Fahrzeuge plus Infanterie; Panzerung/Durchschlag gekennzeichnete Schaetzungen; **GR-M12 Lizenzanzeige** umgesetzt (`Content/MilSim/Credits/CREDITS.md`, `MilCredits.h`, Startmenue); **Konzept fotorealistische Modelle** als Entwurf: `docs/CONCEPT_MODELS.md` (Kapitel FM, freigegeben 2026-11-12; Pilot Boxer, eigene Tarnmuster; offen: wer modelliert, Fotogrammetrie); **FM-0 bis FM-2 umgesetzt** (Szenenbild `MilSceneLook.h`/`UMilSceneLookSubsystem` mit fester Belichtung, Fotostudio `L_FM_Studio`/`AMilStudioActor`/`MilSimPerf.Studio`; Werkstoffsystem `M_MilVehicle`, `MilVehicleLook.h`, eigene Tarnmuster `Scripts/generate_camo.py`; Grundkoerper und Einlese-Pruefung `MilModelCheck.h`, `UMilModelEditorLibrary`, `import_vehicle_models.py`, Modellmasse `Data/Art/Vehicles/models.csv` getrennt von der Simulation); **FM-3 begonnen:** Pilotmodell Boxer per Blender-Skript `Scripts/Blender/build_boxer.py` (Blender 4.2.23 LTS unter `D:\blender.exe`; im Spiel ueber den Modellkatalog `DA_VehicleModels`, Station drehbar; **FM-4 Teilebaukasten** `Scripts/Blender/milkit.py` + Einzelpruefung `build_parts.py` (27/27); **FM-5** alle 15 realen Fahrzeuge per `build_vehicles.py` und 38 allgemeine Vorlagen per `build_generic.py`/`build_generic2.py`, 37 Schiffe/Flugzeuge per `build_naval_air.py`, F125/OverSnow/RadarTrailer per `build_naval_air.py`/`build_generic2.py`, Pruefung 93/93 (alle Fahrzeugdefinitionen mit Modell), Modellschauen `L_FM_Naval`/`L_FM_Air` (`create_model_shows.py`, Blicke `MilSim.Studio.View`); **Kapitel LA Landschaftsgrafik umgesetzt** (`docs/CONCEPT_LANDSCAPE.md`: Geländefarbe 2.0 `MilTerrainLook.h`, `M_MilTerrain`/`M_MilWater` aus `create_landscape_content.py`, Wasserfläche je Kachel, Gras/Schilf); **Kapitel OG Ortsgenerator umgesetzt** (`docs/CONCEPT_TOWNS.md`: Orte aus Straßenplan `MilTownPlan.h`, `GeneratorTownBuildings`); **Kapitel FX Effekte begonnen** (`docs/CONCEPT_EFFECTS.md`: eigenes Partikelsystem aus Instanzen `MilFx.h`, `UMilFxSubsystem`, Katalog `DA_FxCatalog` aus `create_fx_content.py`; Schüsse, Einschläge, Explosionen, Brand, Wracks, Nebel; offen FX-M6 Lastfall); **Kapitel FW Feldbefestigung 2.0 begonnen** (`docs/CONCEPT_FIELDWORKS.md`: Spieltest sechste Runde K6-1 bis K6-5 umgesetzt; FW-M1 Graben nach Zeichnung mit 3-m-Abschnitten, Eckstücken, einheitlicher Front, flach/tief eingegraben, Grabmaske im Gelände `AMilTerrainActor::SetDig`, Konsole `MilSim.Fw.Trench`; FW-M2 Gräben begehbar (Sohlenhöhe `MilSim::Structure::FloorDrop`, `GetFloorDropAt`, Einrücken in die Grube, Navmesh-Grabenfläche nur die Grube); FW-M3 Bunker Holz/Beton und Kampfstände Schützen/MG/Panzerabwehr je Holz/Beton (0,8 m eingegraben), Gut Beton `MilSim.Supply.Concrete` über `BuildSupply`, Konsole `MilSim.Fw.Positions`; FW-M4 Einbau in Gräben `SnapToTrench`/`StartBuildAttached` (hinein, darüber, davor, dahinter mit Verbindungsgraben und Abzweig), Stirnwände `LineEnd`, Konsole `MilSim.Fw.Attach`; FW-M5 Bunker/Unterstand eingegraben mit Eingangsgraben `PlanEntrance`, besetzbar wie Gebäude `IsOccupiable`/`FindOccupiableAt` (Scharten = Window-Plätze, Innenplätze verdeckt), Schnittansicht `SetRoofCut` mit Modell `<Definition>_Cut`; FW-M6 Tunnel `bTunnel`/`FMilTunnelState`/`StartTunnelTransit` aus Bewegen und Besetzen, Einsturz über `MinBlastDamage`, Konsole `MilSim.Fw.Tunnel`; Kapitel FW Teil B abgeschlossen, unterirdische Räume zurückgestellt; Spieltest siebte Runde K7-1 bis K7-5 umgesetzt (§5a): Grabennetz `MilTrenchMesh.h` mit Gehrung je Linie, Einbau-Modelle `_In/_Door<Shallow|Deep>`, Ladungen `MilSim::Shell::ChargeSpeed`, Höhenrichtteile SPG/MLRS/Mörserträger; **Blender-Modelle kommen in Unreal an Y gespiegelt an** - Y-Lagen in Daten (Eingänge, Plätze) in Unreal-Koordinaten angeben); **Kapitel GK Grabenkampf und FU Feuerunterstützung begonnen** (`docs/CONCEPT_TRENCHWARFARE.md`, Spieltest 2026-11-14; FU-M1 Panel Feuerunterstützung `SMilFireSupportPanel` (Taste J): Panelbefehle `MilSim.Command.FireSupport`/`CeaseFire`/`AirStrike` ohne Einheiten gültig (`MilSim::Commands::IsPanelType`), `RequestFireMission(..., bDirect)` ohne Rufweite, `GetAllFireSupport`, `CeaseFire`, Vorgabevorrat Luftunterstützung `DefaultAirSupport*` in den Einstellungen; Feuerschaltflächen nicht mehr in der Befehlsleiste; GK-M1 Graben als Bauwerk: Zuordnung, Sohle und Einrücken über die Linie `TrenchLocal`/`InTrenchPiece`/`TrenchLineFloorDrop`, Graben besetzen `StartOccupyTrench` mit Plätzen `TrenchPosts` alle 2,5 m; GK-M4 `SnapToTrenchLine` an jeder Stelle der Linie, offene Kampfstände `FightPos*Open` (`fight_pos_open`, `--gk4`), angebaute Kampfstände beim Graben besetzen mitbesetzt, Bauwerke mit Scharten auch dahinter zur Front mit geknicktem Verbindungsgraben; GK-M5 Tunnelenden `SnapTunnelEnd`/`SameTunnelEnd`/`DescribeTunnelLine`; GK-M2 Platzarten `EMilTrenchPost`, Befehle `TrenchCover`/`TrenchReady`/`TrenchReverse`; GK-M3 Abschnitte `SectionOwner` (10 m), `StartTrenchAssault`/`UpdateTrenchAssaults`, Abriegeln `StartTrenchBlock`; Kapitel GK abgeschlossen; Abrundung: `CaptureTrenchState`/`RestoreTrenchState`, KI `TrenchOccupyRange`/`TrenchAssaultRange`, Fahrzeugabzeichen `M_MilFactionMarker`; `import_structure_models.py` legt Modelle mit ausgeschalteten Eckpunktfarben neu an; Fahrzeuge halten bei Steckenbleiben nahe am Ziel `StallSeconds`); **Zweiter Teil 2026-11-15:** Grundlast untersucht (drei Einsparungen, `docs/PERFORMANCE.md`), Quellen der realen Fahrzeuge per Websuche (`Data/Real`, Abruf im Feld `source`), sieben weitere Modelle (Marder, Fuchs, Eagle V, HX58, NH90, Gepard, Tunguska - 110 Modelle), Animation um Nahkampf/Schanzen/Erste Hilfe/Auf- und Absitzen erweitert (39 Bewegungen; `import_soldier_anims.py` loescht die Figur vor dem Einlesen - Import ueber Bestehendes wechselte den Massstab); **Nachgezogen 2026-11-15:** Mech-Lastfall ohne Regression (Rechnerlast, `docs/PERFORMANCE.md`), Mündungsfeuer an der Waffe (Knochen `muzzle`), zehn weitere reale Fahrzeuge USA/Russland (`build_vehicles3.py`); **Kapitel AN Soldaten-Animation abgeschlossen** (Tag `animation`, `docs/CONCEPT_ANIMATION.md` §7: `MilAnim.h` Zustand/Phase/Einmalbewegungen, `build_soldier_rig.py` 19 Knochen und 34 Bewegungen, `import_soldier_anims.py` + `DA_AnimCatalog`, `UMilSoldierAnimInstance` ohne Animations-Blueprint, Einzelbilder mittel, Skelett nur bis 40 m/64; Blender-Skelette mit `FBX_SCALE_ALL` ausgeben; Sichttest offen); **Block TO Ton abgeschlossen** (Tag `audio`, `docs/CONCEPT_CONTENT.md` §6.5: `MilSound.h`, `UMilSoundSubsystem` mit Stimmenbudget, Schalllaufzeit, Gefechtslärm-Bett und Motoren mit Gruppenbildung, `UMilAudioSubsystem` mit Lautstärken im Einstellungsmenü, Katalog `DA_SoundCatalog` aus `Scripts/generate_sounds.py` + `create_sound_content.py` (Platzhalter-WAV statt MetaSounds), Gegenprobe `MilSim.Sound.Enabled 0`; Hörtest offen); **Kapitel BR Brücken umgesetzt** (`docs/CONCEPT_BRIDGES.md`: BR-M1 Spannweite, BR-M2 Höhe, BR-M3 Modelle je Art samt eingestürztem Zustand `<Definition>_Destroyed`, BR-M4 Befehle `DemolishBridge`/`RepairBridge`, Hinweis am Mauszeiger, Neuplanung `ReplanAroundBridge`; Sichttest offen), Rotoren drehen; Vegetation (`build_vegetation.py`), 24 Bauwerke und Nachschublager (`build_structures.py`), Soldatenfiguren je Haltung (`build_soldiers.py`, FM-6 Vorstufe ohne Animation); Unreal-Laeufe mit `-ddc=InstalledNoZenLocalFallback` (Zen-Dienst zeitweise nicht erreichbar); 500 gemischt 94-98 Bilder/s, billiger als Platzhalter; offen: Entscheidungspunkt/Sichttest); Befehlsleisten getrennt (allgemein rechts unter dem Baum, einheitenspezifisch unten; Tabelle `MilCommandBarLayout.h`); Lastfall `MilSimPerf.World.Mech_5000` 137 -> 11,9 ms (Strassen-Abfrage mit Raster der Teilstuecke); Mech auf der Stress-Karte untersucht: 9,7-9,8 ms statt 7,4-8,5 durch ein anderes Gefecht (mehr Schuesse und Befehle seit KA/UT), Moral-Abfrage verkleinert - Mech-Budget vom Benutzer angepasst auf Mittel ≤ 10,5 / p99 ≤ 16 ms; ausserhalb des Kapitels seit 2026-11-09: Aufstellung in zwei Linien, Pionier-Lkw, Depot-Werkzeug W-M10, Wegfindung ueber lange Strecken (Navmesh um die Rufer, Verfeinerung der Grobwege `MilRouteRefine.h`) - siehe `docs/STATUS.md`; **Inhalte: Realdaten, Grafik und Ton – Konzept erstellt 2026-11-05: `docs/CONCEPT_CONTENT.md`** (Blöcke E Realdaten E-M1 bis E-M7, GR Grafik GR-M1 bis GR-M10, TO Ton TO-M1 bis TO-M7; je Block Stufe 1 = Gerüst, Einfuhrweg, Austauschpunkte und Platzhalter 2.0 ohne fremde Inhalte, Stufe 2 = echte Modelle, Texturen und Tonaufnahmen; noch **nicht freigegeben**, offene Entscheidungen in §10)
- **Kapitel NU USA und Russland abgeschlossen** (NU-M1 bis NU-M7, `docs/CONCEPT_NATIONAL_USA_RUS.md`: Rollentabellen,
  Ersetzung durch alle Ebenen, Teilstreitkraft `MilSim.Service.MarineCorps`, Aufklärung, Heer, Marine, Luftwaffe; Modelle
  `Scripts/Blender/build_vehicles5.py` bis `build_vehicles9.py`).
- **Kapitel TA Tarnung abgeschlossen** (TA-M1 bis TA-M3, TA-M5 bis TA-M7, `docs/CONCEPT_CAMOUFLAGE.md`: Signatur,
  Befehl Tarnen, Wald verdeckt, Stufen Entdeckt/Erkannt/Identifiziert, Lastfall `Conceal`); TA-M4 Wärme verschoben in
  Kapitel NA.
- **Kapitel NA Nachtsicht, Wärme und Nachtkampf abgeschlossen** (NA-M1 bis NA-M7, `docs/CONCEPT_NIGHT.md`:
  `EMilNightDevice` in `FMilPerceptionParams`, Wärmesignatur `FMilVehicleState::Heat`, Mündungsfeuer/Leuchtkugel,
  Befehl `MilSim.Command.Lights`, Feuerdisziplin und Leuchtkugeln der KI, Mondlauf, Bildfilter Taste L, Lastfall
  `Night`; Daten `Scripts/Python/set_night_devices.py`, Spalte `night_device` in `soldiers.csv`).
- **Kapitel AU Ausbildung abgeschlossen** (`docs/CONCEPT_TRAINING.md`: `MilTraining.h`, Fragment `FMilUnitTraining`,
  `DA_Training_Default` aus `Scripts/Python/create_training_content.py`, `StartCraftLevel`/`StartPhysicalLevel`,
  Spalten `craft_training`/`physical_training` in `soldiers.csv`; Treffsicherheit liegt im Handwerk, die Streuung der
  Erfahrungsstufen ist 1,0). **Kapitel G** (§5): Körper wächst durch Fußmarsch (`PhysicalPoints`, Schwellen,
  `PhysicalGain`). Nach `create_training_content.py` immer `import_real_data.py` erneut ausführen – sonst
  verlieren die NE-Soldaten ihre Ausgangsstufen.
- **Kapitel NP Ukraine und Polen begonnen** (`docs/CONCEPT_NATIONAL_UKR_POL.md`, Auftrag 2026-12-09): NP-M1
  umgesetzt. Alle Daten kommen aus `Scripts/make_np_data.py` (Zeilen „Kapitel NP“). Danach erst `import_real_data.py`,
  dann `import_vehicle_models.py`. Die Modelle baut `Scripts/Blender/build_vehicles12.py`. Der Generator nutzt
  `make_nation_data.py` nur als Bibliothek und überschreibt keine NE-/NV-Zeilen.
- **Kapitel NV Nationen vervollständigen abgeschlossen** (`docs/CONCEPT_NATIONAL_COMPLETE.md`, Auftrag 2026-12-06): NV-M1/NV-M2
  Luftverteidigung aller sechs Staaten aus `Scripts/make_nv_data.py` (Zeilen „Kapitel NV“; danach `add_nv_orgs.py` einmal,
  dann `import_real_data.py`), Modelle `Scripts/Blender/build_vehicles11.py`. Startgeräte mit Zuweisung wirken bis zur
  Radarreichweite (`GetAirCoverageRange`). **`make_nation_data.py` nicht mehr ohne Abgleich ausführen** – es überschreibt
  inzwischen von Hand bzw. per KG-S2 nachgetragene Werte; läuft es doch, danach `make_nv_data.py`. NV-M3 (2026-12-07): Führung, Fernmelde, EloKa, Kleindrohnen national (Drohnen in `aircraft.csv`). NV-M4: Pioniere national. NV-M5: Artillerieortung, Werkstatt, Geschütze, leichte Fahrzeuge national (Radaranhänger bleibt allgemein). NV-M6: fehlende Gliederungen (`Scripts/Python/add_nv6_orgs.py` einmal vor `import_real_data.py`; Panzerbrigade, Luftlande, Panzerregiment, Kampfhubschrauberzug/-staffel). NV-M7 Abschluss.
- **Kapitel NE Großbritannien, China, Frankreich abgeschlossen** (`docs/CONCEPT_NATIONAL_GBR_CHN_FRA.md`: alle Daten
  der drei Staaten aus dem Generator `Scripts/make_nation_data.py` (danach `import_real_data.py`), Modelle
  `Scripts/Blender/build_vehicles10.py`; Gliederungen gespiegelt aus den US-Gliederungen). **Kapitel NR** (§6):
  Unterstützungsfahrzeuge, Tandemrotor-Socket `Rotor_1`, Gliederungsnamen `Scripts/nation_org_names.py`, Werte belegt
  (Tabelle `CHECKED`).
- **Inhalte (Realdaten, Grafik, Ton): `docs/CONCEPT_CONTENT.md`** – einziges Konzept für den Import realer
  Fahrzeug-/Soldatenwerte (CSV nach `Data/Real/`), für die Darstellung (Häuser, Vegetation, Bauwerke, Soldaten,
  Fahrzeuge über `UMilVisualSet` und `UMilVisualSubsystem::Resolve`) und für den Ton (`UMilSoundSubsystem` mit
  Stimmenbudget, Zusammenfassung und Schalllaufzeit). Darin auch die Grenze: Datenwege, Austauschpunkte,
  Platzhalter, Budgets und Tests sind machbar – Modelle, Texturen, Animationen und Tonaufnahmen nicht.
- **Gefechtsschnittstelle Weltkarte ↔ Gefecht (verbindlich für alle Arbeitsstränge, 2026-11-19):**
  `docs/CONCEPT_BATTLE_INTERFACE.md` – Vertragstypen nur im Modul `MilSimContract`, neue Felder nur additiv,
  Bedeutungsänderung = neue Schemaversion mit Migration; Referenzdateien `Data/Battle/Examples/`. Ein neues Feld
  braucht einen Eintrag in `StripAdditiveDefaults` (`MilBattleContract.cpp`), sonst bricht die Prüfsumme alter
  Dokumente. GS-M3 bis GS-M6 auf diesem Branch: `UMilBattleSubsystem` (§14); `weltkarte` hat eine eigene Fassung.
- Performance-Budgets und Messwerte: `docs/PERFORMANCE.md`
  (Stichproben-Profiler für Lastfälle: `-dpcvars=MilSim.Perf.Sample=1`, Bericht `Saved/Benchmarks/Samples_*.md`)
- Architektur: `docs/ARCHITECTURE.md`
- Editor-Einrichtung: `docs/EDITOR_SETUP.md`
- Multiplayer-Notizen: `docs/MULTIPLAYER.md`
- Diese Dokumente bei jeder relevanten Änderung aktualisieren.
