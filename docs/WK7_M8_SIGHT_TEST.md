# WK7-M8 – Manueller Sichttest

Stand: 2026-11-19. Dieser Test bestätigt die Darstellung und Bedienung des abgeschlossenen regionalen
Operations-Slices. Akteure, Front, Aufträge und Gefechte sind ausdrücklich fiktive Testdaten.

## Vorbereitung

1. `L_MainMenu` im Unreal Editor öffnen und Play starten.
2. Im Hauptmenü die Weltkarte öffnen.
3. Prüfen, dass links Politik, Militär, Operationsführung und Logistik senkrecht angeordnet sind und rechts
   eine getrennte senkrechte Overlayleiste steht.

## Ablauf

1. Rechts `Fronten`, `Auftrag` und `Gefechte` nacheinander einschalten. Die freie Front muss durch
   Verwaltungsregionen verlaufen dürfen; es dürfen keine Hex- oder Gebietskacheln erscheinen.
2. Einen Operationsauftrag prüfen: Eine vorhandene Achse beziehungsweise seine Bindung an einen
   Frontabschnitt muss auf der Karte sichtbar sein.
3. Einen offenen Gefechtskandidaten auswählen und nacheinander die drei angebotenen Auflösungsarten prüfen:
   Aggregat, taktische KI und taktischer Spieler. Jede Auswahl muss in der Operationsanzeige den gewählten
   Modus nennen.
4. Für Aggregat oder taktische KI `Paket bilden`, anschließend `Auflösen` und `Bericht anwenden` verwenden.
   Danach müssen Gefecht, Paket, Bericht und Rücklauf als abgeschlossen erscheinen.
5. Für den taktischen Spieler `Paket exportieren` verwenden. Die Statuszeile muss den JSON-Pfad unter
   `Saved/WorldMap/WK7_BattlePackage.json` melden. Einen passenden externen Bericht über
   `Taktikbericht laden` importieren und anschließend anwenden.
6. Vor und nach einem Rücklauf speichern und laden. Ein offenes Spielerpaket sowie abgeschlossene Berichte und
   Anwendungshistorie müssen ohne Hash-, Paket- oder Revisionsfehler erhalten bleiben.
7. Rechts `Aufklärung` aus Sicht einer Seite einschalten. Nur im Battle-Package bestätigte gegnerische
   Formationen dürfen erscheinen; das Umschalten darf keine zusätzlichen unbekannten Kontakte offenlegen.
8. Zwischen Politik-, Militär-, Operations- und Logistikinhalten wechseln. Linkes Dock, Karte und rechte
   Overlayleiste dürfen sich nicht überdecken.

## Abnahme

- Linke Arbeitsfenster und rechte Overlays sind jeweils senkrecht und räumlich getrennt.
- Alle drei Auflösungswege verwenden sichtbar denselben Paket-/Berichtsablauf.
- Aufklärung zeigt keine unbekannten gegnerischen Formationen.
- Freie Front und tatsächliche Kontrolle verändern keine Verwaltungs- oder politischen Grenzen.
- Speichern/Laden meldet keinen Hash-, Paket-, Revisions- oder Importfehler.
- Keine `.uasset`- oder `.umap`-Datei speichern; falls der Editor dennoch ein Binärasset ändert, den genauen
  Zeitpunkt, die Datei und den Grund vor einem Commit in `docs/BINARY_CHANGES.md` ergänzen.
