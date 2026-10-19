# CONCEPT_ORGANIZATIONS.md – Kapitel I: Gliederungen der Einheiten (Vorlagen)

Stand: 2026-10-19. **Freigegeben** (Benutzer 2026-10-19: „Implementiere nun die Struktur der Einheiten“) mit den Vorschlägen in §10: Bundeswehr-ähnlich für Blau, alle Gattungen bis Bataillon plus Brigade, eigene rote Gliederungen, JSON, bestehende Templates nur ergänzen. Auftrag des Benutzers (2026-10-19): „Erarbeite die Vorlagen für Einheiten (siehe Beispiel PzBtl), sodass du danach das Menü machen kannst.“ Grundlage: `docs/CONCEPT_FORCES.md` §12 (Kapitel I), Fahrzeugtypen aus Kapitel A (`docs/CONCEPT_LAND.md`), Führung aus Kapitel D. Verwendung: Kräftekatalog des Menüs (`docs/CONCEPT_MENU.md`).

Alle Gliederungen sind **generische Platzhalter angelehnt an übliche Strukturen** (Vorschlag: Bundeswehr für Blau); Stärken und Ausstattung sind Spielwerte, keine Nachbildung bestimmter realer Verbände.

## 1. Ausgangslage

- Rund 60 Templates, gewachsen je Kapitel: Trupps und Gruppen fast jeder Art, einige Züge (Infanterie, Panzer, Panzergrenadiere, mot.), eine Kompanie und ein Bataillon/eine Brigade nur aus Infanteriezügen (Kapitel D).
- Kein Katalog, keine Gattung oder Kurzbezeichnung am Template; Gattungszeichen werden heute grob abgeleitet (`UMilReportSubsystem::GetBranch`).
- Templates entstehen in vielen Python-Skripten einzeln; Gliederungen höherer Ebene fehlen (Stabs- und Versorgungskompanie, Kampfkompanien je Gattung, Bataillone, Brigade).

## 2. Ziel

- **Vollständiger Katalog** je Gattung von Trupp bis Bataillon, dazu Kompanien der Unterstützung und eine Brigade, jeweils mit Führung (Kompanietrupp, Stab), Funk, Versorgung, Instandsetzung und Sanität.
- **Eine Datenquelle:** das „Organigramm“ als Tabelle (JSON), aus der ein Skript alle Templates erzeugt und aktualisiert – leicht zu ändern, später je Nation.
- **Katalogdaten** für das Menü: Kurzbezeichnung, Gattung, Ebene, Beschreibung, Soll-Stärke, Punktwert.

## 3. Beispiel: Panzerbataillon (PzBtl)

```
PzBtl                                  ~ 300 Soldaten, 44 Kampfpanzer
├─ Btl-Führung: KdrPz (Kampfpanzer), Kommando-Lkw, Funk
├─ 1./StVersKp  Stabs- und Versorgungskompanie
│  ├─ KpTrp           Kommando-Lkw, Humvee
│  ├─ Stabszug        2 Kommando-Lkw (Gefechtsstand), Fernmeldetrupp (Mast), Satellitentrupp
│  ├─ Aufklärungszug  3 Spähtrupps (Spähpanzer)
│  ├─ Versorgungszug  2 Transport-Lkw, 2 Tank-Lkw, Logistiktrupp
│  ├─ Instandsetzungszug  Werkstattwagen, Bergepanzer, Instandsetzungstrupp
│  └─ Sanitätszug     2 Sanitätstrupps (Sanitätsfahrzeug)
├─ 2./PzKp  Panzerkompanie (14 Kampfpanzer)
│  ├─ KpTrp           2 Panzerbesatzungen (Chef, Stellvertreter)
│  ├─ 1. PzZg         4 Panzerbesatzungen
│  ├─ 2. PzZg         4 Panzerbesatzungen
│  └─ 3. PzZg         4 Panzerbesatzungen
├─ 3./PzKp  wie 2.
└─ 4./PzKp  wie 2.
```

Panzerbesatzung = Kommandant, Richtschütze, Ladeschütze, Panzerfahrer (vorhanden: `DA_Org_TankCrew`).

## 4. Katalog (Vorschlag)

