# WK8-M7 Sichttest – Freies-Spiel-Oberfläche

## Kurzbeschreibung

Der linke Arbeitsbereich zeigt die vollständige Freies-Spiel-Lage, ohne Simulationszustand im UI zu duplizieren.

## Prüfung

1. Regionales Freies Spiel starten.
2. Oben links Lagezeit, Zeitfortschritt, Schrittrevision und Zustand `laufend` prüfen.
3. Ziele samt Fortschritt und Erklärung prüfen.
4. `NAECHSTES EREIGNIS` muss Termin, Namen und Beschreibung zeigen.
5. `+6 h` drücken: Ereignisverlauf und Schrittrevision müssen aktualisiert werden.
6. Pause schalten: Lage zeigt `pausiert`; `+6 h` darf den Zustand nicht fortschreiben.
7. Speichern und laden: Lage, Ziele und Ereignisse bleiben identisch.
8. Szenario abschließen: Ein Abschlussbericht mit Ausgang, Grund, Schritten, Ereignissen und Berichten erscheint.

## Layout

- Politik, Militär, Operationen und Logistik stehen links senkrecht.
- Die 27 reinen Overlay-Schalter stehen rechts senkrecht.
- Overlay-Schalter verändern keinen Sessionzustand.
