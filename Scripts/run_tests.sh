#!/bin/sh
# Hilfsskript (Entwicklung): Automation-Tests headless ausfuehren und Ergebnis zusammenfassen.
# Aufruf: sh Scripts/run_tests.sh "MilSim.Game.Integration.Morale+MilSim.Core."
# Cache im Dateisystem statt Zen-Dienst (2026-11-12: der lokale Zen-Dienst war zeitweise nicht erreichbar,
# vermutlich VPN - so braucht der Lauf keine Netzwerkverbindung)
FILTER="$1"
"/d/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "D:\\MilSimClaude\\MilSim.uproject" -ExecCmds="Automation RunTests $FILTER" \
  -TestExit="Automation Test Queue Empty" -unattended -nopause -nosplash -NullRHI -log -ddc=InstalledNoZenLocalFallback \
  -ReportExportPath="D:\\MilSimClaude\\Saved\\TestReports" > /dev/null 2>&1
python - <<'EOF'
import json
d = json.load(open(r'D:\MilSimClaude\Saved\TestReports\index.json', encoding='utf-8-sig'))
print('OK', d['succeeded'] + d['succeededWithWarnings'], 'FEHLER', d['failed'])
for t in d['tests']:
    if t['state'] != 'Success':
        print(t['fullTestPath'])
        for e in t['entries']:
            if e['event']['type'] == 'Error':
                print('   ', e['event']['message'][:240])
EOF