Kurzbezeichnungen deutsch; Ebenen Trupp (Trp) – Gruppe (Grp) – Zug (Zg) – Kompanie/Batterie (Kp/Bttr) – Bataillon (Btl) – Brigade (Brig).

| Gattung | Zug | Kompanie / Batterie | Bataillon |
|---|---|---|---|
| **Panzer** | PzZg (4 Kpz) | PzKp (KpTrp 2 Kpz + 3 PzZg) | **PzBtl** (StVersKp + 3 PzKp) |
| **Panzergrenadiere** | PzGrenZg (ZgTrp-SPz + 3 PzGrenGrp mit SPz) | PzGrenKp (KpTrp 2 SPz + 3 PzGrenZg) | PzGrenBtl (StVersKp + 3 PzGrenKp + schwere Kp: Panzermörserzug, Panzerabwehrzug mit Raketenjagdpanzern) |
| **Jäger** (Infanterie mot./geschützt) | JgZg (3 Gruppen geschützt + ZgTrp) | JgKp (KpTrp + 3 JgZg) | JgBtl (StVersKp + 3 JgKp + schwere JgKp: Mörserzug, Panzerabwehrzug, Scharfschützentrupp) |
| **Aufklärung** | SpähZg (3 Spähtrupps) | AufklKp (KpTrp + 2 SpähZg + Radar-/Drohnenzug vorbereitet) | AufklBtl (StVersKp + 2 AufklKp) |
| **Artillerie** | Geschützzug (2 Panzerhaubitzen) | PzArtBttr (FüTrp + 3 Geschützzüge), RakArtBttr (FüTrp + 2 Raketenwerfer) | ArtBtl (StVersBttr mit Artillerieortung + 2 PzArtBttr + RakArtBttr) |
| **Pioniere** | PiZg (3 Pioniergruppen) | PiKp (KpTrp + 2 PiZg + schwerer PiZg: Pionierpanzer, Minenräumpanzer, Brückenlegepanzer) | PiBtl (StVersKp + 2 PiKp) |
| **Flugabwehr** | FlaZg (2 Flakpanzer) | FlaBttr (Feuerleitung + 4 Starter + FlaZg) | – |
| **Logistik / Sanität** | VersZg, InstZg, SanZg | LogKp (VersZg ×2, Umschlagzug), InstKp, SanKp | VersBtl (LogKp + InstKp + SanKp) |
| **Führung / Fernmelde** | Stabszug, FmZg (Mast, Satellit), ELOKA-Trp | StVersKp (je Gattung leicht verschieden) | – |

**Brigade (Vorschlag PzGrenBrig):** Stab/Stabskompanie (Gefechtsstand, FmZg, ELOKA), 2 PzGrenBtl, 1 PzBtl, AufklKp, PiKp, FlaBttr, ArtBtl, VersBtl – rund 1 400 Soldaten, 300 Fahrzeuge (als Menüauswahl mit Hinweis auf Leistung). **Division** nur als Rahmen (mehrere Brigaden), kein eigenes Template.

**Rot (Gegner):** Vorschlag eigene Gliederungen nach anderem Muster (z. B. Mot.-Schützenbataillon mit 3 Kp à 10 SPz, Panzerbataillon mit 31 Kpz, Artilleriebataillon mit 18 Geschützen) aus denselben Fahrzeugtypen, damit die Seiten sich unterscheiden (Entscheidung §10 Nr. 3).

## 5. Datenmodell

- **`UMilOrgTemplate` erweitern:** `ShortName` („PzKp“), `Branch` (Gameplay Tag `MilSim.Branch.{Armor, Mechanized, Infantry, Recon, Artillery, Engineer, AirDefense, Logistics, Medical, Signals, Command}`), `Description`, `CatalogVisible` (im Menü anzeigen), Soll-Ausstattung (Güter, vorhanden über Fahrzeuge).
- **Gattungszeichen** (Kapitel D) und Branch kommen künftig aus dem Template statt abgeleitet; Ableitung bleibt Rückfall.
- **Doktrin-Rollen** (Manöver, Feuerunterstützung, Reserve, Logistik …) je Kind im Template – z. B. schwere Kompanie = Feuerunterstützung, StVersKp = Logistik/Führung, dritte Kampfkompanie = Reserve nach Doktrin.
- **Ebenenregeln** ergänzen (Batterie = Kompanie, Kompanietrupp unter Kompanie usw.).

