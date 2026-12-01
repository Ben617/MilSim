# BINARY_CHANGES.md – Merge-Hinweise für Binärassets

Diese Datei protokolliert Änderungen an nicht sinnvoll zusammenführbaren Unreal-Binärdateien, insbesondere
`.uasset` und `.umap`. Jeder Eintrag nennt Zeitpunkt, Branch, Dateien, verwendetes Skript oder Editor-Verfahren,
Grund und Hinweise für spätere Merges mit Claude oder anderen Branches.

## 2026-11-11 – WK6-Konzept

- **Binärdateien geändert:** keine.
- **Änderung:** `docs/CONCEPT_WORLDMAP6.md` sowie Roadmap und Status dokumentieren Version 0.5.5 und die
  Meilensteine WK6-M1 bis WK6-M8.
- **Merge-Hinweis:** rein textbasierte Konzeptänderung; es gibt keine `.uasset`-, Karten- oder Blueprint-Version,
  die mit einem anderen Branch abgeglichen werden muss.

## 2026-11-13 – WK7-Konzept, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** `docs/CONCEPT_WORLDMAP7.md`, Roadmap und Status beschreiben WK7-M1 bis WK7-M8 für freie
  Frontlinien, Operationsaufträge, Gefechtsauslösung, Battle-Package und atomaren Ergebnisrücklauf.
- **Merge-Hinweis:** rein textbasierte Konzeptänderung. Es gibt keine `.uasset`-, `.umap`- oder
  Blueprint-Version, die mit Claude oder einem anderen Branch abgeglichen werden muss.

## 2026-11-13 – WK7-M1, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Operationsvertrag, Format-16-Migration, fiktives Operations-JSON, C++-Validierung,
  Automationstest und Dokumentation wurden ausschließlich als Textdateien ergänzt.
- **Merge-Hinweis:** `MilStrategicOperations.h/.cpp`, Sessionheader und -persistenz,
  `WK7_CentralEuropeOperations.json` sowie der WK7-M1-Test gemeinsam übernehmen. Es wurde keine `.uasset`- oder
  `.umap`-Datei gespeichert oder verändert.

## 2026-11-16 – WK7-M2, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Dynamische Frontabschnittsbildung, append-only Revisionshistorie, kompatible M2-Paketrevision,
  Geometrie-/Split-/Merge-/Atomaritätstests und Dokumentation wurden ausschließlich in C++, JSON und Markdown
  umgesetzt.
- **Merge-Hinweis:** `MilStrategicFronts.cpp`, Operations-/Sessionstrukturen, M2-Operations-JSON und
  `DynamicFrontSections`-Test gemeinsam übernehmen. Es wurde keine `.uasset`- oder `.umap`-Datei gespeichert
  oder verändert.

## 2026-11-16 – WK7-M3, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Werkzeug:** C++, Slate, JSON und Markdown; kein Unreal-Editor-Assetwrite und kein Assetskript.
- **Änderung:** Autorisierte Frontzuweisungen, Operationsaufträge, Statusübergänge, append-only Historien,
  datengetriebene Frontseitenbindung, Operationsfenster und Automationstest wurden rein textbasiert umgesetzt.
- **Merge-Hinweis:** `MilStrategicOrders.cpp`, Operations-/Sessionstrukturen und -validator,
  `WK7_CentralEuropeOperations.json`, Slate-Operationsfenster und den M3-Test gemeinsam übernehmen. Die
  Paketrevision M3 akzeptiert M1 und M2. Es wurde keine `.uasset`- oder `.umap`-Datei gespeichert oder verändert.

## 2026-11-17 – WK7-M4, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Werkzeug:** C++, Slate, JSON und Markdown; kein Unreal-Editor-Assetwrite und kein Assetskript.
- **Änderung:** Kontaktableitung im freien Frontkorridor, auftragsgetriebene Auslösung, deterministische
  Bündelung, stabile Kandidaten-IDs, autorisierte Modusentscheidung, append-only Historie, Operationsanzeige
  und Automationstest wurden rein textbasiert umgesetzt.
- **Merge-Hinweis:** `MilStrategicContacts.cpp`, Operations-/Sessionstrukturen und Validator,
  `WK7_CentralEuropeOperations.json`, Slate-Operationsfenster und den M4-Test gemeinsam übernehmen. Die
  Paketrevision M4 akzeptiert M1 bis M3. Die Umbenennung des lokalen Politik-Helfers
  `HasStableNamespace` zu `HasStablePoliticsId` behebt lediglich einen zuvor verdeckten Unity-Build-Konflikt.
  Es wurde keine `.uasset`- oder `.umap`-Datei gespeichert oder verändert.

## 2026-11-17 – WK7-M5, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Werkzeug:** C++, Slate, JSON und Markdown; kein Unreal-Editor-Assetwrite und kein Assetskript.
- **Änderung:** Revisionsgebundene Battle-Package-Snapshots, atomare Ressourcenreservierung, SHA-256,
  JSON-Roundtrip, gemeinsamer taktischer/aggregierter Übergabe-Request, Operationsanzeige und Automationstest
  wurden rein textbasiert umgesetzt.
- **Merge-Hinweis:** `MilStrategicBattlePackages.cpp`, Operations-/Sessionstrukturen und Validator,
  `MilStrategicOperations.cpp`, `WK7_CentralEuropeOperations.json`, Slate-Operationsfenster und den M5-Test
  gemeinsam übernehmen. Die Paketrevision M5 akzeptiert M1 bis M4. Es wurde keine `.uasset`- oder `.umap`-
  Datei gespeichert oder verändert; die referenzierte vorhandene Karte `L_World_Brigade` wurde nur als
  Textpfad gelesen und nicht gespeichert.

