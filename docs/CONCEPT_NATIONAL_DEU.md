# Kapitel ND – Nationale Daten Deutschland und Kräfteauswahl nach Rollen (freigegeben 2026-11-19; ND-M1 bis ND-M8 umgesetzt)

Wunsch des Benutzers (2026-11-19, mit Tabelle): Die nationalen Daten für Deutschland werden angepasst. Die
**Kräfteauswahl im Menü** gliedert sich nach Teilstreitkraft. Darin stehen die Truppengattungen unter ihrer
Rollenbezeichnung.

## 1. Vorgabe des Benutzers

| TSK | Rolle | Truppengattung | Größen |
|---|---|---|---|
| Heer | Kampftruppen | Panzertruppe | bis Brigade |
| | | Mechanisierte Infanterie (Panzergrenadiere) | bis Brigade |
| | | Motorisierte Infanterie (Jäger) | bis Brigade |
| | | Luftlandetruppe | bis Regiment |
| | Kampfunterstützer | Artillerie | bis Bataillon |
| | | Aufklärer | bis Kompanie (Aufklärungsbataillon aus der Auswahl) |
| | | Fernspäher | bis Kompanie |
| | | Pioniere | bis Bataillon |
| | | Heeresflugabwehr | bis Kompanie |
| | Führungsunterstützer | Fernmeldetruppe | Zug und Kompanie |
| | | Stab | Zug und Kompanie |
| | Basis | Logistik | bis Bataillon |
| | | Instandsetzung | bis Kompanie |
| | | Sanität | bis Kompanie |
| | Spezialkräfte | KSK | bis Kompanie |
| | | EGB (Erweiterte Grundbefähigung) | bis Kompanie |
| | sonstige | ABC-Abwehr | bis Kompanie |
| | | Psychologische Kriegsführung | PLATZHALTER |
| | | Elektronische Kampfführung | PLATZHALTER |
| Marine | Infanterie | Seebataillon | bis Bataillon |
| | Schiffe | Fregatten, Korvetten | Einzelschiff |
| | Strukturen | Gliederung der Flottillen | Flottille |
| Luftwaffe | Infanterie | Objektschutz | bis Kompanie |
| | Flugabwehr | Flugabwehrraketen | bis Batterie/Staffel |
| | Kampfflugzeuge | Eurofighter | Rotte/Staffel |
| | Bomber | Tornado IDS (Jagdbomber) | Rotte/Staffel |
| | Erdkampfflugzeuge | Tornado (Rolle Erdkampf) | Rotte/Staffel |

**Entscheidungen (2026-11-19):**
- Nur die **Menü-Kräfteauswahl** wird umgebaut. Der Einheitenbaum im Gefecht bleibt, wie er ist.
- Bomber und Erdkampfflugzeuge gibt es bei der Bundeswehr nicht. Sie erscheinen über **reale Muster**.
- „sonstige“: ABC-Abwehr, Psychologische Kriegsführung und Elektronische Kampfführung erscheinen **alle drei als
  PLATZHALTER**. Sie haben Personal und Fahrzeuge, aber keine eigene Spielwirkung und sind gekennzeichnet.
- ABC-Abwehr und Heeresflugabwehr gibt es **bis zur Kompanie**.

## 2. Bestand (Bericht `Saved/Reports/ForceCatalog.md`)

- **Vorhanden für DEU:**
  - Panzertruppe bis Bataillon;
  - Panzergrenadiere bis Brigade;
  - Jäger bis Bataillon (Boxer, Fuchs);
  - luftbewegliche Gruppe NH90;
  - Artillerie bis Bataillon;
  - Aufklärung bis Bataillon (AU);
  - Pioniere bis Bataillon;
  - Gepard (Trupp) und Tiger (Trupp).
- **Fehlt:**
  - Luftlande, Fernspäher, Heeresflugabwehr (modern), Fernmelder, Stab, Logistik, Instandsetzung, Sanität,
    KSK, EGB, ABC-Abwehr, PsyOps, EloKa;
  - die ganze Marine und die ganze Luftwaffe als deutsche Gliederungen.
