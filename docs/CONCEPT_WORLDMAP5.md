# CONCEPT_WORLDMAP5.md – WK5: Ressourcen und strategische Logistik

Stand: 2026-11-11. Status: **WK5-M1 bis WK5-M8 umgesetzt; WK5 / Version 0.5.4 abgeschlossen**. Grundlage sind
`docs/VISION_LONGTERM.md` Version 0.5.4, der abgeschlossene WK4-Stand und die vorhandenen strategischen Karten-,
Streitkräfte- und Politikverträge.

## 1. Ziel

WK5 macht Ressourcen auf der Weltkarte zu einem ortsgebundenen, erhaltenen und transportierbaren Zustand.
Personal, Munition, Treibstoff, Ersatzteile, medizinische Versorgung, Ausrüstung und ausgewählte Bau-/
Versorgungsgüter liegen in Depots oder bei Formationen, werden verbraucht, produziert, reserviert und entlang
des vorhandenen multimodalen Verkehrsnetzes bewegt.

Strategische Logistik soll militärische Entscheidungen bereits beeinflussen, ohne Version 0.5.5 oder 0.5.6
vorwegzunehmen. Ein motorisierter Verband ohne reservierbaren Treibstoff kann keinen beliebig langen Marsch
beginnen; eine gesperrte Bahnlinie oder zerstörte Brücke verringert beziehungsweise unterbricht den Durchsatz;
fehlende Munition wird sichtbar. Belastbare reale Verbandsausstattung, Gefechtsverbrauch, Verluste und
Frontinterdiktion folgen erst in späteren Versionen.

## 2. Verbindliche Grundsätze

- Ressourcen existieren an konkreten Infrastrukturknoten, Logistikstandorten oder Formationen, niemals als
  unsichtbarer globaler Akteurspool.
- Keine Ressource entsteht oder verschwindet stillschweigend. Produktion, Verbrauch, Verlust, Transfer und
  Korrektur besitzen jeweils einen revisionierten Buchungseintrag.
- Mengen werden in ganzzahligen kleinsten Einheiten gespeichert. Anzeige und taktische Übergabe dürfen
  umrechnen, der strategische Kern arbeitet nicht mit fortlaufend driftenden Fließkommamengen.
- Transportkapazität ist eine zeitgebundene Leistung eines Verkehrswegs oder Transportpools und kein
  verbrauchbares Lagergut.
- Statische Definitionen liegen im textbasierten Logistikpaket; Bestände, Aufträge, Transporte, Reservierungen,
  Produktion und Ereignisse liegen ausschließlich in der Session.
- Verwaltungsgrenze, tatsächliche Kontrolle, politisches Zugangsrecht, Eigentum eines Bestands und aktuelle
  Position eines Transports bleiben getrennte Sachverhalte.
- Routen verwenden das bestehende Straßen-, Bahn-, Wasser- und Luftnetz. Es entstehen keine Logistik-Hexfelder
  und keine neuen politischen Regionen.
- Der strategische Zustand ist später die Autorität für Gefechte. Ein Gefecht erhält nur reservierte Mengen
  und gibt Restbestand sowie Verbrauch zurück; es entsteht kein zweiter unabhängiger Ressourcenbestand.
- KI und Spieler benutzen dieselben geprüften Befehlsgrenzen. Es gibt weder Tick je Transport noch versteckte
  Ressourcenboni für KI-Akteure.
- Reale Ausgangsdaten, Schätzungen, unbekannte Werte und fiktive Übungswerte bleiben sichtbar unterschieden.

## 3. Umfang

### 3.1 Bestandteil von WK5

- textbasierter strategischer Ressourcenkatalog mit stabilen IDs und optionaler Zuordnung zu bestehenden
  `MilSim.Supply.*`-Tags;
- ortsgebundene Lager und Formationsinventare mit Kapazität, Eigentümer, Reservierung und Revisionshistorie;
- Personal, Munition, Treibstoff, Ersatzteile, medizinische Versorgung, Ausrüstung und Bau-/Versorgungsgüter;
- fiktive Bedarfs- und Verbrauchsprofile für den regionalen Pilotdatensatz;
- Bedarfsmeldungen, Prioritäten, Mindestbestände und abgeleitete Reichweite in Stunden;
- ressourcenabhängige strategische Bewegung, zunächst vor allem Treibstoff;
- multimodale Nachschubrouten mit politischem Zugang, Infrastrukturzustand und zeitbezogener Restkapazität;
- aggregierte Transporte mit Quelle, Ziel, Ladung, Route, Position, ETA und Status;
- Umschlag zwischen Straße, Bahn, Wasser und Luft an geeigneten Knoten;
- explizite Sperren, Verzögerungen und Transportverluste als nachvollziehbare Ereignisse;
- begrenzte Produktion, Wiederauffüllung und ressourcengestützte Infrastrukturreparatur;
- deterministischer Logistikplaner für KI-Akteure;
- Logistikbereich links und reine Logistikoverlays rechts;
- persistenter regionaler End-to-End-Slice und Skalierungstests.

### 3.2 Nicht Bestandteil von WK5

- vollständige Volkswirtschaft, Preise, Geld, Haushalt, Handel, Sanktionen oder ziviler Markt;
- detaillierte Fabrik-, Landwirtschafts-, Energie- oder Rohstoffketten;
- belastbare reale Bestands-, Verbrauchs- oder Produktionszahlen einzelner Staaten und Verbände;
- automatische Ableitung genauer Munition aus jedem realen Waffensystem;
- taktische Lastwagen-, Zug-, Schiffs- oder Flugzeugbewegung auf der Weltkarte;
- Gefechtsverbrauch, Verwundetenbehandlung, Ersatz einzelner Fahrzeuge oder Soldaten;
- automatische Interdiktion durch Fronten, Luftangriffe, Partisanen oder Seeblockaden;
- strategische Moral-, Feuerkraft- oder Kampfstärkewirkung von Mangelzuständen;
- globale Handels- oder Bündnisversorgung ohne konkreten Auftrag, Zugang und Route;
- Echtzeitaktualisierung externer Wirtschafts- oder Logistikdaten.

