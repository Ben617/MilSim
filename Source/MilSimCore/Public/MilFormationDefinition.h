#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilFormationLayout.h"
#include "MilFormationDefinition.generated.h"

// Datengetriebene Formation (Linie, Kolonne, Keil, Block, ...). Verbaende referenzieren sie ueber ihren Tag.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilFormationDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	// z. B. MilSim.Formation.Wedge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (Categories = "MilSim.Formation"))
	FGameplayTag FormationTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	FMilFormationParams Params;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
