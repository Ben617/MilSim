#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "MilStructure.h"
#include "MilEngineeringSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilCrewSubsystem;
class UMilCoverSubsystem;
class AActor;

// Bauwerk in der Welt (ENG-M1): Simulationsdaten; Darstellung ueber AMilStructureActor
struct FMilStructureState
{
	TObjectPtr<const UMilStructureDefinition> Definition;
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
	FGameplayTag Faction;			// leer = neutral (jeder nutzt es)
	float Health = 0.f;
	float BuildProgress = 1.f;		// 0..1 (ENG-M2: Baustelle)
	TWeakObjectPtr<AActor> Actor;
	bool bDestroyed = false;
};

// Pioniere/Feldbefestigung (Kapitel Pioniere): Bauwerksspeicher, Zuordnung Soldat -> Bauwerk (in Stellung), Schutzfaktor bei
// Treffern/Explosionen, Plaetze als Deckungspunkte. Zuordnung gebuendelt alle 0,5 s ueber das Raumraster.
UCLASS()
class MILSIMGAME_API UMilEngineeringSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	void SimulateStep(float StepSeconds);

	int32 RegisterStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction,
		float BuildProgress = 1.f, AActor* Actor = nullptr);
	TConstArrayView<FMilStructureState> GetStructures() const { return Structures; }

	// Bauwerk, in dem der Soldat steht (INDEX_NONE = keins); Stand der letzten Zuordnung
	int32 GetStructureOfUnit(int32 UnitIndex) const { return StructureOfUnit.IsValidIndex(UnitIndex) ? StructureOfUnit[UnitIndex] : INDEX_NONE; }
	// Schadensfaktor fuer einen Soldaten (1 = ungeschuetzt); Impact: Einschlagort (Volltreffer im Steilfeuer ohne Schutz)
	float DamageFactor(int32 UnitIndex, EMilStructureThreat Threat, const FVector* Impact = nullptr) const;

	// Zuordnung sofort neu bestimmen (Tests, Szenariostart)
	void UpdateOccupancy();

	static constexpr float UpdateSeconds = 0.5f;

private:
	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCrewSubsystem> CrewSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilCoverSubsystem> CoverSubsystem;
	UPROPERTY(Transient) TArray<TObjectPtr<const UMilStructureDefinition>> KeepDefinitions;

	TArray<FMilStructureState> Structures;
	TArray<int32> StructureOfUnit;
	float Accumulator = 0.f;
};