## 6. Organigramm als Datenquelle

- Datei `Scripts/Data/organizations.json`: je Eintrag `name`, `short`, `display`, `branch`, `echelon`, `catalog`, `description`, `units` [{unit, role, count, commander}], `vehicles` [{vehicle, count}], `children` [{template, count, role}], `doctrine_role`.
- Skript `create_organizations_content.py`: liest die Datei, prüft Verweise (Einheiten, Fahrzeuge, Templates), sortiert nach Abhängigkeit, legt Templates an bzw. aktualisiert sie (idempotent); vorhandene Templates aus früheren Kapiteln werden nur ergänzt (Kurzname, Gattung), nicht umgebaut (Tests hängen daran).
- Ausgabe zusätzlich `Saved/OrgCatalog.csv` (Kurzname, Ebene, Soldaten, Fahrzeuge je Typ, Punkte) zum Prüfen.

## 7. Prüfung (Tests)

- **Katalogtest (Core):** jedes Katalog-Template hat Kurzname, Gattung, Ebene; Kinder erlaubt nach Ebenenregel; jede Kompanie/Batterie hat Führer und Funker, jedes Bataillon einen Gefechtsstand (Kommando-Lkw) und Versorgung (Versorgungs-, Instandsetzungs-, Sanitätsteile).
- **Sollstärke:** PzBtl hat 44 Kampfpanzer, PzGrenBtl 42+ Schützenpanzer, usw. (aus der Datei berechnet und gegen den Aufbau geprüft).
- **PIE-Test:** PzBtl und PzGrenKp erzeugen, aufsitzen, Angriff als Befehlskette (Kapitel D), Gefechtsstand und Meldungen laufen.
- **Lastprobe:** Brigade erzeugen (Dauer, Speicher), nicht als Dauerlastfall.

## 8. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Abnahme |
|---|---|---|
| I-M1 Datenmodell und Generator | Template-Felder (Kurzname, Gattung, Beschreibung, Katalog), Branch-Tags, Organigramm-Datei, Generator-Skript, Gattungszeichen aus dem Template | Test: Katalogfelder, Generator idempotent |
| I-M2 Kampftruppen | Panzer, Panzergrenadiere, Jäger bis Bataillon (inkl. schwerer Kompanien) | Test: Sollstärken, PIE PzBtl-Angriff |
| I-M3 Unterstützung | Aufklärung, Artillerie, Pioniere, Flugabwehr bis Kompanie/Bataillon | Test: Sollstärken |
| I-M4 Führung und Versorgung | StVersKp je Gattung, Stabszug, FmZg, VersBtl, SanKp, InstKp | Test: Führer/Funker/Versorgung je Ebene |
| I-M5 Brigade und Gegner | PzGrenBrig, rote Gliederungen (§10 Nr. 3), Katalog-Asset für das Menü, Doku | Tag `organizations` |

Danach: Menü F1-M1 … F1-M5 (`docs/CONCEPT_MENU.md`).

## 9. Leistung

- Ein PzBtl hat rund 300 Soldaten und 60 Fahrzeuge, eine Brigade rund 4 500 Soldaten und 400 Fahrzeuge – im Rahmen der Lastfälle (5 000 Soldaten, Mech/Mech2). Erzeugen einer Brigade gestaffelt über mehrere Schritte, falls nötig (Messung in I-M5).

## 10. Offene Entscheidungen

1. **Vorbild:** Bundeswehr-ähnliche Gliederungen für Blau (Vorschlag) – ja?
2. **Umfang:** alle Gattungen aus §4 bis Bataillon plus eine Brigade (Vorschlag) – oder zunächst nur Kampftruppen?
3. **Rot:** eigene Gliederungen nach anderem Muster (Vorschlag) oder dieselben wie Blau?
4. **Datenquelle JSON** (Vorschlag) oder CSV (in Tabellenkalkulation bearbeitbar)?
5. **Bestehende Templates:** unverändert lassen und nur ergänzen (Vorschlag) oder auf die neue Datenquelle umstellen?
