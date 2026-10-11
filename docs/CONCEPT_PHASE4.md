# CONCEPT_PHASE4.md – Konzept Phase 4: Organisation und Taktik

Stand: 2026-10-11. **Umgesetzt und abgeschlossen** (P4-M0 … P4-M9, Tag `phase-4`; Abnahme in `ARCHITECTURE.md`, Messwerte in `PERFORMANCE.md`). **Freigegeben** mit allen Empfehlungen aus §8 (KI eigener Automat, einfaches Moralmodell, Haltungs-Policy im Auftrag, Deckungspunkte zur Laufzeit, Rechtsklick Gegner = Feuer / Strg+Rechtsklick = Angriff, Budget Assault ≤ 5 / ≤ 10 ms, Reihenfolge wie §4); zusätzlich P4-M0 schnelle Kamerabewegung. Grundlage: `docs/VISION.md` (Abschnitte 5–7, 10), Grobplan in `docs/ROADMAP.md`, Ergebnisse aus Phase 3 (`docs/PERFORMANCE.md`).

## 1. Ziel

Vom „Bewegen und Schießen“ zu **militärisch sinnvoll handelnden Verbänden**: vollständig konfigurierbare Hierarchie bis Bataillon, mehr Formationen, kontextabhängige Befehle, Befehlsketten (Auftrag an einen Verband wird auf Untereinheiten verteilt, Status läuft zurück), Moral/Unterdrückung/Einsatzbereitschaft, Deckungs- und Gefahrenbewertung, KI auf Basis derselben Aufträge wie der Spieler.

**Abnahme (VISION 10):** vollständig konfigurierbare Hierarchie ✓, Formationen ✓, kontextabhängige Befehle ✓, Befehlsketten ✓, Moral und Einsatzbereitschaft ✓, Deckungs- und Gefahrenbewertung ✓ – jeweils mit Tests und PIE-Ende-zu-Ende-Nachweis, Budgets aus Phase 3 gehalten (Vorschlag siehe §6).

## 2. Ausgangslage (was schon trägt)

| Vorhanden | Nutzen für Phase 4 |
|---|---|
| Befehlsanforderung → Prüfung → Ausführung im festen Schritt (`FMilCommandRequest`, `UMilCommandSubsystem`) | wird zum vollständigen **Auftragsmodell** erweitert; Server-Schnittstelle bleibt |
| Hierarchie mit Ebenenregeln, Befehlshabern, `bIndependent`, Aufträgen (`FMilOrganizationModel`) | Grundlage für Befehlsketten, Nachfolge, Ebenenwechsel |
| Anker/Versatz-Formationen über die ganze Hierarchie, navmesh-bewusste Folger | neue Formen = neue Layout-Funktionen; Übergänge = Neuzuordnung der Plätze |
| Verbands-KI als reine Funktion (Wahrnehmung → Entscheidung → Befehle) | wird zur Auftrags-KI (KI erteilt Aufträge statt Einzelbefehle) |
| Simulations-LOD, Aggregation, Gruppen-/Segmentraster, Freiraum-Cache | Kostenbremse für Moral-, Deckungs- und Gefahrensysteme (nur High-LOD detailliert) |
| Reproduzierbarkeitstest, Lasttests | jede neue Logik muss beides bestehen |

## 3. Architektur

### 3.1 Auftragsmodell (`MilSimCore/MilOrder.h`)

```
FMilOrder
  Id (FMilOrderId), Parent (FMilOrderId), Children[]
  Type        (Tag MilSim.Order.{Move, Attack, Defend, Hold, Observe, Withdraw, UseCover, Patrol, Support})
  Target      (Ort | Einheit | Verband | Gebiet: Mittelpunkt + Radius/Polygon)
  Assignee    (FMilOrgId oder Einheitenliste)
  Priority, ROE, Formation, MovementPolicy (Tempo, Haltung: aufrecht/geduckt/kriechend, „Haltung frei“)
  Allowed     (Tags: MayUseCover, MayPursue, MayRetreat, MayReturnFire …)
  Abort       (Verlustquote, Zeit, Munitionsquote, Moral unter Schwelle)
  Status      (Pending, Active, Succeeded, Failed, Aborted) + Result-Grund (Tag)
```

