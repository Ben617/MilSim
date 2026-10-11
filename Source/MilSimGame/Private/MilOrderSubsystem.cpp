#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

bool UMilOrderSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilOrderSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
}

void UMilOrderSubsystem::Deinitialize()
{
	OnOrderFinished.Clear();
	ActiveOrders.Reset();
	History.Reset();
	LastOrderByOrg.Reset();
	Super::Deinitialize();
}

int32 UMilOrderSubsystem::CountRounds(TConstArrayView<FMilUnitId> Units) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	int32 Rounds = 0;
	for (const FMilUnitId Unit : Units)
	{
		if (const FMilUnitWeaponState* Weapon = Store.FindWeaponState(Unit))
		{
			Rounds += MilSim::Weapons::TotalRounds(*Weapon);
		}
	}
	return Rounds;
}

FMilOrder& UMilOrderSubsystem::CreateOrder(FMilCommandId Id, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilOrgId> Orgs)
{
	FMilOrder& Order = ActiveOrders.Add(Id);
	Order.Id = Id;
	Order.Type = Request.CommandType;
	Order.IssuerFaction = Request.IssuerFaction;
	Order.TargetLocation = Request.TargetLocation;
	Order.TargetUnit = Request.TargetUnit;
	Order.Options = Request.Options;
	Order.Units = Units;
	Order.RemainingUnits = Units;
	Order.Orgs = Orgs;
	Order.Status = EMilOrderStatus::Active;
	Order.InitialRounds = Order.Options.Abort.MinAmmoFraction > 0.f ? CountRounds(Units) : 0;
	return Order;
}

void UMilOrderSubsystem::RemoveUnit(FMilCommandId Id, FMilUnitId Unit, EMilOrderExit Exit)
{
	FMilOrder* Order = ActiveOrders.Find(Id);
	if (!Order || Order->RemainingUnits.Remove(Unit) == 0)
	{
		return;
	}
	switch (Exit)
	{
	case EMilOrderExit::Arrived: ++Order->Arrived; break;
	case EMilOrderExit::Superseded: ++Order->Superseded; break;
	case EMilOrderExit::Stopped: ++Order->Stopped; break;
	case EMilOrderExit::Lost: ++Order->Lost; break;
	}
	if (Order->RemainingUnits.IsEmpty())
	{
		EMilOrderStatus Status;
		FGameplayTag Result;
		MilSim::Orders::ResolveFinalStatus(Order->Arrived, Order->Superseded, Order->Stopped, Order->Lost, Status, Result);
		Finish(Id, Status, Result);
	}
}

void UMilOrderSubsystem::MarkArrived(FMilCommandId Id, FMilUnitId Unit)
{
	FMilOrder* Order = ActiveOrders.Find(Id);
	if (Order && Order->RemainingUnits.Contains(Unit) && !Order->ArrivedUnits.Contains(Unit))
	{
		Order->ArrivedUnits.Add(Unit);
		++Order->Arrived;
	}
}

void UMilOrderSubsystem::SimulateStep(float StepSeconds)
{
	if (ActiveOrders.IsEmpty())
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<TPair<FMilCommandId, FGameplayTag>, TInlineAllocator<4>> ToAbort;
	for (TPair<FMilCommandId, FMilOrder>& Pair : ActiveOrders)
	{
		FMilOrder& Order = Pair.Value;
		Order.ElapsedSeconds += StepSeconds;
		const FMilOrderAbortConditions& Abort = Order.Options.Abort;
		if (Abort.MaxLossFraction >= 1.f && Abort.TimeLimitSeconds <= 0.f && Abort.MinAmmoFraction <= 0.f)
		{
			continue; // keine Bedingungen (Regelfall) - nichts zu zaehlen
		}
		FMilOrderProgress Progress;
		Progress.InitialUnits = Order.Units.Num();
		Progress.ElapsedSeconds = Order.ElapsedSeconds;
		for (const FMilUnitId Unit : Order.Units)
		{
			Progress.ActiveUnits += Store.CanAct(Unit) ? 1 : 0;
		}
		if (Abort.MinAmmoFraction > 0.f)
		{
			Progress.InitialRounds = Order.InitialRounds;
			Progress.Rounds = CountRounds(Order.Units);
		}
		const FGameplayTag Result = MilSim::Orders::EvaluateAbort(Abort, Progress);
		if (Result.IsValid())
		{
			ToAbort.Add({ Pair.Key, Result });
		}
	}
	for (const TPair<FMilCommandId, FGameplayTag>& Entry : ToAbort)
	{
		Finish(Entry.Key, EMilOrderStatus::Aborted, Entry.Value);
	}
}

void UMilOrderSubsystem::Finish(FMilCommandId Id, EMilOrderStatus Status, const FGameplayTag& Result)
{
	FMilOrder Order;
	if (!ActiveOrders.RemoveAndCopyValue(Id, Order))
	{
		return;
	}
	Order.Status = Status;
	Order.Result = Result;
	OrganizationSubsystem->ClearCommand(Id);
	UE_LOG(LogMilSimCommand, Log, TEXT("Auftrag %s %s: %s (%s, %.1f s; angekommen %d, abgeloest %d, gestoppt %d, ausgefallen %d)"),
		*Id.ToString(), *Order.Type.ToString(), LexToString(Status), *Result.ToString(), Order.ElapsedSeconds,
		Order.Arrived, Order.Superseded, Order.Stopped, Order.Lost);

	for (const FMilOrgId Org : Order.Orgs)
	{
		LastOrderByOrg.Add(Org, Order);
	}
	if (History.Num() >= MaxHistory)
	{
		History.RemoveAt(0);
	}
	History.Add(Order);
	OnOrderFinished.Broadcast(Order);
}

const FMilOrder* UMilOrderSubsystem::FindOrder(FMilCommandId Id) const
{
	return ActiveOrders.Find(Id);
}

const FMilOrder* UMilOrderSubsystem::FindLastOrderOfOrg(FMilOrgId Org) const
{
	return LastOrderByOrg.Find(Org);
}
