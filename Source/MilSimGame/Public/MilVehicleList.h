#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"

class UWorld;

// Fahrzeugliste (Kapitel Korrekturen, K-M5): Zustand je Fahrzeug fuer den Fahrzeugbaum des Panels. Liest nur Simulationsdaten;
// getrennt vom Widget, damit Tests die Liste gegen den Fahrzeugspeicher pruefen koennen.
enum class EMilVehicleListFilter : uint8
{
	All,		// alle Fraktionen
	Own,		// nur Spielerseite
	Ready,		// eigene, einsatzbereit (Fahrer, Kraftstoff, beweglich, kein Wrack)
	Damaged,	// eigene, beschaedigt oder Wrack (vorbereitet fuer die Instandsetzung, Phase 6)
};

struct MILSIMGAME_API FMilVehicleListEntry
{
	FMilVehicleId Id;
	FGameplayTag Faction;
	FMilOrgId Org;				// fuehrende Gruppe (unmittelbarer Verband)
	FMilOrgId TopOrg;			// oberster Verband der fuehrenden Gruppe
	FString TopOrgName;
	FString Name;				// Typ + Kennung
	int32 Crew = 0;				// besetzte Sitze
	int32 Seats = 0;
	bool bDriver = false;
	bool bGunner = false;
	float FuelFraction = 0.f;
	int32 Ammo = 0;				// Schuss aller Waffenstationen
	float HealthFraction = 1.f;	// Summe der Schadensbereiche
	bool bImmobile = false;		// Antrieb zerstoert
	bool bDestroyed = false;
	bool bMoving = false;
	float CargoKg = 0.f;		// Ladung (P6-M3)
	float CargoCapacityKg = 0.f;

	bool IsReady() const { return !bDestroyed && !bImmobile && bDriver && FuelFraction > 0.f; }
	bool IsDamaged() const { return bDestroyed || bImmobile || HealthFraction < 0.999f; }
	// Zeile fuer die Anzeige, z. B. "Transportpanzer V3  Besatzung 3/10 (F, S)  Kraftstoff 80 %  Munition 400  Schaden 10 %  faehrt"
	FString Describe() const;
};

// Spieltest 2026-11-16: Knoten des Fahrzeugbaums in der Gliederung (Fraktion -> Verband -> ... -> Fahrzeug)
struct MILSIMGAME_API FMilVehicleTreeNode
{
	FString Text;
	int32 Entry = INDEX_NONE;		// Fahrzeug (Index in der Liste); INDEX_NONE = Gruppe
	FMilOrgId Org;
	TArray<FMilVehicleTreeNode> Children;

	int32 CountVehicles() const;
};

struct FMilOrganizationModel;

namespace MilSim::VehicleList
{
	// Sortiert nach Fraktion, oberstem Verband, Kennung
	MILSIMGAME_API void Build(const UWorld* World, EMilVehicleListFilter Filter, const FGameplayTag& PlayerFaction, TArray<FMilVehicleListEntry>& OutEntries);

	// Teilstreitkraft eines Verbands als Reiter: 0 Heer, 1 Luftwaffe, 2 Marine - aus der Gattung des Verbands bzw. der
	// ersten Untergliederung mit Gattung (Breitensuche); unbekannt = Heer
	MILSIMGAME_API int32 ServiceIndexOf(const FMilOrganizationModel& Model, FMilOrgId Org);

	// Fahrzeuge in ihrer Gliederung: je Fraktion die obersten Verbaende der Teilstreitkraft, darunter die Untergliederungen
	// bis zur Gruppe und ihre Fahrzeuge; Verbaende ohne Fahrzeuge fallen weg. Fahrzeuge ohne Verband stehen unter
	// "ohne Verband" (Reiter Heer).
	MILSIMGAME_API void BuildHierarchy(const FMilOrganizationModel& Model, TConstArrayView<FMilVehicleListEntry> Entries, int32 Service,
		TArray<FMilVehicleTreeNode>& OutRoots);
}