- `UMilOrderSubsystem` (Game) hält alle Aufträge, schreitet sie im festen Schritt fort, prüft Abbruchbedingungen und rollt den Status hoch (Kind fertig → Eltern prüfen).
- `FMilCommandRequest` bleibt die **Netzwerk-/Eingabeschnittstelle**; ein Request erzeugt einen Wurzelauftrag. Bestehende Befehle (Move, Stop, SetFormation …) werden zu Auftragstypen oder bleiben Sofortbefehle (Haltung, ROE, Nachladen).
- Einheiten tragen weiterhin nur den Verweis auf ihren aktuellen (Blatt-)Auftrag.

### 3.2 Befehlsketten (`MilSimCore/MilTactics.h`)

- Reine Funktion `MilSim::Tactics::Decompose(OrgSnapshot, Order, Doctrine) → Teilaufträge`.
- **Doktrin als Data Asset** (`UMilDoctrineDefinition`) je Auftragstyp und Ebene, z. B. „Angriff, Zug: 1 Gruppe Feuerunterstützung aus Position X, 2 Gruppen Vorgehen in Keil, Trupps im Wechsel (Feuer und Bewegung)“. Keine festen Zahlen im Code.
- Neuplanung bei Auslösern: Untereinheit ausgefallen/zersprengt, Kontakt, Ziel erreicht, Abbruch eines Kindes.
- Status/Ergebnis läuft hoch (Panel/HUD zeigt Baum der Aufträge).

### 3.3 Kontextbefehle (`MilSimCore/MilContextCommand.h`)

- Reine Funktion `ResolveContext(Auswahlinfo, Ziel unter dem Cursor (Boden/Gegner/Freund/Deckung/Gebäude), Modifikatoren) → Auftragstyp + Parameter`.
- Vorschau im HUD vor dem Klick („Angreifen – 3 Gruppen“, „nicht ausführbar: keine Munition“) über die vorhandene Prüfung (`SubmitRequest` liefert Grund).

### 3.4 Moral, Unterdrückung, Einsatzbereitschaft (`MilSimCore/MilMorale.h`)

- Fragment `FMilUnitMorale { Morale 0..1, Suppression 0..1 }`, Werte je Einheitentyp (Data Asset).
- Ereignisse: Beinahetreffer (Geschoss passiert innerhalb X m – billig über `QuerySegment`), Verluste im Umkreis/Verband, Führerverlust, Erholung über Zeit (schneller in Deckung/ohne Beschuss).
- Wirkung: Unterdrückung erhöht Streuung, senkt Feuerrate/Tempo, legt nieder (Haltungs-Policy „frei“); niedrige Moral → verweigert Vorgehen, weicht aus (Auftrag schlägt fehl mit Grund).
- Verband: `Einsatzbereitschaft = f(Stärke, Munition, Moral)` – auch für aggregierte Verbände (Kampfwert aus P3-M5 erweitert).

### 3.5 Deckung, Gefahr, Feuerdisziplin (`MilSimCore/MilCover.h`, `MilThreat.h`; Game: `UMilCoverSubsystem`)

- **Deckungspunkte** beim Spielstart aus Navmesh-Kanten an `WorldStatic`-Hindernissen erzeugt (Abtasten der Hindernis-Ränder, Höhe per Trace → niedrige/hohe Deckung, Schutzrichtung); Raster zur Abfrage; Reservierung je Einheit.
- **Gefahrenkarte** je Fraktion (grobes Raster 50 m): bekannte Gegner, Feuerrichtungen, Abklingen; Aktualisierung auf Verbandsebene mit 1 Hz.
- **Verhalten:** unter Beschuss, wenn erlaubt: nächste passende Deckung zum Bedrohungsvektor (nur High-LOD; Medium/Low: vereinfachte Deckungswirkung über Haltung).
- **Feuerdisziplin:** vor dem Schuss Prüfung „eigene Einheit in der Schussbahn“ über `QuerySegment` (eigene Gruppe) – kein Eigenbeschuss mehr durch eigene Reihen.

