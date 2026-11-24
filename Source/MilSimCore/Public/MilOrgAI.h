#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilStrategy.h"
#include "MilOrgAI.generated.h"

// KI auf Verbandsebene (Phase 2, ausgebaut P4-M8): datengetriebener Zustandsautomat, eine Entscheidung je Verband im groben Takt.
// Soldaten handeln weiterhin ueber Einsatzregeln/Zielsuche; die KI erteilt nur Befehle ueber das Befehlssystem.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilOrgAIParams
{
	GENERATED_BODY()

	// Haltung bei Feindkontakt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (Categories = "MilSim.Posture"))
	FGameplayTag EngagePosture;

	// Anteil ausgefallener Soldaten, ab dem der Verband ausweicht (einmalig)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", ClampMax = "1"))
	float WithdrawLossFraction = 0.5f;

	// Munitionsmangel (P6-M6): unter diesem Anteil weicht der Verband aus und greift nicht an
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", ClampMax = "1"))
	float WithdrawAmmoFraction = 0.15f;

	// Ausweichstrecke vom Gegner weg
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Centimeters"))
	float WithdrawDistance = 4000.f;

	// Ohne Kontakt so lange warten, bis das Gefecht als beendet gilt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Seconds"))
	float DisengageSeconds = 8.f;

	// Abstand zwischen zwei Entscheidungen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.1", Units = "Seconds"))
	float DecisionInterval = 1.f;

	// Angriff (P4-M8): bei Kontakt angreifen, wenn eigene Staerke >= Verhaeltnis x erkannte Gegner
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	bool bCanAttack = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0.5"))
	float AttackStrengthRatio = 2.f;

	// Unterstuetzung (P4-M8): ohne eigenen Kontakt auf eine bekannte Bedrohung im Umkreis vorgehen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	bool bCanSupport = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Centimeters"))
	float SupportRadius = 30000.f;

	// Patrouille (P4-M8): ohne Kontakt reihum vier Punkte im Abstand PatrolRadius um den Ausgangsort
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	bool bPatrol = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Centimeters"))
	float PatrolRadius = 5000.f;

	// Fahrzeuge (P5-M8): Bewegungen weiter als MountDistance aufgesessen, bei Kontakt absitzen (Fahrer/Schuetze bleiben)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	bool bUseVehicles = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Centimeters"))
	float MountDistance = 15000.f;

	// Hoechstens so lange auf das Aufsitzen warten, dann zu Fuss
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI", meta = (ClampMin = "0", Units = "Seconds"))
	float MountTimeout = 40.f;

	// Taktiken (Taktikkapitel T-M8): Angriff ueberschlagend, Ausweichen ueberschlagend, bei Unterlegenheit Verteidigen,
	// Unterstuetzung durch Niederhalten der Bedrohung (innerhalb SuppressSupportRange, sonst Vorgehen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics")
	bool bUseTactics = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (Categories = "MilSim.Tactic"))
	FGameplayTag AttackTactic;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (Categories = "MilSim.Tactic"))
	FGameplayTag WithdrawTactic;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (Categories = "MilSim.Tactic"))
	FGameplayTag DefendTactic;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (ClampMin = "0", Units = "Centimeters"))
	float SuppressSupportRange = 25000.f;

	// --- KA-M7: Verzoegern, Beobachten, Koordination ---

	// Verzoegern (statt stehend zu verteidigen), wenn der Gegner nach Kampfwert ueberlegen ist und Raum im
	// Ruecken bleibt. Vorher waehlte die Verbands-KI Verzoegern nie - nur Verteidigen oder Ausweichen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics")
	bool bCanDelay = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (Categories = "MilSim.Tactic"))
	FGameplayTag DelayTactic;

	// Ab diesem Verhaeltnis (Gegner : eigener Kampfwert) wird verzoegert statt gehalten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (ClampMin = "1"))
	float DelayStrengthRatio = 1.5f;

	// Beobachten bei unklarer Lage: Bedrohung bekannt, aber nichts erkannt. Vorher ging der Verband
	// stattdessen blind auf den Bedrohungsschwerpunkt vor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics")
	bool bCanObserve = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (Categories = "MilSim.Tactic"))
	FGameplayTag ObserveTactic;

	// Koordination (KA-M7): Greift ein Nachbarverband desselben uebergeordneten Verbandes dasselbe Ziel an,
	// haelt dieser Verband nieder statt eines zweiten Angriffs auf dasselbe Ziel.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics")
	bool bCoordinateWithNeighbours = true;

	// Dasselbe Ziel: Abstand der Angriffsziele unter diesem Wert
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (ClampMin = "0", Units = "Centimeters"))
	float SameTargetDistance = 8000.f;

	// Abrundung GK: eigenen Graben besetzen bis zu dieser Entfernung vom Verband; gegnerischen Graben stuermen, wenn der
	// Gegner (mit Grabenplaetzen) hoechstens so weit weg ist
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (ClampMin = "0", Units = "Centimeters"))
	float TrenchOccupyRange = 10000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Tactics", meta = (ClampMin = "0", Units = "Centimeters"))
	float TrenchAssaultRange = 8000.f;

	// Steilfeuer (E-M10): bei Kontakt mit mindestens FireSupportMinEnemies Gegnern, die weiter als FireSupportMinDistance
	// entfernt sind, Feueranforderung auf ihren Schwerpunkt; hoechstens alle FireSupportInterval Sekunden je Verband
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|FireSupport")
	bool bRequestFireSupport = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|FireSupport", meta = (ClampMin = "1"))
	int32 FireSupportMinEnemies = 3;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|FireSupport", meta = (ClampMin = "0", Units = "Centimeters"))
	float FireSupportMinDistance = 10000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|FireSupport", meta = (ClampMin = "1", Units = "Seconds"))
	float FireSupportInterval = 30.f;

	// KA-M7: Liegt mindestens dieser Anteil der erkannten Gegner in Deckung, wird Steilfeuer schon bei der
	// halben Mindestzahl angefordert - gegen Deckung hilft Steilfeuer, nicht mehr Gewehrfeuer.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|FireSupport", meta = (ClampMin = "0", ClampMax = "1"))
	float FireSupportCoverFraction = 0.5f;

	// Fuehrungs-KI (Kapitel D, D-M7): oberste Verbaende ab Bataillon planen als Ganzes (Angriff mit Schwerpunkt, Verteidigung,
	// Verzoegerung) und erteilen einen Verbandsauftrag, den die Doktrin in Teilauftraege mit Reserve zerlegt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command")
	bool bCommandAI = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command", meta = (ClampMin = "1", Units = "Seconds"))
	float CommandInterval = 30.f;

	// Angriff ab diesem Kraefteverhaeltnis (eigene handlungsfaehige Soldaten : bekannte Gegner im Lageraum)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command", meta = (ClampMin = "0"))
	float AttackRatio = 2.f;

	// Verzoegern unter diesem Anteil handlungsfaehiger Soldaten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command", meta = (ClampMin = "0", ClampMax = "1"))
	float DelayStrength = 0.5f;

	// Lageraum (Radius um den eigenen Schwerpunkt) und Zellgroesse der Feindgruppen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command", meta = (ClampMin = "0", Units = "Centimeters"))
	float CommandRadius = 40000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command", meta = (ClampMin = "100", Units = "Centimeters"))
	float ClusterSize = 4000.f;

	// Neuer Auftrag nur bei anderem Modus oder Zielwechsel ueber diese Strecke
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command", meta = (ClampMin = "0", Units = "Centimeters"))
	float RetargetDistance = 5000.f;

	// Ausweichstrecke beim Verzoegern
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Command", meta = (ClampMin = "0", Units = "Centimeters"))
	float DelayDistance = 6000.f;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilOrgAIDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	FMilOrgAIParams Params;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};

