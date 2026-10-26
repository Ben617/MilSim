# CONCEPT_SAVELOAD.md – Kapitel SL: Speichern und Laden

Stand: 2026-10-26. **Kapitel abgeschlossen** (Tag `saveload`, SL-M1 bis SL-M5). Reihenfolge: Der Benutzer hat am 2026-10-26 entschieden, Speichern und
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
| SL-M2 Welt und Szenario ✔ | Karte, Weltbeschreibung bzw. Startwert, Aufstellung, Räume, Optionen, Siegbedingung, verstrichene Zeit | Test: Spielstand auf einer erzeugten Welt, nach dem Laden dieselbe Karte |
| SL-M3 Subsysteme ✔ | Pioniere, Logistik, See, Befehle/Aufträge, Nebel und Brand | Test: Bauwerke, Minenfelder, Depots und laufende Aufträge überleben |
| SL-M4 Oberfläche ✔ | „Speichern" und „Spiel laden" im Pausemenü und im Hauptmenü, Liste der Spielstände, Autospeichern | Sichttest: Gefecht speichern, beenden, laden, weiterspielen |
| SL-M5 Abschluss ✔ | Formatversion und Migration, Grenzen und Leistung (Dateigröße, Dauer), Doku | Tag `saveload` |

## 4a. Was umgesetzt ist

### SL-M1 Kernzustand
- `Source/MilSimGame/Public|Private/MilSaveGame.h/.cpp`: `UMilSaveGame` (Formatversion, Kopfdaten) und
  `UMilSaveSubsystem` mit `CreateSnapshot`, `SaveToSlot`, `ApplySnapshot`, `LoadFromSlot`, `SlotExists`,
  `DeleteSlot`.
- Serialisierung über `SerializeTaggedProperties` mit `ArIsSaveGame = true` – es wandert also genau das in den
  Spielstand, was `UPROPERTY(SaveGame)` trägt.
- `FMilUnitStore::RebuildAfterLoad()`: ID→Index-Tabelle neu, `IdAllocator.ReserveUpTo`, vorherige Lage
  gleichziehen. Dazu ein **Sicherheitsnetz**: Jedes parallele Feld wird auf die Länge von `Identities` gebracht
  und eine Warnung ins Protokoll geschrieben, falls es kürzer ankam. Beim ersten Testlauf war genau das der
  Absturzgrund – `Experience`, `Secondary`, `WeaponStats` und `Stats` waren nicht als speicherbar markiert.
- `FMilVehicleStore::AddLoaded(...)`: hängt ein Fahrzeug mit vorgegebener Kennung an.

### SL-M2 Welt und Szenario
- Aufstellung (`FMilScenarioSetup`) als JSON im Stand: Karte, Seiten und Kräfte, Optionen, Siegbedingung,
  Startwert und Parameter der Welt.
- `UMilScenarioSubsystem::CaptureState/RestoreState`: verstrichene Zeit, Siegstand, Anfangsstärken, oberste
  Verbände je Seite, Aufstellungsräume.
- Welt: Liegt die Beschreibung als Asset vor, genügt ihr Pfad. Eine zur Laufzeit erzeugte oder im Karteneditor
  **bearbeitete** Beschreibung wandert gepackt in den Stand – aus dem Startwert allein wäre sie nach einer
  Bearbeitung nicht zurückzuholen.
- Kartenpaket ohne das Präfix der Editor-Vorschau (`UEDPIE_0_`), damit ein im Editor gezogener Stand zur
  selben Karte im fertigen Spiel passt.
- **Speichern am Taktende**: `RequestSave` merkt vor, das Simulationssubsystem schreibt den Stand am Ende des
  nächsten vollständigen Schritts – kein halb ausgeführter Schritt im Spielstand.
- Schrittzähler der Simulation im Stand, damit die Staffelung des Simulations-LOD nach dem Laden dieselbe ist.

### SL-M3 Subsysteme
Die Subsysteme führen ihren Zustand in Strukturen ohne Reflexion (Actor-Zeiger, verschachtelte Hilfstypen).
Für den Spielstand gibt es deshalb je Art eine reflektierte Entsprechung in `MilSaveGame.h`; jedes Subsystem
schreibt sie in `CaptureState` und baut daraus in `RestoreState` seinen Zustand **samt Darstellung** wieder auf.

| Subsystem | Im Spielstand |
|---|---|
| Pioniere | Bauwerke und Feldbefestigungen (Definition, Ort, Zustand, Mauerbrüche, Schadensstufe, stehende Geschosse, Brand), Minenfelder mit Gassen und Bekanntheit, Sprengfallen |
| Logistik | Depots mit Name, Fraktion, Ort, Ladebereich und Bestand |
| See | Schiffe: Wassereinbruch, Leckabwehr, Besatzung, Minen an Bord, getaucht, Schiffbrüchige |
| Aufträge | laufende Aufträge mit Einheiten, Verbänden, Status, Zeit und Abbruchbedingungen; die Befehlskennungen werden über `ReserveCommandIds` nachgezogen |

