#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilSupply.generated.h"

struct FMilUnitWeaponState;

// Logistik (Phase 6, P6-M1): Gueterarten als Daten, Inventar fuer Laderaum und Depots, Umrechnung Soldat <-> Gueter.
// Soldaten behalten ihre Bestandsfelder (Magazine, Handgranaten, Zusatzwaffe); der Umrechner uebersetzt Bedarf und Auffuellen.

// Gueterart (Data Asset je MilSim.Supply.*)
UCLASS(BlueprintType)
class MILSIMCORE_API UMilSupplyDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply", meta = (Categories = "MilSim.Supply"))
	FGameplayTag Supply;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply")
	FText DisplayName;

	// Einheit der Menge, z. B. "Schuss", "Liter", "Stueck"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply")
	FText UnitName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply", meta = (ClampMin = "0", Units = "Kilograms"))
	float WeightKg = 1.f;

	// Volumen je Einheit (m^3)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply", meta = (ClampMin = "0"))
	float VolumeM3 = 0.001f;

	// Zuordnung: Munitionsarten (MilSim.Ammo.*) der Waffen bzw. Fahrzeugstationen, die diese Gueterart verbrauchen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply", meta = (Categories = "MilSim.Ammo"))
	FGameplayTagContainer AmmoTypes;

	// Zuordnung: Waffenkategorien (MilSim.WeaponClass.*) der Zusatzwaffen, die diese Gueterart verbrauchen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Supply", meta = (Categories = "MilSim.WeaponClass"))
	FGameplayTagContainer WeaponClasses;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilInventoryItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Supply"))
	FGameplayTag Supply;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim", meta = (ClampMin = "0"))
	float Amount = 0.f;
};

// Kleiner Bestand (Gueterart -> Menge) fuer Fahrzeug-Laderaum und Depots; wenige Eintraege, lineare Suche
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilInventory
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "MilSim")
	TArray<FMilInventoryItem> Items;

	float Get(const FGameplayTag& Supply) const;
	void Add(const FGameplayTag& Supply, float Amount);
	// Entnimmt hoechstens Amount; liefert die entnommene Menge
	float Remove(const FGameplayTag& Supply, float Amount);
	bool IsEmpty() const;
};

// Katalog der Gueterarten (aus den Data Assets): Gewicht/Volumen, Zuordnung Munitionsart -> Gueterart
struct MILSIMCORE_API FMilSupplyCatalog
{
	void Add(const UMilSupplyDefinition* Definition);
	const UMilSupplyDefinition* Find(const FGameplayTag& Supply) const;
	// Gueterart einer Munitionsart (MilSim.Ammo.*) bzw. Waffenkategorie (Zusatzwaffe); ungueltig, wenn keine zugeordnet
	FGameplayTag ForAmmo(const FGameplayTag& AmmoType) const;
	FGameplayTag ForWeaponClass(const FGameplayTag& WeaponClass) const;
	float WeightOf(const FMilInventory& Inventory) const;
	float VolumeOf(const FMilInventory& Inventory) const;
	// Wie viel von Supply passt noch hinein (Gewicht CapacityKg, Volumen CapacityM3; <= 0 = unbegrenzt)
	float MaxAddable(const FMilInventory& Inventory, const FGameplayTag& Supply, float CapacityKg, float CapacityM3) const;
	int32 Num() const { return ByTag.Num(); }

private:
	TMap<FGameplayTag, const UMilSupplyDefinition*> ByTag;
};

namespace MilSim::Supply
{
	// Bedarf eines Soldaten bis zum Sollbestand (Ausstattung der Einheitendefinition)
	struct FSoldierNeed
	{
		int32 Rounds = 0;			// Patronen bis alle MagazineCount Magazine voll sind
		int32 Grenades = 0;
		int32 SecondaryAmmo = 0;
		bool IsZero() const { return Rounds <= 0 && Grenades <= 0 && SecondaryAmmo <= 0; }
	};
	MILSIMCORE_API FSoldierNeed SoldierNeed(const FMilUnitWeaponState& Weapon, int32 MagazineCapacity, int32 MagazineCount,
		int32 Grenades, int32 GrenadeTarget, int32 SecondaryAmmo, int32 SecondaryTarget);

	// Magazine auffuellen: zuerst angebrochene/leere Reservemagazine, dann das eingesetzte, dann neue bis MagazineCount.
	// Liefert die verbrauchten Patronen (hoechstens AvailableRounds)
	MILSIMCORE_API int32 RefillMagazines(FMilUnitWeaponState& Weapon, int32 MagazineCapacity, int32 MagazineCount, int32 AvailableRounds);

	// Anteil des Sollbestands an Patronen (0..1), z. B. fuer Bedarfsmeldungen
	MILSIMCORE_API float RoundsFraction(const FMilUnitWeaponState& Weapon, int32 MagazineCapacity, int32 MagazineCount);
}
