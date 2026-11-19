# CONCEPT_WORLDMAP7.md – WK7: Fronten und Schlachtauslösung

Stand: 2026-11-19. Status: **WK7-M1 bis WK7-M8 umgesetzt; Kapitel abgeschlossen**. WK7 entspricht Version 0.5.6 der
Langzeitvision und baut auf den abgeschlossenen Weltkartenkapiteln WK bis WK6 auf.

## 1. Ziel

WK7 macht aus politisch erklärten Kriegen, tatsächlicher Kontrolle, positionierten Formationen und ihren
Einheitenwerten einen zusammenhängenden operativen Ablauf: dynamische Frontabschnitte, Aufträge,
Feindberührung, Gefechtsentscheidung, taktisches oder aggregiertes Ergebnis und atomare Rückübertragung in
denselben Weltkartenzustand.

Am Kapitelende kann der fiktive regionale Slice mindestens ein Gefecht von der Weltkarte auslösen, auf drei
Arten auflösen und sein Ergebnis ohne neue Ressourcen oder doppelte Verluste zurückführen. Damit ist die
technische Voraussetzung für Version 0.6.0 – eine begrenzte strategische Sandbox – vorhanden.

## 2. Verbindliche Entscheidungen

1. **Keine Hexfelder und keine Kartenkacheln als Spielzustand.** Administrative Regionen bleiben Bundesländer,
   Provinzen oder vergleichbare reale Verwaltungseinheiten. Die Welt wird nicht in regelmäßige Polygone
   zerlegt.
2. **Fronten sind freie Linien.** Eine Front ist eine georeferenzierte Polylinie mit umkämpfter Breite. Sie darf
   administrative und umstrittene Regionen durchschneiden und ist nicht an deren Grenzen gebunden.
3. **Frontabschnitte sind Teilstücke, keine Flächenkacheln.** Ein Abschnitt referenziert einen Bereich entlang
   einer Frontlinie. Gelände, Orte und Infrastruktur werden räumlich abgefragt, nicht in eine neue Region
   kopiert.
4. **Politische Grenze, Anspruch und Kontrolle bleiben getrennt.** Eine Front verschiebt tatsächliche Kontrolle,
   aber niemals stillschweigend Staats- oder Verwaltungsgrenzen und keine politischen Ansprüche.
5. **Ein Zustand über alle Ebenen.** Das Battle-Package ist ein revisionsgebundener Schnappschuss derselben
   Formationen, Ressourcen und Infrastruktur. Es erzeugt keinen zweiten dauerhaften Bestand.
6. **Alle Auflösungsarten nutzen dieselben Eingaben.** Taktisches Spiel, KI-Auflösung und aggregierte Berechnung
   erhalten dasselbe Gefechtsmanifest und liefern denselben Berichtstyp zurück.
7. **Keine universelle Kampfstärke.** Kräfteverhältnis ist mehrdimensional und berücksichtigt mindestens
   Gelände, Auftrag, Versorgung, Moral, Bereitschaft, Aufklärung, Unterstützung und Rückzugsweg.
8. **Revisionen und Idempotenz.** Frontbefehle, Gefechtsmanifest und Ergebnisbericht besitzen stabile IDs,
   Ausgangsrevisionen und externe Vorgangs-IDs. Ein Bericht kann genau einmal angewendet werden.
9. **Unbekannt bleibt unbekannt.** Fehlende Feindaufklärung wird nicht aus vollständigen Sessiondaten ergänzt.
   Unsicherheit beeinflusst Planung und Anzeige, nicht die tatsächliche Wahrheit des Simulationskerns.
10. **Bestehendes Fensterlayout bleibt verbindlich.** Politik-, Militär- und Operationsfenster stehen links
    senkrecht; Kartenoverlays stehen rechts senkrecht.

## 3. Umfang

### 3.1 Bestandteil von WK7

- dynamische Frontlinien und stabile Frontabschnitte zwischen kriegführenden Seiten;
- tatsächliche Kontrolle unabhängig von Verwaltungsregionen;
- Zuweisung von Bataillonen und größeren Verbänden, Unterstützung und Reserven;
- Aufträge Halten, Verteidigen, Angriff vorbereiten, Angreifen, Verzögern, Aufklären, Reserve,
  Gegenangriff vorbereiten und Rückzug decken;
- Angriffsraum, Achse, Ziel, Zeitpunkt, Schwerpunkt, Verhalten und Abbruchbedingungen;
- Feindberührung, Gefechtskandidaten und eine explizite Gefechtsentscheidung;
- ein serialisierbares, revisionsgebundenes Battle-Package;
- taktisches Spiel, KI-Übergabe oder deterministische aggregierte Auflösung;
- ein gemeinsamer Gefechtsbericht und atomarer Rücklauf von Verlusten, Verbrauch, Zustand, Infrastruktur und
  Kontrollverschiebung;
- Operationsansicht links sowie Front-, Kontrolle-, Auftrag-, Gefechts- und Aufklärungsoverlays rechts;
- ein fiktiver End-to-End-Slice und skalierte Lastfälle.

### 3.2 Nicht Bestandteil von WK7

