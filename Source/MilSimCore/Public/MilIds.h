#pragma once

#include "CoreMinimal.h"
#include "MilIds.generated.h"

// Stabile IDs fuer Simulationsobjekte.
// - Wert 0 ist ungueltig.
// - Vergabe fortlaufend durch die autoritative Seite (FMilIdAllocator), keine Wiederverwendung.
// - UI, Auswahl und Befehle referenzieren ausschliesslich IDs, nie Actor-Zeiger
//   (replizierbar, speicherbar, unabhaengig von der Darstellung / spaeter Mass-Entity).

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, SaveGame, Category = "MilSim")
	uint32 Value = 0;

	FMilUnitId() = default;
	explicit FMilUnitId(uint32 InValue) : Value(InValue) {}

	bool IsValid() const { return Value != 0; }
	bool operator==(const FMilUnitId& Other) const { return Value == Other.Value; }
	bool operator!=(const FMilUnitId& Other) const { return Value != Other.Value; }
	bool operator<(const FMilUnitId& Other) const { return Value < Other.Value; }
	friend uint32 GetTypeHash(const FMilUnitId& Id) { return ::GetTypeHash(Id.Value); }
	FString ToString() const { return FString::Printf(TEXT("U%u"), Value); }
};

// Fahrzeug (P5-M2): eigener Speicher, eigene ID-Folge
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, SaveGame, Category = "MilSim")
	uint32 Value = 0;

	FMilVehicleId() = default;
	explicit FMilVehicleId(uint32 InValue) : Value(InValue) {}

	bool IsValid() const { return Value != 0; }
	bool operator==(const FMilVehicleId& Other) const { return Value == Other.Value; }
	bool operator!=(const FMilVehicleId& Other) const { return Value != Other.Value; }
	bool operator<(const FMilVehicleId& Other) const { return Value < Other.Value; }
	friend uint32 GetTypeHash(const FMilVehicleId& Id) { return ::GetTypeHash(Id.Value); }
	FString ToString() const { return FString::Printf(TEXT("V%u"), Value); }
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrgId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, SaveGame, Category = "MilSim")
	uint32 Value = 0;

	FMilOrgId() = default;
	explicit FMilOrgId(uint32 InValue) : Value(InValue) {}

	bool IsValid() const { return Value != 0; }
	bool operator==(const FMilOrgId& Other) const { return Value == Other.Value; }
	bool operator!=(const FMilOrgId& Other) const { return Value != Other.Value; }
	bool operator<(const FMilOrgId& Other) const { return Value < Other.Value; }
	friend uint32 GetTypeHash(const FMilOrgId& Id) { return ::GetTypeHash(Id.Value); }
	FString ToString() const { return FString::Printf(TEXT("O%u"), Value); }
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCommandId
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, SaveGame, Category = "MilSim")
	uint32 Value = 0;

	FMilCommandId() = default;
	explicit FMilCommandId(uint32 InValue) : Value(InValue) {}

	bool IsValid() const { return Value != 0; }
	bool operator==(const FMilCommandId& Other) const { return Value == Other.Value; }
	bool operator!=(const FMilCommandId& Other) const { return Value != Other.Value; }
	bool operator<(const FMilCommandId& Other) const { return Value < Other.Value; }
	friend uint32 GetTypeHash(const FMilCommandId& Id) { return ::GetTypeHash(Id.Value); }
	FString ToString() const { return FString::Printf(TEXT("C%u"), Value); }
};

// Fortlaufende ID-Vergabe. Ein Allokator pro ID-Art und Welt; gehoert der autoritativen Seite.
USTRUCT()
struct MILSIMCORE_API FMilIdAllocator
{
	GENERATED_BODY()

	template <typename TId>
	TId Allocate()
	{
		check(NextValue != 0); // Ueberlauf nach 2^32 Vergaben
		return TId(NextValue++);
	}

	// Nach dem Laden eines Spielstands: sicherstellen, dass keine vorhandene ID erneut vergeben wird.
	void ReserveUpTo(uint32 HighestUsedValue)
	{
		NextValue = FMath::Max(NextValue, HighestUsedValue + 1);
	}

	uint32 PeekNextValue() const { return NextValue; }

private:
	UPROPERTY(SaveGame)
	uint32 NextValue = 1;
};