## 4. Anschluss an vorhandene Systeme

### 4.1 Karten- und Infrastrukturvertrag

`FMilInfrastructureNode`, `FMilTransportLink`, `FMilInfrastructureStatus` und `FindRoute` bleiben die
geografische Grundlage. WK5 interpretiert die bisherige allgemeine Kantenkapazität nicht nachträglich als exakt
belegte Tonnenzahl. Das Logistikpaket ordnet Transportart und `CapacityClass` statischen Durchsatzprofilen zu.
Der effektive Durchsatz entsteht aus Profil, `RemainingCapacityFactor`, zeitlichen Reservierungen und
gegebenenfalls einer expliziten Störung.

### 4.2 Streitkräfte- und Politikvertrag

Formationsinventare referenzieren stabile WK3-Formations-IDs. Fiktive Logistikprofile werden über
Strukturdefinition oder konkrete Formationsdefinition zugeordnet; der Kerncode kennt keine staaten- oder
verbandsspezifischen Sonderfälle. Routenprüfung verwendet WK4-Zugangs- und Durchmarschrechte gegen den aktuellen
Infrastrukturcontroller. Ein Friedens-, Bündnis- oder Kriegszustand allein gewährt oder entzieht keinen Zugang.

### 4.3 Taktische Logistik

Die vorhandenen `UMilSupplyDefinition`-Assets und `FMilInventory` bleiben für Gefechtskarten zuständig.
`MilSimWorldMap` lädt diese Assets nicht und erhält keine Abhängigkeit von `MilSimGame`. Eine strategische
Ressourcendefinition darf stattdessen eine stabile taktische Tag-ID wie `MilSim.Supply.Fuel` tragen. Die spätere
Gefechtsübergabe löst diese ID außerhalb des Weltkartenmoduls gegen den taktischen Katalog auf.

Der strategische Bestand bleibt dabei maßgeblich: Vor einer Gefechtsentfaltung wird ein Manifest reserviert,
beim Start atomar aus dem Formationsbestand ausgebucht und nach Ende mit Restmengen, Verbrauch und Verlusten
abgeglichen. WK5 definiert Vertrag und Buchungsarten; die vollständige Gefechtsintegration folgt mit WK6.

## 5. Statisches Logistikpaket

`FMilStrategicLogisticsPackage` wird der vierte textbasierte Weltkartenvertrag. Paketformat 1 bindet sich an ID
und Revision von Karten- und Streitkräftepaket. Das Politikpaket wird beim Sessionladen gemeinsam validiert,
aber nicht statisch dupliziert. Das Paket enthält:

- Paket-ID, Revision, Referenzdatum, Quellenmanifest und Datenqualität;
- `FMilStrategicResourceDefinition` mit stabiler Ressourcen-ID, Kategorie, Basiseinheit, kleinster Einheit,
  Gewicht, Volumen und optionaler taktischer Tag-ID;
- `FMilStrategicLogisticsProfileDefinition` mit Sollbestand, Mindestbestand, Priorität sowie Verbrauch je
  Aktivitätszustand;
- `FMilStrategicCapacityProfile` für Verkehrsart, Kapazitätsklasse, Masse/Volumen pro strategischer Stunde und
  Umschlaganforderungen;
- `FMilStrategicLogisticsSiteDefinition` für Depot, Umschlag, Produktion, Sanität oder Reparatur an einem
  vorhandenen Infrastrukturknoten;
- `FMilStrategicProductionRecipe` mit Eingängen, Ausgängen, Durchsatz und Standortanforderungen;
- ausdrücklich fiktive Ausgangsbestände und Profilzuordnungen für den Pilot-Slice;
- ID-Aliase für verlustfreie spätere Umbenennungen.

Paketdefinitionen sind keine Sessionobjekte. Ein Spielstand referenziert sie über IDs und dupliziert weder
Ressourcenkatalog, Rezepte, Standortdefinitionen noch Verbrauchsprofile.

## 6. Mengen, Bestände und Buchungen

### 6.1 Kanonische Menge

`FMilStrategicResourceAmount` besteht aus `ResourceId` und einer nichtnegativen `int64 Quantity`. Die Definition
legt fest, was eine Einheit bedeutet, beispielsweise Person, Liter, Schuss, Stück oder Gramm. Große Anzeigen
werden ausschließlich formatiert. Gewicht und Volumen werden mit geprüfter Überlaufgrenze aus der Menge
abgeleitet.

Unbekannt ist nicht Null. Ausgangsbestände besitzen deshalb zusätzlich einen Datenstatus. Ein unbekannter
Bestand darf angezeigt, aber nicht für einen Transport reserviert werden, bis ein Szenario oder Import ihn
explizit setzt.

### 6.2 Lager und Formationsinventar

`FMilStrategicStockpileState` besitzt stabile ID, Standortknoten, Eigentümerakteur, Kapazität, bekannte Mengen,
reservierte Mengen, Revision, Zeit und Ursache. `FMilStrategicFormationSupplyState` bindet dieselben
Mengenregeln an eine Formation und ergänzt Profil, Zielbestand, Versorgungspriorität und abgeleitete Reichweite.
Eine Formation bleibt ihr eigener beweglicher Standort; ein Depot bleibt an einen Kartenknoten gebunden.

Eigentümer und aktueller Infrastrukturcontroller können voneinander abweichen. Ein Kontrollwechsel überschreibt
weder Bestand noch Eigentümer automatisch. Beschlagnahme, Freigabe oder Zerstörung benötigt später einen
expliziten autorisierten Befehl beziehungsweise ein Front-/Gefechtsereignis.

