#pragma once

#include "CoreMinimal.h"
#include "MilStrategicForces.h"
#include "MilStrategicLogistics.generated.h"

UENUM(BlueprintType)
enum class EMilStrategicResourceCategory : uint8
{
	Personnel,
	Ammunition,
	Fuel,
	SpareParts,
	Medical,
	Equipment,
	Construction,
	GeneralSupply
};

UENUM(BlueprintType)
enum class EMilStrategicResourceContainerType : uint8
{
	Stockpile,
	Formation,
	Shipment
};

UENUM(BlueprintType)
enum class EMilStrategicResourceTransactionType : uint8
{
	Reserve,
	Release,
	TransferOut,
	TransferIn,
	Correction,
	Consumption,
	Loss,
	Production
};

UENUM(BlueprintType)
enum class EMilStrategicSupplyLevel : uint8
{
	Unknown,
	Sufficient,
	Low,
	Critical,
	Depleted
};

UENUM(BlueprintType)
enum class EMilStrategicSupplyOrderStatus : uint8
{
	Reserved,
	InTransit,
	Delivered,
	Suspended,
	Cancelled,
	Lost
};

UENUM(BlueprintType)
enum class EMilStrategicShipmentStatus : uint8
{
	Reserved,
	InTransit,
	WaitingForTransfer,
	Delivered,
	Suspended,
	Cancelled,
	Lost
};

UENUM(BlueprintType)
enum class EMilStrategicLogisticsSiteCapability : uint8
{
	Depot,
	Transfer,
	Production,
	Medical,
	Repair
};

UENUM(BlueprintType)
enum class EMilStrategicProductionOrderStatus : uint8
{
	Active,
	Paused,
	Completed,
	Cancelled
};

UENUM(BlueprintType)
enum class EMilStrategicRestorationTaskStatus : uint8
{
	Active,
	Paused,
	Completed,
	Cancelled
};

UENUM(BlueprintType)
enum class EMilStrategicLogisticsAIDecisionType : uint8
{
	NoAction,
	SupplyOrder,
	ProductionOrder,
	RestorationTask
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicResourceAmount
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 Quantity = 0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicResourceDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicResourceCategory Category = EMilStrategicResourceCategory::GeneralSupply;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString SmallestUnitName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double KilogramsPerUnit = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double CubicMetersPerUnit = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName TacticalSupplyTag;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsProfileEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 TargetQuantity = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 MinimumQuantity = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 CriticalQuantity = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 ReserveConsumptionPerHour = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 StationaryConsumptionPerHour = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 MovingConsumptionPerHour = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 ConsumptionPerKilometer = 0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsProfileDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsProfileEntry> Resources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicCapacityProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilTransportMode Mode = EMilTransportMode::Road;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double KilogramsPerCapacityUnit = 1000.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double CubicMetersPerCapacityUnit = 2.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double TransferHours = 1.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicTransportPoolSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName OwnerActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName HomeNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilTransportMode Mode = EMilTransportMode::Road;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 CapacityKilogramsPerHour = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 CapacityCubicMetersPerHour = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicStockpileSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName NodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName OwnerActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bAmountsKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> Amounts;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 CapacityKilograms = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 CapacityCubicMeters = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationSupplySeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ProfileId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bAmountsKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> Amounts;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsSiteDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName NodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName OwnerActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName StockpileId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilStrategicLogisticsSiteCapability> Capabilities;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 ProductionSlots = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RepairWorkHoursPerHour = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> RepairMaterialsPerWorkHour;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicProductionRecipe
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> Inputs;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> Outputs;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double CycleHours = 1.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 MaximumBatchesPerOrder = 1;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilStrategicLogisticsSiteCapability> RequiredCapabilities;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsPackage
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
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceDefinition> ResourceDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsProfileDefinition> LogisticsProfiles;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicCapacityProfile> CapacityProfiles;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicTransportPoolSeed> TransportPoolSeeds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicStockpileSeed> StockpileSeeds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicFormationSupplySeed> FormationSupplySeeds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsSiteDefinition> SiteDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicProductionRecipe> ProductionRecipes;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapIdAlias> IdAliases;

