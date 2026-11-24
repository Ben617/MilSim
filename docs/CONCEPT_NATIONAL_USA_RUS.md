# Kapitel NU – Nationale Daten USA und Russland (freigegeben 2026-11-24, abgeschlossen 2026-11-24)

Wunsch des Benutzers (2026-11-24): nach dem Tarnkonzept „USA + RU“, also dasselbe wie Kapitel ND (Deutschland)
und Kapitel AU (Aufklärer) für die USA und Russland.

## 1. Bestand (Bericht `Saved/Reports/ForceCatalog.md`)

| | USA | Russland |
|---|---|---|
| Kampftruppen | Armor bis Bataillon, Mechanized Infantry (M2A3) bis Brigade, Infantry (HMMWV, Stryker, UH-60) bis Bataillon | Panzer (T-72B3M, T-90M) bis Bataillon, Mot-Schützen (BMP-3, BTR-82A, Tigr) bis Brigade, Luftsturmgruppe (Mi-8) |
| Kampfunterstützer | Field Artillery (M109A7, HIMARS) bis Bataillon, Engineers bis Bataillon, AH-64E (Trupp) | Artillerie (2S19M2, BM-21) bis Bataillon, Pioniere bis Bataillon, Tunguska (Trupp), Ka-52 (Trupp) |
| Aufklärung, Führung, Basis, Spezialkräfte, sonstige | **fehlen** | **fehlen** |
| Marine, Luftwaffe | **fehlen** | **fehlen** |
| Soldaten | Leader, Rifleman, MG, Panzerabwehr | ebenso |
| Ersetzung über alle Ebenen | **nein** (Stab und Versorgung allgemein) | **nein** |

Die Gattungstabelle `branches.csv` hat für beide schon Rollen. Ihre Größen sind aber noch die alten, nicht nach einer
Vorgabe wie bei Deutschland.

## 2. Vorschlag: Rollentabelle je Staat

Gleiche Rollen wie bei Deutschland. Die Gattungen und Größen folgen der jeweiligen Gliederung; **ungeprüft, bitte
bestätigen oder ändern**.

### USA

| TSK | Rolle | Gattung | Größen |
|---|---|---|---|
| Heer (Army) | Kampftruppen | Armor; Mechanized Infantry (Bradley); Infantry (leicht, Stryker); Airborne | jeweils bis Brigade (BCT) |
| | Kampfunterstützer | Field Artillery bis Bataillon; Cavalry (Aufklärung) bis Squadron; Engineers bis Bataillon; Air Defense (M-SHORAD, Patriot) bis Batterie; Aviation (AH-64, UH-60) bis Kompanie | |
| | Führungsunterstützer | Signal; HQ | Zug, Kompanie |
| | Basis | Logistik (Brigade Support Battalion) bis Bataillon; Maintenance, Medical bis Kompanie | |
| | Spezialkräfte | Special Forces (ODA) und Ranger | bis Kompanie |
| | sonstige | CBRN bis Kompanie; PSYOP und EW als PLATZHALTER bis Zug | |
| Marine (Navy/Marine Corps) | Infanterie | Marine Rifle Squad bis Bataillon | |
| | Schiffe | Zerstörer Arleigh Burke, Fregatte Constellation | Einzelschiff |
| | Strukturen | Zerstörergeschwader | |
| Luftwaffe (Air Force) | Infanterie | Security Forces bis Kompanie | |
| | Kampfflugzeuge / Bomber / Erdkampf | F-35A bzw. F-16; B-1B; A-10 | Rotte, Schwarm, Staffel (Vorräte wie ND-M7) |

### Russland

