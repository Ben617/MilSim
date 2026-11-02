#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilCommandTypes.h"
#include "MilIds.h"

// Auftragsmodell (P4-M1): ein laufender Befehl mit Status, Ergebnis und Abbruchbedingungen. Die Auftrags-ID ist die
// Befehls-ID (FMilCommandId), damit Einheiten (FMilUnitOrderState::CurrentCommand) und Verbaende
// (FMilOrgNode::CurrentCommand) unveraendert auf ihren Auftrag verweisen. Befehlsketten (P4-M5) nutzen Parent/Children.

enum class EMilOrderStatus : uint8
{
	Pending,    // angenommen, wird im naechsten Schritt wirksam
	Active,
	Succeeded,
	Failed,
	Aborted,
};

MILSIMCORE_API const TCHAR* LexToString(EMilOrderStatus Status);

// Wie eine Einheit einen Auftrag verlassen hat
enum class EMilOrderExit : uint8
{
	Arrived,     // Ziel/Platz erreicht
	Superseded,  // durch neuen Befehl abgeloest
	Stopped,     // Stopp-Befehl oder Abbruch
	Lost,        // ausgefallen oder entfernt
};

// Fortschritt eines Auftrags fuer die Abbruchpruefung
struct FMilOrderProgress
{
	int32 InitialUnits = 0;
	int32 ActiveUnits = 0;     // davon handlungsfaehig
	float ElapsedSeconds = 0.f;
	int32 InitialRounds = 0;
	int32 Rounds = 0;
	float AverageMorale = 1.f;
};

struct FMilOrder
{
	FMilCommandId Id;
	FMilCommandId Parent;
	TArray<FMilCommandId> Children;
	bool bRequiredForParent = true;     // Kind muss fertig sein, bevor der Eltern-Auftrag endet
	bool bIsChain = false;              // Eltern-Auftrag einer Befehlskette (Status aus den Kindern)

	FGameplayTag Type;          // MilSim.Command.* (spaeter MilSim.Order.*)
	FGameplayTag IssuerFaction;
	FVector TargetLocation = FVector::ZeroVector;
	FMilUnitId TargetUnit;
	FMilOrderOptions Options;

	TArray<FMilUnitId> Units;           // urspruenglich befehligte Einheiten
	TArray<FMilUnitId> RemainingUnits;  // noch im Auftrag
	TArray<FMilOrgId> Orgs;             // oberste vollstaendig befehligte Verbaende
	TArray<FMilUnitId> ArrivedUnits;    // dauerhafte Auftraege: Einheiten, die ihr Ziel erreicht haben

	EMilOrderStatus Status = EMilOrderStatus::Pending;
	FGameplayTag Result;                // MilSim.OrderResult.*
	float ElapsedSeconds = 0.f;         // Simulationszeit seit Beginn
	int32 InitialRounds = 0;
	int32 Arrived = 0;
	int32 Superseded = 0;
	int32 Stopped = 0;
	int32 Lost = 0;

	bool IsFinished() const { return Status == EMilOrderStatus::Succeeded || Status == EMilOrderStatus::Failed || Status == EMilOrderStatus::Aborted; }
};

// Eigenschaften eines Auftragstyps (P4-M4) - bestimmt die Ausfuehrung im Befehlssystem
struct FMilOrderTypeTraits
{
	bool bIsOrder = false;       // erzeugt einen Auftrag (sonst Sofortbefehl)
	bool bMoves = false;         // Marsch zum Ziel (Pfad fuer Anker, Formation)
	bool bFast = false;          // schnelle Marschgeschwindigkeit
	bool bSlow = false;          // langsame Gangart (UT-M4): gedeckt, leise, weniger erschoepfend
	bool bPersistent = false;    // endet nicht bei Ankunft (Halten/Verteidigen), nur durch Abloesung/Stopp/Abbruch
	bool bStopsMovement = false; // haelt laufende Bewegung sofort an (Halten/Beobachten)
	FGameplayTag ArrivalPosture; // Haltung bei Ankunft bzw. sofort (ohne Marsch)
	FGameplayTag ROE;            // Einsatzregel fuer die Dauer des Auftrags (leer = unveraendert)
	bool bFocusTargetUnit = false; // Zieleinheit wird befohlenes Ziel aller Einheiten
};

namespace MilSim::Orders
{
	// Eigenschaften je Befehlstyp (MilSim.Command.*); unbekannte/Sofortbefehle: bIsOrder = false
	MILSIMCORE_API FMilOrderTypeTraits GetTraits(const FGameplayTag& Type);

	// Abbruchbedingung erfuellt? Liefert den Ergebnis-Tag (MilSim.OrderResult.{Losses,Timeout,Ammo}) oder einen leeren Tag
	MILSIMCORE_API FGameplayTag EvaluateAbort(const FMilOrderAbortConditions& Conditions, const FMilOrderProgress& Progress);

	// Endstatus, wenn keine Einheit mehr im Auftrag ist: mindestens eine angekommen -> erfolgreich; sonst nach dem
	// ueberwiegenden Grund (alle ausgefallen -> fehlgeschlagen, abgeloest/gestoppt -> abgebrochen)
	MILSIMCORE_API void ResolveFinalStatus(int32 Arrived, int32 Superseded, int32 Stopped, int32 Lost, EMilOrderStatus& OutStatus, FGameplayTag& OutResult);

	// Status eines Eltern-Auftrags aus den Kindern (P4-M5): alle fertig -> erfolgreich, wenn mindestens eines erfolgreich
	MILSIMCORE_API EMilOrderStatus RollUpStatus(TConstArrayView<EMilOrderStatus> Children);

	// Ergebnis eines beendeten Auftrags in der Sprache des Spielers (UT-M12): was in der Meldung nach
	// "Auftrag abgebrochen" steht. Leer, wenn der Tag keinen Grund nennt, den der Spieler brauchen kann.
	MILSIMCORE_API const TCHAR* ResultText(const FGameplayTag& Result);
}
