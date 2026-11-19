# WK4-M7 Sichttest – Deterministische politische KI

Stand: 2026-11-04. Automation prüft identische Planung, Faktoren, Schwellen, Staffelung, Befehlsausführung,
Persistenz und fehlende Kampfwirkung; dieser Test prüft die sichtbare Erklärung.

1. `L_MainMenu` starten, `Weltkarte` öffnen und `WK4-M7` in der Statuszeile prüfen.
2. Bei Übungsseite Blau muss der von Rot angenommene fiktive Nichtangriffspakt als aktiver Vertrag erscheinen.
3. Im Politikbereich muss die zugehörige KI-Entscheidung mit Akteur, Typ, Bewertungswert und `ausgeführt` sichtbar
   sein. Beim Wechsel zu Rot bleibt dieselbe Entscheidung aus dessen Perspektive erhalten.
4. `KI planen` im Militärbereich darf weiterhin nur den technischen Formationscontroller ausführen; politische
   KI und militärische Zielverlegung müssen getrennte Ereignisse bleiben.
5. Overlays und `+6 h` bedienen. Vor dem nächsten gestaffelten Planungszeitpunkt darf keine doppelte politische
   Entscheidung entstehen.
6. Fronten und Formationen vor/nach der Anzeige vergleichen: die politische KI darf keine Kampfhandlung erzeugen.

Bestanden ist der Sichttest, wenn die KI-Entscheidung erklärbar und reproduzierbar sichtbar ist, ohne ihre
politische Wirkung mit militärischer Bewegung oder Gefecht zu vermischen.
