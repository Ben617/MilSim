# CONCEPT_SAVELOAD.md – Kapitel SL: Speichern und Laden

Stand: 2026-10-26. **SL-M1 abgeschlossen**, SL-M2 als Naechstes. Reihenfolge: Der Benutzer hat am 2026-10-26 entschieden, Speichern und
Laden **vor** der Weltkarte anzugehen (`docs/VISION_LONGTERM.md`: dort Version 0.3.0 → 0.4.0; in der alten
Roadmap stand es als P7-M3 ganz am Ende).

## 1. Warum zuerst

- Ohne verlässliches Speichern gibt es **keine Kampagne und keine persistente Weltkarte** – die ganze
  Langfristvision hängt daran.
- Es nützt **sofort**: Spieltests fangen heute jedes Mal bei null an.
- Es zwingt dazu, den Zustand **vollständig** zu fassen – genau das, was der Übergang Weltkarte ↔ Gefecht später
  ebenfalls braucht (Vision §2: ein Zustand, mehrere Auflösungen).

## 2. Was gespeichert werden muss

| Gruppe | Inhalt | Bemerkung |
|---|---|---|
| Einheiten | `FMilUnitStore` (Identität, Lage, Bewegung, Befehlszustand, Gesundheit, Moral, Munition, Erfahrung, Haltung, Formationsplatz) | Felder sind bereits `UPROPERTY(SaveGame)` |
| Fahrzeuge | `FMilVehicleStore` (Identität, Lage, Bewegung, Zustand, Zonen, Besatzung, Ladung) | dito |
| Gliederung | `FMilOrganizationModel` (Knoten, Unterstellung, Formationen, Aufträge) | dito |
| Welt | Weltbeschreibung bzw. Startwert und Generatorparameter | eine erzeugte Welt lässt sich aus dem Startwert **wiederherstellen** statt speichern |
| Szenario | Aufstellung, Seiten, Räume, Optionen, Siegbedingung, verstrichene Zeit | |
| Subsysteme | Pioniere (Bauwerke, Minenfelder, Besetzer), Logistik (Depots, Aufträge), See (Wassereinbruch, Minen an Bord), Befehle und Aufträge, Nebel, Brand | je Subsystem ein eigener Abschnitt |
| Kopfdaten | **Formatversion**, Zeitpunkt, Kartenname, Spielstandname, Zahl der Einheiten | Version von Anfang an, sonst wird jede spätere Änderung zur Bruchstelle |

## 3. Grundsätze

- **Dauerhafte IDs** bleiben erhalten; nach dem Laden werden die ID→Index-Tabellen neu aufgebaut und die
  ID-Allokatoren über `ReserveUpTo` nachgezogen, damit neue IDs nicht kollidieren.
- **Ein Zustand, kein zweiter Datenbestand**: Gespeichert wird genau das, was die Simulation führt; nichts wird
  beim Laden neu erfunden (keine Einheit entsteht doppelt, keine Munition kommt zurück).
- **Versioniertes Format** mit Migration: Ein Spielstand nennt seine Version; unbekannte neuere Versionen werden
  abgelehnt, ältere wo möglich übernommen.
- **Reproduzierbar statt gespeichert**, wo es geht: Eine erzeugte Welt wird aus Startwert und Parametern neu
  gebaut – das spart ein Vielfaches an Dateigröße (ein Höhenfeld der großen Karte hat 135 000 Stützstellen).
- **Prüfbar**: Jeder Meilenstein bekommt einen Rundlauf-Test (speichern → verändern → laden → vergleichen).

## 4. Meilensteine

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| SL-M1 Kernzustand ✔ | `UMilSaveGame` mit Kopfdaten und Version, Einheiten, Fahrzeuge und Gliederung speichern und laden; ID-Tabellen und Allokatoren nachziehen | Test `MilSim.Game.Integration.SaveLoadCore` grün: Rundlauf mit 46 Einheiten, 2 Fahrzeugen, 16 Verbänden |
| SL-M2 Welt und Szenario | Karte, Weltbeschreibung bzw. Startwert, Aufstellung, Räume, Optionen, Siegbedingung, verstrichene Zeit | Test: Spielstand auf einer erzeugten Welt, nach dem Laden dieselbe Karte |
| SL-M3 Subsysteme | Pioniere, Logistik, See, Befehle/Aufträge, Nebel und Brand | Test: Bauwerke, Minenfelder, Depots und laufende Aufträge überleben |
| SL-M4 Oberfläche | „Speichern" und „Spiel laden" im Pausemenü und im Hauptmenü, Liste der Spielstände, Autospeichern | Sichttest: Gefecht speichern, beenden, laden, weiterspielen |
| SL-M5 Abschluss | Formatversion und Migration, Grenzen und Leistung (Dateigröße, Dauer), Doku | Tag `saveload` |

## 4a. Umgesetzt in SL-M1

- `Source/MilSimGame/Public|Private/MilSaveGame.h/.cpp`: `UMilSaveGame` (Formatversion 1, Kopfdaten, Archive für
  Einheitenspeicher und Gliederung, Fahrzeuge einzeln als `FMilSavedVehicle`) und `UMilSaveSubsystem` mit
  `CreateSnapshot`, `SaveToSlot`, `ApplySnapshot`, `LoadFromSlot`, `SlotExists`, `DeleteSlot`.
- Serialisierung über `SerializeTaggedProperties` mit `ArIsSaveGame = true` – es wandert also genau das in den
  Spielstand, was `UPROPERTY(SaveGame)` trägt.
- `FMilUnitStore::RebuildAfterLoad()`: ID→Index-Tabelle neu, `IdAllocator.ReserveUpTo`, vorherige Lage gleichziehen.
  Dazu ein **Sicherheitsnetz**: Jedes parallele Feld wird auf die Länge von `Identities` gebracht und eine Warnung
  ins Protokoll geschrieben, falls es kürzer ankam. Beim ersten Testlauf war genau das der Absturzgrund –
  `Experience`, `Secondary`, `WeaponStats` und `Stats` waren nicht als speicherbar markiert und kamen leer zurück.
  Sie tragen jetzt `UPROPERTY(SaveGame)`.
- `FMilVehicleStore::AddLoaded(...)`: hängt ein Fahrzeug mit vorgegebener Kennung an, statt eine neue zu vergeben.

**Noch nicht im Spielstand** (SL-M2/SL-M3): Welt und Karte, Szenario und verstrichene Zeit, die Subsysteme
(Pioniere, Logistik, See, Befehle, Nebel, Brand), Darstellung. Ein Stand lädt derzeit nur in die Karte, die schon
offen ist.

## 5. Entscheidungen des Benutzers (2026-10-26)

1. **Umfang:** nur das **laufende Gefecht**. Die Kampagne der Langfristvision bekommt später einen eigenen Rahmen,
   der einen Gefechtsstand einschließt – kein zweiter Datenbestand, sondern eine Hülle darum.
2. **Autospeichern:** **nur vor dem Beenden** eines Gefechts, kein Takt alle paar Minuten. Der Autostand liegt auf
   einem eigenen Platz und überschreibt keinen Handstand (SL-M4).
3. **Zahl der Spielstände:** **beliebig viele benannte Stände**; die Liste im Menü wächst, die Autostände stehen
   getrennt davon (SL-M4).
4. **Zeitpunkt:** **jederzeit**, auch mitten im Gefecht. Der Stand wird am **Taktende** gezogen, also zwischen zwei
   Simulationsschritten, damit kein halb ausgeführter Schritt im Spielstand landet.