- flächendeckende Hex-, Quadrat- oder Voronoi-Karten;
- endgültige reale Frontdaten oder eine Aussage zu aktuellen Konflikten;
- Friedensverhandlungen, Besatzungspolitik oder vollständige Kampagnenlogik;
- strategische Mobilisierung, Rekrutierung oder vollständige Kriegswirtschaft;
- vollständige Wetter- und Jahreszeitensimulation;
- mehrere gleichzeitig taktisch laufende Unreal-Level;
- taktische Neuimplementierung vorhandener Kampf-, KI-, Gelände- oder Aufstellungssysteme;
- einzelne Soldaten und Fahrzeuge als dauerhaft bewegte Weltkartenobjekte;
- globale KI für alle möglichen Staaten und Kriegsschauplätze.

Diese Punkte folgen ab Version 0.6.0 oder in späteren Kampagnenphasen.

## 4. Anschluss an vorhandene Systeme

`FMilFrontLine` und `FMilControlArea` aus WK2 werden erweitert, nicht ersetzt. Ihre Geometrie liegt bereits in
der Session, besitzt Revisionen und ist von administrativen Regionen getrennt. Die bisherige fiktive Front ist
Test- und Migrationsgrundlage.

WK3 liefert Akteure, Formationsidentitäten, Hierarchie und Positionen. WK4 liefert Krieg, Waffenstillstand,
Zugangsrechte und politische Ziele. Nur eine aktive, rechtlich zulässige Konfliktbeziehung darf eine operative
Front erzeugen. WK5 liefert reale Versorgungswege, Bestände und Infrastrukturzustände. WK6 liefert Personal,
Systeme, Fähigkeiten und Bereitschaft. Keine dieser Wahrheiten wird in WK7 dupliziert.

Vorhandene taktische Karten, Gliederungen, Aufstellung, Logistik und Kampfmechanik werden über stabile
Template-IDs angebunden. Das Weltkartenmodul muss ohne `UWorld` und ohne Laden taktischer Binärassets testbar
bleiben.

## 5. Räumliches Modell ohne Hexfelder

Eine Frontlinie enthält stabile Seiten-IDs, geordnete Punkte, umkämpfte Breite, Revision und Änderungsgrund.
Ihre Form darf Grenzen von Bundesländern, Provinzen und umstrittenen Gebieten beliebig schneiden.

Ein `FMilStrategicFrontSection` enthält mindestens:

- stabile `SectionId`, `FrontId` und Revision;
- Abstandsbeginn und -ende entlang der Frontlinie statt eines eigenen Gebietspolygons;
- primäre Seite A und B sowie beteiligte Akteure;
- abgeleitete Länge, mittlere Tiefe und Schwerpunktkoordinate;
- Referenzen auf geschnittene Regionen, Orte, Verkehrswege und Infrastruktur;
- Gelände-, Aufklärungs-, Versorgungs- und Intensitätszusammenfassung;
- zugewiesene Formationen, Unterstützung, Reserven, Ziele und aktive Gefechte.

Die grafische Abschnittsfläche ist ein transienter Darstellungsstreifen um die Linie. Sie ist kein
persistentes Kartenraster. Kontrollflächen dürfen als unregelmäßige geographische Ringe gespeichert werden,
bilden aber keine lückenlose Polygonpartition. Überlappung oder Lücke bedeutet umstritten beziehungsweise
unbekannt und wird ausdrücklich dargestellt.

Abschnitte werden bei deutlicher Geometrieänderung geteilt oder zusammengeführt. Eine deterministische
Überlappungszuordnung erhält die alte ID für das größte passende Teilstück; weitere Teile erhalten abgeleitete
IDs und verweisen auf ihren Ursprung. Dadurch bleiben Aufträge und Historie nachvollziehbar.

## 6. Operationspaket und Sessionformat

Ein sechstes statisches `FMilStrategicOperationsPackage` enthält nur Regeln und Kataloge:

- Paketbindung an Karte, Kräfte, Politik, Logistik und Einheitenwerte;
- Abschnitts-, Kontakt- und Eskalationsschwellen;
- datengetriebene Auftragsdefinitionen und zulässige Übergänge;
- Terrain-, Wetter-, Tageszeit- und Gefechtskartenkatalog;
- Profile für aggregierte Auflösung, Unterstützung und Rückzug;
- Quellen, Qualitätsstatus, Aliase und kompatible Revisionen.

Dynamische Fronten, Aufträge, Gefechte und Berichte gehören ausschließlich in die Session. WK7 erhöht das
Sessionformat von 15 auf 16. Die Migration übernimmt bestehende Front- und Kontrollgeometrie, erzeugt aber
keine Aufträge oder Gefechte. Das Paket für den fiktiven Slice heißt voraussichtlich
`WK7_CentralEuropeOperations.json` und bleibt textbasiert.

## 7. Frontbildung und Aktualisierung

Der strategische Stundenschritt verarbeitet Fronten nach Politik, Bewegung und Logistik, aber vor neuer
Gefechtsauflösung:

1. aktive Kriegsbeziehungen und zulässige Konfliktseiten bestimmen;
2. gegnerische Formationen, tatsächliche Kontrollflächen und nicht passierbare Räume räumlich indizieren;
3. Kontaktkorridore entlang vorhandener oder neu abgeleiteter Linien bestimmen;
4. Linie an Geländewechseln, Infrastrukturknoten, Auftragsgrenzen und großer Einsatzdichte in Abschnitte teilen;
5. Abschnittsinformationen aus WK3 bis WK6 ableiten;
6. bestehende IDs über räumliche Überlappung zuordnen und Revisionen nur bei tatsächlicher Änderung erhöhen;
7. Ereignisse für Teilung, Vereinigung, Lücke, Durchbruch und Stabilisierung protokollieren.

Zur Berechnung darf ein temporärer räumlicher Index oder ein Abtastraster verwendet werden. Es ist lediglich
ein Algorithmusdetail und wird weder gespeichert noch als sichtbare Spielkachel behandelt.

## 8. Zuweisungen und Operationsaufträge

Ein `FMilStrategicFrontAssignment` verbindet Formation und Abschnitt mit Rolle, Anteil der verfügbaren Kräfte,
Bereitstellungszeit, erwarteter Dauer und Ausgangsrevision. Eine Formation kann nicht gleichzeitig dieselben
Kräfte mehreren Abschnitten vollständig versprechen. Organische Unterverbände und Unterstützung werden über
explizite Anteile oder IDs reserviert.

Ein `FMilStrategicOperationOrder` enthält Auftragstyp, Ausgangsraum, Frontabschnitt, Achse oder Richtung,
Zielkoordinate beziehungsweise Zielobjekt, frühesten Beginn, Schwerpunkt, Reserve, Unterstützung,
Einsatzregeln, Abbruchbedingungen und Rückzugsweg. Er durchläuft `Draft`, `Issued`, `Preparing`, `Active`,
`Suspended`, `Completed` oder `Cancelled` und ist autorisiert, revisioniert und historisiert.

Die KI nutzt dieselbe Befehlsgrenze wie der Spieler. Sie darf unvollständige Aufklärung bewerten, aber keine
verborgenen Gegnerdaten lesen. Ein erklärbarer Bewertungsbericht nennt die verwendeten bekannten Faktoren.

## 9. Kontakt und Gefechtsauslösung

Ein Gefechtskandidat entsteht nur, wenn gegnerische, einsatzfähige Kräfte räumlich und zeitlich Kontakt haben
oder ein aktiver Auftrag ein verteidigtes Ziel erreicht. Die Prüfung berücksichtigt Frontseite, Bewegung,
Aufklärung, Reichweite, Auftrag, Unterstützung und Abbruchbedingungen.

`FMilStrategicEngagement` besitzt stabile ID, beteiligte Seiten, Abschnitt, geografischen Gefechtsraum,
Zeitfenster, Initiator, Ziel, Status und Ausgangsrevisionen. Mehrere Kontakte werden nur vereinigt, wenn Raum,
Zeit, Auftrag und beteiligte Hierarchie dies rechtfertigen. Dadurch wird weder jeder Schuss zu einer Schlacht
noch ein ganzer regionaler Krieg zu einem einzigen Gefecht.

Für einen menschlich kontrollierten Akteur pausiert die Entscheidung an einer sicheren Grenze und bietet:

- **Taktisch spielen:** Battle-Package materialisieren und ein geeignetes Gefechtslevel laden;
- **KI überlassen:** dieselbe taktische Ausgangslage ohne Spielerentscheidung ausführen;
- **Aggregiert berechnen:** deterministischen strategischen Resolver verwenden.

KI-Akteure wählen anhand datengetriebener Richtlinien. Ein Gefecht besitzt genau einen aktiven
Auflösungsmodus; Wiederholung oder parallele Auflösung wird abgewiesen.

## 10. Battle-Package

`FMilStrategicBattlePackage` ist ein unveränderlicher, serialisierbarer Schnappschuss mit:

- Paket-ID, Gefechts-ID, Erzeugungszeit, Zufallsstartwert und allen Quellrevisionen;
- beteiligten Formationen samt vollständiger Untergliederung und stabilen Herkunfts-IDs;
- tatsächlichem Personal, Systemen, Schäden, Munition, Treibstoff und Versorgung;
- Moral, Erfahrung, Bereitschaft und erklärbaren Fähigkeiten;
- Auftrag, Achsen, Ziele, Aufstellungsräume, Reserve, Unterstützung und Rückzugswege;
- bekanntem Feindbild getrennt vom vollständigen autoritativen Zustand;
- Gelände-, Infrastruktur-, Wetter-, Tageszeit- und Kartenreferenzen;
- Ressourcenreservierungen und Obergrenzen für zulässigen Verbrauch.

Materialisierung validiert alle Referenzen und reserviert den betroffenen Weltkartenzustand. Sie erzeugt keine
Soldaten, Fahrzeuge oder Vorräte über den aktuellen Bestand hinaus. Eine fehlende taktische Template-Zuordnung
ist ein sichtbarer Datenfehler. Ein JSON-Roundtrip muss vor dem Levelwechsel erfolgreich sein.

## 11. Auflösung und gemeinsamer Gefechtsbericht

