#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilMorale.generated.h"

// Moral und Unterdrueckung (P4-M6). PLATZHALTER-Werte; je Einheitentyp in FMilUnitStats::Morale einstellbar.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilMoraleParams
{
	GENERATED_BODY()

	// Unterdrueckung je Beinahetreffer direkt am Koerper; nimmt linear bis NearMissRadius auf 0 ab
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float NearMissSuppression = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "300", Units = "Centimeters"))
	float NearMissRadius = 300.f;

	// Abbau der Unterdrueckung je Sekunde, beginnt SuppressionDecayDelay Sekunden nach dem letzten Beinahetreffer
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0"))
	float SuppressionDecayPerSecond = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", Units = "Seconds"))
	float SuppressionDecayDelay = 1.f;

	// Moralverlust bei Ausfall eines Kameraden des eigenen Verbandes im Umkreis CasualtyRadius
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float CasualtyMoraleLoss = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", Units = "Centimeters"))
	float CasualtyRadius = 3000.f;

	// Moralverlust des ganzen Verbandes bei Ausfall eines Fuehrers
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float LeaderLossMoraleLoss = 0.15f;

	// Erholung der Moral je Sekunde, solange die Unterdrueckung unter RecoverBelowSuppression liegt (bis 1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0"))
	float MoraleRecoveryPerSecond = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float RecoverBelowSuppression = 0.2f;

	// Ab dieser Unterdrueckung wirft sich der Soldat hin; unter StandUpSuppression steht er wieder auf
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float ProneSuppression = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float StandUpSuppression = 0.25f;

	// Unter dieser Moral bricht der Soldat ab (haelt an, legt sich hin); ab RallyMorale ist er wieder einsatzbereit
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float BrokenMorale = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float RallyMorale = 0.45f;

	// Wirkung: Streuung x (1 + Unterdrueckung x Faktor), Tempo x (1 - Unterdrueckung x Faktor)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0"))
	float SuppressionDispersionFactor = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale", meta = (ClampMin = "0", ClampMax = "1"))
	float SuppressionSpeedFactor = 0.5f;
};

// Fragment je Einheit (Teil des Einheitenspeichers)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitMorale
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Morale = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Suppression = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float TimeSinceSuppressed = 1000.f;

	// Durch Unterdrueckung hingeworfen (Haltung vorher, fuer das Aufstehen)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bSuppressedProne = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FGameplayTag PostureBeforeSuppression;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bBroken = false;
};

namespace MilSim::Morale
{
	MILSIMCORE_API void ApplyNearMiss(FMilUnitMorale& Morale, const FMilMoraleParams& Params, float Distance);
	MILSIMCORE_API void ApplyMoraleLoss(FMilUnitMorale& Morale, float Amount);

	struct FTickResult
	{
		bool bGoProne = false;  // Unterdrueckung hat ProneSuppression erreicht
		bool bStandUp = false;  // war hingeworfen, Unterdrueckung unter StandUpSuppression
		bool bBroke = false;    // Moral unter BrokenMorale gefallen
		bool bRallied = false;  // Moral wieder ueber RallyMorale
	};

	// Abbau/Erholung und Schwellenwechsel (mit Hysterese); setzt bSuppressedProne/bBroken
	MILSIMCORE_API FTickResult Tick(FMilUnitMorale& Morale, const FMilMoraleParams& Params, float DeltaSeconds);

	MILSIMCORE_API float DispersionMultiplier(const FMilUnitMorale& Morale, const FMilMoraleParams& Params);
	MILSIMCORE_API float SpeedMultiplier(const FMilUnitMorale& Morale, const FMilMoraleParams& Params);

	// Einsatzbereitschaft eines Verbandes 0..1: Staerkeanteil x (0,5 + 0,5 x Munitionsanteil) x mittlere Moral
	MILSIMCORE_API float Readiness(float StrengthFraction, float AmmoFraction, float AverageMorale);
}
