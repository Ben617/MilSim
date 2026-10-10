# ARCHITECTURE.md – Architekturübersicht

Stand: Phase 1, Meilenstein M7 (Debug-UI). Wird mit jedem Meilenstein fortgeschrieben.

## Module

| Modul | Typ | Abhängigkeiten | Inhalt |
|---|---|---|---|
| `MilSimCore` | Runtime | Core, CoreUObject, Engine, GameplayTags | Reine Simulationsdaten und -logik: IDs, Definitionen, Hierarchiemodell, Befehlstypen, Validierung. `Engine` nur für `UPrimaryDataAsset` (GameplayTags hängt ohnehin öffentlich davon ab). **Regel:** keine `UWorld`, keine Actors, keine Komponenten – ohne Welt testbar. |
| `MilSimGame` | Runtime (primäres Spielmodul) | Engine, InputCore, EnhancedInput, GameplayTags, MilSimCore | Welt-Subsysteme, Darstellung (Actors), Kamera, Eingabe, Auswahl, Debug-UI. |
| `MilSimEditor` | Editor | UnrealEd, NavigationSystem | Editor-Hilfen für Python-Skripte (`UMilSimEditorLibrary`, z. B. NavMeshBoundsVolume mit Brush anlegen). |
| `MilSimTests` | Editor | MilSimCore, MilSimGame, UnrealEd, NavigationSystem | Automation-Tests unter `MilSim.*`, inkl. PIE-Integrationstest. |

## Log-Kategorien

Definiert in `MilSimCore/Public/MilSimLog.h`: `LogMilSim`, `LogMilSimOrg`, `LogMilSimCommand`, `LogMilSimMovement`, `LogMilSimSelection`.

## Kern-Datenmodell (M1, `MilSimCore`)

| Datei | Inhalt |
|---|---|
| `MilIds.h` | `FMilUnitId`, `FMilOrgId`, `FMilCommandId` (uint32, 0 = ungültig, nie wiederverwendet), `FMilIdAllocator` |
| `MilGameplayTags.h/.cpp` | Native Tags nur für im Code ausgewertete Werte: `MilSim.Command.{Move,MoveFast,Stop}`, `MilSim.UnitState.{Idle,Moving}`, Wurzeln `MilSim.Echelon`, `MilSim.Faction` |
| `Config/DefaultGameplayTags.ini` | Datengetriebene Tags: `MilSim.Echelon.*` (Soldier … Army), `MilSim.Faction.*`, `MilSim.UnitCategory.*`, `MilSim.Role.*`, `MilSim.OrgStatus.*` |
| `MilUnitData.h` | Laufzeitzustand als flache Structs = spätere Mass-Fragmente: `FMilUnitIdentity`, `FMilUnitTransform`, `FMilUnitMovement`, `FMilUnitOrderState` |
| `MilUnitDefinition.h` | `UMilUnitDefinition` (PrimaryDataAsset) mit `FMilUnitStats` (= späteres Const-Shared-Fragment) |
| `MilEchelonDefinition.h` | `UMilEchelonDefinition`: Ebenen-Tag, Name, Rang, erlaubte Unterebenen → `BuildRules()` |
| `MilOrgTemplate.h` | `UMilOrgTemplate`: Ebene, Einheiten-Slots (Definition, Rolle, Anzahl, Befehlshaber), Unterverbände (Template, Anzahl) |
| `MilOrganizationModel.h` | `FMilOrganizationModel`: Baum aus `FMilOrgNode`, Zyklusschutz, Ebenenregeln, Einheit in max. einer Organisation, Befehlshaber immer im eigenen Teilbaum, stabile Reihenfolge |
| `MilOrgInstantiation.h` | `MilSim::InstantiateOrgTemplate()`: rekursiver Aufbau aus Template; Einheitenerzeugung per Callback (entkoppelt vom Einheiten-Subsystem), Tiefenschutz gegen zyklische Templates |

Primary-Asset-Typen: `MilUnitDefinition`, `MilEchelonDefinition`, `MilOrgTemplate` (Registrierung im Asset Manager folgt mit den ersten Assets in M2).

`MilUnitStore.h` (M2): `FMilUnitStore` – parallele dichte Arrays (Identity, Transform, Movement, OrderState, Stats), ID→Index-Map, Entfernen per Swap (nur IDs stabil). Basis für gebündelte Systeme und späteren Mass-Umstieg.

