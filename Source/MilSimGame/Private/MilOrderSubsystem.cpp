#include "MilOrderSubsystem.h"
#include "MilTacticalProfile.h"
#include "MilSaveGame.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilPerceptionSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilGameplayTags.h"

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
	++CreatedOrderCount;
	Order.Id = Id;
	Order.Type = Request.CommandType;
	Order.IssuerFaction = Request.IssuerFaction;
	Order.TargetLocation = Request.TargetLocation;
	Order.TargetUnit = Request.TargetUnit;
	Order.Options = Request.Options;
	// Verlusttoleranz aus dem taktischen Profil (UT-M1). Der Befehl schlaegt das Profil: Nur wenn er keine
	// eigene Verlustgrenze mitbringt (MaxLossFraction 1 = nie abbrechen), setzt das Profil seine.
	if (!Order.Options.bAbortHandledByParent && Order.Options.Abort.MaxLossFraction >= 1.f
		&& OrganizationSubsystem && !Orgs.IsEmpty())
	{
		if (const UMilTacticalProfile* Profile = OrganizationSubsystem->GetEffectiveProfile(Orgs[0]))
		{
			Order.Options.Abort.MaxLossFraction = MilSim::Tactical::AbortLossFraction(Profile->LossTolerance);
		}
	}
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

FMilOrder& UMilOrderSubsystem::CreateChainOrder(FMilCommandId Id, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units, FMilOrgId Org)
{
	FMilOrder& Order = CreateOrder(Id, Request, Units, MakeArrayView(&Org, 1));
	Order.bIsChain = true;
	Order.RemainingUnits.Reset(); // Einheiten gehoeren zu den Kindern
	// Die Verlustgrenze des taktischen Profils (UT-M1) gilt nicht fuer den Kettenauftrag selbst: Ein Verband,
	// der Verluste hat, soll seine Kette **neu planen** (D-M3) und nicht abbrechen - sonst stuende er, waehrend
	// die Unterverbaende noch kaempfen koennten. Was der Spieler ausdruecklich als Abbruchbedingung mitgibt,
	// bleibt dagegen stehen.
	if (!Request.Options.bAbortHandledByParent && Request.Options.Abort.MaxLossFraction >= 1.f)
	{
		Order.Options.Abort.MaxLossFraction = 1.f;
	}
	return Order;
}

void UMilOrderSubsystem::LinkChild(FMilCommandId Parent, FMilCommandId Child, bool bRequired)
{
	FMilOrder* ParentOrder = ActiveOrders.Find(Parent);
	FMilOrder* ChildOrder = ActiveOrders.Find(Child);
	if (!ParentOrder || !ChildOrder)
	{
		return;
	}
	ParentOrder->Children.AddUnique(Child);
	ChildOrder->Parent = Parent;
	ChildOrder->bRequiredForParent = bRequired;
}

void UMilOrderSubsystem::SetParentChecksSuspended(FMilCommandId Parent, bool bSuspended)
{
	if (bSuspended)
	{
		SuspendedParents.Add(Parent);
	}
	else
	{
		SuspendedParents.Remove(Parent);
	}
}

void UMilOrderSubsystem::CheckParent(FMilCommandId Parent)
{
	const FMilOrder* ParentOrder = ActiveOrders.Find(Parent);
	if (!ParentOrder || SuspendedParents.Contains(Parent))
	{
		return;
	}
	// Status aus den erforderlichen Kindern (beendete stehen im Verlauf)
	TArray<EMilOrderStatus> Statuses;
	bool bAnyRequired = false;
	for (const FMilCommandId Child : ParentOrder->Children)
	{
		const FMilOrder* Active = ActiveOrders.Find(Child);
		const FMilOrder* Done = Active ? nullptr : History.FindByPredicate([Child](const FMilOrder& O) { return O.Id == Child; });
		const FMilOrder* Order = Active ? Active : Done;
		if (Order && Order->bRequiredForParent)
		{
			bAnyRequired = true;
			Statuses.Add(Order->Status);
		}
	}
	if (!bAnyRequired)
	{
		return;
	}
	const EMilOrderStatus Status = MilSim::Orders::RollUpStatus(Statuses);
	if (Status == EMilOrderStatus::Active)
	{
		return;
	}
	Finish(Parent, Status, Status == EMilOrderStatus::Succeeded ? FGameplayTag(MilSimTags::OrderResult_Completed)
		: Status == EMilOrderStatus::Failed ? FGameplayTag(MilSimTags::OrderResult_AllUnitsLost) : FGameplayTag(MilSimTags::OrderResult_Superseded));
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

bool UMilOrderSubsystem::IsDefensiveOrder(const FGameplayTag& Type)
{
	return Type == MilSimTags::Command_Defend || Type == MilSimTags::Command_Hold
		|| Type == MilSimTags::Command_Delay || Type == MilSimTags::Command_Secure
		|| Type == MilSimTags::Command_Observe;
}

float UMilOrderSubsystem::EnemyRatioFor(const FMilOrder& Order, int32 ActiveUnits) const
{
	// Frische Feindkontakte im Gefechtsbereich der Stellung, geteilt durch die eigene Staerke. Gezaehlt wird,
	// was die eigene Seite tatsaechlich gemeldet hat - nicht der wahre Weltzustand.
	if (ActiveUnits <= 0)
	{
		return 0.f;
	}
	const UMilPerceptionSubsystem* PerceptionSubsystem = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	FVector Centre;
	if (!PerceptionSubsystem || !Store.ComputeCentroid(Order.Units, Centre))
	{
		return 0.f;
	}
	const FMilContactList* Contacts = PerceptionSubsystem->FindContacts(Order.IssuerFaction);
	if (!Contacts)
	{
		return 0.f;
	}
	const int32 Enemies = Contacts->CountNear(Centre, HoldEnemyRange, PerceptionSubsystem->GetTime(), HoldFreshSeconds,
		[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); });
	return static_cast<float>(Enemies) / ActiveUnits;
}

