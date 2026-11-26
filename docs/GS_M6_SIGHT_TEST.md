# GS-M6 – manueller End-to-End-Sichttest

Ziel: Ein Spielerpaket aus der Weltkarte startet ein taktisches Gefecht und wird nach der Rückkehr genau einmal
in denselben strategischen Zustand übernommen.

## Vorbereitung

1. Editor schließen, `MilSimEditor` bauen und anschließend `L_MainMenu` öffnen.
2. Play starten und im Startbildschirm **Weltkarte** wählen.
3. Keine `.uasset`- oder `.umap`-Datei speichern. Der Test erzeugt nur Laufzeitdateien unter `Saved/`.

## Ablauf

1. Unter **Operationen** gegebenenfalls einen Auftrag erzeugen und **Kontakte prüfen** ausführen.
2. **Gefecht: Spieler**, danach **Battle-Paket erstellen** wählen.
3. **Taktisches Gefecht starten** wählen. Erwartung: Der taktische Level wird geladen; die Kräfte stammen aus
   dem Paket und die Weltkarten-Session wurde unter `Saved/WorldMap/GS_ActiveBattleSession.json` gesichert.
4. Das Gefecht beenden oder über die Rückkehr abbrechen. Erwartung: Die Oberfläche springt direkt zurück auf
   die Weltkarte und meldet `GS-M6: Gefecht ... genau einmal angewendet`.
5. Im Operationsfenster prüfen: Gefecht abgeschlossen, Battle-Paket inaktiv, ein Rücklauf vorhanden; Verluste,
   Verbrauch, Moral/Erfahrung, Position und Front folgen dem Gefechtsergebnis.
6. **Prüfen** und **Speichern** wählen. Erwartung: Session gültig, keine zweite Anwendung.

## Fehlerfälle

- Fehlt der gespeicherte strategische Snapshot oder passt Hash/ID/Revision nicht, muss die Oberfläche den
  Rücklauf ablehnen. Das Rückkehrpaket bleibt unquittiert und der Weltkartenzustand unverändert.
- Ein erneuter Aufruf mit derselben Vorgangs-ID darf weder einen zweiten Bericht noch einen zweiten Rücklauf
  erzeugen.

## Binärassets

GS-M6 verändert keine Binärassets. Falls der Editor dennoch ein Asset als geändert markiert, nicht speichern
und den Pfad vor einem Merge in `docs/BINARY_CHANGES.md` protokollieren.
