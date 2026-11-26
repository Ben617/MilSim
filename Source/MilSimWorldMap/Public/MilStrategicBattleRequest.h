#pragma once

#include "CoreMinimal.h"
#include "MilBattleContract.h"

struct FMilStrategicBattlePackageRecord;
struct FMilStrategicBattleReportApplication;
struct FMilStrategicBattleReportRecord;
struct FMilStrategicEngagement;
struct FMilStrategicForcePackage;
struct FMilStrategicLogisticsPackage;
struct FMilStrategicOperationsPackage;
struct FMilStrategicPoliticsPackage;
struct FMilStrategicUnitValuesPackage;
struct FMilWorldMapDocument;
struct FMilWorldMapSession;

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

	// Rueckweg Gefecht -> Weltkarte: aus dem Gefechtsergebnis wird der Gefechtsbericht (WK7-M7), den
	// FMilWorldMapSession::ImportBattleReport annimmt und ApplyBattleReport anwendet.
	// - Ergebnis muss zur Anfrage und die Anfrage zum Paket gehoeren (IDs, Pruefsummen, Seite 0 = SideA).
	// - Je Verband des Pakets ein Ausgang mit allen Personalkategorien, Systemen und Reservierungen; Verbaende ohne
	//   Ergebnis bleiben ohne Verluste. Aufgegebene Systeme zaehlen als zerstoert. Verbrauch ganzzahlig gerundet.
	// - Raumgewinn und Verschiebung auf den Gefechtsradius begrenzt; Ende: Sieg des Initiators = ObjectiveSecured,
	//   Sieg des anderen = AttackerRepulsed, Rueckzug/Abbruch = Withdrawal, Zeitlimit/offen = Stalemate.
	// - PLATZHALTER Phasen: das Gefecht erfasst keine Phasen. Die Phasen des Profils werden mit den Faehigkeiten des
	//   Pakets befuellt, ihr Anteil folgt dem Raumgewinn; alle Wirkungen stehen in der Feuerphase.
	MILSIMWORLDMAP_API bool MakeBattleReport(const FMilBattleResult& Result, const FMilBattleRequest& Request,
		const FMilStrategicBattlePackageRecord& Package, const FMilStrategicOperationsPackage& Operations,
		FMilStrategicBattleReportRecord& OutReport, TArray<FString>& OutProblems);

	// GS-M6: vollstaendige atomare Rueckgabegrenze. Berichtserzeugung, Import und Anwendung laufen auf einer
	// Arbeitskopie; erst nach allen Pruefungen wird die Session ersetzt. ApplicationId macht Wiederholungen
	// nach Levelwechsel/Retry idempotent.
	MILSIMWORLDMAP_API bool ApplyBattleResult(const FMilBattleResult& Result, const FMilBattleRequest& Request,
		const FMilStrategicBattlePackageRecord& Package, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, FName ApplicationId, const FString& Reason,
		FMilWorldMapSession& InOutSession, FMilStrategicBattleReportRecord& OutReport,
		FMilStrategicBattleReportApplication& OutApplication, TArray<FString>& OutProblems,
		FString* OutError = nullptr);
}