- Stab und Versorgung in den DEU-Gliederungen sind **noch allgemein**: Die Ersetzung wirkt nur eine Ebene tief.
- Die Menü-Auswahl ist eine **flache Liste** mit Suchfeld. Gattungen gibt es als Tags `MilSim.Branch.*`, aber
  keine Zuordnung zu TSK und Rolle.

## 3. Grundsätze

- **Die Zuordnung ist Daten, kein Code.** Eine Tabelle `Data/Real/branch_roles.csv` legt je Gattung fest: TSK,
  Rolle, Anzeigename und Reihenfolge. Die Gliederung im Menü gilt für **alle Staaten**. Für Deutschland kommen die
  Daten dazu.
- Gliederungen entstehen wie bisher durch **Ersetzung** in `organizations.csv`, mit Quellenangabe und als
  **ungeprüft** gekennzeichnet.
- Neue reale Fahrzeuge stehen in `vehicles.csv` mit Quelle je Wert. Modelle kommen per Blender-Skript wie in FM-5.
  Bis ein Modell steht, nutzt die Gliederung das allgemeine Fahrzeug, als **PLATZHALTER** markiert.
- **Ersetzung durch alle Ebenen:** Bisher offen, ab ND-M2 umgesetzt. Damit sind auch Stab, Versorgung und
  Sanität in deutschen Verbänden national.
- Nichts aus der Tabelle wird stillschweigend weggelassen. Was fehlt, steht in der Auswahl als „noch nicht
  verfügbar“ und im Bericht.

## 4. Meilensteine

| Nr. | Inhalt | Prüfung |
|---|---|---|
| **ND-M1** Auswahl nach TSK und Rolle | Tabelle `branch_roles.csv`; fehlende Gattungs-Tags (Fernspäher, Luftlande, Stab, ABC-Abwehr, PsyOps, EloKa, Seebataillon, Fregatte, Korvette, Objektschutz, Kampfflugzeug, Bomber, Erdkampf). Menü-Kräfteauswahl: Reiter Heer / Luftwaffe / Marine nebeneinander; darin Rollengruppen (Kampftruppen, Kampfunterstützer …) als aufklappbare Überschriften; darunter je Gattung die Gliederungen nach Größe; Suche wie bisher. Bestehende Gliederungen werden eingeordnet. | Kerntest der Zuordnung (jede Gattung genau einer Rolle); Menütest (DEU: Panzertruppe unter Heer/Kampftruppen); Sichttest |
| **ND-M2** Heer – Kampftruppen und Ersetzung über alle Ebenen | Ersetzung wirkt rekursiv (Stab, Versorgung, Sanität national). Panzertruppe bis Brigade (Panzerbrigade), Jäger bis Brigade, Luftlandetruppe bis Regiment (Fallschirmjäger; Fahrzeuge siehe Frage 4) | `ForceSelectPurity`: keine allgemeinen Soldaten/Fahrzeuge mehr in DEU-Gliederungen, außer als PLATZHALTER markiert |
| **ND-M3** Heer – Kampfunterstützer | Fernspäher bis Kompanie; Heeresflugabwehr bis Kompanie (Skyranger 30 auf Boxer, Modell neu); Aufklärer auf „bis Kompanie“ (Frage 2) | Katalogtest je Gattung und Größe; Modellprüfung |
| **ND-M4** Heer – Führungsunterstützung und Basis | Fernmeldezug und -kompanie, Stabszug und -kompanie, Logistik bis Bataillon, Instandsetzung bis Kompanie, Sanität bis Kompanie (aus den allgemeinen Gliederungen mit nationalen Soldaten und Fahrzeugen) | Katalogtest; Versorgung und Sanität funktionieren wie bei den allgemeinen (vorhandene Tests mit DEU-Varianten) |
| **ND-M5** Spezialkräfte und sonstige | KSK und EGB bis Kompanie (Trupps mit Spezialisten, Fahrzeug siehe Frage 4); ABC-Abwehr bis Kompanie (Fuchs ABC); PsyOps und EloKa als PLATZHALTER-Trupps | Katalogtest; PLATZHALTER-Kennzeichnung sichtbar |
| **ND-M6** Marine | Seebataillon bis Bataillon; Fregatte F125 und Korvette K130 als reale Schiffe (Modelle neu); Strukturen siehe Frage 1 | Katalogtest; Seegefecht-Test mit DEU-Schiffen |
| **ND-M7** Luftwaffe | Objektschutz, Flugabwehr (Patriot bzw. IRIS-T SLM), Eurofighter (Kampfflugzeug), Tornado (Bomber/Erdkampf) mit Modellen | Katalogtest; Luftunterstützung mit DEU-Mustern |
| **ND-M8** Abschluss | Bericht `ForceCatalog.md` gegen die Tabelle, Dokumente, volle Testreihe, Lastfall unverändert (die Lastfälle nutzen allgemeine Typen) | Alles grün; Sichttest Auswahl |