void UMilOrderSubsystem::SimulateStep(float StepSeconds)
{
	if (ActiveOrders.IsEmpty())
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<TPair<FMilCommandId, FGameplayTag>, TInlineAllocator<4>> ToAbort;
	TArray<FMilCommandId, TInlineAllocator<4>> ToRelease;	// UT-M8: Haltebedingung erfuellt
	for (TPair<FMilCommandId, FMilOrder>& Pair : ActiveOrders)
	{
		FMilOrder& Order = Pair.Value;
		Order.ElapsedSeconds += StepSeconds;
		const FMilOrderAbortConditions& Abort = Order.Options.Abort;
		// Haltebedingungen eines Verteidigungsauftrags (UT-M8): Sie beenden den Auftrag nicht als Fehlschlag,
		// sondern weil er erfuellt ist - die Stellung wird planmaessig aufgegeben.
		const bool bHoldChecks = IsDefensiveOrder(Order.Type)
			&& (!Order.Options.Hold.IsDefault() || Order.Options.DefenceVariant == EMilDefenceVariant::Screen);
		if (Abort.MaxLossFraction >= 1.f && Abort.TimeLimitSeconds <= 0.f && Abort.MinAmmoFraction <= 0.f && Abort.MinMorale <= 0.f
			&& !bHoldChecks)
		{
			continue; // keine Bedingungen (Regelfall) - nichts zu zaehlen
		}
		FMilOrderProgress Progress;
		Progress.InitialUnits = Order.Units.Num();
		Progress.ElapsedSeconds = Order.ElapsedSeconds;
		float MoraleSum = 0.f;
		for (const FMilUnitId Unit : Order.Units)
		{
			if (Store.CanAct(Unit))
			{
				++Progress.ActiveUnits;
				MoraleSum += Store.FindMorale(Unit)->Morale;
			}
		}
		Progress.AverageMorale = Progress.ActiveUnits > 0 ? MoraleSum / Progress.ActiveUnits : 1.f;
		if (Abort.MinAmmoFraction > 0.f)
		{
			Progress.InitialRounds = Order.InitialRounds;
			Progress.Rounds = CountRounds(Order.Units);
		}
		const FGameplayTag Result = MilSim::Orders::EvaluateAbort(Abort, Progress);
		if (Result.IsValid())
		{
			ToAbort.Add({ Pair.Key, Result });
			continue;
		}
		if (bHoldChecks)
		{
			const float LossFraction = Progress.InitialUnits > 0
				? 1.f - static_cast<float>(Progress.ActiveUnits) / Progress.InitialUnits : 0.f;
			const EMilReleaseReason Reason = MilSim::Defence::ShouldReleasePosition(Order.Options.Hold,
				Order.Options.DefenceVariant, LossFraction, Order.ElapsedSeconds, EnemyRatioFor(Order, Progress.ActiveUnits));
			if (Reason != EMilReleaseReason::None)
			{
				UE_LOG(LogMilSimCommand, Log, TEXT("Auftrag %s: Stellung aufgegeben (%s, %.0f %% Verluste, %.0f s)"),
					*Pair.Key.ToString(), MilSim::Defence::ReleaseReasonName(Reason), LossFraction * 100.f, Order.ElapsedSeconds);
				ToRelease.Add(Pair.Key);
			}
		}
	}
	for (const TPair<FMilCommandId, FGameplayTag>& Entry : ToAbort)
	{
		Finish(Entry.Key, EMilOrderStatus::Aborted, Entry.Value);
	}
	for (const FMilCommandId Id : ToRelease)
	{
		// Erfuellt, nicht abgebrochen: Der Verband hat gehalten, solange der Auftrag es verlangte.
		Finish(Id, EMilOrderStatus::Succeeded, MilSimTags::OrderResult_PositionReleased);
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

	// Kette: verbliebene Kinder beenden (erfuellt bei erfolgreichem Eltern-Auftrag, sonst abgebrochen)
	for (const FMilCommandId Child : Order.Children)
	{
		if (ActiveOrders.Contains(Child))
		{
			Finish(Child, Status == EMilOrderStatus::Succeeded ? EMilOrderStatus::Succeeded : EMilOrderStatus::Aborted,
				Status == EMilOrderStatus::Succeeded ? FGameplayTag(MilSimTags::OrderResult_Completed) : Result);
		}
	}
	// Eltern-Auftrag pruefen
	if (Order.Parent.IsValid())
	{
		CheckParent(Order.Parent);
	}
}

const FMilOrder* UMilOrderSubsystem::FindOrder(FMilCommandId Id) const
{
	return ActiveOrders.Find(Id);
}

const FMilOrder* UMilOrderSubsystem::FindLastOrderOfOrg(FMilOrgId Org) const
{
	return LastOrderByOrg.Find(Org);
}

uint32 UMilOrderSubsystem::HighestOrderId() const
{
	uint32 Highest = 0;
	for (const TPair<FMilCommandId, FMilOrder>& Pair : ActiveOrders)
	{
		Highest = FMath::Max(Highest, Pair.Key.Value);
	}
	return Highest;
}

void UMilOrderSubsystem::CaptureState(TArray<FMilSavedOrder>& Out) const
{
	Out.Reset(ActiveOrders.Num());
	for (const TPair<FMilCommandId, FMilOrder>& Pair : ActiveOrders)
	{
		const FMilOrder& Order = Pair.Value;
		FMilSavedOrder& Saved = Out.AddDefaulted_GetRef();
		Saved.Id = Order.Id;
		Saved.Parent = Order.Parent;
		Saved.Children = Order.Children;
		Saved.bRequiredForParent = Order.bRequiredForParent;
		Saved.bIsChain = Order.bIsChain;
		Saved.Type = Order.Type;
		Saved.IssuerFaction = Order.IssuerFaction;
		Saved.TargetLocation = Order.TargetLocation;
		Saved.TargetUnit = Order.TargetUnit;
		Saved.Options = Order.Options;
		Saved.Units = Order.Units;
		Saved.RemainingUnits = Order.RemainingUnits;
		Saved.Orgs = Order.Orgs;
		Saved.ArrivedUnits = Order.ArrivedUnits;
		Saved.Status = static_cast<uint8>(Order.Status);
		Saved.Result = Order.Result;
		Saved.ElapsedSeconds = Order.ElapsedSeconds;
		Saved.InitialRounds = Order.InitialRounds;
		Saved.Arrived = Order.Arrived;
		Saved.Superseded = Order.Superseded;
		Saved.Stopped = Order.Stopped;
		Saved.Lost = Order.Lost;
	}
}

void UMilOrderSubsystem::RestoreState(const TArray<FMilSavedOrder>& In)
{
	ActiveOrders.Reset();
	LastOrderByOrg.Reset();
	SuspendedParents.Reset();
	History.Reset();	// Verlauf ist Anzeige, kein Zustand - er beginnt nach dem Laden neu
	for (const FMilSavedOrder& Saved : In)
	{
		FMilOrder Order;
		Order.Id = Saved.Id;
		Order.Parent = Saved.Parent;
		Order.Children = Saved.Children;
		Order.bRequiredForParent = Saved.bRequiredForParent;
		Order.bIsChain = Saved.bIsChain;
		Order.Type = Saved.Type;
		Order.IssuerFaction = Saved.IssuerFaction;
		Order.TargetLocation = Saved.TargetLocation;
		Order.TargetUnit = Saved.TargetUnit;
		Order.Options = Saved.Options;
		Order.Units = Saved.Units;
		Order.RemainingUnits = Saved.RemainingUnits;
		Order.Orgs = Saved.Orgs;
		Order.ArrivedUnits = Saved.ArrivedUnits;
		Order.Status = static_cast<EMilOrderStatus>(Saved.Status);
		Order.Result = Saved.Result;
		Order.ElapsedSeconds = Saved.ElapsedSeconds;
		Order.InitialRounds = Saved.InitialRounds;
		Order.Arrived = Saved.Arrived;
		Order.Superseded = Saved.Superseded;
		Order.Stopped = Saved.Stopped;
		Order.Lost = Saved.Lost;
		ActiveOrders.Add(Order.Id, Order);
		for (const FMilOrgId Org : Order.Orgs)
		{
			LastOrderByOrg.Add(Org, Order);
		}
	}
	CreatedOrderCount = FMath::Max(CreatedOrderCount, ActiveOrders.Num());
	UE_LOG(LogMilSim, Log, TEXT("Spielstand: %d laufende Auftraege wiederhergestellt"), ActiveOrders.Num());
}
