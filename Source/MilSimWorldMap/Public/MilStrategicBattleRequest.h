#pragma once

#include "CoreMinimal.h"
#include "MilBattleContract.h"

struct FMilStrategicBattlePackageRecord;
struct FMilStrategicEngagement;
struct FMilStrategicForcePackage;
struct FMilStrategicOperationsPackage;

// Kapitel GS (2026-11-19): Bruecke Weltkarte -> Gefecht. Aus einem eingefrorenen Gefechtspaket (WK7-M5) wird eine
// Gefechtsanfrage nach dem gemeinsamen Vertrag (MilSimContract, docs/CONCEPT_BATTLE_INTERFACE.md). Das Weltkartenmodul
// kennt weiterhin kein Gefechtsmodul - das Gefecht liest nur die Anfrage.
//
// Abbildung:
// - Seiten = SideA/SideB des Gefechts; Fraktion Blau/Rot; Staat = StateId des Akteurs (das Gefecht loest ihn auf);
//   Mensch nur bei Modus TacticalPlayer und HumanActorId, sonst KI; Auftrag Angriff, wenn ein Quellauftrag der Seite
//   angreift (Attack, PrepareAttack, PrepareCounterattack), sonst Verteidigung.
// - Verbaende = Schnappschuesse des Pakets mit Herkunfts-ID, Eltern, TacticalTemplateId der Strukturdefinition,
//   Position, Personal, Systemen, Vorrat und Reservierung, Bereitschaft.
// - Karte = Kartenpaket des Pakets; ohne Kartenpaket erzeugt (Groesse aus dem Gefechtsraum, Startwert des Pakets).
namespace MilSim::WorldMap
{
	MILSIMWORLDMAP_API bool MakeBattleRequest(const FMilStrategicBattlePackageRecord& Package, const FMilStrategicEngagement& Engagement,
		const FMilStrategicForcePackage& Forces, const FMilStrategicOperationsPackage& Operations, FName HumanActorId,
		FMilBattleRequest& OutRequest, TArray<FString>& OutProblems);
}
