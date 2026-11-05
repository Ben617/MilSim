#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
class UMilTacticalProfile;

#include "MilStrategy.generated.h"

// Strategie (Kapitel ST, docs/CONCEPT_STRATEGY.md): die Absicht einer Seite **vor** dem Gefecht.
//
// Bisher begann ein Gefecht ohne Absicht: Jede Seite bekam im Menue hoechstens "angreifen" oder "verteidigen"
// (`EMilScenarioAIOrder`), und ab dem Start entschied jeder Verband fuer sich (`MilSim::OrgAI::DecideCommand`)
// nach Kontakt und Kraefteverhaeltnis. Es gab keinen Plan, der die Verbaende verbindet, keinen Schwerpunkt und
// keine Reserve.
//
// Eine Strategie ist ein Data Asset, kein Code - wie das taktische Profil (UT-M1). Sie beschreibt eine
// **Absicht**, keine Befehlsfolge: wie viel Kraft in den Hauptstoss geht, wo er liegt, wie breit vorgegangen
// wird, was zurueckgehalten wird, wie tief gestaffelt wird. Daraus macht `MilSim::Strategy::MakePlan` einen
// Plan mit Streifen, Zielen und Rollen; die Fuehrungs-KI handelt danach (ST-M4) und passt ihn an (ST-M5).
//
// Alle Zahlen in den Vorlagen sind Platzhalter, auf Plausibilitaet geprueft, nicht gebalanciert.

UENUM(BlueprintType)
enum class EMilStrategyRole : uint8
{
	Attack,		// Angriffsstrategie
	Defend,		// Abwehrstrategie
};

// Wo der Schwerpunkt liegt. `WeakestGap` entscheidet erst zur Laufzeit (schwaechste Stelle der Feindlage);
// ohne Feindlage faellt er auf die Mitte zurueck.
UENUM(BlueprintType)
enum class EMilMainEffortSide : uint8
{
	Left,
	Right,
	Center,
	WeakestGap,
};

// Wie zuegig vorgegangen wird (wirkt auf die Marschart, UT-M10)
UENUM(BlueprintType)
enum class EMilStrategyPace : uint8
{
	Careful,	// vorsichtig: gedeckt, langsam
	Steady,
	Fast,		// zuegig: Zeit vor Deckung
};

// Auftrag eines Verbandes innerhalb des Plans
UENUM(BlueprintType)
enum class EMilStrategyTask : uint8
{
	None,
	MainEffort,	// Hauptstoss bzw. Hauptstellung
	Fixing,		// Fesseln vor der Front bzw. Nebenstellung
	Reserve,	// zurueckgehalten (Gegenstoss, Nachstossen)
	Screen,		// Sicherung (vorgeschoben bzw. Flanke)
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilStrategyDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie")
	EMilStrategyRole Role = EMilStrategyRole::Attack;

	// --- Schwerpunkt ---

	// Anteil der Kraefte im Hauptstoss bzw. in der Hauptstellung (ohne Reserve gerechnet)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Schwerpunkt", meta = (ClampMin = "0.2", ClampMax = "1"))
	float MainEffortFraction = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Schwerpunkt")
	EMilMainEffortSide MainEffortSide = EMilMainEffortSide::Center;

	// Zahl der Streifen (Angriff) bzw. Stuetzpunkte (Verteidigung) in der Breite
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Schwerpunkt", meta = (ClampMin = "1", ClampMax = "6"))
	int32 Lanes = 2;

	// Anteil der Kraefte, der zurueckgehalten wird
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Schwerpunkt", meta = (ClampMin = "0", ClampMax = "0.6"))
	float ReserveFraction = 0.2f;

	// Staffelung in die Tiefe: Zahl der Linien (Verteidigung) bzw. Wellen (Angriff)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Schwerpunkt", meta = (ClampMin = "1", ClampMax = "3"))
	int32 Echelons = 1;

	// Anteil der Kraefte, der vorgeschoben sichert (Verteidigung in der Tiefe, Infiltration)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Schwerpunkt", meta = (ClampMin = "0", ClampMax = "0.5"))
	float ScreenFraction = 0.f;