### 6.3 Reservations- und Buchungsregeln

- Reservierung verringert den verfügbaren, nicht den gesamten Bestand.
- Abfahrt bucht die reservierte Menge aus der Quelle in genau einen Transport um.
- Ankunft bucht die Restladung atomar vom Transport ins Ziel.
- Stornierung gibt noch nicht abgefahrene Lager- und Kapazitätsreservierungen frei.
- Produktion ist eine explizite Quelle; Verbrauch und Verlust sind explizite Senken.
- Eine Korrekturbuchung benötigt Ursache, Autor und Datenstatus und darf Historie nicht umschreiben.

`FMilStrategicResourceTransaction` bildet diese Vorgänge append-only ab. Der Validator rekonstruiert je
Ressource die Bilanz aus Ausgangsbestand, Produktion, Verbrauch, Verlust und Transfers und lehnt negative oder
doppelt gebuchte Mengen ab.

## 7. Bedarf, Verbrauch und Versorgungswirkung

Ein Logistikprofil beschreibt pro Ressource Soll, Mindestwert, kritischen Wert und Verbrauch für die Zustände
Reserve, stationär und strategisch bewegt. Kampfverbrauch bleibt Null beziehungsweise unbekannt, bis WK6 einen
Gefechtsbericht zurückgibt. Personal und Ausrüstung können gelagert und transportiert werden, werden in WK5 aber
nicht automatisch in die WK3-Personal-/Ausrüstungsstärke eingebaut.

`FMilStrategicSupplyDemand` hält berechneten Bedarf, Priorität, frühesten/letzten Bedarfstermin, Ziel und
Erfüllungsstatus. Bedarf ist eine Anfrage und noch keine Ressource. Mehrere Anfragen dürfen nur einmal Bestand
reservieren.

Als unmittelbare militärische Wirkung gilt in WK5:

- Ein strategischer Marsch reserviert den im Profil bestimmten Treibstoff für seine Route.
- Reicht der verfügbare Treibstoff nicht, wird der Auftrag abgelehnt oder auf die nachweislich erreichbare
  Teilstrecke begrenzt; es gibt keinen kostenlosen Restweg.
- Laufender Grundverbrauch kann einen Bestand bis Null, nie darunter, senken und erzeugt eine Mangelmeldung.
- Munitions-, Medizin-, Ersatzteil-, Personal- und Ausrüstungsmangel wird als logistischer Status sichtbar,
  verändert aber noch nicht automatisch Kampfstärke, Moral oder WK3-Bereitschaft.

Die Oberfläche zeigt Zielerfüllung, verfügbare Menge, reservierte Menge, Reichweite in Stunden und erwartete
nächste Lieferung. Ein eigener `LogisticalReadiness`-Wert wird abgeleitet und überschreibt nicht
`FMilStrategicFormationCondition::Readiness`.

## 8. Routen und Kapazität

### 8.1 Logistikroute

`FMilStrategicLogisticsRouteRequest` ergänzt die bestehende Routensuche um Akteur, Frachtgewicht/-volumen,
Abfahrtszeit, erlaubte Verkehrsarten, benötigte Spurweite, politische Berechtigung und Umschlaggrenze. Eine
Route besteht aus stabil sortierten Kanten und Umschlagpunkten. Kosten berücksichtigen Reisezeit, Zustand,
Umschlagzeit und Kapazitätsknappheit; Gleichstände werden über stabile IDs gelöst.

Eine Route ist nur gültig, wenn jede Kante zum geplanten Zeitfenster:

- intakt oder mit positiver Restkapazität eingeschränkt ist;
- für den Akteur politisch zugänglich ist;
- zur Verkehrsart und gegebenenfalls Spurweite passt;
- eine geeignete Umschlagstelle für einen Moduswechsel besitzt;
- genügend noch nicht reservierte Masse- und Volumenkapazität bietet.

### 8.2 Zeitbezogene Kapazitätsreservierung

`FMilStrategicCapacityReservation` reserviert Kapazität je Kante und einstündigem Zeitfenster. Reservierungen
werden nach Priorität, Anforderungszeit und stabiler Auftrags-ID deterministisch vergeben. Sie werden beim
Stornieren oder endgültigen Verlassen der Kante freigegeben; vergangene Fenster werden als Buchungsereignis
zusammengefasst, nicht endlos als aktive Arrays gehalten.

Transportmittel werden in WK5 als `FMilStrategicTransportPoolState` pro Akteur, Standort und Verkehrsart
aggregiert. Ein Pool stellt Masse/Volumen je Stunde bereit und kann zeitlich gebunden sein. Einzelne Lkw, Wagen,
Schiffe oder Luftfahrzeuge erscheinen erst beim späteren Entfalten oder durch konkrete Streitkräftedaten.

## 9. Transportlebenszyklus

`FMilStrategicSupplyOrder` beschreibt Absicht, Quelle, Ziel, Ressourcen, Priorität und Termin. Nach erfolgreicher
Bestands- und Kapazitätsreservierung entsteht ein `FMilStrategicShipmentState` mit Route, Legs, Ladung,
Fortschritt und ETA. Zustände sind:

`Planned → Reserved → InTransit → WaitingForTransfer → Delivered`

sowie die End-/Fehlerzustände `Suspended`, `Cancelled` und `Lost`. Jeder Übergang besitzt Ursache, Zeit und
Revision. Ein Transport ist ein aggregierter Datensatz, kein Actor und kein eigener Tick.

Eine Infrastrukturänderung prüft nur betroffene aktive Routen neu. Ist ein nächstes Leg blockiert, wartet der
Transport am letzten erreichten Knoten oder erhält eine neue geprüfte Route. Bereits zurückgelegte Entfernung
und verbrauchte Zeit werden nicht zurückgesetzt.

