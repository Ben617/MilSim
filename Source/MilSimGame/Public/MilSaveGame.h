#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilScenarioSetup.h"
#include "MilVehicleStore.h"
#include "MilSaveGame.generated.h"

class UMilUnitSubsystem;
class UMilVehicleSubsystem;
class UMilOrganizationSubsystem;
class UMilScenarioSubsystem;
class UMilSimulationSubsystem;
class UMilWorldSubsystem;
class UMilWorldDescription;

// Speichern und Laden (Kapitel SL, SL-M1): Ein Spielstand haelt den Zustand der Simulation, nicht die Darstellung.
// Einheiten und Gliederung sind reflektierte Datentypen mit SaveGame-Feldern und werden als Archiv abgelegt; der
// Fahrzeugspeicher ist kein reflektierter Typ, seine Felder stehen einzeln in FMilSavedVehicle.
//
// Grundsaetze (docs/CONCEPT_SAVELOAD.md): dauerhafte IDs bleiben erhalten, nach dem Laden werden ID-Tabellen und
// ID-Allokatoren nachgezogen, und das Format nennt seine Version.

// Stand des Szenarios (SL-M2): was der Szenarioaufbau nach dem Aufbau fuehrt - Zeit, Siegstand, Anfangsstaerken,
// die obersten Verbaende je Seite und die Aufstellungsraeume. Die Aufstellung selbst (Karte, Kraefte, Optionen,
// Weltparameter) steht als JSON daneben, weil FMilScenarioSetup schon einen JSON-Weg hat.
USTRUCT()
struct FMilSavedScenario
{
	GENERATED_BODY()

	UPROPERTY(SaveGame) bool bBuilt = false;
	UPROPERTY(SaveGame) float Elapsed = 0.f;
	UPROPERTY(SaveGame) bool bDecided = false;
	UPROPERTY(SaveGame) int32 Winner = INDEX_NONE;
	UPROPERTY(SaveGame) int32 InitialStrengthBlue = 0;
	UPROPERTY(SaveGame) int32 InitialStrengthRed = 0;
	UPROPERTY(SaveGame) TArray<FMilOrgId> OrgsBlue;
	UPROPERTY(SaveGame) TArray<FMilOrgId> OrgsRed;
	UPROPERTY(SaveGame) TArray<FMilDeploymentZone> Zones;
};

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

	// --- SL-M2: Welt und Szenario ---

	// Aufstellung als JSON (Karte, Seiten und Kraefte, Optionen, Siegbedingung, Startwert und Parameter der Welt)
	UPROPERTY(SaveGame) FString ScenarioJson;

	UPROPERTY(SaveGame) FMilSavedScenario Scenario;

	// Verstrichene Zeit und Takt: Der Schrittzaehler steuert die Staffelung des Simulations-LOD; ohne ihn liefe
	// die Staffelung nach dem Laden anders als vorher.
	UPROPERTY(SaveGame) int64 SimulatedSteps = 0;

	// Welt: Liegt die Weltbeschreibung als Asset vor, steht hier nur ihr Pfad. Eine zur Laufzeit erzeugte oder im
	// Karteneditor bearbeitete Beschreibung gehoert dagegen in den Spielstand - sie laesst sich aus dem Startwert
	// allein nicht zurueckholen, sobald jemand sie bearbeitet hat. Sie wird gepackt abgelegt (zlib).
	UPROPERTY(SaveGame) FString WorldAssetPath;
	UPROPERTY(SaveGame) bool bWorldEmbedded = false;
	UPROPERTY(SaveGame) TArray<uint8> WorldData;
	// Groesse der Weltbeschreibung vor dem Packen, nur zur Anzeige
	UPROPERTY(SaveGame) int32 WorldRawBytes = 0;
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
	// Die Karte muss dieselbe sein - ein Spielstand einer anderen Karte wird abgelehnt (der Kartenwechsel kommt
	// mit der Oberflaeche in SL-M4).
	bool ApplySnapshot(const UMilSaveGame& Save, FString* OutReason = nullptr);
	bool LoadFromSlot(const FString& SlotName, FString* OutReason = nullptr);

	// Speichern jederzeit, Stand am Taktende (Entscheidung des Benutzers 2026-10-26): Der Wunsch wird vorgemerkt
	// und vom Simulationssubsystem nach dem naechsten vollstaendigen Schritt ausgefuehrt, damit kein halb
	// ausgefuehrter Schritt im Spielstand landet. Ergebnis im Protokoll und ueber WasLastRequestSaved abfragbar.
	void RequestSave(const FString& SlotName, const FString& DisplayName = FString());
	bool HasPendingSave() const { return bPendingSave; }
	// Vom Simulationssubsystem am Ende eines Schritts aufgerufen; true, wenn dabei gespeichert wurde
	bool ProcessPendingSave();

	// Kartenpaket ohne das Praefix der Editor-Vorschau (UEDPIE_0_...), damit ein im Editor gezogener Stand auch
	// im fertigen Spiel zur Karte passt
	static FString NormalizeMapPackage(const FString& Package);

	static bool SlotExists(const FString& SlotName);
	static bool DeleteSlot(const FString& SlotName);

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;

	// Welt, die aus einem Spielstand entstanden ist (haelt sie am Leben, solange die Karte laeuft)
	UPROPERTY(Transient) TObjectPtr<UMilWorldDescription> LoadedWorld;

	bool bPendingSave = false;
	FString PendingSlot;
	FString PendingDisplayName;
};
