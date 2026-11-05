#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilIds.h"
#include "MilOrgAI.h"
#include "MilStrategy.h"
#include "MilStrategySubsystem.generated.h"

class UMilControlMeasureSubsystem;
class UMilOrgAISubsystem;
class UMilOrganizationSubsystem;
class UMilScenarioSubsystem;

// Strategie einer Seite (Kapitel ST, docs/CONCEPT_STRATEGY.md). Das Subsystem haelt je Seite die gewaehlte
// Strategie und ihren Plan, legt daraus die Fuehrungsmittel an (ST-M2), verteilt die Verbaende (ST-M1) und
// beurteilt im groben Takt die Lage, um den Plan anzupassen (ST-M5).
//
// Es liegt **eine Ebene ueber** der Fuehrungs-KI: `UMilOrgAISubsystem` entscheidet weiter je Verband, bekommt
// aber den Auftrag aus dem Plan als Vorgabe (ST-M4). Der Plan schlaegt den Kontakt nicht aus dem Feld - wer
// angegriffen wird, verteidigt sich, auch als Reserve.
UCLASS()
class MILSIMGAME_API UMilStrategySubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UMilStrategySubsystem, STATGROUP_Tickables); }
	virtual void Tick(float DeltaTime) override;

	// --- Wahl (ST-M3) ---

	// Strategie einer Seite setzen (Pfad eines UMilStrategyDefinition); baut den Plan sofort auf.
	// false = Seite unbekannt, Asset fehlt oder die Rolle passt nicht zum Auftrag der Seite.
	bool SetStrategy(int32 Side, const FString& AssetPath, FString* OutError = nullptr);
	bool SetStrategyDefinition(int32 Side, const UMilStrategyDefinition* Definition, FString* OutError = nullptr);

	// Rolle einer Seite aus der Aufstellung (Attack bei AIOrder Attack, sonst Defend)
	EMilStrategyRole RoleOf(int32 Side) const;

	// Alle Strategien des Projekts (aus den Einstellungen), optional nach Rolle gefiltert
	TArray<const UMilStrategyDefinition*> GetAvailable(TOptional<EMilStrategyRole> Role = {}) const;

	// Wahl der KI: gewichtet nach Lage (Kraefteverhaeltnis, Gelaende, Zeitgrenze), nicht gleichverteilt.
	// `Seed` macht die Wahl reproduzierbar (Szenario-Startwert); nullptr-Rueckgabe = keine Strategie verfuegbar.
	const UMilStrategyDefinition* ChooseForAI(int32 Side, int32 Seed) const;
	// Wahl treffen und setzen (Reihenfolge: zuerst der Angreifer, dann der Verteidiger - ST-M3)
	bool ChooseAndSetForAI(int32 Side, int32 Seed);

	// --- Plan (ST-M1/ST-M2) ---

	const FMilStrategyPlan* GetPlan(int32 Side) const;
	const FMilStrategyPlan* FindPlanForFaction(const FGameplayTag& Faction) const;
	// Auftrag eines Verbandes aus dem Plan seiner Seite (None, wenn er in keinem Plan steht)
	EMilStrategyTask TaskOf(FMilOrgId Org) const;
	// Streifen des Verbandes (nullptr bei Reserve oder ohne Plan)
	const FMilStrategyLane* LaneOf(FMilOrgId Org) const;
	// Seite eines Verbandes (INDEX_NONE = unbekannt)
	int32 SideOf(FMilOrgId Org) const;

	// Vorgabe fuer die Fuehrungs-KI (ST-M4): Auftrag, Streifen, Ziel. `bValid` falsch = kein Plan, dann
	// verhaelt sich die KI wie vor Kapitel ST.
	FMilPlanOrder OrderFor(FMilOrgId Org) const;

	// Plan neu aufbauen (nach Aenderung der Kraefte oder Raeume); false = ohne Szenario/Raum nicht moeglich
	bool BuildPlan(int32 Side, FString* OutError = nullptr);

	// Phasenfortschritt (ST-M4): Hat der Schwerpunkt die naechste Phasenlinie ueberschritten? Dann rueckt der
	// Plan vor, die Zeit seit der letzten Phase beginnt neu und die Reserve wird frei. Pruefung im Tick
	// bzw. sofort fuer Tests.
	void UpdatePhase(int32 Side);
	// Ids der Fuehrungsmittel, die der Plan dieser Seite angelegt hat
	TConstArrayView<int32> GetPlanMeasures(int32 Side) const;

	DECLARE_MULTICAST_DELEGATE_TwoParams(FMilStrategyChanged, int32 /*Side*/, const FMilStrategyPlan& /*Plan*/);
	FMilStrategyChanged OnPlanChanged;

	// --- Lage und Anpassung (ST-M5) ---

	// Lagebeurteilung einer Seite, wie sie der Wechsel benutzt
	struct FAssessment
	{
		float OwnValue = 0.f;			// Kampfwert der eigenen Seite (KA-M6)
		float EnemyValue = 0.f;			// geschaetzter Kampfwert der Gegenseite
		float LossFraction = 0.f;		// Verluste gegen Anfangsstaerke
		float MainEffortLoss = 0.f;		// Verluste im Schwerpunkt
		float SecondsSincePhase = 0.f;	// Zeit seit der letzten erreichten Phase
		int32 Phase = 0;
		bool bBreachDetected = false;	// Verteidigung: Gegner hinter der Stellungslinie
		int32 WeakestLane = INDEX_NONE;	// Streifen mit dem geringsten Widerstand (Gefahrenkarte)
	};
	FAssessment Assess(int32 Side) const;
	// Beurteilung sofort auswerten (Tests), sonst alle AssessInterval Sekunden im Tick
	void EvaluateStrategy(int32 Side);

	// Takt der Lagebeurteilung (Vorgabe 10 s, Konzept Paragraph 6)
	float AssessInterval = 10.f;

	// Plaene beider Seiten aus der Aufstellung anlegen (ST-M3): **der Angreifer zuerst**, dann der
	// Verteidiger - so, wie es das Konzept vorgibt. Wo die Aufstellung keine Strategie nennt, waehlt die KI
	// selbst. Laeuft nach dem Szenarioaufbau von sich aus; `bForce` baut auch bestehende Plaene neu.
	void SetupFromScenario(bool bForce = false);
	// nur fuer Tests und Lastfaelle: Plan einer Seite direkt setzen (ohne Szenario). `SecondsSincePhase`
	// stellt die Zeit seit der letzten erreichten Phase ein, die sonst im Tick waechst. `Faction` setzt die
	// Fraktion der Seite, wo keine Aufstellung sie liefert (Lastfall Strategy, ST-M9); eine bereits
	// bekannte Fraktion bleibt erhalten.
	void SetPlanForTest(int32 Side, const FMilStrategyPlan& Plan, float SecondsSincePhase = 0.f,
		const FGameplayTag& Faction = FGameplayTag());

