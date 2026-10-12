#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"

class UMilVehicleDefinition;
struct FMilOrganizationModel;

// Besatzung (Phase 5, P5-M3): reine Regeln fuer Sitzverteilung, Nachruecken und Zugehoerigkeit.
namespace MilSim::Crew
{
	// Belegungsreihenfolge der Sitze: Fahrer, Waffenbediener, Kommandant, Mitfahrer (kleiner = zuerst)
	MILSIMCORE_API int32 SeatPriority(const FGameplayTag& Role);

	struct FSeatAssignment
	{
		FMilUnitId Unit;
		int32 VehicleIndex = INDEX_NONE;	// Index in der uebergebenen Fahrzeugliste
		int32 Seat = INDEX_NONE;
	};

	struct FVehicleSeats
	{
		const UMilVehicleDefinition* Definition = nullptr;
		TConstArrayView<FMilUnitId> Occupants; // je Sitz (ungueltig = frei)
	};

	// Verteilt Soldaten auf freie Sitze mehrerer Fahrzeuge (Gruppenauftrag "Aufsitzen"):
	// Fuehrer (falls angegeben) auf den ersten freien Kommandantensitz, die uebrigen in Reihenfolge der Liste auf die
	// freien Sitze nach SeatPriority, Fahrzeug fuer Fahrzeug (erst Fahrer aller Fahrzeuge, dann Schuetzen ...).
	// Soldaten ohne freien Sitz bleiben unberuecksichtigt.
	MILSIMCORE_API void AssignSeats(TConstArrayView<FVehicleSeats> Vehicles, TConstArrayView<FMilUnitId> Units, FMilUnitId Leader,
		TArray<FSeatAssignment>& OutAssignments);

	// Nachruecken: Fahrer- und Schuetzensitze, deren Insasse ausgefallen ist (besetzt, aber nicht handlungsfaehig), werden
	// mit handlungsfaehigen Insassen niedrigerer Prioritaet besetzt (Mitfahrer zuerst, dann Kommandant). Freiwillig
	// geraeumte Sitze bleiben frei. Ergebnis: Paare (vonSitz, nachSitz); der Ausgefallene wechselt auf den Spendersitz.
	MILSIMCORE_API void ComputeReplacements(const UMilVehicleDefinition& Definition, TConstArrayView<FMilUnitId> Occupants,
		TFunctionRef<bool(FMilUnitId)> CanAct, TArray<TPair<int32, int32>>& OutMoves);

	// Faehigkeiten nur mit passender Besatzung
	MILSIMCORE_API bool HasRole(const UMilVehicleDefinition& Definition, TConstArrayView<FMilUnitId> Occupants, const FGameplayTag& Role,
		TFunctionRef<bool(FMilUnitId)> CanAct);
	MILSIMCORE_API bool CanOperateStation(const UMilVehicleDefinition& Definition, TConstArrayView<FMilUnitId> Occupants, int32 Station,
		TFunctionRef<bool(FMilUnitId)> CanAct);

	// "Nur Soldaten der eigenen Gruppe": Einheit gehoert zur fuehrenden Organisation des Fahrzeugs oder deren Unterverbaenden
	MILSIMCORE_API bool IsOwnGroup(const FMilOrganizationModel& Model, FMilOrgId VehicleOrg, FMilUnitId Unit);

	// Naechster freier Sitz nach Current (zyklisch, Sitzwechsel); INDEX_NONE, wenn keiner frei
	MILSIMCORE_API int32 NextFreeSeat(TConstArrayView<FMilUnitId> Occupants, int32 Current);
}
