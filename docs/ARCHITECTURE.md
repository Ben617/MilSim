# ARCHITECTURE.md – Architekturübersicht

Stand: Phase 1, Meilenstein M0 (Projektgerüst). Wird mit jedem Meilenstein fortgeschrieben.

## Module

| Modul | Typ | Abhängigkeiten | Inhalt |
|---|---|---|---|
| `MilSimCore` | Runtime | Core, CoreUObject, GameplayTags | Reine Simulationsdaten und -logik: IDs, Definitionen, Hierarchiemodell, Befehlstypen, Validierung. **Keine** Abhängigkeit von `Engine` – ohne Welt testbar. |
| `MilSimGame` | Runtime (primäres Spielmodul) | Engine, InputCore, EnhancedInput, GameplayTags, MilSimCore | Welt-Subsysteme, Darstellung (Actors), Kamera, Eingabe, Auswahl, Debug-UI. |
| `MilSimTests` | Editor | MilSimCore, MilSimGame | Automation-Tests unter `MilSim.*`. |

## Log-Kategorien

Definiert in `MilSimCore/Public/MilSimLog.h`: `LogMilSim`, `LogMilSimOrg`, `LogMilSimCommand`, `LogMilSimMovement`, `LogMilSimSelection`.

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
