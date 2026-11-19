#pragma once

#include "CoreMinimal.h"
#include "MilBattleContract.h"
#include "MilScenarioSetup.h"

// Kapitel GS (GS-M2): Einstieg des Gefechts aus einer Gefechtsanfrage (docs/CONCEPT_BATTLE_INTERFACE.md). Die
// Anfrage ist das aeussere, dauerhafte Format (MilSimContract); FMilScenarioSetup ist das innere Arbeitsformat und wird
// hier daraus abgeleitet. Rein (ohne Welt), damit es Tests und Werkzeuge ohne Level pruefen koennen.
namespace MilSim::BattleGateway
{
	// Gliederung des Gefechts zu einer TacticalTemplateId (Asset-Name wie "DA_Org_DEU_PzKp" oder voller Pfad):
	// erst die Realdaten, dann die allgemeinen Gliederungen. Leer, wenn es keine gibt.
	MILSIMGAME_API FString ResolveTemplatePath(FName TacticalTemplateId);

	// Kartenbeschreibung (UMilMapInfo) der Anfrage: MapInfo, sonst die zum Kartenpaket passende, sonst die erzeugte
	// Karte (bGenerate = true). Leer bei Fehler.
	MILSIMGAME_API FString ResolveMapInfo(const FMilBattleMap& Map, bool& bOutGenerate);

	// Anfrage -> Aufstellung:
	// - Karte (fertig oder erzeugt mit den Parametern der Anfrage), Umwelt, Zeitlimit, Startwert, Aufstellungsphase;
	// - Seiten: die vom Menschen gefuehrte Seite wird Seite 0 mit der Spielerfraktion (UMilSimSettings::
	//   DefaultPlayerFaction), die andere Seite 1; bei KI gegen KI bleibt die Reihenfolge;
	// - Kraefte: je oberstem Verband (ohne Eltern in der Anfrage) eine Gliederung mit OriginId = FormationId.
	// OutSideOfRequest[Szenarioseite] = Seite der Anfrage. Liefert false mit Befunden, wenn die Anfrage ungueltig ist
	// oder eine Zuordnung fehlt (kein stiller Ersatz).
	MILSIMGAME_API bool MakeSetup(const FMilBattleRequest& Request, FMilScenarioSetup& OutSetup, TArray<FString>& OutProblems,
		int32 OutSideOfRequest[2] = nullptr);
}
