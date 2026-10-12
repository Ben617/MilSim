#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilOrgTemplate.generated.h"

class UMilOrgTemplate;
class UMilUnitDefinition;

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrgTemplateChild
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	TObjectPtr<const UMilOrgTemplate> Template;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template", meta = (ClampMin = "1"))
	int32 Count = 1;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrgTemplateUnitSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	TObjectPtr<const UMilUnitDefinition> Unit;

	// Rolle im Verband, z. B. MilSim.Role.Leader
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template", meta = (Categories = "MilSim.Role"))
	FGameplayTag Role;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template", meta = (ClampMin = "1"))
	int32 Count = 1;

	// Die erste Einheit dieses Slots wird Befehlshaber der Organisation
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	bool bIsCommander = false;
};

// Fahrzeug-Slot (P5-M2): Fahrzeuge der Organisation (von ihren Soldaten besetzt)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrgTemplateVehicleSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	TObjectPtr<const class UMilVehicleDefinition> Vehicle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template", meta = (ClampMin = "1"))
	int32 Count = 1;
};

// Bauplan einer Organisationseinheit: Ebene, eigene Einheiten und Unterverbaende.
// Groesse und Zusammensetzung jeder Ebene sind dadurch vollstaendig datengetrieben.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilOrgTemplate : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template", meta = (Categories = "MilSim.Echelon"))
	FGameplayTag Echelon;

	// Bezeichnung; Unterverbaende erhalten "<Index>. <DisplayName>"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	TArray<FMilOrgTemplateUnitSlot> Units;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	TArray<FMilOrgTemplateChild> Children;

	// Fahrzeuge der Organisation (P5-M2)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template")
	TArray<FMilOrgTemplateVehicleSlot> Vehicles;

	// Rolle des Verbandes in der Doktrin (E-M9), z. B. MilSim.OrgRole.FireSupport fuer den MG-Trupp; leer = allgemein
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template", meta = (Categories = "MilSim.OrgRole"))
	FGameplayTag DoctrineRole;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