`FMilStrategicLogisticsDisruption` kann für fiktive Szenarien zeitlich begrenzt Kapazität, Geschwindigkeit oder
Ladungsverlust auf einer Kante beziehungsweise an einem Standort beeinflussen. Verlust ist nie zufällig
versteckt: Ereignis, Ursache, betroffener Transport und Menge werden persistiert. Automatische Feindeinwirkung
folgt erst mit Fronten und Gefechtsauflösung.

## 10. Depots, Produktion und Reparatur

Logistikstandorte verwenden vorhandene Infrastrukturknoten. Ein Depot stellt Lager- und Umschlagkapazität, ein
Produktionsstandort eine oder mehrere Rezepte, ein Reparaturstandort Arbeitskapazität bereit. Produktion
verbraucht Eingänge und erzeugt Ausgänge in festen strategischen Zeitfenstern; ohne Eingänge, Kontrolle oder
funktionsfähigen Standort pausiert sie nachvollziehbar.

WK5 bildet nur ausgewählte fiktive Kapazitäten ab. Es gibt keine makroökonomische Optimierung. Ein einfaches
Rezept darf beispielsweise Bau-/Versorgungsgüter in ein regionales Depot liefern oder medizinische Versorgung
auffüllen, solange jede Menge bilanziert wird.

Infrastrukturreparatur wird als `FMilStrategicRestorationTask` an den vorhandenen
`FMilInfrastructureStatus` gebunden. Sie reserviert Ersatzteile/Baumaterial und Reparaturkapazität, schreitet
stündlich fort und erhöht `RemainingCapacityFactor` über den bestehenden Infrastrukturbefehl. Ohne Material
pausiert sie. Formationsfahrzeuge oder Waffen werden in WK5 noch nicht einzeln instandgesetzt.

## 11. Strategischer Zeitschritt

`AdvanceHours` ruft die Logistik in festen einstündigen Quanten auf; Restzeiten werden deterministisch
akkumuliert. Innerhalb jedes Quantums gilt eine feste Reihenfolge:

1. am Intervallanfang fällige Ankünfte und Umschläge buchen;
2. autorisierte Produktion, Grundverbrauch und Reparaturfortschritt buchen;
3. Bedarf und Mangelstatus neu berechnen;
4. neue Aufträge stabil nach Priorität, Zeit und ID planen und reservieren;
5. Transporte entlang reservierter Legs fortschreiben;
6. abgeleitete Statuswerte und Ereignisse aktualisieren.

Keine Phase liest einen teilweise geschriebenen Zustand einer späteren Phase. Akteure, Standorte, Aufträge und
Transporte werden in stabiler ID-Reihenfolge verarbeitet. Gleicher Zustand und gleiche Befehle erzeugen gleiche
Routen, Buchungen und Ankunftszeiten.

## 12. Befehlsgrenzen und Multiplayer-Vorbereitung

Jede Zustandsänderung erfolgt über eine geprüfte Anforderung, mindestens:

- Bestand setzen/korrigieren – nur Szenarioimport oder autorisierte Administration;
- Versorgungsauftrag erstellen, priorisieren oder stornieren;
- Produktions- oder Reparaturauftrag aktivieren, pausieren oder beenden;
- Transport umleiten;
- explizite Störung oder Verlustwirkung anwenden;
- taktisches Manifest reservieren, übernehmen und abrechnen.

Die Prüfung umfasst Akteurssteuerung, Eigentum, politischen Zugang, bekannte Menge, Lagerkapazität, vorhandenen
Transportpool, Infrastrukturzustand und Ursache. UI-Code erhält keinen direkten Schreibzugriff auf Sessionarrays.
Diese Grenze ist später der natürliche Server-RPC- und Autoritätspunkt; WK5 implementiert noch keinen
Mehrspieler.

## 13. Oberfläche und Kartenoverlays

Die bestehende Drei-Spalten-Anordnung bleibt verbindlich:

- links stehen **Politik**, **Militär** und darunter **Logistik** senkrecht im gemeinsamen Arbeitsdock;
- die Karte bleibt flexibel in der Mitte;
- rechts stehen alle Overlay-Schalter und Legenden weiterhin ausschließlich senkrecht.

Der Logistikbereich zeigt für die gemeinsame Akteurs-/Formations-/Knotenauswahl Bestände, Bedarf, Reichweite,
offene Aufträge, Transporte, ETA, Engpass und letzte Buchung. Bereiche dürfen einklappbar sein, aber Politik und
Militär werden nicht auf die rechte Seite verschoben.

Neue reine Darstellungsoverlays sind mindestens:

- Bestände/Versorgungslage;
- aktive Nachschubrouten und Transporte;
- genutzte/freie Streckenkapazität;
- Depots, Umschlag, Produktion und Reparatur;
- Engpässe, Sperren und Störungen.

Overlays lesen Momentaufnahmen und verändern keine Session. Farben werden zusätzlich durch Linienart, Symbol,
Breite oder Muster unterschieden. Verwaltungs-, Anspruchs-, Kontroll- und Frontgeometrie bleibt unverändert.

## 14. Deterministischer Logistikplaner

Der Planer bearbeitet nur als `AI` gesteuerte Akteure in festen Intervallen. Er bewertet offene Bedarfe mit
benannten Faktoren: Kritikalität, Zielpriorität, Restreichweite, Entfernung, ETA, verfügbare Menge,
Transportkapazität, politische Zugänglichkeit und Routensicherheit. Kandidaten und Gleichstände werden stabil
sortiert.

Er darf Versorgungs-, Produktions- und Reparaturaufträge über dieselben Befehlsgrenzen wie ein Spieler erzeugen.
Er darf keine Ressource erzeugen, keinen Vertrag schließen, keine fremde Infrastruktur passieren und keine
Störung erfinden. Nicht erfüllbarer Bedarf erzeugt eine erklärbare Entscheidung mit Ablehnungsgrund statt eines
versteckten Bonus. Planung und Ausführung werden wie in WK4 getrennt persistiert.

