#pragma once

#include "CoreMinimal.h"
#include "MilWorldMapData.h"
#include "MilStrategicSimulation.generated.h"

UENUM(BlueprintType)
enum class EMilStrategicEchelon : uint8
{
	Battalion,
	Brigade,
	Division
};

UENUM(BlueprintType)
enum class EMilStrategicMovementState : uint8
{
	Idle,
	Moving,
	Blocked,
	Arrived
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
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 IssuedAtTicks = 0;

	bool IsValid() const { return !DestinationNodeId.IsNone() && RouteNodeIds.Num() >= 2; }
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicFormation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName Id;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString DisplayName;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName StateId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicEchelon Echelon = EMilStrategicEchelon::Battalion;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilGeoCoordinate Position;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName CurrentNodeId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") double SpeedKph = 35.0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") EMilStrategicMovementState MovementState = EMilStrategicMovementState::Idle;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FMilStrategicOrder Order;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilStrategicEvent
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 TimeTicks = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName FormationId;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FName EventType;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") FString Message;
};

USTRUCT(BlueprintType)
struct MILSIMWORLDMAP_API FMilWorldMapSession
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int32 FormatVersion = 1;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") int64 CurrentTimeTicks = 0;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") bool bPaused = false;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilFrontLine> FrontLines;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicFormation> Formations;
	UPROPERTY(EditAnywhere, SaveGame, Category = "MilSim|WorldMap") TArray<FMilStrategicEvent> Events;

	FDateTime GetCurrentTime() const { return FDateTime(CurrentTimeTicks); }
	void Initialize(const FMilWorldMapDocument& Map, int32 FormationCount = 12);
	bool Validate(const FMilWorldMapDocument& Map, TArray<FString>& OutErrors) const;
	FMilStrategicFormation* FindFormation(FName Id);
	const FMilStrategicFormation* FindFormation(FName Id) const;
	bool IssueMove(const FMilWorldMapDocument& Map, FName FormationId, FName DestinationNodeId,
		EMilTransportMode Mode, FString* OutError = nullptr);
	void AdvanceHours(const FMilWorldMapDocument& Map, double Hours);
};

MILSIMWORLDMAP_API FString LexToString(EMilStrategicMovementState State);
