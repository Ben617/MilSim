#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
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
	// Radar ein-/ausschalten (C-M6, SEAD): abgeschaltet erfasst es nichts, verliert aber den Anti-Radar-Flugkoerper
	void SetRadarActive(FMilVehicleId Vehicle, bool bActive);
	bool IsRadarActive(FMilVehicleId Vehicle) const;
	// Naechstes strahlendes Radar einer anderen Seite (Ziel fuer Anti-Radar-Flugkoerper)
	FMilVehicleId FindEmittingRadar(const FGameplayTag& AttackerFaction, const FVector& From, float MaxRange) const;
	float GetSetupProgress(FMilVehicleId Vehicle) const;

	// Stellungswechsel (A-M6): nach jedem Feuerauftrag automatisch, je Verband abschaltbar
	void SetRelocate(FMilOrgId Org, bool bEnabled);
	bool IsRelocateEnabled(FMilOrgId Org) const { return !NoRelocate.Contains(Org); }
	int32 NumRelocations() const { return Relocations; }

	// Sensoren (A-M7): eigene betriebsbereite Radare (Feuerleitbereich), Ortungen der Artillerieortung
	bool HasRadarCoverage(const FGameplayTag& Faction, const FVector& Location) const;
	// NV-M2: groesste Reichweite eines Luftraumradars im Feuerleitbereich (0 = keines) - ein Startgeraet mit Zuweisung
	// bekaempft Luftziele so weit, wie das zuweisende Radar sieht, nicht nur so weit wie die eigene Optik
	float GetAirCoverageRange(const FGameplayTag& Faction, const FVector& Location) const;
	int32 NumCounterBatteryDetections() const { return CounterBatteryDetections; }

	// Fernmelde und ELOKA (A-M8): Faktor auf den Befehlsverzug der Fraktion am Ort (Stoeren x JamDelayFactor, Relais x CommsRelayFactor)
	float GetCommandDelayFactor(const FGameplayTag& Faction, const FVector& Location) const;
	int32 NumDirectionFindings() const { return DirectionFindings; }

	// Brueckenlegepanzer (A-M9): faehrt vor das Gewaesser, legt die Bruecke (Bauwerk mit Traglast) quer davor bzw. nimmt sie wieder auf
	bool StartLayBridge(FMilVehicleId Vehicle, const FVector& Target, FString* OutReason = nullptr);
	bool StartRecoverBridge(FMilVehicleId Vehicle, FString* OutReason = nullptr);
	int32 GetLaidBridge(FMilVehicleId Vehicle) const { const int32* S = LaidBridges.Find(Vehicle); return S ? *S : INDEX_NONE; }
	bool IsBridgeBusy(FMilVehicleId Vehicle) const { return BridgeTasks.Contains(Vehicle); }
	static constexpr float BridgeSeconds = 30.f;

private:
	void UpdateTows(float StepSeconds);
	void UpdateSetups(float StepSeconds);
	void UpdateRelocation();
	void UpdateSensors();
	FVector HitchPoint(FMilVehicleId Tractor, FMilVehicleId Trailer) const;

	TMap<FMilVehicleId, FMilVehicleId> Tows;			// Anhaenger -> Zugfahrzeug
	TMap<FMilVehicleId, FMilVehicleId> PendingHitch;	// Zugfahrzeug -> Anhaenger
	struct FSetup { float Still = 0.f; float Timer = 0.f; bool bReady = false; };
	TMap<FMilVehicleId, FSetup> Setups;
	TSet<FMilOrgId> NoRelocate;
	TMap<FMilVehicleId, FVector> ActiveMissions;		// Fahrzeug mit laufendem Feuerauftrag -> Ziel
	float RelocationTimer = 0.f;
	int32 Relocations = 0;
	struct FRadar { FMilVehicleId Vehicle; FGameplayTag Faction; FVector Location = FVector::ZeroVector; bool bAir = false; bool bCounterBattery = false;
		float Range = 0.f; }; // C-M8: eigene Reichweite (0 = Projekteinstellung)
	TArray<FRadar> Radars;
	// A-M8: betriebsbereite Fernmelde-/ELOKA-Geraete
	struct FEmitter { FMilVehicleId Vehicle; FGameplayTag Faction; FVector Location = FVector::ZeroVector; bool bJammer = false; bool bFinder = false; bool bMast = false; bool bSatellite = false;
		float RelayRange = 0.f; }; // C-M8: eigene Reichweite des Relais (0 = Projekteinstellung)
	TArray<FEmitter> Emitters;
	int32 DirectionFindings = 0;
	float DirectionFindingTimer = 0.f;
	double LastDirectionFindingReport = -1000.0;
	void UpdateDirectionFinding();
	struct FBridgeTask { FVector Target = FVector::ZeroVector; FVector Approach = FVector::ZeroVector; float Yaw = 0.f; float Timer = 0.f; bool bRecover = false; };
	TMap<FMilVehicleId, FBridgeTask> BridgeTasks;
	TMap<FMilVehicleId, int32> LaidBridges;
	void UpdateBridges(float StepSeconds);
	int32 CounterBatteryDetections = 0;
	double LastCounterBatteryReport = -1000.0;
	double SensorTime = 0.0;
};