## 15. Persistenz und Migration

Sessionformat 9 ergänzt Paketbindung und dynamische Logistikobjekte. Die Migration aus Format 8:

1. erhält sämtliche WK4-Zustände unverändert;
2. bindet bei vorhandenem Logistikpaket dessen ID und Revision;
3. materialisiert nur ausdrücklich fiktive oder quellenbelegte Ausgangsbestände;
4. markiert alle nicht belegten Formationsbestände als unbekannt, niemals als Null oder voll;
5. erzeugt keine Transporte, Produktion oder Bedarfsereignisse rückwirkend.

Laden bleibt transaktional: Paketbindung, Referenzen, Bilanz, Reservierungen, Routen, Revisionen und Ereignisse
werden vollständig geprüft, bevor die laufende Session ersetzt wird. Statische Ressourcen-, Profil-, Standort-
und Rezeptdefinitionen erscheinen nicht im Session-JSON.

## 16. Datenherkunft und Kennzeichnung

Der erste regionale Slice bleibt ausdrücklich fiktiv. Reale Geografie und vorhandene Infrastrukturknoten dürfen
als räumliche Grundlage dienen; konkrete Lagerorte, Bestände, Verbräuche, Transportpools und Produktion werden
nicht als aktuelle reale Militärdaten behauptet. Jeder Seed trägt Referenzdatum, Qualitätsstatus und
`bFictionalScenario`.

Das Exportwerkzeug arbeitet reproduzierbar aus einer kleinen textbasierten Quelle und prüft mit `--check`, dass
Paket und Quelle übereinstimmen. Bestehende taktische Supply-Tags werden nur referenziert. Änderungen an
`.uasset`-Definitionen sind für WK5 nicht erforderlich.

## 17. Tests und Leistungsbudgets

### 17.1 Korrektheit

- Paket- und Format-8→9-Migration einschließlich unbekannter Werte;
- Mengenbilanz, Reservierung, Abfahrt, Ankunft, Stornierung und Korrektur;
- keine negativen Bestände, Doppelreservierung oder doppelte Ankunft;
- Routen mit Zugang, Kontrolle, Moduswechsel, Spurweite, Sperre und Restkapazität;
- Treibstoffwirkung auf strategische Bewegung;
- Umleitung, Warten, expliziter Verlust und Wiederaufnahme;
- Produktion und ressourcengestützte Reparatur;
- deterministische KI-Entscheidungen und identischer Roundtrip;
- UI-/Overlayvertrag ohne Zustandsmutation;
- statische Paketdefinitionen fehlen im Session-JSON.

### 17.2 Budgets für den Abschluss-Slice

| Vorgang | Budget |
|---|---:|
| vier Pakete laden und streng validieren | < 1.000 ms |
| einzelne regionale Logistikroute | < 5 ms |
| Planung für 50 Formationen | < 20 ms je strategischer Stunde |
| UI-/Overlayableitung für den regionalen Slice | < 4 ms |
| 500 Formationen, 1.000 Lager und 5.000 aktive Transporte | < 50 ms je strategischer Stunde |
| Roundtrip mit 10.000 Buchungen | < 1.000 ms und < 15 MB JSON |

Die Messungen laufen im reinen Runtime-Datenmodell ohne Slate- oder Actor-Ticks. Zusätzlich müssen alle WK2-
bis WK4-Regressionstests und die vollständige reguläre `MilSim.`-Suite bestehen.

## 18. Meilensteine

| Meilenstein | Kurze Beschreibung | Abnahme |
|---|---|---|
| **WK5-M1 Logistikvertrag und Migration – umgesetzt 2026-11-05** | Ressourcenpaket, stabile IDs, Mengenmodell, Paketbindung und verlustfreie Format-8→9-Migration | synthetisches Paket; unbekannt bleibt unbekannt; statische Definitionen fehlen im Save |
| **WK5-M2 Bestände, Reservierungen und Bilanz – umgesetzt 2026-11-05** | ortsgebundene Lager/Formationsinventare und append-only Buchungen ohne Doppelverwendung | Einlagern, Reservieren, Transfer, Storno, Korrektur und strenger Bilanz-Roundtrip |
| **WK5-M3 Bedarf, Verbrauch und Versorgungswirkung – umgesetzt 2026-11-05** | Profile, Bedarf, Mangelstatus und treibstoffgebundene strategische Bewegung | stündlicher Verbrauch; keine negativen Mengen; Bewegung stoppt ohne nachweisbaren Treibstoff |
| **WK5-M4 Routen und Transportkapazität – umgesetzt 2026-11-05** | politische Zugangsprüfung, multimodale Wege, Umschlag sowie Zeitfenster-/Poolreservierungen | Engpass, Sperre, Kontrollwechsel und konkurrierende Aufträge werden deterministisch gelöst |
| **WK5-M5 Transporte und Störungen – umgesetzt 2026-11-05** | aggregierter Transportlebenszyklus mit ETA, Umleitung, Warten und expliziten Verlusten | Quelle→Route→Ziel bilanziert; Unterbrechung setzt weder Zeit noch Ladung zurück |
| **WK5-M6 Depots, Produktion und Reparatur – umgesetzt 2026-11-09** | Logistikstandorte, begrenzte Rezepte und materialgebundene Wiederherstellung von Infrastruktur | Produktion ohne Gratisressourcen; Reparatur pausiert ohne Material und stellt Kapazität geprüft her |
| **WK5-M7 Logistikoberfläche und deterministischer Planer – umgesetzt 2026-11-09** | Logistik links, Overlays rechts und erklärbare KI-Priorisierung über dieselben Befehlsgrenzen | Layout, Auswahl, View-Zustand, identische KI-Entscheidung und keine unerlaubte Route |
| **WK5-M8 Regionaler Logistik-Slice – umgesetzt 2026-11-11** | fiktive End-to-End-Versorgung für zwölf Akteure und 50 Formationen mit Persistenz und Skalierung | Bedienfluss, Budgets, vollständige Suite und Sichttest |