enum class EMilOrgAIState : uint8
{
	Hold,		// kein Kontakt: Stellung halten
	Engage,		// Feindkontakt: Gefechtshaltung, Feuer frei
	Withdraw,	// hohe Verluste: vom Gegner absetzen
	Attack,		// ueberlegen: auf den Gegner vorgehen (Angriffsauftrag, P4-M8)
	Support,	// Bedrohung bei Verbuendeten: zur Unterstuetzung vorgehen (P4-M8)
	Patrol,		// ohne Kontakt Punkte um den Ausgangsort abgehen (P4-M8)
	Delay,		// unterlegen mit Raum im Ruecken: hinhaltend kaempfen (KA-M7)
	Observe,	// Lage unklar: beobachten, nicht blind vorgehen (KA-M7)
	Suppress,	// Nachbar greift dasselbe Ziel an: niederhalten statt zweiter Angriff (KA-M7)
};

MILSIMCORE_API const TCHAR* LexToString(EMilOrgAIState State);

// Vorgabe aus dem Strategieplan (Kapitel ST, ST-M4). Sie steht **ueber** der Verbandsentscheidung: Rolle als
// Grundhaltung, Streifen als Raum, Ziel als Richtung. Innerhalb dieser Vorgabe entscheidet der Verband weiter
// selbst wie bisher - und **der Kontakt schlaegt den Plan**: Wer angegriffen wird, verteidigt sich, auch als
// Reserve. Ohne Plan (`bValid` falsch) verhaelt sich die KI genau wie vor Kapitel ST.
struct FMilPlanOrder
{
	bool bValid = false;
	EMilStrategyTask Task = EMilStrategyTask::None;
	// Ziel bzw. Richtung des Auftrags (Streifenende beim Angriff, Stellungslinie bei der Verteidigung)
	FVector Target = FVector::ZeroVector;
	// Zugewiesener Raum: Streifenmitte bzw. Reserveraum
	FVector Area = FVector::ZeroVector;
	float AreaRadius = 0.f;
	// Achse des Streifens (fuer die Zielwahl im eigenen Streifen); Breite 0 = kein Streifen
	FVector AxisStart = FVector::ZeroVector;
	FVector AxisEnd = FVector::ZeroVector;
	float Width = 0.f;
	// Zwischenpunkt der Umfassung
	bool bHasWaypoint = false;
	FVector Waypoint = FVector::ZeroVector;
	// Abstand eines Punktes zur Streifenachse (0, wenn es keinen Streifen gibt)
	MILSIMCORE_API float DistanceToAxis(const FVector& Point) const;
	// Liegt der Punkt im eigenen Streifen?
	MILSIMCORE_API bool IsInLane(const FVector& Point) const;
};

