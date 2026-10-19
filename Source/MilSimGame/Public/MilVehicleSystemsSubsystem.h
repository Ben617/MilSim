#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilVehicleSystemsSubsystem.generated.h"

// Fahrzeugsysteme (Kapitel A): Deichsel (Anhaenger ziehen, A-M6), Aufbauzustand von Geraeten (Radar, Mast, Schuessel, Werfer;
// abgebaut / im Aufbau / betriebsbereit), Stellungswechsel der Fahrzeugartillerie nach dem Feuerauftrag. Laeuft im Simulationsschritt
// nach der Fahrzeugbewegung.
UCLASS()
class MILSIMGAME_API UMilVehicleSystemsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	void SimulateStep(float StepSeconds);

	// Anhaenger (A-M6): Zugfahrzeug (Faehigkeit Tow) faehrt vor den Anhaenger (Faehigkeit Trailer) und koppelt an
	bool StartTow(FMilVehicleId Tractor, FMilVehicleId Trailer, FString* OutReason = nullptr);
	// Abkoppeln: der Anhaenger beginnt mit dem Aufbau
	bool Unhitch(FMilVehicleId Tractor);
	FMilVehicleId GetTrailerOf(FMilVehicleId Tractor) const;
	bool IsTowed(FMilVehicleId Trailer) const { return Tows.Contains(Trailer); }
	bool IsHitching(FMilVehicleId Tractor) const { return PendingHitch.Contains(Tractor); }
	// Geschwindigkeitsfaktor des Zugfahrzeugs (Gewicht des Anhaengers)
	float GetTowSpeedFactor(FMilVehicleId Tractor) const;

	// Aufbau (A-M6/A-M7): Geraet betriebsbereit (ohne Aufbauzeit: immer, ausser gezogen); Fortschritt 0..1
	bool IsOperational(FMilVehicleId Vehicle) const;
	float GetSetupProgress(FMilVehicleId Vehicle) const;

	// Stellungswechsel (A-M6): nach jedem Feuerauftrag automatisch, je Verband abschaltbar
	void SetRelocate(FMilOrgId Org, bool bEnabled);
	bool IsRelocateEnabled(FMilOrgId Org) const { return !NoRelocate.Contains(Org); }
	int32 NumRelocations() const { return Relocations; }

private:
	void UpdateTows(float StepSeconds);
	void UpdateSetups(float StepSeconds);
	void UpdateRelocation();
	FVector HitchPoint(FMilVehicleId Tractor, FMilVehicleId Trailer) const;

	TMap<FMilVehicleId, FMilVehicleId> Tows;			// Anhaenger -> Zugfahrzeug
	TMap<FMilVehicleId, FMilVehicleId> PendingHitch;	// Zugfahrzeug -> Anhaenger
	struct FSetup { float Still = 0.f; float Timer = 0.f; bool bReady = false; };
	TMap<FMilVehicleId, FSetup> Setups;
	TSet<FMilOrgId> NoRelocate;
	TMap<FMilVehicleId, FVector> ActiveMissions;		// Fahrzeug mit laufendem Feuerauftrag -> Ziel
	float RelocationTimer = 0.f;
	int32 Relocations = 0;
};
