#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilCombatValue.h"
#include "MilOrgAI.h"
#include "MilOrgAISubsystem.generated.h"

class UMilCommandSubsystem;
class UMilCoverSubsystem;
class UMilOrganizationSubsystem;
class UMilUnitSubsystem;

// KI fuer alle obersten Verbaende, die nicht zur Spielerfraktion gehoeren. Entscheidet im groben Takt
// (MilSim::OrgAI::Decide) und erteilt Befehle ausschliesslich ueber UMilCommandSubsystem (gleicher Weg wie der Spieler).
UCLASS()
class MILSIMGAME_API UMilOrgAISubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Vom UMilSimulationSubsystem im festen Takt
	void SimulateStep(float StepSeconds);

	// Zustand eines KI-Verbandes (false, wenn der Verband nicht von der KI gefuehrt wird)
	bool GetOrgState(FMilOrgId Org, EMilOrgAIState& OutState) const;

	// Fuehrungs-KI (D-M7): aktueller Modus und Ziel eines Grossverbandes (false, wenn nicht von ihr gefuehrt)
	bool GetCommandState(FMilOrgId Org, FMilCommandAIDecision& OutDecision) const;
	int32 NumCommandDecisions() const { return CommandDecisions; }

	// Entscheidungstakt neu beginnen (Szenariostart, siehe UMilSimulationSubsystem::ResetStepPhase)
	void ResetDecisionTimer() { DecisionTimer = 0.f; DecisionStep = 0; }

	// Kampfwert eines Verbandes (KA-M6) aus dem Simulationszustand - fuer die Strategie (ST-M2) und
	// Anzeigen. 0, wenn der Verband nicht mehr handlungsfaehig ist.
	float ComputeOrgValue(FMilOrgId Org) const;

	// Parameter (aus DefaultOrgAI); Szenarien und Tests duerfen sie fuer diese Welt anpassen
	const FMilOrgAIParams& GetParams() const { return Params; }
	FMilOrgAIParams& GetParamsMutable() { return Params; }

private:
	void DecideFor(FMilOrgId Org, FMilOrgAIMemory& Memory, float DeltaSeconds);
	// Fuehrungs-KI (D-M7)
	bool IsCommandEchelon(const FGameplayTag& Echelon) const;
	void DecideCommandFor(FMilOrgId Org);
	struct FCommandMemory { FMilCommandAIDecision Decision; int32 InitialUnits = 0; };
	// Koordination (KA-M7): Welcher Verband greift gerade welches Ziel an? Die Nachbarn derselben Fraktion
	// sehen den Anspruch im naechsten Takt und halten dasselbe Ziel nieder statt es zweimal anzugreifen.
	struct FAttackClaim { FGameplayTag Faction; FVector Target = FVector::ZeroVector; };
	TMap<FMilOrgId, FAttackClaim> AttackClaims;
	// Abrundung GK: naechster Zeitpunkt (Weltzeit), zu dem der Verband Graeben besetzt bzw. stuermt
	TMap<FMilOrgId, double> TrenchActionAt;
	TMap<FMilOrgId, FCommandMemory> CommandMemories;
	int32 CommandDecisions = 0;

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCommandSubsystem> CommandSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCoverSubsystem> CoverSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilVehicleSubsystem> VehicleSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilVehicleMovementSubsystem> VehicleMovementSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilPerceptionSubsystem> PerceptionSubsystem;

	// Kampfwert (KA-M6): Gewichte aus den Einstellungen bzw. dem Data Asset, einmal geholt
	const FMilCombatValueWeights& GetValueWeights() const;
	// Kampfwert eines Verbandes aus dem Simulationszustand (Soldaten, Fahrzeuge, Deckung, Erhoehung)
	float ComputeOwnValue(TConstArrayView<FMilUnitId> Active, TConstArrayView<FMilVehicleId> Vehicles, float AmmoFraction) const;
	// Geschaetzter Kampfwert der Gegenseite aus Kontaktzahlen
	float EstimateEnemyValue(int32 SoldierContacts, int32 VehicleContacts) const;
	mutable TOptional<FMilCombatValueWeights> CachedValueWeights;

	FMilOrgAIParams Params;
	TMap<FMilOrgId, FMilOrgAIMemory> Memories;
	float DecisionTimer = 0.f;
	// P5-M9: Entscheidungen je Verband gestaffelt ueber die Schritte (keine Befehlsspitze aller Verbaende zugleich)
	int64 DecisionStep = 0;
};
