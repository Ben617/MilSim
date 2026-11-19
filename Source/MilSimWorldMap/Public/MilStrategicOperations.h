#pragma once

#include "CoreMinimal.h"
#include "MilStrategicPolitics.h"
#include "MilStrategicUnitValues.h"
#include "MilStrategicOperations.generated.h"

UENUM(BlueprintType)
enum class EMilStrategicOperationOrderType : uint8
{
	HoldFront,
	Defend,
	PrepareAttack,
	Attack,
	Delay,
	Reconnoitre,
	Reserve,
	PrepareCounterattack,
	CoverWithdrawal
};

UENUM(BlueprintType)
enum class EMilStrategicOperationOrderStatus : uint8
{
	Draft,
	Issued,
	Preparing,
	Active,
	Suspended,
	Completed,
	Cancelled
};

UENUM(BlueprintType)
enum class EMilStrategicFrontAssignmentRole : uint8
{
	MainEffort,
	Supporting,
	Reserve,
	Reconnaissance
};

UENUM(BlueprintType)
enum class EMilStrategicOperationsChangeType : uint8
{
	Created,
	Updated,
	StatusChanged,
	Cancelled
};

UENUM(BlueprintType)
enum class EMilStrategicEngagementStatus : uint8
{
	Candidate,
	AwaitingDecision,
	Resolving,
	Completed,
	Cancelled
};

UENUM(BlueprintType)
enum class EMilStrategicEngagementTrigger : uint8
{
	SpatialContact,
	OrderReachedDefendedArea
};

UENUM(BlueprintType)
enum class EMilStrategicBattleResolutionMode : uint8
{
	TacticalPlayer,
	TacticalAI,
	Aggregated
};

UENUM(BlueprintType)
enum class EMilStrategicBattlePhase : uint8
{
	Reconnaissance,
	Approach,
	Fire,
	Maneuver,
	Endurance,
	Withdrawal
};

UENUM(BlueprintType)
enum class EMilStrategicBattleEndReason : uint8
{
	ObjectiveSecured,
	AttackerRepulsed,
	Withdrawal,
	Exhaustion,
	Stalemate
};

UENUM(BlueprintType)
enum class EMilStrategicFrontSectionChangeType : uint8
{
	Created,
	Updated,
	Split,
	Merged,
	Removed
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFrontSection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FrontId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double StartDistanceKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double EndDistanceKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideAActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideBActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> RegionIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> InfrastructureNodeIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> TransportLinkIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFrontSectionRevision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SectionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FrontId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double StartDistanceKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double EndDistanceKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicFrontSectionChangeType Type = EMilStrategicFrontSectionChangeType::Created;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> PreviousSectionIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFrontAssignment
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SectionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicFrontAssignmentRole Role = EMilStrategicFrontAssignmentRole::Supporting;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double CommittedFraction = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ReadyAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ExpectedReleaseAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceFormationRevision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bActive = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFrontAssignmentRevision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName AssignmentId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicOperationsChangeType Type = EMilStrategicOperationsChangeType::Created;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicFrontAssignment State;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicOperationAbortConditions
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double MinimumReadiness = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double MinimumSupply = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime LatestEnd;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bAbortIfWithdrawalRouteUnavailable = false;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicOperationOrder
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DefinitionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SectionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> FormationIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilGeoCoordinate> Axis;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ObjectiveId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName AssemblyNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName WithdrawalNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EarliestStart;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ExpectedEnd;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double MainEffort = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RulesOfEngagementId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicOperationAbortConditions AbortConditions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicOperationOrderStatus Status = EMilStrategicOperationOrderStatus::Draft;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicOperationOrderRevision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OrderId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicOperationsChangeType Type = EMilStrategicOperationsChangeType::Created;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicOperationOrder State;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEngagement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SectionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideAActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideBActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> FormationIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName InitiatorActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ObjectiveId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilGeoCoordinate Center;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double RadiusKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime WindowStart;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime WindowEnd;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicEngagementTrigger Trigger = EMilStrategicEngagementTrigger::SpatialContact;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> SourceOrderIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceSectionRevision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceRelationRevision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double ClosestDistanceKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString TriggerExplanation;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicEngagementStatus Status = EMilStrategicEngagementStatus::Candidate;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicBattleResolutionMode ResolutionMode = EMilStrategicBattleResolutionMode::Aggregated;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEngagementRevision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName EngagementId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicOperationsChangeType Type = EMilStrategicOperationsChangeType::Created;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicEngagement State;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleResourceReservation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 MaximumConsumption = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceInventoryRevision = 1;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattlePersonnelSnapshot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CategoryId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Assigned = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Deployable = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Wounded = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Unavailable = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceRevision = 1;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleSystemSnapshot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SystemId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Present = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Operational = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Damaged = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 InMaintenance = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceRevision = 1;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleCapabilitySnapshot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicCapabilityDimension Dimension = EMilStrategicCapabilityDimension::Mobility;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double BaseValue = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double AdjustedValue = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bKnown = false;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleFormationSnapshot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationDefinitionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName StructureDefinitionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName OperationalParentFormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilGeoCoordinate Position;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattlePersonnelSnapshot> Personnel;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleSystemSnapshot> Systems;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicFormationSupplyState Supply;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleCapabilitySnapshot> Capabilities;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceFormationRevision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double DerivedReadiness = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bReadinessKnown = false;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattlePackageRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName EngagementId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideAActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SideBActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName InitiatorActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ContentHash;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceSessionRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceEngagementRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceSectionRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceFrontRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString MapPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ForcePackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString PoliticsPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString LogisticsPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString UnitValuesPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString OperationsPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicBattleResolutionMode ResolutionMode = EMilStrategicBattleResolutionMode::Aggregated;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResolutionProfileId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName BattleMapId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString MapAssetPath;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SectionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilGeoCoordinate Center;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double RadiusKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> RegionIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> InfrastructureNodeIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> SourceOrderIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicOperationOrder> SourceOrders;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleFormationSnapshot> Formations;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> SideAKnownEnemyFormationIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> SideBKnownEnemyFormationIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleResourceReservation> ResourceReservations;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 RandomSeed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CreatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bActive = true;

