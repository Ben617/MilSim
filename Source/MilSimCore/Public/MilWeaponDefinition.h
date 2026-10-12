#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilWeaponDefinition.generated.h"

// Simulationswerte einer Waffe (spaeter Mass-Const-Shared-Fragment).
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWeaponStats
{
	GENERATED_BODY()

	// Munitionsart (MilSim.Ammo.*), bestimmt kompatible Magazine
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (Categories = "MilSim.Ammo"))
	FGameplayTag AmmoType;

	// Entfernung, bis zu der gezielt bekaempft wird
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Centimeters"))
	float EffectiveRange = 30000.f;

	// Groesste Schussentfernung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Centimeters"))
	float MaxRange = 60000.f;

	// Streuung (halber Kegelwinkel) unter Grundbedingungen; Haltung/Bewegung wirken spaeter als Faktor
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Degrees"))
	float DispersionDegrees = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	float RoundsPerMinute = 600.f;

	// Schuss pro Feuerstoss (1 = Einzelfeuer)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 BurstLength = 3;

	// Pause zwischen Feuerstoessen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Seconds"))
	float BurstPauseSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0"))
	float Damage = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 MagazineCapacity = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Seconds"))
	float ReloadSeconds = 2.5f;

	// Ab dieser Entfernung wird ein Geschoss mit Flugzeit simuliert, darunter Sofortstrahl
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Centimeters"))
	float ProjectileThresholdDistance = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float MuzzleVelocity = 90000.f;

	// Hoerweite eines Schusses (P5-M1): Gegner im Umkreis erhalten einen ungefaehren Kontakt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0", Units = "Centimeters"))
	float ShotNoiseRange = 50000.f;

	// Durchschlag gegen Fahrzeugpanzerung (P5-M5, abstrahiert, mm); Munitionssorten einer Waffenstation ersetzen ihn
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ballistics", meta = (ClampMin = "0"))
	float Penetration = 5.f;

	// Waffenkategorie (E-M5, MilSim.WeaponClass.*): bestimmt u. a. den Schadensfaktor gegen Fahrzeuge; leer = Gewehr
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ballistics", meta = (Categories = "MilSim.WeaponClass"))
	FGameplayTag WeaponClass;

	float GetShotInterval() const { return 60.f / FMath::Max(1.f, RoundsPerMinute); }
};

// Datengetriebene Waffe. PLATZHALTER-Werte, keine reale Waffe nachgebildet.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilWeaponDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FMilWeaponStats Stats;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
