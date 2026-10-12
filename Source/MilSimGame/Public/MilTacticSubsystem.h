#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilTactic.h"
#include "MilTacticSubsystem.generated.h"

class UMilCommandSubsystem;
class UMilOrderSubsystem;
class UMilOrganizationSubsystem;
class UMilUnitSubsystem;
class UMilPerceptionSubsystem;
class UMilCoverSubsystem;
struct FMilCommandRequest;
struct FMilOrder;

// Ein Teil einer laufenden Taktik (Untereinheit bzw. Einheitengruppe) mit seinem aktuellen Teilauftrag
struct FMilTacticPart
{
	TArray<FMilUnitId> Units;
	FMilCommandId Command;
	FString Name;
};

// Laufende Taktik eines Verbandes (T-M1)
struct FMilTacticOperation
{
	FMilCommandId Id;
	TObjectPtr<const UMilTacticDefinition> Definition;
	FGameplayTag Faction;
	FVector Target = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;	// Schwerpunkt -> Ziel bei Phasenbeginn
	TArray<FMilUnitId> Units;
	FString Name;					// Verband(e) fuer Anzeige/Log
	int32 Phase = 0;
	float SecondsInPhase = 0.f;
	int32 ActiveAtPhaseStart = 0;
	bool bPhaseComplete = false;
	TArray<FMilTacticPart> Parts;
	// Ueberschlagen: bewegter Teil (0/1)
	int32 MovingPart = 0;
	// Verteidigen: Feuer eroeffnet (vorher "Feuer halten")
	bool bFireOpened = false;
	// Verzoegern: Stellungsfolge, aktuelle Stellung, auf dem Weg, Staerke bei Ankunft
	TArray<FVector> DelayPositions;
	int32 DelayIndex = 0;
	bool bDelayMoving = false;
	int32 ActiveAtPosition = 0;
	// Von der Taktik erteilte Befehle (fremde Befehle an die Einheiten brechen die Taktik ab)
	TSet<FMilCommandId> Issued;
	int64 LastIssueStep = 0;
	FString Role;					// Anzeige: was gerade geschieht
	// Beobachten: gemeldete Kontakte (Einheiten), Feuer erwidert
	TSet<FMilUnitId> Reported;
	// Einbruch aktiv (N-M7)
	bool bCloseAssault = false;
};

// Taktikkapitel (T-M1 ... T-M6): fuehrt Taktiken (UMilTacticDefinition) als Phasen aus und erteilt dafuer normale Befehle
// (Bewegen, Verteidigen, Halten, Niederhalten, Einsatzregel) an die Teile des Verbandes. Eingang: Befehl MilSim.Command.Tactic
// (UMilCommandSubsystem::OnTacticCommand). Pruefung je Taktik alle UpdateInterval Schritte.
UCLASS()
class MILSIMGAME_API UMilTacticSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	void SimulateStep(float StepSeconds);

	const UMilTacticDefinition* FindDefinition(const FGameplayTag& Tactic) const;
	// Taktiken, die alle angegebenen Verbaende ausfuehren duerfen (Reihenfolge der Einstellungen)
	TArray<const UMilTacticDefinition*> GetTacticsFor(TConstArrayView<FMilOrgId> Orgs) const;
	const TArray<FMilTacticOperation>& GetOperations() const { return Operations; }
	const FMilTacticOperation* FindOperationOfUnit(FMilUnitId Unit) const;
	// Anzeige: "Ueberschlagend angreifen: Feuer und Bewegung - Teil A springt, Teil B ueberwacht"
	FString DescribeOperation(const FMilTacticOperation& Operation) const;

	static constexpr int32 UpdateInterval = 5;	// Schritte (0,25 s)
	static constexpr int32 IssueGraceSteps = 4;	// so lange nach eigenen Befehlen keine Abbruchpruefung (Befehle wirken im naechsten Schritt)
	static constexpr float ArrivedTolerance = 300.f;
	static constexpr double ContactFreshSeconds = 10.0;

private:
	UPROPERTY(Transient) TObjectPtr<UMilCommandSubsystem> CommandSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrderSubsystem> OrderSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilPerceptionSubsystem> PerceptionSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCoverSubsystem> CoverSubsystem;
	UPROPERTY(Transient) TObjectPtr<class UMilCombatSubsystem> CombatSubsystem;
	UPROPERTY(Transient) TArray<TObjectPtr<const UMilTacticDefinition>> Definitions;

	TArray<FMilTacticOperation> Operations;
	TSet<FMilCommandId> FinishedOrders;	// beendete Teilauftraege (OnOrderFinished)
	int64 StepIndex = 0;

	void OnTacticCommand(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units);
	void OnOrderFinished(const FMilOrder& Order);
	void EndOperation(int32 Index);

	// Phasen
	void StartPhase(FMilTacticOperation& Op, int32 Phase);
	// false = Taktik beenden
	bool UpdateOperation(FMilTacticOperation& Op);
	void StartBoundLeg(FMilTacticOperation& Op);
	void StartDefend(FMilTacticOperation& Op, const FVector& Center, const FVector& Front);
	void UpdateDefendFire(FMilTacticOperation& Op);
	void UpdateObserve(FMilTacticOperation& Op);
public:
	// Beobachten (T-M7): Meldung neuer Kontakte (Taktik, Kontakt-Einheit, Ort)
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FMilContactReported, FMilCommandId, FMilUnitId, const FVector&);
	FMilContactReported OnContactReported;
private:

	// Hilfen
	FMilCommandId Issue(FMilTacticOperation& Op, const FGameplayTag& Type, TConstArrayView<FMilUnitId> Units, const FVector& Target,
		FMilUnitId TargetUnit = FMilUnitId(), const FGameplayTag& Parameter = FGameplayTag());
	bool IsPartDone(const FMilTacticPart& Part) const;
	bool IsCancelled(const FMilTacticOperation& Op) const;
	TArray<FMilUnitId> ActiveUnits(TConstArrayView<FMilUnitId> Units) const;
	bool Centroid(TConstArrayView<FMilUnitId> Units, FVector& Out) const;
	// Teile: Untereinheiten des (einzigen) obersten Verbandes bzw. die obersten Verbaende; zu wenige -> Haelften nach Seitenlage
	void BuildElements(const FMilTacticOperation& Op, int32 MinCount, TArray<FMilTacticPart>& OutParts) const;
	// Naechster bekannter Gegner (Kontaktliste der Fraktion) zu einem Ort; false, wenn keiner
	bool FindNearestContact(const FGameplayTag& Faction, const FVector& From, float MaxDistance, FVector& OutLocation, FMilUnitId& OutUnit) const;
	FVector SnapToCover(const FVector& Location, float Radius) const;
};
