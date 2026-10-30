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
