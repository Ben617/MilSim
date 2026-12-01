#pragma once

#include "CoreMinimal.h"
#include "MilStrategicForces.h"
#include "MilWorldMapData.h"
#include "MilStrategicCampaign.generated.h"

struct FMilWorldMapDocument;
struct FMilStrategicPoliticsPackage;
struct FMilStrategicLogisticsPackage;
struct FMilStrategicUnitValuesPackage;
struct FMilStrategicOperationsPackage;
struct FMilFreePlayScenarioPackage;
struct FMilWorldMapSession;

UENUM(BlueprintType)
enum class EMilCampaignLifecycle : uint8
{
	Inactive,
	Configured,
	Running,
	Completed
};

UENUM(BlueprintType)
enum class EMilCampaignChapterPhase : uint8
{
	Prologue,
	Preparation,
	Operations,
	Resolution
};

UENUM(BlueprintType)
enum class EMilCampaignConditionType : uint8
{
	Always,
	AtOrAfterTime,
	StrategicStepRevisionAtLeast,
	FreePlayCompleted
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignConditionDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilCampaignConditionType Type = EMilCampaignConditionType::Always;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime ThresholdTime;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 ThresholdRevision = 0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignObjectiveDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bRequired = true;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignChapterDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilCampaignChapterPhase Phase = EMilCampaignChapterPhase::Prologue;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime StartsAt;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilCampaignObjectiveDefinition> Objectives;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilCampaignConditionDefinition> EntryConditions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilCampaignConditionDefinition> CompletionConditions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> AllowedNextChapterIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bTerminal = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignPrologueDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Title;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Summary;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> BriefingLines;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName InitialScenarioId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName InitialChapterId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FMilCampaignPrologueDefinition Prologue;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime StartsAt;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> PlayableActorIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName DefaultPlayerActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> DifficultyIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName DefaultDifficultyId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilCampaignChapterDefinition> Chapters;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;

	const FMilCampaignChapterDefinition* FindChapter(FName ChapterId) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignPackage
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
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FreePlayPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString FreePlayPackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilCampaignDefinition> Campaigns;

	const FMilCampaignDefinition* FindCampaign(FName Id) const;
	bool Validate(const FMilWorldMapDocument& Map, const FMilStrategicForcePackage& Forces,
		const FMilStrategicPoliticsPackage& Politics, const FMilStrategicLogisticsPackage& Logistics,
		const FMilStrategicUnitValuesPackage& UnitValues, const FMilStrategicOperationsPackage& Operations,
		const FMilFreePlayScenarioPackage& FreePlay, TArray<FString>& OutErrors) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, FMilCampaignPackage& OutPackage,
		FString* OutError = nullptr);
	static bool LoadJsonFile(const FString& Filename, FMilCampaignPackage& OutPackage,
		FString* OutError = nullptr);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignChapterTransition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FromChapterId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ToChapterId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime OccurredAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bWorldStatePreserved = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString WorldStateFingerprint;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignSessionContract
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bEnabled = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilCampaignLifecycle Lifecycle = EMilCampaignLifecycle::Inactive;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SessionId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CampaignPackageId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString CampaignPackageRevision;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CampaignId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PlayerActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName DifficultyId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 RandomSeed = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime StartsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PrologueId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime StartedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActiveChapterId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 ChapterRevision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilCampaignChapterTransition> ChapterTransitions;

	bool ValidateBasic(TArray<FString>& OutErrors) const;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignNewGameSelection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName CampaignId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PlayerActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName DifficultyId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 RandomSeed = 8128;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilCampaignPrologueView
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName CampaignId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FName PrologueId;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FString Title;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") FString Summary;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") TArray<FString> BriefingLines;
	UPROPERTY(VisibleAnywhere, Category = "MilSim|WorldMap") TArray<FString> SelectionFacts;
};

namespace MilSim::WorldMap
{
	MILSIMWORLDMAP_API bool BuildCampaignSessionContract(const FMilCampaignPackage& Package,
		FName CampaignId, FName SessionId, FName PlayerActorId, FName DifficultyId, int32 RandomSeed,
		FMilCampaignSessionContract& OutContract, FString* OutError = nullptr);
	MILSIMWORLDMAP_API bool BuildCampaignPrologueView(const FMilCampaignPackage& Package,
		const FMilStrategicForcePackage& Forces, const FMilFreePlayScenarioPackage& FreePlay,
		const FMilCampaignSessionContract& Contract, FMilCampaignPrologueView& OutPrologue,
		FString* OutError = nullptr);
	MILSIMWORLDMAP_API bool StartCampaignSession(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& FreePlay,
		const FMilCampaignPackage& Campaigns, const FMilCampaignNewGameSelection& Selection,
		FMilWorldMapSession& OutSession, FMilCampaignPrologueView& OutPrologue,
		FString* OutError = nullptr);
	MILSIMWORLDMAP_API bool EvaluateCampaignCondition(const FMilCampaignConditionDefinition& Condition,
		const FMilWorldMapSession& Session, bool& OutSatisfied, FString& OutExplanation);
	MILSIMWORLDMAP_API bool BuildCampaignWorldStateFingerprint(const FMilWorldMapSession& Session,
		FString& OutFingerprint, FString* OutError = nullptr);
	MILSIMWORLDMAP_API bool TransitionCampaignChapter(const FMilWorldMapDocument& Map,
		const FMilStrategicForcePackage& Forces, const FMilStrategicPoliticsPackage& Politics,
		const FMilStrategicLogisticsPackage& Logistics, const FMilStrategicUnitValuesPackage& UnitValues,
		const FMilStrategicOperationsPackage& Operations, const FMilFreePlayScenarioPackage& FreePlay,
		const FMilCampaignPackage& Campaigns, FName NextChapterId, const FString& Reason,
		FMilWorldMapSession& Session, FMilCampaignChapterTransition& OutTransition,
		FString* OutError = nullptr);
}
