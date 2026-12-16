# MilSim

Ein modernes militärisches Sandbox-Echtzeitstrategiespiel in **Unreal Engine 5.7**. Der Spieler führt Verbände aus der
Vogelperspektive auf großen, zusammenhängenden Karten mit Land, Küste und Meer. Vom Trupp bis zur Brigade sind
Heer, Marine und Luftwaffe abgebildet.

Das Ziel ist ein glaubwürdiges, aber gut spielbares Gefecht: reale Gliederungen, Fahrzeuge und Waffen, Munition
Magazin für Magazin, Deckung, Tarnung, Nachtkampf und Pionierarbeit. Dabei sollen mehrere Tausend gleichzeitig
simulierte Soldaten und Fahrzeuge möglich sein.

> **Stand:** Einzelspieler in aktiver Entwicklung. Die Architektur ist auf einen späteren serverautoritativen
> Mehrspielermodus vorbereitet, umgesetzt ist er nicht. Der aktuelle Arbeitsstand steht in
> [`docs/STATUS.md`](docs/STATUS.md).

## Inhalt

- **Gefecht:** Auswahl und Befehle über eine Befehlskette, Formationen, Taktik der Einheiten, Nah- und
  Häuserkampf, Grabenkampf, Feuerunterstützung (Artillerie, Luftunterstützung), Flugabwehr, Drohnen und Drohnenabwehr.
- **Führung:** Kommandostrukturen von der Kompanie bis zur Brigade, Führungs-KI, Lagekarte und Strategieplanung.
- **Welt:** Kartengenerator mit Relief, Straßen, Orten, Gewässern und Vegetation, Karteneditor, Streaming großer Karten
  (bis 20 × 40 km), Brücken, Feldbefestigungen, zerstörbare Gebäude.
- **Streitkräfte:** reale Daten für Deutschland, USA, Russland, Großbritannien, China, Frankreich, Ukraine und
  Polen (Stand 2022), darunter Gliederungen, Fahrzeuge, Luftfahrzeuge, Schiffe, Waffen und Soldatentypen. Dazu kommen
  allgemeine Vorlagen.
- **See und Luft:** Schiffe mit Schadensmodell, amphibische Landung, Seeminen, Flugzeuge und Hubschrauber.
- **Weltkarte** (Branch `weltkarte`): strategische Ebene mit Staaten und Infrastruktur, angebunden über eine eigene
  Gefechtsschnittstelle (`MilSimContract`).
- **Speichern und Laden, Ton, Effekte, Animation** der Soldaten.

## Voraussetzungen

| Werkzeug | Version |
|---|---|
| Unreal Engine | 5.7.4 (Launcher-Build) |
| Visual Studio | 2022 mit MSVC 14.44 und Windows SDK 10.0.26100 |
| Git LFS | erforderlich, denn alle `.uasset`, `.umap`, `.fbx`, `.png` und `.wav` liegen in LFS |
| Blender | 4.2 LTS (nur zum Neuerzeugen der Fahrzeug- und Bauwerksmodelle) |
| Python | 3.x (nur für die Datengeneratoren unter `Scripts/`) |

Genutzte Engine-Plugins: Enhanced Input, Procedural Mesh Component, Python Script Plugin, Editor Scripting
Utilities, Modeling Tools Editor Mode.

## Einrichten

```powershell
git lfs install
git clone git@github.com:Ben617/MilSim.git
cd MilSim
```

Der Klon lädt rund 6 GB LFS-Daten.

Projektdateien erzeugen (Pfad zur Engine anpassen):

```powershell
& "D:\UE_5.7\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -projectfiles -project="$PWD\MilSim.uproject" -game -rocket -progress
```

Bauen (der Editor muss dabei geschlossen sein):

```powershell
& "D:\UE_5.7\Engine\Build\BatchFiles\Build.bat" MilSimEditor Win64 Development -Project="$PWD\MilSim.uproject" -WaitMutex
```

Danach `MilSim.uproject` im Editor öffnen.

## Tests

Alle automatisierten Tests liegen unter `MilSim.*`. Sie laufen headless, die volle Reihe (560 Tests) dauert etwa
30 Minuten:

```powershell
& "D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\MilSim.uproject" -ExecCmds="Automation RunTests MilSim." -TestExit="Automation Test Queue Empty" -unattended -nopause -nosplash -NullRHI -log -ReportExportPath="$PWD\Saved\TestReports"
```

Kürzer geht es mit den Skripten unter `Scripts/` (Git Bash):

- `sh Scripts/run_tests.sh "MilSim."` führt Tests aus.
- `sh Scripts/run_perf.sh "MilSimPerf.Stress.Fight_5000" 1` misst einen Lastfall.

Die Lastfälle `MilSimPerf.*` messen die Bildzeit mit Tausenden Einheiten. Budgets und Messwerte stehen in
[`docs/PERFORMANCE.md`](docs/PERFORMANCE.md).

## Aufbau

```
Source/
  MilSimCore/       Kerndatenmodell, Simulation ohne Actor-Abhängigkeit
  MilSimGame/       Spiellogik, Subsysteme, Darstellung, Oberfläche
  MilSimContract/   Vertragstypen der Gefechtsschnittstelle Weltkarte <-> Gefecht
  MilSimWorldMap/   strategische Weltkarte
  MilSimEditor/     Editor-Bibliotheken für die Python-Skripte (Modellprüfung, Welt)
  MilSimTests/      automatisierte Tests und Lastfälle
Content/MilSim/     Data Assets, Modelle, Materialien, Karten, Ton (aus Skripten erzeugt)
Data/
  Real/             reale Daten als CSV (Quellen: Data/Real/SOURCES.md)
  Art/              Modellmaße und Quellmodelle (FBX) für die Einfuhr
  Battle/           Referenzdokumente der Gefechtsschnittstelle
Scripts/
  Python/           Editor-Skripte, die Assets per Commandlet anlegen
  Blender/          Skripte, die die Modelle in Blender erzeugen
  make_*_data.py    Generatoren für die nationalen Daten
docs/               Konzepte, Architektur, Status und Planung
```

