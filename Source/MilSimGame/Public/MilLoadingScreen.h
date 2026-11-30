#pragma once

#include "CoreMinimal.h"

// Kapitel KG (KG-M2): Fortschrittsanzeige waehrend eines langen Aufbaus (erzeugte Welt bis 20 x 40 km, bis 2 Minuten).
// Der Aufbau laeuft auf dem Spiel-Thread und meldet ueber MilSim::LoadProgress. Angezeigt wird
//  - im Spiel ein Ladebildschirm des MoviePlayers (zeichnet auf eigenem Thread weiter, waehrend der Spiel-Thread baut),
//  - im Editor (Spiel im Editor) ein Fortschrittsdialog (FScopedSlowTask).
// Ohne Bildschirm (Tests mit NullRHI, Commandlets) laeuft Work einfach durch.
namespace MilSim::LoadingScreen
{
	MILSIMGAME_API void RunWithProgress(const FText& Title, TFunctionRef<void()> Work);
}
