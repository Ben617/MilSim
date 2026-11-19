# Weltkarten-Textdaten

`WK2_CentralEurope.json` wird reproduzierbar aus Natural Earth 1:10m erzeugt. Natural Earth stellt seine Raster-
und Vektordaten als Public Domain bereit. Der Datensatz ist eine kartografisch vereinfachte technische Grundlage
und keine politische oder rechtliche Aussage.

## Festgelegte Quelle

- Repository: `https://github.com/nvkelso/natural-earth-vector`
- Commit: `ca96624a56bd078437bca8184e78163e5039ad19`
- Commit-Datum: 2022-06-02
- Lizenz: Public Domain, `https://www.naturalearthdata.com/about/terms-of-use/`
- Grenzpolitik der Quelle: de-facto-Grundansicht mit gesonderten umstrittenen Linien; siehe
  `https://www.naturalearthdata.com/about/disputed-boundaries-policy/`

Die exakten Quelldateien, URLs und SHA-256-Prüfsummen stehen in `WK2_CentralEurope.import.json`.
WK2-M3 ergänzt daraus die separaten Natural-Earth-Landgrenzlinien. WK2-M4 ergänzt die gepinnten Layer für
wichtige Orte, Flugplätze und Häfen. WK2-M5 ergänzt Straßen und Bahnlinien. Die Quelle verwendet laut eigener Richtlinie
standardmäßig eine de-facto-Ansicht; MilSim speichert diese Linien deshalb nur als benannten Referenzlayer und
nicht als unveränderliche Wahrheit oder als tatsächliche Kontrolle.

Seit WK2-M6 enthält der Importbericht zusätzlich die erwarteten Objektzahlen sowie getrennte Listen für Warnungen
und Fehler. Die zwei Warnungen kennzeichnen die abstrahierten Wasserverbindungen und die simulierten Verkehrswerte.
Die Kartenoberfläche kann Bericht und Paket gemeinsam laden und prüft Quellenprüfsummen und Objektzahlen.

## Reproduzieren

Die neun bis WK2-M5 verwendeten GeoJSON-Dateien werden in einen nicht versionierten Ordner unter
`Saved/WorldMapSources` geladen. Danach:

```powershell
python Scripts/Python/import_worldmap_natural_earth.py `
  --source-dir Saved/WorldMapSources/natural-earth-vector/geojson `
  --output Content/MilSim/WorldMap/WK2_CentralEurope.json `
  --report Content/MilSim/WorldMap/WK2_CentralEurope.import.json `
  --commit ca96624a56bd078437bca8184e78163e5039ad19 `
  --tolerance 0.015
```

Das Skript filtert Deutschland und direkte Nachbarstaaten, entfernt außereuropäische Gebietsteile aus dem
Pilotpaket, wandelt GeoJSON `[Längengrad, Breitengrad]` in MilSim `[Breitengrad, Längengrad]` um und erzeugt
vereinfachte, textbasierte Multi-Polygone. Punktobjekte werden der feinsten enthaltenen Verwaltungsregion
zugeordnet. Technische Vereinfachungspunkte sind keine Spielkacheln.

Der WK2-M5-Graph ist bewusst strategisch abstrahiert: Straßen- und Bahnlinien werden an nahe wichtige Orte
gebunden und auf Korridore reduziert. Wasserverbindungen werden deterministisch zwischen benachbarten importierten
Häfen erzeugt; sie sind keine Behauptung über konkrete reale Fahrpläne oder Schifffahrtsrouten. Kapazitätsklassen,
Geschwindigkeiten und die für das Pilotgebiet verwendete Normalspur sind technische Simulationsannahmen, keine
amtlichen Belastbarkeitsangaben.

WK2-M6 baut beim Laden einen rein technischen, nicht serialisierten räumlichen Index auf. Dessen Zellen sind keine
Regionen und besitzen weder politische noch militärische Bedeutung. Darstellungs-LOD, kollisionsgeprüfte Labels,
Suche nach Name/stabiler ID/Quell-ID und Paketvergleich arbeiten auf den stabilen Fachobjekten des JSON-Pakets.

WK2-M7 belässt das reale Paket ohne erfundene Ansprüche, Kontrolle oder Fronten. Die bedienbare Abschlussdemo fügt
diese drei Ebenen ausschließlich als ausdrücklich fiktiven, gespeicherten Übungszustand hinzu. Die 50 Verbände und
ihre Startaufträge werden deterministisch auf tatsächlich vorhandene Knoten und Kanten verteilt. Der Sichttest ist
in `docs/WK2_M7_SIGHT_TEST.md` beschrieben.

## WK3-M1-Streitkräftepaket

`WK3_TestForces.json` ist ein kleines, vollständig synthetisches Paket zur Prüfung des WK3-Datenvertrags. Namen,
Hierarchie, Standorte, Gliederungen und taktische Template-IDs sind fiktive technische Testwerte und keine Aussage
über reale Streitkräfte oder politische Verhältnisse. Das Paket ist an `WK_TestRegion.json` gebunden, nicht an das
reale Mitteleuropa-Pilotpaket. Optionale Beziehungen werden im strikten JSON-Schema explizit als leere IDs geführt.

Der Datensatz prüft Quellen- und Qualitätsangaben, stabile Aliasauflösung, Akteurs-/Struktur-/Formationsreferenzen,
eine Brigade mit zwei Bataillonen sowie die Migration alter WK2-Sessions. Statische Definitionen verbleiben im
Paket; der Spielstand speichert nur Paket-ID/-Revision, `StructureDefinitionId` und den dynamischen Zustand.

`WK3_CentralEuropeForces.json` bindet die zehn realen Kartenstaaten an strategische Akteurs-IDs und vorhandene
Hauptstadtknoten. Es enthält keine reale Truppenlage und keine Namen amtierender Personen. Die generische
Führungsrolle und die Zielprofilreferenz sind als `Derived` markiert. Tatsächliche Infrastrukturkontrolle bleibt
im Sessionzustand und kann deshalb von Staatsgebiet und Verwaltungsgrenzen abweichen.

Seit WK3-M3 enthält dasselbe Paket 91 normalisierte, ausdrücklich fiktive Sollgliederungen aus den vorhandenen
taktischen Organisationsdaten. Sie werden ohne Laden oder Verändern der `.uasset`-Vorlagen erzeugt:

```powershell
python Scripts/Python/export_worldmap_force_structures.py
python Scripts/Python/export_worldmap_force_structures.py --check
```

`worldmap_structure_overrides.json` ergänzt für ältere `existing`-Einträge ausschließlich die in der Quelle
fehlende Ebene. Der Export prüft Kindreferenzen und Ebenenfolge; der C++-Validator prüft zusätzlich den gesamten
Graphen und eindeutige taktische Template-IDs.

WK3-M4 ergänzt die ausdrücklich fiktive Quelle `Scripts/Data/worldmap_exercise_hierarchy.json`. Sie nutzt reale
Ortsnamen ausschließlich als vorhandene Kartenreferenzen und ist keine Aussage über reale Verbände oder
Stationierungen. Reproduzieren und prüfen:

```powershell
python Scripts/Python/export_worldmap_force_structures.py
python Scripts/Python/export_worldmap_force_hierarchy.py
python Scripts/Python/export_worldmap_force_structures.py --check
python Scripts/Python/export_worldmap_force_hierarchy.py --check
```

Die Reihenfolge ist verbindlich: erst Sollstrukturen, dann Formationen. Die Session referenziert den statischen
Baum nur über Paketrevision, Formation-ID und Struktur-ID.
