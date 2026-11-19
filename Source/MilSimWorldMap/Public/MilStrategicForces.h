#pragma once

#include "CoreMinimal.h"
#include "MilWorldMapData.h"
#include "MilStrategicForces.generated.h"

UENUM(BlueprintType)
enum class EMilStrategicDataQuality : uint8
{
	Documented,
	Derived,
	Approximate,
	Fictional
};

UENUM(BlueprintType)
enum class EMilStrategicActorKind : uint8
{
	State,
	Coalition,
	ExerciseSide,
	NonStateActor
};

UENUM(BlueprintType)
enum class EMilStrategicControlMode : uint8
{
	Human,
	AI,
	Observer,
	Inactive
};

UENUM(BlueprintType)
enum class EMilStrategicDomain : uint8
{
	Land,
	Air,
	Naval,
	Joint
};

UENUM(BlueprintType)
enum class EMilStrategicEchelon : uint8
{
	Fireteam,
	Squad,
	Platoon,
	Company,
	Battalion,
	Brigade,
	Division
};

UENUM(BlueprintType)
enum class EMilStrategicFormationStatus : uint8
{
	Active,
	Reserve,
	Training,
	Mobilizing,
	Disbanded
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicLeadershipPosition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Title;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString HolderName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Since;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicActorDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicActorKind Kind = EMilStrategicActorKind::State;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName StateId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ShortName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName CapitalNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") bool bPlayable = false;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<EMilStrategicControlMode> AllowedControlModes;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicLeadershipPosition> Leadership;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> StrategicGoalProfileIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilForceStructureChild
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName StructureId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Count = 1;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Role;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilForceStructureDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ShortName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Description;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDomain Domain = EMilStrategicDomain::Land;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Branch;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicEchelon Echelon = EMilStrategicEchelon::Battalion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName DoctrineRole;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName TacticalTemplateId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilForceStructureChild> Children;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationRevision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString EffectiveDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ParentFormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName HomeNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString Reason;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationSearchResult
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName StructureId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ParentFormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName HomeNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ShortName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicEchelon Echelon = EMilStrategicEchelon::Battalion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormationDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ShortName;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ActorId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName StructureId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicEchelon Echelon = EMilStrategicEchelon::Battalion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName ParentFormationId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FName> ChildFormationIds;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName HomeNodeId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicFormationStatus Status = EMilStrategicFormationStatus::Active;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ActivatedDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString DisbandedDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 Revision = 1;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicFormationRevision> RevisionHistory;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") EMilStrategicDataQuality DataQuality = EMilStrategicDataQuality::Fictional;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName SourceId;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicForcePackage
{
	GENERATED_BODY()

	static constexpr int32 LatestFormatVersion = 1;

	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") int32 FormatVersion = LatestFormatVersion;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName PackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString PackageRevision;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FString ReferenceDate;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") FName MapPackageId;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FString> CompatibleMapRevisions;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapSource> Sources;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilWorldMapIdAlias> IdAliases;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicActorDefinition> Actors;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilForceStructureDefinition> Structures;
	UPROPERTY(EditAnywhere, Category = "MilSim|WorldMap") TArray<FMilStrategicFormationDefinition> Formations;

	bool Validate(const FMilWorldMapDocument& Map, TArray<FString>& OutErrors) const;
	FName ResolveAlias(FName Id) const;
	const FMilStrategicActorDefinition* FindActor(FName Id) const;
	const FMilForceStructureDefinition* FindStructure(FName Id) const;
	const FMilStrategicFormationDefinition* FindFormation(FName Id) const;
	TArray<const FMilStrategicFormationDefinition*> GetRootFormations(FName ActorId) const;
	TArray<const FMilStrategicFormationDefinition*> GetChildFormations(FName ParentFormationId) const;
	TArray<FName> BuildFormationHierarchy(FName ActorId) const;
	TArray<FMilStrategicFormationSearchResult> SearchFormations(const FString& Query,
		FName ActorId = NAME_None, FName Branch = NAME_None, int32 MaximumResults = 50) const;
	bool ToJsonString(FString& OutJson, FString* OutError = nullptr) const;
	static bool FromJsonString(const FString& Json, const FMilWorldMapDocument& Map,
		FMilStrategicForcePackage& OutPackage, TArray<FString>& OutErrors);
	bool SaveJsonFile(const FString& Filename, FString* OutError = nullptr) const;
	static bool LoadJsonFile(const FString& Filename, const FMilWorldMapDocument& Map,
		FMilStrategicForcePackage& OutPackage, TArray<FString>& OutErrors);
};

MILSIMWORLDMAP_API FString LexToString(EMilStrategicDataQuality Quality);
MILSIMWORLDMAP_API FString LexToString(EMilStrategicControlMode Mode);
