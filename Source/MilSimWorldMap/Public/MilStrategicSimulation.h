#pragma once

#include "CoreMinimal.h"
#include "MilStrategicLogistics.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicOperations.h"
#include "MilStrategicFreePlay.h"
#include "MilStrategicCampaign.h"
#include "MilWorldMapData.h"
#include "MilStrategicSimulation.generated.h"

UENUM(BlueprintType)
enum class EMilStrategicMovementState : uint8
{
	Idle,
	Moving,
	Blocked,
	Arrived
};

UENUM(BlueprintType)
enum class EMilStrategicAvailability : uint8
{
	Active,
	Reserve,
	Mobilizing,
	Unavailable
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicPersonnelState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Authorized = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Assigned = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Deployable = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Unavailable = 0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicPersonnelCategoryState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CategoryId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Authorized = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Assigned = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Deployable = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Wounded = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Unavailable = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 InTraining = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 ReplacementPending = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;

	bool Validate(FString* OutError = nullptr) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicPersonnelChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CategoryId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicPersonnelCategoryState PreviousState;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicPersonnelCategoryState NewState;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

UENUM(BlueprintType)
enum class EMilStrategicPersonnelAggregationMode : uint8
{
	SelectedOnly,
	LeafDescendants
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicPersonnelAggregate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicPersonnelCategoryState> Categories;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 IncludedFormationCount = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bComplete = false;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEquipmentState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CategoryId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Authorized = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Present = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Operational = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 InMaintenance = 0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEquipmentSystemState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SystemId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Authorized = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Present = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Operational = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Damaged = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 InMaintenance = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 AwaitingParts = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 ReplacementPending = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;

	bool Validate(FString* OutError = nullptr) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEquipmentChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SystemId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicEquipmentSystemState PreviousState;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicEquipmentSystemState NewState;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

UENUM(BlueprintType)
enum class EMilStrategicCapabilitySourceKind : uint8
{
	Personnel,
	Equipment
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicCapabilityValue
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") EMilStrategicCapabilityDimension Dimension = EMilStrategicCapabilityDimension::Mobility;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double RawValue = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double Value = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bClamped = false;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicCapabilityFactor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") EMilStrategicCapabilitySourceKind SourceKind = EMilStrategicCapabilitySourceKind::Personnel;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName SourceDefinitionId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") EMilStrategicCapabilityDimension Dimension = EMilStrategicCapabilityDimension::Mobility;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double Quantity = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double ValuePerUnit = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double Contribution = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicCapabilityResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bComplete = false;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicCapabilityValue> Values;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicCapabilityFactor> Factors;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicReadinessBaseState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bTrainingKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Training = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bExperienceKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Experience = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bMoraleKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Morale = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bCohesionKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Cohesion = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;

	bool Validate(FString* OutError = nullptr) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicReadinessChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicReadinessBaseState PreviousState;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicReadinessBaseState NewState;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

UENUM(BlueprintType)
enum class EMilStrategicUnitValueOperationType : uint8
{
	PersonnelIntegration,
	EquipmentIntegration,
	EquipmentRepair
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicUnitValueOperation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicUnitValueOperationType Type = EMilStrategicUnitValueOperationType::PersonnelIntegration;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DefinitionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Quantity = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicReadinessFactor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") EMilStrategicReadinessFactorType Factor = EMilStrategicReadinessFactorType::Training;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double Value = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double Weight = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicAdjustedCapabilityValue
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") EMilStrategicCapabilityDimension Dimension = EMilStrategicCapabilityDimension::Mobility;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double BaseValue = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bModifierKnown = false;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bComplete = false;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double Modifier = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double AdjustedValue = 0.0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicReadinessResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bValueKnown = false;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bComplete = false;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") double Value = 0.0;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicReadinessFactor> Factors;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicAdjustedCapabilityValue> AdjustedCapabilities;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationCondition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicPersonnelState Personnel;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicPersonnelCategoryState> PersonnelCategories;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicEquipmentState> Equipment;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicEquipmentSystemState> EquipmentSystems;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicReadinessBaseState ReadinessBase;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bReadinessKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Training = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Experience = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Morale = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Readiness = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicAvailability Availability = EMilStrategicAvailability::Active;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EarliestAvailability;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName LogisticsCapacityClass;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;

