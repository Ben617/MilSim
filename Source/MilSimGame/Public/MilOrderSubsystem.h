#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MilOrder.h"
#include "MilOrderSubsystem.generated.h"

class UMilUnitSubsystem;
class UMilOrganizationSubsystem;

DECLARE_MULTICAST_DELEGATE_OneParam(FMilOrderEvent, const FMilOrder& /*Order*/);

// Auftragsverwaltung (P4-M1): haelt alle laufenden Auftraege (Core: FMilOrder), schreitet sie im festen Takt fort
// (Zeit, Abbruchbedingungen), fuehrt Buch, welche Einheiten den Auftrag wie verlassen, und bestimmt Status/Ergebnis.
// Beendete Auftraege landen im Verlauf und als "letzter Auftrag" je Verband (Anzeige). Ausfuehrung der Befehle bleibt
// im UMilCommandSubsystem; bei Abbruch durch Bedingung stoppt es die verbliebenen Einheiten (OnOrderFinished).
UCLASS()
class MILSIMGAME_API UMilOrderSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// Neuer aktiver Auftrag (bei Ausfuehrung eines Befehls)
	FMilOrder& CreateOrder(FMilCommandId Id, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilOrgId> Orgs);

	// Einheit verlaesst den Auftrag; sind alle draussen, wird der Auftrag mit dem passenden Status beendet
	void RemoveUnit(FMilCommandId Id, FMilUnitId Unit, EMilOrderExit Exit);

	// Einheit hat das Ziel eines dauerhaften Auftrags erreicht (bleibt im Auftrag; zaehlt fuer "erfuellt")
	void MarkArrived(FMilCommandId Id, FMilUnitId Unit);

	// Befehlsketten (P4-M5): Eltern-Auftrag ohne eigene Einheitenbuchfuehrung; Kinder verknuepfen. Der Eltern-Auftrag
	// endet, wenn alle erforderlichen Kinder fertig sind (Status aus den Kindern); verbliebene Kinder gelten dann als
	// erfuellt. Endet der Eltern-Auftrag vorher (Abbruch), werden alle Kinder abgebrochen.
	FMilOrder& CreateChainOrder(FMilCommandId Id, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, FMilOrgId Org);
	void LinkChild(FMilCommandId Parent, FMilCommandId Child, bool bRequired);
	// Waehrend einer Neuplanung keine Eltern-Pruefung (sonst endet der Eltern-Auftrag zwischen Abloesen und Neuverknuepfen)
	void SetParentChecksSuspended(FMilCommandId Parent, bool bSuspended);
	void CheckParent(FMilCommandId Parent);

	// Im festen Takt nach den Befehlen: Zeit fortschreiben, Abbruchbedingungen pruefen
	void SimulateStep(float StepSeconds);

	const FMilOrder* FindOrder(FMilCommandId Id) const;
	const FMilOrder* FindLastOrderOfOrg(FMilOrgId Org) const;
	int32 NumActiveOrders() const { return ActiveOrders.Num(); }
	// Laufende Auftraege (lesend; UT-M8 sucht darin die Verteidigungsauftraege mit Wechselstellung)
	const TMap<FMilCommandId, FMilOrder>& GetActiveOrders() const { return ActiveOrders; }
	// Zuletzt beendete Auftraege, neueste zuletzt (hoechstens MaxHistory)
	const TArray<FMilOrder>& GetHistory() const { return History; }
	// Zahl aller seit Weltstart angelegten Auftraege (inkl. Teilauftraege; Messung im Benchmark)
	int32 GetCreatedOrderCount() const { return CreatedOrderCount; }

	// Auftrag beendet (erfolgreich, fehlgeschlagen, abgebrochen). RemainingUnits enthaelt bei Abbruch die Einheiten,
	// die noch im Auftrag waren.
	FMilOrderEvent OnOrderFinished;

	static constexpr int32 MaxHistory = 64;

	// Speichern und Laden (SL-M3): laufende Auftraege. Der Verlauf (History) bleibt draussen - er ist Anzeige,
	// kein Zustand. Die Befehls-IDs der geladenen Auftraege zieht das Befehlssystem ueber ReserveCommandIds nach.
	void CaptureState(TArray<struct FMilSavedOrder>& Out) const;
	void RestoreState(const TArray<struct FMilSavedOrder>& In);
	// Hoechste vergebene Auftrags-Kennung (0 = keine)
	uint32 HighestOrderId() const;

	// Haltebedingungen eines Verteidigungsauftrags (UT-M8)
	static bool IsDefensiveOrder(const FGameplayTag& Type);
	// Gemeldete Feindstaerke im Gefechtsbereich der Stellung, geteilt durch die eigene
	float EnemyRatioFor(const struct FMilOrder& Order, int32 ActiveUnits) const;
	static constexpr float HoldEnemyRange = 40000.f;	// 400 m um die Stellung
	static constexpr double HoldFreshSeconds = 20.0;	// nur frische Meldungen zaehlen

private:
	void Finish(FMilCommandId Id, EMilOrderStatus Status, const FGameplayTag& Result);
	int32 CountRounds(TConstArrayView<FMilUnitId> Units) const;

	TMap<FMilCommandId, FMilOrder> ActiveOrders;
	TArray<FMilOrder> History;
	int32 CreatedOrderCount = 0;
	TMap<FMilOrgId, FMilOrder> LastOrderByOrg;
	TSet<FMilCommandId> SuspendedParents;

	UPROPERTY(Transient) TObjectPtr<UMilUnitSubsystem> UnitSubsystem;
	UPROPERTY(Transient) TObjectPtr<UMilOrganizationSubsystem> OrganizationSubsystem;
};
