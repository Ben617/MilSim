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

	// Abstaende im Gefecht (Feindkontakt des obersten Verbandes, P4-M3): Faktor auf seitlichen und Tiefenabstand
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (ClampMin = "1", ClampMax = "4"))
	float ContactSpacingFactor = 1.5f;

	// Formationskapitel (F-M1): Fahrzeugformation (sonst Soldaten)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	bool bVehicleFormation = false;

	// Nur im Stand (360 Grad, verteilt): in Bewegung gilt MovingFormation, nach Ankunft wieder diese
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	bool bStationaryOnly = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation", meta = (Categories = "MilSim.Formation", EditCondition = "bStationaryOnly"))
	FGameplayTag MovingFormation;

	// Kurzer Hinweis fuer die Anzeige (z. B. "nur im Stand")
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Formation")
	FText Hint;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
