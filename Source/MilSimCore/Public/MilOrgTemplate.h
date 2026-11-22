#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilRealData.h"
#include "MilOrgTemplate.generated.h"

class UMilAirLoadout;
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

	// Rolle dieses Unterverbandes in der Doktrin des Elternverbandes (I-M1), ueberschreibt die des Templates; leer = die des Templates
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Template", meta = (Categories = "MilSim.OrgRole"))
	FGameplayTag DoctrineRole;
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

	// Gliederung einer Nation (Block E Realdaten): von einer generischen Gliederung abgeleitet, Typen ersetzt; leer = generisch
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real")
	FMilRealIdentity Real;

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

	// Gliederungen (Kapitel I, I-M1): Kurzbezeichnung (z. B. "PzKp"), Gattung (MilSim.Branch.*), Beschreibung, im Kraeftekatalog des Menues
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	FString ShortName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog", meta = (Categories = "MilSim.Branch"))
	FGameplayTag Branch;

	// Kapitel EA (EA-M1): Fenster der Einheitenauswahl (MilSim.Service.Army/AirForce/Navy/Space); leer = aus den
	// Fahrzeugen abgeleitet (MilSim::ForceSelect::ServiceOf)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog", meta = (Categories = "MilSim.Service"))
	FGameplayTag Service;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	bool bCatalog = false;

	// Fraktionsvorgabe fuer den Katalog (z. B. MilSim.Faction.Red fuer gegnerische Gliederungen); leer = beide
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog", meta = (Categories = "MilSim.Faction"))
	FGameplayTag CatalogFaction;

	// ND-M7: Kampfflugzeuge sind bis Phase 7 abstrakt (CONCEPT_AIR.md Paragraph 9). Gesetzt = der Verband wird nicht
	// aufgestellt, sondern fuellt beim Aufbau den Luftvorrat seiner Seite: je Flugzeug (Fahrzeuge der Gliederung,
	// rekursiv) so viele Einsaetze mit dieser Beladung.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport")
	TObjectPtr<const UMilAirLoadout> AirSupportLoadout;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport", meta = (ClampMin = "1"))
	int32 AirSupportMissionsPerAircraft = 1;

	// Verweildauer ueber dem Gefechtsfeld (Erdkampf, Jagdschutz); 0 = einmal wirken und abfliegen (Bomber)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport", meta = (ClampMin = "0", Units = "Seconds"))
	float AirSupportStationSeconds = 120.f;

	// Jagdschutz statt Waffeneinsatz gegen Bodenziele (C-M9)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AirSupport")
	bool bAirPatrol = false;

	bool IsAirSupport() const { return AirSupportLoadout != nullptr; }

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
