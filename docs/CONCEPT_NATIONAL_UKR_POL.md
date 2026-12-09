# Kapitel NP – Ukraine und Polen vollständig (Konzept und Stand, 2026-12-09)

**Auftrag des Benutzers (2026-12-09):** „mach nv-m5, arbeite danach 2 weitere staaten vollständig ein“. Die Auswahl
**Ukraine und Polen** hat der Benutzer getroffen. „Vollständig“ heißt: derselbe Umfang wie bei den sechs bisherigen
Staaten nach Kapitel NV, also alle Teilstreitkräfte, Gattungen und Größen, Soldaten, Waffen, Fahrzeuge, Luft- und
Seefahrzeuge, taktische und strategische Flugabwehr, Führung, Fernmelde, EloKa, Pioniere, Artillerieortung und
Versorgung. Gemeint ist der Stand 2022; bei der Ukraine das Ende des Jahres mit den bis dahin gelieferten Systemen.

## 1. Weg

- **Ein Generator:** `Scripts/make_np_data.py` erzeugt alles für beide Staaten. Er nutzt die Bausteine von Kapitel
  NE (`make_nation_data.py`) mit eigenen Tabellen. Zeilen anderer Staaten fasst er nicht an; er erkennt seine Zeilen
  am Staats-Tag. Er darf jederzeit erneut laufen, auch nach `make_nv_data.py`. Geprüft: beide Generatoren
  nacheinander ändern nichts mehr.
- **Gliederungen:** Der Generator spiegelt alle US-Gliederungen, auch die aus Kapitel NV (Panzerbrigade,
  Luftlande, Kampfhubschrauber, Flugabwehr). Die Patriot-Gliederungen spiegelt er nicht. Stattdessen hat jedes
  Flugabwehrsystem eigene Gliederungen (`AD_ORGS`). Die Namen sind deutsch, wie bei Russland und China.
  Grundlage ist die deutsche Spalte von `nation_org_names.py`, dazu Abweichungen je Staat (`OWN_NAMES`,
  `COMMON_NAMES`).
- **Modelle:** `Scripts/Blender/build_vehicles12.py` baut die Modelle aus vorhandenen Familien (Spalte `style`).
  Alle Formen sind gattungstypisch und frei gestaltet.
- **Reihenfolge:**
  1. `python Scripts/make_np_data.py`
  2. Blender `build_vehicles12.py`
  3. Modelle einlesen (`import_vehicle_models.py`)
  4. `import_real_data.py`
- **Werte:** Zunächst aus dem Gedächtnis und als solche gekennzeichnet (`source` = „aus dem Gedächtnis … (Kapitel
  NP)“). Belegt werden sie per Websuche im Meilenstein NP-M3, wie im Kapitel NR.

## 2. Umfang

| Rolle | Ukraine | Polen |
|---|---|---|
| Kampfpanzer | T-64BV | Leopard 2PL, PT-91 Twardy |
| Schützenpanzer / Transportpanzer | BMP-2 / BTR-4E | BWP-1 / KTO Rosomak |
| Aufklärung, geschütztes Rad | BRDM-2, Kozak-2M1 | BRDM-2 R5, HMMWV |
| Artillerie | 2S3M Akatsiya, BM-21 Grad, D-30 | Krab, WR-40 Langusta, D-30 (Bestand unsicher) |
| Mörser, Panzerabwehr | BTR-3M2 120 mm, Stuhna-P | Rak M120K, HMMWV Spike |
| Flugabwehr kurz | Igla, Strela-10M, Osa-AKM, Gepard | Piorun, Poprad, Osa-AKM-P1, ZSU-23-4MP Biała |
| Flugabwehr mittel / lang | Buk-M1, IRIS-T SLM / S-300PS | Kub, Newa-SC / Wisła (Patriot) |
| Radare | Kupol, 30N6, TRML-4D | Soła, P-18PL, MPQ-65 |
| Führung, Fernmelde, EloKa, Drohne | KrAZ-Aufbauten, Bukovel-AD, Leleka-100 | Jelcz-Aufbauten, Przebiśnieg, FlyEye |
| Pioniere | MTU-20, IMR-2, T-64 mit Räumpflug, KrAZ | Daglezja, MID, PT-91 mit Räumpflug, Jelcz |
| Ortung, Werkstatt, Versorgung | Zoopark-1, KrAZ | Liwiec, Jelcz |
| Luft | Mi-24P, Mi-8MTV-2, Su-27S, Su-25M1, Su-24M | Mi-24V, W-3 Sokół, F-16C, Su-22M4 |
| See | Marineinfanterie (keine Überwasserschiffe 2022) | Fregatte Gen. K. Pułaski (OHP) |