## 2026-11-19 – WK7-M6, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Werkzeug:** C++, Slate, JSON und Markdown; kein Unreal-Editor-Assetwrite und kein Assetskript.
- **Änderung:** Sechs datengetriebene Gefechtsphasen, deterministischer KI-/Aggregatresolver, gemeinsamer
  gehashter Gefechtsbericht, strikte Erhaltungsvalidierung, Operationsanzeige und Automationstest wurden rein
  textbasiert umgesetzt.
- **Merge-Hinweis:** `MilStrategicBattleResolution.cpp`, Operations-/Berichtsstrukturen und Validator,
  `MilStrategicOperations.cpp`, `WK7_CentralEuropeOperations.json`, Slate-Operationsfenster und den M6-Test
  gemeinsam übernehmen. Die Paketrevision M6 akzeptiert M1 bis M5; bereits materialisierte M5-Battle-Packages
  sollten wegen der erweiterten Seitenbindung neu materialisiert werden. Es wurde keine `.uasset`- oder
  `.umap`-Datei gespeichert oder verändert.

## 2026-11-19 – WK7-M7, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Werkzeug:** C++, JSON und Markdown; kein Unreal-Editor-Assetwrite und kein Assetskript.
- **Änderung:** atomarer Berichtsrücklauf, externe Vorgangs-/Importhistorie, Revisionskonfliktprüfung,
  Personal-/System-/Ressourcen-/Infrastrukturwirkung, georeferenzierte Formations- und freie
  Kontrollfrontverschiebung sowie Automationstest wurden rein textbasiert umgesetzt.
- **Merge-Hinweis:** `MilStrategicBattleReportApplication.cpp`, Operations-/Sessionstrukturen und Validator,
  den lebenszyklusneutralen Paket-Hash, `WK7_CentralEuropeOperations.json` und den M7-Test gemeinsam
  übernehmen. Die Paketrevision M7 akzeptiert M1 bis M6. Bereits materialisierte M6-Pakete besitzen noch keine
  `SourceFrontRevision` und müssen vor einem M7-Rücklauf neu materialisiert werden. Keine `.uasset`- oder
  `.umap`-Datei gespeichert oder verändert.

## 2026-11-19 – WK7-M8, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Werkzeug:** C++, Slate, JSON und Markdown; kein Unreal-Editor-Assetwrite und kein Assetskript.
- **Änderung:** Operationsbedienung für drei Auflösungswege, Paketexport, atomarer externer Berichtimport,
  Auftrags-/Gefechts-/Aufklärungsoverlays, regionaler End-to-End- und 25-Berichte-Lasttest sowie Abschluss-
  dokumentation wurden rein textbasiert umgesetzt.
- **Merge-Hinweis:** `MilStrategicBattleResolution.cpp`, öffentliche Session-API, `SMilWorldMap`, das M8-
  Operations-JSON, Layouttest und `OperationsEndToEndSlice` gemeinsam übernehmen. Die Paketrevision M8
  akzeptiert M1 bis M7. Die vorhandene taktische Kartenreferenz wurde nur als Textpfad gelesen; keine
  `.uasset`- oder `.umap`-Datei wurde gespeichert oder verändert.

## Regeln

1. Binärassets nur über ein dokumentiertes, möglichst idempotentes Skript oder einen eindeutig beschriebenen
   Editor-Schritt ändern.
2. Vor dem Speichern alle betroffenen Binärdateien auflisten.
3. Nach dem Speichern Zeitpunkt, Werkzeug, Grund und reproduzierbare Eingaben hier eintragen.
4. Bei einem späteren Merge nicht beide Binärstände automatisch zusammenführen. Das Zielasset aus dem gewählten
   Branch übernehmen und das dokumentierte Skript beziehungsweise den Editor-Schritt des anderen Branches erneut
   anwenden.

## 2026-11-12 – WK6-M1, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Einheitenwertevertrag, textbasiertes JSON-Pilotpaket und Format-15-Migration wurden in C++/JSON
  umgesetzt; Dokumentation und Automationstest wurden ergänzt.
- **Merge-Hinweis:** keine `.uasset`- oder `.umap`-Datei betroffen. Das neue JSON-Paket und die C++-Migration
  müssen gemeinsam übernommen werden.

## 2026-11-12 – WK6-M2, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Personalkategorien, fiktive JSON-Seeds, revisionierter Sessionzustand, Historienprüfung und
  hierarchiesichere Aggregation wurden ausschließlich in C++/JSON und Dokumentation ergänzt.
- **Merge-Hinweis:** keine `.uasset`- oder `.umap`-Datei betroffen. Das aktualisierte WK6-JSON-Paket muss mit den
  neuen Personalstrukturen und der M1→M2-Paketrevision gemeinsam übernommen werden.

## 2026-11-12 – WK6-M3, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Ausrüstungskategorien, fiktive Systemvarianten und Seeds, revisionierter Sessionzustand,
  abgeleitete Kategorieansicht und Historienprüfung wurden in C++/JSON und Dokumentation ergänzt.
- **Merge-Hinweis:** keine `.uasset`- oder `.umap`-Datei betroffen. Das aktualisierte WK6-JSON-Paket, die neuen
  Ausrüstungsstrukturen und die Paketrevision M3 müssen gemeinsam übernommen werden.

## 2026-11-13 – WK6-M4, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Fähigkeitsdimensionen, deklarative Beitragsprofile, transiente Ableitung, Tests und
  Dokumentation wurden ausschließlich in C++/JSON/Markdown ergänzt.
