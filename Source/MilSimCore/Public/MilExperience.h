#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilExperience.generated.h"

// Kapitel Nahkampf und Erfahrung (N-M1): Erfahrungsstufen je Soldat. Die Stufe wirkt ueber Faktoren auf Treffsicherheit,
// Reaktion, Standfestigkeit, Wahrnehmung und Nahkampf; "Regulaer" = alle Faktoren 1,0 (bisheriges Verhalten).

// Wirkung einer Stufe (Faktoren auf vorhandene Groessen)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilExperienceFactors
{
	GENERATED_BODY()

	// Streuung beim Schiessen und Werfen (kleiner = treffsicherer)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0.1"))
	float Dispersion = 1.f;

	// Reaktionszeiten: Zielsuch-Intervall, Haltungswechsel, Nachladen (kleiner = schneller)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0.1"))
	float Reaction = 1.f;

	// Zuwachs der Unterdrueckung durch Beinahetreffer und Explosionen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0"))
	float Suppression = 1.f;

	// Moralverlust
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0"))
	float MoraleLoss = 1.f;

	// Eigene Erkennungsweite
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0.1"))
	float Detection = 1.f;

	// Nahkampfstaerke
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0.1"))
	float CloseCombat = 1.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilExperienceLevel
{
	GENERATED_BODY()

	// z. B. MilSim.Experience.Veteran
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (Categories = "MilSim.Experience"))
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience")
	FText DisplayName;

	// Kurzzeichen fuer HUD/Panel (z. B. "V")
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience")
	FString ShortName;

	// Ab diesen Erfahrungspunkten gilt die Stufe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0"))
	float Threshold = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience")
	FMilExperienceFactors Factors;
};

// Erfahrungsgewinn (N-M3)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilExperienceGain
{
	GENERATED_BODY()

	// je Treffer mit Wirkung auf einen Gegner
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0"))
	float PerHit = 1.f;

	// je Sekunde unter Beschuss (Unterdrueckung ueber UnderFireSuppression)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0"))
	float PerSecondUnderFire = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0", ClampMax = "1"))
	float UnderFireSuppression = 0.1f;

	// je ueberstandenem Gefecht (oberster Verband war im Kontakt, Kontakt beendet, Soldat handlungsfaehig)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0"))
	float PerEngagement = 8.f;

	// je gewonnenem Nahkampf
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience", meta = (ClampMin = "0"))
	float PerCloseCombatWin = 4.f;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilExperienceDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	// Aufsteigend nach Schwelle (Index = Stufe, 0 = niedrigste)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience")
	TArray<FMilExperienceLevel> Levels;

	// Stufe ohne Vorgabe der Einheitendefinition
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience")
	int32 DefaultLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Experience")
	FMilExperienceGain Gain;
};

// Erfahrung je Soldat (Fragment im Einheitenspeicher)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitExperience
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Points = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 Level = INDEX_NONE;	// INDEX_NONE = ohne Erfahrungsdefinition (Faktoren 1,0)

	// Wirkung der aktuellen Stufe (bei Stufenwechsel gesetzt)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilExperienceFactors Factors;
};

namespace MilSim::Experience
{
	// Stufe zu Punkten (hoechste Stufe mit Schwelle <= Punkte); INDEX_NONE ohne Stufen
	MILSIMCORE_API int32 LevelForPoints(TConstArrayView<FMilExperienceLevel> Levels, float Points);
	// Erfahrung auf eine Stufe setzen (Punkte = Schwelle der Stufe, Faktoren der Stufe)
	MILSIMCORE_API void SetLevel(FMilUnitExperience& Experience, TConstArrayView<FMilExperienceLevel> Levels, int32 Level);
	// Punkte hinzufuegen; true, wenn die Stufe gestiegen ist
	MILSIMCORE_API bool AddPoints(FMilUnitExperience& Experience, TConstArrayView<FMilExperienceLevel> Levels, float Points);
}