### 3.6 KI

- Verbands-KI erteilt **Aufträge** (Angriff, Verteidigung, Patrouille, Unterstützung, Ausweichen) über denselben Weg wie der Spieler; Soldaten handeln über Auftrag, ROE, Moral, Deckung.
- Entscheidungsform: **eigener datengetriebener Zustandsautomat/Utility-Bewertung in Core** (reproduzierbar, testbar, serverfähig) – Empfehlung; StateTree erst prüfen, wenn Designer Verhalten ohne C++ bauen sollen.

### 3.7 Simulationsschritt (Ziel)

Befehle/Aufträge annehmen → **Aufträge fortschreiben/zerlegen** → Formationszuordnung → Simulations-LOD → Aggregation → Pfadbewegung → Formationsfolgen → Abstandshaltung → **Deckungswahl** → Kampf (inkl. Feuerdisziplin, Beinahetreffer) → **Moral/Unterdrückung** → KI → **Gefahrenkarte (1 Hz)** → Raster.

## 4. Meilensteine (Vorschlag)

| Meilenstein | Inhalt | Wichtigste Dateien | Nachweis |
|---|---|---|---|
| P4-M0 Kamera | schnelles Schwenken mit Shift + WASD/Pfeiltasten | `MilRtsCameraPawn`, `MilPlayerController` | Sichttest |
| P4-M1 Auftragsmodell | `FMilOrder`, `UMilOrderSubsystem`, Status/Ergebnis, Abbruchbedingungen, Migration der bestehenden Befehle, Auftragsanzeige im Panel | Core `MilOrder.h`, Game `MilOrderSubsystem`, `MilCommandSubsystem` (Anbindung) | Unit-Tests Statuslogik/Abbruch; alle bisherigen PIE-Tests grün |
| P4-M2 Hierarchie und Führung | Kompanie/Bataillon-Templates, Ebenenwechsel der Auswahl (Doppelklick = gleiche Einheiten, Taste „übergeordneter Verband“), Befehlshaber-Nachfolge im Modell (Rollenpriorität aus Template), Anzeige „selbstständig“ | Content-Skript, `MilSelection`, `MilOrganizationModel`, Panel | Unit-Tests Nachfolge/Auswahl; PIE: Kompanie bewegen, Führerausfall |
| P4-M3 Formationen | Reihe, Staffel links/rechts, Doppelreihe; Wechsel in Bewegung mit minimaler Platzneuzuordnung; Abstände nach Gefahr/Gelände (Spreizfaktor) | `MilFormationLayout`, Formation-Assets | Unit-Tests Formen/Zuordnung; PIE: Wechsel während Marsch ohne Durcheinander |
| P4-M4 Kontextbefehle | `ResolveContext`, Aufträge Angreifen, Verteidigen, Stellung halten, Beobachten, Rückzug, Deckung nutzen; HUD-Vorschau und Ausführbarkeit | Core `MilContextCommand.h`, `MilPlayerController`, `MilHUD` | Unit-Tests Auflösung; Sichttest |
| P4-M5 Befehlsketten | `Decompose`, Doktrin-Assets, Neuplanung, Status-Rückmeldung | Core `MilTactics.h`, `UMilDoctrineDefinition` | Unit-Tests Zerlegung (Zug/Kompanie); PIE: Zugangriff mit Feuerunterstützung erreicht Ziel |
| P4-M6 Moral und Unterdrückung | Fragment, Ereignisse, Wirkungen, Erholung, Verbands-Einsatzbereitschaft | Core `MilMorale.h`, Kampf | Unit-Tests; PIE: Beschuss → Unterdrückung → Niederwerfen, Erholung |
| P4-M7 Deckung, Gefahr, Feuerdisziplin | Deckungspunkte, Gefahrenkarte, Deckungswahl, kein Schießen durch eigene Leute | Core `MilCover.h`, `MilThreat.h`, Game `UMilCoverSubsystem` | Unit-Tests; PIE: Gruppe unter Feuer nutzt Mauern; Eigentreffer im Gefechtstest = 0 |
| P4-M8 KI ausbauen | Angriff, Verteidigung, Patrouille, Unterstützung über Aufträge | `MilOrgAI` | PIE: KI-Kompanie greift an, verteidigt, weicht aus |
| P4-M9 Abschluss | Lastfall „Assault“ (Angriff mit Befehlsketten, Moral, Deckung) in `MilSimPerf`, Budgets, Doku | – | Tag `phase-4` |