Der aggregierte Resolver arbeitet phasenweise – Aufklärung, Annäherung, Feuer, Manöver, Durchhalten und
Rückzug – und verwendet Fähigkeitsdimensionen statt eines einzelnen Summenwerts. Zufall ist ausschließlich über
den gespeicherten Startwert reproduzierbar. Jede Wirkung wird mit Eingabefaktoren erklärt und gegen mögliche
Bestände begrenzt.

Taktisches Spiel und KI-Lauf liefern denselben `FMilStrategicBattleReport` wie der Resolver. Der Bericht enthält
mindestens Gefallene, Verwundete, Vermisste, Gefangene, Systemverluste und -schäden, Munitions- und
Treibstoffverbrauch, Moral, Erfahrung, Infrastrukturwirkung, Positionsänderungen, Geländegewinn,
Rückzugsbewegung und Abschlussgrund.

## 12. Atomare Rückübertragung

Der Import prüft Bericht-ID, Battle-Package-Hash, Quellrevisionen, Ressourcenerhaltung und zulässige Grenzen.
Anschließend wird eine Arbeitskopie der Session verändert:

1. Personal und Systeme über die revisionierten WK6-Grenzen aktualisieren;
2. WK5-Bestände und Infrastrukturverbrauch buchen;
3. Formationposition, Auftrag und Bereitschaft fortschreiben;
4. tatsächliche Kontrollgeometrie und Frontlinie aus bestätigtem Geländegewinn verschieben;
5. Historien und Frontrevisionen ergänzen;
6. erst nach vollständiger Validierung die Arbeitskopie committen.

Bei einem Fehler bleibt die Session unverändert. Eine externe Vorgangs-ID verhindert Doppelanwendung. Ein
später Bericht mit veralteter Ausgangsrevision wird nicht stillschweigend gemischt, sondern erfordert eine
explizite Konfliktentscheidung.

## 13. Oberfläche

Links stehen senkrecht Politik, Militär und Operationen. Das Operationsfenster zeigt Abschnittsliste,
Zuweisungen, Auftragseditor, Zeitplan, Kräftevergleich, bekannte Feindlage, Versorgung, Reserven und offene
Gefechtsentscheidungen. Detail und Quellen bleiben im jeweils passenden linken Fenster.

Rechts stehen senkrecht die Overlays `Fronts`, `Control`, `Assignments`, `Orders`, `Engagements`,
`Reconnaissance` und `BattleOutcome`. Overlays sind reine View-Ableitungen. Die Front darf sichtbar durch eine
administrative Region laufen; Verwaltungsgrenzen bleiben als eigene Ebene erkennbar. Auf kleinen Zoomstufen
werden Abschnitte zusammengefasst, ohne IDs oder Zustand zu verändern.

## 14. Determinismus, Autorität und Persistenz

Alle zustandsändernden Aktionen laufen über autorisierte Anforderungen. Befehle enthalten erwartete Revision,
Anforderer, Kontrollmodus, Zeitpunkt und Grund. Sortierungen erfolgen nach stabilen IDs; geometrische
Vergleiche nutzen dokumentierte Toleranzen.

Das Modell bleibt für späteren Multiplayer serverautoritativ: Clientwünsche werden validiert, Battle-Packages
signiert beziehungsweise gehasht und Berichte nur vom zuständigen Resolver akzeptiert. WK7 implementiert noch
keinen Netzwerktransport.

Autosave findet nicht mitten im atomaren Berichtimport statt. Ein Spielstand mit aktivem Gefecht enthält
Gefechtsstatus, Battle-Package oder dessen verifizierte Referenz und die reservierten Ausgangsrevisionen.

## 15. Performancebudgets

Gemessen im Development-Editor mit `NullRHI`:

| Vorgang | Budget |
|---|---:|
| fünf vorhandene Pakete plus Operationspaket laden und validieren | < 1.250 ms |
| 500 Formationen räumlich Frontabschnitten zuordnen | < 75 ms |
| 2.000 Formationen und 250 Frontabschnitte aktualisieren | < 150 ms |
| 100 Gefechtskandidaten erkennen | < 20 ms |
| Battle-Package für zwei Bataillone materialisieren | < 100 ms |
| aggregiertes Bataillonsgefecht auflösen | < 50 ms |
| Gefechtsbericht atomar importieren | < 100 ms |
| Session mit Fronten und 25 Berichten serialisieren und laden | < 1.250 ms, < 25 MB |
| UI-Detail oder Overlay aus vorhandenem Snapshot ableiten | < 4 ms |

Überschreitungen werden profiliert und nicht durch höhere Budgets verdeckt.

## 16. Tests und Abnahme

Mindestens erforderlich sind:

- Vertrags-, Alias-, Paketbindungs- und Format-15→16-Migrationstests;
- Geometrietests für Linien durch Regionen, Teilung, Vereinigung, stabile IDs und umstrittene Lücken;
- Auftrags-, Berechtigungs-, Reservierungs- und Revisionskonflikttests;
- Kontaktfälle mit und ohne Gefechtsauslösung sowie Schutz vor Doppelauflösung;
- bitgleiche Battle-Packages bei gleichem Zustand und Startwert;
- Erhaltungstests: keine zusätzlichen Personen, Systeme, Munition oder Treibstoff;
- identischer Berichtvertrag für taktische, KI- und aggregierte Auflösung;
- atomarer Rücklauf, Rollback und idempotente Wiederholung;
- Save/Load mit offenem Gefecht und strikter Paketbindung;
- die Performancefälle aus §15;
- ein manueller Sichttest für Linien, linke Operationsansicht und rechte Overlays.

