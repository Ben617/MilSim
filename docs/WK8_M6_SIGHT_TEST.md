# WK8-M6 Sichttest – Ereignisse, Verstärkungen und Mobilisierung

## Kurzbeschreibung

Terminierte Szenarioereignisse mobilisieren Reserven, aktivieren Verstärkungen und erteilen einmalige
Produktionsaufträge. Jede Definition darf genau einmal angewendet werden.

## Prüfung

1. Regionales Freies Spiel am 01.01.2022 um 06:00 starten.
2. Einmal `+6 h`: Beide Reservebataillone müssen den Zustand `Mobilizing` besitzen.
3. Erneut `+6 h`: Je ein Produktionsereignis für Blau und Rot muss angewendet sein.
4. Zweimal weiter bis 02.01.2022 06:00: Beide Reservebataillone müssen `Active` sein.
5. Speichern und laden. Alle sechs Ereignisanwendungen, Verbandszustände und Produktionsaufträge bleiben erhalten.
6. Ohne Zeitfortschritt erneut prüfen: Keine Ereignis-ID und kein Produktionsauftrag darf doppelt erscheinen.

## Erwartung

- Reihenfolge ist Termin und stabile ID; Wiederholung ist idempotent.
- Die Karte erhält keine veränderten Verwaltungsgrenzen.
- Binärassets sind nicht Bestandteil dieses Meilensteins.
