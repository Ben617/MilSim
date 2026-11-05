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
	// ExposedFraction (KA-M3, Teildeckung): Anteil des Koerpers, der von oben her frei bleibt. 1 = ganzer
	// Zylinder; 0,35 = nur das obere Drittel (Kopf und Schultern ueber der Fensterbruestung); 0 = kein Treffer.
	// Es wird also die Geometrie verkleinert, nicht ein zweiter Zufallswurf eingefuehrt - die Streuung bleibt
	// die einzige Zufallsquelle des Schusses.
	MILSIMCORE_API float IntersectVerticalCylinder(const FVector& Origin, const FVector& Direction, float MaxDistance,
		const FVector& Base, float Radius, float Height, float ExposedFraction = 1.f);

	struct FUnitHit
	{
		int32 Index = INDEX_NONE;
		float Distance = 0.f;
		bool IsValid() const { return Index != INDEX_NONE; }
	};

	// Erste getroffene Einheit entlang des Strahls unter den Kandidaten (Indizes in die Arrays).
	// Gleichstand -> kleinerer Index (deterministisch). ExcludeIndex = Schuetze.
	// Exposures (KA-M3): je Einheit der freie Koerperanteil aus Sicht dieses Schusses (leer = alle frei).
	MILSIMCORE_API FUnitHit FindFirstUnitHit(const FVector& Origin, const FVector& Direction, float MaxDistance,
		TConstArrayView<int32> Candidates, TConstArrayView<FVector> Bases, TConstArrayView<float> Radii, TConstArrayView<float> Heights,
		int32 ExcludeIndex, TConstArrayView<float> Exposures = TConstArrayView<float>());

	// Feuerdisziplin (P4-M7): steht eine Einheit (Filter, z. B. eigene Fraktion) in der Schussbahn Origin -> Aim?
	// Koerperzylinder um Margin vergroessert (Streuung); Einheiten naeher als MinDistance am Schuetzen zaehlen nicht.
	MILSIMCORE_API bool IsLineOfFireBlocked(const FVector& Origin, const FVector& Aim, TConstArrayView<int32> Candidates,
		TConstArrayView<FVector> Bases, TConstArrayView<float> Radii, TConstArrayView<float> Heights, float Margin, float MinDistance,
		TFunctionRef<bool(int32)> Filter);

	// Vorhalt (Kapitel KA, KA-M8 / C2): Wo steht ein bewegtes Ziel, wenn das Geschoss ankommt? Bisher zielte
	// alles auf die **aktuelle** Position - ein querfahrendes Fahrzeug fuhr dem Schuss davon (bei 900 m/s
	// Muendungsgeschwindigkeit, 1 km Entfernung und 54 km/h Fahrt sind das 16 m Versatz, bei einem
	// Lenkflugkoerper mit 200 m/s entsprechend mehr).
	//
	// Geloest wird iterativ: Flugzeit aus der Entfernung, neue Zielposition aus der Flugzeit, wieder Flugzeit.
	// Drei Durchgaenge genuegen fuer die Entfernungen des Spiels. Ein stehendes Ziel, eine Geschwindigkeit von
	// 0 oder ein Geschoss ohne Geschwindigkeit liefern den unveraenderten Zielpunkt.
	//
	// **Keine Zufallsquelle:** Der Vorhalt ist reine Rechnung. Dass ein Schuss daneben geht, bleibt Sache der
	// Streuung - der Vorhalt verschiebt nur den Punkt, auf den gezielt wird.
	MILSIMCORE_API FVector LeadPoint(const FVector& Muzzle, const FVector& TargetLocation, const FVector& TargetVelocity,
		float ProjectileSpeed, int32 Iterations = 3);

	struct FTargetCandidate
	{
		FMilUnitId Id;
		float DistanceSquared = 0.f;
	};

	// Zielwahl unter sichtbaren Gegnern: befohlenes Ziel > gemeinsames Ziel des Verbandes > bisheriges Ziel > naechstes.
	MILSIMCORE_API FMilUnitId SelectTarget(TConstArrayView<FTargetCandidate> VisibleEnemies, FMilUnitId OrderedTarget,
		FMilUnitId FocusTarget, FMilUnitId CurrentTarget);
}

// Geschoss mit Flugzeit (Datensatz, kein Actor). Seit KA-M8 (C4) mit Fallkurve.
struct FMilProjectile
{
	FVector Origin = FVector::ZeroVector;
	FVector Location = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	float TraveledDistance = 0.f;
	float MaxDistance = 0.f;
	float Damage = 0.f;
	float Penetration = 5.f;		// Durchschlag gegen Fahrzeuge (P5-M5)
	FMilUnitId Shooter;
	FMilVehicleId ShooterVehicle;	// abgefeuert von einer Waffenstation (nicht das eigene Fahrzeug treffen)
	FGameplayTag Faction;
	FGameplayTag WeaponClass;		// Waffenkategorie (E-M5)
	bool bBallistic = false;		// KA-M8 (C4): Die Schwerkraft wirkt auf dieses Geschoss
};