- **Merge-Hinweis:** WK6-JSON, `MilStrategicCapabilities.cpp`, öffentliche Ergebnistypen, Paketvalidierung und
  M4-Test gemeinsam übernehmen. Den Fähigkeitsvektor nicht als zweite Wahrheit in die Session aufnehmen;
  unbekannte Fakten bleiben unvollständig statt null. Keine `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-13 – WK6-M5, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Bereitschaftsgrundwerte, datengetriebene Faktorprofile, transiente Ableitung, Historie und Tests
  wurden ausschließlich in C++/JSON/Markdown ergänzt.
- **Merge-Hinweis:** Paketrevision M5, `MilStrategicReadiness.cpp`, Sessionstrukturen und M5-Test gemeinsam
  übernehmen. Abgeleitete Bereitschaft nicht persistieren. Keine `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-13 – WK6-M6, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** atomare Einheitenwertevorgänge, Ressourcenbindungen, Tests und Dokumentation wurden nur in
  C++/JSON/Markdown ergänzt.
- **Merge-Hinweis:** Paketrevision M6, Operationsdatei, Sessionhistorie und M6-Test gemeinsam übernehmen. Keine
  `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-13 – WK6-M7, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Slate-Detail/Comparison, fünf View-Overlays, Tests und Dokumentation sind reine C++-/Markdown-
  Änderungen.
- **Merge-Hinweis:** `SMilWorldMap` und View-Model-Test gemeinsam übernehmen. Keine `.uasset`- oder
  `.umap`-Datei auswählen.

## 2026-11-13 – WK6-M8, Branch `weltkarte`

- **Binärdateien geändert:** keine.
- **Änderung:** Der vollständige regionale Einheitenwerte-Slice, das deterministische Erzeugungsskript,
  die lineare Hierarchieaggregation, Abschluss- und Skalierungstests sowie Dokumentation wurden ausschließlich
  in JSON, Python, C++ und Markdown umgesetzt.
- **Merge-Hinweis:** `WK6_CentralEuropeUnitValues.json`, `extend_worldmap_unit_values_m8.py`, Aggregationscode
  und M8-Tests gemeinsam übernehmen. Es wurde keine `.uasset`- oder `.umap`-Datei gespeichert.

## 2026-10-30 – WK-M1 bis WK-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Weltkartenmodus, Geodaten, Projektion und Darstellung ließen sich vollständig in C++ und Slate
  implementieren. Die bestehende Menükarte `Content/MilSim/Maps/L_MainMenu.umap` musste nicht gespeichert werden.
- **Erzeugte, aber ignorierte Dateien:** Visual-Studio-Projektdateien sowie Build-/Testausgaben in `Binaries/`,
  `Intermediate/` und `Saved/`; sie werden nicht gemergt.
- **Merge-Hinweis:** Änderungen betreffen nur Textdateien. Es ist kein Unreal-Asset aus diesem Branch zu wählen.

## 2026-10-30 – WK-M4 und WK-M5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Staaten, Verwaltungshierarchie und Infrastruktur liegen im textbasierten Datensatz
  `Content/MilSim/WorldMap/WK_TestRegion.json`; Darstellung und Routenfindung sind C++/Slate.
- **Packaging:** `Config/DefaultGame.ini` führt `MilSim/WorldMap` als Non-UFS-Verzeichnis mit, damit JSON-Daten
  auch in gepackten Fassungen als Dateien geladen werden können.
- **Merge-Hinweis:** Kein `.uasset` oder `.umap` auswählen. JSON und C++ normal textuell zusammenführen.

## 2026-10-30 – WK-M6, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Frontverlauf und Kontrollparameter sind JSON; Berechnung und Darstellung sind C++/Slate.
- **Merge-Hinweis:** Nur Textdateien zusammenführen.

## 2026-10-30 – WK-M7, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Verbände, Weltzeit, Bewegung, Ereignisse, Darstellung und Tests sind vollständig C++/Slate.
- **Merge-Hinweis:** Nur Textdateien zusammenführen; Build- und Testausgaben bleiben ignoriert.

## 2026-10-30 – WK-M8, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Session-Persistenz, Validierung und Werkzeuge sind C++/Slate; der Spielstand selbst ist JSON unter
  `Saved/` und wird nicht versioniert.
- **Merge-Hinweis:** Nur Textdateien zusammenführen; keine lokale Schnellspielstandsdatei übernehmen.

## 2026-10-30 – WK-M9, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Der Vertical Slice, die 50 Verbände, Beispielaufträge, Ereignisanzeige und Lasttests verwenden nur
  C++/Slate und die bestehenden Textdaten.
- **Merge-Hinweis:** Alle Änderungen sind normal textuell zusammenführbar; `Saved/` bleibt unversioniert.

## 2026-10-30 – WK2-M1, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Paket-/Sessionformat, Geometrie, Migration und Tests sind vollständig C++ und JSON-fähige Structs.
- **Merge-Hinweis:** Nur Textdateien zusammenführen; Formatversion 2 und Migrationspfade gemeinsam übernehmen.

## 2026-10-30 – WK2-M2, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** GeoJSON wird per Python in ein normalisiertes JSON-Paket und einen JSON-Importbericht überführt;
  Darstellung und Auswahl bleiben C++/Slate.
- **Merge-Hinweis:** Importskript, Paket, Bericht und Datenmodell gemeinsam übernehmen; Rohdaten unter `Saved/`
  werden nicht gemergt.

## 2026-10-30 – WK2-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Grenz-, Anspruchs-, Kontroll- und Revisionslayer sind C++-Structs und JSON; Slate zeichnet sie direkt.
- **Merge-Hinweis:** Datenmodell, Sessionformat, Importskript und neu erzeugtes Pilotpaket gemeinsam übernehmen.

## 2026-10-30 – WK2-M4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Infrastrukturvertrag, Import, Paket, Detailpanel und Tests sind vollständig C++/Slate, Python und JSON.
- **Merge-Hinweis:** Importskript, normalisiertes Paket, Importbericht und C++-Datenmodell gemeinsam übernehmen;
  die gepinnten Rohdaten unter `Saved/WorldMapSources` bleiben ignoriert.

## 2026-10-30 – WK2-M5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Verkehrsgraph, Routenmodell, dynamischer Sessionzustand, Import und Tests bestehen aus C++/Slate,
  Python und JSON.
- **Merge-Hinweis:** Paket, Importbericht, Importskript, Daten-/Sessionstructs und Tests gemeinsam übernehmen;
  Sessionformat 3 samt Migration nicht getrennt mergen. Rohdaten und Testberichte unter `Saved/` bleiben ignoriert.

## 2026-11-02 – WK2-M6, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Arbeitsort:** isolierter Worktree `D:\MilSimClaude-Weltkarte`; der parallel verwendete Haupt-Worktree und
  dessen Branch wurden nicht verändert.
- **Warum:** räumlicher Index, LOD, Labelpriorität, Layer, Suche, Paketvergleich, Importbericht und Tests sind
  vollständig C++/Slate, Python, Markdown und JSON.
- **Merge-Hinweis:** Nur Textdateien zusammenführen. Importskript und Importbericht gemeinsam übernehmen;
  technische Indexzellen niemals als fachliche Gebiete oder gespeicherten Sessionzustand mergen.

## 2026-11-02 – WK2-M7, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Arbeitsort:** isolierter Worktree `D:\MilSimClaude-Weltkarte`; der parallel verwendete Haupt-Worktree und
  dessen Branch wurden nicht verändert.
- **Warum:** regionaler Sessionaufbau, fiktiver Übungs-Overlay, 50-/500-Verbände-Abnahme, Persistenztests und
  Sichttest-Checkliste bestehen vollständig aus C++ und Markdown. Das reale Kartenpaket blieb unverändert.
- **Merge-Hinweis:** Nur Textdateien zusammenführen. Den Session-Overlay nicht in das statische Kartenpaket
  verschieben; seine Fiktionalitätsmarkierung und die Trennung von Verwaltungsgeometrie sind verbindlich.

## 2026-11-02 – Konzept WK3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Das Konzept für Staaten und militärische Strukturen sowie Status und Roadmap sind reine
  Markdown-Dokumentation.
- **Merge-Hinweis:** Nur Textdateien zusammenführen; insbesondere die Architekturgrenzen zwischen Kartenpaket,
  Streitkräftepaket, dynamischer Session und späterem Battle-Package erhalten.

## 2026-11-02 – WK3-M1, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Arbeitsort:** isolierter Worktree `D:\MilSimClaude-Weltkarte`; der Haupt-Worktree und sein Branch wurden
  nicht verändert.
- **Warum:** Streitkräftepaket, Validator, Sessionmigration, synthetischer Testdatensatz und Tests bestehen
  vollständig aus C++, JSON und Markdown.
- **Merge-Hinweis:** `MilStrategicForces`, Sessionformat 4, `WK3_TestForces.json` und die Migration gemeinsam
  übernehmen. Eine Format-4-Session ohne passende Paket-ID/-Revision oder Gliederungsreferenzen ist absichtlich
  ungültig; Build- und Testausgaben unter `Binaries/`, `Intermediate/` und `Saved/` bleiben ignoriert.

## 2026-11-02 – WK3-M2, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Arbeitsort:** isolierter Worktree `D:\MilSimClaude-Weltkarte`; der Haupt-Worktree blieb unverändert.
- **Warum:** Akteursdefinitionen, Sessionzustand, Mitteleuropa-Pilotdaten und Tests sind vollständig C++, JSON
  und Markdown.
- **Merge-Hinweis:** Akteursfelder, Sessionformat 5 und `WK3_CentralEuropeForces.json` gemeinsam übernehmen.
  Infrastrukturkontrolle nicht als Besitzliste in Akteur oder Kartenregion verschieben.

## 2026-11-02 – WK3-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Werkzeug:** `Scripts/Python/export_worldmap_force_structures.py`; reines Python ohne Unreal-Editor.
- **Warum:** Die vorhandenen taktischen Organisationsdaten werden als normalisierte JSON-Sollstrukturen für die
  Weltkarte exportiert. Vorhandene `.uasset`-Templates werden nur über ihre stabile ID referenziert.
- **Merge-Hinweis:** Exportskript, Override-Metadaten, `organizations.json`-SHA im Quellenmanifest, erweitertes
  C++-Strukturmodell und generierten Strukturabschnitt gemeinsam übernehmen. Nach Konflikten den Export erneut
  ausführen und mit `--check` prüfen; keine Organisations-Assets aus diesem Branch auswählen.

## 2026-11-02 – WK3-M4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Werkzeug:** `Scripts/Python/export_worldmap_force_hierarchy.py`; reines Python/JSON ohne Unreal-Editor.
- **Warum:** Fiktive Formationen, Hierarchie, Alias und Revisionsnachweis sind vollständig textbasiert; vorhandene
  Kartenorte und taktische Templates werden nur per stabiler ID referenziert.
- **Merge-Hinweis:** Hierarchiequelle, beide Exportskripte, Sessionformat 6 und C++-Validator gemeinsam mergen.
  Nach Konflikten zuerst den Strukturexport, dann den Hierarchieexport ausführen und beide mit `--check` prüfen.
  Keine `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-02 – WK3-M5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Soll-/Istzustand, Reserve/Mobilisierung, Unterstellungsverlauf, Migration und Tests sind reine
  C++-Sessiondaten und Markdown-Dokumentation.