// Was die KI ueber ihren Verband weiss (vom Spielmodul aus dem Simulationszustand gebildet)
struct FMilOrgAIPerception
{
	int32 InitialUnits = 0;
	int32 ActiveUnits = 0;
	bool bContact = false;			// mindestens ein Soldat hat ein Ziel
	bool bMoving = false;			// mindestens ein Soldat fuehrt einen Bewegungsbefehl aus
	float AmmoFraction = 1.f;		// Munition im Verhaeltnis zum Soll (P6-M6)
	FVector OwnCentroid = FVector::ZeroVector;
	FVector EnemyCentroid = FVector::ZeroVector;
	int32 KnownEnemies = 0;			// verschiedene erkannte Gegner (Ziele eigener Soldaten)
	// Kampfwert (KA-M6): eigener Verband und geschaetzter Gegner, beide in der Einheit "Standardschuetze = 1".
	// 0 = nicht gesetzt; dann rechnet die KI wie vorher mit Kopfzahlen (Szenarien und Tests ohne Data Asset).
	float OwnValue = 0.f;
	float EnemyValue = 0.f;
	// NA-M5: Faktor auf AttackStrengthRatio bei Nacht (< 1 = eigene Nachtsicht besser, Angriff im Schutz der Dunkelheit)
	float NightAttackFactor = 1.f;
	// KA-M7: Anteil der erkannten Gegner, die in Deckung liegen (0..1); Steilfeuer statt Gewehrfeuer
	float EnemyCoverFraction = 0.f;
	// Raum im Ruecken (Verzoegern): Strecke, die der Verband vom Gegner weg noch zurueckgehen kann
	bool bHasRoomBehind = true;
	// Entscheidung eines Nachbarverbandes desselben uebergeordneten Verbandes (Koordination)
	bool bNeighbourAttacks = false;
	FVector NeighbourTarget = FVector::ZeroVector;
	int32 EnemiesAtTarget = 0;		// frische Kontakte der Fraktion um den Gegnerschwerpunkt (E-M10, Feueranforderung)
	int32 NearbyContacts = 0;
	float ExperienceFactor = 1.f;	// mittlere Kampfkraft nach Erfahrung (1 / Streuung), N-M7		// frische Kontakte der Fraktion im Unterstuetzungsradius (T-M8: Unterlegenheit erkennen)
	bool bThreatNearby = false;		// bekannte Bedrohung der eigenen Fraktion im Unterstuetzungsradius (Gefahrenkarte)
	FVector ThreatCenter = FVector::ZeroVector;
	// Fahrzeuge (P5-M8)
	bool bHasDrivableVehicles = false;	// mindestens ein eigenes Fahrzeug fahrbereit bzw. mit freiem Fahrersitz (nicht zerstoert)
	int32 MountedUnits = 0;				// eingestiegene Soldaten
	int32 BoardingUnits = 0;			// Soldaten, die gerade einsteigen
	bool bVehicleDisabled = false;		// besetztes Fahrzeug mit zerstoertem Antrieb oder zerstoerter Bewaffnung
	// Vorgabe aus dem Strategieplan (ST-M4); ohne Plan verhaelt sich der Verband wie vor Kapitel ST
	FMilPlanOrder Plan;
};