## 17. Meilensteine

| Meilenstein | Kurze Beschreibung | Abnahme |
|---|---|---|
| **WK7-M1 Operationsvertrag und Migration – umgesetzt 2026-11-13** | Operationspaket, stabile IDs, Front-/Gefechtstypen und Sessionformat 16 | Format 15 migriert ohne erfundene Aufträge; Paketbindungen und Revisionen sind streng |
| **WK7-M2 Dynamische Fronten und Abschnitte – umgesetzt 2026-11-16** | freie Frontlinien, tatsächliche Kontrolle, Abschnittsbildung sowie Teilung/Vereinigung | Linien schneiden Verwaltungsregionen; IDs bleiben deterministisch; kein Hex- oder Kachelzustand |
| **WK7-M3 Zuweisungen und Operationsaufträge – umgesetzt 2026-11-16** | Verbände, Reserven, Unterstützung, Achsen, Ziele, Zeit und Abbruchbedingungen | autorisierte Befehle verhindern Doppelbelegung und sind vollständig historisiert |
| **WK7-M4 Kontakt und Gefechtskandidaten – umgesetzt 2026-11-17** | Feindberührung, Zusammenfassung zusammengehöriger Kontakte und Modusentscheidung | keine falschen Friedensgefechte, keine Doppelauflösung, erklärbarer Auslöser |
| **WK7-M5 Battle-Package und taktischer Übergang – umgesetzt 2026-11-17** | revisionsgebundener Schnappschuss, Kartenwahl, Ressourcenreservierung und Levelübergabe | JSON-Roundtrip, Bestandsgrenzen und stabile Herkunfts-IDs sind geprüft |
| **WK7-M6 KI- und aggregierte Auflösung – umgesetzt 2026-11-19** | gemeinsamer phasenweiser Resolver für KI-Übergabe und strategische Berechnung | reproduzierbarer Bericht, mehrdimensionale Faktoren, keine universelle Kampfstärke |
| **WK7-M7 Gefechtsbericht und atomarer Rücklauf – umgesetzt 2026-11-19** | Verluste, Verbrauch, Infrastruktur, Position und Kontrollverschiebung zurückführen | Erhaltung, Rollback, Idempotenz und Revisionskonflikte sind vollständig getestet |
| **WK7-M8 Operationsoberfläche und regionaler End-to-End-Slice – umgesetzt 2026-11-19** | linkes Operationsfenster, rechte Overlays und vollständiger fiktiver Bedienfluss | drei Auflösungsarten, Save/Load, Lastfälle, Gesamtsuite und Sichttest sind grün |

Jeder Meilenstein endet mit Build, zielgerichteten Tests, Regression, Dokumentation und lokalem Commit auf
Branch `weltkarte`. Änderungen an `.uasset` oder `.umap` werden vor dem Commit mit Zeitpunkt, Werkzeug, Grund
und Merge-Hinweis in `docs/BINARY_CHANGES.md` protokolliert.

## 18. Risiken und Gegenmaßnahmen

| Risiko | Gegenmaßnahme |
|---|---|
| Frontsystem wird unbemerkt zum Hexspiel | persistente Geometrie ausschließlich als freie Linien und unregelmäßige Kontrollringe; Raster nur transient intern |
| Front springt bei kleinen Änderungen | Toleranzen, Überlappungszuordnung, stabile Abschnitts-IDs und revisionierte Historie |
| taktischer und strategischer Bestand driften auseinander | unveränderliches Battle-Package, Reservierung, Quellrevisionen und atomarer Berichtimport |
| aggregierter Resolver wird zu einer simplen Kampfstärke | phasenweise mehrdimensionale Beiträge und vollständige Faktorenerklärung |
| Spieler erhält geheime Feinddaten | getrenntes bekanntes Feindbild im Manifest; KI und UI lesen nur freigegebene Aufklärung |
| ein Bericht wird doppelt angewendet | externe Vorgangs-ID, Package-Hash und append-only Importhistorie |
| Binärassets verursachen Merge-Konflikte | textbasierte Verträge zuerst; jede unvermeidbare Assetänderung reproduzierbar protokollieren |

## 19. Empfohlener Beginn

WK7 startet mit **WK7-M1 – Operationsvertrag und Migration**. Vor einer ersten taktischen Levelübergabe werden
Front-, Auftrag-, Gefechts-, Battle-Package- und Berichtvertrag vollständig textbasiert festgelegt und per
Roundtrip getestet. So bleibt die spätere Unreal-Integration eine kontrollierte Adapteraufgabe.

## 20. Umsetzungsstand

### 20.1 WK7-M1 – Operationsvertrag und Migration