**Antworten (2026-11-19, zweiter Teil):**
- Marine „Strukturen“ = **Gliederung der Flottillen**.
- Das Aufklärungsbataillon **verschwindet aus der Auswahl** (Aufklärer bis Kompanie).
- Objektschutz bis Kompanie, Flugabwehr bis Batterie/Staffel: **passt**.
- Fahrzeuge Luftlande und KSK: **Caracal, Mungo, Wiesel**.
- Umsetzen: **ND-M1**.

## 5. Offene Fragen an den Benutzer

1. **Marine „Strukturen“:** Was ist damit gemeint?
   - Marinestützpunkt bzw. Hafenanlage als baubare Struktur?
   - Küstenstellungen (Küstenartillerie oder Flugkörper)?
   - Oder die Gliederung der Flottillen?
2. **Aufklärer „bis Kp“:** In Kapitel AU ist das Aufklärungsbataillon schon gebaut. Soll es aus der Auswahl
   verschwinden, oder bleibt es zusätzlich?
3. **Luftwaffe Infanterie und Flugabwehr:** Bis zu welcher Größe? Vorschlag:
   - Objektschutz bis Kompanie (Objektschutzregiment, Staffeln);
   - Flugabwehr bis Staffel bzw. Batterie (Patriot, IRIS-T SLM).
4. **Fahrzeuge für Luftlande und Spezialkräfte:**
   - Luftlande: Wiesel 1/2, Caracal, Enok/LAPV.
   - KSK und EGB: geschützte Fahrzeuge oder nur Hubschrauber (NH90, H145M)?
   - Vorschlag: zuerst ein Fahrzeug je Gattung, Caracal für Luftlande und KSK.
5. **Reihenfolge und Umfang je Sitzung:** Vorschlag:
   - ND-M1 zuerst (nur Auswahl und Zuordnung, keine Modelle);
   - danach ND-M2 bis ND-M5 (Heer);
   - Marine und Luftwaffe zum Schluss, weil dort die meisten Modelle fehlen.
   - Etwa acht neue Fahrzeugmodelle insgesamt.

## 6. Umsetzung

### ND-M1 Auswahl nach TSK und Rolle (2026-11-19)
- **Abweichung vom Entwurf:** keine eigene Tabelle `branch_roles.csv`. Die vorhandene Gattungstabelle
  `Data/Real/branches.csv` (Kapitel EA, je Staat mit TSK und zulässigen Größen) hat eine neue Spalte `role`.
  Alle Zeilen haben eine Rolle, auch die allgemeinen, die der USA und die Russlands.
- **Deutsche Zeilen nach der Tabelle des Benutzers:**
  - Panzertruppe bis Brigade (keine Division mehr);
  - Aufklärer bis Kompanie (Aufklärungsbataillon nicht mehr im Katalog, `organizations.csv` catalog = 0);
  - Heeresflugabwehr bis Kompanie;
  - Fernmelder und Stab: Zug und Kompanie;
  - Sanität bis Kompanie;
  - neu: Luftlande, Fernspäher, EGB, ABC-Abwehr, PsyOps und EloKa (PLATZHALTER);
  - Marine: Seebataillon, Fregatten, Korvetten, Flottillen;
  - Luftwaffe: Objektschutz, Flugabwehrraketen, Eurofighter, Tornado (Bomber und Erdkampf).
  - Die bisherigen DEU-Zeilen „Fliegende Verbände“ und „Flotte“ entfallen; ersetzt durch die neuen Gattungen.
  - Heeresflieger (Tiger, NH90) stehen nicht in der Tabelle des Benutzers. Sie bleiben unter Kampfunterstützer.
