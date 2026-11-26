#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilPosture.h"
#include "MilFatigue.h"
#include "MilMorale.h"
#include "MilPerception.h"
#include "MilRealData.h"
#include "MilUnitDefinition.generated.h"

class UMilWeaponDefinition;

// Simulationsrelevante Werte eines Einheitentyps. Bewusst als eigenes Struct:
// wird in Phase 3 1:1 zu einem Mass-Const-Shared-Fragment.

// Koerperschutz (E-M2): Schutzklasse vergleichbar mit dem Durchschlag der Munition (Gewehr 5, Splitter 2); 0 = kein Schutz
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitProtection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0"))
	float Helmet = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0"))
	float Vest = 0.f;

	// Gewicht der Schutzausrüstung (Geschwindigkeit -0,5 % je kg)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection", meta = (ClampMin = "0", Units = "Kilograms"))
	float WeightKg = 0.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitStats
{
	GENERATED_BODY()

	// Normale Marschgeschwindigkeit in cm/s
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MoveSpeed = 150.f;

	// Geschwindigkeit fuer "schnell bewegen" in cm/s
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float FastMoveSpeed = 350.f;

	// Radius fuer Auswahl, Abstand und Formation in cm
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1", Units = "Centimeters"))
	float Radius = 40.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	// Unter diesem Anteil der Lebenspunkte: verwundet
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "0", ClampMax = "1"))
	float WoundedBelowFraction = 0.6f;

	// Unter diesem Anteil: kampfunfaehig
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "0", ClampMax = "1"))
	float IncapacitatedBelowFraction = 0.15f;

	// Wirkung je Haltung (Stehen/Knien/Liegen); fehlende Haltungen gelten neutral
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Posture")
	TArray<FMilPostureModifiers> Postures;

	// Moral und Unterdrueckung (P4-M6)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Morale")
	FMilMoraleParams Morale;

	// Erschoepfung (UT-M4): steigt bei Anstrengung, sinkt in Ruhe; wirkt auf Tempo und Treffsicherheit
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fatigue")
	FMilFatigueParams Fatigue;

	// Sichtweite und Signatur (P5-M1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception")
	FMilPerceptionParams Perception;

	// Koerperschutz (E-M2)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Protection")
	FMilUnitProtection Protection;
};

// Datengetriebene Definition eines Einheitentyps (Soldat, spaeter Fahrzeug).
// Darstellung (Mesh/Actor-Klasse) folgt in M2 getrennt von den Simulationswerten.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilUnitDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit")
	FText DisplayName;

	// Reales Modell (Block E Realdaten): Nation, Bezeichnung, Stand, Typvorlage, Herkunft; leer = generischer Typ
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real")
	FMilRealIdentity Real;

	// z. B. MilSim.UnitCategory.Infantry
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit", meta = (Categories = "MilSim.UnitCategory"))
	FGameplayTagContainer CategoryTags;

	// Faehigkeiten der Spezialisierung (E-M7), z. B. MilSim.Ability.HeliPilot (Sitzregel), MilSim.Ability.Radio
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit", meta = (Categories = "MilSim.Ability"))
	FGameplayTagContainer Abilities;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit")
	FMilUnitStats Stats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	TObjectPtr<const UMilWeaponDefinition> PrimaryWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit", meta = (Categories = "MilSim.Posture"))
	FGameplayTag DefaultPosture;

	// Mitgefuehrte Magazine inklusive des eingesetzten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = "0"))
	int32 MagazineCount = 7;

	// Erfahrungsstufe beim Erzeugen (Index in UMilExperienceDefinition::Levels; -1 = Standardstufe), N-M1
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit")
	int32 StartExperienceLevel = -1;

	// Kapitel AU: Ausbildungsstufen beim Erzeugen (Index in UMilTrainingDefinition; -1 = Vorgabe der Definition)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit")
	int32 StartCraftLevel = -1;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit")
	int32 StartPhysicalLevel = -1;

	// Handgranaten je Soldat (N-M4)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit", meta = (ClampMin = "0"))
	int32 GrenadeCount = 2;

	// Nebelhandgranaten je Soldat (Z-M2)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Unit", meta = (ClampMin = "0"))
	int32 SmokeGrenadeCount = 1;

	// Zusatzwaffe (E-M6): Panzerfaust, Granatpistole, Signal-/Leuchtpistole, Sprengladung; leer = keine
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment")
	TObjectPtr<const UMilWeaponDefinition> SecondaryWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Equipment", meta = (ClampMin = "0"))
	int32 SecondaryAmmo = 0;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
