# WK4-M6 Sichttest – Krieg, Waffenstillstand und Frieden

Stand: 2026-11-04. Automation prüft den vollständigen Automaten, Vertragsblockaden, Ereignisverknüpfung,
Persistenz und die fehlende taktische Wirkung; dieser Test prüft die sichtbare Ausgangslage.

1. `L_MainMenu` starten, `Weltkarte` öffnen und `WK4-M6` in der Statuszeile prüfen.
2. Links muss Übungsseite Blau gegenüber `PL` die ausdrücklich fiktive formale Lage `Krieg / Feindselig` mit
   Revision 3 zeigen. Das offene Waffenstillstandsangebot an Polen bleibt als Angebot, nicht als Vertrag sichtbar.
3. Rechts `Beziehungen` einschalten. Polen muss die deutliche Kriegsfarbe erhalten; `Fronten` bleibt ein eigener
   Schalter und darf durch den politischen Zustand keine neue Linie erhalten.
4. Im Ereignisbereich müssen Kriegserklärung beziehungsweise anschließend erstelltes Waffenstillstandsangebot als
   politische Ereignisse erscheinen.
5. Vor und nach `+6 h` Anzahl und Verlauf der sichtbaren Fronten vergleichen. Der politische Kriegszustand darf
   kein Gefecht, keine Formation und keine neue Front erzeugen.
6. Overlay-Schalter mehrfach bedienen. Beziehungsrevision, Angebot und Weltzeit dürfen dadurch nicht mutieren.

Bestanden ist der Sichttest, wenn politische Kriegs-/Verhandlungsinformation sichtbar ist, aber klar von
tatsächlicher Kontrolle, Fronten und taktischer Gefechtsauslösung getrennt bleibt.