	FName ResolveAlias(FName Id) const;
	const FMilStrategicResourceDefinition* FindResource(FName Id) const;
	const FMilStrategicLogisticsProfileDefinition* FindProfile(FName Id) const;
	const FMilStrategicCapacityProfile* FindCapacityProfile(EMilTransportMode Mode) const;
	const FMilStrategicLogisticsSiteDefinition* FindSite(FName Id) const;
	const FMilStrategicProductionRecipe* FindProductionRecipe(FName Id) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		TArray<FString>& OutErrors) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, FMilStrategicLogisticsPackage& OutPackage,
		TArray<FString>& OutErrors);
	bool SaveJsonFile(const FString& Filename, FString* OutError = nullptr) const;
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, FMilStrategicLogisticsPackage& OutPackage,
		TArray<FString>& OutErrors);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicResourceInventoryState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bAmountsKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> Amounts;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> ReservedAmounts;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicStockpileState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName NodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OwnerActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 CapacityKilograms = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 CapacityCubicMeters = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicResourceInventoryState Inventory;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationSupplyState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ProfileId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Priority = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicSupplyLevel SupplyLevel = EMilStrategicSupplyLevel::Unknown;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double LogisticalReadiness = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double EnduranceHours = -1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime SupplyStatusUpdatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicResourceInventoryState Inventory;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicSupplyDemandState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 RequiredQuantity = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Priority = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicSupplyLevel SupplyLevel = EMilStrategicSupplyLevel::Unknown;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double HoursOfSupply = -1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime UpdatedAt;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicTransportPoolState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OwnerActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName HomeNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilTransportMode Mode = EMilTransportMode::Road;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 CapacityKilogramsPerHour = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 CapacityCubicMetersPerHour = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bAvailable = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicCapacityReservation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName LinkId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PoolId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilTransportMode Mode = EMilTransportMode::Road;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime WindowStart;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime WindowEnd;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 ReservedKilograms = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 ReservedCubicMeters = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Priority = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime RequestedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bActive = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsRouteRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName RequestId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FromNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ToNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilTransportMode> AllowedModes;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 CargoKilograms = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int64 CargoCubicMeters = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime DepartureTime;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RequiredGaugeMm = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 MaximumTransfers = 2;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Priority = 0.5;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime RequestedAt;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsRouteLeg
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName LinkId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FromNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ToNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilTransportMode Mode = EMilTransportMode::Road;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PoolId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime StartsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double LengthKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double TravelHours = 0.0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsRouteResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> NodeIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsRouteLeg> Legs;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> AgreementIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double LengthKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double TravelHours = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 TransferCount = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EstimatedArrival;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString FailureReason;

	bool IsValid() const { return FailureReason.IsEmpty() && NodeIds.Num() >= 2 && !Legs.IsEmpty(); }
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicSupplyOrder
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicResourceContainerType SourceType = EMilStrategicResourceContainerType::Stockpile;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicResourceContainerType DestinationType = EMilStrategicResourceContainerType::Formation;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DestinationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> Resources;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<EMilTransportMode> AllowedModes;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 RequiredGaugeMm = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 MaximumTransfers = 2;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Priority = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime DesiredArrival;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicSupplyOrderStatus Status = EMilStrategicSupplyOrderStatus::Reserved;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ShipmentId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CreatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicShipmentState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OrderId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicResourceContainerType SourceType = EMilStrategicResourceContainerType::Stockpile;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicResourceContainerType DestinationType = EMilStrategicResourceContainerType::Formation;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DestinationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CapacityRequestId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsRouteLeg> RouteLegs;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CurrentNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DestinationNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 CurrentLegIndex = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double LegProgressHours = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime WaitingUntil;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EstimatedArrival;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime DepartedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime DeliveredAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicShipmentStatus Status = EMilStrategicShipmentStatus::Reserved;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicResourceInventoryState Cargo;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsDisruption
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName LinkId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime StartsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double CapacityFactor = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SpeedFactor = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double CargoLossFraction = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bActive = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> AffectedShipmentIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName EventType;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OrderId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ShipmentId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DisruptionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RelatedObjectId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceAmount> ResourceDeltas;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime Time;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicProductionOrder
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SiteId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RecipeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName StockpileId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 RequestedBatches = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 CompletedBatches = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double ProgressHours = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bInputsReservedForCurrentBatch = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bManuallyPaused = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicProductionOrderStatus Status = EMilStrategicProductionOrderStatus::Active;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CreatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicRestorationTask
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SiteId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName StockpileId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ObjectId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bTransportLink = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double StartingCapacityFactor = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double TargetCapacityFactor = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 RequiredWorkHours = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 CompletedWorkHours = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bManuallyPaused = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicRestorationTaskStatus Status = EMilStrategicRestorationTaskStatus::Active;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CreatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsAIFactor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Value = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLogisticsAIDecision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicLogisticsAIDecisionType Type = EMilStrategicLogisticsAIDecisionType::NoAction;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DemandId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SourceStockpileId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DestinationFormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 Quantity = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SiteId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RecipeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName InfrastructureObjectId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bTransportLink = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double TargetCapacityFactor = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Score = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsAIFactor> Factors;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bExecutable = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bExecuted = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime PlannedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString FailureReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicResourceTransaction
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicResourceTransactionType Type = EMilStrategicResourceTransactionType::Correction;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicResourceContainerType ContainerType = EMilStrategicResourceContainerType::Stockpile;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ContainerId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 PreviousQuantity = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 NewQuantity = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 PreviousReservedQuantity = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 NewReservedQuantity = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RelatedTransactionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

MILSIMWORLDMAP_API FString LexToString(EMilStrategicResourceCategory Category);
MILSIMWORLDMAP_API FString LexToString(EMilStrategicSupplyLevel Level);