- **Merge-Hinweis:** Sessionformat 7, Formationszustand, Unterstellungsänderungen und Migration gemeinsam
  übernehmen. Unbekannte Werte nicht als Nullbestand interpretieren und operative Eltern nicht in die statische
  Paket-Hierarchie zurückschreiben.

## 2026-11-02 – WK3-M6, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Bedienung, Suche, taktische Zeichen, Berechtigungen, technischer Controller und Automationstest sind
  vollständig in C++ und Markdown umgesetzt.
- **Merge-Hinweis:** Suche, UI-Auswahl, Berechtigungsgrenze und Controller gemeinsam übernehmen. Karte und
  Hierarchie müssen dieselbe `FormationId` behalten; Controllerereignisse dürfen keine Diplomatie- oder
  Gefechtssemantik erhalten.

## 2026-11-03 – WK3-M7, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Werkzeug:** `Scripts/Python/export_worldmap_force_hierarchy.py`; reines Python/JSON ohne Unreal-Editor.
- **Warum:** Der regionale Slice, 50 fiktive Formationen, Skalierungstests und Sichttest sind vollständig
  textbasiert beziehungsweise in C++ umsetzbar.
- **Merge-Hinweis:** Quelle, Exportskript, generiertes Streitkräftepaket und linearen Hierarchieaufbau gemeinsam
  übernehmen. Nach Konflikten Struktur- und Hierarchieexport mit `--check` prüfen. Keine `.uasset`- oder
  `.umap`-Datei auswählen.