| TSK | Rolle | Gattung | Größen |
|---|---|---|---|
| Heer (Landstreitkräfte) | Kampftruppen | Panzertruppen bis Regiment; Mot-Schützen bis Brigade; Luftlandetruppen (VDV, BMD-4M) bis Regiment | |
| | Kampfunterstützer | Artillerie bis Bataillon; Aufklärung (BRM-3K bzw. Tigr) bis Bataillon; Pioniere bis Bataillon; Truppenluftabwehr (Tunguska, Tor-M2) bis Batterie | |
| | Führungsunterstützer, Basis | wie USA | |
| | Spezialkräfte | Speznas bis Kompanie | |
| | sonstige | ABC-Abwehr (RChBZ) bis Kompanie; EloKa und PsyOps als PLATZHALTER bis Zug | |
| Marine | Infanterie | Marineinfanterie bis Bataillon | |
| | Schiffe | Fregatte Admiral Grigorowitsch, Korvette Steregushchiy | Einzelschiff |
| | Strukturen | Flottille | |
| Luft- und Weltraumkräfte | Flugabwehr | S-400 bis Bataillon | |
| | Hubschrauber | Ka-52, Mi-8 bis Kompanie | |
| | Kampfflugzeuge / Bomber / Erdkampf | Su-35S; Su-34; Su-25SM | Rotte, Schwarm, Staffel |

## 3. Vorgehen

Gleiche Wege wie Kapitel ND und AU:
- Gattungstabelle;
- Gliederungen durch Ersetzung;
- Staatsersatz über alle Ebenen (`nation_replace.csv`) mit eigenen Soldatentypen;
- Werte per Websuche mit Quelle;
- Modelle per Blender-Skript aus dem Teilebaukasten.

Fahrzeuge, für die es noch kein Modell gibt, sind eigene Schritte. Neu wären je Staat etwa 12 bis 15 Fahrzeuge,
Schiffe und Flugzeuge.

## 4. Meilensteine

| Nr. | Inhalt |
|---|---|
| **NU-M1** | Gattungstabelle beider Staaten nach §2 (nach Freigabe); Staatsersatz über alle Ebenen mit eigenen Soldatentypen |
| **NU-M2** | Aufklärung beider Staaten (Kapitel AU für USA/RUS): Spähtrupp bis Bataillon bzw. Squadron, Drohnentrupp, Spähfahrzeug mit Modell |
| **NU-M3** | Heer USA: fehlende Gattungen und Größen, Fahrzeuge mit Werten und Modellen |
| **NU-M4** | Heer Russland: ebenso |
| **NU-M5** | Marine beider Staaten |
| **NU-M6** | Luftwaffe beider Staaten (Vorräte der Luftunterstützung, Flugabwehr) |
| **NU-M7** | Abschluss: Abgleich mit der Tabelle, Bericht, volle Testreihe, Lastfälle unverändert |

## 5. Offene Fragen an den Benutzer

1. **Rollentabellen (§2):** passen sie so, oder willst du sie wie bei Deutschland selbst vorgeben?
2. **Spähfahrzeug je Staat:**
   - USA: M3A3 Bradley (Kavallerie der Panzerbrigade) oder M1127 Stryker RV?
   - Russland: BRM-3K oder BRDM-2? Der Tigr-M ist schon vorhanden.
3. **US Marine Corps:** als Infanterie der Marine (wie das Seebataillon) oder als eigene Teilstreitkraft?
4. **Umfang je Sitzung:** Vorschlag NU-M1 und NU-M2 zuerst, dann Heer, Marine, Luftwaffe; beide Staaten jeweils
   zusammen.

**Entscheidungen des Benutzers (2026-11-24):**
1. Rollentabellen: keine eigene Vorgabe, **der Vorschlag in §2 gilt**.
2. Spähfahrzeuge: **beide** je Staat, also USA M3A3 Bradley und M1127 Stryker RV, Russland BRM-3K und BRDM-2.
3. US Marine Corps als **eigene Teilstreitkraft**. Die Kräfteauswahl bekommt dafür einen eigenen Reiter (neue
   Teilstreitkraft `MilSim.Service.MarineCorps`).

## 6. Umsetzung