Jeder Meilenstein erhält einen eigenen lokalen Commit. Binäränderungen werden in `docs/BINARY_CHANGES.md`
protokolliert. Der geplante WK5-Pfad ist textbasiert beziehungsweise C++/Slate; neue `.uasset`- oder
`.umap`-Dateien sind nicht vorgesehen.

## 19. Erwartete Dateien und Systeme

Voraussichtlich neu:

- `Source/MilSimWorldMap/Public/MilStrategicLogistics.h`;
- `Source/MilSimWorldMap/Private/MilStrategicLogistics.cpp`;
- `Content/MilSim/WorldMap/WK5_CentralEuropeLogistics.json`;
- kleine textbasierte Pilotquelle unter `Content/MilSim/WorldMap/SourceData/`;
- `Scripts/Python/export_worldmap_logistics.py`;
- WK5-Tests in `Source/MilSimTests/Private/MilWorldMapTests.cpp` oder eigener Testdatei.

Voraussichtlich erweitert:

- `FMilWorldMapSession` und sein Format-/Migrationspfad;
- `AdvanceHours`, Infrastrukturzustand, strategische Marschprüfung und strenge Validierung;
- `SMilWorldMap`/`SMilWorldMapView` für linken Logistikbereich und rechte Overlays;
- Architektur, Status, Roadmap, Binärprotokoll und Sichttestdokumente.

## 20. Risiken und Gegenmaßnahmen

| Risiko | Gegenmaßnahme |
|---|---|
| strategische und taktische Bestände laufen auseinander | strategischer Bestand ist Autorität; reserviertes Manifest und spätere Rückbuchung statt Kopie |
| Fließkomma erzeugt oder vernichtet Mengen | ganzzahlige kleinste Einheiten und Bilanzvalidator |
| mehrere Aufträge verwenden denselben Bestand | atomare Bestands- und Kapazitätsreservierung vor Transporterzeugung |
| Route ignoriert Politik oder Kontrolle | jede Kante prüft aktuellen Controller und WK4-Zugang zum geplanten Zeitfenster |
| zerstörte Infrastruktur setzt Transporte zurück | Warten/Umleitung ab letztem erreichten Knoten, Fortschritt bleibt erhalten |
| KI erhält unsichtbare Vorteile | gleiche Befehlsgrenzen, persistierte Faktoren und expliziter Ablehnungsgrund |
| unklare reale Militärdaten wirken wie Tatsachen | Pilotwerte fiktiv; Referenzdatum und Qualitätsstatus an jedem Seed |
| Logistik wird zur vollständigen Wirtschaftssimulation | nur ausgewählte Rezepte und Kapazitäten; kein Geld, Markt oder zivile Nachfrage |
| tausende Transporte erzeugen Tickkosten | stündlich gebündelte Arrays, stabile Indizes, keine Actors und kein Tick je Objekt |
| linke Arbeitsfläche wird unübersichtlich | einklappbare Politik-/Militär-/Logistikbereiche; Overlays bleiben rechts |

## 21. Verbindliche Entscheidungen für die Umsetzung

1. Die Phase heißt **WK5** und umfasst **WK5-M1 bis WK5-M8**.
2. Mengen werden als ganzzahlige kleinste Einheiten gespeichert; unbekannt bleibt ein eigener Datenstatus.
3. Transportkapazität wird getrennt von Ressourcenbeständen modelliert und stündlich reserviert.
4. Der regionale Pilotdatensatz verwendet ausschließlich klar gekennzeichnete fiktive Bestände und Profile.
5. Strategische Logistik referenziert taktische `MilSim.Supply.*`-Tags, lädt aber keine taktischen Assets.
6. Treibstoff wirkt bereits auf strategische Bewegung; andere Mängel verändern in WK5 noch keine Kampfstärke.
7. Politischer Zugang wird aus WK4 wiederverwendet; Krieg oder Bündnis allein ersetzt keinen Zugangsvertrag.
8. Automatische Frontinterdiktion und Gefechtsabrechnung bleiben WK6 vorbehalten.
9. Politik, Militär und Logistik stehen links senkrecht; sämtliche Overlays stehen rechts senkrecht.
10. Nach dem Konzept beginnt die Umsetzung mit WK5-M1 „Logistikvertrag und Migration“.

## 22. Umsetzungsstand

### 22.1 WK5-M1 – Logistikvertrag und Migration

`FMilStrategicLogisticsPackage` ist der vierte statische Weltkartenvertrag und bindet sich an Karte und
Streitkräftepaket. Acht Ressourcen verwenden stabile IDs und ganzzahlige kleinste Einheiten; drei fiktive
Ebenenprofile, zwei Zentrallager-Seeds und 50 Formationsseeds bilden den reproduzierbaren Pilotdatensatz. Die
optionale taktische Tag-ID referenziert vorhandene `MilSim.Supply.*`-Definitionen, ohne Assets zu laden oder
`MilSimWorldMap` von `MilSimGame` abhängig zu machen.

Sessionformat 9 persistiert nur ID und Revision des Logistikpakets. Die Format-8-Migration bindet das konkrete
Paket, erzeugt aber noch keine dynamischen Bestände. Der neue Vier-Paket-Ladepfad validiert Karte,
Streitkräfte, Politik und Logistik transaktional. Ressourcendefinitionen, Profile und Seeds erscheinen nicht im
Session-JSON. Build, 1/1 WK5-Test und 41/41 Weltkartentests sind grün. Keine Binärassets wurden geändert. Als
Nächstes folgt WK5-M2 „Bestände, Reservierungen und Bilanz“.

### 22.2 WK5-M2 – Bestände, Reservierungen und Bilanz

