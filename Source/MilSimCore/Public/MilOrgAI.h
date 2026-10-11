#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilOrgAI.generated.h"

// KI auf Verbandsebene (Phase 2): kleiner Zustandsautomat, eine Entscheidung je Verband im groben Takt.
// Soldaten handeln weiterhin ueber Einsatzregeln/Zielsuche; die KI erteilt nur Befehle ueber das Befehlssystem.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrgAIParams
{
	GENERATED_BODY()

	// Haltung bei Feindkontakt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (Categories = "MilSim.Posture"))
	FGameplayTag EngagePosture;

	// Anteil ausgefallener Soldaten, ab dem der Verband ausweicht (einmalig)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", ClampMax = "1"))
	float WithdrawLossFraction = 0.5f;

	// Ausweichstrecke vom Gegner weg
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Centimeters"))
	float WithdrawDistance = 4000.f;

	// Ohne Kontakt so lange warten, bis das Gefecht als beendet gilt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Seconds"))
	float DisengageSeconds = 8.f;

	// Abstand zwischen zwei Entscheidungen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.1", Units = "Seconds"))
	float DecisionInterval = 1.f;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilOrgAIDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	FMilOrgAIParams Params;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};

enum class EMilOrgAIState : uint8
{
	Hold,		// kein Kontakt: Stellung halten
	Engage,		// Feindkontakt: Gefechtshaltung, Feuer frei
	Withdraw,	// hohe Verluste: vom Gegner absetzen
};

MILSIMCORE_API const TCHAR* LexToString(EMilOrgAIState State);

// Was die KI ueber ihren Verband weiss (vom Spielmodul aus dem Simulationszustand gebildet)
struct FMilOrgAIPerception
{
	int32 InitialUnits = 0;
	int32 ActiveUnits = 0;
	bool bContact = false;			// mindestens ein Soldat hat ein Ziel
	bool bMoving = false;			// mindestens ein Soldat fuehrt einen Bewegungsbefehl aus
	FVector OwnCentroid = FVector::ZeroVector;
	FVector EnemyCentroid = FVector::ZeroVector;
};

// Gedaechtnis je Verband
struct FMilOrgAIMemory
{
	EMilOrgAIState State = EMilOrgAIState::Hold;
	bool bHasWithdrawn = false;
	float SecondsSinceContact = 0.f;
	int32 InitialUnits = 0;
};

// Befehle, die die KI erteilen moechte
struct FMilOrgAIActions
{
	bool bSetPosture = false;
	FGameplayTag Posture;
	bool bSetROE = false;
	FGameplayTag ROE;
	bool bMove = false;
	bool bMoveFast = false;
	FVector MoveTarget = FVector::ZeroVector;

	bool HasAny() const { return bSetPosture || bSetROE || bMove; }
};

namespace MilSim::OrgAI
{
	// Eine Entscheidung; aktualisiert das Gedaechtnis (DeltaSeconds = Zeit seit der letzten Entscheidung)
	MILSIMCORE_API FMilOrgAIActions Decide(FMilOrgAIMemory& Memory, const FMilOrgAIPerception& Perception,
		const FMilOrgAIParams& Params, float DeltaSeconds);
}