### NU-M1 Gattungstabelle und Ersetzung durch alle Ebenen (2026-11-24)
- **Gattungstabelle** (`Data/Real/branches.csv`): USA und Russland nach §2, Größen wie in der Tabelle.
  - **USA, Heer:**
    - Kampftruppen bis Brigade, neu Airborne;
    - Kavallerie bis Squadron (Bataillon);
    - Flugabwehr und Heeresflieger bis Kompanie (Batterie);
    - Special Forces/Ranger bis Kompanie;
    - ABC-Abwehr; PSYOP und EW als PLATZHALTER.
  - **USA, weitere Teilstreitkräfte:**
    - **Marine Corps als eigene Teilstreitkraft** mit Marineinfanterie bis Bataillon;
    - Marine mit Zerstörern, Fregatten und Zerstörergeschwader;
    - Luftwaffe mit Security Forces, Kampfflugzeugen, Bombern und Erdkampf.
  - **Russland:**
    - Heer wie in §2: Panzertruppen bis Regiment, VDV bis Regiment, Speznas bis Kompanie;
    - Marine mit Marineinfanterie, Fregatten, Korvetten und Flottille;
    - Luft- und Weltraumkräfte mit S-400, Hubschraubern, Kampfflugzeugen, Jagdbombern und Erdkampf.
  - Gattungen, die noch keine Einträge haben, erscheinen schon in der Auswahl. Ihre Einheiten folgen in NU-M2
    bis NU-M6.
- **Neue Tags:**
  - `MilSim.Service.MarineCorps` (Reiter „Marine Corps“; die Einheiten stehen im Fenster Land);
  - `MilSim.Branch.MarineInfantry`, `MilSim.Branch.Destroyer`;
  - `MilSim.Branch.AirForceAviation`: Hubschrauber der VKS. Die Gattung `Aviation` gehört zum Heer; der Ka-52 stand
    deshalb vorher im Heer.
- **Code:**
  - `MilSim::ForceSelect::AllServices()` hat fünf Reiter, Weltraum bleibt der letzte.
  - Neu ist `WindowOfService()`, das Fenster der Auswahl je Teilstreitkraft.
- **Ersetzung durch alle Ebenen** (`Data/Real/nation_replace.csv`):
  - **Soldaten:** je Staat alle 22 Grundtypen, dafür 36 neue Soldatentypen in `soldiers.csv`. Wer ein Gewehr trägt,
    hat M4A1 bzw. AK-74M. Die übrigen behalten die allgemeine Waffe (PLATZHALTER).
  - **Fahrzeuge,** soweit es nationale gibt:
    - USA: Panzer, Schützenpanzer, Radpanzer, Panzerhaubitze, HMMWV, Lkw, HIMARS;
    - Russland: dazu Tunguska.
  - Die Einfuhr legt 54 (USA) bzw. 49 (Russland) automatische Kopien der allgemeinen Untergliederungen an.
- **Ergebnis:** Kein Katalogeintrag der USA und Russlands führt mehr allgemeine Soldaten. Der Test
  `ForceSelectPurity` prüft das jetzt für alle Staaten. Allgemein bleiben Führungs-, Versorgungs- und
  Pionierfahrzeuge; nationale Muster folgen in NU-M3 und NU-M4.
- **Tests:** `MilSim.Core.ForceSelect.Table` (Tabelle USA/RUS, Marine Corps, Fenster), `ForceSelectPurity`,
  `RealDeployment` (keine allgemeinen Soldaten, auch keine Fahrer).

### NU-M2 Aufklärung USA und Russland (2026-11-24)
- **Vier Spähfahrzeuge** (`Data/Real/vehicles.csv`, Quellen in der Zeile; Panzerung als Schätzung gekennzeichnet):

  | Fahrzeug | Vorlage | Kennwerte |
  |---|---|---|
  | M3A3 Bradley CFV | Schützenpanzer | 27,6 t, 600 PS, 64 km/h, Wärmebild, M242 25 mm mit mehr Munition |
  | M1127 Stryker RV | Spähwagen | 17,9 t, 350 PS, 100 km/h, Wärmebild, Sensorkopf LRAS3 (Höhe 3,0 m geschätzt) |
  | BRM-3K Rys | Schützenpanzer | 19,6 t, 500 PS, 70 km/h, Wärmebild, 2A72 30 mm |
  | BRDM-2 | Spähwagen | 7,0 t, 140 PS, 95 km/h, **ohne** Wärmebild |

- **PLATZHALTER:**
  - Sitze und Stationen kommen von der Vorlage. M3A3 und BRM-3K haben also 9 Sitze statt real 5 bzw. 6.
  - Der BRM-3K behält die Lenkflugkörper-Station des Schützenpanzers, real hat er keine.
  - M1127 und BRDM-2 führen die Waffe der Vorlage. Eine 12,7-mm- bzw. 14,5-mm-Waffe fehlt in den Daten.