## 2026-11-03 – Konzept WK4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Das internationale Politiksystem, seine Meilensteine und die neue Fensteranordnung sind zunächst
  ausschließlich als Markdown-Konzept festgelegt.
- **Merge-Hinweis:** `CONCEPT_WORLDMAP4.md`, Roadmap und Status gemeinsam übernehmen. Die verbindliche
  Fensterregel bei späteren UI-Merges erhalten: Politik/Militär links senkrecht, Overlays rechts senkrecht.

## 2026-11-03 – WK4-M1, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Werkzeug:** `Scripts/Python/export_worldmap_politics.py`; reines Python/JSON ohne Unreal-Editor.
- **Warum:** Politikpaket, 66 fiktive Beziehungen, Vertrags-/Zieldefinitionen, Sessionformat 8 und Tests sind
  vollständig textbasiert beziehungsweise C++.
- **Merge-Hinweis:** Politikquelle, Exportskript, Paket, C++-Vertrag und Sessionformat 8 gemeinsam übernehmen.
  Nach Konflikten Politikexport mit `--check` prüfen; unbekannte politische Werte nicht als Nullwert auslegen.

## 2026-11-03 – WK4-M2, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Drei-Spalten-Layout, gemeinsamer Auswahlzustand, Overlaysteuerung und Tests sind vollständig in
  C++/Slate und Markdown umgesetzt.
- **Merge-Hinweis:** `SMilWorldMap`, Layoutvertrag und Sichttest gemeinsam übernehmen. Die Reihenfolge bleibt
  Politik/Militär links, Karte mittig, Overlays rechts; politische Overlay-Schalter dürfen keine Session ändern.

## 2026-11-03 – WK4-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Beziehungsbefehl, Revisionshistorie, Validator, Matrix, Kartenkonturen und Tests sind vollständig in
  C++/Slate und Markdown umgesetzt.
- **Merge-Hinweis:** Sessionzustand, Revisionsvalidator und beide politischen Overlays gemeinsam übernehmen.
  Overlayfarben bleiben aus der Beziehungsmatrix abgeleitet; keine Verwaltungsgeometrie oder Unreal-Binärassets
  als politische Beziehung speichern.

## 2026-11-04 – WK4-M4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Verträge, Zugangsklauseln, Berechtigungsprüfung, Overlaykonturen und Tests sind reine C++-/Slate-
  und Markdown-Änderungen.
- **Merge-Hinweis:** Vertragszustand, Revisionshistorie und Zugangsklauseln gemeinsam übernehmen. Zugriff immer
  gegen `InfrastructureStates.ControllerStateId` prüfen; keine Verwaltungsgeometrie und kein `.uasset` als
  Zugangsrecht speichern.

## 2026-11-04 – WK4-M5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Ziele, Angebote, Fristverarbeitung, Ereignishistorie, UI-Texte und Tests sind vollständig in C++/
  Slate und Markdown umgesetzt.
- **Merge-Hinweis:** Angebotszustand und `FMilPoliticalEvent` gemeinsam übernehmen. Angebote dürfen einen Vertrag
  erst bei Annahme materialisieren; Ereignisse nicht nachträglich umschreiben oder in UI-Zustand verschieben.

## 2026-11-04 – WK4-M6, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Zustandsautomat, Kriegserklärung, Vertragswirkung, Ereignisverknüpfung, Szenarioanzeige und Tests
  sind reine C++-/Slate- und Markdown-Änderungen.
