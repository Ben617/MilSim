#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilStructure.generated.h"

// Feldbefestigung (Kapitel Pioniere, ENG-M1): Bauwerke als Daten (Schuetzenloch, Graben, Stellungen, Bunker ...).
// Rein, testbar: Schutzfaktor je Bedrohung, Lage eines Punktes im Grundriss, Plaetze in Weltkoordinaten.

// Bedrohungsart fuer den Schutz in Stellung
UENUM(BlueprintType)
enum class EMilStructureThreat : uint8
{
	Rifle,		// Gewehr, MG, Praezisionsgewehr, Pistole
	Fragment,	// Handgranate, Granatpistole, Splitter
	Indirect,	// Moerser, Artillerie (ausser Volltreffer)
	AntiTank,	// Panzerfaust, Sprengladung
};

// Schadensfaktor fuer Soldaten in Stellung je Bedrohung (1 = kein Schutz, 0 = voller Schutz)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStructureProtection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0", ClampMax = "1"))
	float Rifle = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0", ClampMax = "1"))
	float Fragment = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0", ClampMax = "1"))
	float Indirect = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0", ClampMax = "1"))
	float AntiTank = 1.f;

	float For(EMilStructureThreat Threat) const;
};

// Platz in einem Bauwerk (relativ zum Mittelpunkt, X vorn)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStructureSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot")
	FVector2D Offset = FVector2D::ZeroVector;

	// Blickrichtung relativ zum Bauwerk (Grad)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot")
	float Yaw = 0.f;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilStructureDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	// MilSim.Structure.*
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (Categories = "MilSim.Structure"))
	FGameplayTag StructureType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FText DisplayName;

	// Halbe Ausdehnung des Grundrisses (X vorn, Y rechts), Hoehe der Darstellung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FVector2D HalfExtent = FVector2D(100.f, 100.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", Units = "Centimeters"))
	float Height = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	TArray<FMilStructureSlot> Slots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FMilStructureProtection Protection;

	// Volltreffer im Steilfeuer: innerhalb dieses Abstands zum Einschlag kein Schutz
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", Units = "Centimeters"))
	float DirectHitRadius = 150.f;

	// Sichtbarkeit der Soldaten in Stellung (Faktor auf die Erkennungsweite, ENG-M1 vorbereitet)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "1"))
	float ConcealmentFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "1"))
	float MaxHealth = 500.f;

	// Bauen (ENG-M2): Arbeit in Soldaten-Sekunden, Material, wer bauen darf (leer = jeder)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0"))
	float BuildWork = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0"))
	float BuildMaterial = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (Categories = "MilSim.Ability"))
	FGameplayTagContainer RequiredAbilities;

	// Ab diesem Baufortschritt bietet das Bauwerk Schutz (anteilig)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0", ClampMax = "1"))
	float UsableFraction = 0.5f;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }
};

namespace MilSim::Structure
{
	// Bedrohungsart aus der Waffenkategorie (MilSim.WeaponClass.*) und ob es eine Explosion ist
	MILSIMCORE_API EMilStructureThreat ThreatFor(const FGameplayTag& WeaponClass, bool bExplosion);

	// Liegt Point im (gedrehten) Grundriss um Center? Margin vergroessert den Grundriss
	MILSIMCORE_API bool Contains(const FVector& Center, float YawDegrees, const FVector2D& HalfExtent, const FVector& Point, float Margin = 0.f);

	// Platz in Weltkoordinaten
	MILSIMCORE_API FVector SlotLocation(const FVector& Center, float YawDegrees, const FMilStructureSlot& Slot);

	// Wirksamer Schadensfaktor: Schutz anteilig nach Baufortschritt (unter UsableFraction kein Schutz, darueber linear bis voll)
	MILSIMCORE_API float DamageFactor(const UMilStructureDefinition& Definition, EMilStructureThreat Threat, float BuildProgress);
}