Reihenfolge begründet: Auftragsmodell zuerst (alles Weitere hängt daran), Moral vor Deckung (Deckung reagiert auf Unterdrückung), KI zuletzt (nutzt alle Bausteine).

## 5. Teststrategie

- Je Meilenstein: reine Logik in Core mit Unit-Tests, Anbindung, mindestens ein PIE-Ende-zu-Ende-Test.
- `MilSim.Game.Integration.Reproducibility` erweitert um Aufträge/Moral/Deckung (bitgleich).
- Neuer Lastfall **Assault** (`MilSimPerf.Stress.Assault_<N>`): Kompanien greifen mit Befehlsketten an.
- Sichttests durch den Benutzer: Kontextbefehle, Formationswechsel, Deckungsverhalten, Auftragsanzeige.

## 6. Performance

- Alle neuen Einheiten-Systeme nach Simulations-LOD: Deckungswahl/Beinahetreffer nur High; Moral-Update einfach (O(1) je Einheit) und für Medium/Low gestaffelt; Gefahrenkarte 1 Hz auf Verbandsebene; Zerlegung nur bei Auslösern.
- **Budgetvorschlag Phase 4:** Lastfall Assault mit 5 000 Soldaten Simulation ≤ 5 ms Mittel / ≤ 10 ms p99 (Phase 3: Fight ≤ 4 / ≤ 8 ms bleibt für den unveränderten Lastfall Fight).

## 7. Risiken

| Risiko | Gegenmaßnahme |
|---|---|
| Zerlegung erzeugt unplausible Teilaufträge in engem Gelände | Doktrin-Parameter, Freiraum-Cache/Navmesh-Projektion, Fallback „ganzer Verband als Formation“ |
| Deckungspunkt-Erzeugung teuer oder lückenhaft auf großen Karten | zunächst Laufzeit-Erzeugung auf Platzhalterkarten; Bake als Asset in Phase 7 |
| Rückkopplungen Moral ↔ KI (Oszillation, alle fliehen) | Hysterese, Mindestdauer von Zuständen, Tests mit festen Szenarien |
| Verständlichkeit für den Spieler | Auftragsbaum im Panel, HUD-Vorschau, Gründe bei Fehlschlag |
| Kosten steigen über das Budget | Lastfall Assault früh (ab P4-M5) mitmessen |

## 8. Offene Entscheidungen (vor Freigabe)

1. **KI-Entscheidungsform:** eigener datengetriebener Automat/Utility in Core (Empfehlung) oder StateTree.
2. **Umfang Moralmodell:** einfach – Moral, Unterdrückung, Erholung, Niederwerfen/Ausweichen (Empfehlung) – oder erweitert (Panik, Kapitulation, Ausdauer).
3. **Automatisches Aufstehen beim Bewegen** (offen seit P2): Haltungs-Policy im Auftrag, Standard „zum Bewegen aufstehen, unter Unterdrückung kriechen“ (Empfehlung).
4. **Deckungspunkte:** Laufzeit-Erzeugung beim Start (Empfehlung für Phase 4) oder Editor-Bake.
5. **Rechtsklick auf Gegner:** bleibt „Feuer auf Ziel“, Angriff (Vorgehen) über Strg+Rechtsklick bzw. Kontextmenü (Empfehlung) – oder Rechtsklick = Angriff.
6. **Budget Phase 4:** Assault ≤ 5 ms / ≤ 10 ms p99 (Empfehlung) oder Phase-3-Budget unverändert.
7. **Reihenfolge:** wie §4 oder Moral/Deckung vor Befehlsketten (früher sichtbare Wirkung im Gefecht).