	// --- Ausfuehrung ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Ausfuehrung")
	EMilStrategyPace Pace = EMilStrategyPace::Steady;

	// Vorbereitungsfeuer vor dem Antritt (Steilfeuer auf die vordere Stellung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Ausfuehrung")
	bool bPreparationFire = false;

	// Zahl der Phasenlinien zwischen Ausgangsraum und Ziel (Angriff)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Ausfuehrung", meta = (ClampMin = "0", ClampMax = "4"))
	int32 PhaseLines = 2;

	// Umfassung: Der Hauptstoss weicht seitlich aus, ehe er auf das Ziel dreht (Anteil der Raumbreite).
	// 0 = frontal.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Ausfuehrung", meta = (ClampMin = "0", ClampMax = "1"))
	float EnvelopmentFraction = 0.f;

	// Taktisches Profil, das die Verbaende dieser Strategie bekommen (UT-M1); leer = Vorgabe des Projekts
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Ausfuehrung")
	TSoftObjectPtr<UMilTacticalProfile> Profile;

	// Profil fuer die Reserve (haeufig zurueckhaltender als der Hauptstoss); leer = wie oben
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Ausfuehrung")
	TSoftObjectPtr<UMilTacticalProfile> ReserveProfile;

	// --- Wechselregeln (ST-M5) ---

	// Ohne Phasenfortschritt so lange -> Schwerpunkt verlagern (0 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Wechsel", meta = (ClampMin = "0", Units = "Seconds"))
	float StalledSeconds = 180.f;

	// Verluste ueber diesem Anteil im Hauptstoss -> Schwerpunkt verlagern (0 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Wechsel", meta = (ClampMin = "0", ClampMax = "1"))
	float StalledLossFraction = 0.35f;

	// Eigener Kampfwert unter diesem Anteil des gegnerischen -> Angriff aufgeben, verteidigen (0 = nie)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Wechsel", meta = (ClampMin = "0", ClampMax = "2"))
	float AbandonStrengthRatio = 0.7f;

	// Mindestlaufzeit, ehe ueberhaupt gewechselt wird (Hysterese; sonst wechselt die KI im Sekundentakt)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Wechsel", meta = (ClampMin = "0", Units = "Seconds"))
	float MinimumSeconds = 60.f;

	// Darf diese Strategie in die Verteidigung uebergehen bzw. zum Gegenstoss antreten?
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Wechsel")
	bool bCanAbandon = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Strategie|Wechsel")
	bool bCanCounterAttack = true;
};

// Die Werte einer Strategie ohne das Asset - damit `MakePlan` eine reine Funktion bleibt und Tests ohne
// geladene Assets laufen.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStrategyValues
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	EMilStrategyRole Role = EMilStrategyRole::Attack;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float MainEffortFraction = 0.6f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	EMilMainEffortSide MainEffortSide = EMilMainEffortSide::Center;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 Lanes = 2;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float ReserveFraction = 0.2f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 Echelons = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float ScreenFraction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	EMilStrategyPace Pace = EMilStrategyPace::Steady;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	bool bPreparationFire = false;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 PhaseLines = 2;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float EnvelopmentFraction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float StalledSeconds = 180.f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float StalledLossFraction = 0.35f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float AbandonStrengthRatio = 0.7f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float MinimumSeconds = 60.f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	bool bCanAbandon = true;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	bool bCanCounterAttack = true;
};

// Raum einer Seite, wie der Plan ihn braucht (im Spielmodul aus `FMilDeploymentZone` gefuellt - der Core
// kennt das Szenario nicht). X = Tiefe (vorn = Front), Y = Breite, alles in Zentimetern.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStrategyArea
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FVector2D Center = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FVector2D HalfExtent = FVector2D(10000.f, 10000.f);

	// Blickrichtung der Front in Grad (wie Yaw)
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float FacingYaw = 0.f;

	FVector2D Forward() const;
	FVector2D Right() const;
};

