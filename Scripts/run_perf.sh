#!/bin/sh
# Hilfsskript (Entwicklung): Lasttests headless ausfuehren, letzte Zeilen von Saved/Benchmarks/summary.csv zeigen.
# Aufruf: sh Scripts/run_perf.sh "MilSimPerf.Stress.Fight_5000" [Zeilen]
FILTER="$1"
LINES="${2:-1}"
"/d/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "D:\\MilSimClaude\\MilSim.uproject" -ExecCmds="Automation RunTests $FILTER" \
  -TestExit="Automation Test Queue Empty" -unattended -nopause -nosplash -NullRHI -log \
  -ReportExportPath="D:\\MilSimClaude\\Saved\\TestReportsPerf" > /dev/null 2>&1
# Spalten: Szenario, Soldaten, Mittel, p95, p99, Max, Befehle max, Folgen, Abstand, Kampf, NavRaycasts, LOS, verschoben, KB, Schuesse, Treffer
tail -n "$LINES" "D:/MilSimClaude/Saved/Benchmarks/summary.csv" | cut -d';' -f2,3,5-19
