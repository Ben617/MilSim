#!/bin/sh
# Hilfsskript (Entwicklung, GR-M4): Grafik-Lastfall MIT Rendering ausfuehren (kein -NullRHI) und die letzten
# Zeilen von Saved/Benchmarks/graphics2.csv zeigen. Das Bild wird ausserhalb des Bildschirms gerechnet
# (-RenderOffscreen) in fester Aufloesung, damit die Laeufe vergleichbar sind.
# Aufruf: sh Scripts/run_gfx.sh "MilSimPerf.Graphics.Fight_5000_Wide_Q1" [Zeilen] [Breite] [Hoehe]
#         sh Scripts/run_gfx.sh "MilSimPerf.Graphics." 16        (alle 16 Laeufe)
# Cache im Dateisystem statt Zen-Dienst (2026-11-12: der lokale Zen-Dienst war zeitweise nicht erreichbar,
# vermutlich VPN - so braucht der Lauf keine Netzwerkverbindung)
# Zusaetzliche Kommandozeile fuer Vergleichslaeufe, z. B. GFX_EXTRA="-ini:Game:[/Script/MilSimGame.MilSimSettings]:bUseSoldierFigures=False"
FILTER="$1"
LINES="${2:-1}"
RESX="${3:-1920}"
RESY="${4:-1080}"
"/d/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "D:\\MilSimClaude\\MilSim.uproject" -ExecCmds="Automation RunTests $FILTER" \
  -TestExit="Automation Test Queue Empty" -unattended -nopause -nosplash -RenderOffscreen -ResX=$RESX -ResY=$RESY -log -ddc=InstalledNoZenLocalFallback $GFX_EXTRA \
  -ReportExportPath="D:\\MilSimClaude\\Saved\\TestReportsGfx" > /dev/null 2>&1
# Spalten: Name, Stufe, Aufloesung, Soldaten, Actor, Instanzen, Kamera m, Bilder/s, Bild ms, p95, p99, Spiel, Render, Grafikkarte, Zeichenaufrufe, Dreiecke, RAM MB, Textur MB, Simulation ms, Darstellung ms, HUD ms, Schritt ms
tail -n "$LINES" "D:/MilSimClaude/Saved/Benchmarks/graphics2.csv" | cut -d';' -f2-23
