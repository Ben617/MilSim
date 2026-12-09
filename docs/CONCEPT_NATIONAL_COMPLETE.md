# Kapitel NV – Nationen vervollständigen (Vorgabe des Benutzers 2026-12-06)

Vorgabe: „Mach die angefangenen Nationen fertig mit Einheiten, suche alle Einheitentypen und baue sie; denke auch an
die strategische und taktische Luftverteidigung.“

## 1. Bestand (Bericht `Saved/Reports/ForceCatalog.md`, Stand 2026-12-03)

Alle sechs Staaten (DEU, USA, RUS, GBR, CHN, FRA) haben nationale Soldaten, Kampffahrzeuge, Schiffe und Flugzeuge.
In den Gliederungen stehen aber noch **allgemeine Fahrzeuge** (Anzahl der Gliederungen, in denen sie vorkommen):

| Allgemeines Fahrzeug | CHN | FRA | DEU | RUS | USA | GBR | Rolle |
|---|---|---|---|---|---|---|---|
| CommandTruck | 32 | 34 | – | 32 | 36 | 34 | Gefechtsstand, Führungsfahrzeug |
| CommsMast | 14 | 14 | 15 | 12 | 15 | 14 | Richtfunk/Funkmast |
| Satcom | 14 | 14 | 15 | 12 | 15 | 14 | Satellitenfunk |
| EW | 9 | 9 | 11 | 9 | 9 | 9 | Elektronische Kampfführung |
| SmallUAV | 9 | 9 | 11 | 9 | 12 | 9 | Kleindrohne |
| Workshop | 12 | 12 | – | 12 | 13 | 12 | Instandsetzung |
| EngineerTruck / EngineerTank / MineClearer / BridgeLayer | 6/4/4/4 | 6/4/4/4 | 7/5/5/5 | 5/3/3/3 | 6/4/4/4 | 6/4/4/4 | Pioniere |
| RadarTruck / RadarTrailer | 3/4 | 3/4 | 4/4 | 2/5 | 3/6 | 3/4 | Artillerieortung / Luftraumradar |
| SAMCommand | 3 | 3 | 5 | 3 | 3 | 3 | Feuerleitung Flugabwehr |
| FieldGun | 1 | 1 | 1 | 1 | 1 | 1 | gezogenes Geschütz |
| Jeep / SpecialForces | 6/3 | 9/3 | – | 3/– | 5/– | 9/3 | leichte Fahrzeuge |
| SAMLauncher / MLRS / MortarCarrier | – | – | 3/4/3 | – | – | – | DEU ohne nationales Muster |
| ATGMCarrier | – | – | – | – | – | 3 | GBR |

Dazu fehlen laut den Kapiteln ND, NU und NE: S-400 (RUS), US-Panzerbrigade und Airborne über die Kompanie hinaus,
russisches Panzerregiment und VDV-Bataillon, Hubschrauber der VKS über den Trupp hinaus.

**Luftverteidigung heute:** je Staat ein Flakpanzer (`AAGun`) und **ein** Startgerät (`SAMLauncher`); Feuerleitung
und Radar sind allgemein. Die Ersetzung allgemein → national kennt je Staat nur **ein** Startgerät. Dadurch landet
z. B. in Russland das Tor-M2 auch dort, wo ein S-400 hingehört.

## 2. Mechanik (vorhanden, keine neue Simulation nötig)

- Flugabwehrsystem = Feuerleitung + Radar + abgesetzte Startgeräte. Ein Startgerät feuert nur mit Zielzuweisung
  durch Radar bzw. Feuerleitung im Umkreis (`docs/CONCEPT_LAND.md` §1.5, A-M7).
- Reichweite nach oben je Waffe (`EMilAirReach`): Tiefflug, normal, alle Höhen. Zielgröße und Kleinzielfeuerleitung
  gegen Drohnen (A-M12).
- Flugzeuge der Luftunterstützung sind im Einsatz echte Fahrzeuge und können abgeschossen werden. Abstandswaffen
  lösen 6–25 km vor dem Ziel aus (C-M6): Nur weitreichende Flugabwehr erreicht den Träger.