- **Merge-Hinweis:** formalen Automaten, Schutzvertragsprüfung und `PoliticalEventId` gemeinsam übernehmen.
  Krieg/Frieden dürfen weder Front- noch Gefechtsassets erzeugen; keine `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-04 – WK4-M7, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** politische KI-Planung, Faktoren, Staffelung, Ausführung, UI-Text und Tests sind vollständig C++/
  Slate und Markdown.
- **Merge-Hinweis:** `FMilPoliticalAIDecision`, Faktoren und `NextPoliticalPlanningAt` gemeinsam übernehmen.
  KI-Ausführung muss über die politischen Befehlsgrenzen laufen; keinen automatischen Krieg oder Actor-Tick
  ergänzen und keine Binärassets auswählen.

## 2026-11-05 – WK4-M8, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** regionaler Szenarioinitialisierer, End-to-End-/Leistungstest, Statusanzeige, Sichttest und
  Abschlussdokumentation sind vollständig in C++/Slate und Markdown umgesetzt.
- **Merge-Hinweis:** `InitializeRegionalPoliticalSlice`, den Aufruf aus `SMilWorldMap`, den M8-Automationstest
  und die Abschlussdokumentation gemeinsam übernehmen. Keinen zweiten UI-eigenen Szenarioaufbau wieder
  einführen; statische Politikpakete nicht in die Session kopieren und keine `.uasset`- oder `.umap`-Datei
  auswählen.

## 2026-11-05 – Konzept WK5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Umfang, Datenmodell, Schnittstellen, Budgets und acht Meilensteine für Ressourcen und strategische
  Logistik sind ausschließlich als Markdown-Konzept festgelegt.
- **Merge-Hinweis:** `CONCEPT_WORLDMAP5.md`, Roadmap und Status gemeinsam übernehmen. Die Trennung zwischen
  ortsgebundenem Bestand, zeitbezogener Transportkapazität und politischem Zugang erhalten. Strategische
  Ressourcen dürfen taktische Supply-Tags referenzieren, aber weder taktische `.uasset`-Bestände duplizieren
  noch `MilSimWorldMap` von `MilSimGame` abhängig machen.

## 2026-11-05 – WK5-M1, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Werkzeug:** `Scripts/Python/export_worldmap_logistics.py`; reines Python/JSON ohne Unreal-Editor.
- **Warum:** Logistikvertrag, fiktive Quelle, reproduzierbares Paket, Sessionformat 9, Ladepfad und Tests sind
  vollständig textbasiert beziehungsweise C++.
- **Merge-Hinweis:** Quelle, Exportskript, generiertes Logistikpaket, C++-Vertrag und Sessionformat 9 gemeinsam
  übernehmen. Nach Konflikten den Export mit `--check` prüfen. Statische Definitionen/Seeds nicht in die Session
  kopieren, unbekannte Bestände nicht als Null interpretieren und keine `.uasset`-Datei auswählen.

## 2026-11-05 – WK5-M2, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Lager-/Formationsinventare, Reservierungen, Transaktionshistorie, Bilanzvalidator, Status und Tests
  sind reine C++-/Slate- und Markdown-Änderungen.
- **Merge-Hinweis:** Inventarzustände, Befehlsgrenzen, `FMilStrategicResourceTransaction` und Validator gemeinsam
  übernehmen. Reservierte Menge nicht vom Gesamtbestand abziehen; Transfers müssen atomare Gegenbuchungen
  behalten. Keine Seeddefinition in die Session kopieren und keine Binärassets auswählen.

## 2026-11-05 – WK5-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Bedarf, Verbrauch, Versorgungsstatus, Marschtreibstoffreservierung, UI-Text und Automationstest
  sind reine C++-/Slate- und Markdown-Änderungen.
- **Merge-Hinweis:** abgeleitete Bedarfe, Verbrauchsbuchungen, die Reservierungsfelder am Marschauftrag und den
  logistikfähigen `AdvanceHours`-Pfad gemeinsam übernehmen. Treibstoff vor `IssueMove` reservieren, ausschließlich
  aus der Marschreservierung verbrauchen und ungenutzte Mengen bei Ankunft oder Blockade freigeben. Keine
  `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-05 – WK5-M4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Werkzeug:** `Scripts/Python/export_worldmap_logistics.py`; reines Python/JSON ohne Unreal-Editor.
- **Warum:** Kapazitätsprofile, Transportpool-Seeds, Routensuche, Zeitfensterreservierungen, Migration, Status
  und Tests sind vollständig textbasiert beziehungsweise C++/Slate.
