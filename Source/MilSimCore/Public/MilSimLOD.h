#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

// Simulations-LOD (P3-M4): Aktualisierungsrate teurer Pruefungen nach Gefechtsrelevanz - nicht nach Kamera, damit die
// Simulation reproduzierbar und serverfaehig bleibt. Relevanz wird je oberstem Verband bestimmt.
enum class EMilSimLOD : uint8
{
	High,   // Gegner nah oder Kontakt: alle Pruefungen jeden Schritt (20 Hz)
	Medium, // Gegner in mittlerer Entfernung: teure Pruefungen gestaffelt (Standard alle 4 Schritte = 5 Hz)
	Low,    // kein Gegner in der Naehe: teure Pruefungen selten (Standard alle 20 Schritte = 1 Hz)
};

struct FMilSimLODParams
{
	// Bis zu diesem Abstand (Rand zu Rand der Verbaende) zum naechsten Gegner: High
	float HighDistance = 40000.f;
	// Bis zu diesem Abstand: Medium, darueber Low
	float MediumDistance = 100000.f;
	// Relative Huelle gegen haeufige Wechsel (0.1 = +-10 %)
	float Hysteresis = 0.1f;
	int32 MediumInterval = 4;
	int32 LowInterval = 20;
};

// Eingabe je Verband fuer die Relevanzbestimmung
struct FMilOrgRelevanceInput
{
	FVector2D Center = FVector2D::ZeroVector;
	float Radius = 0.f;
	FGameplayTag Faction;
	bool bContact = false; // mindestens ein Soldat hat ein Ziel
	bool bValid = false;   // mindestens ein handlungsfaehiger Soldat
};

namespace MilSim::SimLOD
{
	// Abstand Rand zu Rand zum naechsten gueltigen Verband einer anderen Fraktion (>= 0); Max(), wenn es keinen gibt
	MILSIMCORE_API void ComputeEnemyDistances(TConstArrayView<FMilOrgRelevanceInput> Orgs, TArrayView<float> OutDistances);

	// Stufe aus Gegnerabstand, Kontakt und bisheriger Stufe (Hysterese)
	MILSIMCORE_API EMilSimLOD ComputeLevel(float EnemyDistance, bool bContact, EMilSimLOD Current, const FMilSimLODParams& Params);

	MILSIMCORE_API int32 IntervalFor(EMilSimLOD Level, const FMilSimLODParams& Params);

	// Faellig in diesem Schritt? Gestaffelt nach Schluessel (z. B. Einheiten-ID), damit die Last gleichmaessig verteilt
	// ist; rein aus Schrittzaehler und Schluessel -> reproduzierbar.
	MILSIMCORE_API bool IsDue(EMilSimLOD Level, uint32 Key, int64 StepIndex, const FMilSimLODParams& Params);
}