Umgesetzt am 2026-11-13. `FMilStrategicOperationsPackage` bindet als sechstes statisches Weltkartenpaket Karte,
Streitkräfte, Politik, Logistik und Einheitenwerte über stabile IDs und kompatible Revisionen. Das fiktive
`WK7_CentralEuropeOperations.json` definiert neun Auftragstypen, eine Pilot-Gefechtskarte, drei gemeinsame
Auflösungsverträge sowie Front- und Kontaktschwellen. Die öffentlichen Vertragsstrukturen umfassen bereits
Frontabschnitt, Zuweisung, Operationsauftrag, Gefecht, Battle-Package-Datensatz und Gefechtsbericht-Datensatz;
WK7-M1 erzeugt davon noch keine dynamischen Instanzen.

Sessionformat 16 ergänzt die Operationspaketbindung. Format 15 übernimmt vorhandene freie Frontlinien und
Kontrollflächen, bindet das bereitgestellte Operationspaket und lässt Abschnitte, Zuweisungen, Aufträge,
Gefechte, Battle-Packages und Berichte leer. Build, 1/1 WK7-, 57/57 Weltkarten- und 337/337 MilSim-Tests sind
grün. Keine Binärassets geändert. Als Nächstes folgt WK7-M2 „Dynamische Fronten und Abschnitte“.

### 20.2 WK7-M2 – Dynamische Fronten und Abschnitte

Umgesetzt am 2026-11-16. `RebuildFrontSections` zerlegt jede vorhandene freie `FMilFrontLine` nach den
datengetriebenen Mindest- und Maximallängen des Operationspakets in lückenlose Entfernungsintervalle. Diese
Abschnitte besitzen kein Gebietspolygon und kein Hexfeld; sie referenzieren lediglich geschnittene
Verwaltungsregionen sowie nahe Infrastruktur. Eine Testfront von Bayern nach Sachsen bestätigt, dass die Linie
Verwaltungsgrenzen durchquert, ohne daraus Spielkacheln zu erzeugen.

Räumliche Überlappung erhält bei Verschiebung, Teilung und Vereinigung möglichst die bestehenden stabilen IDs.
`FMilStrategicFrontSectionRevision` protokolliert Erzeugung, Änderung, Split, Merge und Entfernung append-only.
Unveränderte Neuberechnung ist idempotent; ein Fehler an einer späteren Front verändert weder Abschnitte noch
Historie. Die Operationspaketrevision M2 akzeptiert M1-Spielstände und hebt deren Bindung kontrolliert an.
Build, 2/2 WK7-, 58/58 Weltkarten- und 338/338 MilSim-Tests sind grün. Keine Binärassets geändert. Als Nächstes
folgt WK7-M3 „Zuweisungen und Operationsaufträge“.

### 20.3 WK7-M3 – Zuweisungen und Operationsaufträge

Umgesetzt am 2026-11-16. `SetFrontAssignment` und `CancelFrontAssignment` bilden die autorisierte Befehlsgrenze
für Schwerpunkt, Unterstützung, Reserve und Aufklärung. Bereitschafts- und Freigabezeit, gebundener Anteil und
Ausgangsrevision der Formation werden gespeichert. Aktive Anteile eines Verbands dürfen zusammen nie mehr als
100 Prozent ergeben; fremde, inaktive oder nicht zum Frontabschnitt gehörende Verbände werden abgewiesen.

`SetOperationOrder` validiert die neun datengetriebenen Auftragstypen gegen Abschnitt, aktive Zuweisungen,
Achse, Ziel, Ausgangs- und Rückzugsraum, Zeitfenster, Schwerpunkt, Einsatzregeln und Abbruchbedingungen.
`TransitionOperationOrder` erlaubt nur definierte Statusfolgen und verlangt eine Soll-Revision. Zuweisungs- und
Auftragshistorien sind append-only und werden gegen den aktuellen Zustand streng geprüft. Die M3-Paketrevision
bindet die fiktive Front datengetrieben an Übungsseite Blau und Rot; C++ enthält dafür keinen Akteurs-Sonderfall.

Links unter Politik und Militär zeigt das neue Operationsfenster Abschnitte, aktive Zuweisungen und Aufträge.
Eine Bedienprobe weist den gewählten Verband mit 50 Prozent als Schwerpunkt zu und gibt „Front halten“ aus.
Build, 3/3 WK7-, 59/59 Weltkarten- und 339/339 projektweite MilSim-Tests sind ohne Fehlschlag abgeschlossen.
Keine Binärassets geändert. Als Nächstes folgt WK7-M4 „Kontakt und Gefechtskandidaten“.

### 20.4 WK7-M4 – Kontakt und Gefechtskandidaten

Umgesetzt am 2026-11-17. `RebuildEngagementCandidates` erzeugt Gefechtskandidaten ausschließlich zwischen
Formationen von Akteuren mit formaler Kriegsbeziehung. Räumlicher Kontakt entsteht nur innerhalb des aus der
freien Frontlinie abgeleiteten Abschnittskorridors; dieser Abtaststreifen ist transient und erzeugt weder
Hexfelder noch persistente Gebietspolygone. Alternativ kann ein aktiver Angriffsauftrag Kontakt auslösen, wenn
seine Achse den gegnerisch verteidigten Korridor erreicht und keine Zeit-, Bereitschafts- oder
Versorgungs-Abbruchbedingung verletzt ist.

