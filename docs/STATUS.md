# STATUS.md – Projektstand und Übergabe

**Zweck:** Mit diesem Dokument kann eine neue Sitzung (neues Kontextfenster) ohne Vorwissen weiterarbeiten.
Zuerst lesen: `CLAUDE.md` (Regeln) → dieses Dokument → `docs/ROADMAP.md` (nächste Phasen) → bei Bedarf `docs/ARCHITECTURE.md` (Details je System) und `docs/VISION.md` (Spielbeschreibung).

Stand: **2026-10-11, Phase 4 abgeschlossen** (Tag `phase-4`) – P4-M0 (schnelle Kamera), P4-M1 (Auftragsmodell), P4-M2 (Hierarchie/Führung), P4-M3 (Formationen), P4-M4 (Kontextbefehle), P4-M5 (Befehlsketten), P4-M6 (Moral/Unterdrückung), P4-M7 (Deckung/Feuerdisziplin), P4-M8 (KI ausgebaut), P4-M9 (Lastfall Assault, Abnahme). Sichttest des Benutzers bestanden („passt soweit“); danach Spieltempo-Schalter ergänzt (0 · 0,5 · 1 · 2 · 6). Formationen sollen später noch angepasst/erweitert werden (für jetzt ausreichend). **Phase 5 läuft** (freigegeben, `docs/CONCEPT_PHASE5.md`): P5-M0 (Leistungsreserve), P5-M1 (Wahrnehmung: Sicht-/Wirkweite, Hören, Kontakte), P5-M2 (Fahrzeugspeicher, Daten, Jeep, Auswahl), P5-M3 (Besatzung: Ein-/Aussteigen, Sitzwechsel, Nachrücken), P5-M4 (Bodenbewegung, Untergrund, Kraftstoff, Lärm, Fahrzeug-Navmesh) umgesetzt. Nächster Meilenstein: **P5-M5 Fahrzeugkampf** (nach Freigabe/Sichttest).

---

## 1. Kurzüberblick

Militärisches Sandbox-RTS in **Unreal Engine 5.7.4** (Launcher, `D:\UE_5.7`), Projekt `D:\MilSimClaude\MilSim.uproject`, C++-Kern, Platzhaltergrafik.
Spielbar (PIE): Sandbox-Karte, blauer Zug (28 Soldaten, Spieler) gegen rote Gruppe (9 Soldaten, KI); RTS-Kamera, Auswahl mit Ebenenwechsel, Kontrollgruppen, Kontextbefehle und Aufträge, Befehlsketten, Formationen, Haltungen, Feuergefecht mit Feuerdisziplin, Moral/Unterdrückung, Deckung, angreifende/patrouillierende Gegner-KI, Debug-Panel. Stress-Karte `L_Phase3_Stress` mit Lastszenarien bis 5 000 Soldaten (`MilSim.Bench.*`), Darstellungs-/Simulations-LOD, aggregierte ferne Verbände.

| Phase | Stand | Tag |
|---|---|---|
| 1 – Technisches Fundament | abgeschlossen (M0–M8) | `phase-1` |
| 2 – Infanterie-Vertikalschnitt | abgeschlossen (P2-M1 … P2-M8, inkl. P2-M7b) | `phase-2` |
| 3 – Skalierung | abgeschlossen (P3-M1 … P3-M7), Budgets erfüllt (`docs/PERFORMANCE.md`) | `phase-3` |
| 4 – Organisation und Taktik | abgeschlossen (P4-M0 … P4-M9), Budgets gehalten (`docs/CONCEPT_PHASE4.md`, `docs/PERFORMANCE.md`) | `phase-4` |

Tests: **88 Automation-Tests** (`MilSim.*`, ~7 min), davon 27 Ende-zu-Ende-Tests im PIE, plus **29 Lasttests** (`MilSimPerf.*`, ~4 min). Alle grün, Build ohne Warnungen. Wichtig: Filter `RunTests MilSim.` **mit Punkt**.

## 2. Architektur in 10 Sätzen