- **Gliederungen** (`organizations.csv`), je Fahrzeug durch Ersetzung der allgemeinen Aufklärung:
  - Spähtrupp, Spähzug mit Drohnentrupp, Kompanie (Troop) und Bataillon (Squadron), alle im Katalog;
  - USA: „Cavalry Squadron M3A3 (ABCT)“ und „… M1127 (SBCT)“;
  - Russland: Aufklärungsbataillon BRM-3K bzw. BRDM-2.
- **Staatsersatz:** Der allgemeine Spähwagen wird bei den USA zum M1127, bei Russland zum BRDM-2. Das gilt in allen
  Gliederungen, also auch für die Aufklärungszüge der Bataillone.
- **Modelle:**
  - neues Skript `Scripts/Blender/build_vehicles5.py`, gattungstypisch und frei gestaltet;
  - M3A3 wie der M2A3; M1127 wie der M1126 mit Sensorkopf; BRM-3K mit BMP-Wanne und Kastenturm mit Radar;
    BRDM-2 mit Bootswanne und Kegelturm;
  - Maße aus `models.csv`, Prüfung bestanden; im Lizenzregister eingetragen.
- **Test:** `MilSim.Game.Recon.NationalScouts` (Staat, Wärmebild, Gattung, mindestens 6 Spähfahrzeuge je Bataillon).

### NU-M3 Heer USA (2026-11-24)
- **Acht Fahrzeuge** (`vehicles.csv`, Quellen in der Zeile) und **Staatsersatz** in allen USA-Gliederungen:

  | Vorlage | Muster | Kennwerte |
  |---|---|---|
  | Flakpanzer | M-SHORAD SGT Stout (Stryker) | Masse je Quelle 19 bis 29 t, hier 21 t geschätzt; Waffen der Vorlage (real XM914 30 mm und Stinger) |
  | Startgerät | M903 Patriot | Maße wie das deutsche Patriot-Modell (Schätzung) |
  | Mörserträger | M1064A3 | 12,8 t, 275 PS, 64 km/h |
  | Panzerabwehr | M1167 HMMWV TOW | 5,9 t |
  | Versorgung | M977 HEMTT | 10,2 x 2,44 x 2,84 m, 91 km/h |
  | Kraftstoff | M978 HEMTT | 2500 gal Kraftstoff |
  | Sanität | M997A3 HMMWV | 3,9 t |
  | Bergung | M88A2 HERCULES | 63,5 t, 1050 PS (nur eine Quelle) |

- **Gliederungen** (33, alle im Katalog), aus den allgemeinen Vorlagen:
  - Airborne Squad, Platoon und Company;
  - M-SHORAD Section, Platoon und Battery; Patriot Launching Station und Battery (Gattung Flugabwehr des Heeres);
  - Signal Platoon und Company; HQ Platoon und HHC;
  - Distribution Team, Platoon und Company; Brigade Support Battalion;
  - Maintenance Team und Platoon; Field Maintenance Company;
  - Medical Team, Platoon und Company;
  - Special Forces Team (M1151), ODA und SF Company;
  - CBRN Team, Platoon und Company (Fahrzeug PLATZHALTER: M1126 statt M1135 NBCRV);
  - Tactical PSYOP Team und Detachment; EW Team und Platoon;
  - Infantry Brigade Combat Team (vereinfacht).
- **Modelle:** `Scripts/Blender/build_vehicles6.py` mit den Bauabläufen der vorhandenen Familien, gattungstypisch.
  Die Prüfung besteht für 139 von 139 Modellen.
- **Noch allgemein bei den USA:** Führungs-, Fernmelde- und Satellitenfahrzeuge, Werkstatt, Pionierfahrzeuge
  (Räum-, Brücken- und Pionierpanzer, Pionier-Lkw), Radar, EloKa-Fahrzeug, Kleindrohne. Sie haben noch keine
  nationalen Muster.
- **Test:** `ForceSelectPurity` prüft je Gattung des US-Heeres eine Gliederung der verlangten Größe.

