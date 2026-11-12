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

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicUnitValuesPackage
{
	GENERATED_BODY()

	static constexpr int32 LatestFormatVersion = 1;

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 FormatVersion = LatestFormatVersion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString PackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ReferenceDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName MapPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleMapRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ForcePackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleForceRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName LogisticsPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleLogisticsRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapIdAlias> IdAliases;

	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, TArray<FString>& OutErrors) const;
	FName ResolveAlias(FName Id) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FMilStrategicUnitValuesPackage& OutPackage, TArray<FString>& OutErrors);
	bool SaveJsonFile(const FString& Filename, FString* OutError = nullptr) const;
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FMilStrategicUnitValuesPackage& OutPackage, TArray<FString>& OutErrors);
};
