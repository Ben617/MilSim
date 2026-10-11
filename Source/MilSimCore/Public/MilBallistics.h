#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilUnitData.h"

// Reine Ballistik- und Zielwahl-Funktionen (ohne Welt testbar). Umgebungsverdeckung (Strahltest gegen die Welt)
// erfolgt im Spielmodul; Einheiten werden analytisch als senkrechte Zylinder aus Simulationsdaten getroffen.
namespace MilSim::Ballistics
{
	// Richtung zufaellig innerhalb eines Kegels (halber Oeffnungswinkel) streuen
	MILSIMCORE_API FVector DisperseDirection(const FVector& Direction, float HalfAngleDegrees, FRandomStream& Random);

	// Strahl (normierte Richtung) gegen senkrechten Zylinder mit Fusspunkt Base.
	// Liefert die Eintrittsentfernung ab Origin oder -1, wenn kein Treffer innerhalb MaxDistance.
	MILSIMCORE_API float IntersectVerticalCylinder(const FVector& Origin, const FVector& Direction, float MaxDistance,
		const FVector& Base, float Radius, float Height);

	struct FUnitHit
	{
		int32 Index = INDEX_NONE;
		float Distance = 0.f;
		bool IsValid() const { return Index != INDEX_NONE; }
	};

	// Erste getroffene Einheit entlang des Strahls unter den Kandidaten (Indizes in die Arrays).
	// Gleichstand -> kleinerer Index (deterministisch). ExcludeIndex = Schuetze.
	MILSIMCORE_API FUnitHit FindFirstUnitHit(const FVector& Origin, const FVector& Direction, float MaxDistance,
		TConstArrayView<int32> Candidates, TConstArrayView<FVector> Bases, TConstArrayView<float> Radii, TConstArrayView<float> Heights,
		int32 ExcludeIndex);

	struct FTargetCandidate
	{
		FMilUnitId Id;
		float DistanceSquared = 0.f;
	};

	// Zielwahl unter sichtbaren Gegnern: befohlenes Ziel > gemeinsames Ziel des Verbandes > bisheriges Ziel > naechstes.
	MILSIMCORE_API FMilUnitId SelectTarget(TConstArrayView<FTargetCandidate> VisibleEnemies, FMilUnitId OrderedTarget,
		FMilUnitId FocusTarget, FMilUnitId CurrentTarget);
}

// Geschoss mit Flugzeit (Datensatz, kein Actor). Phase 2 ohne Fallkurve.
struct FMilProjectile
{
	FVector Origin = FVector::ZeroVector;
	FVector Location = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	float TraveledDistance = 0.f;
	float MaxDistance = 0.f;
	float Damage = 0.f;
	FMilUnitId Shooter;
	FGameplayTag Faction;
};