### NU-M4 Heer Russland (2026-11-24)
- **Sieben Fahrzeuge** mit Staatsersatz in allen russischen Gliederungen:

  | Vorlage | Muster | Kennwerte |
  |---|---|---|
  | Startgerät | Tor-M2K (Radausführung) | 30 t, 80 km/h; Höhe mit eingefahrenem Radar geschätzt |
  | Mörserträger | 2S34 Khosta | 16 t, 300 PS |
  | Panzerabwehr | 9P148 Konkurs auf BRDM-2 | 7 t |
  | Versorgung | Ural-4320 | Leistung und Reichweite nicht gefunden |
  | Kraftstoff | ATZ-5-4320 | 5 m³ nach der Bezeichnung |
  | Sanität | UAZ-452A | Breite, Höhe und Masse GESCHÄTZT |
  | Bergung | BREM-1 | 41 t, 840 PS |

  Die Tunguska war schon vorhanden.
- **Gliederungen** (32):
  - Luftlandegruppe bis Luftlanderegiment VDV (Fahrzeug PLATZHALTER: KamAZ statt BMD-4M);
  - Tunguska-Zug und -Batterie; Tor-Startgerät und -Batterie (Truppenluftabwehr);
  - Fernmeldezug und -kompanie; Stabszug und -kompanie;
  - Versorgung und Instandsetzung vom Trupp bis zur Kompanie, Bataillon materielle Sicherstellung (MTO);
  - Sanität vom Trupp bis zur Kompanie;
  - Speznas-Trupp (Tigr-M) bis -Kompanie;
  - ABC-Abwehr (Fahrzeug PLATZHALTER: BTR-82A statt RChM-6); PsyOps; REB (EloKa).
- **Modelle:** `Scripts/Blender/build_vehicles7.py`. Die Prüfung besteht für 146 von 146 Modellen.
- **Noch allgemein,** wie bei den USA: Führungs-, Fernmelde-, Werkstatt- und Pionierfahrzeuge, Radar, EloKa-Fahrzeug,
  Kleindrohne.

### NU-M5 Marine beider Staaten (2026-11-24)
- **Schiffe** (`Data/Real/ships.csv`):

  | Staat | Schiff | Kennwerte |
  |---|---|---|
  | USA | Zerstörer Arleigh Burke (Flight IIA) | 9650 t, über 30 kn, 329 Mann, 155,3 m |
  | USA | Fregatte Constellation (FFG 62) | 7291 t, 26 kn, 151,2 m; Programm 2025 eingestellt |
  | Russland | Fregatte Admiral Grigorowitsch | 4035 t, 30 kn, 124,8 m |
  | Russland | Korvette Steregushchiy | 2200 t, 27 kn; Breite und Tiefgang geschätzt, nur eine Quelle |

  Die Bewaffnung kommt von der Typvorlage.
- **Radpanzer ACV** (Marine Corps): 32 t, 105 km/h, 9,2 x 3,1 x 2,9 m.
  - PLATZHALTER: Die Vorlage Radpanzer kann nicht schwimmen, das echte ACV schon (6 kn).
  - Die Leistung (690 PS) ist geschätzt.
- **Gliederungen:**
  - **USA:**
    - Zerstörer, Fregatte, Zerstörergeschwader (innen) und Destroyer Squadron (Flottille);
    - Marine Corps: Rifle Squad (2 ACV), Platoon, Company und Battalion, Gattung Marineinfanterie.
  - **Russland:**
    - Fregatte, Korvette, Korvettendivision (innen) und Flottille;
    - Marineinfanterie von der Gruppe (2 BTR-82A) bis zum Bataillon.
- **Reiter Marine Corps:** `ServiceOf` nimmt die Teilstreitkraft Marine Corps aus der Gattung. Die Gliederungen
  stammen vom Seebataillon und hätten sonst dessen Fenster geerbt.
- **Modelle:** `Scripts/Blender/build_vehicles8.py` (Kriegsschiff-Familie, Radpanzer). Die Schiffshöhen sind
  geschätzt. Die Prüfung besteht für 151 von 151 Modellen.