Zusammenhängende Paarungen werden deterministisch zu einem Gefechtskandidaten gebündelt. Abschnitt und
sortierte Verbands-IDs bilden dessen stabile ID; Kontaktverlust setzt ihn auf abgebrochen, erneuter Kontakt
öffnet dieselbe ID wieder. Auslöser, kleinster Abstand, Quellaufträge sowie Abschnitts- und
Beziehungsrevision werden als prüfbare Evidenz gespeichert und append-only historisiert. Unveränderte
Neuberechnung ist idempotent; bereits aufgelöste oder laufende Gefechte werden nicht dupliziert.

Bei menschlicher Beteiligung wartet der Kandidat auf eine autorisierte Entscheidung mit Soll-Revision; reine
KI-Kontakte bleiben automatisch entscheidbar. Das linke Operationsfenster kann Kontakte neu prüfen, zeigt
Status und Begründung und bietet die aggregierte Entscheidung für das erste offene Gefecht an. Build, 4/4
WK7-, 60/60 Weltkarten- und 340/340 projektweite MilSim-Tests sind ohne Fehlschlag abgeschlossen. Keine
Binärassets geändert. Als Nächstes folgt WK7-M5 „Battle-Package und taktischer Übergang“.

### 20.5 WK7-M5 – Battle-Package und taktischer Übergang

Umgesetzt am 2026-11-17. `MaterializeBattlePackage` friert ein bereits entschiedenes Gefecht atomar als
unveränderlichen Datensatz ein. Das Paket bindet Gefechts- und Abschnittsrevision, alle sechs statischen
Paketrevisionen, Auflösungsprofil, Kartenreferenz, Quellaufträge, geographischen Raum sowie die stabilen
Herkunfts- und Struktur-IDs der beteiligten Formationen. Personal, Systeme, Versorgung, Bereitschaft und die
mehrdimensionalen Fähigkeiten werden aus dem gemeinsamen Weltkartenzustand kopiert; sie bilden keinen zweiten
fortschreibbaren Bestand.

Je Seite liegt ein getrenntes, derzeit auf bestätigte Kontaktformationen begrenztes Feindbild vor. Für jede
verfügbare Formationsressource reserviert die Materialisierung den datengetriebenen Anteil von 25 Prozent als
maximale Gefechtsentnahme. Die Reservierung nutzt dieselbe autorisierte WK5-Bestandsgrenze, ist auf einer
Arbeitskopie atomar und wird bei Wiederholung nicht doppelt gebucht. Bereits durch ein aktives Battle-Package
gebundene Formationen können nicht parallel in ein zweites Paket gelangen.

Ein portabel implementierter SHA-256 schützt den kanonischen Paketinhalt. `BuildBattleTransitionRequest`
verlangt vor jeder Übergabe einen erfolgreichen JSON-Roundtrip mit demselben Hash. Taktischer Spieler und
taktische KI erhalten denselben Manifesttyp und die datengetriebene Levelreferenz; die aggregierte Auflösung
erhält dasselbe Manifest ohne Levelwechsel. Das linke Operationsfenster kann das erste entschiedene Gefecht
materialisieren und zeigt Paket, Modus, Verbandszahl und Karte. Build, 5/5 WK7-, 61/61 Weltkarten- und 341/341
projektweite MilSim-Tests sind ohne Fehlschlag abgeschlossen; die Materialisierung benötigt im Test 7,47 ms
bei einem Budget von 100 ms. Keine Binärassets geändert. Als Nächstes folgt WK7-M6 „KI- und aggregierte
Auflösung“.

### 20.6 WK7-M6 – KI- und aggregierte Auflösung

Umgesetzt am 2026-11-19. Das Operationspaket definiert Aufklärung, Annäherung, Feuer, Manöver, Durchhalten und
Rückzug mit jeweils eigenen Fähigkeitsgewichten, Personal- und Systemexposition, Ressourcenanteil,
Zufallsband und Erklärung. Der Resolver bildet keinen globalen Kampfstärkewert. Stattdessen vergleicht er jede
Fähigkeitsdimension innerhalb ihrer Phase und speichert Ausgangswerte, Gewicht, Seitenanteil und den aus dem
M5-Startwert abgeleiteten Zufallsfaktor vollständig im Bericht.

`ResolveBattlePackage` verarbeitet aggregierte und taktische KI-Pakete über denselben Berichtvertrag.
Interaktive Spielerpakete bleiben dem taktischen Level vorbehalten und werden nicht automatisch simuliert.
Personalwirkungen werden als Gefallene, Verwundete, Vermisste und Gefangene, Systemwirkungen als zerstört oder
beschädigt sowie Ressourcenverbrauch je Formation ausgewiesen. Moral, Erfahrung, Verschiebung,
Infrastrukturwirkung, Raumgewinn und Abschlussgrund werden reproduzierbar abgeleitet. Jede Wirkung ist direkt
gegen Personal, einsatzfähige Systeme und die reservierten Ressourcenobergrenzen des unveränderten
Battle-Packages begrenzt.