- **Neue Gattungs-Tags:** `LongRangeRecon`, `EGB`, `CBRN`, `PsyOps`, `ElectronicWarfare`, `NavalInfantry`,
  `Frigate`, `Corvette`, `Flotilla`, `AirBaseDefense`, `AirForceAirDefense`, `Fighter`, `Bomber`, `GroundAttack`.
- **Kräfteauswahl** (`SMilForceSelect`): Nach der Teilstreitkraft stehen die Rollen **als Spalten nebeneinander**
  (Wunsch des Benutzers 2026-11-20, wie seine Tabelle), die Gattungsknöpfe untereinander darunter. Bei schmalem
  Fenster brechen die Spalten um.
  Die Reihenfolge folgt der Tabelle. Gattungen ohne Gliederung zeigen ihre Größen ausgegraut, wie bisher.
- **Tests** `MilSim.Core.ForceSelect.*`: Größen nach der Vorgabe, Rolle je Zeile, Zuordnung DEU (Kampftruppen,
  Spezialkräfte, Marine/Infanterie, Luftwaffe/Bomber).
- **Offen:** Gliederungen der neuen Gattungen (ND-M2 bis ND-M7).

### ND-M2 Heer – Kampftruppen und Ersetzung durch alle Ebenen (2026-11-19)
- **Ersetzung durch alle Ebenen** (`import_real_data.py`, Tabelle `Data/Real/nation_replace.csv`):
  - Je Staat gilt eine Zuordnung allgemeiner Soldaten und Fahrzeuge zu nationalen.
  - Sie wirkt in jeder Gliederung des Staates nach der Spalte `replace`; die ausdrückliche Ersetzung geht vor.
  - Allgemeine Untergliederungen bekommen automatisch eine nationale Kopie
    (`Real/Organizations/Auto/DA_Org_DEU_A_*`, 57 Stück, nicht im Katalog).
  - Ergebnis: **alle deutschen Gliederungen führen nur deutsche Soldaten**, auch in Stab, Versorgung und Sanität.
  - Prüfung in `MilSim.Game.ForceSelectPurity`.
- **18 neue deutsche Soldaten:** Kraftfahrer, Panzerfahrer, Funker, Sanitäter, Pionier, Instandsetzer,
  Scharfschütze, Granatpistolenschütze, Mörserschütze/-lader, Kanonier, Panzerabwehr-, Flugabwehr-,
  Drohnenabwehrschütze, Fliegerleitoffizier, Piloten, Störsender.
  - Wo es keine deutsche Waffe in den Daten gibt, bleibt die allgemeine Waffe (PLATZHALTER).
- **Neue Fahrzeuge:**
  - Luftlandeplattform Caracal (Vorlage Jeep), Mungo ESK (Vorlage Lkw), Wiesel 1 TOW (Vorlage Waffenträger).
  - Werte aus dem Gedächtnis, **nicht belegt**; Modelle PLATZHALTER (Form der Vorlage).
  - Caracal und Wiesel gelten über den Staatsersatz überall, wo die Vorlage vorkommt.
- **Allgemeine Gliederungen** (`Scripts/Python/add_nd_m2_orgs.py`):
  - Panzerbrigade, Jägerbrigade;
  - Luftlande: Fallschirmjägergruppe, -zugtrupp, -zug, -kompanie (mit Raketenjagdzug), -regiment.
- **Deutsche Gliederungen:**
  - Panzerbrigade, Jägerbrigade;
  - Fallschirmjägergruppe Mungo, -zug, -kompanie, -regiment (Luftlande ohne Bataillon:
    Gruppe, Zug, Kompanie, Regiment).
- **Ebene Regiment:** Es gab keine Ebenendefinition dafür. Neu ist `DA_Echelon_Regiment`, eingetragen in
  `DefaultGame.ini`; es führt Bataillone bis Gruppen.
- **Tests angepasst:**
  - `RealDeployment`: Deutschland hat keine allgemeinen Fahrer mehr.
  - `ReconDrone`: Der deutsche Spähzug führt die nationale Kopie des Drohnentrupps.