## Welt-Systeme (M2, `MilSimGame`)

```
AMilScenarioSpawner (Karte, BeginPlay, nur Authority)
        │ SpawnFromTemplate
        ▼
UMilOrganizationSubsystem ── FMilOrganizationModel (Hierarchie)
        │ CreateUnit (Callback aus InstantiateOrgTemplate)
        ▼
UMilUnitSubsystem ── FMilUnitStore (einzige Wahrheit über Einheitenzustand)
        │ OnUnitCreated / OnUnitRemoved
        ▼
UMilRepresentationSubsystem (Tickable) ── AMilUnitRepresentationActor (Platzhalter, kein Tick)
        überträgt Transforms gebündelt 1×/Frame
```

| Klasse | Aufgabe |
|---|---|
| `UMilSimSettings` | DeveloperSettings (DefaultGame.ini): Ebenendefinitionen, Darstellungsklasse, Fraktionsfarben |
| `UMilUnitSubsystem` | WorldSubsystem, besitzt `FMilUnitStore`, Delegates für Erzeugen/Entfernen |
| `UMilOrganizationSubsystem` | WorldSubsystem, besitzt Hierarchie, lädt Ebenenregeln, erzeugt Verbände (Phase 1: Rasteraufstellung), Konsole `MilSim.Debug.DumpOrgs` |
| `UMilRepresentationSubsystem` | Erzeugt/entfernt Darstellungs-Actors (transient), schreibt Transforms nur bei Änderung. Ansatzpunkt für Darstellungs-LOD in Phase 3 |
| `AMilUnitRepresentationActor` | Zylinder (Platzhalter) in Fraktionsfarbe, nur Visibility-Trace-Kollision, kennt nur seine `FMilUnitId` |
| `AMilScenarioSpawner` | Platzierbarer Startpunkt: Template, Fraktion, Abstand |
| `AMilGameMode` | Standard-GameMode: `AMilRtsCameraPawn` + `AMilPlayerController` |

## Steuerung (M3, `MilSimGame`)

| Klasse | Aufgabe |
|---|---|
| `UMilInputSet` | Input Actions + Mapping Context, zur Laufzeit in C++ aufgebaut (Entscheidung: Mapping-Context-API in 5.7 geändert → C++ compilergeprüft statt Python-Assets; später durch Assets für Tastenbelegung ersetzbar) |
| `AMilPlayerController` | Maus sichtbar, GameAndUI, bindet Aktionen; verändert keinen Weltzustand |
| `AMilRtsCameraPawn` | Fokuspunkt am Boden (WorldStatic-Trace), Federarm mit Neigung/Zoom; Eingaben werden gesammelt und einmal pro Frame angewendet |
| `MilRtsCameraMath.h` | Reine Kamera-Mathematik (Zoom, Schwenkrichtung, Rand-Scrollen, Grenzen), getestet |

## Auswahl (M4)

| Klasse | Aufgabe |
|---|---|
| `MilSelection.h` (Core) | `FMilSelectionSet` (eindeutig, stabile Reihenfolge, Modi Replace/Add/Remove), Bildschirm-Hilfsfunktionen (Rechteck, Klick vs. Rahmen, Treffer im Rechteck, nächster Kandidat) |
| `UMilSelectionComponent` | Am PlayerController. Klick: Visibility-Trace auf Darstellung → ID, sonst nächste **projizierte Simulationsposition** in Toleranz. Rahmen: projiziert Simulationspositionen (nicht Actors), nur eigene Fraktion. Entfernt gelöschte Einheiten automatisch. Delegate `OnSelectionChanged` |
| `AMilHUD` | Canvas: Auswahlrahmen, Eckwinkel um ausgewählte Einheiten, Zähler (Platzhalter-Optik) |
| `UMilSimSettings::DefaultPlayerFaction` | Fraktion des lokalen Spielers (Phase 1: Blau) |

Auswahl ist reiner lokaler Zustand und wird nicht repliziert; Befehle übertragen später nur IDs.

## Kontrollgruppen (M5)

