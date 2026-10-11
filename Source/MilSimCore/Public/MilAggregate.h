#pragma once

#include "CoreMinimal.h"
#include "MilIds.h"

struct FMilUnitStore;

// Aggregierte Verbaende (P3-M5): Ein ferner Verband wird als ein Datensatz gefuehrt (Rahmen = Fuehrer/Anker, Staerke,
// Munition, Kampfwert). Nur der Anker wird einzeln simuliert (Pfadbewegung); alle anderen Soldaten werden starr im
// Rahmen mitgefuehrt (keine Folge-, Abstands-, Navmesh- oder Kampfberechnung). Die Einzeldaten (Gesundheit, Munition,
// Haltung, Befehle) bleiben im Einheitenspeicher unveraendert -> Disaggregieren ist verlustfrei.
struct FMilAggregateMember
{
	FMilUnitId Unit;
	// Lage im Rahmen des Ankers (X vorne, Y rechts) bzw. Blickrichtung relativ zum Anker
	FVector LocalOffset = FVector::ZeroVector;
	float LocalYaw = 0.f;
	// Korrektur auf das Navmesh (gestaffelt aktualisiert), in Weltkoordinaten (nur XY)
	FVector Correction = FVector::ZeroVector;
	// Zwischengespeicherter Index im Einheitenspeicher (wird geprueft; bei Abweichung Suche ueber die ID)
	int32 CachedIndex = INDEX_NONE;
};

struct FMilAggregateRecord
{
	FMilOrgId Org;
	FMilUnitId Anchor;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	// Zusammenfassung (fuer UI, Fernsimulation, spaetere Fernkampf-/Logistikmodelle)
	int32 Strength = 0;        // handlungsfaehige Soldaten inkl. Anker
	int32 Rounds = 0;          // Munition gesamt
	float HealthFraction = 0.f;// mittlerer Gesundheitsanteil der handlungsfaehigen Soldaten
	float CombatValue = 0.f;
	TArray<FMilAggregateMember> Members; // ohne Anker
	// Ankerposition beim letzten Projizieren auf das Navmesh (Projektion nur nach Bewegung)
	FVector LastProjectedAt = FVector(TNumericLimits<float>::Max());
};

namespace MilSim::Aggregate
{
	// Kampfwert (PLATZHALTER-Modell): Staerke x Gesundheitsanteil x Munitionsfaktor (voll ab 60 Schuss je Soldat)
	MILSIMCORE_API float ComputeCombatValue(int32 Strength, int32 Rounds, float HealthFraction);

	// Datensatz aus dem aktuellen Zustand: Rahmen = Anker, Mitglieder = alle uebrigen handlungsfaehigen Einheiten
	// (Ausgefallene bleiben liegen). false, wenn Anker unbekannt oder nicht handlungsfaehig.
	MILSIMCORE_API bool Build(const FMilUnitStore& Store, FMilOrgId Org, FMilUnitId Anchor, TConstArrayView<FMilUnitId> Units, FMilAggregateRecord& OutRecord);

	// Staerke, Munition, Gesundheit, Kampfwert neu zusammenfassen
	MILSIMCORE_API void RefreshSummary(FMilAggregateRecord& Record, const FMilUnitStore& Store);

	// Rahmen dem Anker nachfuehren und Mitglieder starr setzen (inkl. Navmesh-Korrektur). Haelt Hoehe der Mitglieder.
	// Mitglieder uebernehmen die Geschwindigkeit des Ankers (Darstellung/Interpolation).
	MILSIMCORE_API void FollowAnchor(FMilAggregateRecord& Record, FMilUnitStore& Store);

	// Index eines Mitglieds (Cache pruefen, sonst ueber die ID suchen und Cache erneuern)
	MILSIMCORE_API int32 ResolveIndex(FMilAggregateMember& Member, const FMilUnitStore& Store);

	// Weltposition eines Mitglieds ohne Korrektur
	MILSIMCORE_API FVector MemberWorldLocation(const FMilAggregateRecord& Record, const FMilAggregateMember& Member);
}