- **Tests:** `ForceSelectPurity` prüft Schiffe, Flottillen und Marineinfanterie beider Staaten. Jeder
  Marine-Corps-Eintrag muss im Reiter Marine Corps stehen.

### NU-M6 Luftwaffe beider Staaten (2026-11-24)
- **Sieben Kampfflugzeuge** (`Data/Real/aircraft.csv`):
  - **USA:**
    - F-35A und F-16C (Jagd);
    - B-1B (Bomber, im Spiel in der Jagdbomber-Gliederung);
    - A-10C (Erdkampf).
  - **Russland:**
    - Su-35S (Jagd);
    - Su-34 (Jagdbomber);
    - Su-25SM (Erdkampf; Werte des Grundmusters Su-25).
- **Ungeprüfte Werte:** Für F-16C (Abmessungen), B-1B und A-10C hat die Websuche nur die af.mil-Datenblätter
  gefunden, aber keine Zahlen gezeigt. Diese Werte stammen aus der Erinnerung und sind in der Zeile als UNGEPRÜFT
  gekennzeichnet. Die Su-34 hat nur eine Quelle.
- **Gliederungen:**
  - je Flugzeug Rotte, Schwarm und Staffel (21), jeweils mit dem Luftvorrat der allgemeinen Vorlage;
  - Security Forces Squad, Flight und Squadron (Objektschutz der US Air Force).
- **Modelle:** `Scripts/Blender/build_vehicles9.py` (Flugzeugfamilie, gattungstypisch). Schwenkflügel, Hecktriebwerke
  und Entenflügel sind nicht nachgebildet. Die Prüfung besteht für 158 von 158 Modellen.
- **Offen:**
  - S-400: Für das Startgerät 5P85SM2 hat die Suche keine Fahrzeugdaten gefunden. Die Gattung „Flugabwehrraketen
    (S-400)“ hat deshalb noch keine Einträge.
  - Die Hubschrauber der VKS haben nur den Ka-52-Trupp (Mi-8 in der Luftsturmgruppe).

### NU-M7 Abschluss (2026-11-24) – Kapitel NU abgeschlossen
- **Abgleich mit der Rollentabelle** (Katalog gegen `branches.csv`):
  - Jede Gattung der Tabelle hat Einträge, bis auf die S-400 (Flugabwehrraketen der VKS).
  - **Inhaltlich fehlen noch:**
    - USA: Panzerbrigade, Airborne-Bataillon und -Brigade, Heeresflieger über den Trupp hinaus;
    - Russland: Panzerregiment, VDV-Bataillon, Hubschrauber der VKS über den Trupp hinaus, S-400.
  - Die übrigen Lücken sind zulässige Größen ohne allgemeine Vorlage (z. B. Gruppe in Logistik, Sanität, EloKa;
    Trupp der Infanterie). Sie schränken die Auswahl nicht ein.
- **Bestand nach dem Kapitel:**
  - Kein Katalogeintrag der USA und Russlands führt allgemeine Soldaten.
  - Allgemein bleiben bei beiden Staaten Führungs-, Fernmelde-, Satelliten-, Werkstatt-, Pionier-, Radar- und
    EloKa-Fahrzeuge sowie Kleindrohnen.
- **Neu im Kapitel:**
  - 34 Fahrzeuge, Schiffe und Flugzeuge mit Quellen;
  - 36 Soldatentypen;
  - rund 140 Gliederungen;
  - Teilstreitkraft Marine Corps;
  - Modelle in `build_vehicles5.py` bis `build_vehicles9.py` (158 von 158 Modellen bestehen die Prüfung).
- **Lastfälle,** unverändert bei gleichen Schüssen und Treffern: Fight 7,93 ms (11 984 Schüsse), Mech 11,15 ms
  (26 224). Recon 8,73 ms. Die Abweichung zum 19.11. gehört zur bekannten Grundlast und zu den Änderungen aus
  Kapitel TA.
- **Volle Testreihe:** 523 von 523 grün.
- **Sichttest für dich:** Kräfteauswahl USA und Russland. Prüfe die Spalten je Rolle, den Reiter Marine Corps und die
  neuen Fahrzeuge im Gefecht.

