#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilVehicleStore.h"
#include "MilSaveGame.generated.h"

class UMilUnitSubsystem;
class UMilVehicleSubsystem;
class UMilOrganizationSubsystem;

// Speichern und Laden (Kapitel SL, SL-M1): Ein Spielstand haelt den Zustand der Simulation, nicht die Darstellung.
// Einheiten und Gliederung sind reflektierte Datentypen mit SaveGame-Feldern und werden als Archiv abgelegt; der
// Fahrzeugspeicher ist kein reflektierter Typ, seine Felder stehen einzeln in FMilSavedVehicle.
//
// Grundsaetze (docs/CONCEPT_SAVELOAD.md): dauerhafte IDs bleiben erhalten, nach dem Laden werden ID-Tabellen und
// ID-Allokatoren nachgezogen, und das Format nennt seine Version.

// Ein Fahrzeug im Spielstand
USTRUCT()
struct FMilSavedVehicle
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) FMilVehicleId Id;
	UPROPERTY(SaveGame) FSoftObjectPath Definition;
	UPROPERTY(SaveGame) FGameplayTag Faction;
	UPROPERTY(SaveGame) FMilOrgId Org;
	UPROPERTY(SaveGame) FVector Location = FVector::ZeroVector;
	UPROPERTY(SaveGame) float Yaw = 0.f;
	UPROPERTY(SaveGame) float Speed = 0.f;
	UPROPERTY(SaveGame) FVector TargetLocation = FVector::ZeroVector;
	UPROPERTY(SaveGame) TArray<FVector> Waypoints;
	UPROPERTY(SaveGame) int32 NextWaypoint = 0;
	UPROPERTY(SaveGame) float Altitude = 0.f;
	UPROPERTY(SaveGame) bool bAirborne = false;
	UPROPERTY(SaveGame) float Fuel = 0.f;
	UPROPERTY(SaveGame) bool bEngineOn = false;
	UPROPERTY(SaveGame) bool bDestroyed = false;
	UPROPERTY(SaveGame) int32 RandomSeed = 0;
	UPROPERTY(SaveGame) FMilVehicleId Carrier;		// B-M3/B-M11: getragen von
	UPROPERTY(SaveGame) TArray<float> ZoneHealth;
	UPROPERTY(SaveGame) TArray<FMilUnitId> Seats;
	UPROPERTY(SaveGame) int32 Countermeasures = 0;
	UPROPERTY(SaveGame) int32 SmokeSalvosUsed = 0;
};

UCLASS()
class MILSIMGAME_API UMilSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	// Format des Spielstands. Beim Laden wird geprueft: neuere Staende werden abgelehnt, aeltere wo moeglich
	// uebernommen (Migration ab SL-M5).
	static constexpr int32 CurrentFormatVersion = 1;

	UPROPERTY(SaveGame) int32 FormatVersion = CurrentFormatVersion;
	UPROPERTY(SaveGame) FString DisplayName;
	UPROPERTY(SaveGame) FString MapPackage;
	UPROPERTY(SaveGame) FDateTime SavedAt;
	UPROPERTY(SaveGame) int32 UnitCount = 0;
	UPROPERTY(SaveGame) int32 VehicleCount = 0;

	// Archive der reflektierten Datentypen (FMilUnitStore, FMilOrganizationModel)
	UPROPERTY(SaveGame) TArray<uint8> UnitStoreData;
	UPROPERTY(SaveGame) TArray<uint8> OrganizationData;

	UPROPERTY(SaveGame) TArray<FMilSavedVehicle> Vehicles;
};

// Speichern und Laden zur Laufzeit (SL-M1)
UCLASS()
class MILSIMGAME_API UMilSaveSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Spielstand aus dem laufenden Gefecht erzeugen bzw. in einen Platz schreiben
	UMilSaveGame* CreateSnapshot(const FString& DisplayName) const;
	bool SaveToSlot(const FString& SlotName, const FString& DisplayName = FString());

	// Spielstand anwenden bzw. aus einem Platz laden. Der Zustand der Simulation wird dabei ersetzt.
	bool ApplySnapshot(const UMilSaveGame& Save, FString* OutReason = nullptr);
	bool LoadFromSlot(const FString& SlotName, FString* OutReason = nullptr);

	static bool SlotExists(const FString& SlotName);
	static bool DeleteSlot(const FString& SlotName);

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
};