Die Session materialisiert die zwei fiktiven Lagerseeds und alle 50 Formationsinventare als dynamische Zustände.
Gesamtmenge und reservierte Menge bleiben getrennt; verfügbar ist ausschließlich die nicht reservierte Differenz.
Geprüfte Befehle reservieren, geben frei, übertragen oder korrigieren Mengen nur für den tatsächlich als Human
oder KI gesteuerten Eigentümer. Ein Transfer prüft freien Quellbestand und Zielkapazität vor der atomaren
Belastung/Gutschrift.

Jede Änderung erzeugt eine append-only `FMilStrategicResourceTransaction`. Transfers besitzen zwei über eine
stabile Transfer-ID verbundene Gegenbuchungen. Der Validator rekonstruiert jedes Inventar aus dem statischen Seed
und der lückenlosen Revisionsfolge; negative Mengen, Überreservierung, doppelte IDs, fehlende Gegenkonten und
manipulierte Endzustände werden abgelehnt. Format-8-Migrationen materialisieren ausschließlich die ausdrücklich
fiktiven Paket-Seeds und keine erfundenen zusätzlichen Werte. Build, 2/2 WK5-Tests und 42/42 Weltkartentests sind
grün. Keine Binärassets wurden geändert. Als Nächstes folgt WK5-M3 „Bedarf, Verbrauch und Versorgungswirkung“.

### 22.3 WK5-M3 – Bedarf, Verbrauch und Versorgungswirkung

Jedes Formationsinventar leitet aus seinem statischen Logistikprofil einen dynamischen Versorgungsstatus ab:
Gesamtstufe, logistische Bereitschaft, Reichweite in Stunden und einzelne Bedarfe bis zur Sollmenge. Reservierte
Mengen gelten nicht als frei verfügbar. Die abgeleiteten Bedarfe bleiben im Spielstand nachvollziehbar, werden
nach jeder Bestandsänderung neu aufgebaut und vom strengen Validator gegen Profil und Inventar geprüft.

Der Logistik-Zeitfortschritt verarbeitet höchstens einstündige Schritte und bucht Ruhe-, Reserve- oder
Marschverbrauch als append-only Transaktion. Vor einem strategischen Marsch werden die profilabhängigen
Stunden- und Streckenanteile des Treibstoffs für die gesamte gefundene Route atomar reserviert. Reicht der freie
Bestand nicht, entsteht kein Auftrag. Während des Marsches wird aus der Reservierung verbraucht; bei Ankunft oder
Blockade wird der ungenutzte Rest freigegeben. Andere Ressourcenmängel sind in WK5-M3 sichtbar, verändern aber
noch keine Gefechtsbereitschaft.

Die linke Verbandsauswahl zeigt Versorgungsstufe und logistische Bereitschaft; der vorhandene `+6 h`-Ablauf nutzt
den logistikfähigen Zeitfortschritt. Beim Laden werden diese reinen Ableitungen aus den autoritativen Inventaren
neu berechnet, sodass bestehende Format-9-Spielstände aus M1/M2 kompatibel bleiben. Build, 3/3 WK5-Tests,
43/43 Weltkartentests und 323/323 reguläre `MilSim.`-Tests sind grün. Keine Binärassets wurden geändert. Als
Nächstes folgt WK5-M4 „Routen und Transportkapazität“.

### 22.4 WK5-M4 – Routen und Transportkapazität

Vier fiktive Kapazitätsprofile übersetzen die vorhandene Kantenkapazität je Verkehrsart in Masse und Volumen;
acht akteursgebundene Transportpools begrenzen denselben Zeitraum zusätzlich. Die Session reserviert beide
Kapazitäten in exakt einstündigen Fenstern. Eine Freigabe beendet Reservierungen revisioniert, statt Historie zu
löschen. Format 10 migriert bestehende Format-9-Spielstände, aktualisiert die Paketbindung und materialisiert
ausschließlich die neuen ausdrücklich fiktiven Pool-Seeds.

Die Logistikroute filtert den bestehenden Verkehrsgraphen nach Infrastrukturzustand, WK4-Transitrecht,
Verkehrsart und Spurweite. Moduswechsel benötigen einen geeigneten Knoten und bleiben durch `MaximumTransfers`
begrenzt. Legs tragen Pool, Start, Ende und ETA. Konkurrierende Anforderungen werden stabil nach Priorität,
Anforderungszeit und ID sortiert; Masse und Volumen dürfen weder Kante noch Pool überbuchen. Der strenge
Validator prüft Seeds, Fenster, Revisionen, Referenzen und aggregierte Kapazität.

Build, 4/4 WK5-Tests und 44/44 Weltkartentests sind grün. Keine Binärassets wurden geändert. Als Nächstes folgt
WK5-M5 „Transporte und Störungen“.

### 22.5 WK5-M5 – Transporte und Störungen

Persistente Versorgungsaufträge binden Akteur, Quelle, Ziel, Priorität und Ressourcen an einen aggregierten
Transport. Vor Abfahrt bleiben Ladung und Streckenkapazität reserviert; bei Abfahrt wird der Bestand atomar in
ein eigenes Transportinventar übertragen. Jede Lieferung, jeder Verlust und jeder Abbruch bleibt dadurch in der
append-only Buchungshistorie von Quelle über Transport bis Ziel rekonstruierbar.

Transporte durchlaufen reserviert, unterwegs, wartend, unterbrochen, geliefert oder abgebrochen. Aktive
Störungen können Kapazität reduzieren, eine Route sperren oder einen ausdrücklich gebuchten Ladungsverlust
auslösen. Eine Umleitung gibt die alte Kapazität frei und reserviert die neue Route atomar. Ist keine Route
verfügbar, bleibt der Transport mit unveränderter Ladung und Zeitposition unterbrochen; nach Freigabe wird er
fortgesetzt. Format 11 migriert Format-10-Spielstände ohne rückwirkend Aufträge, Transporte oder Störungen zu
erfinden.