| Klasse | Aufgabe |
|---|---|
| `MilControlGroups.h` (Core) | `FMilControlGroups` (10 Gruppen, Einheit darf in mehreren Gruppen sein), `FMilDoubleTapDetector` |
| `FMilUnitStore::ComputeCentroid` | Mittelpunkt von Einheiten (Kamerafokus) |
| `UMilSelectionComponent` | hält die Gruppen (lokal), entfernt gelöschte Einheiten auch aus Gruppen |
| `AMilPlayerController` | Strg+Zahl speichern, Shift+Zahl ergänzen, Zahl abrufen, Doppeldruck/Leertaste fokussiert Kamera |

## Befehle und Bewegung (M6)

```
Rechtsklick (PlayerController)
   │ FMilCommandRequest {Fraktion, Typ-Tag, Einheiten-IDs, Ziel}      ← spaeter Server-RPC
   ▼
UMilCommandSubsystem::SubmitRequest
   │ MilSim::Commands::Validate  (eigene Fraktion, existierend, Typ, Ziel)
   │ MilSim::Formation::PlanGroupMove (Blickrichtung, Blockformation, kreuzungsarme Zuordnung)
   │ Navigationspfad je Einheit (UNavigationSystemV1, Rueckfall: direkte Linie)
   │ schreibt FMilUnitPath / OrderState / DesiredSpeed (= langsamste Einheit der Gruppe)
   ▼
UMilMovementSubsystem::Tick → MilSim::Movement::Step (gebuendelt ueber alle Einheiten)
   │ OnUnitMovementFinished
   ▼
UMilCommandSubsystem: Befehl abgeschlossen, wenn alle Einheiten angekommen sind
```

| Klasse/Datei | Aufgabe |
|---|---|
| `MilCommandTypes.h` (Core) | `FMilCommandRequest`, `FMilCommandResult`, `EMilCommandRejectReason`, `Validate()` |
| `MilFormation.h` (Core) | Blocklayout (Front ≈ 2× Tiefe), Formationsplätze, deterministische Zuordnung, `PlanGroupMove()` |
| `MilMovement.h` (Core) | `Step()`: exaktes Folgen der Wegpunkte ohne Überschießen, Drehung begrenzt, Abschlussmeldung — späterer Mass-Prozessor |
| `FMilUnitPath` (Core) | Wegpunkte je Einheit (neues Array im `FMilUnitStore`) |
| `UMilCommandSubsystem` | Einziger Befehlseingang, verwaltet aktive Befehle, löst Einheiten bei neuem Befehl/Stopp/Entfernen vom alten Befehl |
| `UMilMovementSubsystem` | Tickable, ruft `Step()`, meldet Ankünfte; CVar `MilSim.Debug.ShowPaths` |
| `UMilSimSettings::FormationSpacing` | Abstand der Formationsplätze (Standard 250 cm) |

Unterstützte Befehle Phase 1: `MilSim.Command.Move`, `.MoveFast`, `.Stop`.

Aufträge an Organisationen: Umfasst ein Befehl alle Einheiten einer Organisation (inkl. Untereinheiten), erhält sie den Befehl als `CurrentCommand` (`FMilOrganizationModel::FindOrgsFullyCovered`). Endet der Befehl, wird er bei allen Organisationen entfernt (`ClearCommand`).
Navigation: `RuntimeGeneration=Dynamic` (DefaultEngine.ini), NavMeshBoundsVolume 200×200 m in der Testkarte.

Alle Subsysteme existieren nur in Game/PIE-Welten.

## Debug-UI (M7)

| Klasse | Aufgabe |
|---|---|
| `SMilOrgTreePanel` (Slate, privat) | Baum der Organisationshierarchie (Name, Ebene, Fraktion, Soldatenzahl, Auftrag), Hervorhebung ausgewählter Verbände (grün = vollständig, gelb = teilweise), Detailbereich zur Auswahl (Einheit, Rolle, Verband als Pfad, Auftrag, Zustand, „Befehle ausführbar“) |
| `AMilPlayerController` | erzeugt das Panel als Viewport-Widget (Container klick-durchlässig), Tab blendet es ein/aus |
| `UMilOrganizationSubsystem` | `OnHierarchyChanged` (Baum neu aufbauen), Ebenendefinitionen nachschlagen, Verbandspfad |
| `UMilSelectionComponent::SelectOrganization` | Klick im Baum wählt alle Einheiten des Verbandes |