Insgesamt 85 Fahrzeuge, 13 Waffen, 11 Flugabwehrflugkörper, je 22 Soldatentypen und 218 Gliederungen.

## 3. Meilensteine

| Meilenstein | Inhalt | Prüfung |
|---|---|---|
| NP-M1 | Daten, Gliederungen, Modelle, Einfuhr | `ForceSelectPurity` (keine fremden oder allgemeinen Soldaten, alle Rollen national, erwartete Gliederungen), Modellprüfung |
| NP-M2 | Abschluss: volle Testreihe, Lastfälle, Doku | 560+ Tests, Fight_5000 / Mech_5000 |
| NP-M3 | Werte per Websuche belegen | Quelle und Abrufdatum je Fahrzeug |

## 4. Grenzen

- Die Waffen der Fahrzeuge kommen größtenteils von der Typvorlage, etwa die BMP-1/BWP-1-Kanone 73 mm oder die
  Kanonen von Gepard und Biała. Kampfwertgleich ist das nicht.
- Die Modelle stammen aus fremden Familien. Mi-24 nutzt die Familie des Ka-52 (Koaxialrotor), Su-22 und Su-24
  haben keine Schwenkflügel, und Daglezja sitzt auf der Brückenleger-Familie mit Ketten.
- Die Ukraine hat 2022 keine Überwasserschiffe in der Gliederung.
- Polen bekommt 2022 noch keine Narew-, Homar- oder K2-Systeme; sie kommen erst ab 2023.
- Bei einigen Modellen sind die Sollmaße in `models.csv` an die Modellfamilie angeglichen, weil die Vorlage feste
  Aufbauten hat. Betroffen sind Kozak-2, Stuhna-Novator, Poprad, HMMWV, Hilux, Tur V, Honker und Rosomak (Turm statt
  Waffenstation). Dazu kommen die Breite von Osa (2,80 m), die Höhen von Gepard (3,30 m), Kub (3,60 m) und Rak
  (2,70 m) sowie die Breite des Mi-8 (4,66 m). Newa-SC sitzt auf der Flugabwehrpanzer-Familie, ohne Radar. Diese Werte
  werden in NP-M3 neu geprüft.

## 5. Stand

### NP-M1 Daten, Gliederungen, Modelle, Einfuhr (2026-12-09)

- **Generator:** `Scripts/make_np_data.py`, danach `import_real_data.py` und dann `import_vehicle_models.py`. Die
  Modelleinfuhr braucht die Fahrzeugdefinitionen, deshalb kommt die Datenreihenfolge zuerst. Der Generator lässt sich
  zusammen mit `make_nv_data.py` beliebig oft hintereinander ausführen.
- **Umfang:**
  - 85 Fahrzeuge (Ukraine 41, Polen 44).
  - 218 Gliederungen (UKR 111, POL 107).
  - 44 Soldatentypen.
  - 11 Flugabwehrwaffen.
  - Tags `MilSim.Nation.Ukraine` und `MilSim.Nation.Poland`.
- **Modelle:** `Scripts/Blender/build_vehicles12.py` (`--nation`, `--only`, `--missing`). Die Prüfung ergibt 411/411.
- **Korrekturen bei der Einfuhr:**
  - BM-21 und Langusta erben die Panzerung der Vorlage. Vorher stand sie auf 0, und der Kampfwert war 0.
  - Die Minenräumer T-64 KMT und PT-91 haben die Panzerung des BMR-3M. Vorher war sie Faktor 3 über dem Keiler.
- **Prüfung:** `ForceSelectPurity` ist grün. Der Datenbericht meldet „keine Probleme“.

