#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilDroneSubsystem.generated.h"

class UMilAirMunitionDefinition;

// Drohnen (Kapitel C, C-M5): Aufklaerungs- und Kampfdrohnen stehen unter unmittelbarem Befehl (Entscheidung des Benutzers
// 2026-10-20). Sie kreisen ueber einem Ort und melden, was sie sehen; Kampfdrohnen bekaempfen zugewiesene Ziele, Loitering
// Munition und FPV-Drohnen stuerzen sich hinein. Die Verbindung zum Bediener begrenzt die Reichweite.

UENUM(BlueprintType)
enum class EMilDroneTask : uint8
{
	Idle,		// ohne Auftrag (schwebt)
	Loiter,		// kreist ueber einem Ort und klaert auf
	Attack,		// fliegt ein zugewiesenes Ziel an
	Returning,	// Verbindung verloren: kehrt zum Bediener zurueck
	Landing,	// AU-M5: fliegt zum Bediener und landet beim Trupp
};

struct FMilDroneState
{
	FMilVehicleId Drone;
	FGameplayTag Faction;
	FMilUnitId Operator;			// Bediener am Boden (Verbindung)
	EMilDroneTask Task = EMilDroneTask::Idle;
	FVector Center = FVector::ZeroVector;	// Kreismittelpunkt bzw. Ziel
	FMilVehicleId TargetVehicle;
	float Angle = 0.f;				// Lage auf der Kreisbahn
	float ScanSeconds = 0.f;		// bis zur naechsten Aufklaerungsmeldung
	int32 ScanCursor = 0;			// Leistung: je Durchgang nur ein Ausschnitt der Einheiten
	int32 RoundsLeft = 0;			// Waffen der Kampfdrohne
	float AttackCooldown = 0.f;
	bool bExpendable = false;		// Loitering Munition / FPV: stuerzt sich ins Ziel
	bool bLanded = false;			// AU-M5: wieder beim Trupp gelandet - wird aus dem Betrieb genommen
};

UCLASS()
class MILSIMGAME_API UMilDroneSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	void SimulateStep(float StepSeconds);

	// Drohne in Betrieb nehmen (Bediener und Munition aus der Fahrzeugdefinition). bFromGround (AU-M5): startet am
	// Boden beim Trupp und steigt erst mit dem ersten Auftrag; sonst sofort in der Luft (Szenarien, Lasttest).
	bool Deploy(FMilVehicleId Drone, FMilUnitId Operator, FString* OutReason = nullptr, bool bFromGround = false);
	// AU-M5: zurueck zum Bediener und landen; danach ist die Drohne ausser Betrieb und kann neu starten
	bool Recall(FMilVehicleId Drone);
	// Ueber einem Ort kreisen und aufklaeren
	bool Loiter(FMilVehicleId Drone, const FVector& Center, FString* OutReason = nullptr);
	// Ziel zuweisen (Ort bzw. Fahrzeug); Loitering Munition und FPV stuerzen sich hinein
	bool AssignTarget(FMilVehicleId Drone, const FVector& Target, FMilVehicleId TargetVehicle = FMilVehicleId(), FString* OutReason = nullptr);

	const FMilDroneState* Find(FMilVehicleId Drone) const;
	TConstArrayView<FMilDroneState> GetDrones() const { return Drones; }
	int32 NumActive() const { return Drones.Num(); }
	int32 NumContactsReported() const { return ContactsReported; }
	int32 NumLaunches() const { return Launches; }
	int32 NumLandings() const { return Landings; }

	static constexpr float LoiterRadius = 8000.f;		// 80 m Kreisbahn
	static constexpr float ScanInterval = 0.5f;			// Aufklaerungsmeldung 2 Hz
	static constexpr float AttackRange = 4000.f;		// ab hier loest die Kampfdrohne aus
	static constexpr float ImpactRange = 800.f;			// Loitering Munition schlaegt ein
	static constexpr float AttackCooldownSeconds = 8.f;
	static constexpr float LandingRadius = 1500.f;		// AU-M5: so nah beim Bediener gilt die Drohne als zurueck
	// Leistung (C-M9): hoechstens so viele Sichtlinien je Drohne und Durchgang; der Rest folgt im naechsten
	static constexpr int32 ScanTraceBudget = 24;

private:
	TArray<FMilDroneState> Drones;
	int32 ContactsReported = 0;
	int32 Launches = 0;
	int32 Landings = 0;
	void UpdateDrone(FMilDroneState& State, float StepSeconds);
	void Scan(FMilDroneState& State);
	bool HasLink(const FMilDroneState& State) const;
};