1. **Simulation ≠ Darstellung:** Der gesamte Einheitenzustand liegt in `FMilUnitStore` (parallele Arrays = spätere Mass-Fragmente) im `UMilUnitSubsystem`; Actors (`AMilUnitRepresentationActor`) sind transiente Platzhalter-Darstellung.
2. **Fester Takt:** `UMilSimulationSubsystem` tickt als Einziges, 20 Hz. Reihenfolge je Schritt: vorherige Transforms sichern → Befehle + Auftragsstatus → Formationszuordnung → Simulations-LOD/Aggregation → Pfadbewegung → Formationsfolgen (navmesh-geprüft) → Abstandshaltung → Kampf → Moral → Deckung/Gefahrenkarte → Verbands-KI → Raumraster. Darstellung interpoliert je Frame.
3. **Befehle:** Eingaben und KI erzeugen `FMilCommandRequest` (nur IDs/Tags/Werte) → `UMilCommandSubsystem::SubmitRequest` prüft und reiht ein → Ausführung am Schrittbeginn. Späterer Server-RPC-Punkt.
4. **Core vs. Game:** `MilSimCore` = reine Logik ohne Welt (testbar): IDs, Hierarchie, Formationen, Bewegung, Ballistik, Waffen, Haltung, KI-Entscheidung. `MilSimGame` = Subsysteme, Navigation, Traces, Eingabe, UI.
5. **Hierarchie:** `FMilOrganizationModel` (Baum, Zyklusschutz, Ebenenregeln, Befehlshaber, Aufträge, Formation, `bIndependent`).
6. **Formationen:** Anker/Versatz-Modell über die ganze Hierarchie (Elemente = Soldaten und Untereinheiten); nur Wurzelanker laufen Pfade, Folger halten ihren Platz, nehmen bei Hindernissen Umwege.
7. **Kampf:** Treffer analytisch gegen Körperzylinder aus Simulationsdaten; Umgebung verdeckt per WorldStatic-Trace; Sofortstrahl bzw. Geschoss-Datensatz ab Grenzentfernung; reproduzierbarer Zufall je Einheit.
8. **KI:** Zustandsautomat je oberstem Verband (Halten/Patrouille/Gefecht/Angriff/Unterstützung/Ausweichen) als reine Funktion; erteilt Aufträge über denselben Befehlsweg wie der Spieler.
11. **Taktik (Phase 4):** Aufträge mit Status/Ergebnis (`UMilOrderSubsystem`), Befehlsketten nach Doktrin (`MilTactics`), Kontextbefehle, Führernachfolge, Moral/Unterdrückung (`UMilMoraleSubsystem`), Deckungspunkte und Gefahrenkarte (`UMilCoverSubsystem`), Feuerdisziplin.
9. **Daten:** Einheiten, Waffen, Hierarchieebenen, Organisations-Templates, Formationen, KI-Parameter als Data Assets (per Python-Skript erzeugt); Zustände/Kategorien als Gameplay Tags (`MilSim.*`).
10. **Skalierung (Phase 3):** Messstatistik je Abschnitt (`FMilSimProfiler`), Darstellungs-LOD (Actor-Pool nah, ISM fern), Simulations-LOD nach Gefechtsrelevanz (kameraunabhängig), aggregierte Verbände, Gruppen-/Segmentraster, Freiraum-Cache für Navmesh-Prüfungen; Mass Entity geprüft und bewusst **nicht** übernommen (Entscheidung B, `PERFORMANCE.md`).

## 3. Module und wichtigste Dateien