### SL-M4 Oberfläche
- Pausemenü: „Spiel speichern" (benannter Stand mit Zeitstempel) und „Spiel laden" mit Liste.
- Hauptmenü: der Ladebildschirm zeigt **Spielstände** und darunter die Aufstellungen.
- `UMilGameInstance::LoadGame`: öffnet die Karte des Stands und merkt ihn vor; `AMilGameMode::StartPlay` wendet
  ihn an, sobald die Karte steht. Deshalb braucht ein Stand keine Aufstellung – er bringt alles mit.
- **Autospeichern nur vor dem Beenden** (Entscheidung des Benutzers): vor der Rückkehr ins Menü und vor dem
  Beenden, auf einem eigenen Platz (`Auto_Letztes`), der keinen Handstand überschreibt.
- `UMilSaveSubsystem::ListSlots()` liefert die Stände mit Kopfdaten, neueste zuerst.

### SL-M5 Abschluss
- **Formatversion**: Ein neuerer Stand wird abgelehnt, ein älterer über `UMilSaveGame::Migrate()` gehoben. Das
  trägt, weil der Kern über `SerializeTaggedProperties` läuft – Felder stehen mit Namen und Typ im Archiv,
  unbekannte werden übersprungen, fehlende behalten ihren Standardwert. Nur eine Änderung, die mehr braucht
  (umbenanntes oder umgedeutetes Feld), kommt in `Migrate()` dazu und erhöht die Version.
- **Gepackter Kern**: Tagged Properties schreiben die Feldnamen einmal je Array-Element; dieselben Zeichenketten
  wiederholen sich also tausendfach. zlib drückt den Stand auf ein Sechzehntel. Ein Flag (`bCorePacked`) hält
  ungepackte Stände aus der Entwicklung weiter lesbar.

## 4b. Messwerte (2026-10-26, Test `MilSim.Game.Integration.SaveLoadVersion`)

| Lage | Dateigröße | Speichern | Laden |
|---|---|---|---|
| 109 Soldaten, 16 Fahrzeuge, Karte als Asset | **48 kB** | 21 ms | 26 ms |
| dieselbe Lage ungepackt (vor SL-M5) | 761 kB | 52 ms | 58 ms |
| erzeugte Welt 1,5 × 1,5 km, eingebettet | +74 kB (294 kB ungepackt) | | |

Hochgerechnet (nicht gemessen): ein Gefecht mit 1000 Soldaten liegt bei rund 0,4 MB, mit eingebetteter Welt
einer 3 × 3 km großen Karte bei knapp 1 MB. Das Höhenfeld dominiert erst bei großen Karten.

## 4c. Grenzen (Stand 2026-10-26)

- **Laufende Arbeiten gehen verloren**: Bauen, Gasse räumen, Sprengfalle legen, Häuserkampf, Laden, Versorgen
  und Reparieren sind Zwischenschritte weniger Sekunden; nach dem Laden stehen die Beteiligten ohne diesen
  Arbeitsschritt am Ort. Der übergeordnete Auftrag bleibt.
- **Nicht im Stand**: Nebelwolken und Brandherde (bauen sich ohnehin in Sekunden ab), Geschosse im Flug,
  Verlauf der Aufträge (Anzeige), Besetzer-Zwischenzustände von Gebäuden (werden neu zugeordnet).
- **Kartenwechsel nur über das Menü**: `ApplySnapshot` lehnt einen Stand einer anderen Karte ab; der Weg über
  `UMilGameInstance::LoadGame` öffnet erst die richtige Karte.
- **Der Sichttest steht aus** (Benutzer): Gefecht speichern, beenden, laden, weiterspielen.

## 5. Entscheidungen des Benutzers (2026-10-26)

1. **Umfang:** nur das **laufende Gefecht**. Die Kampagne der Langfristvision bekommt später einen eigenen Rahmen,
   der einen Gefechtsstand einschließt – kein zweiter Datenbestand, sondern eine Hülle darum.
2. **Autospeichern:** **nur vor dem Beenden** eines Gefechts, kein Takt alle paar Minuten. Der Autostand liegt auf
   einem eigenen Platz und überschreibt keinen Handstand (SL-M4).
3. **Zahl der Spielstände:** **beliebig viele benannte Stände**; die Liste im Menü wächst, die Autostände stehen
   getrennt davon (SL-M4).
4. **Zeitpunkt:** **jederzeit**, auch mitten im Gefecht. Der Stand wird am **Taktende** gezogen, also zwischen zwei
   Simulationsschritten, damit kein halb ausgeführter Schritt im Spielstand landet.