Leitlinien der Architektur:

- Kernsysteme in C++, Blueprints nur für Daten, UI und Darstellung.
- Datengetriebene Definitionen über Data Assets und Gameplay Tags.
- Simulationsdaten sind vom Actor getrennt.
- Dauerhafte IDs.
- Keine Spiellogik in Widgets.

Mehr dazu in [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) und [`docs/MULTIPLAYER.md`](docs/MULTIPLAYER.md).

## Inhalte erzeugen

Fast alle Inhalte entstehen aus Text und Skripten, nicht von Hand im Editor:

- **Reale Daten:** CSV unter `Data/Real/`. Die Einfuhr läuft mit `Scripts/Python/import_real_data.py`, der Prüfbericht
  landet in `Saved/Reports/`.
- **Fahrzeugmodelle:** Die Blender-Skripte `Scripts/Blender/build_*.py` schreiben FBX nach
  `Data/Art/Vehicles/Source/`. Eingelesen werden sie mit `Scripts/Python/import_vehicle_models.py`.
- Python-Editor-Skripte laufen als Commandlet:

  ```powershell
  & "D:\UE_5.7\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\MilSim.uproject" -run=pythonscript -script="$PWD\Scripts\Python\import_real_data.py" -unattended -nopause -nosplash
  ```

Die Reihenfolge der Generatoren und Sonderfälle stehen in [`CLAUDE.md`](CLAUDE.md) und den Kapitelkonzepten unter
`docs/`.

## Branches

| Branch | Inhalt |
|---|---|
| `korrekturen-ortschaft-wasser` | Hauptentwicklung (Gefecht, Inhalte, Nationen) |
| `weltkarte` | strategische Weltkarte, eigene Arbeitslinie, nicht zusammengeführt |

Tags markieren abgeschlossene Kapitel (`phase-1` bis `phase-6`, `combat`, `sea2`, `world` und weitere).

## Für die nächste KI (Weiterarbeit mit Claude Code oder einem anderen Assistenten)

Das Projekt wird mit KI-Unterstützung entwickelt. Eine neue Sitzung, auch auf einem anderen Rechner, beginnt so:

1. **Zuerst [`docs/HANDOVER.md`](docs/HANDOVER.md) lesen.** Dort stehen die Arbeitsregeln des Benutzers, die
   Einrichtung eines neuen Rechners, der aktuelle Stand und ein fertiger Startprompt.
2. Danach [`CLAUDE.md`](CLAUDE.md) (verbindliche Projektregeln), die obersten Absätze von
   [`docs/STATUS.md`](docs/STATUS.md) und [`docs/ROADMAP.md`](docs/ROADMAP.md).
3. **Pfade prüfen:** Die Skripte unter `Scripts/` erwarten `D:\MilSimClaude`, `D:\UE_5.7` und
   `D:\Blender\blender.exe`. Auf einem anderen Rechner entweder dieselben Pfade verwenden oder die Pfade nach
   `docs/HANDOVER.md` §2.3 anpassen, nach Rückfrage beim Benutzer.
4. **Vor dem ersten Ändern:** bauen und die volle Testreihe laufen lassen (zuletzt 560/560 grün), damit klar ist,
   dass der Rechner richtig eingerichtet ist.
5. **Regeln in Kürze:**
   - auf Deutsch antworten;
   - Pläne vom Benutzer mit „ok“ freigeben lassen und bei echten Alternativen fragen;
   - Sichttests macht der Benutzer, den Editor nie selbst schließen;
   - nichts löschen und nicht pushen ohne Bestätigung;
   - je Meilenstein bauen, testen, die Doku nachziehen und committen.

## Dokumentation

- [`docs/VISION.md`](docs/VISION.md): was gebaut wird.
- [`docs/VISION_LONGTERM.md`](docs/VISION_LONGTERM.md): langfristige Vision mit taktischer, operativer und
  strategischer Ebene.
- [`docs/ROADMAP.md`](docs/ROADMAP.md): Grobplanung.
- [`docs/STATUS.md`](docs/STATUS.md): aktueller Stand und Übergabe.
- `docs/CONCEPT_*.md`: Konzept und Stand je Kapitel.
- [`CLAUDE.md`](CLAUDE.md): Arbeitsregeln für die Entwicklung mit Claude Code.

## Hinweise zu Daten und Inhalten

- Die realen Werte stammen aus öffentlich zugänglichen Quellen; die Quelle steht je Zeile im Feld `source`. Teils sind
  es Angaben aus dem Gedächtnis, die als solche markiert sind. Panzerungs- und Durchschlagswerte sind gekennzeichnete
  Schätzungen (Spielwerte).
- Modelle, Texturen und Töne sind eigene, gattungstypisch frei gestaltete Erzeugnisse oder klar markierte
  Platzhalter. Es gibt keine Hoheitszeichen, Wappen oder Herstellerlogos. Das Lizenz- und Quellenregister steht in
  [`Content/MilSim/Credits/CREDITS.md`](Content/MilSim/Credits/CREDITS.md) und ist im Spiel unter „Lizenzen und Quellen“
  abrufbar.

## Lizenz

**PLATZHALTER:** Für das Projekt ist noch keine Lizenz festgelegt. Ohne Lizenzdatei gelten alle Rechte als
vorbehalten.