	FString ComputeContentHash() const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, FMilStrategicBattlePackageRecord& OutPackage,
		FString* OutError = nullptr);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleTransitionRequest
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName BattlePackageId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FString BattlePackageHash;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") EMilStrategicBattleResolutionMode ResolutionMode = EMilStrategicBattleResolutionMode::Aggregated;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName ResolutionProfileId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName BattleMapId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FString MapAssetPath;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") bool bRequiresLevelLoad = false;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattlePhaseDimensionResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicCapabilityDimension Dimension = EMilStrategicCapabilityDimension::Mobility;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Weight = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SideAValue = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SideBValue = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SideAShare = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattlePhaseResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicBattlePhase Phase = EMilStrategicBattlePhase::Reconnaissance;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattlePhaseDimensionResult> Dimensions;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SideAPhaseShare = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double RandomFactor = 1.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SideAPersonnelEffects = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SideBPersonnelEffects = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SideASystemEffects = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SideBSystemEffects = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattlePersonnelEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CategoryId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Killed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Wounded = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Missing = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Captured = 0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleSystemEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SystemId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Destroyed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Damaged = 0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleResourceEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ResourceId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 Consumed = 0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleFormationOutcome
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattlePersonnelEffect> Personnel;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleSystemEffect> Systems;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleResourceEffect> Resources;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double MoraleDelta = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double ExperienceDelta = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double DisplacementKm = 0.0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleInfrastructureEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ObjectId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double DamageFraction = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleReportRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName BattlePackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString BattlePackageHash;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ContentHash;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicBattleResolutionMode ResolutionMode = EMilStrategicBattleResolutionMode::Aggregated;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 RandomSeed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattlePhaseResult> Phases;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleFormationOutcome> FormationOutcomes;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleInfrastructureEffect> InfrastructureEffects;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double TerritorialShiftKm = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicBattleEndReason EndReason = EMilStrategicBattleEndReason::Stalemate;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Summary;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bApplied = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CreatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime AppliedAt;

	FString ComputeContentHash() const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, FMilStrategicBattleReportRecord& OutReport,
		FString* OutError = nullptr);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleReportApplication
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName BattleReportId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName BattlePackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString BattleReportHash;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SourceSectionRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 ResultingFrontRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 PersonnelEffectCount = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 SystemEffectCount = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 ResourceEffectCount = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 InfrastructureEffectCount = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime AppliedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicOperationOrderDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicOperationOrderType Type = EMilStrategicOperationOrderType::HoldFront;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bRequiresAxis = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bRequiresObjective = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bAllowsReserve = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MinimumCommittedFraction = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MaximumCommittedFraction = 1.0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFrontSideBinding
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FrontId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SideAActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SideBActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleMapDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString MapAssetPath;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> RegionIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bFictional = true;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicResolutionProfileDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicBattleResolutionMode Mode = EMilStrategicBattleResolutionMode::Aggregated;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilStrategicCapabilityDimension> RequiredDimensions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilStrategicBattlePhase> Phases;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattleCapabilityWeight
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicCapabilityDimension Dimension = EMilStrategicCapabilityDimension::Mobility;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Weight = 1.0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicBattlePhaseDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicBattlePhase Phase = EMilStrategicBattlePhase::Reconnaissance;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleCapabilityWeight> CapabilityWeights;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double PersonnelExposure = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double SystemExposure = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double ResourceUseFraction = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double RandomVariance = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicOperationsPackage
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
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PoliticsPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatiblePoliticsRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName LogisticsPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleLogisticsRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName UnitValuesPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleUnitValuesRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MinimumSectionLengthKm = 5.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double MaximumSectionLengthKm = 150.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double ContactDistanceKm = 10.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double EscalationThreshold = 0.5;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double BattleResourceReserveFraction = 0.25;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapIdAlias> IdAliases;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicFrontSideBinding> FrontSideBindings;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicOperationOrderDefinition> OrderDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicBattleMapDefinition> BattleMapDefinitions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicResolutionProfileDefinition> ResolutionProfiles;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicBattlePhaseDefinition> BattlePhaseDefinitions;

	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, TArray<FString>& OutErrors) const;
	FName ResolveAlias(FName Id) const;
	const FMilStrategicOperationOrderDefinition* FindOrderDefinition(FName Id) const;
	const FMilStrategicBattleMapDefinition* FindBattleMap(FName Id) const;
	const FMilStrategicResolutionProfileDefinition* FindResolutionProfile(FName Id) const;
	const FMilStrategicBattlePhaseDefinition* FindBattlePhase(EMilStrategicBattlePhase Phase) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FMilStrategicOperationsPackage& OutPackage, TArray<FString>& OutErrors);
	bool SaveJsonFile(const FString& Filename, FString* OutError = nullptr) const;
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		FMilStrategicOperationsPackage& OutPackage, TArray<FString>& OutErrors);
};
