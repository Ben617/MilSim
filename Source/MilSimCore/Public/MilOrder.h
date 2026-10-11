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
};

struct FMilOrder
{
	FMilCommandId Id;
	FMilCommandId Parent;
	TArray<FMilCommandId> Children;

	FGameplayTag Type;          // MilSim.Command.* (spaeter MilSim.Order.*)
	FGameplayTag IssuerFaction;
	FVector TargetLocation = FVector::ZeroVector;
	FMilUnitId TargetUnit;
	FMilOrderOptions Options;

	TArray<FMilUnitId> Units;           // urspruenglich befehligte Einheiten
	TArray<FMilUnitId> RemainingUnits;  // noch im Auftrag
	TArray<FMilOrgId> Orgs;             // oberste vollstaendig befehligte Verbaende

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

namespace MilSim::Orders
{
	// Abbruchbedingung erfuellt? Liefert den Ergebnis-Tag (MilSim.OrderResult.{Losses,Timeout,Ammo}) oder einen leeren Tag
	MILSIMCORE_API FGameplayTag EvaluateAbort(const FMilOrderAbortConditions& Conditions, const FMilOrderProgress& Progress);

	// Endstatus, wenn keine Einheit mehr im Auftrag ist: mindestens eine angekommen -> erfolgreich; sonst nach dem
	// ueberwiegenden Grund (alle ausgefallen -> fehlgeschlagen, abgeloest/gestoppt -> abgebrochen)
	MILSIMCORE_API void ResolveFinalStatus(int32 Arrived, int32 Superseded, int32 Stopped, int32 Lost, EMilOrderStatus& OutStatus, FGameplayTag& OutResult);

	// Status eines Eltern-Auftrags aus den Kindern (P4-M5): alle fertig -> erfolgreich, wenn mindestens eines erfolgreich
	MILSIMCORE_API EMilOrderStatus RollUpStatus(TConstArrayView<EMilOrderStatus> Children);
}
