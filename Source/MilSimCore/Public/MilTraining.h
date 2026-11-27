#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilTraining.generated.h"

// Kapitel AU Ausbildung (docs/CONCEPT_TRAINING.md, Entscheidungen des Benutzers 2026-11-25): neben der Erfahrung
// (Gefecht: Reaktion, Moral, Wahrnehmung, Unterdrueckung) zwei Ausbildungswerte je Soldat mit je fuenf Stufen:
//  - Handwerk: Schiessen, Nachladen, Bauen, Bedienen schwerer Waffen. Waechst durch Tun (Schuesse, Treffer, Bauen).
//  - Koerper: Tempo, Ausdauer (Erschoepfung, Erholung), Nahkampfkraft. Waechst langsam durch Fussmarsch, erschoepft
//    schneller (Kapitel G, 2026-11-27; vorher im Gefecht fest).
// Ausgangsstufe aus der Einheitendefinition (Typ, Nation), sonst die Vorgabe der Ausbildungsdefinition.
// Stufe "Regulaer" = alle Faktoren 1,0 (bisheriges Verhalten).

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCraftFactors
{
	GENERATED_BODY()

	// Streuung beim Schiessen und Werfen (kleiner = treffsicherer); seit Kapitel AU nicht mehr in der Erfahrung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float Dispersion = 1.f;
	// Nachladezeit (kleiner = schneller)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float Reload = 1.f;
	// Arbeitsleistung beim Bauen (groesser = schneller)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float BuildSpeed = 1.f;
	// Bereitmachen schwerer Waffen und Zusatzwaffen (kleiner = schneller)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float Handling = 1.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilPhysicalFactors
{
	GENERATED_BODY()

	// Geschwindigkeit zu Fuss (Gehen und Laufen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float Speed = 1.f;
	// Zuwachs der Erschoepfung (kleiner = ausdauernder)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float FatigueGain = 1.f;
	// Erholung (groesser = schneller erholt)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float Recovery = 1.f;
	// Nahkampfkraft (zusaetzlich zur Erfahrung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0.1"))
	float CloseCombat = 1.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCraftLevel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (Categories = "MilSim.Training"))
	FGameplayTag Tag;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FString ShortName;
	// Ab diesen Punkten gilt die Stufe (Wachstum durch Tun)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0"))
	float Threshold = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FMilCraftFactors Factors;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilPhysicalLevel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (Categories = "MilSim.Training"))
	FGameplayTag Tag;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FText DisplayName;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FString ShortName;
	// Ab diesen Punkten gilt die Stufe (Kapitel G: Wachstum durch Fussmarsch)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0"))
	float Threshold = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FMilPhysicalFactors Factors;
};

// Wachstum des Handwerks durch Tun
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCraftGain
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0"))
	float PerShot = 0.02f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0"))
	float PerHit = 0.3f;
	// je Sekunde Bauarbeit auf der Baustelle
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0"))
	float PerBuildSecond = 0.02f;
};

// Wachstum des Koerpers durch Fussmarsch (Kapitel G)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilPhysicalGain
{
	GENERATED_BODY()

	// Punkte je Kilometer zu Fuss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0"))
	float PerFootKm = 1.f;
	// Aufschlag bei Erschoepfung: Punkte x (1 + FatigueBonus x Erschoepfung 0..1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training", meta = (ClampMin = "0"))
	float FatigueBonus = 2.f;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilTrainingDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	// Aufsteigend nach Schwelle (Index = Stufe, 0 = niedrigste)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	TArray<FMilCraftLevel> CraftLevels;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	TArray<FMilPhysicalLevel> PhysicalLevels;
	// Stufen ohne Vorgabe der Einheitendefinition ("Regulaer")
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	int32 DefaultCraftLevel = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	int32 DefaultPhysicalLevel = 2;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FMilCraftGain Gain;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Training")
	FMilPhysicalGain PhysicalGain;
};

// Ausbildung je Soldat (Fragment im Einheitenspeicher)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitTraining
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float CraftPoints = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 CraftLevel = INDEX_NONE;	// INDEX_NONE = ohne Ausbildungsdefinition (Faktoren 1,0)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 PhysicalLevel = INDEX_NONE;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilCraftFactors Craft;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilPhysicalFactors Physical;
	// Kapitel G: Koerperpunkte (Fussmarsch); alte Spielstaende ohne Feld beginnen bei 0 und steigen erst ab der
	// naechsten Schwelle
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float PhysicalPoints = 0.f;
};

namespace MilSim::Training
{
	// Handwerksstufe zu Punkten (hoechste Stufe mit Schwelle <= Punkte); INDEX_NONE ohne Stufen
	MILSIMCORE_API int32 CraftLevelForPoints(TConstArrayView<FMilCraftLevel> Levels, float Points);
	// Handwerk auf eine Stufe setzen (Punkte = Schwelle, Faktoren der Stufe)
	MILSIMCORE_API void SetCraftLevel(FMilUnitTraining& Training, TConstArrayView<FMilCraftLevel> Levels, int32 Level);
	MILSIMCORE_API void SetPhysicalLevel(FMilUnitTraining& Training, TConstArrayView<FMilPhysicalLevel> Levels, int32 Level);
	// Punkte hinzufuegen; true, wenn die Handwerksstufe gestiegen ist
	MILSIMCORE_API bool AddCraftPoints(FMilUnitTraining& Training, TConstArrayView<FMilCraftLevel> Levels, float Points);
	// Kapitel G: Koerperstufe zu Punkten; Punkte fuer eine Marschstrecke (km) bei Erschoepfung 0..1
	MILSIMCORE_API int32 PhysicalLevelForPoints(TConstArrayView<FMilPhysicalLevel> Levels, float Points);
	MILSIMCORE_API float MarchPoints(const FMilPhysicalGain& Gain, float Km, float Fatigue);
}