Build, 5/5 WK5-Tests, 45/45 Weltkartentests und 325/325 reguläre `MilSim.`-Tests sind grün. Keine Binärassets
wurden geändert. Als Nächstes folgt WK5-M6 „Depots, Produktion und Reparatur“.

### 22.6 WK5-M6 – Depots, Produktion und Reparatur

Das statische Logistikpaket enthält zwei ausdrücklich fiktive zentrale Standorte mit Depot-, Umschlag-,
Produktions-, Sanitäts- und Reparaturfähigkeit sowie zwei begrenzte Produktionsrezepte. Rezepte definieren
Eingänge, Ausgänge, Zyklusdauer, Chargengrenze und benötigte Standortfähigkeiten. Diese Definitionen bleiben im
Paket; der Spielstand persistiert nur Produktionsaufträge und ihren Fortschritt.

Ein Produktionszyklus reserviert seine Eingänge vor Arbeitsbeginn. Erst nach Ablauf des festen Zeitfensters
werden sie als Verbrauch gebucht und die Ausgänge über einen eigenen `Production`-Transaktionstyp erzeugt.
Fehlendes Material, ein nicht kontrollierter beziehungsweise funktionsunfähiger Standort, belegte Arbeitsplätze
oder volle Lagerkapazität pausieren den Auftrag nachvollziehbar. Reparaturaufgaben verbrauchen je gebuchter
Arbeitsstunde Bau- und Ersatzteilmaterial und erhöhen `RemainingCapacityFactor` ausschließlich über den
vorhandenen geprüften Infrastrukturbefehl. Ohne Material bleibt sowohl Fortschritt als auch Kapazität unverändert.

Sessionformat 12 migriert Format 11 ohne rückwirkend Produktions- oder Reparaturaufträge zu erfinden; bestehende
M5-Transporte bleiben erhalten. Build, 6/6 WK5-Tests, 46/46 Weltkartentests und 326/326 reguläre `MilSim.`-Tests
sind grün. Keine Binärassets wurden geändert. Als Nächstes folgt WK5-M7 „Logistikoberfläche und
deterministischer Planer“.

### 22.7 WK5-M7 – Logistikoberfläche und deterministischer Planer

Die linke Arbeitsfläche ordnet Politik, Militär und Logistik senkrecht in einem Scrollbereich an. Die
Logistikauswahl zeigt Bestände, Bedarfe, Aufträge und die letzte Buchung; ein eigener Knopf stößt die fällige
Logistikplanung an. Rechts stehen zusätzlich Versorgung, Logistikrouten, Kapazität, Standorte und Störungen als
unabhängige Overlays. Diese Ansichten leiten ihren Zustand ausschließlich aus Session und statischem Paket ab und
verändern die Simulation nicht.

`PlanLogisticsAIDecision` bewertet Liefer-, Produktions- und Reparaturkandidaten in stabiler Reihenfolge. Die
Entscheidung persistiert Wertungsfaktoren, Begründung, Ablehnungsgrund und Revision. `RunLogisticsAI` plant für
fällige KI-Akteure im festen Sechs-Stunden-Rhythmus und führt ausschließlich die vorhandenen geprüften
`CreateSupplyOrder`-, `CreateProductionOrder`- und `CreateRestorationTask`-Befehle aus; menschlich gesteuerte
Akteure werden abgelehnt. Sessionformat 13 migriert Format 12 ohne rückwirkende Entscheidungen und setzt nur
den nächsten Planzeitpunkt.

Build, 7/7 WK5-Tests, 47/47 Weltkartentests und 327/327 reguläre `MilSim.`-Tests sind grün. Keine Binärassets
wurden geändert. Als Nächstes folgt WK5-M8 „Regionaler Logistik-Slice“.

### 22.8 WK5-M8 – Regionaler Logistik-Slice

`InitializeRegionalLogisticsSlice` komponiert die vier statischen Pakete über die vorhandenen autorisierten
Befehlsgrenzen zu einer reproduzierbaren fiktiven Übungslage: zwölf Akteure, 50 Formationen, zwei Zentrallager,
ein kapazitätsreservierter Versorgungstransport, Regionalproduktion, materialgebundene Infrastrukturreparatur
und eine zeitlich begrenzte Störung. Die Weltkartenoberfläche startet direkt mit diesem Zustand. Produktion,
Reparatur, Transport, KI-Planung und `+6 h` verwenden weiterhin denselben Sessionzustand.

Sessionformat 14 ergänzt bei alten Format-13-Sessions den kontrollierenden Staat realer Verkehrsverbindungen
aus dem Startknoten, damit die politische Zugangsprüfung auch auf dem realen Paketgraphen wirksam ist. Die
append-only Ressourcenhistorie bleibt verlustfrei und rückwärtskompatibel, wird im JSON jedoch als kompakte,
versionierte Zeilenfolge gespeichert. Der Transportfortschritt baut je Stunde stabile Indizes für Aufträge auf;
der Planer beendet die Routenbewertung nach dem höchsten ausführbaren, bereits stabil priorisierten Bedarf.

Gemessen im finalen Development-Editor-Build: vier Pakete `122,174 ms`, regionale Route `1,2416 ms`, Planung
für 50 Formationen `0,9237 ms`, UI-/Overlayableitung `0,0001 ms`, 500 Formationen/1.000 Lager/5.000 Transporte
`13,523 ms` und der strenge Roundtrip mit 10.000 Buchungen `699,670 ms` bei `10,18 MB` JSON. Alle Budgets sind
eingehalten. Build, 8/8 WK5-Tests, 48/48 Weltkartentests und 328/328 reguläre `MilSim.`-Tests sind grün.
Sichttest: `docs/WK5_M8_SIGHT_TEST.md`. Keine Binärassets wurden geändert. WK5 / Version 0.5.4 ist abgeschlossen.