- **Offen:**
  - Allgemeine Fahrzeuge der Führung und Versorgung bleiben (Führungs-, Versorgungs-, Tank-, Sanitätsfahrzeuge
    u. a.) bis ND-M4.
  - Modelle für Caracal, Mungo, Wiesel.
  - Belegte Werte für die drei Fahrzeuge.

### ND-M3 Heer – Kampfunterstützer (2026-11-19)
- **Fernspäher** (Gattung `LongRangeRecon`, `Scripts/Python/add_nd_m3_orgs.py`):
  - Allgemein: Fernspähtrupp (Truppführer, Funker, Scharfschütze, zwei Schützen, zu Fuß), Fernspähzug
    (Zugtrupp, vier Trupps), Fernspähkompanie (Kompanietrupp, drei Züge, Drohnentrupp).
  - Deutsch: dieselben drei mit deutschen Soldaten über die Ersetzung durch alle Ebenen.
  - Sie nutzen die vorhandene Taktik „Aufklären“ (AU-M4/M5).
- **Heeresflugabwehr bis Batterie:**
  - Neues Fahrzeug Skyranger 30 (Boxer). Werte aus dem Gedächtnis, nicht belegt; Modell PLATZHALTER (Form des
    allgemeinen Flakpanzers).
  - Gliederungen: Skyranger-Trupp, Flugabwehrzug, Flugabwehrbatterie.
  - In der Batterie bleiben die Flugkörpertrupps allgemein (PLATZHALTER für LFK NNbS).
  - Der Gepard bleibt als Trupp in der Auswahl.
- **Aufklärer bis Kompanie:** schon mit ND-M1 erledigt (Bataillon aus der Auswahl).
- **Test:** `ForceSelectPurity` prüft deutsche Fernspäher (Trupp, Kompanie) und Flugabwehrbatterie im Katalog.
- **Offen:** Modell und belegte Werte für den Skyranger 30; Flugkörper der Heeresflugabwehr.

### ND-M4 Heer – Führungsunterstützung und Basis (2026-11-20)
- **Allgemein neu:** Fernmeldekompanie (`Scripts/Python/add_nd_m4_orgs.py`). Die übrigen Gliederungen gab es.
- **Deutsch:**
  - Fernmeldezug und -kompanie;
  - Stabszug und Stabskompanie;
  - Versorgungstrupp, -zug, Logistikkompanie, Versorgungsbataillon;
  - Instandsetzungstrupp, -zug, -kompanie;
  - Sanitätstrupp, -zug, -kompanie.
- **Deutsche Unterstützungsfahrzeuge** über die Ersetzung durch alle Ebenen, also in allen deutschen Verbänden:

  | allgemein | deutsch |
  |---|---|
  | Führungs-Lkw | Wolf |
  | Versorgungs-Lkw | HX2 8x8 |
  | Tank-Lkw | HX2 Tank |
  | Werkstatt | HX2 Werkstatt |
  | Sanitätsfahrzeug | Boxer San |
  | Bergefahrzeug | Bergepanzer 3 Büffel |

  - Werte aus dem Gedächtnis, nicht belegt; Modelle PLATZHALTER (Form der Vorlage).
- **Ergebnis:** Logistik, Instandsetzung und Sanität sind rein deutsch. Allgemein bleiben noch Antennenmast,
  Satellitenfunk, EloKa-Fahrzeug, Kleindrohne, Mörserträger, Radar und Pioniergerät.
- **Test:** `ForceSelectPurity` prüft die deutschen Einträge je Gattung.

### ND-M5 Spezialkräfte und sonstige (2026-11-20)
- **Allgemeine Gliederungen** (`Scripts/Python/add_nd_m5_orgs.py`):

  | Gattung | Kleinste Einheit | Zug | Kompanie |
  |---|---|---|---|
  | Spezialkräfte | Kommandotrupp (6 Mann, Spezialkräfte-Fahrzeug) | 4 Trupps | 3 Züge |
  | EGB | EGB-Gruppe (8 Mann, zwei leichte Fahrzeuge) | 3 Gruppen | 3 Züge |
  | ABC-Abwehr | Trupp (4 Mann, Spürpanzer) | 3 Trupps | 2 Züge |
  | PsyOps | Trupp (3 Mann, Lkw) | 2 Trupps | – |
  | EloKa | Trupp (3 Mann, EloKa-Fahrzeug) | 2 Trupps | – |

