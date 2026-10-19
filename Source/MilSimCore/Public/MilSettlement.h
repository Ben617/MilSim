#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MilSettlement.generated.h"

class UMilStructureDefinition;

// Ortschaftsbaustein (Kapitel Strukturen, H-M6): Bauwerke mit relativer Lage (X vorn, Y rechts, Grad) und Strassenstreifen.
// Karten-Skripte und der Szenario-Editor (Phase 7) setzen Bausteine; Darstellung bleibt Platzhalter.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSettlementEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	TObjectPtr<const UMilStructureDefinition> Structure;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FVector2D Offset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	float Yaw = 0.f;
};

// Strassenstreifen (Untergrund Strasse): Mitte, halbe Ausdehnung, Drehung relativ zum Baustein
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSettlementRoad
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FVector2D Offset = FVector2D::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FVector2D HalfExtent = FVector2D(1000.f, 300.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	float Yaw = 0.f;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilSettlementBlock : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	TArray<FMilSettlementEntry> Entries;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	TArray<FMilSettlementRoad> Roads;

	// Ungefaehre halbe Ausdehnung des Bausteins (fuer Abstaende beim Aneinandersetzen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Settlement")
	FVector2D HalfExtent = FVector2D(4000.f, 4000.f);
};

namespace MilSim::Settlement
{
	// Lage eines Eintrags in Weltkoordinaten (Ort und Drehung des Bausteins)
	MILSIMCORE_API FTransform EntryTransform(const FVector& Origin, float BlockYaw, const FVector2D& Offset, float EntryYaw);
}