Der gemeinsame Gefechtsbericht besitzt Paket-Hash, eigenen SHA-256, Modus, Startwert, sechs Phasenergebnisse,
Formationsfolgen, Infrastrukturwirkung, Raumverschiebung und Abschlussgrund. Wiederholte Auflösung liefert
idempotent denselben Bericht; gleicher Zustand und Startwert erzeugen denselben Inhaltshash. JSON-Roundtrip
und Sessionvalidator prüfen Phasenfolge, Dimensionsgewichte, Zufallsband und Erhaltung auch dann, wenn ein
manipulierter Bericht neu gehasht wurde. Das linke Operationsfenster kann ein vorbereitetes Paket auflösen und
zeigt Bericht, Phasenzahl und Raumverschiebung. Build, 6/6 WK7-, 62/62 Weltkarten- und 342/342 projektweite
MilSim-Tests sind ohne Fehlschlag abgeschlossen. Der Resolver benötigt 1,78 ms bei einem Budget von 50 ms.
Keine Binärassets geändert. Als Nächstes folgt WK7-M7 „Gefechtsbericht und atomarer Rücklauf“.

### 20.7 WK7-M7 – Gefechtsbericht und atomarer Rücklauf

Umgesetzt am 2026-11-19. `ApplyBattleReport` ist die einzige Rücklaufgrenze. Sie bindet eine externe stabile
Vorgangs-ID an Bericht, Paket und Berichtshash und prüft vor jeder Wirkung Paket-, Front-, Abschnitts-,
Gefechts-, Formations-, Personal-, System-, Inventar- und Infrastrukturstand. Sämtliche Änderungen werden in
einer Session-Arbeitskopie ausgeführt und erst nach vollständiger strenger Validierung gemeinsam übernommen.
Ein Konflikt oder eine fehlende Reservierung hinterlässt daher kein Teilergebnis.

Gefallene, Vermisste und Gefangene reduzieren den Istbestand, Verwundete wechseln aus einsatzfähig nach
verwundet. Zerstörte Systeme verlassen den Bestand, beschädigte wechseln aus einsatzfähig nach beschädigt.
Verbrauch wird ausschließlich gegen die M5-Reservierung gebucht; der ungenutzte Rest wird freigegeben.
Moral und Erfahrung werden revisioniert, Infrastruktur verliert Kapazität, Formationen und die nächstgelegene
Stützstelle der freien Kontrollfront werden georeferenziert verschoben. Administrative Regionen, politische
Grenzen und Ansprüche bleiben unverändert.

`FMilStrategicBattleReportApplication` ist die append-only Importhistorie. Derselbe Vorgang ist bitgenau
idempotent; eine neue Vorgangs-ID für einen bereits angewendeten Bericht wird abgewiesen. Paket und Bericht
behalten ihren unveränderlichen SHA-256, während `bActive`, `bApplied` und Zeitpunkt ausschließlich den
Laufzeitzyklus abbilden. Build, 7/7 WK7-, 63/63 Weltkarten- und 343/343 projektweite MilSim-Tests sind grün.
Der Rücklauf benötigt im Abnahmetest 10,15 ms. Keine Binärassets geändert. Als Nächstes folgt WK7-M8
„Operationsoberfläche und regionaler End-to-End-Slice“.

### 20.8 WK7-M8 – Operationsoberfläche und regionaler End-to-End-Slice

Umgesetzt am 2026-11-19. Politik, Militär, Operationsführung und Logistik stehen links senkrecht; die rechte
senkrechte Leiste ergänzt die vorhandenen Kartenansichten um Auftrag, Gefecht und Aufklärung. Aufträge zeigen
Achsen beziehungsweise die Bindung an einen Frontabschnitt, Gefechte ihren Mittelpunkt und Zustand. Das
Aufklärungsoverlay zeigt für die gewählte Seite ausschließlich die im aktiven Battle-Package bekannten
gegnerischen Formationen und verrät keine unbekannten Kontakte.

Die Operationsoberfläche bietet getrennte Entscheidungen für aggregierte Auflösung, taktische KI und
taktischen Spieler. Alle drei Wege materialisieren denselben revisions- und hashgebundenen Paketvertrag.
Aggregat und KI werden intern aufgelöst; der Spielerweg exportiert das Paket als JSON, importiert einen
streng validierten externen Bericht und führt ihn anschließend über dieselbe atomare M7-Grenze zurück. Offene
Spielerpakete sowie abgeschlossene Berichte und Anwendungshistorien überstehen Save/Load.

Der regionale Abnahmetest durchläuft alle drei Wege vollständig und prüft außerdem einen streng gültigen
Speicherstand mit 25 Berichten. Im finalen Gesamtlauf laden alle sechs Pakete in 82,13 ms; der
25-Berichte-Roundtrip benötigt 179,89 ms bei 0,999 MB, die mittlere Overlay-Ableitung 1,029 ms. Damit bleiben
alle M8-Budgets eingehalten. Build, 8/8 WK7-, 64/64 Weltkarten- und 344/344 projektweite MilSim-Tests sind
grün. Der manuelle Sichttest steht in `docs/WK7_M8_SIGHT_TEST.md`. Keine Binärassets geändert. WK7 / Version
0.5.6 ist abgeschlossen; als Nächstes folgt die Konzeption von WK8.