**Taktisch** heißt hier: Heeresflugabwehr bei der Truppe – tragbare Flugkörper, Flakpanzer, Nahbereichssysteme
(VSHORAD/SHORAD) und mittlere Reichweite (MRAD) bis Bataillon. **Strategisch** heißt: Flugabwehrraketen großer
Reichweite der Luftwaffe bzw. Luftverteidigungstruppe (LRAD) mit Frühwarnradar, Feuerleitung und Startgeräten bis
Bataillon/Regiment.

**Grenze:** Abwehr ballistischer Raketen (THAAD, S-500, Arrow) braucht ballistische Ziele, die es in der Simulation
nicht gibt. Solche Systeme werden **nicht** gebaut; die Langstreckensysteme wirken gegen Flugzeuge, Hubschrauber,
Drohnen und Marschflugkörper. Ebenso keine C-RAM-Abwehr gegen Granaten (keine abfangbaren Geschosse).

## 3. Zielbestand Luftverteidigung je Staat

| Staat | VSHORAD (Trupp) | SHORAD (Fahrzeug) | MRAD | LRAD (strategisch) | Radar |
|---|---|---|---|---|---|
| DEU | Fliegerfaust Stinger | Ozelot (Wiesel 2 LeFlaSys), Skyranger 30, Gepard | IRIS-T SLM | Patriot | TRML-4D, Patriot AN/MPQ-65, Feuerleitstand |
| USA | Stinger MANPADS | Avenger, M-SHORAD | NASAMS (IFPC) | Patriot | Sentinel AN/MPQ-64, AN/MPQ-65, ECS |
| RUS | Igla-S / Verba | Strela-10M3, Tor-M2, Pantsir-S1, Tunguska | Buk-M3 | S-400 (S-300V4) | 96L6E, 92N6E, Kuppel-/Gefechtsstand 55K6E |
| GBR | Starstreak LML | Stormer HVM | Sky Sabre (CAMM) | – (Sky Sabre höchste Stufe) | Giraffe AMB |
| CHN | QW-2 / FN-16 | PGZ-09, HQ-17A | HQ-16 | HQ-9B | HT-233, Feuerleitstand |
| FRA | Mistral 3 | Serval Mistral, VL MICA | VL MICA / Crotale NG | SAMP/T NG | Ground Fire 300, Feuerleitstand |

Gliederungen: Trupp → Zug → Batterie → Bataillon (Heer); Feuereinheit → Staffel/Batterie → Bataillon/Regiment
(Luftwaffe). Gemischte Verbände (z. B. russische Flugabwehrbrigade: Buk + Tor) erst, wenn die Einzelsysteme stehen.

## 4. Zielbestand übrige Rollen (nationale Muster statt allgemein)

| Rolle | DEU | USA | RUS | GBR | CHN | FRA |
|---|---|---|---|---|---|---|
| Gefechtsstand | (vorh.) | M1087 FMTV mit Kabine | KamAZ-Kabine (R-142) | MAN SV Kabine | Shaanxi Kabine | Kerax Kabine |
| Fernmelde / Satellit | HX mit Kabine | WIN-T auf FMTV | R-416 auf KamAZ | Falcon auf MAN SV | auf Shaanxi | auf Kerax |
| EloKa | Fuchs EloKa | TLS (Stryker) | Borisoglebsk-2 (MT-LB), Krasukha | Landseer-Kabine | Kabine | VAB EloKa |
| Kleindrohne | Aladin | Puma RQ-20 | Orlan-10 | Puma | ASN-209 (klein) | DRAC |
| Instandsetzung | (vorh.) | M1089 Werkstatt | KamAZ-Werkstatt | MAN SV Werkstatt | Shaanxi Werkstatt | Kerax Werkstatt |
| Brückenleger | Leguan | M1074 JABS | MTU-72 | Titan | GQL-111 | PTA (Leclerc) |
| Pionierpanzer | Kodiak | M1150 ABV | IMR-3M | Trojan | GCZ-110 | EBG |
| Minenräumer | Keiler | M1150 ABV | BMR-3M | Trojan (Pflug) | GZM-003 | Souvim |
| Pionier-Lkw | (vorh.) | M1083 | KamAZ | MAN SV | Shaanxi | Kerax |
| Artillerieortung | COBRA | AN/TPQ-53 | Zoopark-1M | MAMBA | SLC-2 | COBRA |
| gez. Geschütz | – | M777 | 2A65 Msta-B | L118 | PL-96 | TRF1 |
| Jeep | – | (JLTV) | UAZ Patriot | Land Rover Wolf | BJ2022 | VLTT P4 |
| Spezialkräfte | – | – | – | Supacat HMT | – | VLFS |
| DEU-Lücken | MARS II, Mörser-Wiesel, Startgerät nach Zuordnung | | | | | |