- **Deutsch:**
  - KSK-Kommandotrupp, -zug, -kompanie (Caracal);
  - EGB-Gruppe, -Zug, -Kompanie (Caracal über die Ersetzung durch alle Ebenen);
  - ABC-Abwehrtrupp, -zug, -kompanie (neues Fahrzeug ABC-Spürpanzer Fuchs 1A8);
  - Trupp und Zug Operative Kommunikation (PsyOps);
  - EloKa-Trupp und -Zug.
- **PLATZHALTER:**
  - ABC-Abwehr, PsyOps und EloKa haben keine eigene Spielwirkung. EloKa hat nur die des allgemeinen
    EloKa-Fahrzeugs, das allgemein bleibt.
  - Werte des Fuchs ABC sind nicht belegt; Modell PLATZHALTER.
- **Test:** `ForceSelectPurity` prüft die deutschen Einträge je Gattung.

### Ausarbeitung ND-M2 bis ND-M5: Werte und Modelle (2026-11-21)
- **Werte:** Die elf neuen deutschen Fahrzeuge haben jetzt belegte Werte (Websuche, Quelle je Zeile). Was nicht
  gefunden wurde, ist gekennzeichnet; Übersicht in `Data/Real/SOURCES.md`.
- **Modelle:** Alle elf entstehen per Blender-Skript `Scripts/Blender/build_vehicles4.py` aus dem Teilebaukasten.
  - Gattungstypisch und frei gestaltet, wie die bisherigen 110 Modelle.
  - Abmessungen aus `models.csv`.
  - Eigene Formen für Wiesel (kleine Kettenwanne mit TOW-Werfer auf der Lafette), Boxer Sanität (ohne Waffe, hohes
    Modul) und Skyranger 30 (Boxer mit kantigem Turm, Revolverkanone und Suchradar).
  - Einleseprüfung bestanden: 11 von 11; Lizenzregister ergänzt.
- **Nebenbei:** Die Motorgitter der Kettenwanne wachsen jetzt mit der Wannenbreite mit (`build_vehicles.py`); beim
  schmalen Wiesel ragten sie seitlich hinaus. Bestehende Modelle sind unverändert.
- **Offen:**
  - Am Wiesel sitzt ein Bug-MG, weil die Typvorlage zwei Waffenstationen hat; das echte TOW-Fahrzeug hat keines.

### ND-M6 Marine (2026-11-22)
- **Vorher:** Schiffe gab es nur auf Testkarten und im Lastfall. Im Menü stand keine einzige Schiffsgliederung, und
  beim Aufstellen wäre ein Schiff an Land im Aufstellungsraum gelandet.
- **Allgemeine Gliederungen** (`Scripts/Python/add_nd_m6_orgs.py`):

  | Gattung | Gliederung |
  |---|---|
  | Flotte | Fregatte, Korvette als Einzelschiff (Kommandant, Rudergänger, Geschützführer an Bord; die übrige Mannschaft führt das Schiff als Zahl) |
  | Seebataillon | Gruppe (8 Mann, 2 leichte Fahrzeuge), Zug (3 Gruppen), Kompanie (3 Züge), Bataillon (Stabskompanie und 3 Kompanien) |
  | Flottillen | Flottille (Ebene Regiment) mit einem Geschwader (Ebene Bataillon, nicht einzeln wählbar): 5 Korvetten bzw. 4 Fregatten |

- **Deutsch:**
  - Fregatte Klasse 125 und Korvette Klasse 130 als Einzelschiff;
  - Seebataillon von der Gruppe (Caracal) bis zum Bataillon;
  - Einsatzflottille 1 (1. Korvettengeschwader, 5 K130) und Einsatzflottille 2 (Fregattengeschwader, 4 F125).
- **Werte:** F125 jetzt belegt, K130 neu (bundeswehr.de, Abruf 2026-11-22; Abweichungen in `Data/Real/SOURCES.md`).
  Neue Spalte `draft_m` (Tiefgang) in `ships.csv`: F125 5,4 m, K130 3,4 m.
- **Modell K130:** `Scripts/Blender/build_naval_air.py` (gattungstypisch, frei gestaltet, mit Geschützstation);
  Einleseprüfung 123 von 123, Lizenzregister ergänzt.
