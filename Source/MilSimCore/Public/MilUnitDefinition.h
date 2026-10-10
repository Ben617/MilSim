#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilUnitDefinition.generated.h"

// Simulationsrelevante Werte eines Einheitentyps. Bewusst als eigenes Struct:
// wird in Phase 3 1:1 zu einem Mass-Const-Shared-Fragment.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitStats
{
	GENERATED_BODY()

	// Normale Marschgeschwindigkeit in cm/s
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MoveSpeed = 150.f;

	// Geschwindigkeit fuer "schnell bewegen" in cm/s
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float FastMoveSpeed = 350.f;

	// Radius fuer Auswahl, Abstand und Formation in cm
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1", Units = "Centimeters"))
	float Radius = 40.f;
};

// Datengetriebene Definition eines Einheitentyps (Soldat, spaeter Fahrzeug).
// Darstellung (Mesh/Actor-Klasse) folgt in M2 getrennt von den Simulationswerten.
UCLASS(BlueprintType, Const)
class MILSIMCORE_API UMilUnitDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit")
	FText DisplayName;

	// z. B. MilSim.UnitCategory.Infantry
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit", meta = (Categories = "MilSim.UnitCategory"))
	FGameplayTagContainer CategoryTags;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit")
	FMilUnitStats Stats;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