- **Merge-Hinweis:** Quelle, Export, Paket, Sessionformat 10 und `MilStrategicTransport.cpp` gemeinsam
  übernehmen. Transitrecht nicht durch Bündnis oder militärischen Zugang ersetzen; Kanten- und Poolkapazität
  immer gemeinsam je Stunde prüfen. Keine `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-05 – WK5-M5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Aufträge, Transporte, Störungen, Transportinventare, Verlustbuchungen, Migration, Status und Tests
  sind ausschließlich C++-/Slate- und Markdown-Änderungen.
- **Merge-Hinweis:** Sessionformat 11, `MilStrategicShipment.cpp`, Logistikbuchungen und Transportvalidator
  gemeinsam übernehmen. Ladung beim Start atomar Quelle→Transport und bei Lieferung Transport→Ziel buchen;
  bei erfolgloser Umleitung weder Ladung noch Fortschritt zurücksetzen. Keine `.uasset`- oder `.umap`-Datei
  auswählen.

## 2026-11-09 – WK5-M6, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Werkzeug:** `Scripts/Python/export_worldmap_logistics.py`; reines Python/JSON ohne Unreal-Editor-Assetwrite.
- **Warum:** Standort- und Rezeptdefinitionen, Produktions-/Reparaturaufträge, Ressourcenbuchungen, Migration,
  Status und Tests sind ausschließlich C++-, JSON-, Python-, Slate- und Markdown-Änderungen.
- **Merge-Hinweis:** Quelle, Export, Logistikpaket, Sessionformat 12 und `MilStrategicFacilities.cpp` gemeinsam
  übernehmen. Produktionseingänge vor dem Zyklus reservieren und Ausgänge nur als `Production` buchen;
  Infrastrukturkapazität erst nach gebuchtem Reparaturmaterial erhöhen. Keine `.uasset`- oder `.umap`-Datei
  auswählen.

## 2026-11-09 – WK5-M7, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Logistikarbeitsfläche, fünf View-Overlays, deterministischer Planer, Sessionformat 13, Status und
  Tests sind ausschließlich C++-/Slate- und Markdown-Änderungen.
- **Merge-Hinweis:** `MilStrategicLogisticsAI.cpp`, die KI-Entscheidungsstrukturen, Sessionformat 13 und die
  Slate-Ansichten gemeinsam übernehmen. Wertungsfaktoren und Ablehnungsgründe persistieren; KI-Ausführung muss
  weiter ausschließlich die vorhandenen autorisierten Auftragsbefehle aufrufen. Keine `.uasset`- oder
  `.umap`-Datei auswählen.

## 2026-11-11 – WK5-M8, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** regionaler Logistikinitialisierer, Format-13→14-Migration, kompakte Sessionhistorie,
  Skalierungsoptimierungen, Abschluss-/Leistungstest, Statusanzeige und Dokumentation sind ausschließlich
  C++-/Slate- und Markdown-Änderungen.
- **Merge-Hinweis:** `InitializeRegionalLogisticsSlice`, Sessionformat 14, JSON-Callbacks, den indizierten
  Transportfortschritt und den M8-Test gemeinsam übernehmen. Alte objektbasierte Transaktionsarrays müssen
  weiterhin ladbar bleiben; kompakte Zeilen vor der strengen Bilanzprüfung vollständig expandieren. Keine
  `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-22 – GS-M4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Ergebnisbildung, Spielinstanz-Lebenszyklus, JSON-Ausgabe, Tests und Dokumentation sind reine
  C++-/Markdown-Änderungen.
- **Merge-Hinweis:** `MilBattleGateway`, `UMilGameInstance` und den Integrationstest gemeinsam übernehmen. Die
  Resultdateien unter `Saved/Battles` sind Laufzeitprodukte und gehören nicht in Git; keine `.uasset`- oder
  `.umap`-Datei auswählen.

## 2026-11-22 – GS-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Bestandskürzung, Laufzeitkategorien, Zustandsinitialisierung, Baselines, Tests und Dokumentation
  sind ausschließlich C++-/Markdown-Änderungen.
- **Merge-Hinweis:** Gateway und Szenariosubsystem gemeinsam übernehmen, weil Ergebnisbildung Kategorien,
  Vorschäden und Anfangsvorräte aus dem Szenario liest. Keine `.uasset`- oder `.umap`-Datei auswählen.

## 2026-11-25 – GS-M5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Geoprojektion, taktische Ziel-/Aufstellungsdaten, Rückkehrzustand, Saveformat 2, Tests und
  Dokumentation sind ausschließlich C++-/Markdown-Änderungen.
- **Merge-Hinweis:** `MilBattleGateway`, `UMilScenarioSubsystem`, `UMilGameInstance` und `MilSaveGame` gemeinsam
  übernehmen. Saveformat 2 persistiert den Battle-Request, Seitenabbildung, Ergebnisbaselines und
  Stationsmunition; Laufzeitdateien unter `Saved` sowie `.uasset`-/`.umap`-Dateien nicht übernehmen.

## 2026-11-26 – GS-M6, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Levelübergabe, atomarer Rücklaufadapter, Operationsoberfläche, Tests und Dokumentation sind reine
  C++-/Markdown-Änderungen. `Saved/WorldMap/GS_ActiveBattleSession.json` ist nur ein Laufzeitprodukt.
- **Merge-Hinweis:** `MilStrategicBattleRequest`, `SMilWorldMap`, `SMilWorldMenu` und `SMilShell` gemeinsam
  übernehmen; sonst fehlen entweder atomare Anwendung oder Spielinstanz-Delegates. Keine Dateien aus `Saved`,
  keine `.uasset`- und keine `.umap`-Datei übernehmen.

## 2026-11-26 – WK8-M1, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Freies-Spiel-Vertrag, Szenariopaket, Sessionformat-17-Migration, Test und Dokumentation bestehen
  ausschließlich aus C++-, JSON- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicFreePlay`, das neue Sessionfeld samt 16→17-Migration und
  `WK8_CentralEuropeFreePlay.json` gemeinsam übernehmen. Keine Dateien aus `Saved`, keine `.uasset`- und keine
  `.umap`-Datei auswählen.

## 2026-11-27 – WK8-M2, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Auswahlvertrag, atomarer Session-Builder, Slate-Bedienfluss, Automationstest und Dokumentation sind
  ausschließlich C++- und Markdown-Änderungen.
- **Merge-Hinweis:** `MilStrategicFreePlay`, `SMilWorldMap` und `MilWorldMapFreePlayTests` gemeinsam übernehmen.
  Der Startfluss setzt den gewählten Akteur erst nach vollständiger Initialisierung auf `Human`; diese Reihenfolge
  nicht in UI-Sonderlogik duplizieren. Keine Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei wählen.

## 2026-11-27 – WK8-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Zielzustände, Auswertung, Sessionformat-18-Migration, Slate-Anzeige, JSON-Szenarioziele, Tests und
  Dokumentation bestehen ausschließlich aus C++-, JSON- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicFreePlay`, Sessionformat 18, `SMilWorldMap`, das WK8-JSON und den erweiterten
  Test gemeinsam übernehmen. Abschlussfelder nicht ohne Paketrevision oder Migration einzeln mergen. Keine
  Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-11-27 – WK8-M4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Phasenvertrag, atomarer Orchestrator, Sessionformat-19-Migration, Slate-Anbindung, Test und
  Dokumentation bestehen ausschließlich aus C++- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicFreePlay`, Sessionformat 19, `MilStrategicSimulation`, `SMilWorldMap` und den
  erweiterten WK8-Test gemeinsam übernehmen. `+6 h` darf nach dem Merge nicht wieder die einzelnen Fachsysteme
  direkt aufrufen. Keine Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-11-27 – WK8-M5, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Strategischer KI-Planer, Entscheidungshistorie, Sessionformat-20-Migration, Slate-Anzeige, Test und
  Dokumentation bestehen ausschließlich aus C++- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicFreePlay`, Sessionformat 20, `MilStrategicSimulation`, `SMilWorldMap` und den
  erweiterten WK8-Test gemeinsam übernehmen. Die KI darf nach dem Merge nicht direkt Sessioncontainer ändern,
  sondern muss `SetFrontAssignment` und `SetOperationOrder` verwenden. Keine Dateien aus `Saved`, keine
  `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-11-27 – WK8-M6, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Ereignisdefinitionen, Anwendungshistorie, Sessionformat-21-Migration, JSON-Szenariodaten, Tests und
  Dokumentation bestehen ausschließlich aus C++-, JSON- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicFreePlay`, Sessionformat 21, das WK8-Szenario-JSON und den erweiterten WK8-Test
  gemeinsam übernehmen. Produktionsereignisse müssen die bestehende `CreateProductionOrder`-Grenze behalten.
  Keine Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-11-27 – WK8-M7, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Die Freies-Spiel-Lage, Ereignisanzeige und der Abschlussbericht sind eine reine Slate-/Markdown-
  Änderung und leiten alle Werte aus dem vorhandenen Sessionzustand ab.
