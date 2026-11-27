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

	// --- GS-M3 Ist-Staerke (reine Regeln; nie mehr als uebergeben) ---

	// Personal: die ersten Soldaten (Reihenfolge der Gliederung, also Gruppe fuer Gruppe aufgefuellt) bekommen der
	// Reihe nach die Kategorien bis zu deren einsatzbereiter Zahl; der Rest wird nicht aufgestellt (INDEX_NONE).
	// Verwundete treten nicht an. Ohne Personalangaben bleibt die volle Gliederung (Kategorie 0 = ohne Angabe: -2).
	MILSIMGAME_API void AssignPersonnel(int32 NumSoldiers, TConstArrayView<FMilBattlePersonnel> Personnel, TArray<int32>& OutCategoryOfSoldier);

	// Systeme: Fahrzeug -> Index in Systems oder INDEX_NONE (nicht aufstellen). Erst nach Namen (SystemId ohne
	// "system:" im Namen der Fahrzeugdefinition, ohne Gross-/Kleinschreibung), dann der Rest der Reihe nach auf die
	// noch freien Plaetze (einsatzbereit + beschaedigt). Die ersten Damaged eines Systems gelten als beschaedigt.
	// Ohne Systemangaben bleiben alle Fahrzeuge (-2).
	MILSIMGAME_API void AssignSystems(TConstArrayView<FString> VehicleDefinitionNames, TConstArrayView<FMilBattleSystem> Systems,
		TArray<int32>& OutSystemOfVehicle, TArray<bool>& OutDamaged);

	// Kraftstoff (Liter) eines Verbands auf seine Fahrzeuge nach Tankgroesse verteilen; je Tank hoechstens voll
	MILSIMGAME_API void DistributeFuel(double Available, TConstArrayView<float> TankCapacities, TArray<float>& OutFuel);
	// Vorrat eines Verbands zu einer Ressource (ResourceId enthaelt den Begriff, z. B. "fuel"); < 0 = ohne Angabe
	MILSIMGAME_API double FindSupply(TConstArrayView<FMilBattleSupply> Supply, const TCHAR* Term, double* OutMaximumConsumption = nullptr);

	// Anteil 0..1 <-> Stufe (fuenf Stufen: 0, 0,25 ... 1); Anteil < 0 = Vorgabe (INDEX_NONE)
	MILSIMGAME_API int32 LevelOfFraction(float Fraction, int32 NumLevels);
	MILSIMGAME_API float FractionOfLevel(int32 Level, int32 NumLevels);
	// Bereitschaft -> Erschoepfung beim Start (PLATZHALTER: (1 - Bereitschaft) / 2)
	MILSIMGAME_API float FatigueOfReadiness(float Readiness);

	// --- GS-M4/M5 Ergebnis ---

	// Verschiebung in km entlang der Richtung zum Gegner (positiv = vorgerueckt)
	MILSIMGAME_API float DisplacementKm(const FVector2D& Start, const FVector2D& End, const FVector2D& TowardEnemy);
	// Abschlussgrund: entschieden mit Sieger -> Victory; entschieden ohne Sieger mit Zeitlimit -> TimeLimit; vom
	// Spieler beendet -> Aborted (zaehlt wie Rueckzug der Spielerseite)
	MILSIMGAME_API EMilBattleEndReason EndReasonOf(bool bDecided, int32 Winner, bool bTimeLimit, bool bAborted);
	// Punkt in einen Aufstellungsraum ziehen (Raumachsen nach FacingYaw, Rand Margin cm)
	MILSIMGAME_API FVector2D ClampIntoZone(const FMilDeploymentZone& Zone, const FVector2D& Point, float Margin);
}
