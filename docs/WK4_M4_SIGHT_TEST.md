# WK4-M4 Sichttest – Verträge und Zugangsrechte

Stand: 2026-11-04. Automation prüft Aktivierung, Kündigung, Duplikate, Steuerungsrechte, Kontrollwechsel,
Verkehrsarten und Save/Load; dieser Test prüft die sichtbare Ableitung.

1. `L_MainMenu` starten, `Weltkarte` öffnen und `WK4-M4` in der Statuszeile prüfen.
2. Links muss für Übungsseite Blau der fiktive militärische Zugangsvertrag mit Deutschland als `aktiv · r1`
   erscheinen.
3. Rechts `Zugang` einschalten. Deutschland erhält eine grüne Vertragskontur; vorhandene Verwaltungsgrenzen,
   Ansprüche, Kontrolle und Fronten bleiben eigene Ebenen.
4. `Bündnisse` ein-/ausschalten. Ohne sichtbares Bündnis darf dieser Schalter keine Beziehung oder Session ändern.
5. Akteur oder Formation wechseln. Vertragstext und Overlay müssen aus der neuen Akteursperspektive aktualisiert
   werden.
6. Beide Overlays mehrfach schalten. Vertragsrevision, Weltzeit und Grenzgeometrie dürfen sich nicht ändern.

Bestanden ist der Sichttest, wenn Verträge links und ihre reinen Kartenableitungen rechts übereinstimmen und
keine Hexfelder oder politischen Ersatzpolygone entstehen.