| Modul | Wichtigste Dateien |
|---|---|
| `MilSimCore` | Phase 4: `MilOrder`, `MilContextCommand`, `MilLeadership`, `MilTactics` (+ `UMilDoctrineDefinition`), `MilMorale`, `MilCover`; Phase 3: `MilSimProfiler`, `MilRepresentationLOD`, `MilSimLOD`, `MilAggregate`; `MilIds`, `MilUnitData` (Fragmente), `MilCombatData`, `MilPosture`, `MilUnitStore`, `MilOrganizationModel`, `MilOrgInstantiation`, `MilFormation` (Blockplanung), `MilFormationLayout` (Anker/Versatz), `MilMovement` (Step, FollowStep, ResolveSeparation), `MilBallistics`, `MilWeaponCycle`, `MilCommandTypes`, `MilOrgAI`, `MilSelection`, `MilControlGroups`, `MilSimClock`, `MilSpatialGrid`, Definitionen (`MilUnitDefinition`, `MilWeaponDefinition`, `MilEchelonDefinition`, `MilOrgTemplate`, `MilFormationDefinition`), `MilGameplayTags` |
| `MilSimGame` | Phase 4: `MilOrderSubsystem`, `MilMoraleSubsystem`, `MilCoverSubsystem`, `MilBenchmarkScenarioActor`; Phase 3: `MilBenchmarkSubsystem`, `MilSimLODSubsystem`, `MilAggregationSubsystem`, `MilNavClearanceSubsystem`, `MilNavigationUtils`, `MilSimProfiling`; Subsysteme `MilSimulationSubsystem`, `MilUnitSubsystem`, `MilOrganizationSubsystem`, `MilCommandSubsystem`, `MilMovementSubsystem`, `MilFormationSubsystem`, `MilCombatSubsystem`, `MilOrgAISubsystem`, `MilRepresentationSubsystem`; `MilPlayerController`, `MilInputSet` (Eingabe in C++), `MilRtsCameraPawn`, `MilSelectionComponent`, `MilHUD`, `SMilOrgTreePanel` (privat), `MilScenarioSpawner`, `MilSimSettings`, `MilGameMode` |
| `MilSimEditor` | `MilSimEditorLibrary` (NavMeshBoundsVolume anlegen, Navigation bauen – aus Python aufrufbar) |
| `MilSimTests` | 50 Testdateien, `MilTestHelpers.h` (CVars Kampf/KI ein/aus), Mass-Prototyp `MilMassPrototype.h` (nur Tests) |
| Inhalte | `Scripts/Python/create_phase1_content.py` erzeugt alles unter `/Game/MilSim/Data/*` und beide Karten (`L_Phase1_Test` für Tests, `L_Phase2_Sandbox` = Startkarte); `create_phase3_content.py` die Stress-Karte `L_Phase3_Stress` (2,4 km) mit Szenario-Actor; `create_phase4_content.py` Kompanie-/Bataillons-Templates, Formationen Staffel/Doppelkolonne, Doktrinen |

## 4. Arbeitsweise (bewährt)

- **Ablauf je Meilenstein** nach `CLAUDE.md`: Plan → Freigabe → Umsetzung → Build → Tests → Doku → Commit. Der Benutzer gibt mit „ok“ frei; Entscheidungen mit echten Alternativen per Rückfrage klären.
- **Kleine, testbare Schritte;** reine Logik zuerst in Core mit Unit-Test, dann Anbindung im Spielmodul, dann PIE-Ende-zu-Ende-Test.
- **Größere Mehrfach-Änderungen** über Python-Patchskripte im Scratchpad (`edit(path, [(alt, neu), ...])` mit `assert alt in s`). Lange Bash-Heredocs scheitern; PowerShell-`Replace` scheitert gelegentlich an Zeilenenden → dann Edit-Werkzeug.
- **Engine-APIs vor Nutzung im Engine-Quelltext prüfen** (`D:\UE_5.7\Engine\Source`, `...\Plugins`). Bewährt: grep nach Signatur.
- **Fehlersuche:** bei fehlschlagenden PIE-Tests zuerst Diagnose-Ausgabe in den Test einbauen (Positionen, Zustände, Navmesh-Abfragen), dann Ursache beheben – nicht raten.
- **Doku je Meilenstein:** `ARCHITECTURE.md` (Abschnitt + Testtabelle), `EDITOR_SETUP.md` (Tasten/Assets), `MULTIPLAYER.md` bei Relevanz, dieses Dokument bei Phasenwechsel.
- **Antworten an den Benutzer auf Deutsch**, nach dem Meilenstein-Schema; ehrlich über Nicht-Geprüftes (Optik/Bedienung prüft der Benutzer im Sichttest).

## 5. Befehle

Editor muss für Builds geschlossen sein (sonst „Unable to build while Live Coding is active“ → Benutzer bitten, den Editor zu schließen; nie selbst beenden).

