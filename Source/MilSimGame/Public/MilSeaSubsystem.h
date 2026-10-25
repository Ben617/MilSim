#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilSeaSubsystem.generated.h"

class UMilVehicleSubsystem;
class UMilUnitSubsystem;
class UMilCrewSubsystem;

// Schiffsschaden (Kapitel B, B-M4): Ein Schiff geht nicht an einer Lebenspunktzahl unter, sondern an Wassereinbruch.
// Treffer in den Rumpf erzeugen ein Leck; die Besatzung haelt mit Leckabwehr dagegen. Steigt das Wasser ueber die
// Schwelle, sinkt das Schiff ueber eine Zeit und ist danach zerstoert.
//
// Besatzung (Entscheidung CONCEPT_SEA.md Paragraph 10 Nr. 5): Sie wird **zahlenmaessig** gefuehrt, nicht als
// einzelne Soldaten. Verluste und Gerettete sind Zahlen; echte Soldaten entstehen erst, wenn Landtruppen absitzen.
USTRUCT()
struct FMilShipState
{
	GENERATED_BODY()

	// Wassereinbruch 0..1 (1 = das Schiff geht unter)
	UPROPERTY() float Flooding = 0.f;
	// Restzeit bis zum Untergang, sobald der Wassereinbruch die Schwelle ueberschreitet
	UPROPERTY() float SinkingLeft = 0.f;
	UPROPERTY() bool bSinking = false;
	// Besatzung: Soll, noch an Bord, im Wasser (Schiffbruechige) und Verluste - alles nur als Zahl
	UPROPERTY() int32 CrewTotal = 0;
	UPROPERTY() int32 CrewAboard = 0;
	UPROPERTY() int32 CrewInWater = 0;
	UPROPERTY() int32 CrewLost = 0;
	// Anteil der Besatzung, der gerade Leckabwehr faehrt (bindet sie, bremst das Schiff)
	UPROPERTY() float DamageControl = 0.f;
};

UCLASS()
class MILSIMGAME_API UMilSeaSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMilSeaSubsystem, STATGROUP_Tickables); }
	virtual void Tick(float DeltaSeconds) override {}

	// Schiff anmelden (beim Erzeugen bzw. beim ersten Treffer); CrewTotal aus der Definition
	void RegisterShip(FMilVehicleId Ship, int32 CrewTotal);
	// Treffer in den Rumpf: erzeugt Wassereinbruch (Anteil 0..1 je nach Schaden und Groesse)
	void AddFlooding(FMilVehicleId Ship, float Amount);
	const FMilShipState* FindShip(FMilVehicleId Ship) const { return Ships.Find(Ship); }
	int32 NumShips() const { return Ships.Num(); }
	int32 NumSinking() const;

	// Schiffbruechige aufnehmen (Boot, Hubschrauber, Hospitalschiff): liefert die Zahl der Geretteten
	int32 RescueFrom(FMilVehicleId Ship, int32 Capacity);

	// Takt der Simulation (20 Hz): Wassereinbruch, Leckabwehr, Sinken, Schiffbruechige
	void SimulateStep(float StepSeconds);

	// Grenzwerte (B-M4)
	static constexpr float SinkThreshold = 1.f;			// ab hier geht das Schiff unter
	static constexpr float SinkSeconds = 60.f;			// Zeit vom Erreichen der Schwelle bis zum Untergang
	static constexpr float FloodPerSecond = 0.012f;		// Wassereinbruch waechst je Sekunde mit offenem Leck
	static constexpr float ControlPerSecond = 0.008f;	// Leckabwehr der vollen Besatzung
	static constexpr float SwimSeconds = 300.f;			// so lange haelt sich ein Schiffbruechiger ueber Wasser

private:
	UPROPERTY(Transient) TObjectPtr<UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;

	UPROPERTY() TMap<FMilVehicleId, FMilShipState> Ships;
	// Schiffbruechige: Restzeit je gesunkenem Schiff
	UPROPERTY() TMap<FMilVehicleId, float> SurvivorTimers;
	int32 LastVehicleCount = -1;	// nur bei Aenderung neu anmelden
};