// Gedaechtnis je Verband
struct FMilOrgAIMemory
{
	EMilOrgAIState State = EMilOrgAIState::Hold;
	bool bHasWithdrawn = false;
	float SecondsSinceContact = 0.f;
	int32 InitialUnits = 0;
	bool bHasHome = false;
	FVector Home = FVector::ZeroVector;
	int32 PatrolIndex = 0;
	// Fahrzeuge (P5-M8): zurueckgehaltener Auftrag bis zum Aufsitzen
	bool bAwaitingMount = false;
	float MountWait = 0.f;
	FGameplayTag PendingOrderType;
	FGameplayTag PendingOrderParameter;
	FVector PendingOrderTarget = FVector::ZeroVector;
	// Steilfeuer (E-M10): Zeit bis zur naechsten moeglichen Feueranforderung
	float FireSupportCooldown = 0.f;
};

// Befehle, die die KI erteilen moechte
struct FMilOrgAIActions
{
	bool bSetPosture = false;
	FGameplayTag Posture;
	bool bSetROE = false;
	FGameplayTag ROE;
	bool bMove = false;
	bool bMoveFast = false;
	FVector MoveTarget = FVector::ZeroVector;
	// Auftrag (P4-M8): Angreifen, Verteidigen, Bewegen ... (MilSim.Command.*)
	bool bOrder = false;
	FGameplayTag OrderType;
	FGameplayTag OrderParameter;		// z. B. Taktik bei MilSim.Command.Tactic (T-M8)
	FVector OrderTarget = FVector::ZeroVector;

	// Fahrzeuge (P5-M8)
	bool bMount = false;				// auf die Fahrzeuge der eigenen Gruppe aufsitzen
	bool bDismountKeepCrew = false;		// absitzen, Fahrer und Schuetzen bleiben
	bool bDismountDisabled = false;		// Insassen ausgefallener Fahrzeuge steigen aus

	bool HasAny() const { return bSetPosture || bSetROE || bMove || bOrder || bMount || bDismountKeepCrew || bDismountDisabled; }
};

// Fuehrungs-KI (D-M7)
enum class EMilCommandAIMode : uint8 { None, Defend, Attack, Delay };
MILSIMCORE_API const TCHAR* LexToString(EMilCommandAIMode Mode);

// Feindgruppe (Zelle der Kontaktliste)
struct FMilEnemyGroup
{
	FVector Location = FVector::ZeroVector;
	int32 Count = 0;
	// Geschaetzter Kampfwert der Gruppe (KA-M6); 0 = unbekannt, dann zaehlt Count
	float Value = 0.f;
	float StrengthOrCount() const { return Value > 0.f ? Value : static_cast<float>(Count); }
};

struct FMilCommandAIPerception
{
	FVector OwnCentroid = FVector::ZeroVector;
	int32 ActiveUnits = 0;
	int32 InitialUnits = 0;
	// Kampfwert des eigenen Verbandes (KA-M6); 0 = nicht gesetzt, dann zaehlen die Koepfe
	float OwnValue = 0.f;
	TArray<FMilEnemyGroup> Enemies;	// im Lageraum
	bool bHasObjective = false;			// Angriffsziel des Szenarios (Fuehrungsmittel Ziel der Fraktion)
	FVector Objective = FVector::ZeroVector;
	// Vorgabe aus dem Strategieplan (ST-M4)
	FMilPlanOrder Plan;
};

struct FMilCommandAIDecision
{
	EMilCommandAIMode Mode = EMilCommandAIMode::None;
	FVector Target = FVector::ZeroVector;
};

namespace MilSim::OrgAI
{
	// Fuehrungs-KI (D-M7): Verzoegern bei Schwaeche; Angriff bei Ueberlegenheit auf den Schwerpunkt (schwaechste nahe Feindgruppe)
	// bzw. das Szenarioziel ohne Feindlage; sonst Verteidigen am eigenen Ort
	MILSIMCORE_API FMilCommandAIDecision DecideCommand(const FMilCommandAIPerception& Perception, const FMilOrgAIParams& Params);
	// Kontakte in Zellen buendeln (deterministisch nach Zellindex)
	MILSIMCORE_API void GroupEnemies(TConstArrayView<FVector> Locations, float CellSize, TArray<FMilEnemyGroup>& Out);

	// Eine Entscheidung; aktualisiert das Gedaechtnis (DeltaSeconds = Zeit seit der letzten Entscheidung)
	MILSIMCORE_API FMilOrgAIActions Decide(FMilOrgAIMemory& Memory, const FMilOrgAIPerception& Perception,
		const FMilOrgAIParams& Params, float DeltaSeconds);

	// Steilfeuer anfordern (E-M10)? Zaehlt die Pause herunter; true -> OutTarget, Pause beginnt neu
	MILSIMCORE_API bool ShouldRequestFireSupport(FMilOrgAIMemory& Memory, const FMilOrgAIPerception& Perception,
		const FMilOrgAIParams& Params, float DeltaSeconds, FVector& OutTarget);
}
