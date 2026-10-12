#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilOrganizationModel.h"
#include "MilEchelonDefinition.generated.h"

// Beschreibt eine Hierarchieebene (Trupp, Gruppe, Zug, ...). Groessen stehen nicht hier,
// sondern in den Organisations-Templates; hier nur Bezeichnung, Rangfolge und erlaubte Unterebenen.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilEchelonDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon", meta = (Categories = "MilSim.Echelon"))
	FGameplayTag EchelonTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon")
	FText ShortName;

	// Sortierung in UI und Ebenenwechsel: groesser = hoehere Ebene
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon")
	int32 Rank = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon", meta = (Categories = "MilSim.Echelon"))
	FGameplayTagContainer AllowedChildEchelons;

	// Formation, die Verbaende dieser Ebene ohne eigene Vorgabe einnehmen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon", meta = (Categories = "MilSim.Formation"))
	FGameplayTag DefaultFormation;

	// Formationskatalog (F-M1): erlaubte Formationen der Soldaten bzw. der Fahrzeuge dieser Ebene, Reihenfolge = Tasten/Anzeige.
	// Leer = alle (unkonfiguriert).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon", meta = (Categories = "MilSim.Formation"))
	TArray<FGameplayTag> AllowedFormations;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon", meta = (Categories = "MilSim.Formation"))
	TArray<FGameplayTag> AllowedVehicleFormations;

	// Fahrzeugformation ohne eigene Vorgabe (F-M4)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Echelon", meta = (Categories = "MilSim.Formation"))
	FGameplayTag DefaultVehicleFormation;

	bool AllowsFormation(const FGameplayTag& Formation, bool bVehicle) const
	{
		const TArray<FGameplayTag>& Allowed = bVehicle ? AllowedVehicleFormations : AllowedFormations;
		return Allowed.IsEmpty() || Allowed.Contains(Formation);
	}

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	// Baut die Regeln fuer FMilOrganizationModel aus einer Menge von Definitionen
	static FMilEchelonRules BuildRules(TConstArrayView<const UMilEchelonDefinition*> Definitions);
};
