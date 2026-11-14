# CONCEPT_CONTENT.md – Kapitel E (Realdaten), GR (Grafik), TO (Ton)

**Stand:** 2026-11-05, erstellt nach Abschluss von Kapitel KA (Tag `combat`) auf Nachfrage des Benutzers
(„Was kommt inhaltlich danach, was ist das Konzept für die Importierung von Realdaten für Soldaten/Fzg, die
Grafiken von Häusern, Vegetation, Bauwerken, Soldaten und Fzg und die Töne? Falls es kein Konzept gibt,
erstelle eines").

**Es gab für diese drei Themen kein Konzept.** Vorhanden waren nur zwei kurze Absätze:
`docs/CONCEPT_FORCES.md` §6 („Kapitel E – Spezifizierung auf reale Modelle", eine halbe Seite) und
`docs/VISION_LONGTERM.md` §7 („Grafische Inhalte", ein Grundsatzabsatz). Für **Ton** gab es nichts – im ganzen
Verzeichnis `Source/` kommen die Wörter `Audio`, `Sound` und `USoundBase` **kein einzelnes Mal** vor.
Dieses Dokument schließt die Lücke. Es ist ein Konzept, keine Umsetzung: §10 enthält die Entscheidungen, die
der Benutzer treffen muss, bevor gearbeitet wird.

---

## 1. Ausgangslage (geprüft, nicht vermutet)

### Darstellung: das Spiel besteht aus fünf Engine-Grundkörpern

Jede sichtbare Sache im Spiel ist heute ein Grundkörper aus `/Engine/BasicShapes/`:

| Was | Wie es heute gezeichnet wird | Ort |
|---|---|---|
| Soldat nah | **Zylinder** mit dynamischem Material (Farbe = Fraktion/Zustand) | `MilUnitRepresentationActor.cpp` |
| Soldat mittel/fern | **Zylinder** als Instanz in einem `InstancedStaticMeshComponent` je Fraktion und Zustandsklasse; sehr fern nichts (P3-M3) | `MilRepresentationSubsystem.cpp` |
| Gebäude ohne Bauteilsatz | **Quader** plus dunkle Marken an Fenstern und Türen | `MilStructureActor.cpp` |
| Gebäude mit Bauteilsatz (S-M1) | **Quader** als Instanzen, ein Instanzsatz je Werkstoff (Putz, Beton, Ziegel, Holz, Erde, Sandsack, Glas) | `MilStructureActor.cpp`, `PartSets` |
| Fahrzeug | **Quader** | Darstellungsactor |
| Straße | **Plane** | `MilRoadActor.cpp` |
| Nebel, Explosion, Einschlag | **Kugel**, **Ring**, **Quader** | `MilSmokeSubsystem.cpp`, `MilEffectSubsystem.cpp` |
| Gelände, Wasser | zwei eigene Materialien: `M_MilTerrain`, `M_WaterPlaceholder` | `Content/MilSim/Materials/` |
| **Vegetation** | **gibt es nicht.** Wald ist ein Bauwerk mit Platzhalterfarbe (grün), das Fahrzeuge bremst und tarnt | `MilStructure.h`, `MilEngineeringSubsystem` |

`Content/MilSim/` enthält genau drei Ordner: `Data`, `Maps`, `Materials`. Es gibt **kein** Mesh, **keine**
Textur, **keinen** Ton, **keine** Animation im Projekt.

### Ton: nicht vorhanden

Kein Tonsubsystem, kein `UAudioComponent`, kein Tonereignis, keine Lautstärkeeinstellung mit Wirkung. Das
Spiel ist stumm.

### Daten: 92 Fahrzeug- und Einheitendefinitionen, alle generisch

`Content/MilSim/Data/` hält heute 76 Fahrzeug-, 22 Einheiten-, 28 Waffen-, 16 Munitions-, 23
Luftmunitions-, 50 Struktur- und 121 Gliederungsdefinitionen. Alle sind **generische Typen**
(„Kampfpanzer", „Schützenpanzer", „Sturmgewehr Platzhalter"), angelegt von 43 Python-Skripten unter
`Scripts/Python/create_*_content.py`.

Was dabei wichtig ist: **die Felder für reale Modelle stehen weitgehend schon.** `UMilVehicleDefinition` hat
Panzerung je Seite (Front, Flanke, Heck, Dach – die Simulation wertet bisher die schwächste Stelle),
Waffenstationen mit Schwenkbereich und Munitionsvorrat, Besatzungsplätze mit Rollen und Fähigkeiten,
Trefferbereiche mit Gewichten, Oberflächenfaktoren für Geschwindigkeit, Verbrauch und Geräusch. Für reale
Modelle fehlen vor allem **drei Dinge**: eine Kennung (Nation, Typbezeichnung, Stand), die **Herkunft** der
Werte und ein **Einfuhrweg**, der nicht aus handgeschriebenem Python besteht. Es gibt heute weder eine
`DataTable` noch eine CSV-Einfuhr im Projekt.

### Was das heißt

Die Simulation ist weit, die Darstellung ist bei null. Das ist kein Versehen, sondern die Reihenfolge aus
`CLAUDE.md` und `docs/VISION_LONGTERM.md` §7: Platzhalter, bis die Systeme stehen. Nach Kapitel KA stehen die
Kampfsysteme – also ist der Zeitpunkt für dieses Konzept richtig.

---

## 2. Was inhaltlich sonst noch offen ist

Damit die Einordnung klar ist, hier der vollständige Stand der offenen Arbeit (aus `docs/ROADMAP.md` und
`docs/STATUS.md`), unabhängig von diesem Konzept:

| Offen | Umfang | Anmerkung |
|---|---|---|
| **Sichttests des Benutzers** | klein | Z, H, D, A, H2, F1, C, W, S, SL, UP, KA-A, KA-B, KA-M9/M10, ST |
| **Editor-Schritt KA-M7** | Minuten | `DA_OrgAI_Default`: `DelayTactic`, `ObserveTactic` |
| **Grundlast ~1 ms seit Mitte Oktober** | eine Untersuchung | `docs/PERFORMANCE.md`; betrifft alle Lastfälle |
| **Kapitel B zweite Stufe** (B-M9 … B-M13) | ein Kapitel | Großkampfschiffe, Minenkrieg, Träger, Hilfsschiffe, U-Boote |
| **Langfristvision / Weltkarte** | mehrere Versionen | läuft **parallel** im Worktree `D:/MilSimClaude-Weltkarte` (Branch `weltkarte`, zuletzt WK5-M3 Logistik); Zusammenführen mit `master` steht an |
| **Ortschaftsbausteine, Einheitenpanel** | klein | Reste aus H2 und UP |
| **E Realdaten, GR Grafik, TO Ton** | dieses Konzept | Phase 8 der alten Planung |

Die alte Planung nennt das hier Beschriebene „Phase 8: E reale Modelle + F Menü". **F Menü ist erledigt**
(Kapitel M2 und F1: Startmenü, Gefecht, Weltkarte, Pausemenü) – offen sind nur die Einstellungen, die in
diesem Konzept bei Grafik und Ton wieder auftauchen.

---

## 3. Grundsätze für alle drei Blöcke

1. **Die Trennung Simulation / Darstellung bleibt.** Kein Spielwert hängt an einem Mesh, keine Entscheidung an
   einem Ton. Fällt ein Modell weg, spielt das Spiel weiter mit dem Platzhalter.
2. **Datengetrieben.** Modelle, Texturen, Töne und reale Werte werden über Data Assets zugeordnet, nicht im
   Kerncode genannt. Neue Inhalte brauchen keine Codeänderung.
3. **Platzhalter bleiben als Rückfall.** Jedes Darstellungs- und Tonobjekt hat einen Platzhalterzustand. Fehlt
   ein Inhalt, wird der Platzhalter benutzt **und das Fehlen protokolliert** – nicht schweigend nichts
   gezeichnet.
4. **Die Massensimulation hat Vorrang.** Mehrere Tausend Soldaten bleiben das Ziel. Jede Darstellungs- und
   Tonstufe bekommt ein Budget und einen Lastfall; ohne Messung gilt sie nicht als fertig
   (`docs/PERFORMANCE.md`: Darstellung ≤ 3 ms je Frame, 60 FPS).
5. **Reale Grundlage, spielbare Abstraktion.** Werte aus öffentlich zugänglichen Angaben, näherungsweise
   abgeleitet, als Spielwerte gekennzeichnet, mit Quelle und Stand. Keine Geheimhaltungsdaten. Balance vor
   Genauigkeit (`docs/VISION_LONGTERM.md` §8).
6. **Lizenz vor Einbau.** Jeder fremde Inhalt kommt nur mit nachweisbarer Lizenz ins Projekt, eingetragen in
   ein Register. Kein Inhalt „zum Ausprobieren", der später vergessen wird.
7. **Begrenzter Vertikalschnitt.** Erst wenige Nationen, wenige Modelle, wenige Tonklassen **vollständig**,
   dann Umfang.

### Was ich kann und was ich nicht kann – bitte lesen

Das ist die wichtigste Aussage dieses Konzepts, weil davon die ganze Planung hängt:

- **Ich kann** das Datenformat, den Einfuhrweg, die Umrechnungen, die Data Assets, die Austauschpunkte im
  Code, die Zuordnung, die LOD-Stufen, die Budgets, die Tests und die Messung bauen. Ich kann außerdem
  **Platzhalter deutlich verbessern**, weil Platzhalter aus Geometrie bestehen, die ich erzeugen kann: eine
  Soldatensilhouette aus wenigen Körpern statt eines Zylinders, ein Panzer aus Rumpf, Turm und Rohr statt
  eines Quaders, ein Baum aus Stamm und Krone, ein Haus mit Dachform und Fensterlaibung.
- **Ich kann nicht** 3D-Modelle, Texturen, Animationen oder Töne herstellen. Das sind Inhalte, die aus einem
  Grafik- bzw. Audioprogramm kommen (Blender, Substance, DAW) oder gekauft bzw. lizenziert werden. Ich kann
  sie auch nicht „nebenbei besorgen": Fremdinhalte ins Projekt zu laden ist eine Lizenz- und damit eine
  Entscheidung des Benutzers.

Deshalb hat **jeder** der drei Blöcke zwei Stufen:

- **Stufe 1 – Gerüst und Platzhalter 2.0:** vollständig von mir machbar, bringt sofort sichtbaren bzw.
  hörbaren Fortschritt, ohne einen einzigen fremden Inhalt.
- **Stufe 2 – echte Inhalte:** Ich baue die Einfuhr und die Zuordnung; die Modelle und Töne kommen vom
  Benutzer bzw. aus einer lizenzierten Quelle. Ohne sie bleibt Stufe 1 stehen und das Spiel bleibt spielbar.

---

## 4. Block E – Realdaten für Soldaten und Fahrzeuge

**Ziel:** Aus generischen Typen werden reale Modelle mit eigenen Werten, nachvollziehbarer Herkunft und einem
Einfuhrweg, der ohne Python-Handarbeit auskommt – und ohne dass die Sandbox ihre generischen Typen verliert.

### 4.1 Datenformat und Einfuhr

Je Gattung eine **CSV-Datei** unter `Data/Real/` (Textdatei, im Git nachvollziehbar, in jedem Editor und in
Excel bearbeitbar – `CLAUDE.md` nennt „textbasiert lösen, wo sinnvoll" ausdrücklich als ersten Weg):

```
Data/Real/vehicles.csv      Fahrzeuge (Kampfpanzer, SPz, TPz, Artillerie, Flugabwehr, Pionier, Logistik …)
Data/Real/aircraft.csv      Luftfahrzeuge
Data/Real/ships.csv         Schiffe und Boote
Data/Real/weapons.csv       Waffen (Hand-, Bord-, Steilfeuer-, Panzerabwehrwaffen)
Data/Real/ammo.csv          Munitionssorten
Data/Real/soldiers.csv      Soldatenrollen je Nation (Ausstattung, Waffe, Ausrüstungssatz)
Data/Real/nations.csv       Nationen (Name, Kurzzeichen, Farben, Sprache, Zeitraum)
```

Pflichtspalten in **jeder** Zeile, über die Gattungen hinweg gleich:

| Spalte | Bedeutung |
|---|---|
| `id` | Dateiname des Data Assets, z. B. `DA_Vehicle_Leopard2A7` |
| `nation` | Gameplay-Tag, z. B. `MilSim.Nation.Germany` |
| `type` | **generische Typvorlage**, von der geerbt wird, z. B. `DA_Vehicle_MainBattleTank` |
| `designation` | Typbezeichnung für die Anzeige, z. B. „Leopard 2A7" |
| `year` | Stand des Modells (Baujahr/Version), für Zeiträume |
| `source` | Woher die Werte stammen (Kurzbeleg, z. B. „Herstellerangabe 2021", „offenes Fachbuch") |
| `note` | freie Bemerkung, insbesondere wo abstrahiert wurde |

Danach die Fachspalten in **realen Einheiten** – nicht in Spielwerten: `mass_t`, `power_hp`,
`speed_road_kmh`, `speed_terrain_kmh`, `range_km`, `crew`, `armor_front_mm_rha`, `armor_side_mm_rha`,
`caliber_mm`, `rate_per_min`, `ammo_carried`, `sight_range_m`, `thermal` usw.

**Einfuhrskript** `Scripts/Python/import_real_data.py` (Commandlet wie die bestehenden Inhaltsskripte,
**idempotent**, mehrfach ausführbar):

1. CSV lesen, Pflichtspalten prüfen, unbekannte Spalten melden statt zu verschlucken.
2. Data Asset anlegen oder aktualisieren; alles, was die CSV nicht nennt, **von der Typvorlage erben** – so
   bleibt ein reales Modell auch dann vollständig, wenn nur fünf Spalten gefüllt sind.
3. Reale Einheiten über die Umrechnungen aus §4.3 in Spielwerte setzen.
4. **Prüfbericht** nach `Saved/Reports/RealData_<Zeit>.md`: je Zeile die gesetzten Werte, die geerbten Werte,
   den Kampfwert (§4.4) und jede Abweichung, die auffällt.

Die bestehenden `create_*_content.py` bleiben für die **generischen Typen** zuständig. Die werden nicht
ersetzt: Sie sind die Vorlagen und zugleich die Sandbox-Ausstattung.

### 4.2 Kennung am Datenmodell

Neu an `UMilVehicleDefinition`, `UMilUnitDefinition`, `UMilWeaponDefinition`:

```cpp
FGameplayTag Nation;        // MilSim.Nation.* (leer = generisch, wie bisher)
FText Designation;          // "Leopard 2A7"
int32 ServiceYear = 0;      // Stand des Modells
FString SourceNote;         // Herkunft der Werte, im Editor sichtbar
```

Dazu ein Tag-Baum `MilSim.Nation.*` in `Config/DefaultGameplayTags.ini` (textbasiert, kein Editor-Schritt) und
`UMilNationDefinition` für Name, Kurzzeichen, Fraktionsfarben, Sprache und Zeitraum.

**Die Auswahl im Spiel** hängt an der vorhandenen Aufstellung: Der Kräftekatalog (`UMilForceCatalog`, Kapitel
I) bekommt eine Nationsspalte, das Menü (M2) eine Nationswahl je Fraktion. Wer „generisch" wählt, spielt wie
bisher.

### 4.3 Umrechnung reale Größe → Spielwert

Das ist der Teil, der schiefgehen kann, deshalb bekommt er eine eigene Kerndatei `MilRealData.h/.cpp` mit
**reinen Funktionen und Core-Tests** – eine Formel je Größe, dokumentiert, an bekannten Fällen geprüft:

| Reale Größe | Spielwert | Ansatz |
|---|---|---|
| Panzerung in mm RHA je Seite | `FMilVehicleArmor` | direkt in mm, Durchschlag der Munition in derselben Einheit; die Simulation vergleicht bereits so |
| Kaliber, Geschossmasse, Mündungsgeschwindigkeit | `Damage`, `Penetration` | eine Energieformel mit Kalibergewicht, auf den Standardschützen normiert |
| Leistung pro Tonne | Beschleunigung, Steigfähigkeit | Kennlinie, nicht Formel – an drei Stützpunkten festgelegt |
| Straßen- und Geländegeschwindigkeit | `MaxSpeed`, Oberflächenfaktoren | direkt, km/h → cm/s |
| Reichweite, Verbrauch | Kraftstoffwerte (P6) | Reichweite ÷ Tank |
| Optik, Wärmebild | Sicht- und Erkennungsweiten | Tag/Nacht-Faktoren je Gerätegeneration |
| Feuergeschwindigkeit, Vorrat | `Rounds`, Zykluszeit | direkt |

**Wichtig:** Keine Formel darf einen vorhandenen Spielwert eines generischen Typs verändern. Das ist prüfbar:
Die Lastfälle und die 349 Tests laufen über die generischen Typen – wird dort etwas anders, ist die
Umrechnung falsch eingebaut.

### 4.4 Prüfmaß: der Kampfwert aus KA-M6

Kapitel KA hat dafür schon das Werkzeug geliefert: `MilSim::Combat::Value` rechnet jeden Verband und jedes
Fahrzeug auf eine Zahl um (Standardschütze = 1,0; ein Panzerzug 84,9 gegen einen Mörsertrupp 19,3 bei je
zwölf Köpfen). Damit lassen sich reale Modelle **gegeneinander** prüfen, bevor jemand sie spielt: Ein
Leopard 2A7 muss über einem T-72B3 liegen, aber nicht um das Dreifache. Der Prüfbericht aus §4.1 schreibt
diese Zahlen mit; Ausreißer fallen sofort auf.

### 4.5 Gliederungen je Nation

Reale Modelle allein ergeben noch kein Gefecht. Dazu kommen Gliederungen je Nation als Templates (Kapitel I
hat 121 davon generisch): deutscher Panzergrenadierzug, US-Mechanized-Platoon, russischer MSchR-Zug. Auch
diese kommen aus einer CSV (`Data/Real/organizations.csv`), weil sie reine Struktur sind.

### 4.6 Meilensteine E

| Meilenstein | Inhalt | Nachweis | Stufe |
|---|---|---|---|
| **E-M1** ✓ (2026-11-12: `Data/Real/*.csv`, `Scripts/Python/import_real_data.py`, Bericht `Saved/Reports/RealData_*.md`; zweimal ausgefuehrt byte-gleich) | Datenformat, Einfuhrskript, Prüfbericht; eine Beispielzeile je Gattung | Einfuhr zweimal ausführen → gleiche Assets; Prüfbericht liegt vor | 1 |
| **E-M2** ✓ (2026-11-12: `FMilRealIdentity Real` an Fahrzeug, Waffe, Munition, Einheit; zusaetzlich `Template`) | Kennung am Datenmodell (`Nation`, `Designation`, `ServiceYear`, `SourceNote`), `UMilNationDefinition`, Tag-Baum | Core-Test; vorhandene Tests unverändert | 1 |
| **E-M3** ✓ (2026-11-12: `MilSim::RealData`, fuer Python `UMilRealDataLibrary`; Optik/Waermebild noch ohne Wirkung) | Umrechnungen `MilRealData` mit Core-Tests | je Größe ein Test mit bekannten Stützpunkten | 1 |
| **E-M4** ✓ (2026-11-12: 15 Modelle, 12 Waffen, 7 Munitionen; Panzerung/Durchschlag Schaetzung; `RealPlatoons`) | **Erster Vertikalschnitt:** 3 Nationen × je Kampfpanzer, SPz, TPz, Haubitze, Hubschrauber | Kampfwertvergleich im Bericht; Integrationstest „Gefecht zweier realer Züge" | 2 (Werte) |
| **E-M5** ✓ (2026-11-12: 8 Handwaffen, 12 Soldaten, Weste 5 als Spielwert; `RealData.Infantry`) | Infanterie: reale Handwaffen und Ausrüstungssätze je Nation | Core-Test Waffenwirkung; Lastfall Fight unverändert | 2 |
| **E-M6** ✓ (2026-11-12: `organizations.csv` mit Ersetzung, `RealEntries`, Nationsschalter im Menue; `RealDeployment`; Staerken noch generisch) | Gliederungen je Nation, Nationswahl im Menü und im Kräftekatalog | Integrationstest Aufstellung; Sichttest | 2 |
| **E-M7** ✓ (2026-11-12: `Data/Real/SOURCES.md`) | Abschluss: alle Lastfälle, Doku, Lizenz-/Quellenregister | `docs/PERFORMANCE.md`, Tag `realdata` | – |

**Rechtliches (aus `CONCEPT_FORCES.md` §6 übernommen und erweitert):** Typbezeichnungen als Beschreibung sind
üblich und unproblematisch. **Hoheitszeichen, Wappen, Herstellerlogos und 3D-Modelle** sind es nicht – die nur
aus eigener Herstellung oder mit passender Lizenz, und vor einer Veröffentlichung geprüft. Die Werte selbst
kommen aus öffentlich zugänglichen Angaben und werden als Spielwerte gekennzeichnet.

---

## 5. Block GR – Grafik

**Ziel:** Dieselben Objekte, die heute Grundkörper sind, bekommen eine austauschbare Darstellung – ohne dass
die Simulation davon erfährt und ohne die Massensimulation zu verlieren.

### 5.1 Ein Darstellungssatz je Definition

Kern des Blocks ist ein neues Data Asset `UMilVisualSet`, das **neben** der Simulationsdefinition steht (nie
darin):

```cpp
TArray<TSoftObjectPtr<UStaticMesh>>  Meshes;        // je Darstellungsstufe (nah, mittel, fern)
TSoftObjectPtr<USkeletalMesh>        SkeletalMesh;  // nur Stufe "Actor" (Soldaten, Türme)
TArray<FMilVisualSocket>             Sockets;       // Turm, Rohr, Luke, Waffe, Mündung, Auspuff
TArray<TSoftObjectPtr<UMaterialInterface>> FactionMaterials;  // Fraktions-/Nationsvarianten
TArray<TSoftObjectPtr<UStaticMesh>>  DamageStates;  // Schadensstufen (0..3, wie H-M4)
FMilVisualBudget                     Budget;        // Dreiecke und Instanzgrenze je Stufe
```

`TSoftObjectPtr` ist Absicht: Ein fehlender Inhalt lädt nicht, und die Darstellung fällt auf den Platzhalter
zurück. Zuordnung über eine Tabelle `Data/Visuals/visuals.csv` (Definition → Darstellungssatz), eingelesen vom
gleichen Weg wie §4.1.

### 5.2 Austauschpunkte im Code

Heute steht `/Engine/BasicShapes/...` an **14 Stellen in 11 Dateien** des Spielmoduls, dazu einmal im Test
(gezählt am 2026-11-05 während GR-M1; eine frühere Fassung dieses Konzepts nannte fälschlich neun):
`MilBuildPreviewActor`, `MilControlMeasureSubsystem`, `MilDepotActor`, `MilEffectSubsystem` (2×),
`MilRepresentationSubsystem`, `MilRoadActor`, `MilSmokeSubsystem`, `MilStructureActor` (2×),
`MilSurfaceSubsystem`, `MilUnitRepresentationActor`, `MilVehicleRepresentation` (2×).

Diese Stellen werden auf **einen** Weg zusammengeführt: `UMilVisualSubsystem::Resolve(Schlüssel, Stufe)`
liefert Mesh und Material, mit Platzhalter als Rückfall. Danach ist jeder weitere Inhalt eine Datenzeile,
keine Codeänderung. Das ist der Meilenstein, der alles andere erst möglich macht.

**Das Ziel ist nicht null, sondern eine.** Irgendwo muss ein Platzhalterkörper herkommen; nach GR-M2 ist das
genau eine Funktion im `UMilVisualSubsystem`, und GR-M3 tauscht dort die Geometrie aus, ohne dass eine
Darstellung davon erfährt.

**Befund aus GR-M2, der die Umstellung geprägt hat: neun der 14 Stellen standen in Konstruktoren**
(`ConstructorHelpers::FObjectFinder`). Dort gibt es keine Welt und damit kein Weltsubsystem – der
Austauschpunkt war von dort gar nicht erreichbar. Die Lösung ist kein Umbau des Subsystems, sondern die
Einsicht, dass Meshes nicht in den Konstruktor gehören: jeder dieser Actors hat schon einen Punkt, an dem er
zur Laufzeit eingerichtet wird (`InitializeRepresentation`, `UpdateMesh`, `UpdateWaterVisuals`, `Start`,
`Show`, `ShowArea`, `UpdateCloud`, `BeginPlay`), und dort sitzt die Abfrage jetzt. Dreimal war dabei die
**Reihenfolge** entscheidend: erst das Mesh, dann das dynamische Material davon ableiten – sonst hängt etwa
die Deckkraft des Nebels an einem Material, das gleich ersetzt wird.

**Der Schlüssel ist ein Gameplay-Tag (`MilSim.Visual.*`), nicht die Definition.** Entschieden in GR-M1 aus
einem Befund: Von den 14 Stellen haben nur vier überhaupt eine Simulationsdefinition – Straße, Nebel,
Einschlag, Geländefläche, Bauvorschau, Führungsmittel und Gebäudebauteil haben keine. Ein Tag deckt alle ab
und bleibt datengetrieben; eine Definition kann später einen Schlüssel überschreiben, muss aber nicht.

### 5.3 Anforderungsblatt (gilt für jeden Inhalt, eigener oder fremder)

| Anforderung | Vorgabe |
|---|---|
| Maßstab | 1 Einheit = 1 cm, reale Maße; Soldat 1,80 m, Z nach oben, X nach vorn |
| Ursprung | Fahrzeuge und Soldaten auf Bodenhöhe mittig; Gebäudeteile an der Bauteilkante |
| LOD | mindestens drei Stufen; fernste Stufe unter 300 Dreiecken |
| Dreiecksbudget | Soldat nah ≤ 8 000, Soldat fern ≤ 300; Fahrzeug nah ≤ 25 000; Gebäudebauteil ≤ 500; Baum ≤ 1 500 |
| Kollision | einfache Formen (Box, Kapsel), **nie** die Rendergeometrie |
| Materialien | höchstens zwei je Mesh; eine Fraktionsfarbe als Parameter, nicht als eigene Textur |
| Sockets | nach Namensliste (`Turret`, `Gun`, `Muzzle`, `Hatch`, `Exhaust`, `Weapon_R`, `Head`) |
| Animationen | Soldat: Stehen, Knien, Liegen, Gehen, Laufen, Schießen, Nachladen, Treffer, Tod |
| Schadenszustände | Gebäude vier Stufen (wie H-M4), Fahrzeuge intakt/beschädigt/ausgebrannt |
| Lizenz | Quelle, Lizenz, Urheber im Register `Content/MilSim/Art/CREDITS.md` |

### 5.4 Die fünf Objektklassen im Einzelnen

**Soldaten.** Das ist der harte Fall, weil es Tausende sind. Vorgehen in drei Stufen, passend zum vorhandenen
Darstellungs-LOD (P3-M3): In der Stufe **Actor** (nah, Obergrenze bereits vorhanden) ein Skeletal Mesh mit
Animationen. In den Stufen **mittel/fern** keine Skelette, sondern animierte Instanzen – Haltung und Gangart
als Textur gebacken (Animation-to-Texture bzw. Vertex-Animation), gezeichnet über dieselben
`InstancedStaticMeshComponent`, die heute Zylinder zeichnen. Damit bleibt die Instanzzahl die Kostengröße,
nicht die Animation. **Platzhalter 2.0 (Stufe 1):** Silhouette aus fünf Körpern (Beine, Rumpf, Kopf, Waffe)
mit Haltungswechsel über Skalierung – kostet nichts, zeigt aber Haltung, Blickrichtung und Waffe.

**Fahrzeuge.** Rumpf als Mesh, Turm und Rohr an Sockets (die Simulation kennt Schwenkbereiche und
Rohrerhöhung bereits aus A und KA-M8 – die Zahlen sind da, nur niemand zeigt sie). Ketten und Räder als
scrollendes Material statt Knochen. Luken offen/geschlossen für Aufgesessene (A-M2). Schadenszustände und
Brandrauch aus dem vorhandenen Zustand. **Platzhalter 2.0:** Rumpf, Turm, Rohr als drei Quader – damit wird
zum ersten Mal sichtbar, wohin ein Panzer zielt.

**Gebäude.** Hier ist die Arbeit fast getan: Seit S-M1 bestehen Gebäude aus einem **Bauteilsatz** mit einem
Instanzsatz je Werkstoff. Es müssen nur die Bauteile ausgetauscht werden – Wandstück mit und ohne Öffnung,
Fenster, Tür, Decke, Treppe, Dachfläche, Dachfirst, Sockel – je Werkstoff. Die Schnittansicht, die
Schadensstufen, die Öffnungen in Sicht und Schuss und das Herausfallen von Wandstücken funktionieren danach
weiter, weil sie am Bauteil hängen, nicht am Mesh.

**Vegetation.** Heute nicht vorhanden, und das Gerüst liegt bereit: Die Landnutzung aus W-M7 (Wald, Felder mit
Hecken, Sumpf, Schnee) weiß, wo was wächst, und das Waldbauwerk hält die Simulationswirkung (Tarnung,
Fahrzeuggeschwindigkeit). Die Darstellung kommt als **Foliage/PCG aus dieser Karte**: Bäume, Büsche, Gras,
Hecken, Feldfrüchte, jeweils mit einem Budget je Hektar und einer Streuung aus dem Kartenzufall – also
reproduzierbar. Wichtig: Die Vegetation ist **Darstellung**. Sie darf die Simulation nicht verändern, sonst
hängt das Gefecht an einer Grasdichte. **Platzhalter 2.0:** Stamm plus Kegel als Baum, instanziert aus der
Landnutzung – aus dem grünen Teppich wird ein Wald, in dem man Deckung sieht.

**Effekte und Gelände.** Mündungsfeuer, Einschlag, Explosion, Staub, Rauch, Brand als Niagara statt Kugeln und
Ringe, mit Stückzahlbudget und Abschaltung nach Entfernung. Landschaftsmaterial mit den Ebenen der
Landnutzung, Straßen als Decal statt Plane, Wasser mit Tiefe aus B-M1.

### 5.5 Budget und Messung

Die Darstellung hat ein Budget von **3 ms je Frame bei 60 FPS** (`docs/PERFORMANCE.md`). Neu dazu kommt ein
**Grafik-Lastfall** (Vorschlag `MilSimPerf.Visual.*`): 5 000 Soldaten, 500 Fahrzeuge, eine Ortschaft und ein
Waldstück im Blickfeld, gemessen werden Frame-Zeit, Zeichenaufrufe, Dreiecke, Instanzen und Grafikspeicher.
Ohne diese Messung gilt kein Grafikmeilenstein als fertig – sonst zahlt die Grafik mit der Soldatenzahl, und
das Projektziel ist die Soldatenzahl.

### 5.6 Herkunft der Inhalte (entschieden 2026-11-05)

**Vorgabe des Benutzers: „am besten freie, sonst selbst erstellt."** Gekaufte Pakete sind damit ausgeschlossen,
solange es ohne sie geht.

Daraus folgt eine Aufteilung, die nicht beliebig ist, sondern dem Angebot freier Inhalte entspricht. Freie
Bibliotheken sind stark bei Natur, Werkstoffen, Gebäudeteilen, Bewegungsabläufen und Geräuschen – und genau
dort schwach, wo dieses Projekt am meisten braucht: **reale Militärfahrzeuge und Soldaten in brauchbarer
Qualität und einheitlichem Stil gibt es praktisch nicht frei.** Also:

| Objektklasse | Herkunft | Begründung |
|---|---|---|
| Vegetation (Bäume, Büsche, Gras, Hecken, Feldfrüchte) | **frei** | großes, gutes Angebot; dazu LOD-Stufen, die schon vorhanden sind |
| Gelände- und Werkstoffmaterialien (Putz, Beton, Ziegel, Holz, Erde, Asphalt, Schnee) | **frei** | reine Textursätze, austauschbar, kein Stilproblem |
| Gebäudebauteile je Werkstoff (Wand, Fenster, Tür, Decke, Treppe, Dach) | **frei, sonst selbst** | einfache Geometrie; notfalls in Blender in überschaubarer Zeit selbst, weil der Bauteilsatz aus S-M1 genau vorgibt, was gebraucht wird |
| Soldatenbewegungen (Stehen, Knien, Liegen, Gehen, Laufen, Schießen, Nachladen, Treffer, Tod) | **frei** | freie Bewegungsbibliotheken deckend; Übertragung auf das eigene Skelett ist Engine-Werkzeug |
| **Soldaten** (Modell, Ausrüstung, Nationsvarianten) | **selbst** | frei nicht in einheitlichem, militärisch brauchbarem Stil zu bekommen |
| **Fahrzeuge** (Rumpf, Turm, Rohr, Ketten, Luken) | **selbst** | dito, und reale Typen erst recht nicht |
| Effekte (Mündungsfeuer, Einschlag, Explosion, Staub, Rauch) | **selbst** | Niagara ist projekteigene Arbeit, keine Fremdinhalte nötig |
| Töne | **frei, sonst selbst** | freie Geräuschbibliotheken decken Schuss, Einschlag, Motor, Umgebung; Platzhalter aus MetaSounds entstehen ohnehin im Projekt (TO-M2) |

**Drei Folgen, die in der Planung stehen müssen:**

1. **Platzhalter 2.0 (GR-M3) wird wichtiger, nicht unwichtiger.** Soldaten und Fahrzeuge sind die beiden
   Klassen, die niemand frei liefert – also bleiben sie am längsten Platzhalter. Eine Silhouette aus wenigen
   Körpern und ein Panzer aus Rumpf, Turm und Rohr sind dann nicht Zwischenstand für zwei Wochen, sondern die
   Darstellung für längere Zeit. Sie müssen entsprechend sorgfältig sein.
2. **Das Stilziel ist damit vorentschieden** (§10.5): Fotorealismus ist von Hand nicht zu leisten. Klar
   lesbare, leicht überhöhte Silhouetten mit wenigen Dreiecken, Fraktionsfarbe als Materialparameter und
   erkennbaren Rollen sind es – und sie passen zugleich besser zu mehreren Tausend Soldaten, weil ein
   RTS-Bild aus der Entfernung gelesen wird. Außerdem ist dieser Stil **mischbar**: ein freier Baum neben
   einem selbst gebauten Panzer fällt weniger auf als in einem fotorealistischen Bild.
3. **Die Prüfung beim Einlesen ist nicht optional.** Freie Inhalte kommen aus vielen Quellen, in vielen
   Maßstäben, mit unterschiedlichem Ursprung und unterschiedlicher Materialzahl. Das Anforderungsblatt aus
   §5.3 gilt für sie genauso, und GR-M1 bekommt dafür eine Prüfung mit Bericht (Maße, LOD-Zahl,
   Materialzahl, Kollisionsform, fehlende Sockets) – sonst entsteht der Flickenteppich aus §8.

**Lizenzpflicht bei freien Inhalten.** „Frei" heißt nicht lizenzlos. Jeder Inhalt wird mit Quelle, Lizenz und
Urheber in `Content/MilSim/Art/CREDITS.md` eingetragen, **bevor** er im Projekt landet; ohne Eintrag kein
Einbau. Zwei Punkte sind dabei entscheidend und vor dem ersten Einkauf zu klären (§10.8):

- **Namensnennung:** Eine Lizenz ohne Nennungspflicht (etwa CC0) ist unproblematisch. Eine mit Nennungspflicht
  verlangt eine Anzeige im Spiel – die es noch nicht gibt und die dann gebaut werden muss.
- **Weitergabe:** Lizenzen, die nur private Nutzung erlauben oder Bedingungen auf das ganze Projekt
  übertragen, scheiden aus, wenn eine Veröffentlichung geplant ist. Deshalb hängt diese Frage an §10.8.

**Was ich hier tun kann und was nicht – unverändert:** Ich kann das Anforderungsblatt, die Einlese-Prüfung,
die Zuordnungstabelle, das Lizenzregister und die Platzhalter liefern. **Freie Inhalte heraussuchen,
herunterladen und ihre Lizenz bewerten kann ich nicht** – das ist eine Entscheidung mit rechtlicher Wirkung
und bleibt beim Benutzer. Ebenso das Modellieren der Soldaten und Fahrzeuge in Blender. Was ich dazu beitragen
kann: eine **genaue Vorgabe je Modell** (Maße, Ursprung, Sockets, Dreiecksbudget, Materialzahl, LOD-Stufen,
Namensschema) und eine Prüfung, die beim Einlesen sagt, ob ein Modell die Vorgabe erfüllt.

### 5.7 Stilziel Fotorealismus über lange Zeit (Vorgabe des Benutzers 2026-11-05)

Der Benutzer hat nach §5.6 ergänzt: **„ich will eigentlich in den Fotorealismus über längere Zeit."** Das ist
das Stilziel; es ersetzt meinen Vorschlag „klar lesbar" aus §5.6 als **Ziel**, nicht als Zwischenstand.

**Eine Korrektur an meiner eigenen Ableitung in §5.6:** Ich hatte „frei" und „fotorealistisch" als Gegensatz
behandelt. Das ist bei Natur und Werkstoffen falsch – gescannte Bibliotheken liefern genau dort
fotorealistische Inhalte ohne Kosten, und die Engine bringt das Fab-Plugin bereits mit
(`D:/UE_5.7/Engine/Plugins/Fab`). Der Gegensatz bleibt nur bei **Soldaten und Fahrzeugen**: fotorealistische
Militärmodelle in einheitlichem Stil gibt es nicht frei und von Hand kosten sie viel Zeit je Modell. Die
Aufteilung aus §5.6 bleibt also gültig, aber ihre Begründung ist genauer: nicht „frei kann nicht fotoreal",
sondern „frei kann Natur und Werkstoff fotoreal, Militär nicht".

Damit fällt auch das Argument aus §5.6, der Stil sei „mischbar". Fotorealismus ist **unduldsam gegen
Mischung**: ein gescannter Baum neben einem einfachen Fahrzeugkörper sieht schlechter aus als beides in
einfachem Stil. Das ist kein Grund gegen das Ziel, aber der Grund für die Stufung weiter unten.

#### Was die Engine dafür bereits hergibt (geprüft in `D:/UE_5.7`, 2026-11-05)

Der harte Punkt bei Fotorealismus in diesem Projekt sind nicht die Modelle, sondern **mehrere Tausend
animierte Figuren**. Darum wurde die installierte Engine geprüft statt vermutet:

- **Nanite für animierte Modelle ist in 5.7 ein regulärer Weg, nicht nur ein Versuch.**
  `USkinnedMeshComponent::ShouldRenderNaniteSkinnedMeshes()` (`SkinnedMeshComponent.h:1342`) schaltet
  über `NaniteSkinnedMeshesSupported()` (`RenderUtils.cpp:1345`) und `r.SkinnedMesh.RenderNanite`;
  `r.Nanite.AllowSkinnedMeshes` steht in `NaniteResources.cpp:94` auf **Standard 1** (`ECVF_ReadOnly`, also
  beim Start gesetzt), `GSkinnedMeshRenderNanite` in `SkinnedMeshComponent.cpp:115` ebenfalls auf **1**, je
  Modell einschaltbar mit Rückfallmodell.
- **Nanite für Vegetation** gibt es ebenfalls (`NaniteAssembliesSupported()`, `r.Nanite.Foliage`).

Das heißt: Die Dreiecksbudgets aus §5.3 sind für Nanite-Modelle **nicht** die Begrenzung. Begrenzend sind
dann Beleuchtung und Schatten (Lumen, Virtual Shadow Maps mit vielen bewegten Werfern), Texturspeicher und die
Zahl der Figuren, die eine volle Animationsauswertung bekommen. Das ist eine andere Rechnung als die
heutige – und sie muss **gemessen** werden, bevor irgendein Modell bestellt oder gebaut wird. Genau das
leistet GR-M4.

#### Folgen für die Planung

1. **Die Stufe 1 bleibt unverändert richtig.** GR-M1 bis GR-M5 (Darstellungssatz, **ein** Austauschpunkt,
   Platzhalter 2.0, Grafik-Lastfall, Vegetation) sind **stilneutral**: derselbe
   `UMilVisualSubsystem::Resolve` liefert einen Zylinder oder ein gescanntes Modell. Fotorealismus
   ändert daran nichts und ist kein Grund, Stufe 1 zu überspringen – im Gegenteil, ohne Austauschpunkt und
   ohne Grafik-Lastfall ist Fotorealismus nicht steuerbar.
2. **Platzhalter 2.0 wird dadurch nicht überflüssig, sondern langlebig.** Wenn Soldaten und Fahrzeuge
   fotorealistisch von Hand entstehen, dauert das lange. In dieser Zeit braucht das Spiel eine Darstellung,
   die **ehrlich** Platzhalter ist statt schlecht fotorealistisch.
3. **Das Anforderungsblatt (§5.3) muss bei GR-M1 auf Fotorealismus umgeschrieben werden**, damit nichts
   zweimal gemacht wird: PBR in Metall/Rauheit, Vorgabe für Texelaufösung statt fester Texturgröße,
   Nanite-Fähigkeit und Rückfallmodell je Modell, keine eingebackene Beleuchtung, reale Maße
   (die stehen schon). Die heutigen Dreieckszahlen in §5.3 sind **Platzhalterwerte** und werden dort durch
   gemessene Grenzen ersetzt.
4. **Die Reihenfolge innerhalb von Stufe 2 richtet sich nach dem Stilbruch.** Zuerst die Klassen, die frei
   und fotoreal zu haben sind (Gelände, Werkstoffe, Vegetation, Gebäudeteile), weil sie sofort tragen; dann
   Fahrzeuge, dann Soldaten – Soldaten zuletzt, weil sie die aufwendigsten und die zahlreichsten sind.
   Solange Soldaten Platzhalter sind, ist das Bild gemischt; das ist der Preis und er ist bewusst zu tragen.
5. **Ein Hardware-Mindestziel wird jetzt zur Voraussetzung** (neue offene Frage §10.10). Fotorealismus mit
   Lumen und Virtual Shadow Maps bei mehreren Tausend Figuren entscheidet, welche Grafikkarte das Spiel
   mindestens braucht. Ohne diese Zahl ist das Grafikbudget aus §10.6 nicht festzulegen.

### 5.9 Hardware-Mindestziel, Grafikeinstellungen und Veröffentlichung (entschieden 2026-11-05)

**Mindestziel (Vorgabe des Benutzers):** 16 GB Arbeitsspeicher, **mittlere Grafikkarte**, mittelalte CPU –
und **die Grafik ist einstellbar**. Das ist bewusst keine Modellbezeichnung, sondern eine Klasse; die genauen
Grenzen kommen aus der Messung in GR-M4.

Daraus folgen zwei Dinge, die bisher in keinem Meilenstein standen:

**1. Grafikeinstellungen werden ein eigener Meilenstein (GR-M11).** „Einstellbar" heißt nicht ein
Schieberegler, sondern dass die teuren Dinge wirklich abschaltbar sind. Die Stufen (Vorschlag: niedrig,
mittel, hoch, dazu Einzelschalter) müssen mindestens greifen auf: **Lumen** (globale Beleuchtung an/aus bzw.
Qualität), **Virtual Shadow Maps** (Schattenqualität und Zahl bewegter Werfer), **Vegetationsdichte und
Sichtweite**, **Texturauflösung** (Speicher), **Nanite-Rückfall** für animierte Modelle, und – der für
dieses Projekt eigentliche Regler – die **Zahl der Soldaten mit voller Animationsauswertung** samt der
Entfernungen der Darstellungsstufen aus P3-M3. Die Einstellungen im Menü (M2-M4) sind heute Platzhalter;
hier bekommen sie erstmals Wirkung.

**Wichtig:** Diese Einstellungen dürfen **nur die Darstellung** ändern, nie die Simulation. Wer auf niedrig
spielt, sieht weniger – er gewinnt nicht leichter. Sichtweiten der Darstellung und Sichtweiten der Aufklärung
sind getrennt zu halten; das ist bei einem RTS auch eine Fairness- und später eine Mehrspielerfrage
(`docs/MULTIPLAYER.md`).

**2. Eine Veröffentlichung ist geplant** (entschieden 2026-11-05). Damit ist die Lizenzfrage aus §5.6 nicht
mehr offen, sondern streng:

- **Nur Lizenzen, die Weitergabe in einem veröffentlichten Spiel erlauben.** Alles mit „nur privat",
  „nur nicht-kommerziell" (solange eine kommerzielle Veröffentlichung nicht ausgeschlossen ist) oder mit
  Bedingungen, die auf das ganze Projekt übergreifen, fällt weg – **vor** dem Herunterladen, nicht danach.
- **Namensnennung wird gebraucht**, weil viele gute freie Inhalte sie verlangen. Also braucht das Spiel eine
  **Lizenzanzeige im Menü** (neuer Meilenstein GR-M12), gespeist aus `Content/MilSim/Art/CREDITS.md`, damit
  Register und Anzeige nicht auseinanderlaufen können.
- **Hoheitszeichen, Wappen, Herstellerlogos und Markenzeichen** kommen nicht ins Spiel, solange nichts
  anderes geklärt ist. Typbezeichnungen als sachliche Beschreibung sind üblich und bleiben.
- **Scan-Bibliotheken** haben häufig Lizenzen, die an die Nutzung in einer bestimmten Engine gebunden sind.
  Für dieses Projekt passt das, ist aber je Bibliothek zu prüfen und einzutragen, nicht anzunehmen.

Was **nicht** Teil dieses Konzepts ist, aber durch die Veröffentlichungsabsicht irgendwann ansteht:
Spielname und Marke, rechtliche Hinweise, Alterseinstufung, Vertriebsweg. Das gehört in ein eigenes Kapitel.

### 5.10 Meilensteine GR

| Meilenstein | Inhalt | Nachweis | Stufe |
|---|---|---|---|
| **GR-M1** ✓ | `UMilVisualSet`, `UMilVisualCatalog`, Schlüssel `MilSim.Visual.*`, `UMilVisualSubsystem::Resolve` mit Platzhalter-Rückfall, Ausweichen zwischen den Stufen und Meldung fehlender Inhalte (einmal je Schlüssel und Stufe) | **umgesetzt 2026-11-05**: `MilSim.Core.Visual.Choose` und `MilSim.Game.Integration.VisualResolve` | 1 |
| **GR-M2** ✓ | Alle 14 Austauschpunkte in 11 Dateien auf den einen Weg umgestellt; Darstellungskatalog als Daten (`Scripts/Python/create_visual_content.py`, 14 Sätze) | **umgesetzt 2026-11-05**: im Spielmodul kennt nur noch `MilVisualSubsystem.cpp` `/Engine/BasicShapes`; 351 Tests grün; Lastfälle in der Messstreuung (`docs/PERFORMANCE.md`); **Sichttest offen** | 1 |
| **GR-M3** ✓ | **Platzhalter 2.0**: zusammengesetzte Platzhalter aus Grundkörpern für **Soldat und Fahrzeug** (Teileliste als Daten im Darstellungssatz, Einheitsrahmen, ein Zeichenaufruf je Paar Form/Farbgruppe, Turm trägt das Rohr) | **umgesetzt 2026-11-05**: `MilSim.Core.Visual.Parts`, `MilSim.Game.Integration.PlaceholderBody`; **Sichttest offen** | 1 |
| **GR-M4** ✓ | Grafik-Lastfall und Messwerkzeug (Frame-Zeit, Zeichenaufrufe, Dreiecke, Speicher): `MilGraphicsStats.h`, `UMilGraphicsProbeSubsystem`, `MilSimPerf.Graphics`, `Scripts/run_gfx.sh` | **umgesetzt 2026-11-11**: erste Messreihe in `docs/PERFORMANCE.md` (ein Rechner, nicht das Mindestziel); mit Platzhaltern begrenzt der Spiel-Thread, nicht die Grafikkarte | 1 |
| **GR-M5** ✓ (2026-11-11: `MilVegetation.h` Streuung, `UMilVegetationComponent` auf den nahen Kacheln, Regeln `VegetationRules`, Baum aus Stamm und zwei Kegeln; Lastfall `MilSimPerf.GraphicsForest`) | Vegetation aus der Landnutzung (Instanzen, Budget je Fläche, reproduzierbar) | Core-Test Streuung, Grafik-Lastfall | 1 |
| **GR-M6** | Gebäude: echter Bauteilsatz je Werkstoff | Sichttest, Grafik-Lastfall | 2 |
| **GR-M7** | Soldaten: Skeletal nah, gebackene Animation in der Masse, Haltungen und Gangarten | Grafik-Lastfall mit 5 000 Soldaten | 2 |
| **GR-M8** | Fahrzeuge: Rumpf/Turm/Rohr, Ketten, Luken, Schadenszustände | Sichttest, Grafik-Lastfall | 2 |
| **GR-M9** | Effekte (Niagara) und Landschaftsmaterial | Grafik-Lastfall | 2 |
| **GR-M11** ✓ (2026-11-11: `FMilGraphicsLevel`, `UMilGraphicsSubsystem`, Stufen als Daten, Menue Bild wirksam; Lumen, Schatten, Texturen, Vegetation, Nahdarstellung - Nanite-Rueckfall folgt mit den ersten Nanite-Modellen) | **Grafikeinstellungen** (§5.9): Stufen und Einzelschalter für Lumen, Schatten, Vegetation, Texturen, Nanite-Rückfall und Zahl voll animierter Soldaten; Wirkung nur auf die Darstellung | Grafik-Lastfall je Stufe; Integrationstest „Simulation unverändert"; Sichttest | 1 |
| **GR-M12** ✓ (2026-11-12: Register `Content/MilSim/Credits/CREDITS.md` statt `Art/` - wird beim Verpacken als eigener Ordner mitgeliefert; `MilCredits.h`, Startmenue "Lizenzen und Quellen") | **Lizenzanzeige im Menü** (§5.9), gespeist aus `Content/MilSim/Art/CREDITS.md` | Test „jeder Registereintrag erscheint"; Sichttest | 1 |
| **GR-M10** | Abschluss: Budgets, Lizenzregister, Doku, Tag `graphics` | alle Lastfälle | – |

**Korrektur am Umfang von GR-M3 (2026-11-05):** Die Zeile nannte ursprünglich auch **Baum** und
**Gebäudeteil**. Beides geht hier nicht: für Vegetation gibt es überhaupt noch keine Darstellung – sie
entsteht erst in **GR-M5** –, und die Gebäudebauteile haben mit dem Bauteilsatz aus Kapitel S bereits eine
eigene Geometrie, deren Ersatz in **GR-M6** gehört. GR-M3 umfasst darum Soldat und Fahrzeug, also genau die
beiden Darstellungen, die in der Masse auftreten und bei denen Haltung und Blickrichtung etwas aussagen.

**Zur Nummerierung:** GR-M11 und GR-M12 sind nachträglich aus den Entscheidungen vom 2026-11-05 entstanden.
Ihr Platz in der **Reihenfolge** ist nicht am Ende: GR-M11 gehört direkt **nach GR-M4**, weil das Budget ohne
Stufen nicht festzulegen ist, GR-M12 **vor den ersten fremden Inhalt** (also vor GR-M6), weil ein Inhalt mit
Nennungspflicht ohne Anzeige nicht eingebaut werden darf.

---

## 6. Block TO – Ton

**Ziel:** Das Spiel wird hörbar, ohne dass der Ton zur zweiten Simulation wird. Heute gibt es nichts – also
wird hier von Grund auf gebaut, und zwar so, dass **die Simulation Ereignisse meldet und der Ton sie
auswählt**, nicht umgekehrt.

### 6.1 Die eigentliche Schwierigkeit: 5 000 Soldaten schießen

In einem Gefecht mit 5 000 Soldaten fallen in einer Sekunde leicht hunderte Schüsse. Jeden einzeln
abzuspielen ist weder machbar (Stimmenzahl) noch richtig (es klingt wie Rauschen). Darum ist der Kern des
Blocks keine Tonsammlung, sondern eine **Auswahl**:

1. **Tonereignisse statt Tonaufrufe.** Die Simulation meldet, was geschieht (Schuss mit Kaliber, Einschlag,
   Explosion mit Stärke, Fahrzeug mit Last, Befehl, Meldung) – an `UMilSoundSubsystem`, gebündelt je Schritt,
   nicht als Einzelaufruf im Kampfcode.
2. **Nähe und Wichtigkeit entscheiden.** Je Ereignisklasse ein Stimmenbudget (z. B. höchstens 12 gleichzeitige
   Einzelschüsse). Was nicht hineinpasst, wird **zusammengefasst**: Aus fernem Dauerfeuer wird ein
   Gefechtslärm-Bett, dessen Lautstärke und Dichte aus der Zahl der Ereignisse je Richtung kommt. Das ist
   zugleich die glaubwürdigere Lösung – so klingt ein Gefecht auch wirklich.
3. **Schalllaufzeit.** Ein Einschlag 2 km entfernt wird 6 Sekunden später gehört (340 m/s). Das ist billig zu
   rechnen (eine Warteschlange) und einer der stärksten Eindrücke überhaupt – und es passt zur
   Artilleriesimulation aus KA-M8, wo Einschläge ohnehin verzögert kommen.
4. **Kein Spielwert hängt am Ton.** Die Geräuschwirkung auf die Simulation gibt es schon (Oberflächenfaktor
   `NoiseFactor`, Erkennung); der Ton **hört** sie, er erzeugt sie nicht.

### 6.2 Technik

MetaSounds für die Klangerzeugung (damit lassen sich Platzhaltertöne **im Projekt selbst** bauen –
Mündungsknall als gefilterter Impuls, Motor als Oszillatorschichtung; das ist Stufe 1 und braucht keine
Aufnahme), Attenuation je Klasse, Concurrency-Gruppen für das Stimmenbudget, Submixe für die Mischung
(Gefecht, Fahrzeuge, Sprache, Welt, Musik, Oberfläche) und die Lautstärkeregler in den Einstellungen aus M2,
die heute Platzhalter sind.

### 6.3 Tonklassen

| Klasse | Inhalt | Besonderheit |
|---|---|---|
| Handwaffen | Schuss je Kaliberklasse, Mündungsknall nah/fern | Stimmenbudget, Zusammenfassung |
| Bordwaffen und Steilfeuer | Abschuss, Überflug, Einschlag | Schalllaufzeit, Überflug als eigener Ton |
| Explosionen | Handgranate, Mine, Sprengung, Brand | Stärke aus der Simulation |
| Fahrzeuge | Motor und Kette als Schleife nach Last und Geschwindigkeit, Anlassen, Abstellen | Zahl gleichzeitiger Motoren begrenzen, ferne Fahrzeuge als Gruppe |
| Luft | Hubschrauber, Jet, Drohne | sehr weit hörbar, Doppler |
| ~~Soldaten~~ | Schritte nach Oberfläche, Treffer, Verwundung | **zurückgestellt** (2026-11-05): bei mehreren Tausend Soldaten der teuerste und unwichtigste Posten |
| ~~Führung~~ | Befehlsbestätigung, Kontaktmeldung, Dringlichkeit (UT-M11 liefert sie bereits) | **außerhalb des Umfangs** (Entscheidung 2026-11-05): Meldungen bleiben Text |
| ~~Welt~~ | Wind, Wetter, Tageszeit, Ortschaft | **zurückgestellt** (2026-11-05) |
| Oberfläche | Klick, Auswahl, Warnung, Kartenwechsel | **im Umfang, aber ausdrücklich „leise und dezent und ausstellbar"** (Entscheidung 2026-11-05): eigener Submix mit niedriger Grundlautstärke, eigener Regler **und ein Schalter, der die Klasse ganz abschaltet**, ohne den Gefechtston zu berühren; nie zusammengefasst |
| Musik | Menü, Aufstellung, Gefecht, Ende | schaltbar, dynamisch später |

**Umfang entschieden am 2026-11-05: „nur Gefecht und Fahrzeuge."** Damit sind **Handwaffen, Bordwaffen und
Steilfeuer, Explosionen, Fahrzeuge und Luft** im Umfang. **Sprache und Meldungen sind draußen** – das
Meldesystem aus UT-M11 bleibt Text. Ebenfalls zurückgestellt: Musik. Bei den übrigen drei Klassen
ist am 2026-11-05 nachentschieden worden: **Oberflächengeräusche ja**, aber „nur leise und dezent und
ausstellbar"; **Soldatenschritte und Weltgeräusche zurückgestellt**. Der Umfang des Blocks ist damit
vollständig festgelegt (§10.13).

### 6.4 Meilensteine TO

| Meilenstein | Inhalt | Nachweis | Stufe |
|---|---|---|---|
| **TO-M1** | `UMilSoundSubsystem`: Ereignisse, Stimmenbudget je Klasse, Zusammenfassung, Schalllaufzeit, Abstandsdämpfung | Core-Tests (Auswahl und Budget als reine Funktion), Lastfall Fight mit Ton | 1 |
| **TO-M2** | Platzhaltertöne aus MetaSounds (Schuss, Einschlag, Explosion, Motor), klar als Platzhalter gekennzeichnet. **Entschieden 2026-11-05 „sofern es gut funktioniert"**: endet mit einem Hörurteil des Benutzers; fällt es negativ aus, wird auf freie Aufnahmen umgestellt, ohne dass TO-M1/M3/M4 berührt werden – die Tonquelle ist derselbe Austauschpunkt wie bei der Darstellung in GR-M1 | Hörtest des Benutzers mit Abbruchkriterium, Tonbudget gemessen | 1 |
| **TO-M3** | Mischung: Submixe, Lautstärkeregler in den Einstellungen, Pause und Zeitlupe. Dazu aus der Entscheidung vom 2026-11-05: **Oberflächengeräusche leise voreingestellt, eigener Regler und eigener Abschalter** | Sichttest Einstellungen; Test „Oberfläche aus lässt Gefechtston unverändert" | 1 |
| **TO-M4** | Fahrzeug- und Luftfahrzeugtöne nach Last und Geschwindigkeit, Gruppenbildung | Lastfall Mech/Armor mit Ton | 1 |
| ~~**TO-M5**~~ | ~~Führungstöne und Meldungen, Sprache je Fraktion~~ – **zurückgestellt** (Umfangsentscheidung 2026-11-05) | – | – |
| **TO-M6** | Echte Tonaufnahmen ersetzen die Platzhalter; Musik | Hörtest, Lizenzregister | 2 |
| **TO-M7** | Abschluss: Tonbudget, Doku, Tag `audio` | `docs/PERFORMANCE.md` | – |

### 6.5 Umsetzung Stufe 1 (TO-M1 bis TO-M4, TO-M7 – 2026-11-14, Tag `audio`)

| Meilenstein | Umgesetzt | Dateien |
|---|---|---|
| **TO-M1** | Auswahl als reine Funktion `MilSim::Sound::Select`: Schalllaufzeit (343 m/s, in Simulationszeit – steht in der Pause, läuft mit dem Spieltempo), Abstandsdämpfung je Klasse, Stimmenbudget je Klasse abzüglich der noch klingenden, Rest nach Richtung in ein **Gefechtslärm-Bett** (8 Sektoren, je eine Schleife 30 m um den Hörer, Pegel mit Halbwertszeit 1,5 s). `UMilSoundSubsystem` hört auf `OnFxShots`/`OnExplosion`/`OnShellLaunched` des Kampfsystems (dieselben Ereignisse wie die Effekte), Warteschlange als Haufen nach Fälligkeit. Kein Spielwert hängt am Ton | `MilSound.h/.cpp` (Kern), `MilSoundSubsystem.h/.cpp`, Einstellung `Sound` |
| **TO-M2** | **Abweichung:** Platzhaltertöne nicht als MetaSounds, sondern als **per Skript erzeugte WAV** (`Scripts/generate_sounds.py`: gefilterte Impulse, Rauschen, Oszillatorschichten – eigenes Werk, keine fremden Aufnahmen). Grund: MetaSound-Graphen lassen sich per Python nicht zuverlässig aufbauen, WAV sind derselbe Austauschpunkt. Katalog `DA_SoundCatalog` (`UMilSoundCatalog`): Ton, Klasse, Stärke und Tonhöhe je Waffenklasse (24, PLATZHALTER-Werte), Einschlag, kleine/große Explosion, Abschuss, Bett, Klick, Motoren | `Scripts/generate_sounds.py`, `Scripts/Python/create_sound_content.py`, `MilSoundCatalog.h`, `Content/MilSim/Audio/` |
| **TO-M3** | Mischung über Tonklassen `SC_MilCombat`/`SC_MilVehicles`/`SC_MilUI` und Sound-Mix `SM_MilVolumes`; Gesamtlautstärke als Faktor auf jeden Kanal (keine Klassenhierarchie – `ParentClass` ist aus Python nicht setzbar). `UMilAudioSubsystem` hält die Benutzereinstellung (GameUserSettings) und wendet sie auf jede Spielwelt an. Einstellungsmenü Abschnitt **Ton wirksam** (Gesamt, Gefecht, Fahrzeuge, Oberfläche, Schalter Oberflächengeräusche; „Meldungen“ und „Musik“ entfallen, TO-M5 zurückgestellt). Oberflächentöne: Klick bei Befehl, Auswahl, Warnung bei unmöglichem Befehl, Lagekarte – leise voreingestellt (0,3), abschaltbar. Spieltempo 0: Schleifen angehalten | `MilAudioSubsystem.h/.cpp`, `SMilSettingsMenu.*`, Hooks in `MilPlayerController.cpp`, `MilCommandSubsystem.cpp` |
| **TO-M4** | Motoren: `MilSim::Sound::SelectEngines` – fahrende Fahrzeuge und fliegende Luftfahrzeuge als Quellen (Last = Geschwindigkeit / Höchstgeschwindigkeit, in der Luft mindestens 0,6), Tonhöhe und Lautstärke nach Last, je Klasse die lautesten einzeln (Fahrzeuge 8, Luft 4), der hörbare Rest **je Art als eine Gruppenschleife** am gewichteten Schwerpunkt. Arten Rad, Kette, Rotor, Strahl (`EMilEngineKind`), Auswahl alle 0,25 s, Schleife bleibt an der Fahrzeug-ID. PLATZHALTER: stehende Fahrzeuge schweigen (die Simulation kennt keinen Leerlauf), kein Anlassen/Abstellen | `MilSound.h/.cpp`, `MilSoundSubsystem.cpp`, Katalogfeld `Engines` |
| **TO-M7** | Tonbudget gemessen (`docs/PERFORMANCE.md`), Gegenprobe `MilSim.Sound.Enabled 0`, alle Töne beim Start geladen und festgehalten | – |

Offen: **Hörtest des Benutzers** (Entscheidungspunkt TO-M2: genügen die Skript-Töne, sonst freie Aufnahmen über
denselben Katalog), TO-M6 (echte Aufnahmen, Musik), TO-M5 bleibt zurückgestellt.

---

## 7. Reihenfolge – Vorschlag

**Vorschlag:** `E-M1 … E-M3` → `GR-M1 … GR-M5` → `TO-M1 … TO-M4` → danach die Stufe-2-Meilensteine in
derselben Folge, sobald Inhalte vorliegen.

Begründung:

1. **E zuerst**, weil es vollständig in Daten und Code liegt, nichts von außen braucht und die Nationen
   anschließend sowohl die Grafik (Fraktionsvarianten) als auch den Ton (Sprache) sortieren.
2. **GR Stufe 1 danach**, weil der Austauschpunkt (GR-M1/M2) die Voraussetzung für **jeden** späteren Inhalt
   ist und Platzhalter 2.0 plus Vegetation den größten sichtbaren Sprung für die geringste Arbeit bringen.
   Ein Zylinderwald wird zum Wald, ein Quader zeigt, wohin er zielt.
3. **TO Stufe 1 danach**, weil der Ton das Spiel am stärksten verändert, ohne die Simulation anzufassen – und
   weil die MetaSound-Platzhalter ohne eine einzige Aufnahme auskommen.
4. **Stufe 2 zuletzt**, weil sie von fremden Inhalten abhängt und damit nicht planbar ist.

Zur Einordnung in die Langfristvision (`docs/VISION_LONGTERM.md` §7): Diese drei Blöcke sind **keine
Versionsphase**, sondern laufen parallel zur Weltkarte. Die Weltkarte (Branch `weltkarte`) arbeitet an der
operativen und strategischen Ebene; Grafik und Ton gehören zur taktischen Ebene, die dort als fertig
vorausgesetzt wird.

---

## 8. Risiken

- **Die Grafik frisst die Soldatenzahl.** Das größte Risiko des ganzen Konzepts. Gegenmittel: der
  Grafik-Lastfall ab GR-M4, feste Dreiecks- und Instanzbudgets, und die Regel, dass die Masse nie Skelette
  benutzt.
- **Fremde Inhalte passen nicht zusammen.** Unterschiedliche Maßstäbe, Ursprünge, Materialanzahl und
  Texturgrößen ergeben einen Flickenteppich. Gegenmittel: das Anforderungsblatt aus §5.3 **vor** dem ersten
  Einkauf, und eine Prüfung beim Einlesen (Maße, LOD-Zahl, Materialzahl) mit Bericht.
- **Lizenzen werden vergessen.** Ein Modell „zum Ausprobieren" bleibt liegen und steckt später in einer
  Veröffentlichung. Gegenmittel: Register `Content/MilSim/Art/CREDITS.md`, und kein Einbau ohne Eintrag.
- **Reale Werte verschieben die Balance unbemerkt.** Ein zu dick gepanzertes Modell macht ein Gefecht
  unspielbar. Gegenmittel: Kampfwertbericht (§4.4) und die Regel, dass die generischen Typen unverändert
  bleiben, damit alle bestehenden Tests und Lastfälle ihre Aussagekraft behalten.
- **Der Ton wird eine zweite Simulation.** Wenn Tonereignisse Spielzustand verändern oder wenn jedes Ereignis
  einen Aufruf macht, kostet der Ton mehr als das Gefecht. Gegenmittel: Bündelung je Schritt, Budget je
  Klasse, und die Regel aus §6.1.4.
- **Falsche Erwartung an meine Rolle.** Ich kann Gerüst, Daten, Austauschpunkte, Platzhalter und Messung
  liefern – keine Modelle, Texturen, Animationen oder Tonaufnahmen. Wenn Stufe 2 ohne Inhalte gestartet wird,
  entsteht Arbeit ohne Ergebnis.

---

## 9. Was dieses Konzept **nicht** umfasst

- Die Oberfläche (Menüs, HUD, Panels) – die ist in M2, F1 und UP beschrieben und umgesetzt.
- Die Weltkartendarstellung – die gehört zur Langfristvision und läuft im Branch `weltkarte`.
- Tag/Nacht und Wetter als System – vorhanden (UT-M4); Grafik und Ton setzen darauf auf.
- Mehrspieler – `docs/MULTIPLAYER.md`.

---

## 10. Offene Entscheidungen (bitte entscheiden, bevor gearbeitet wird)

1. ~~**Reihenfolge der drei Blöcke**~~ **Entschieden 2026-11-05 („passt"):**
   **GR-M1–3 → GR-M4 (Messung) → GR-M11 (Einstellungen) → GR-M5 (Vegetation) → Block E → Block TO**, danach
   die Stufe-2-Meilensteine. Begründung: Ohne Messung und ohne Stufen steht kein Budget fest, und ohne
   Budget keine Modellanforderung. Diese Folge ersetzt den Vorschlag in §7.
2. ~~**Nationen für den ersten Satz**~~ **Entschieden 2026-11-05: Deutschland, USA, Russland, Stand 2022**
   („passt"). Die Kunstparteien blau/rot bleiben über Entscheidung 3 erhalten.
3. ~~**Generische Typen behalten oder ersetzen?**~~ **Entschieden 2026-11-05: behalten** – „für Tests
   behalten, werden durch Werte und Grafiken spezifiziert (es kommen auch noch welche später dazu)". Das ist
   genau das Erbmodell aus §4.1: der generische Typ ist die Vorlage, das reale Modell überschreibt nur, was
   seine CSV-Zeile nennt. Zwei Folgen: die 349 Tests und sieben Lastfälle bleiben vergleichbar, und weitere
   generische Typen lassen sich jederzeit ergänzen, ohne reale Modelle anzufassen.
4. ~~**Herkunft der Grafik:** eigene Modelle, gekaufte Pakete, freie Bibliotheken, oder gemischt? Und: wer
   besorgt sie?~~ **Entschieden am 2026-11-05: „am besten freie, sonst selbst erstellt."** Gekaufte Pakete
   damit ausgeschlossen. Aufteilung je Objektklasse, Folgen für Platzhalter, Stilziel und Einlese-Prüfung
   sowie die Lizenzpflicht: §5.6. Offen bleibt dort nur die Lizenzart, die von §10.8 abhängt.
5. **Stilziel:** fotorealistisch oder klar lesbar (RTS-Lesbarkeit: etwas überhöhte Silhouetten,
   Fraktionsfarben am Fahrzeug, erkennbare Rollen)? Das entscheidet über Modellanforderungen und Budget.
   **Entschieden am 2026-11-05: Fotorealismus als Ziel über lange Zeit** („ich will eigentlich in den
   Fotorealismus über längere Zeit"). Folgen, Engine-Befund und Stufung in §5.7; mein Vorschlag „klar
   lesbar" gilt damit nur noch für die Platzhalter, nicht als Ziel.
6. ~~**Grafikbudget**~~ **Entschieden 2026-11-05: Ziel bleibt** – Darstellung ≤ 3 ms je Frame, 60 FPS. Die
   Zahl der voll animierten Soldaten wird **nicht geraten**, sondern bei GR-M4 gemessen und in GR-M11 zu
   einem Regler; offen bleibt nur, bei welcher Grafikstufe das Budget gilt (§10.12).
7. ~~**Ton: Umfang und Platzhalter**~~ **Entschieden 2026-11-05: „nur Gefecht und Fahrzeuge"**, und
   **Platzhaltertöne aus MetaSounds, „sofern es gut funktioniert"**. Sprache und Meldungen fallen damit
   heraus (TO-M5 zurückgestellt, Meldungen bleiben Text), Musik ebenfalls. TO-M2 endet mit einem Hörurteil
   des Benutzers und einem Abbruchkriterium – §6.3/§6.4. Präzisierung noch nötig: §10.13.
8. ~~**Rechtliches: Veröffentlichung geplant?**~~ **Entschieden 2026-11-05: ja.** Folgen (nur
   weitergabefähige Lizenzen, Prüfung vor dem Herunterladen, Lizenzanzeige im Menü als GR-M12, keine
   Hoheitszeichen und Logos): §5.9.
9. ~~**Platzhalter 2.0 vorziehen?**~~ **Entschieden 2026-11-05: ja.** GR-M1 bis GR-M3 kommen damit als
   Erstes, vor E und vor TO.
10. **Hardware-Mindestziel (neu durch das Stilziel Fotorealismus, §5.7):** Welche Grafikkarte muss das Spiel
    mindestens tragen? Davon hängt ab, ob Lumen und Virtual Shadow Maps dauerhaft an sein dürfen, wie viele
    Figuren eine volle Animationsauswertung bekommen und wie viel Texturspeicher ein Modell haben darf – also
    das ganze Grafikbudget aus §10.6. ~~Mein Vorschlag: den Entwicklungsrechner als Mindestziel nehmen.~~
    **Entschieden 2026-11-05: 16 GB Arbeitsspeicher, mittlere Grafikkarte, mittelalte CPU, Grafik
    einstellbar.** Folgen – insbesondere der neue Meilenstein GR-M11 und die Regel, dass Einstellungen nie
    die Simulation ändern: §5.9.

### Nachträglich ergänzte Entscheidungen (alle entschieden 2026-11-05)

11. ~~**Zeiträume je Nation?**~~ **Entschieden: vorerst nur ein Stand je Nation, später erweiterbar.** Die
    Spalte `year` wird also von Anfang an geführt und gefüllt (Stand 2022), aber es gibt zunächst nur eine
    Zeile je Modell. Damit die spätere Erweiterung nicht zum Umbau wird, gilt ab E-M1: die Kennung eines
    Modells ist **`nation` + `type` + `year`**, nicht `nation` + `type`; und die Aufstellung wählt über die
    Nation, die ihren Stand mitbringt – so kommt ein zweiter Stand später als Datenzeile hinzu, ohne die
    Auswahl zu ändern.
12. ~~**Bei welcher Grafikstufe gilt das Budget?**~~ **Entschieden: bei „mittel" auf dem Mindestziel aus
    §5.9** (16 GB, mittlere Grafikkarte, mittelalte CPU) gelten Darstellung ≤ 3 ms je Frame und 60 FPS.
    „Hoch" darf darüber liegen und ist ausdrücklich für stärkere Rechner; „niedrig" muss deutlich darunter
    liegen. Der Grafik-Lastfall aus GR-M4 misst deshalb **je Stufe**, nicht nur einmal.
13. ~~**Drei Tonklassen präzisieren**~~ **Entschieden: Oberflächengeräusche ja, aber „nur leise und dezent
    und ausstellbar"; Soldatenschritte und Weltgeräusche zurückgestellt.** Umsetzung in TO-M3: eigener
    Submix mit niedriger Grundlautstärke, eigener Regler und ein Schalter, der die Klasse ganz abschaltet,
    ohne den Gefechtston zu berühren.

### Damit ist dieses Konzept vollständig entschieden

Alle dreizehn Punkte sind beantwortet. Der **erste Meilenstein ist GR-M1**; vor seinem Beginn ist nichts mehr
zu klären. Drei Dinge sind bewusst **nicht** jetzt festgelegt, sondern an eine Messung gebunden: die Zahl der
voll animierten Soldaten, die Dreiecks- und Speichergrenzen in §5.3 und die Inhalte der Grafikstufen – alle
drei fallen bei GR-M4 und GR-M11 aus Messwerten, nicht aus Schätzungen.
