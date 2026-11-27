#pragma once

#include "CoreMinimal.h"
#include "MilStrategicFreePlay.generated.h"

struct FMilWorldMapDocument;
struct FMilStrategicForcePackage;
struct FMilStrategicPoliticsPackage;
struct FMilStrategicLogisticsPackage;
struct FMilStrategicUnitValuesPackage;
struct FMilStrategicOperationsPackage;
struct FMilWorldMapSession;

UENUM(BlueprintType)
enum class EMilFreePlayLifecycle : uint8
{
	LegacySandbox,
	Running,
	Completed
};

UENUM(BlueprintType)
enum class EMilFreePlayOutcome : uint8
{
	None,
	Victory,
	Defeat,
	Draw
};

UENUM(BlueprintType)
enum class EMilStrategicStepPhase : uint8
{
	TimeAndMovement,
	Politics,
	Logistics,
	UnitValues,
	Fronts,
	Engagements,
	Victory
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicStepPhaseResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicStepPhase Phase = EMilStrategicStepPhase::TimeAndMovement;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 ChangeCount = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicStepRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime StartedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EndedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Hours = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Seed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicStepPhaseResult> Phases;

	bool Validate(FString* OutError = nullptr) const;
};

UENUM(BlueprintType)
enum class EMilFreePlayStrategicAIDecisionType : uint8
{
	ReinforceFront,
	DeferForSupply,
	PreserveReserve,
	NoFront
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayStrategicAIFactor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Value = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayStrategicAIDecision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilFreePlayStrategicAIDecisionType Type = EMilFreePlayStrategicAIDecisionType::NoFront;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SectionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Score = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bExecuted = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Seed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime PlannedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilFreePlayStrategicAIFactor> Factors;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString FailureReason;

	bool Validate(FString* OutError = nullptr) const;
};

UENUM(BlueprintType)
enum class EMilFreePlayVictoryConditionType : uint8
{
	ControlRegions,
	ControlInfrastructure,
	ReduceEnemyReadiness,
	PreserveOwnReadiness,
	SurviveUntil
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayDifficultyDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double AIPlanningMultiplier = 1.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double PlayerSupplyMultiplier = 1.0;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayVictoryConditionDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilFreePlayVictoryConditionType Type = EMilFreePlayVictoryConditionType::ControlRegions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName BeneficiaryActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName TargetActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> TargetIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Threshold = 1.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bRequired = true;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
};

UENUM(BlueprintType)
enum class EMilFreePlayEventType : uint8
{
	Mobilization,
	Reinforcement,
	ProductionOrder
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayEventDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilFreePlayEventType Type = EMilFreePlayEventType::Reinforcement;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime TriggerAt;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SiteId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName RecipeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RequestedBatches = 1;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayEventApplication
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName EventId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilFreePlayEventType Type = EMilFreePlayEventType::Reinforcement;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RelatedObjectId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime AppliedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayScenarioDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime StartsAt;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> PlayableActorIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName DefaultPlayerActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> DifficultyIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName DefaultDifficultyId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilFreePlayVictoryConditionDefinition> VictoryConditions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilFreePlayEventDefinition> Events;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayScenarioPackage
{
	GENERATED_BODY()

	static constexpr int32 LatestFormatVersion = 1;

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 FormatVersion = LatestFormatVersion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString PackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName MapPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString MapPackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ForcePackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ForcePackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PoliticsPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString PoliticsPackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName LogisticsPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString LogisticsPackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName UnitValuesPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString UnitValuesPackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName OperationsPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString OperationsPackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilFreePlayDifficultyDefinition> Difficulties;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilFreePlayScenarioDefinition> Scenarios;

	const FMilFreePlayScenarioDefinition* FindScenario(FName Id) const;
	const FMilFreePlayDifficultyDefinition* FindDifficulty(FName Id) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, const FMilStrategicOperationsPackage& Operations,
		TArray<FString>& OutErrors) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, FMilFreePlayScenarioPackage& OutPackage,
		FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, FMilFreePlayScenarioPackage& OutPackage,
		FString* OutError = nullptr);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayVictoryConditionState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ConditionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName BeneficiaryActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Progress = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bSatisfied = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bRequired = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EvaluatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlaySessionContract
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bEnabled = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilFreePlayLifecycle Lifecycle = EMilFreePlayLifecycle::LegacySandbox;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SessionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ScenarioPackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ScenarioPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ScenarioId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PlayerActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DifficultyId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 RandomSeed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime StartedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 EvaluationRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilFreePlayVictoryConditionState> VictoryConditionStates;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> WinnerActorIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilFreePlayOutcome PlayerOutcome = EMilFreePlayOutcome::None;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CompletedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString CompletionReason;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilFreePlayEventApplication> EventApplications;

	bool ValidateBasic(TArray<FString>& OutErrors) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilFreePlayNewGameSelection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ScenarioId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PlayerActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName DifficultyId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RandomSeed = 8128;
};

namespace MilSim::WorldMap
{
	MILSIMWORLDMAP_API bool BuildFreePlaySessionContract(const FMilFreePlayScenarioPackage& Package,
		FName ScenarioId, FName SessionId, FName PlayerActorId, FName DifficultyId, int32 RandomSeed,
		FMilFreePlaySessionContract& OutContract, FString* OutError = nullptr);
	MILSIMWORLDMAP_API bool StartFreePlaySession(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& Package,
		const FMilFreePlayNewGameSelection& Selection, FMilWorldMapSession& OutSession,
		FString* OutError = nullptr);
	MILSIMWORLDMAP_API bool EvaluateFreePlayVictoryConditions(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, const FMilStrategicOperationsPackage& Operations,
		const FMilFreePlayScenarioPackage& Package, FMilWorldMapSession& Session,
		FString* OutError = nullptr);
	MILSIMWORLDMAP_API bool AdvanceFreePlayStrategicStep(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& Package,
		double RequestedHours, FMilWorldMapSession& Session, FMilStrategicStepRecord& OutRecord,
		FString* OutError = nullptr);
	MILSIMWORLDMAP_API int32 RunFreePlayStrategicAI(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, const FMilStrategicOperationsPackage& Operations,
		const FMilFreePlayScenarioPackage& Package, int32 Seed, int32 MaximumDecisions,
		FMilWorldMapSession& Session, FString* OutError = nullptr);
	MILSIMWORLDMAP_API int32 ApplyDueFreePlayEvents(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicLogisticsPackage& Logistics,
		const FMilFreePlayScenarioPackage& Package, FMilWorldMapSession& Session,
		FString* OutError = nullptr);
}
