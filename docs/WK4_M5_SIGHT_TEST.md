# WK4-M5 Sichttest – Ziele, Angebote und Ereignisse

Stand: 2026-11-04. Automation prüft Berechtigungen, Revisionen, Antworten, Fristen, Materialisierung, Validierung
und Persistenz; dieser Test prüft die sichtbare Zuordnung.

1. `L_MainMenu` starten, `Weltkarte` öffnen und `WK4-M5` in der Statuszeile prüfen.
2. Links muss Übungsseite Blau ein priorisiertes Zugangsziel sowie ein offenes Nichtangriffsangebot an Rot zeigen.
3. Der bereits aktive M4-Zugangsvertrag bleibt separat sichtbar; ein offenes Angebot darf nicht als Vertrag
   erscheinen.
4. Im Ereignisbereich muss das zuletzt erzeugte politische Ereignis mit Typ, Revision und Meldung erscheinen.
5. `+6 h` verwenden. Ziel und Vertragsrevision bleiben stabil, das Angebot bleibt vor seiner 72-Stunden-Frist
   offen; Weltzeit und Ereignisanzeige aktualisieren sich nachvollziehbar.
6. Akteur oder Formation wechseln. Ziele und Angebote müssen aus Sicht des neuen Akteurs gefiltert werden.

Bestanden ist der Sichttest, wenn Ziel, Angebot, Vertrag und Ereignis als getrennte, aber stabil referenzierte
Objekte erscheinen und reine Overlaybedienung keinen dieser Zustände verändert.