```
"D:\UE_5.7\Engine\Build\BatchFiles\Build.bat" MilSimEditor Win64 Development -Project="D:\MilSimClaude\MilSim.uproject" -WaitMutex
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -ExecCmds="Automation RunTests MilSim." -TestExit="Automation Test Queue Empty" -unattended -nopause -nosplash -NullRHI -log -ReportExportPath="D:\MilSimClaude\Saved\TestReports"
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -run=pythonscript -script="D:/MilSimClaude/Scripts/Python/create_phase1_content.py" -unattended -nopause -nosplash
(ebenso create_phase3_content.py fuer die Stress-Karte, create_phase4_content.py fuer Kompanie/Bataillon, create_phase5_content.py fuer Jeep/Gruppe mot.; Reihenfolge 1 -> 3 -> 4 -> 5)
"D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\MilSimClaude\MilSim.uproject" -game -NullRHI -unattended -nosplash -nopause -ExecCmds="MilSim.Debug.DumpOrgs,quit" -log
```

- Lasttests (~4 min): dieselbe Zeile mit `RunTests MilSimPerf.` und `-ReportExportPath=...\Saved\TestReports\Perf`; Messberichte unter `Saved/Benchmarks` (siehe `docs/PERFORMANCE.md`). Der Filter `MilSim.` (mit Punkt) ist nötig, weil die Suche Teilzeichenketten vergleicht.
- Testergebnis: `Saved/TestReports/index.json` (Felder `succeeded`, `failed`, je Test `entries` mit Fehlermeldungen). Einzelne Tests: `Automation RunTests MilSim.Game.Integration.GroupMove+MilSim.Core.Avoidance`.
- Log: `Saved/Logs/MilSim.log` – wird von jedem Editor-/Spiellauf überschrieben (Testlog vor dem Headless-Spiellauf auswerten).
- Clean-Build: `Clean.bat` mit denselben Argumenten, dann `Build.bat`.

## 6. Stolperfallen (gelernt)

| Thema | Erkenntnis |
|---|---|
| Live Coding | Build bricht ab, wenn der Editor offen ist. |
| F1–F4 | Im Editor-PIE Ansichtsmodi → Formationen liegen auf dem Ziffernblock. |
| Escape | Beendet im PIE die Sitzung; Escape-Funktionen im Standalone testen. |
| Navmesh im PIE | Nach Kartenwechsel im Editor kopierte PIE einen leeren Navmesh → `bRebuildNavigationOnBeginPlay` (Neubau beim Spielstart, ~0,1–0,3 s); Navmesh zusätzlich in den Karten gespeichert (`BuildNavigation`). |
| Python-Volumes | `spawn_actor_from_class` legt Volumes ohne Brush an → `UMilSimEditorLibrary::CreateNavMeshBoundsVolume`. |
| Python-Namen | `UBlueprintGameplayTagLibrary` heißt in Python `unreal.GameplayTagLibrary`; Gameplay Tags per `tag.import_text('(TagName="...")')`. |
| Mapping Context 5.7 | API umgebaut (DefaultKeyMappings) → Eingabe in C++ (`UMilInputSet`), nicht als Asset. |
| UENUM | braucht `.generated.h`; reine `enum class` ohne Reflection, wenn nicht nötig. |
| Gleitkomma | Zeitabläufe (Haltungswechsel, Nachladen) enden mit Toleranz `UE_KINDA_SMALL_NUMBER`; Tests mit binär exakten Werten (z. B. 1/64 s). |
| PIE-Tests | Kampf/KI per `MilTest::SetCombatEnabled/SetAIEnabled` steuern; Gefecht startet sonst sofort. Fremde Aktionen (Eigenbeschuss) machen Tests unzuverlässig → betroffene Seite „Feuer halten“. |
| Determinismus | Schrittgebundene Takte (KI-Entscheidung, LOD-Staffelung) zählen ab Weltstart; für reproduzierbare Szenarien `UMilSimulationSubsystem::ResetStepPhase()` beim Szenariostart aufrufen (Benchmark tut das). |
| Testfilter | `RunTests MilSim` (ohne Punkt) startet auch die Lasttests `MilSimPerf.*` (Teilzeichenkette). |
| Git Bash | Pfade wie `/Game/...` in Kommandozeilen werden umgeschrieben → `MSYS_NO_PATHCONV=1` voranstellen. |
| Messrauschen | Lastläufe streuen ±10 %; nur Läufe derselben Sitzung vergleichen. |
| Löschbefehle | `Remove-Item` mit ungewöhnlichen Pfaden wird von der Sicherheitsprüfung blockiert; Berichte werden ohnehin überschrieben. |
| Hierarchie-Ereignisse | `OnHierarchyChanged` feuert bei jeder Befehlskette mehrfach → Empfänger nur markieren und gebündelt reagieren (Panel baute sonst je Ereignis neu: 745 ms Spitze). |
| KI-Befehle | wirken wie Spielerbefehle erst im nächsten Schritt (eingereiht) → in Tests nach dem Zustandswechsel 1–2 Schritte warten. |
| Aufträge im Test | `FindLastOrderOfOrg` liefert nur **beendete** Aufträge; laufende über `FindOrder(OrderState.CurrentCommand)`. |
| Takt-Tests | 0,05 s ist nicht binär exakt → Schrittzahlen über Frame-Summen mit ±1 prüfen. |
| Navmesh-Agenten | Zwei Agenten (Infanterie Standard, Fahrzeug) in `DefaultEngine.ini`; beide werden beim Spielstart gebaut. `GetDefaultNavDataInstance` bleibt Infanterie; Fahrzeuge über `FindPathForAgent`. |
| `UPhysicalMaterial` | liegt im Modul `PhysicsCore` (Abhängigkeit im Spielmodul). |
| Header-Includes | `FGameplayTag` in Headern → `GameplayTagContainer.h`; `FOverlapResult` → `Engine/OverlapResult.h`. |

