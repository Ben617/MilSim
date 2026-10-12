#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilTactic.generated.h"

// Taktikkapitel (T-M1): eine Taktik ist eine Folge von Phasen. Jede Phase hat ein Verhalten (Bewegen, Ueberschlagen,
// Verteidigen, Verzoegern) und Wechselbedingungen. Taktiken sind Daten (UMilTacticDefinition); Bedingungen und Geometrie
// sind reine Funktionen (testbar, reproduzierbar). Ausfuehrung: UMilTacticSubsystem (Game) ueber den normalen Befehlsweg.

UENUM(BlueprintType)
enum class EMilTacticBehavior : uint8
{
	Move,		// alle zum Ziel (Formation; schnell, wenn bFast); fertig, wenn angekommen
	Bound,		// ueberschlagen: zwei Teile im Wechsel - einer ueberwacht/haelt nieder, der andere springt am anderen vorbei
	Defend,		// Stellungen am Ziel beziehen (Abschnitte quer zur Front, in Deckung), Feuer erst ab Feuereroeffnungsentfernung
	Delay,		// verzoegern: Stellungsfolge zum Ziel; je Stellung kaempfen, bei Ausloeser auf die naechste ausweichen
	Observe,	// beobachten (T-M7): liegend, Feuer halten, Kontakte melden; erst bei Entdeckung/Beschuss Feuer erwidern
};

UENUM(BlueprintType)
enum class EMilTacticCondition : uint8
{
	PhaseComplete,		// Verhalten der Phase ist abgeschlossen (angekommen, Stellungen bezogen)
	EnemyCloserThan,	// naechster bekannter Gegner naeher als Value (cm)
	LossesAtLeast,		// Verluste seit Phasenbeginn mindestens Value (Anteil 0..1)
	TimeInPhase,		// Value Sekunden in der Phase
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilTacticTransition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	EMilTacticCondition Condition = EMilTacticCondition::PhaseComplete;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	float Value = 0.f;

	// Folgephase (Index); -1 = Taktik beendet (die zuletzt erteilten Auftraege bleiben bestehen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	int32 NextPhase = -1;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilTacticPhase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	EMilTacticBehavior Behavior = EMilTacticBehavior::Move;

	// Bewegen schnell (Sprung, Einbruch, Ausweichen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	bool bFast = false;

	// Einsatzregel der sich bewegenden Teile (leer = unveraendert)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Categories = "MilSim.ROE"))
	FGameplayTag ROE;

	// In Reihenfolge geprueft, erste zutreffende gilt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	TArray<FMilTacticTransition> Transitions;

	// Einbruch (N-M7): Handgranaten auf Gegner in Deckung, Nahkampf auf kurze Distanz
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	bool bCloseAssault = false;
};

// Taktik als Data Asset (Angriff, ueberschlagend angreifen, Ausweichen, ueberschlagend ausweichen, Verzoegern, Verteidigen)
UCLASS(BlueprintType)
class MILSIMCORE_API UMilTacticDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	// z. B. MilSim.Tactic.BoundingAttack
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Categories = "MilSim.Tactic"))
	FGameplayTag TacticTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	FText DisplayName;

	// Ebenen, die die Taktik ausfuehren duerfen (leer = alle)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Categories = "MilSim.Echelon"))
	FGameplayTagContainer Echelons;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic")
	TArray<FMilTacticPhase> Phases;

	// Ueberschlagen: Sprunglaenge
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float BoundDistance = 4000.f;

	// Ueberwachender Teil haelt bekannte Gegner bis zu dieser Entfernung nieder
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float OverwatchRange = 40000.f;

	// Verteidigen: seitlicher Abstand der Abschnitte, Suchradius fuer Deckung, Feuereroeffnungsentfernung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float SectorSpacing = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float CoverSearchRadius = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float OpenFireDistance = 25000.f;

	// Verzoegern: Abstand der Stellungen, Ausloeser (Gegner naeher als, Verluste je Stellung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float PositionSpacing = 15000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float DelayTriggerDistance = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (ClampMin = "0", ClampMax = "1"))
	float DelayLossFraction = 0.25f;

	// Beobachten: Kontakte in dieser Entfernung werden gemeldet
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactic", meta = (Units = "Centimeters"))
	float ObserveRange = 60000.f;
};

// Lage einer laufenden Taktik fuer die Wechselbedingungen
struct FMilTacticSnapshot
{
	bool bPhaseComplete = false;
	float NearestEnemyDistance = TNumericLimits<float>::Max();
	float LossesSincePhaseStart = 0.f;
	float SecondsInPhase = 0.f;
};

// Element fuer Aufteilung/Abschnitte (Untereinheit oder Einheitengruppe) mit Schwerpunkt
struct FMilTacticElement
{
	int32 Key = INDEX_NONE;		// Index des Aufrufers
	FVector Center = FVector::ZeroVector;
};

namespace MilSim::Tactics
{
	MILSIMCORE_API bool IsConditionMet(const FMilTacticTransition& Transition, const FMilTacticSnapshot& Snapshot);
	// Erste zutreffende Wechselbedingung (Index in Phase.Transitions) oder INDEX_NONE
	MILSIMCORE_API int32 FindTransition(const FMilTacticPhase& Phase, const FMilTacticSnapshot& Snapshot);

	// In zwei Teile aufteilen: nach seitlicher Lage quer zu Direction abwechselnd A/B (links beginnt mit A); OutA/OutB = Keys
	MILSIMCORE_API void SplitInTwo(TConstArrayView<FMilTacticElement> Elements, const FVector& Direction, TArray<int32>& OutA, TArray<int32>& OutB);

	// Sprungziel des bewegten Teils (ueberschlagen): entlang Direction um BoundDistance ueber den ueberwachenden Teil hinaus,
	// hoechstens bis zur Ziellinie (Target quer zu Direction). Liefert die Strecke entlang Direction (0 = am Ziel).
	MILSIMCORE_API float ComputeBoundStep(const FVector& MovingCenter, const FVector& OverwatchCenter, const FVector& Target, const FVector& Direction,
		float BoundDistance);

	// Verzoegern: Stellungen von Start zum Ziel im Abstand Spacing (ohne Start, Ziel immer als letzte Stellung)
	MILSIMCORE_API void ComputeDelayPositions(const FVector& Start, const FVector& Final, float Spacing, TArray<FVector>& OutPositions);

	// Abschnitte: Count Orte nebeneinander quer zur Front (Front = Blickrichtung zum Feind), Abstand Spacing, links -> rechts
	MILSIMCORE_API void ComputeSectorPositions(const FVector& Center, const FVector& Front, int32 Count, float Spacing, TArray<FVector>& OutPositions);
}
