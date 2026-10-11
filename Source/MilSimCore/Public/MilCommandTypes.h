#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilCommandTypes.generated.h"

struct FMilUnitStore;

UENUM(BlueprintType)
enum class EMilCommandRejectReason : uint8
{
	None,
	NoUnits,		// keine (eigenen, existierenden) Einheiten
	UnknownType,	// Befehlstyp nicht unterstuetzt
	InvalidTarget,	// Ziel fehlt oder ungueltig
};

MILSIMCORE_API const TCHAR* LexToString(EMilCommandRejectReason Reason);

// Befehlsanforderung: was ein Spieler (oder spaeter eine KI) moechte. Enthaelt nur IDs und Werte,
// damit sie spaeter unveraendert als Server-RPC uebertragen werden kann.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCommandRequest
{
	GENERATED_BODY()

	// Fraktion des Anfragenden; nur Einheiten dieser Fraktion werden befehligt
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Faction"))
	FGameplayTag IssuerFaction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Command"))
	FGameplayTag CommandType;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	TArray<FMilUnitId> Units;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FVector TargetLocation = FVector::ZeroVector;

	// Zusatzparameter als Tag (z. B. Formation bei SetFormation)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FGameplayTag ParameterTag;

	// Ziel-Einheit (z. B. bei Attack)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FMilUnitId TargetUnit;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCommandResult
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	FMilCommandId CommandId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	EMilCommandRejectReason RejectReason = EMilCommandRejectReason::None;

	// Tatsaechlich befehligte Einheiten (nach Filterung)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	int32 NumUnits = 0;

	bool IsAccepted() const { return RejectReason == EMilCommandRejectReason::None; }
};

namespace MilSim::Commands
{
	MILSIMCORE_API bool IsSupportedType(const FGameplayTag& CommandType);
	MILSIMCORE_API bool RequiresTarget(const FGameplayTag& CommandType);
	MILSIMCORE_API bool RequiresParameterTag(const FGameplayTag& CommandType);

	// Prueft eine Anforderung gegen den aktuellen Zustand. OutUnits enthaelt die gueltigen Einheiten
	// (existierend, eigene Fraktion, handlungsfaehig, eindeutig, in Anforderungsreihenfolge).
	MILSIMCORE_API EMilCommandRejectReason Validate(const FMilCommandRequest& Request, const FMilUnitStore& Store, TArray<FMilUnitId>& OutUnits);
}
