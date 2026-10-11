#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilPosture.generated.h"

struct FMilUnitStats;

// Wirkung einer Haltung (Stehen/Knien/Liegen), je Einheitentyp datengetrieben.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilPostureModifiers
{
	GENERATED_BODY()

	// MilSim.Posture.*
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (Categories = "MilSim.Posture"))
	FGameplayTag Posture;

	// Faktor auf die Geschwindigkeit
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (ClampMin = "0"))
	float SpeedFactor = 1.f;

	// Hoehe der Trefferflaeche bzw. Silhouette
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (ClampMin = "10", Units = "Centimeters"))
	float Height = 180.f;

	// Faktor auf die Waffenstreuung (< 1 = genauer)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (ClampMin = "0"))
	float DispersionFactor = 1.f;

	// Faktor auf die Sichtbarkeit fuer Gegner (Wahrnehmung, P2-M5/M6)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (ClampMin = "0"))
	float VisibilityFactor = 1.f;

	// Dauer des Wechsels IN diese Haltung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture", meta = (ClampMin = "0", Units = "Seconds"))
	float TransitionSeconds = 0.8f;
};

// Laufzeitzustand der Haltung (spaeteres Mass-Fragment)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitPosture
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Posture"))
	FGameplayTag Current;

	// Ziel waehrend eines Wechsels (sonst = Current)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Posture"))
	FGameplayTag Target;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float TransitionRemaining = 0.f;

	bool IsTransitioning() const { return TransitionRemaining > 0.f; }
};

namespace MilSim::Posture
{
	// Wirkung einer Haltung; ohne Eintrag neutrale Werte (Faktoren 1, Hoehe 180 cm)
	MILSIMCORE_API FMilPostureModifiers FindModifiers(const FMilUnitStats& Stats, const FGameplayTag& Posture);

	MILSIMCORE_API FMilUnitPosture MakeInitial(const FGameplayTag& Posture);

	// Wechsel beginnen. false, wenn die Einheit diese Haltung bereits hat bzw. schon dorthin wechselt.
	MILSIMCORE_API bool Request(FMilUnitPosture& State, const FGameplayTag& Target, const FMilUnitStats& Stats);

	// Zeit fortschreiben; true, wenn ein Wechsel in diesem Schritt abgeschlossen wurde
	MILSIMCORE_API bool Tick(FMilUnitPosture& State, float DeltaSeconds);

	// Geschwindigkeitsfaktor (0 waehrend eines Wechsels)
	MILSIMCORE_API float SpeedFactor(const FMilUnitPosture& State, const FMilUnitStats& Stats);

	// Gebuendelt fuer alle Einheiten (Arrays gleicher Laenge)
	MILSIMCORE_API void ComputeSpeedFactors(TConstArrayView<FMilUnitPosture> Postures, TConstArrayView<FMilUnitStats> Stats, TArray<float>& OutFactors);
}
