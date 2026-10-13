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

// Wirkung auf das Navmesh (ENG-M4, Sperren): das Spielmodul bildet sie auf Navmesh-Flaechen je Agent ab
UENUM(BlueprintType)
enum class EMilObstacleNav : uint8
{
	None,			// Stellung: keine Wirkung
	VehicleBlocked,	// Panzersperre, Barrikade: Fahrzeuge gesperrt, Infanterie passiert
	Costly,			// Stacheldraht: alle meiden die Flaeche (hohe Kosten), passierbar
	Blocked,		// fuer alle gesperrt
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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0"))
	float Indirect = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0"))
	float AntiTank = 1.f;

	float For(EMilStructureThreat Threat) const;
	static FMilStructureProtection DefaultStructureDamage() { FMilStructureProtection P; P.Rifle = 0.f; P.Fragment = 0.1f; P.Indirect = 1.f; P.AntiTank = 2.f; return P; }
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

	// Schaden am Bauwerk (ENG-M3): Faktor auf den Sprengschaden einer Explosion je Bedrohung (Gewehr wirkt nicht)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure")
	FMilStructureProtection StructureDamage = FMilStructureProtection::DefaultStructureDamage();

	// Unter halber Lebensdauer "beschaedigt": Schutz nur noch zur Haelfte; zerstoert: kein Schutz
	// Einsturz (Gebaeude, Bunker): Soldaten darin erhalten diesen Anteil ihrer Hoechstgesundheit als Schaden
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Structure", meta = (ClampMin = "0", ClampMax = "1"))
	float CollapseDamageFraction = 0.f;

	// Bauen (ENG-M2): Arbeit in Soldaten-Sekunden, Material, wer bauen darf (leer = jeder)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0"))
	float BuildWork = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (ClampMin = "0"))
	float BuildMaterial = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Build", meta = (Categories = "MilSim.Ability"))
	FGameplayTagContainer RequiredAbilities;

	// Sperre (ENG-M4): Wirkung auf das Navmesh, sobald fertig gebaut; zerstoert = keine Wirkung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Obstacle")
	EMilObstacleNav ObstacleNav = EMilObstacleNav::None;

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

	// Minenfeld (ENG-M5): Wahrscheinlichkeit, auf Distance cm im Feld mindestens eine Mine auszuloesen (Dichte je Meter)
	MILSIMCORE_API float MineTriggerChance(float DensityPerMeter, float DistanceCm);

	// Platz in Weltkoordinaten
	MILSIMCORE_API FVector SlotLocation(const FVector& Center, float YawDegrees, const FMilStructureSlot& Slot);

	// Wirksamer Schadensfaktor: Schutz anteilig nach Baufortschritt (unter UsableFraction kein Schutz, darueber linear bis voll);
	// HealthFraction (ENG-M3): unter 0,5 nur noch halber Schutz, 0 = zerstoert (kein Schutz)
	MILSIMCORE_API float DamageFactor(const UMilStructureDefinition& Definition, EMilStructureThreat Threat, float BuildProgress, float HealthFraction = 1.f);
}