Die Liste wird je Meilenstein per Websuche geprüft (Bezeichnung, Masse, Leistung, Geschwindigkeit, Reichweite, Maße;
Quelle mit Abrufdatum in `source`, wie in NR-4). Was sich nicht belegen lässt, ist als Schätzung gekennzeichnet.
Modelle aus dem Teilebaukasten (`Scripts/Blender/milkit.py`), gattungstypisch und frei gestaltet.

## 5. Meilensteine

| Meilenstein | Inhalt | Prüfung |
|---|---|---|
| **NV-M1 Taktische Luftverteidigung** | VSHORAD-Trupps, SHORAD- und MRAD-Fahrzeuge mit Radar/Feuerleitung je Staat, Gliederungen bis Bataillon; Ersetzung so, dass jede Gliederung ihr eigenes System führt | Katalogtest, Gefechtstest Flugabwehr je Ebene |
| **NV-M2 Strategische Luftverteidigung** | LRAD je Staat (S-400 neu), Frühwarnradar, Feuerleitung, Gliederung bis Bataillon/Regiment | Test: Startgerät feuert mit Zuweisung auf einen Träger vor dem Abwurf |
| **NV-M3 Führung, Fernmelde, EloKa, Drohnen** | nationale Muster für CommandTruck, CommsMast, Satcom, EW, SmallUAV | `ForceSelectPurity`: keine allgemeinen Führungsfahrzeuge |
| **NV-M4 Pioniere** | Brückenleger, Pionierpanzer, Minenräumer, Pionier-Lkw | Pioniertests mit nationalen Fahrzeugen |
| **NV-M5 Artillerie und Rest** | Artillerieortung, gezogene Geschütze, Jeeps, Spezialkräfte, Werkstatt, DEU-Lücken (MARS II, Mörser) | Katalogtest |
| **NV-M6 Fehlende Gliederungen** | US-Panzerbrigade, Airborne-Bataillon/-Brigade; RUS Panzerregiment, VDV-Bataillon, Hubschrauber der VKS | Katalogtest, Aufstellung |
| **NV-M7 Abschluss** | Bericht ohne allgemeine Fahrzeuge (außer begründet), Modellprüfung, Lastfälle, Doku | volle Testreihe |

## 6. Offene Fragen an den Benutzer (Vorschläge gelten, bis du anders entscheidest)

1. **Raketenabwehr (THAAD, S-500, Arrow):** nicht bauen, weil es keine ballistischen Ziele gibt? Vorschlag: ja,
   weglassen.
2. **Altgeräte:** Gepard (DEU) und Tunguska (RUS) bleiben als zusätzliche Auswahl neben den aktuellen Systemen?
   Vorschlag: ja.
3. **Stand der Daten:** 2022 wie bisher? Vorschlag: ja.

## 7. Umsetzung

### NV-M1 und NV-M2 Luftverteidigung (2026-12-06)

Die offenen Fragen aus §6 gelten mit den Vorschlägen: keine Raketenabwehr, Gepard und Tunguska bleiben, Datenstand 2022.

**Mechanik (eine Änderung):**
- Ein Startgerät mit Zuweisung (`bNeedsRadar`) bekämpft Luftziele bis zur Reichweite des zuweisenden Radars im
  Feuerleitbereich (3 km), nicht nur bis zu seiner eigenen Sicht (1 km).
