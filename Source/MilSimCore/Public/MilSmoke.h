#pragma once

#include "CoreMinimal.h"
#include "MilSmoke.generated.h"

// Rauch als Sichtsperre (Z-M2): Werte der Nebelwolken. PLATZHALTER-Werte.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSmokeParams
{
	GENERATED_BODY()

	// Endradius der Wolke einer Nebelhandgranate bzw. eines Nebelgeschosses
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "0", Units = "Centimeters"))
	float HandGrenadeRadius = 800.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "0", Units = "Centimeters"))
	float ShellRadius = 1500.f;

	// Wurfweite der Nebelhandgranate (weiter entfernte Ziele: so weit wie moeglich in Zielrichtung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "0", Units = "Centimeters"))
	float ThrowRange = 3500.f;

	// Wachsen bis zum Endradius, Gesamtdauer, Ausduennen am Ende
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "0.1", Units = "Seconds"))
	float GrowSeconds = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "1", Units = "Seconds"))
	float DurationSeconds = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "0.1", Units = "Seconds"))
	float FadeSeconds = 8.f;

	// Unterhalb dieser Dichte sperrt die Wolke die Sicht nicht mehr
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockingDensity = 0.35f;

	// Hoehe der Wolke im Verhaeltnis zum Radius
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Smoke", meta = (ClampMin = "0.1"))
	float HeightFactor = 0.8f;
};

namespace MilSim::Smoke
{
	// Nebelwolke: Mittelpunkt am Boden, aktueller Radius, Dichte 0..1
	struct FCloud
	{
		FVector Center = FVector::ZeroVector;
		float MaxRadius = 0.f;
		float Radius = 0.f;
		float Height = 0.f;
		float Age = 0.f;
		float Density = 0.f;
		int32 Id = 0;
	};

	// Alter -> Radius und Dichte (Wachsen, Halten, Ausduennen); false = Wolke aufgeloest
	MILSIMCORE_API bool Advance(FCloud& Cloud, float StepSeconds, const FVector& WindVelocity, const FMilSmokeParams& Params);

	// Sichtstrecke durchquert die Wolke (2D-Abstand zum Mittelpunkt unter dem Radius und Strecke dort unterhalb der Wolkenhoehe)
	MILSIMCORE_API bool BlocksSegment(const FCloud& Cloud, const FVector& From, const FVector& To, const FMilSmokeParams& Params);
}
