#pragma once

#include "CoreMinimal.h"
#include "MilStrategicForces.h"
#include "MilStrategicPolitics.generated.h"

UENUM(BlueprintType)
enum class EMilDiplomaticFormalState : uint8
{
	Peace,
	Conflict,
	War,
	Ceasefire
};

UENUM(BlueprintType)
enum class EMilDiplomaticAttitude : uint8
{
	Cooperative,
	Neutral,
	Wary,
	Hostile
};

UENUM(BlueprintType)
enum class EMilPoliticalAgreementType : uint8
{
	Alliance,
	NonAggression,
	Neutrality,
	Ceasefire,
	Peace,
	MilitaryAccess,
	Transit
};

UENUM(BlueprintType)
enum class EMilPoliticalGoalType : uint8
{
	PreservePeace,
	BuildAlliance,
	PreserveNeutrality,
	GainAccess,
	ReduceTension,
	IsolateOpponent,
	ReachCeasefire
};

UENUM(BlueprintType)
enum class EMilDiplomaticProposalStatus : uint8
{
	Open,
	Accepted,
	Rejected,
	Expired,
	Withdrawn
};

UENUM(BlueprintType)
enum class EMilPoliticalAIDecisionType : uint8
{
	NoAction,
	AcceptProposal,
	RejectProposal,
	OfferAlliance,
	OfferNonAggression,
	RequestAccess,
	OfferCeasefire,
	DeescalateConflict
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilDiplomaticRelationSeed
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ActorAId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ActorBId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilDiplomaticFormalState FormalState = EMilDiplomaticFormalState::Peace;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilDiplomaticAttitude Attitude = EMilDiplomaticAttitude::Neutral;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bMetricsKnown = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Trust = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Tension = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") double Threat = 0.0;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilPoliticalAgreementTemplate
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilPoliticalAgreementType Type = EMilPoliticalAgreementType::NonAggression;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bAllowsMilitaryAccess = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bAllowsTransit = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilPoliticalGoalProfileDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilPoliticalGoalType> AllowedGoals;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicPoliticsPackage
{
	GENERATED_BODY()

	static constexpr int32 LatestFormatVersion = 1;

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 FormatVersion = LatestFormatVersion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString PackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ReferenceDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ForcePackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleForceRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilDiplomaticRelationSeed> RelationSeeds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilPoliticalAgreementTemplate> AgreementTemplates;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilPoliticalGoalProfileDefinition> GoalProfiles;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapIdAlias> IdAliases;

	static FName MakeRelationId(FName ActorAId, FName ActorBId);
	FName ResolveAlias(FName Id) const;
	const FMilDiplomaticRelationSeed* FindRelation(FName Id) const;
	bool Validate(const FMilStrategicForcePackage& Forces, TArray<FString>& OutErrors) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, const FMilStrategicForcePackage& Forces,
		FMilStrategicPoliticsPackage& OutPackage, TArray<FString>& OutErrors);
	bool SaveJsonFile(const FString& Filename, FString* OutError = nullptr) const;
	static bool LoadJsonFile(const FString& Filename, const FMilStrategicForcePackage& Forces,
		FMilStrategicPoliticsPackage& OutPackage, TArray<FString>& OutErrors);
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilDiplomaticRelationState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RelationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorAId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorBId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilDiplomaticFormalState FormalState = EMilDiplomaticFormalState::Peace;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilDiplomaticAttitude Attitude = EMilDiplomaticAttitude::Neutral;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bMetricsKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Trust = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Tension = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Threat = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

// Unveraenderlicher Nachweis einer geprueften Beziehungsrevision. Die Session haelt die
// aktuelle Matrix getrennt von dieser Historie, damit Overlays nie den Zustand erzeugen.
USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilDiplomaticRelationChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RelationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilDiplomaticFormalState PreviousFormalState = EMilDiplomaticFormalState::Peace;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilDiplomaticFormalState NewFormalState = EMilDiplomaticFormalState::Peace;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilDiplomaticAttitude PreviousAttitude = EMilDiplomaticAttitude::Neutral;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilDiplomaticAttitude NewAttitude = EMilDiplomaticAttitude::Neutral;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bPreviousMetricsKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bNewMetricsKnown = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double PreviousTrust = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double NewTrust = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double PreviousTension = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double NewTension = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double PreviousThreat = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double NewThreat = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName PoliticalEventId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicAccessClause
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName GrantingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName BeneficiaryActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> StateIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> RegionIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> InfrastructureNodeIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<EMilStrategicDomain> AllowedDomains;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<EMilTransportMode> AllowedTransportModes;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Purpose;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicEchelon MaximumEchelon = EMilStrategicEchelon::Division;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilDiplomaticAgreementState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName TemplateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> SignatoryActorIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime StartsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime EndsAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bActive = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicAccessClause> AccessClauses;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilDiplomaticAgreementChange
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName AgreementId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RequestingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bActive = true;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilPoliticalGoalState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilPoliticalGoalType Type = EMilPoliticalGoalType::PreservePeace;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName TargetActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Priority = 0.5;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Progress = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime DueAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ChangedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString ChangeReason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilDiplomaticProposal
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName SenderActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> RecipientActorIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName AgreementTemplateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicAccessClause> AccessClauses;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime CreatedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime ExpiresAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilDiplomaticProposalStatus Status = EMilDiplomaticProposalStatus::Open;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RespondingActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime RespondedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName MaterializedAgreementId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilPoliticalEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime Time;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName EventType;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FName> ActorIds;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName RelationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName AgreementId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ProposalId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName GoalId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Reason;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Message;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilPoliticalAIFactor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Value = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilPoliticalAIDecision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilPoliticalAIDecisionType Type = EMilPoliticalAIDecisionType::NoAction;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName TargetActorId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName ProposalId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName AgreementTemplateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName GoalId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FDateTime PlannedAt;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double Score = 0.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilPoliticalAIFactor> Factors;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Explanation;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bExecuted = false;
};

MILSIMWORLDMAP_API FString LexToString(EMilDiplomaticFormalState State);
MILSIMWORLDMAP_API FString LexToString(EMilDiplomaticAttitude Attitude);
MILSIMWORLDMAP_API FString LexToString(EMilDiplomaticProposalStatus Status);
MILSIMWORLDMAP_API FLinearColor MilDiplomaticRelationColor(
	const FMilDiplomaticRelationState& Relation, bool bTensionOverlay);