- Dafür gibt es `UMilVehicleSystemsSubsystem::GetAirCoverageRange`, genutzt in `UMilCombatSubsystem`.
- Ohne diese Änderung hätten weitreichende Systeme nie weiter als 1 km gewirkt.

**Daten** (`Scripts/make_nv_data.py`; Zeilen „Kapitel NV“; Quellen `Data/Real/SOURCES.md`):
- **21 Flugkörper:**
  - je Staat eine tragbare Waffe: Stinger, Verba, Starstreak, QW-2, Mistral 3;
  - SHORAD: 9M333, 9M338, 57E6, HQ-17, VL MICA, CAMM, AMRAAM;
  - MRAD: IRIS-T SL, 9M317M, HQ-16;
  - LRAD: PAC-2 GEM-T (DEU/USA), 48N6E3, HQ-9B, Aster 30.
- **Neue Spalten:** `guided_speed_mps` (Waffen) und `radar_range_m` (Fahrzeuge).
- **22 Fahrzeuge:**
  - Ozelot, Avenger, Strela-10M3, Pantsir-S1, Buk-M3 und HQ-17 mit eigenem Radar;
  - Startgeräte NASAMS, HQ-16, VL MICA und S-400;
  - Radare mit Feuerleitung: TRML-4D, Patriot-Radar (DEU/USA), Sentinel, Kupol, 92N6E, 96L6E, Giraffe AMB, HQ-16-Radar,
    HT-233, GM200, Ground Fire 300.
- **Nationale Flugkörper für vorhandene Fahrzeuge:** Patriot, IRIS-T SLM, Tor-M2K, Sky Sabre, HQ-9, SAMP/T sowie Stormer
  und Serval (Starstreak bzw. Mistral statt Platzhalterkanone). Dazu die Flugabwehrschützen aller sechs Staaten.
- **Ersetzung durch alle Ebenen:**
  - Die allgemeine Feuerleitung wird je Staat zu einem nationalen Radar.
  - Das allgemeine Startgerät ist jetzt das System mittlerer Reichweite: USA NASAMS, CHN HQ-16, FRA VL MICA, DEU
    IRIS-T SLM.
  - Strategische Systeme stehen ausdrücklich in ihren Gliederungen.
- **Gliederungen:**
  - Allgemeine Vorlagen aus `Scripts/Python/add_nv_orgs.py`: Fliegerfausttrupp und -zug, Batterie mit
    eigenständigen Systemen, Feuereinheit und Batterie mit abgesetzten Startgeräten, Flugabwehrbataillon,
    Flugabwehrraketengruppe der Luftwaffe.
  - Dazu 67 nationale Gliederungen vom Trupp bis zum Bataillon bzw. Regiment, zum Beispiel DEU Heeresflugabwehrbataillon
    und Flugabwehrraketengruppe Patriot, RUS ZRDN Buk-M3 und ZRP S-400.
- **Modelle:** 22 Modelle aus `Scripts/Blender/build_vehicles11.py`, gattungstypisch nach vorhandenen Familien.

**Tests:**
- `MilSim.Data.NationAirDefense`: 26 Gliederungen führen über alle Ebenen nur nationale Flugabwehr, und jedes Startgerät
  hat ein Radar.
- `MilSim.Game.Integration.AirDefenseRange`: Ein Patriot-Startgerät mit Radarzuweisung startet auf einen Hubschrauber,
  der weit außerhalb seiner eigenen Sicht ist.
  Gemessen: Start bei 6,1 km (Radar 150 km, eigene Sicht 1 km).
- Gattungstabelle (`branches.csv`): Flugabwehr aller sechs Staaten und die Flugabwehrraketen der Luftwaffe von DEU und
  FRA reichen jetzt bis zum Bataillon. Patriot (USA) und Sky Sabre (GBR) stehen beim Heer (Gattung Flugabwehr).
- Nebenbei behoben: CRARRV, DCL und Type 90 ARV hatten ihre Länge nur im Asset (KG-S2), nicht in `vehicles.csv`. Ein
  neuer Import hätte sie zurückgedreht; die Länge steht jetzt in der Tabelle.