Das Panel liest ausschließlich Zustand (Subsysteme) und löst Auswahl über die Auswahlkomponente aus — keine Spiellogik im Widget. Texte werden über Slate-Attribute je Frame gelesen (für Phase-1-Größen ausreichend; bei großen Verbänden später ereignisbasiert/gecacht).

## Tests

| Testpfad | Prüft |
|---|---|
| `MilSim.Smoke.ModulesLoaded` | Module geladen |
| `MilSim.Core.Ids.Allocator` | Eindeutigkeit, Reservierung, Hash |
| `MilSim.Core.Organization.CommandCoverage` | Vollständig abgedeckte Organisationen (leere Teilbäume, Vorordnung), Auftrag setzen/löschen |
| `MilSim.Core.Organization.*` | Hierarchie, Zyklusschutz, Ebenenregeln, Einheiten/Befehlshaber, Entfernen von Teilbäumen, Template-Instanziierung inkl. fehlerhafter Templates, Einheitenzählung |
| `MilSim.Core.UnitStore.AddRemove` | Parallele Arrays, Swap-Entfernen, ID-Stabilität |
| `MilSim.Core.Commands.Validate` | Fraktionsfilter, Duplikate, unbekannte IDs/Typen, ungültiges Ziel |
| `MilSim.Core.Commands.Formation` | Layout, Plätze (Abstand, Zentrierung, vorne), Zuordnung links/rechts/vorne/hinten, Determinismus, Gruppenplan |
| `MilSim.Core.Movement.Step` | Teilschritt, Ecke ohne Verlust, Ankunft ohne Überschießen, Idle, keine Doppelmeldung |
| `MilSim.Game.Integration.GroupMove` | **Ende-zu-Ende im PIE:** Karte, Navmesh, Befehl über Subsystem, Zug trägt Auftrag, 28 Einheiten erreichen Formationsplätze (Mitte, Mindestabstand, Idle), Auftrag danach entfernt |
| `MilSim.Core.ControlGroups.*` | Zuweisen/Ergänzen/Entfernen, Doppeldruck-Erkennung |
| `MilSim.Core.UnitStore.Centroid` | Mittelpunkt, unbekannte IDs |
| `MilSim.Core.Selection.*` | Auswahlmodi, Duplikate, Rechteck-/Klicklogik, Sichtbarkeit |
| `MilSim.Game.Camera.Math` | Zoomgrenzen/-symmetrie, Schwenkrichtung je Yaw, Rand-Scrollen, Bewegungsgrenzen |

## Leitprinzipien (Phase 1)

1. **Simulationszustand liegt in Subsystemen, nicht in Actors.** Einheitenzustand wird als Fragment-ähnliche Structs in dichten Arrays gehalten (ID → Index). Actors sind reine Darstellung und kennen nur ihre `FMilUnitId`. → In Phase 3 werden die Structs zu `FMassFragment`s (UE 5.7: `MassEntityElementTypes.h`, Engine-Modul `MassEntity`).
2. **Gebündelte Updates** statt Tick pro Einheit (späterer Mass-Prozessor).
3. **Auswahl, UI und Befehle arbeiten mit IDs.** Auswahlrahmen projiziert Simulationspositionen, nicht Actors.
4. **Eingabe erzeugt nur Befehlsanforderungen** (`FMilCommandRequest`), ausgeführt über einen einzigen Eingang im Befehlssubsystem (späterer Server-RPC-Punkt).
5. **Datengetrieben:** Einheiten, Hierarchieebenen und Organisations-Templates als Data Assets; Zustände/Kategorien als Gameplay Tags (`MilSim.*`).

## Ordnerstruktur

```
MilSim.uproject
Config/            Default*.ini (inkl. DefaultGameplayTags.ini)
Source/            MilSim.Target.cs, MilSimEditor.Target.cs, MilSimCore/, MilSimGame/, MilSimTests/
Content/MilSim/    Data/, Input/, Maps/, Placeholder/ (ab M2)
Scripts/Python/    Editor-Skripte zur Asset-Erzeugung (ab M2)
docs/              VISION, ARCHITECTURE, EDITOR_SETUP, MULTIPLAYER
```