- **Merge-Hinweis:** `SMilWorldMap` zusammen mit dem WK8-M6-Ereignisvertrag übernehmen. Keine eigene UI-Uhr oder
  Ereigniskopie einführen. Keine Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-11-27 – WK8-M8, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** End-to-End- und Leistungsprüfung, Periodenbuchungs-Verdichtung, Sichttest und Abschlussdokumentation
  bestehen ausschließlich aus C++- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicFreePlay` und den erweiterten WK8-Test gemeinsam übernehmen. Nur fortlaufende,
  unreservierte Verbrauchsbuchungen desselben strategischen Schritts dürfen verdichtet werden; Reservierungen,
  Transfers, Verluste und Produktion bleiben einzeln. Keine Dateien aus `Saved`, keine `.uasset`- und keine
  `.umap`-Datei auswählen.

## 2026-11-29 – WK9-Konzept, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Der Kampagnenvertrag und die acht geplanten Meilensteine wurden ausschließlich als Markdown-Konzept
  festgelegt.
- **Merge-Hinweis:** `CONCEPT_WORLDMAP9.md`, `ROADMAP.md` und `STATUS.md` gemeinsam übernehmen. Das Konzept setzt
  auf der vollständigen WK8-Session auf und darf nicht als paralleler Kampagnenzustand umgesetzt werden. Keine
  Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-11-29 – WK9-M1, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Kampagnenvertrag, Sessionformat-22-Migration, fiktives JSON-Paket, Automationstest und Dokumentation
  bestehen ausschließlich aus C++-, JSON- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicCampaign`, `MilStrategicSimulation`, das WK9-JSON und den WK9-Test gemeinsam
  übernehmen. Format 21 muss kampagnenlos migrieren; `Configured` darf beim Merge nicht automatisch einen
  Weltzustand starten. Keine Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-11-29 – WK9-M2, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Atomarer Kampagnenstart, Prologdefinition und -sicht, Sessionformat 23, Tests und Dokumentation sind
  ausschließlich Änderungen an C++-, JSON- und Markdown-Dateien.
- **Merge-Hinweis:** `MilStrategicCampaign`, `MilStrategicSimulation.h`, WK9-JSON und Kampagnentest gemeinsam
  übernehmen. Paketrevision `wk9-m2-atomic-start-prologue-v1` ist bindend. Format 22 bewahrt nur konfigurierte
  Auswahl; Texte gehören nicht in den Save. Keine Dateien aus `Saved`, keine `.uasset`- und keine `.umap`-Datei
  auswählen.

## 2026-12-01 – WK9-M3, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Kapiteldefinitionen, Bedingungsauswertung, Übergangshistorie, Format-24-Migration, Tests und
  Dokumentation bestehen ausschließlich aus C++-, JSON- und Markdown-Änderungen.
- **Merge-Hinweis:** `MilStrategicCampaign`, `MilStrategicSimulation`, WK9-JSON und Kampagnentest gemeinsam
  übernehmen. Paketrevision `wk9-m3-chapters-transitions-v1` und Sessionformat 24 gehören zusammen. Keine Dateien
  aus `Saved`, keine `.uasset`- und keine `.umap`-Datei auswählen.

## 2026-12-01 – WK9-M4, Branch `weltkarte`

- **Binärdateien verändert:** keine.
- **Warum:** Weltzustandsfingerabdruck, persistierter Erhaltungsbeleg, Sessionformat 25, Regressionstest und
  Dokumentation bestehen ausschließlich aus C++-, JSON- und Markdown-Änderungen.
- **Merge-Hinweis:** `MilStrategicCampaign`, `MilStrategicSimulation.h`, WK9-JSON und Kampagnentest gemeinsam
  übernehmen. Paketrevision `wk9-m4-state-preservation-v1` und Format 25 gehören zusammen. Alte Übergänge dürfen
  beim Merge nicht nachträglich als verifiziert markiert werden. Keine Dateien aus `Saved`, keine `.uasset`- und
  keine `.umap`-Datei auswählen.