- Volle Testreihe 560 grün.

**Grenzen:**
- Flugkörperzahl je Startgerät, Schaden und Durchschlag kommen von der allgemeinen Vorlage.
- Fluggeschwindigkeiten und viele Fahrzeugmassen sind Schätzungen.
- Das Kupol-Modell hat keinen Radaraufbau (Wanne der Tunguska-Familie).
- Die Startgeräte von Pantsir und Buk haben ihre Kanonen bzw. ihr Zusammenspiel mit dem Ladefahrzeug nicht.
- **Achtung:** `Scripts/make_nation_data.py` überschreibt inzwischen von Hand nachgetragene Werte (z. B. Maße in
  `vehicles.csv`). Es soll nicht mehr ohne Abgleich laufen. Läuft es doch, muss danach `make_nv_data.py` folgen.

### NV-M3 Führung, Fernmelde, EloKa, Kleindrohnen (2026-12-07)

**Ergebnis:**
- 23 Fahrzeuge und 6 Kleindrohnen aus `Scripts/make_nv_data.py` (Abschnitt NV-M3, Zeilen „Kapitel NV“), Modelle mit
  `Scripts/Blender/build_vehicles11.py`:

  | Rolle | DEU | USA | RUS | GBR | CHN | FRA |
  |---|---|---|---|---|---|---|
  | Gefechtsstand | Wolf (vorh.) | M1087 FMTV | R-142NSA | MAN SV | Shaanxi | Kerax |
  | Richtfunk | HX 2 | WIN-T TCN | R-419L1 | Falcon | Shaanxi | ASTRIDE (Kerax) |
  | Satellitenfunk | SATCOMBw (HX 2) | WIN-T STT | R-441 | Reacher | Shaanxi | Syracuse (Kerax) |
  | EloKa | Fuchs EloKa | TLS (Stryker) | Leer-3 | Landseer | Shaanxi | Kerax |
  | Kleindrohne | Aladin | RQ-20B Puma | Orlan-10 | Desert Hawk III | CH-802 | Spy'Ranger 330 |

- Je Staat und Rolle eine Zeile in `nation_replace.csv`; damit führen alle Gliederungen der sechs Staaten auf allen
  Ebenen die nationalen Muster. `MilSim.Game.ForceSelectPurity` prüft, dass keine nationale Gliederung mehr ein
  allgemeines Führungs-, Fernmelde-, EloKa- oder Drohnenfahrzeug führt.
- Kleindrohnen stehen in `aircraft.csv` und kopieren die Vorlage `SmallUAV`: Zielgröße (sehr klein), Flugverhalten und
  Sensor bleiben, nur Masse, Geschwindigkeit, Reichweite und Maße sind national. Modelle sind Flächenflugzeuge statt des
  allgemeinen Quadrokopters.
- Modellprüfung 275/275.

**Grenzen:**
- Aufbauten (Kabine, Mast, Schüssel) sind gattungstypisch auf dem nationalen Lkw-Fahrgestell, nicht dem einzelnen Muster
  nachgebaut. Chinesische und französische Fahrzeuge haben keine belegte Typenbezeichnung.
- Fuchs EloKa und TLS tragen die Waffenstation ihrer Fahrzeugfamilie im Modell; die Vorlage EloKa hat keine Waffe.
- Die Kleindrohne fliegt weiter wie die Vorlage (Schwebeflug möglich), obwohl die nationalen Muster Flächenflugzeuge
  sind.

### NV-M4 Pioniere (2026-12-07)

**Ergebnis:**
- 24 Fahrzeuge aus `Scripts/make_nv_data.py` (Abschnitt NV-M4), Modelle mit `build_vehicles11.py` auf den
  Pionierfamilien:

  | Rolle | DEU | USA | RUS | GBR | CHN | FRA |
  |---|---|---|---|---|---|---|
  | Brückenleger | Leguan | M1074 JAB | MTU-72 | Titan | Typ 84 | PTA |
  | Pionierpanzer | Kodiak | M9 ACE | IMR-3M | Terrier | ZTZ-96-Fahrgestell | EBG VAL |
  | Minenräumer | Keiler | M1150 ABV | BMR-3M | Trojan | ZTZ-96-Fahrgestell | AMX-30 B2 DT |
  | Pionier-Lkw | HX 2 | M1157 FMTV | KamAZ-43118 | MAN SV | Shaanxi | Kerax |

