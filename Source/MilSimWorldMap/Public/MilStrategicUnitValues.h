#pragma once

#include "CoreMinimal.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicUnitValues.generated.h"

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFactMetadata
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString AsOfDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bValueKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Minimum = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double BestEstimate = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Maximum = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DerivationNote;

	bool Validate(const TSet<FName>& SourceIds, FString* OutError = nullptr) const;
};

UENUM(BlueprintType)
enum class EMilStrategicCapabilityDimension : uint8
{
	Mobility,
	DirectFireSoft,
	DirectFireHard,
	IndirectFire,
	Protection,
	Reconnaissance,
	AirDefense,
	Engineering,
	LogisticsSupport,
	MedicalSupport,
	CommandAndControl
};

UENUM(BlueprintType)
enum class EMilStrategicReadinessFactorType : uint8
{
	Training,
	Experience,
	Morale,
	Cohesion,
	Personnel,
	Equipment,
	Logistics,
	CommandAndControl
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicCapabilityContribution
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicCapabilityDimension Dimension = EMilStrategicCapabilityDimension::Mobility;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double ValuePerUnit = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicPersonnelCategoryDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ReplacementResourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 PersonnelPerContributionUnit = 100;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicCapabilityContribution> CapabilityContributions;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicPersonnelCategorySeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName CategoryId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Authorized = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Assigned = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Deployable = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Wounded = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Unavailable = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 InTraining = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 ReplacementPending = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FMilStrategicFactMetadata Metadata;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationPersonnelSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicPersonnelCategorySeed> Categories;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEquipmentCategoryDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEquipmentSystemDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName CategoryId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString VariantName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName TacticalDefinitionId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ReplacementResourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName RepairResourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 CrewRequired = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RepairPartsPerSystem = 1;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicCapabilityContribution> CapabilityContributions;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEquipmentSystemSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SystemId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Authorized = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Present = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Operational = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Damaged = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 InMaintenance = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 AwaitingParts = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 ReplacementPending = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FMilStrategicFactMetadata Metadata;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationEquipmentSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicEquipmentSystemSeed> Systems;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicReadinessFactorDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicReadinessFactorType Factor = EMilStrategicReadinessFactorType::Training;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double OverallWeight = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double ReferenceValue = 1.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilStrategicCapabilityDimension> AffectedDimensions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicReadinessBaseSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bTrainingKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Training = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bExperienceKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Experience = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bMoraleKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Morale = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bCohesionKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Cohesion = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FMilStrategicFactMetadata Metadata;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicUnitValuesPackage
{
	GENERATED_BODY()

	static constexpr int32 LatestFormatVersion = 1;

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 FormatVersion = LatestFormatVersion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString PackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatiblePackageRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ReferenceDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName MapPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleMapRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ForcePackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleForceRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName LogisticsPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleLogisticsRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapIdAlias> IdAliases;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicPersonnelCategoryDefinition> PersonnelCategoryDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicFormationPersonnelSeed> FormationPersonnelSeeds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicEquipmentCategoryDefinition> EquipmentCategoryDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicEquipmentSystemDefinition> EquipmentSystemDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicFormationEquipmentSeed> FormationEquipmentSeeds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicReadinessFactorDefinition> ReadinessFactorDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicReadinessBaseSeed> FormationReadinessSeeds;

	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, TArray<FString>& OutErrors) const;
	FName ResolveAlias(FName Id) const;
	const FMilStrategicPersonnelCategoryDefinition* FindPersonnelCategory(FName Id) const;
	const FMilStrategicFormationPersonnelSeed* FindPersonnelSeed(FName FormationId) const;
	const FMilStrategicEquipmentCategoryDefinition* FindEquipmentCategory(FName Id) const;
	const FMilStrategicEquipmentSystemDefinition* FindEquipmentSystem(FName Id) const;
	const FMilStrategicFormationEquipmentSeed* FindEquipmentSeed(FName FormationId) const;
	const FMilStrategicReadinessFactorDefinition* FindReadinessFactor(EMilStrategicReadinessFactorType Factor) const;
	const FMilStrategicReadinessBaseSeed* FindReadinessSeed(FName FormationId) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FMilStrategicUnitValuesPackage& OutPackage, TArray<FString>& OutErrors);
	bool SaveJsonFile(const FString& Filename, FString* OutError = nullptr) const;
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FMilStrategicUnitValuesPackage& OutPackage, TArray<FString>& OutErrors);
};