## 7. Git

- Lokales Repo, **kein Remote** (Benutzerwunsch). Branch `master`. Git LFS für `*.uasset`/`*.umap`.
- Identität lokal: `Ben617 <benjamin.feyer@mailbox.org>` (seit P2-M1). Commits M0–M8 tragen noch `Benjamin Feyer <benjamin.feyer@unibw.de>` – **offen**, ob umgeschrieben wird (Benutzer: „wird später gelöst, vielleicht bleibt das auch“).
- Tags: `phase-1` … `phase-4`. Commit je Meilenstein mit Präfix `Mx:`/`P2-Mx:` und Co-Authored-By-Zeile.

## 8. Offene Punkte und bekannte Grenzen (Ende Phase 4)

- **Formationen** später überarbeiten/erweitern (Benutzerwunsch; derzeit ausreichend).
- Spieltempo x6 bei mehreren Tausend Soldaten kostet Bildrate (6-fache Simulationslast je Sekunde); kein automatisches Herunterregeln.
- Platzhaltergrafik (Zylinder, Canvas-HUD, Slate-Panel); Animationen für Knien/Liegen fehlen in den Engine-Vorlagen.
- Keine Trefferzonen/Rüstung/Durchschlag; Geschosse ohne Fallkurve.
- KI: Stärkevergleich nur nach Kopfzahl (keine Bewaffnung/Moral/Deckung), Unterstützung nur auf die Gefahrenkarte der eigenen Fraktion, Patrouille vier feste Punkte; keine Verbandsübergreifende Koordination.
- Deckung nur an statischen Hindernissen (keine Gebäude-Innenräume, keine Höhenlagen); Gefahrenkarte 2D.
- GPU-Kosten nur per Sichttest bestätigt (5 000 Soldaten „funktioniert gut“), keine Messwerte; aggregierte Soldaten gleiten an Hindernissen (nur fern vom Gegner); Freiraum-Cache nur 2D (flache Karten).

## 9. Nächster Schritt

**Phase 5 – Fahrzeuge:** Konzept `docs/CONCEPT_PHASE5.md` (Entscheidungen §8; Annahmen zu Nr. 6 und 8 vom Benutzer zu bestätigen). Start mit P5-M0 (Leistungsreserve) nach „ok“.

**Startprompt für die nächste Sitzung:**

```
Lies CLAUDE.md, docs/STATUS.md und docs/ROADMAP.md. Phase 4 ist abgeschlossen (Tag phase-4).
Lies docs/CONCEPT_PHASE5.md. Phase 5 ist freigegeben; arbeite an P5-M<n> nach dem Schema aus CLAUDE.md.
```

Kurzprompt für spätere Meilensteine:

```
Lies CLAUDE.md und docs/STATUS.md. Aktueller Stand: Phase <N>, Meilenstein <M> (<Kurzbeschreibung>).
Arbeite nur an diesem Meilenstein nach dem Schema aus CLAUDE.md. Baue und teste am Ende.
```