- Je Staat und Rolle eine Zeile in `nation_replace.csv`; `ForceSelectPurity` prüft auch die Pioniervorlagen.
- Fähigkeiten (Brücke legen, Räumen, Bauen) kommen unverändert von der Vorlage.

**Grenzen:**
- Die chinesischen Pionierpanzer haben keine belegte Typenbezeichnung; Brückenleger Typ 84 statt der GQL-111 (Lkw), weil
  die Brückenlegerfamilie Ketten hat.
- Frankreichs SPRAT (Lkw) fehlt aus demselben Grund; der PTA steht für den Brückenleger.
- Die Modelle sind die gattungstypische Pionierfamilie in den nationalen Maßen, nicht dem einzelnen Muster nachgebaut.
  Die Familie ist mindestens 3,74 m breit: Die Modelle von MTU-72 und Typ 84 sind deshalb breiter als real; die
  Simulation behält die echte Breite. Der M9 ist mit Planierschild 7,8 m lang (Modell und Simulation).
- Russland: BMR-3M (T-90-Fahrgestell, Werte geschätzt) statt UR-77; die UR-77 wäre mit 15,5 t als Minenräumer nur ein
  Drittel so stark wie die übrigen (Datenbericht).

### NV-M5 Artillerieortung, Werkstatt, Geschütze, leichte Fahrzeuge (2026-12-07)

**Ergebnis:**
- 27 Fahrzeuge aus `Scripts/make_nv_data.py` (Abschnitt NV-M5):

  | Rolle | DEU | USA | RUS | GBR | CHN | FRA |
  |---|---|---|---|---|---|---|
  | Artillerieortung | COBRA | AN/TPQ-53 | Zoopark-1M | MAMBA | SLC-2 | COBRA |
  | Werkstatt | (vorh.) | FMTV | MTO-AT-M1 | MAN SV | Shaanxi | Kerax |
  | gez. Geschütz | – | M777A2 | 2A65 Msta-B | L118 | PL-96 | TR-F1 |
  | Geländewagen | (vorh.) | JLTV | UAZ-469 | Land Rover Wolf | BJ2022 | VLTP-NP |
  | Spezialkräfte | – | – | – | RWMIK | Mengshi | VPS 2 |
  | Sonstiges | MARS II, Wiesel 2 Mörser | | | Panther CLV (Panzerabwehr) | | |

- `ForceSelectPurity` prüft diese Vorlagen mit; Ausnahme: das gezogene Geschütz in Deutschland (die Bundeswehr hat keins).

**Grenzen:**
- Ohne eigene Websuche: Muster und Werte sind Gedächtnis und in den Zeilen so gekennzeichnet.
- Waffen kommen von der Vorlage. Die Geschütze schießen mit der Kanone der Vorlage, das Kaliber steht nur im Modell.
- Zoopark-1M und MAMBA fahren real auf Ketten, hier auf der Lkw-Familie.
- Das Modell des Wiesel-2-Mörsers ist die Wiesel-Familie mit Waffenstation; das Mörserrohr ist nur angedeutet.
- Der Radaranhänger (Luftraumbeobachtung, `RadarTrailer`) bleibt allgemein: kein belegtes nationales Anhängerradar.

### NV-M6 Fehlende Gliederungen (2026-12-07)