private:
	struct FSidePlan
	{
		FMilStrategyPlan Plan;
		FGameplayTag Faction;
		TArray<int32> Measures;		// angelegte Fuehrungsmittel
		float AssessTimer = 0.f;
		float PhaseSeconds = 0.f;	// Zeit seit der letzten Phase
		bool bAbandoned = false;	// Angriff aufgegeben (zur Verteidigung uebergegangen)
	};
	FSidePlan Sides[2];
	bool bHasPlan[2] = { false, false };
	bool bSetupDone = false;

	UPROPERTY(Transient) TObjectPtr<UMilScenarioSubsystem> ScenarioSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilControlMeasureSubsystem> ControlMeasureSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrgAISubsystem> OrgAISubsystem;

	// Taktisches Profil der Strategie an die Verbaende (UT-M1): Hauptstoss und Fesseln das Profil der
	// Strategie, die Reserve ihr eigenes, falls gesetzt
	void ApplyProfiles(int32 Side);
	// Fuehrungsmittel des Plans anlegen bzw. entfernen
	void CreateMeasures(int32 Side);
	void ClearMeasures(int32 Side);
	// Schwerpunkt in einen anderen Streifen verlagern (ST-M5)
	void ShiftMainEffort(int32 Side, int32 NewLane);
	// Angriff aufgeben und verteidigen (ST-M5)
	void AbandonAttack(int32 Side);
};