	bool Validate(FName FormationId, TArray<FString>& OutErrors) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicOrder
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DestinationNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilTransportMode Mode = EMilTransportMode::Road;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> RouteNodeIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SegmentIndex = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SegmentProgressKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime IssuedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ReservedFuelResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 ReservedFuelQuantity = 0;

	bool IsValid() const { return !DestinationNodeId.IsNone() && RouteNodeIds.Num() >= 2; }
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationDefinitionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName StructureDefinitionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName StateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicEchelon Echelon = EMilStrategicEchelon::Battalion;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilGeoCoordinate Position;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CurrentNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SpeedKph = 35.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicMovementState MovementState = EMilStrategicMovementState::Idle;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicOrder Order;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OperationalParentFormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicFormationCondition Condition;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicSubordinationChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OldParentFormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName NewParentFormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime Time;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName EventType;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Message;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicActorState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicControlMode ControlMode = EMilStrategicControlMode::Inactive;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActiveGoalProfileId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> PriorityGoalIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime NextPoliticalPlanningAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime NextLogisticsPlanningAt;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapSession
{
	GENERATED_BODY()

	static constexpr int32 LatestFormatVersion = 25;

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 FormatVersion = LatestFormatVersion;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName MapPackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString MapPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ForcePackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ForcePackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PoliticsPackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString PoliticsPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName LogisticsPackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString LogisticsPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName UnitValuesPackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString UnitValuesPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OperationsPackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString OperationsPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CurrentTime;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bPaused = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilFreePlaySessionContract FreePlay;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilCampaignSessionContract Campaign;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 StrategicStepRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicStepRecord> StrategicStepHistory;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilFreePlayStrategicAIDecision> FreePlayStrategicAIDecisions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilFrontLine> FrontLines;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicFrontSection> FrontSections;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicFrontSectionRevision> FrontSectionRevisions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicFrontAssignment> FrontAssignments;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicFrontAssignmentRevision> FrontAssignmentRevisions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicOperationOrder> OperationOrders;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicOperationOrderRevision> OperationOrderRevisions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicEngagement> Engagements;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicEngagementRevision> EngagementRevisions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattlePackageRecord> BattlePackages;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleReportRecord> BattleReports;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleReportApplication> BattleReportApplications;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilTerritorialClaim> TerritorialClaims;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilControlArea> ControlAreas;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilBoundaryRevision> BoundaryRevisions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilInfrastructureStatus> InfrastructureStates;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicActorState> ActorStates;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicFormation> Formations;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicSubordinationChange> SubordinationChanges;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicPersonnelChange> PersonnelChanges;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicEquipmentChange> EquipmentChanges;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicReadinessChange> ReadinessChanges;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicUnitValueOperation> UnitValueOperations;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicEvent> Events;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilDiplomaticRelationState> DiplomaticRelations;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilDiplomaticRelationChange> DiplomaticRelationChanges;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilDiplomaticAgreementState> DiplomaticAgreements;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilDiplomaticAgreementChange> DiplomaticAgreementChanges;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilPoliticalGoalState> PoliticalGoals;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilDiplomaticProposal> DiplomaticProposals;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilPoliticalEvent> PoliticalEvents;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilPoliticalAIDecision> PoliticalAIDecisions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicStockpileState> StrategicStockpiles;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicFormationSupplyState> FormationSupplyStates;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicResourceTransaction> ResourceTransactions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicSupplyDemandState> SupplyDemands;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicTransportPoolState> TransportPools;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicCapacityReservation> CapacityReservations;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicSupplyOrder> SupplyOrders;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicShipmentState> Shipments;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsDisruption> LogisticsDisruptions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsEvent> LogisticsEvents;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicProductionOrder> ProductionOrders;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicRestorationTask> RestorationTasks;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicLogisticsAIDecision> LogisticsAIDecisions;

	FDateTime GetCurrentTime() const { return CurrentTime; }
	void Initialize(const FMilWorldMapDocument& Map, int32 FormationCount = 12);
	void InitializeActorStates(const FMilStrategicForcePackage& Forces,
		EMilStrategicControlMode DefaultMode = EMilStrategicControlMode::Observer);
	void InitializeFormationsFromPackage(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces);
	void InitializePersonnelFromPackage(const FMilStrategicUnitValuesPackage& UnitValues);
	void InitializeEquipmentFromPackage(const FMilStrategicUnitValuesPackage& UnitValues);
	void InitializeReadinessFromPackage(const FMilStrategicUnitValuesPackage& UnitValues);
	void InitializePoliticsFromPackage(const FMilStrategicPoliticsPackage& Politics);
	void InitializeLogisticsFromPackage(const FMilStrategicLogisticsPackage& Logistics);
	void InitializeTransportPoolsFromPackage(const FMilStrategicLogisticsPackage& Logistics);
	bool InitializeRegionalPoliticalSlice(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		FString* OutError = nullptr);
	bool InitializeRegionalLogisticsSlice(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, FString* OutError = nullptr);
	int32 InitializeRegionalSlice(const FMilWorldMapDocument& Map, int32 FormationCount = 50,
		int32 MaximumOrders = 16);
	int32 IssuePilotOrders(const FMilWorldMapDocument& Map, int32 MaximumOrders);
	bool AddFictionalTrainingOverlay(const FMilWorldMapDocument& Map, FString* OutError = nullptr);
	bool Validate(const FMilWorldMapDocument& Map, TArray<FString>& OutErrors) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		TArray<FString>& OutErrors) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, TArray<FString>& OutErrors) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		TArray<FString>& OutErrors) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, TArray<FString>& OutErrors) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, const FMilStrategicOperationsPackage& Operations,
		TArray<FString>& OutErrors) const;
	bool ValidateLogisticsState(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, TArray<FString>& OutErrors) const;
	FMilStrategicStockpileState* FindStrategicStockpile(FName Id);
	const FMilStrategicStockpileState* FindStrategicStockpile(FName Id) const;
	FMilStrategicFormationSupplyState* FindFormationSupply(FName FormationId);
	const FMilStrategicFormationSupplyState* FindFormationSupply(FName FormationId) const;
	int64 GetResourceQuantity(EMilStrategicResourceContainerType ContainerType, FName ContainerId,
		FName ResourceId, bool bAvailableOnly = false) const;
	bool ReserveResource(const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FName RequestingActorId, EMilStrategicControlMode RequestingMode,
		EMilStrategicResourceContainerType ContainerType, FName ContainerId, FName ResourceId,
		int64 Quantity, const FString& Reason, FString* OutError = nullptr);
	bool ReleaseResourceReservation(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, EMilStrategicResourceContainerType ContainerType,
		FName ContainerId, FName ResourceId, int64 Quantity, const FString& Reason,
		FString* OutError = nullptr);
	bool TransferResource(const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FName RequestingActorId, EMilStrategicControlMode RequestingMode,
		EMilStrategicResourceContainerType SourceType, FName SourceId,
		EMilStrategicResourceContainerType DestinationType, FName DestinationId,
		FName ResourceId, int64 Quantity, const FString& Reason, FString* OutError = nullptr);
	bool CorrectResourceAmount(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, EMilStrategicResourceContainerType ContainerType,
		FName ContainerId, FName ResourceId, int64 NewQuantity, const FString& Reason,
		FString* OutError = nullptr);
	void RefreshSupplyDemands(const FMilStrategicLogisticsPackage& Logistics);
	bool ConsumeFormationResource(const FMilStrategicLogisticsPackage& Logistics, FName FormationId,
		FName ResourceId, int64 RequestedQuantity, bool bConsumeReserved, const FString& Reason);
	bool ConsumeStockpileResource(const FMilStrategicLogisticsPackage& Logistics, FName StockpileId,
		FName ResourceId, int64 RequestedQuantity, bool bConsumeReserved, const FString& Reason);
	bool ProduceStockpileResource(const FMilStrategicLogisticsPackage& Logistics, FName StockpileId,
		FName ResourceId, int64 Quantity, const FString& Reason);
	void ReleaseUnusedFormationFuel(const FMilStrategicLogisticsPackage& Logistics, FName FormationId,
		const FString& Reason);
	const FMilStrategicTransportPoolState* FindTransportPool(FName Id) const;
	FMilStrategicSupplyOrder* FindSupplyOrder(FName Id);
	const FMilStrategicSupplyOrder* FindSupplyOrder(FName Id) const;
	FMilStrategicShipmentState* FindShipment(FName Id);
	const FMilStrategicShipmentState* FindShipment(FName Id) const;
	bool CreateSupplyOrder(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		FName ActorId, EMilStrategicControlMode RequestingMode, FName OrderId,
		EMilStrategicResourceContainerType SourceType, FName SourceId,
		EMilStrategicResourceContainerType DestinationType, FName DestinationId,
		const TArray<FMilStrategicResourceAmount>& Resources, const TArray<EMilTransportMode>& AllowedModes,
		double Priority, const FDateTime& DesiredArrival, int32 RequiredGaugeMm, int32 MaximumTransfers,
		const FString& Reason, FString* OutError = nullptr);
	bool CancelSupplyOrder(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, FName ActorId,
		EMilStrategicControlMode RequestingMode, FName OrderId, const FString& Reason,
		FString* OutError = nullptr);
	bool ApplyLogisticsDisruption(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName DisruptionId, FName LinkId,
		const FDateTime& StartsAt, const FDateTime& EndsAt, double CapacityFactor,
		double SpeedFactor, double CargoLossFraction, const FString& Reason,
		FString* OutError = nullptr);
	bool SetLogisticsDisruptionActive(const FMilStrategicForcePackage& Forces,
		FName RequestingActorId, EMilStrategicControlMode RequestingMode,
		FName DisruptionId, bool bActive, const FString& Reason, FString* OutError = nullptr);
	bool LoseShipmentCargo(const FMilStrategicLogisticsPackage& Logistics,
		FName ShipmentId, double LossFraction, const FString& Reason,
		TArray<FMilStrategicResourceAmount>* OutLosses = nullptr);
	bool RerouteShipment(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		FName ShipmentId, const FString& Reason, FString* OutError = nullptr);
	void AdvanceShipments(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		double Hours);
	bool ValidateTransportLifecycleState(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		TArray<FString>& OutErrors) const;
	FMilStrategicProductionOrder* FindProductionOrder(FName Id);
	const FMilStrategicProductionOrder* FindProductionOrder(FName Id) const;
	FMilStrategicRestorationTask* FindRestorationTask(FName Id);
	const FMilStrategicRestorationTask* FindRestorationTask(FName Id) const;
	bool CreateProductionOrder(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FName ActorId, EMilStrategicControlMode RequestingMode, FName OrderId,
		FName SiteId, FName RecipeId, int32 RequestedBatches, const FString& Reason,
		FString* OutError = nullptr);
	bool SetProductionOrderActive(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, FName ActorId,
		EMilStrategicControlMode RequestingMode, FName OrderId, bool bActive,
		const FString& Reason, FString* OutError = nullptr);
	bool CreateRestorationTask(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		FName ActorId, EMilStrategicControlMode RequestingMode, FName TaskId,
		FName SiteId, FName ObjectId, bool bTransportLink, double TargetCapacityFactor,
		int32 RequiredWorkHours, const FString& Reason, FString* OutError = nullptr);
	bool SetRestorationTaskActive(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, FName ActorId,
		EMilStrategicControlMode RequestingMode, FName TaskId, bool bActive,
		const FString& Reason, FString* OutError = nullptr);
	void AdvanceLogisticsFacilities(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		double Hours);
	bool ValidateLogisticsFacilityState(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		TArray<FString>& OutErrors) const;
	bool PlanLogisticsAIDecision(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, FName ActorId, int32 Seed,
		FMilStrategicLogisticsAIDecision& OutDecision, FString* OutError = nullptr) const;
	int32 RunLogisticsAI(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		int32 Seed = 0, int32 MaximumDecisions = 12);
	bool ValidateLogisticsAIState(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		TArray<FString>& OutErrors) const;
	bool PlanLogisticsRoute(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicLogisticsRouteRequest& Request, FMilStrategicLogisticsRouteResult& OutRoute,
		FString* OutError = nullptr) const;
	bool ReserveLogisticsRoute(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicLogisticsRouteRequest& Request, FMilStrategicLogisticsRouteResult& OutRoute,
		FString* OutError = nullptr);
	int32 ReserveLogisticsRoutes(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const TArray<FMilStrategicLogisticsRouteRequest>& Requests,
		TArray<FMilStrategicLogisticsRouteResult>& OutRoutes, TArray<FString>& OutErrors);
	bool ReleaseCapacityReservations(FName RequestId, const FString& Reason);
	bool ValidateTransportCapacityState(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		TArray<FString>& OutErrors) const;
	FMilStrategicFormation* FindFormation(FName Id);
	const FMilStrategicFormation* FindFormation(FName Id) const;
	FMilStrategicPersonnelCategoryState* FindPersonnelCategoryState(FName FormationId, FName CategoryId);
	const FMilStrategicPersonnelCategoryState* FindPersonnelCategoryState(FName FormationId, FName CategoryId) const;
	bool UpdatePersonnelCategory(const FMilStrategicForcePackage& Forces,
		const FMilStrategicUnitValuesPackage& UnitValues, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName FormationId,
		const FMilStrategicPersonnelCategoryState& DesiredState, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	FMilStrategicPersonnelAggregate BuildPersonnelAggregate(const FMilStrategicForcePackage& Forces,
		const FMilStrategicUnitValuesPackage& UnitValues, FName RootFormationId,
		EMilStrategicPersonnelAggregationMode Mode) const;
	FMilStrategicEquipmentSystemState* FindEquipmentSystemState(FName FormationId, FName SystemId);
	const FMilStrategicEquipmentSystemState* FindEquipmentSystemState(FName FormationId, FName SystemId) const;
	bool UpdateEquipmentSystem(const FMilStrategicForcePackage& Forces,
		const FMilStrategicUnitValuesPackage& UnitValues, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName FormationId,
		const FMilStrategicEquipmentSystemState& DesiredState, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	bool DeriveCapabilities(const FMilStrategicUnitValuesPackage& UnitValues, FName FormationId,
		FMilStrategicCapabilityResult& OutResult, FString* OutError = nullptr) const;
	bool UpdateReadinessBase(const FMilStrategicForcePackage& Forces,
		const FMilStrategicUnitValuesPackage& UnitValues, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName FormationId,
		const FMilStrategicReadinessBaseState& DesiredState, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	bool DeriveReadiness(const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, FName FormationId,
		FMilStrategicReadinessResult& OutResult, FString* OutError = nullptr) const;
	bool IntegratePersonnelReplacement(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FName OperationId, FName RequestingActorId, EMilStrategicControlMode RequestingMode,
		FName FormationId, FName CategoryId, int32 Quantity, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	bool IntegrateEquipmentReplacement(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FName OperationId, FName RequestingActorId, EMilStrategicControlMode RequestingMode,
		FName FormationId, FName SystemId, int32 Quantity, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	bool RepairEquipmentSystems(const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FName OperationId, FName RequestingActorId, EMilStrategicControlMode RequestingMode,
		FName FormationId, FName SystemId, int32 Quantity, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	FMilStrategicActorState* FindActorState(FName Id);
	const FMilStrategicActorState* FindActorState(FName Id) const;
	FMilDiplomaticRelationState* FindDiplomaticRelation(FName ActorAId, FName ActorBId);
	const FMilDiplomaticRelationState* FindDiplomaticRelation(FName ActorAId, FName ActorBId) const;
	bool UpdateDiplomaticRelation(const FMilStrategicForcePackage& Forces, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName OtherActorId,
		EMilDiplomaticFormalState NewFormalState, EMilDiplomaticAttitude NewAttitude,
		bool bNewMetricsKnown, double NewTrust, double NewTension, double NewThreat,
		const FString& Reason, FString* OutError = nullptr);
	bool ActivateDiplomaticAgreement(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName AgreementId,
		FName TemplateId, const TArray<FName>& SignatoryActorIds,
		const TArray<FMilStrategicAccessClause>& AccessClauses, const FDateTime& EndsAt,
		const FString& Reason, FString* OutError = nullptr);
	bool TerminateDiplomaticAgreement(const FMilStrategicForcePackage& Forces, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName AgreementId, const FString& Reason,
		FString* OutError = nullptr);
	bool CanActorAccessInfrastructure(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		FName ActorId, FName ObjectId,
		bool bTransportLink, EMilTransportMode TransportMode, FName* OutAgreementId = nullptr) const;
	bool SetPoliticalGoal(const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName GoalId, EMilPoliticalGoalType Type,
		FName TargetActorId, double Priority, double Progress, const FDateTime& DueAt,
		const FString& Reason, FString* OutError = nullptr);
	bool CreateDiplomaticProposal(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		FName SenderActorId, EMilStrategicControlMode RequestingMode, FName ProposalId,
		const TArray<FName>& RecipientActorIds, FName AgreementTemplateId,
		const TArray<FMilStrategicAccessClause>& AccessClauses, const FDateTime& ExpiresAt,
		const FString& Reason, FString* OutError = nullptr);
	bool RespondDiplomaticProposal(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		FName RespondingActorId, EMilStrategicControlMode RequestingMode, FName ProposalId,
		bool bAccept, const FString& Reason, FString* OutError = nullptr);
	bool DeclareWar(const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName OtherActorId,
		const FString& Reason, FString* OutError = nullptr);
	bool PlanPoliticalAIDecision(const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, FName ActorId, int32 Seed,
		FMilPoliticalAIDecision& OutDecision, FString* OutError = nullptr) const;
	int32 RunPoliticalAI(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		int32 Seed = 0, int32 MaximumDecisions = 12);
	bool SetActorControlMode(const FMilStrategicForcePackage& Forces, FName ActorId,
		EMilStrategicControlMode Mode, const FString& Reason, FString* OutError = nullptr);
	TArray<FName> GetControlledInfrastructureIds(const FMilStrategicForcePackage& Forces,
		FName ActorId, bool bTransportLinks) const;
	bool UpdateFormationCondition(FName FormationId, const FMilStrategicFormationCondition& NewCondition,
		const FString& Reason, FString* OutError = nullptr);
	bool SetOperationalParent(const FMilStrategicForcePackage& Forces, FName FormationId,
		FName ParentFormationId, const FString& Reason, FString* OutError = nullptr);
	bool CanControlFormation(const FMilStrategicForcePackage& Forces, FName FormationId,
		EMilStrategicControlMode RequestingMode) const;
	bool IssueControlledMove(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		FName FormationId, FName DestinationNodeId, EMilTransportMode Mode,
		EMilStrategicControlMode RequestingMode, FString* OutError = nullptr);
	bool IssueControlledMove(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicLogisticsPackage& Logistics, FName FormationId, FName DestinationNodeId,
		EMilTransportMode Mode, EMilStrategicControlMode RequestingMode, FString* OutError = nullptr);
	int32 IssueTechnicalActorOrders(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		FName ActorId, const TArray<FName>& GoalNodeIds, int32 MaximumOrders, int32 Seed = 0);
	bool IssueMove(const FMilWorldMapDocument& Map, FName FormationId, FName DestinationNodeId,
		EMilTransportMode Mode, FString* OutError = nullptr);
	void AdvanceHours(const FMilWorldMapDocument& Map, double Hours);
	void AdvanceHours(const FMilWorldMapDocument& Map, const FMilStrategicLogisticsPackage& Logistics,
		double Hours);
	void AdvanceHours(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		double Hours);
	const FMilControlArea* FindControlAt(const FMilGeoCoordinate& Position) const;
	TArray<const FMilTerritorialClaim*> FindClaimsAt(const FMilGeoCoordinate& Position) const;
	bool MoveControlPoint(FName ControlAreaId, int32 PolygonIndex, int32 PointIndex,
		const FMilGeoCoordinate& NewPosition, const FString& Reason);
	bool MoveFrontPoint(FName FrontId, int32 PointIndex, const FMilGeoCoordinate& NewPosition,
		const FString& Reason);
	int32 RebuildFrontSections(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicOperationsPackage& Operations, const FString& Reason,
		FString* OutError = nullptr);
	FMilStrategicFrontAssignment* FindFrontAssignment(FName Id);
	const FMilStrategicFrontAssignment* FindFrontAssignment(FName Id) const;
	FMilStrategicOperationOrder* FindOperationOrder(FName Id);
	const FMilStrategicOperationOrder* FindOperationOrder(FName Id) const;
	bool SetFrontAssignment(const FMilStrategicForcePackage& Forces,
		const FMilStrategicOperationsPackage& Operations, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, FName AssignmentId, FName SectionId,
		FName FormationId, EMilStrategicFrontAssignmentRole Role, double CommittedFraction,
		const FDateTime& ReadyAt, const FDateTime& ExpectedReleaseAt, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	bool CancelFrontAssignment(const FMilStrategicForcePackage& Forces,
		FName RequestingActorId, EMilStrategicControlMode RequestingMode,
		FName AssignmentId, int32 ExpectedRevision, const FString& Reason,
		FString* OutError = nullptr);
	bool SetOperationOrder(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicOperationsPackage& Operations, FName RequestingActorId,
		EMilStrategicControlMode RequestingMode, const FMilStrategicOperationOrder& DesiredOrder,
		int32 ExpectedRevision, const FString& Reason, FString* OutError = nullptr);
	bool TransitionOperationOrder(const FMilStrategicForcePackage& Forces,
		FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName OrderId,
		EMilStrategicOperationOrderStatus NewStatus, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	FMilStrategicEngagement* FindEngagement(FName Id);
	const FMilStrategicEngagement* FindEngagement(FName Id) const;
	int32 RebuildEngagementCandidates(const FMilStrategicForcePackage& Forces,
		const FMilStrategicOperationsPackage& Operations, const FString& Reason,
		FString* OutError = nullptr);
	bool DecideEngagementResolution(const FMilStrategicForcePackage& Forces,
		FName RequestingActorId, EMilStrategicControlMode RequestingMode, FName EngagementId,
		EMilStrategicBattleResolutionMode ResolutionMode, int32 ExpectedRevision,
		const FString& Reason, FString* OutError = nullptr);
	FMilStrategicBattlePackageRecord* FindBattlePackage(FName Id);
	const FMilStrategicBattlePackageRecord* FindBattlePackage(FName Id) const;
	bool MaterializeBattlePackage(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, FName EngagementId,
		int32 ExpectedEngagementRevision, const FString& Reason,
		FMilStrategicBattlePackageRecord& OutPackage, FString* OutError = nullptr);
	bool BuildBattleTransitionRequest(FName BattlePackageId,
		FMilStrategicBattleTransitionRequest& OutRequest, FString* OutError = nullptr) const;
	FMilStrategicBattleReportRecord* FindBattleReport(FName Id);
	const FMilStrategicBattleReportRecord* FindBattleReport(FName Id) const;
	bool ResolveBattlePackage(const FMilStrategicOperationsPackage& Operations,
		FName BattlePackageId, FMilStrategicBattleReportRecord& OutReport,
		FString* OutError = nullptr);
	bool ImportBattleReport(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations,
		const FMilStrategicBattleReportRecord& Report, FString* OutError = nullptr);
	bool ApplyBattleReport(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, FName ApplicationId,
		FName BattleReportId, const FString& Reason,
		FMilStrategicBattleReportApplication& OutApplication, FString* OutError = nullptr);
	FMilInfrastructureStatus* FindInfrastructureStatus(FName ObjectId, bool bTransportLink);
	const FMilInfrastructureStatus* FindInfrastructureStatus(FName ObjectId, bool bTransportLink) const;
	bool SetInfrastructureCondition(const FMilWorldMapDocument& Map, FName ObjectId, bool bTransportLink,
		EMilInfrastructureCondition Condition, double RemainingCapacityFactor, double RestorationHours,
		const FString& Reason, FName ControllerStateId = NAME_None);
	bool MigrateToLatest(const FMilWorldMapDocument& Map, FString* OutError = nullptr);
	bool MigrateToLatest(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage* Forces,
		FString* OutError = nullptr, const FMilStrategicPoliticsPackage* Politics = nullptr,
		const FMilStrategicLogisticsPackage* Logistics = nullptr,
		const FMilStrategicUnitValuesPackage* UnitValues = nullptr,
		const FMilStrategicOperationsPackage* Operations = nullptr);
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, FMilWorldMapSession& OutSession,
		FString* OutError = nullptr);
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, FMilWorldMapSession& OutSession,
		FString* OutError = nullptr);
	bool SaveJsonFile(const FString& Filename, FString* OutError = nullptr) const;
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, FMilWorldMapSession& OutSession,
		FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FMilWorldMapSession& OutSession, FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, FMilWorldMapSession& OutSession,
		FString* OutError = nullptr);
};

MILSIMWORLDMAP_API FString LexToString(EMilStrategicMovementState State);
MILSIMWORLDMAP_API FString MilStrategicSymbolModifier(EMilStrategicEchelon Echelon);