**Ergebnis:**
- Sechs allgemeine Vorlagen aus `Scripts/Python/add_nv6_orgs.py` (eigene Ableitung, ungeprüft):
  - `DA_Org_LeArtBttr`: leichte Artilleriebatterie mit Führung und 6 gezogenen Geschützen.
  - `DA_Org_FschJgBtl`: Luftlandebataillon mit Stabskompanie, 3 Kompanien und Mörserzug.
  - `DA_Org_FschJgBrig`: Luftlandebrigade mit 3 Bataillonen, Aufklärung, Pionieren, leichter Artillerie und Versorgung.
  - `DA_Org_PzRgt`: Panzerregiment nach östlichem Muster mit 3 Panzerbataillonen, 1 Mot-Schützenbataillon, Artillerie,
    Flugabwehr, Aufklärung, Pionieren und Versorgung.
  - `DA_Org_KHubZg`: Kampfhubschrauberzug mit 4 Maschinen.
  - `DA_Org_KHubStaffel`: Kampfhubschrauberstaffel mit 2 Zügen, also 8 Maschinen.
- 26 nationale Gliederungen aus `Scripts/make_nv_data.py` (`ORGS6`). Das achte Feld setzt die Gattung; bei Russland
  ist das `AirForceAviation`.

  | Gliederung | DEU | USA | RUS | GBR | CHN | FRA |
  |---|---|---|---|---|---|---|
  | Panzerbrigade bzw. -regiment | (vorh.) | ABCT (Tank) | Tankovy polk | Armoured Bde | Schwere komb. Brigade | Brigade blindée |
  | Luftlandebataillon | – (Regimenter) | Airborne Inf Bn | PDB (VDV) | Para Bn | LL-Bataillon | RPIMa |
  | Luftlandebrigade | – | Airborne BCT | (Regiment vorh.) | 16 AA Bde | LL-Brigade | 11e BP |
  | Kampfhubschrauber Zug/Staffel | Tiger | AH-64E | Ka-52 (VKS) | Apache | Z-10 | Tigre |

- Gattungstabelle: Großbritannien, China und Frankreich erhalten bei der Panzertruppe die Brigade
  (`BRANCH_ECHELONS6`).
- `ForceSelectPurity` prüft die neuen Gliederungen je Staat mit.

**Grenzen:**
- Die Stärken sind allgemein abgeleitet und nicht geprüft. Die Brigaden heißen deshalb „vereinfacht“.
- Die Luftlandebrigaden haben keine eigenen Fallschirmfahrzeuge, die Gruppen fahren die nationalen leichten Fahrzeuge.
- Transporthubschrauber-Verbände gibt es nur als Luftlandegruppe (`SquadAir`); eine eigene Transportstaffel ist nicht gebaut.

### NV-M7 Abschluss (2026-12-07)

- **Allgemeine Fahrzeuge in Staatengliederungen** (Auswertung aus `Saved/Reports/ForceCatalog.md`):
  - Radaranhänger (`RadarTrailer`) in den Brigaden und Regimentern aller Staaten. Begründung: Es gibt kein belegtes
    nationales Anhängerradar.
  - Gezogenes Geschütz (`FieldGun`) einmal in Deutschland. Begründung: Die Bundeswehr hat keins.
  - Sonst keine allgemeinen Fahrzeuge und keine allgemeinen Soldaten.
- **Modelle:** 326/326. Seit NV-M5 sind keine Modelle dazugekommen.
- **Lastfälle (Stichprobe):**
  - `Stress.Fight_5000`: 6,07 / p99 9,70 ms.
  - `World.Mech_5000`: 8,34 / p99 13,98 ms.
  - Beide liegen im Budget.
- **Offen:**
  - `CrossingFormation.Defile` schwankt im vollen Lauf; im Abschlusslauf war er grün (560/560, siehe `docs/STATUS.md`).
  - Sichttest der neuen Modelle.
  - Werte aus NV-M5 noch per Websuche belegen. **Nachtrag 2026-12-09:** Belegt per Websuche (Tabelle `SRC5` in
    `make_nv_data.py`, Abruf 2026-12-09). Berichtigt wurden:
    - UAZ-469: Reichweite 650 km.
    - Land Rover Wolf: Reichweite 510 km.
    - BJ2022: 140 PS.
    - VLTP-NP: Ford Everest, 3,5 t, 150 PS.
    - RWMIK: 4,7 t.
    - MARS II: 500 PS.
    - Wiesel 2 Mörser: 4,8 t.

    Ungeprüft bleiben SLC-2 und die Werkstattwagen.