- **Aufstellen auf Wasser:**
  - Schiffe und Boote kommen an den nächsten Platz, an dem Mitte, Bug und Heck genug Wasser für den Tiefgang haben
    (`MilSim::Scenario::FindShipBerth`, Suche bis 30 km).
  - Jedes Schiff bekommt einen eigenen Liegeplatz und liegt auf dem Wasserspiegel.
  - Ihre Besatzung ist immer an Bord, auch ohne „aufgesessen“.
  - Gibt es kein passendes Wasser, bleibt das Schiff mit einer Warnung im Protokoll an Land. Schiffe sind daher nur
    auf Karten mit Meer sinnvoll („Karte generieren“ mit Küste).
- **Nebenbei:** `import_vehicle_models.py` speichert nur noch neu eingelesene Modelle. Bisher schrieb jeder Lauf alle
  Modelle und Werkstoffinstanzen sowie das Fotostudio neu, über 280 geänderte Dateien ohne neuen Inhalt.
- **Tests:**
  - `MilSim.Core.Menu.ShipBerth`: Suche des Liegeplatzes.
  - `MilSim.Game.Integration.FlotillaDeployment`: Einsatzflottille 1 auf einer erzeugten Küste; 5 Korvetten auf
    tiefem Wasser, je eigener Platz, Besatzung an Bord.
- **Offen:**
  - Größenangabe: Einzelschiffe erscheinen in der Auswahl unter der Größe „Trupp“.
  - Das Seebataillon hat noch keine Boote (Küsteneinsatz).
  - Bewaffnung von F125 und K130 kommt von der Typvorlage.
  - Die Menükarten außer „Karte generieren“ haben kein Meer.

### ND-M7 Luftwaffe (2026-11-22)
- **Kampfflugzeuge bleiben abstrakt** (Entscheidung aus Kapitel C, `docs/CONCEPT_AIR.md` §9: Luftkampf abstrakt bis
  Phase 7):
  - Eurofighter und Tornado stehen als Rotte (2), Schwarm (4) und Staffel (12 Flugzeuge) in der Auswahl.
  - Sie werden **nicht aufgestellt**. Beim Aufbau füllen sie den Luftvorrat ihrer Seite: je Flugzeug ein Einsatz.
  - Angefordert werden sie wie bisher über das Panel Feuerunterstützung (Taste J).
  - Neu am Template: `AirSupportLoadout`, `AirSupportMissionsPerAircraft`, `AirSupportStationSeconds`, `bAirPatrol`.

  | Eintrag | Flugzeug | Beladung | Art |
  |---|---|---|---|
  | Kampfflugzeuge (Eurofighter) | Eurofighter | Jagdschutz | Jagdschutz, 300 s über dem Gefechtsfeld |
  | Jagdbomber (Tornado IDS) | Tornado IDS | Abriegelung | einmal wirken |
  | Erdkampf (Tornado) | Tornado IDS | Erdkampf | Waffeneinsatz, 120 s über dem Gefechtsfeld |

- **Mehrere Luftvorräte je Seite** (`UMilAirSupportSubsystem::AddStock`, `GetStocks`):
  - Gleiches Flugzeug mit gleicher Beladung zählt zusammen.
  - Die nächste Anforderung nimmt den ersten Vorrat, der noch Einsätze hat.
  - Das Panel zeigt alle Vorräte untereinander; der nächste ist mit „>“ markiert.
- **Objektschutz:** Gruppe (Caracal), Zug, Kompanie; wird normal aufgestellt.
- **Flugabwehrraketen:**
  - Startgerät Patriot (Trupp) und Flugabwehrraketenstaffel Patriot (Feuerleitung und 8 Startgeräte);
  - Startgerät IRIS-T SLM (Trupp) und Feuereinheit IRIS-T SLM (Feuerleitung und 3 Startgeräte).
  - Feuerleitung und Radar sind das allgemeine Fahrzeug (PLATZHALTER); die Flugkörper kommen von der Typvorlage.