// Ein Streifen des Plans: Achse vom Ausgangsraum zum Ziel, Breite, Auftrag, Kraefteanteil
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStrategyLane
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FVector2D Start = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FVector2D End = FVector2D::ZeroVector;

	// Zwischenpunkt bei Umfassung (gesetzt, wenn `bHasWaypoint`)
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FVector2D Waypoint = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	bool bHasWaypoint = false;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float Width = 20000.f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	EMilStrategyTask Task = EMilStrategyTask::Fixing;

	// Anteil der Kraefte dieser Seite in diesem Streifen (Summe aller Streifen + Reserve = 1)
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float ForceFraction = 0.f;

	// Staffel (0 = vorn)
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 Echelon = 0;
};

// Zuordnung eines Verbandes zu Streifen und Auftrag
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStrategyAssignment
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FMilOrgId Org;

	// Index in `FMilStrategyPlan::Lanes`; INDEX_NONE bei Reserve
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 Lane = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	EMilStrategyTask Task = EMilStrategyTask::None;
};

// Der Plan einer Seite: das Ergebnis der Strategiewahl, reine Daten
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStrategyPlan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	EMilStrategyRole Role = EMilStrategyRole::Attack;

	// Pfad des Strategie-Assets (Anzeige, Speichern, Ergebnisbildschirm)
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FString Strategy;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FMilStrategyValues Values;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	TArray<FMilStrategyLane> Lanes;

	// Index des Hauptstosses in `Lanes`
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 MainEffortLane = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FVector2D Objective = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float ObjectiveRadius = 15000.f;

	// Phasenlinien quer zur Angriffsrichtung, von vorn nach hinten durchnummeriert (je zwei Punkte)
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	TArray<FVector2D> PhaseLinePoints;

	// Bereitstellungs-/Verfuegungsraum der Reserve
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	FVector2D ReserveArea = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float ReserveRadius = 10000.f;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	TArray<FMilStrategyAssignment> Assignments;

	// Fortschritt (ST-M4/ST-M5): erreichte Phase, Laufzeit der Strategie
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 Phase = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	float Seconds = 0.f;

	// Zahl der Schwerpunktverlagerungen bzw. Wechsel (Meldung, Test)
	UPROPERTY(BlueprintReadOnly, Category = "Strategie")
	int32 Changes = 0;

	bool IsValid() const { return Lanes.Num() > 0; }
	const FMilStrategyLane* FindMainEffort() const { return Lanes.IsValidIndex(MainEffortLane) ? &Lanes[MainEffortLane] : nullptr; }
	// Auftrag eines Verbandes (None, wenn er nicht im Plan steht)
	EMilStrategyTask TaskOf(FMilOrgId Org) const;
	int32 LaneOf(FMilOrgId Org) const;
};

namespace MilSim::Strategy
{
	// Werte eines Assets in die reine Form (nullptr -> Vorgaben)
	MILSIMCORE_API FMilStrategyValues ValuesOf(const UMilStrategyDefinition* Definition);

	// Plan aus Strategie, eigenem Raum und Raum des Gegners.
	// `Own` liefert Ausgangsraum und Blickrichtung, `EnemyCenter` das Ziel (Angriff) bzw. die Richtung, aus der
	// der Gegner kommt (Verteidigung). Rein und deterministisch: gleiche Eingaben, gleicher Plan.
	MILSIMCORE_API FMilStrategyPlan MakePlan(const FMilStrategyValues& Values, const FMilStrategyArea& Own,
		const FVector2D& EnemyCenter);

	// Verbaende auf die Streifen verteilen: staerkste Verbaende in den Hauptstoss, dann Fesseln, dann Sicherung,
	// Rest Reserve. `Strengths` muss so lang sein wie `Orgs` (Kampfwert aus KA-M6 oder Kopfzahl).
	// Deterministisch: bei gleicher Staerke entscheidet die Id.
	MILSIMCORE_API void AssignOrgs(FMilStrategyPlan& Plan, TConstArrayView<FMilOrgId> Orgs, TConstArrayView<float> Strengths);

	// Faktor auf die Marschgeschwindigkeit (wirkt wie das taktische Profil, UT-M10)
	MILSIMCORE_API float PaceFactor(EMilStrategyPace Pace);
}