- **Alle Luftwaffen-Gliederungen** tragen die Teilstreitkraft Luftwaffe ausdrücklich (`Service`), auch die am Boden.
- **Werte** (bundeswehr.de, Abruf 2026-11-22; Einzelheiten in `Data/Real/SOURCES.md`):
  - Eurofighter und Tornado: Maße und Leergewicht belegt.
  - Tornado: Höchstgeschwindigkeit nicht belegt.
  - Patriot und IRIS-T SLM: Maße geschätzt, Masse nicht belegt.
- **Modelle:** Eurofighter und Tornado (`build_naval_air.py`), Startgeräte Patriot und IRIS-T SLM (`build_generic2.py`),
  gattungstypisch und frei gestaltet. Einleseprüfung 127 von 127.
- **Tests:**
  - `MilSim.Game.Integration.AirForceScenario`: Eurofighter-Staffel, 2 Tornado-Rotten und Objektschutz → zwei
    Vorräte mit 12 und 4 Einsätzen, nur der Objektschutz steht auf der Karte.
  - `ForceSelectNations` prüft Flugzeug-Gliederungen auf einen gültigen Vorrat statt auf Soldaten.
- **Offen:**
  - Welcher Vorrat fliegt, kann der Spieler noch nicht wählen; es fliegt der erste mit Einsätzen.
  - Größenangaben: Rotte, Schwarm und Staffel erscheinen als Trupp, Gruppe und Kompanie, ebenso Einzelschiffe als Trupp.

### ND-M8 Abschluss (2026-11-22)
- **Abgleich der Tabelle (§1) mit `Saved/Reports/ForceCatalog.md`:** Jede Zeile ist mit den verlangten Größen vorhanden.

  | TSK | Ergebnis |
  |---|---|
  | Heer | alle 19 Gattungen; Aufklärer bis Kompanie (Bataillon nicht mehr wählbar); PsyOps und EloKa PLATZHALTER |
  | Marine | Seebataillon bis Bataillon; Fregatte F125 und Korvette K130 als Einzelschiff; Einsatzflottille 1 und 2 |
  | Luftwaffe | Objektschutz bis Kompanie; Patriot und IRIS-T SLM bis Staffel; Eurofighter, Tornado IDS (Jagdbomber) und Tornado (Erdkampf) als Rotte, Schwarm, Staffel |

- **Beim Abschluss gefunden und behoben:**
  - Die Flottillen-Zeilen aus ND-M6 hatten Kommas in der Bemerkung ohne Anführungszeichen. Die Spalten
    verrutschten, und die Flottillen bekamen weder die deutschen Schiffe noch einen Katalogeintrag.
  - Die Ersetzung wirkt nur auf direkte Unterverbände; seit der Geschwader-Ebene braucht es deutsche Geschwader
    (`DA_Org_DEU_KorvGeschw1`, `DA_Org_DEU_FregGeschwF125`, nicht einzeln wählbar).
  - `FlotillaDeployment` prüft jetzt, dass wirklich K130 aufstellen. Vorher bestand der Test mit allgemeinen Korvetten.
  - Wirkungslose Ersetzungseinträge in den Zeilen von ND-M6 und ND-M7 entfernt.
- **Allgemeine Fahrzeuge in deutschen Gliederungen**, laut Bericht noch vorhanden und bewusst so:
  - Führungs- und Fernmeldemittel (Funkmast, Satellitenfunk, EloKa, Kleindrohne) in Stäben ab Bataillon;
  - Feuerleitung bzw. Radar der Flugabwehr (Skyranger-Batterie, Patriot, IRIS-T SLM; PLATZHALTER);
  - Pionierfahrzeuge, Mörserträger, Raketenwerfer und Radar in den großen Verbänden.
  - Für diese Fahrzeuge gibt es noch keine deutschen Muster.
- **Tests:** volle Reihe 517 von 517 grün.
- **Lastfälle unverändert:**
  - Fight 7,62 / 12,44 ms gegenüber 7,66 / 12,62 ms am 2026-11-19;
  - Naval 6,17 / 10,95 ms (Budget ≤ 8 / ≤ 12, frühere Läufe 6,35 und 6,83).
- **Sichttest offen:** Kräfteauswahl Heer/Luftwaffe/Marine, Flottille auf „Karte generieren“ mit Küste, Luftvorrat
  im Panel Feuerunterstützung (Taste J).
