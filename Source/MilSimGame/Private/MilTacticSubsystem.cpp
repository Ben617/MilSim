#include "MilTacticSubsystem.h"
#include "Engine/World.h"
#include "MilCommandSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrderSubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

bool UMilTacticSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilTacticSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CommandSubsystem = Collection.InitializeDependency<UMilCommandSubsystem>();
	OrderSubsystem = Collection.InitializeDependency<UMilOrderSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	PerceptionSubsystem = Collection.InitializeDependency<UMilPerceptionSubsystem>();
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();
	CombatSubsystem = Collection.InitializeDependency<UMilCombatSubsystem>();
	CommandSubsystem->OnTacticCommand.AddUObject(this, &UMilTacticSubsystem::OnTacticCommand);
	OrderSubsystem->OnOrderFinished.AddUObject(this, &UMilTacticSubsystem::OnOrderFinished);
	for (const TSoftObjectPtr<UMilTacticDefinition>& Soft : GetDefault<UMilSimSettings>()->TacticDefinitions)
	{
		if (const UMilTacticDefinition* Definition = Soft.LoadSynchronous())
		{
			Definitions.Add(Definition);
		}
	}
	UE_LOG(LogMilSimCommand, Log, TEXT("%d Taktiken geladen."), Definitions.Num());
}

void UMilTacticSubsystem::Deinitialize()
{
	if (CommandSubsystem)
	{
		CommandSubsystem->OnTacticCommand.RemoveAll(this);
	}
	if (OrderSubsystem)
	{
		OrderSubsystem->OnOrderFinished.RemoveAll(this);
	}
	Super::Deinitialize();
}

const UMilTacticDefinition* UMilTacticSubsystem::FindDefinition(const FGameplayTag& Tactic) const
{
	for (const TObjectPtr<const UMilTacticDefinition>& Definition : Definitions)
	{
		if (Definition && Definition->TacticTag == Tactic)
		{
			return Definition;
		}
	}
	return nullptr;
}

TArray<const UMilTacticDefinition*> UMilTacticSubsystem::GetTacticsFor(TConstArrayView<FMilOrgId> Orgs) const
{
	TArray<const UMilTacticDefinition*> Result;
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	for (const TObjectPtr<const UMilTacticDefinition>& Definition : Definitions)
	{
		bool bAllowed = Definition && !Orgs.IsEmpty();
		for (const FMilOrgId Org : Orgs)
		{
			const FMilOrgNode* Node = Model.FindOrg(Org);
			bAllowed &= Node && (Definition->Echelons.IsEmpty() || Definition->Echelons.HasTagExact(Node->Echelon));
		}
		if (bAllowed)
		{
			Result.Add(Definition);
		}
	}
	return Result;
}

const FMilTacticOperation* UMilTacticSubsystem::FindOperationOfUnit(FMilUnitId Unit) const
{
	return Operations.FindByPredicate([Unit](const FMilTacticOperation& Op) { return Op.Units.Contains(Unit); });
}

FString UMilTacticSubsystem::DescribeOperation(const FMilTacticOperation& Op) const
{
	const FMilTacticPhase* Phase = Op.Definition && Op.Definition->Phases.IsValidIndex(Op.Phase) ? &Op.Definition->Phases[Op.Phase] : nullptr;
	return FString::Printf(TEXT("%s: %s%s%s"), Op.Definition ? *Op.Definition->DisplayName.ToString() : TEXT("?"),
		Phase ? *Phase->DisplayName.ToString() : TEXT("-"), Op.Role.IsEmpty() ? TEXT("") : TEXT(" - "), *Op.Role);
}

void UMilTacticSubsystem::OnOrderFinished(const FMilOrder& Order)
{
	for (const FMilTacticOperation& Op : Operations)
	{
		if (Op.Issued.Contains(Order.Id))
		{
			FinishedOrders.Add(Order.Id);
			return;
		}
	}
}

void UMilTacticSubsystem::OnTacticCommand(FMilCommandId CommandId, const FMilCommandRequest& Request, TConstArrayView<FMilUnitId> Units)
{
	const UMilTacticDefinition* Definition = FindDefinition(Request.ParameterTag);
	if (!Definition || Definition->Phases.IsEmpty())
	{
		UE_LOG(LogMilSimCommand, Warning, TEXT("Taktik %s unbekannt"), *Request.ParameterTag.ToString());
		return;
	}
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Units, TopOrgs);
	if (TopOrgs.IsEmpty() || GetTacticsFor(TopOrgs).Find(Definition) == INDEX_NONE)
	{
		UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s fuer diese Auswahl nicht moeglich (Ebene/kein vollstaendiger Verband)"), *Request.ParameterTag.ToString());
		return;
	}
	// Laufende Taktiken dieser Einheiten enden
	for (int32 i = Operations.Num() - 1; i >= 0; --i)
	{
		if (Operations[i].Units.ContainsByPredicate([&Units](FMilUnitId U) { return Units.Contains(U); }))
		{
			EndOperation(i);
		}
	}
	FMilTacticOperation& Op = Operations.AddDefaulted_GetRef();
	Op.Id = CommandId;
	Op.Definition = Definition;
	Op.Faction = Request.IssuerFaction;
	Op.Target = Request.TargetLocation;
	Op.Units = TArray<FMilUnitId>(Units);
	Op.Name = OrganizationSubsystem->GetOrgPath(TopOrgs[0]) + (TopOrgs.Num() > 1 ? FString::Printf(TEXT(" (+%d)"), TopOrgs.Num() - 1) : FString());
	UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s beginnt: %s, Ziel %s"), *Definition->DisplayName.ToString(), *Op.Name, *Op.Target.ToCompactString());
	StartPhase(Op, 0);
}

void UMilTacticSubsystem::EndOperation(int32 Index)
{
	if (Operations[Index].bCloseAssault)
	{
		CombatSubsystem->SetCloseAssault(Operations[Index].Units, false);
	}
	// Einsatzregel nach der Taktik wieder aus Verband bzw. eigener Einstellung (K-M3)
	CommandSubsystem->RefreshROE(Operations[Index].Units);
	Operations.RemoveAt(Index);
}

void UMilTacticSubsystem::SimulateStep(float StepSeconds)
{
	++StepIndex;
	for (FMilTacticOperation& Op : Operations)
	{
		Op.SecondsInPhase += StepSeconds;
	}
	if (Operations.IsEmpty())
	{
		return;
	}
	for (int32 i = Operations.Num() - 1; i >= 0; --i)
	{
		FMilTacticOperation& Op = Operations[i];
		// Gestaffelt: jede Taktik alle UpdateInterval Schritte, verteilt nach ihrer ID (keine Befehlsspitzen)
		if ((StepIndex + Op.Id.Value) % UpdateInterval != 0)
		{
			continue;
		}
		if (ActiveUnits(Op.Units).IsEmpty())
		{
			UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s: %s ausgefallen"), *Op.Definition->DisplayName.ToString(), *Op.Name);
			EndOperation(i);
			continue;
		}
		if (IsCancelled(Op))
		{
			UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s: %s durch neuen Befehl beendet"), *Op.Definition->DisplayName.ToString(), *Op.Name);
			EndOperation(i);
			continue;
		}
		if (!UpdateOperation(Op))
		{
			UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s: %s abgeschlossen"), *Op.Definition->DisplayName.ToString(), *Op.Name);
			EndOperation(i);
		}
	}
	// Erledigte Teilauftraege vergessen, die keine Taktik mehr braucht
	if (Operations.IsEmpty())
	{
		FinishedOrders.Reset();
	}
}

bool UMilTacticSubsystem::IsCancelled(const FMilTacticOperation& Op) const
{
	if (StepIndex - Op.LastIssueStep < IssueGraceSteps)
	{
		return false;
	}
	// Mehrheit der handlungsfaehigen Einheiten fuehrt einen fremden Auftrag aus
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	int32 Own = 0, Foreign = 0;
	for (const FMilUnitId Unit : ActiveUnits(Op.Units))
	{
		const FMilCommandId Command = Store.FindOrderState(Unit)->CurrentCommand;
		if (Command.IsValid() && !Op.Issued.Contains(Command))
		{
			++Foreign;
		}
		else
		{
			++Own;
		}
	}
	return Foreign > Own;
}

TArray<FMilUnitId> UMilTacticSubsystem::ActiveUnits(TConstArrayView<FMilUnitId> Units) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Result;
	for (const FMilUnitId Unit : Units)
	{
		if (Store.CanAct(Unit))
		{
			Result.Add(Unit);
		}
	}
	return Result;
}

bool UMilTacticSubsystem::Centroid(TConstArrayView<FMilUnitId> Units, FVector& Out) const
{
	const TArray<FMilUnitId> Active = ActiveUnits(Units);
	return !Active.IsEmpty() && UnitSubsystem->GetStore().ComputeCentroid(Active, Out);
}

FMilCommandId UMilTacticSubsystem::Issue(FMilTacticOperation& Op, const FGameplayTag& Type, TConstArrayView<FMilUnitId> Units, const FVector& Target,
	FMilUnitId TargetUnit, const FGameplayTag& Parameter)
{
	FMilCommandRequest Request;
	Request.IssuerFaction = Op.Faction;
	Request.CommandType = Type;
	Request.Units = ActiveUnits(Units);
	Request.TargetLocation = Target;
	Request.TargetUnit = TargetUnit;
	Request.ParameterTag = Parameter;
	Request.bTemporaryROE = true; // Taktik setzt die Einsatzregel nur voruebergehend (K-M3)
	if (Request.Units.IsEmpty())
	{
		return FMilCommandId();
	}
	const FMilCommandResult Result = CommandSubsystem->SubmitRequest(Request);
	if (Result.IsAccepted())
	{
		Op.Issued.Add(Result.CommandId);
		Op.LastIssueStep = StepIndex;
	}
	return Result.CommandId;
}

bool UMilTacticSubsystem::IsPartDone(const FMilTacticPart& Part) const
{
	if (!Part.Command.IsValid() || FinishedOrders.Contains(Part.Command))
	{
		return true;
	}
	// Dauerhafte Auftraege (Verteidigen): alle verbliebenen Einheiten haben ihren Platz erreicht
	if (const FMilOrder* Order = OrderSubsystem->FindOrder(Part.Command))
	{
		return Order->Status == EMilOrderStatus::Active && !Order->RemainingUnits.IsEmpty()
			&& Order->ArrivedUnits.Num() >= Order->RemainingUnits.Num();
	}
	return false; // noch nicht ausgefuehrt (eingereiht)
}

void UMilTacticSubsystem::BuildElements(const FMilTacticOperation& Op, int32 MinCount, TArray<FMilTacticPart>& OutParts) const
{
	OutParts.Reset();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TArray<FMilUnitId> Active = ActiveUnits(Op.Units);
	TArray<FMilOrgId> TopOrgs;
	Model.FindTopOrgsFullyCovered(Active, TopOrgs);
	TArray<FMilOrgId> ElementOrgs;
	TArray<FMilUnitId> Direct;
	if (TopOrgs.Num() == 1)
	{
		const FMilOrgNode* Node = Model.FindOrg(TopOrgs[0]);
		ElementOrgs = Node->Children;
		Direct = Node->Units;
	}
	else
	{
		ElementOrgs = TopOrgs;
	}
	for (const FMilOrgId Org : ElementOrgs)
	{
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Org, Members);
		Members.RemoveAll([&](FMilUnitId U) { return !Active.Contains(U); });
		if (!Members.IsEmpty())
		{
			FMilTacticPart& Part = OutParts.AddDefaulted_GetRef();
			Part.Units = MoveTemp(Members);
			Part.Name = Model.FindOrg(Org)->Name;
		}
	}
	Direct.RemoveAll([&](FMilUnitId U) { return !Active.Contains(U); });
	if (OutParts.Num() >= MinCount)
	{
		// Fuehrung (direkte Einheiten) geht mit dem letzten Teil
		if (!Direct.IsEmpty())
		{
			OutParts.Last().Units.Append(Direct);
		}
		return;
	}
	// Zu wenige Untereinheiten: alle Einheiten nach Seitenlage aufteilen
	OutParts.Reset();
	TArray<FMilTacticElement> Elements;
	for (int32 k = 0; k < Active.Num(); ++k)
	{
		Elements.Add({ k, Store.FindTransform(Active[k])->Location });
	}
	TArray<int32> A, B;
	MilSim::Tactics::SplitInTwo(Elements, Op.Direction, A, B);
	for (const TArray<int32>* Keys : { &A, &B })
	{
		FMilTacticPart& Part = OutParts.AddDefaulted_GetRef();
		Part.Name = Keys == &A ? TEXT("Teil A") : TEXT("Teil B");
		for (const int32 Key : *Keys)
		{
			Part.Units.Add(Active[Key]);
		}
	}
	OutParts.RemoveAll([](const FMilTacticPart& P) { return P.Units.IsEmpty(); });
}

bool UMilTacticSubsystem::FindNearestContact(const FGameplayTag& Faction, const FVector& From, float MaxDistance, FVector& OutLocation, FMilUnitId& OutUnit) const
{
	const FMilContactList* Contacts = PerceptionSubsystem->FindContacts(Faction);
	if (!Contacts)
	{
		return false;
	}
	// Nur frische Kontakte (gesehen bzw. gehoert in den letzten ContactFreshSeconds), handlungsfaehig; ohne Sortieren
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilContact* Nearest = Contacts->FindNearest(From, FMath::Min(MaxDistance, 1.0e7f), PerceptionSubsystem->GetTime(), ContactFreshSeconds,
		[&Store](FMilUnitId Unit) { return Unit.IsValid() && Store.CanAct(Unit); });
	if (!Nearest)
	{
		return false;
	}
	OutLocation = Nearest->Location;
	OutUnit = Nearest->Unit;
	return true;
}

FVector UMilTacticSubsystem::SnapToCover(const FVector& Location, float Radius) const
{
	float Best = Radius * Radius;
	FVector Result = Location;
	for (const FMilCoverPoint& Point : CoverSubsystem->GetCoverPoints())
	{
		const float DistSq = static_cast<float>(FVector::DistSquared2D(Point.Location, Location));
		if (DistSq < Best)
		{
			Best = DistSq;
			Result = Point.Location;
		}
	}
	return Result;
}

void UMilTacticSubsystem::StartPhase(FMilTacticOperation& Op, int32 PhaseIndex)
{
	Op.Phase = PhaseIndex;
	Op.SecondsInPhase = 0.f;
	Op.bPhaseComplete = false;
	Op.Role.Reset();
	Op.ActiveAtPhaseStart = ActiveUnits(Op.Units).Num();
	FVector Center;
	if (Centroid(Op.Units, Center))
	{
		const FVector ToTarget = (Op.Target - Center) * FVector(1.f, 1.f, 0.f);
		if (!ToTarget.IsNearlyZero(100.f))
		{
			Op.Direction = ToTarget.GetSafeNormal();
		}
	}
	const FMilTacticPhase& Phase = Op.Definition->Phases[PhaseIndex];
	UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s: %s - Phase %s"), *Op.Definition->DisplayName.ToString(), *Op.Name, *Phase.DisplayName.ToString());
	// Einbruch (N-M7) gilt nur in seiner Phase
	if (Op.bCloseAssault != Phase.bCloseAssault)
	{
		Op.bCloseAssault = Phase.bCloseAssault;
		CombatSubsystem->SetCloseAssault(Op.Units, Op.bCloseAssault);
	}
	switch (Phase.Behavior)
	{
	case EMilTacticBehavior::Move:
	{
		Op.Parts.Reset();
		FMilTacticPart& Part = Op.Parts.AddDefaulted_GetRef();
		Part.Units = ActiveUnits(Op.Units);
		Part.Name = TEXT("alle");
		Part.Command = Issue(Op, Phase.bFast ? MilSimTags::Command_MoveFast : MilSimTags::Command_Move, Part.Units, Op.Target);
		if (Phase.ROE.IsValid())
		{
			Issue(Op, MilSimTags::Command_SetROE, Part.Units, FVector::ZeroVector, FMilUnitId(), Phase.ROE);
		}
		Op.Role = Phase.bFast ? TEXT("alle schnell zum Ziel") : TEXT("alle zum Ziel");
		break;
	}
	case EMilTacticBehavior::Bound:
		BuildElements(Op, 2, Op.Parts);
		if (Op.Parts.Num() > 2)
		{
			// Mehr als zwei Untereinheiten: in zwei Teile zusammenfassen (abwechselnd nach Seitenlage)
			TArray<FMilTacticElement> Elements;
			for (int32 k = 0; k < Op.Parts.Num(); ++k)
			{
				FVector PartCenter;
				Centroid(Op.Parts[k].Units, PartCenter);
				Elements.Add({ k, PartCenter });
			}
			TArray<int32> A, B;
			MilSim::Tactics::SplitInTwo(Elements, Op.Direction, A, B);
			TArray<FMilTacticPart> Two;
			for (const TArray<int32>* Keys : { &A, &B })
			{
				FMilTacticPart& Part = Two.AddDefaulted_GetRef();
				for (const int32 Key : *Keys)
				{
					Part.Units.Append(Op.Parts[Key].Units);
					Part.Name += (Part.Name.IsEmpty() ? TEXT("") : TEXT(" + ")) + Op.Parts[Key].Name;
				}
			}
			Op.Parts = MoveTemp(Two);
		}
		Op.MovingPart = 0;
		StartBoundLeg(Op);
		break;
	case EMilTacticBehavior::Defend:
	{
		FVector Front = Op.Direction;
		FVector Enemy;
		FMilUnitId EnemyUnit;
		if (FindNearestContact(Op.Faction, Op.Target, TNumericLimits<float>::Max(), Enemy, EnemyUnit))
		{
			Front = (Enemy - Op.Target) * FVector(1.f, 1.f, 0.f);
		}
		StartDefend(Op, Op.Target, Front);
		break;
	}
	case EMilTacticBehavior::Observe:
	{
		// Beobachten (T-M7): liegen, Feuer halten (Beobachten-Auftrag), Blick in die Anmarschrichtung
		Op.Parts.Reset();
		FMilTacticPart& Part = Op.Parts.AddDefaulted_GetRef();
		Part.Units = ActiveUnits(Op.Units);
		Part.Name = TEXT("alle");
		Part.Command = Issue(Op, MilSimTags::Command_Observe, Part.Units, Op.Target);
		Op.bFireOpened = false;
		Op.Reported.Reset();
		Op.Role = TEXT("beobachtet, Feuer halten");
		break;
	}
	case EMilTacticBehavior::Delay:
	{
		// Stellungsfolge: zuerst die eigene Position, dann alle PositionSpacing zum Ziel
		FVector Start = Op.Target;
		Centroid(Op.Units, Start);
		MilSim::Tactics::ComputeDelayPositions(Start, Op.Target, Op.Definition->PositionSpacing, Op.DelayPositions);
		Op.DelayPositions.Insert(Start, 0);
		Op.DelayIndex = 0;
		Op.bDelayMoving = false;
		Op.ActiveAtPosition = ActiveUnits(Op.Units).Num();
		StartDefend(Op, Start, Start - Op.Target);
		break;
	}
	}
}

void UMilTacticSubsystem::StartBoundLeg(FMilTacticOperation& Op)
{
	if (Op.Parts.Num() < 2)
	{
		// Nur ein Teil: einfach vorgehen
		if (!Op.Parts.IsEmpty())
		{
			Op.Parts[0].Command = Issue(Op, MilSimTags::Command_MoveFast, Op.Parts[0].Units, Op.Target);
		}
		Op.MovingPart = 0;
		return;
	}
	const FMilTacticPhase& Phase = Op.Definition->Phases[Op.Phase];
	FMilTacticPart& Moving = Op.Parts[Op.MovingPart];
	FMilTacticPart& Overwatch = Op.Parts[1 - Op.MovingPart];
	FVector MovingCenter, OverwatchCenter;
	Centroid(Moving.Units, MovingCenter);
	Centroid(Overwatch.Units, OverwatchCenter);
	const float Step = MilSim::Tactics::ComputeBoundStep(MovingCenter, OverwatchCenter, Op.Target, Op.Direction, Op.Definition->BoundDistance);
	const FVector Goal = FVector(MovingCenter.X, MovingCenter.Y, Op.Target.Z) + Op.Direction * Step;
	Moving.Command = Issue(Op, Phase.bFast ? MilSimTags::Command_MoveFast : MilSimTags::Command_Move, Moving.Units, Goal);
	if (Phase.ROE.IsValid())
	{
		Issue(Op, MilSimTags::Command_SetROE, Moving.Units, FVector::ZeroVector, FMilUnitId(), Phase.ROE);
	}
	// Ueberwachen: bekannten Gegner niederhalten, sonst halten mit Feuer frei
	FVector Enemy;
	FMilUnitId EnemyUnit;
	if (FindNearestContact(Op.Faction, OverwatchCenter, Op.Definition->OverwatchRange, Enemy, EnemyUnit))
	{
		Overwatch.Command = Issue(Op, MilSimTags::Command_Suppress, Overwatch.Units, Enemy, EnemyUnit);
		Op.Role = FString::Printf(TEXT("%s springt, %s haelt nieder"), *Moving.Name, *Overwatch.Name);
	}
	else
	{
		Overwatch.Command = Issue(Op, MilSimTags::Command_Hold, Overwatch.Units, OverwatchCenter);
		Issue(Op, MilSimTags::Command_SetROE, Overwatch.Units, FVector::ZeroVector, FMilUnitId(), MilSimTags::ROE_FireAtWill);
		Op.Role = FString::Printf(TEXT("%s springt, %s ueberwacht"), *Moving.Name, *Overwatch.Name);
	}
}

void UMilTacticSubsystem::StartDefend(FMilTacticOperation& Op, const FVector& Center, const FVector& Front)
{
	BuildElements(Op, 1, Op.Parts);
	TArray<FVector> Positions;
	MilSim::Tactics::ComputeSectorPositions(Center, Front, Op.Parts.Num(), Op.Definition->SectorSpacing, Positions);
	// Abschnitte links -> rechts nach Seitenlage der Teile (keine Kreuzungen)
	FVector Forward = Front * FVector(1.f, 1.f, 0.f);
	Forward = Forward.IsNearlyZero() ? Op.Direction : Forward.GetSafeNormal();
	const FVector Right(-Forward.Y, Forward.X, 0.f);
	Op.Parts.StableSort([&](const FMilTacticPart& A, const FMilTacticPart& B)
	{
		FVector CA, CB;
		Centroid(A.Units, CA);
		Centroid(B.Units, CB);
		return FVector::DotProduct(CA, Right) < FVector::DotProduct(CB, Right);
	});
	for (int32 k = 0; k < Op.Parts.Num(); ++k)
	{
		const FVector Position = SnapToCover(Positions[k], Op.Definition->CoverSearchRadius);
		Op.Parts[k].Command = Issue(Op, MilSimTags::Command_Defend, Op.Parts[k].Units, Position);
	}
	Op.bFireOpened = false;
	Op.Role = FString::Printf(TEXT("%d Abschnitte beziehen, Feuer ab %.0f m"), Op.Parts.Num(), Op.Definition->OpenFireDistance / 100.f);
}

void UMilTacticSubsystem::UpdateDefendFire(FMilTacticOperation& Op)
{
	if (Op.bFireOpened)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TArray<FMilUnitId> Active = ActiveUnits(Op.Units);
	FVector Center;
	Centroid(Active, Center);
	FVector Enemy;
	FMilUnitId EnemyUnit;
	const bool bEnemyClose = FindNearestContact(Op.Faction, Center, Op.Definition->OpenFireDistance, Enemy, EnemyUnit);
	bool bUnderFire = false;
	for (const FMilUnitId Unit : Active)
	{
		bUnderFire |= Store.FindMorale(Unit)->Suppression > 0.2f;
	}
	if (bEnemyClose || bUnderFire)
	{
		Op.bFireOpened = true;
		Issue(Op, MilSimTags::Command_SetROE, Active, FVector::ZeroVector, FMilUnitId(), MilSimTags::ROE_FireAtWill);
		Op.Role = bUnderFire ? TEXT("unter Beschuss - Feuer frei") : TEXT("Gegner in Feuereroeffnungsentfernung - Feuer frei");
		return;
	}
	// Bis dahin Feuer halten (Verteidigen setzt "Feuer frei", sobald die Teilauftraege wirken)
	TArray<FMilUnitId> Firing;
	for (const FMilUnitId Unit : Active)
	{
		if (Store.FindCombat(Unit)->ROE == MilSimTags::ROE_FireAtWill)
		{
			Firing.Add(Unit);
		}
	}
	if (!Firing.IsEmpty() && StepIndex - Op.LastIssueStep >= 2)
	{
		Issue(Op, MilSimTags::Command_SetROE, Firing, FVector::ZeroVector, FMilUnitId(), MilSimTags::ROE_HoldFire);
	}
}

void UMilTacticSubsystem::UpdateObserve(FMilTacticOperation& Op)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TArray<FMilUnitId> Active = ActiveUnits(Op.Units);
	FVector Center;
	if (!Centroid(Active, Center))
	{
		return;
	}
	// Neue Kontakte in Beobachtungsweite melden
	if (const FMilContactList* Contacts = PerceptionSubsystem->FindContacts(Op.Faction))
	{
		TArray<const FMilContact*> Sorted;
		Contacts->GetSorted(Sorted);
		for (const FMilContact* Contact : Sorted)
		{
			if (Contact->Unit.IsValid() && !Op.Reported.Contains(Contact->Unit) && Store.CanAct(Contact->Unit)
				&& PerceptionSubsystem->GetTime() - Contact->LastUpdateTime <= ContactFreshSeconds
				&& FVector::Dist2D(Center, Contact->Location) <= Op.Definition->ObserveRange)
			{
				Op.Reported.Add(Contact->Unit);
				UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s: %s meldet Kontakt %s bei %s"), *Op.Definition->DisplayName.ToString(), *Op.Name,
					*Contact->Unit.ToString(), *Contact->Location.ToCompactString());
				OnContactReported.Broadcast(Op.Id, Contact->Unit, Contact->Location);
			}
		}
	}
	if (Op.bFireOpened)
	{
		return;
	}
	// Entdeckt: unter Beschuss oder ein Gegner hat einen Beobachter als Ziel -> Feuer erwidern
	bool bDetected = false;
	for (const FMilUnitId Unit : Active)
	{
		bDetected |= Store.FindMorale(Unit)->Suppression > 0.2f;
	}
	if (!bDetected)
	{
		const TConstArrayView<FMilUnitCombat> Combat = Store.GetCombat();
		const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
		for (int32 j = 0; j < Combat.Num() && !bDetected; ++j)
		{
			bDetected = Identities[j].Faction != Op.Faction && Combat[j].Target.IsValid() && Active.Contains(Combat[j].Target);
		}
	}
	if (bDetected)
	{
		Op.bFireOpened = true;
		Issue(Op, MilSimTags::Command_SetROE, Active, FVector::ZeroVector, FMilUnitId(), MilSimTags::ROE_FireAtWill);
		UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s: %s entdeckt - erwidert das Feuer"), *Op.Definition->DisplayName.ToString(), *Op.Name);
	}
	Op.Role = FString::Printf(TEXT("%s, %d Kontakte gemeldet"), Op.bFireOpened ? TEXT("entdeckt - erwidert das Feuer") : TEXT("beobachtet, Feuer halten"),
		Op.Reported.Num());
}

bool UMilTacticSubsystem::UpdateOperation(FMilTacticOperation& Op)
{
	const FMilTacticPhase& Phase = Op.Definition->Phases[Op.Phase];
	switch (Phase.Behavior)
	{
	case EMilTacticBehavior::Move:
		Op.bPhaseComplete = Op.Parts.IsEmpty() || IsPartDone(Op.Parts[0]);
		break;
	case EMilTacticBehavior::Bound:
	{
		if (Op.Parts.Num() < 2)
		{
			Op.bPhaseComplete = Op.Parts.IsEmpty() || IsPartDone(Op.Parts[0]);
			break;
		}
		if (!IsPartDone(Op.Parts[Op.MovingPart]))
		{
			break;
		}
		// Beide Teile an der Ziellinie -> fertig, sonst Wechsel
		bool bAllAtTarget = true;
		for (const FMilTacticPart& Part : Op.Parts)
		{
			FVector PartCenter;
			if (Centroid(Part.Units, PartCenter))
			{
				bAllAtTarget &= FVector::DotProduct(Op.Target - PartCenter, Op.Direction) <= ArrivedTolerance + 200.f;
			}
		}
		if (bAllAtTarget)
		{
			Op.bPhaseComplete = true;
			break;
		}
		Op.MovingPart = 1 - Op.MovingPart;
		StartBoundLeg(Op);
		break;
	}
	case EMilTacticBehavior::Defend:
	{
		bool bAllDone = true;
		for (const FMilTacticPart& Part : Op.Parts)
		{
			bAllDone &= IsPartDone(Part);
		}
		UpdateDefendFire(Op);
		Op.bPhaseComplete = bAllDone;
		break;
	}
	case EMilTacticBehavior::Observe:
		UpdateObserve(Op);
		Op.bPhaseComplete = false; // dauerhaft
		break;
	case EMilTacticBehavior::Delay:
	{
		if (Op.bDelayMoving)
		{
			if (Op.Parts.IsEmpty() || IsPartDone(Op.Parts[0]))
			{
				// Neue Stellung erreicht: Front weiter zum Gegner (vom Ziel weg)
				Op.bDelayMoving = false;
				Op.ActiveAtPosition = ActiveUnits(Op.Units).Num();
				const FVector Here = Op.DelayPositions[Op.DelayIndex];
				const FVector Back = Op.DelayIndex > 0 ? Op.DelayPositions[Op.DelayIndex - 1] : Here - Op.Direction;
				StartDefend(Op, Here, Back - Here);
			}
			break;
		}
		UpdateDefendFire(Op);
		const bool bLast = Op.DelayIndex >= Op.DelayPositions.Num() - 1;
		if (bLast)
		{
			bool bAllDone = true;
			for (const FMilTacticPart& Part : Op.Parts)
			{
				bAllDone &= IsPartDone(Part);
			}
			Op.bPhaseComplete = bAllDone;
			break;
		}
		FVector Center, Enemy;
		FMilUnitId EnemyUnit;
		Centroid(Op.Units, Center);
		const bool bEnemyClose = FindNearestContact(Op.Faction, Center, Op.Definition->DelayTriggerDistance, Enemy, EnemyUnit);
		const float Losses = Op.ActiveAtPosition > 0 ? 1.f - static_cast<float>(ActiveUnits(Op.Units).Num()) / Op.ActiveAtPosition : 0.f;
		if (bEnemyClose || Losses >= Op.Definition->DelayLossFraction)
		{
			++Op.DelayIndex;
			Op.bDelayMoving = true;
			Op.Parts.Reset();
			FMilTacticPart& Part = Op.Parts.AddDefaulted_GetRef();
			Part.Units = ActiveUnits(Op.Units);
			Part.Name = TEXT("alle");
			Part.Command = Issue(Op, MilSimTags::Command_MoveFast, Part.Units, Op.DelayPositions[Op.DelayIndex]);
			Issue(Op, MilSimTags::Command_SetROE, Part.Units, FVector::ZeroVector, FMilUnitId(), MilSimTags::ROE_FireAtWill);
			Op.Role = FString::Printf(TEXT("weicht auf Stellung %d/%d aus (%s)"), Op.DelayIndex + 1, Op.DelayPositions.Num(),
				bEnemyClose ? TEXT("Gegner zu nah") : TEXT("Verluste"));
			UE_LOG(LogMilSimCommand, Log, TEXT("Taktik %s: %s %s"), *Op.Definition->DisplayName.ToString(), *Op.Name, *Op.Role);
		}
		else
		{
			Op.Role = FString::Printf(TEXT("haelt Stellung %d/%d"), Op.DelayIndex + 1, Op.DelayPositions.Num());
		}
		break;
	}
	}

	// Wechselbedingungen
	FMilTacticSnapshot Snapshot;
	Snapshot.bPhaseComplete = Op.bPhaseComplete;
	Snapshot.SecondsInPhase = Op.SecondsInPhase;
	Snapshot.LossesSincePhaseStart = Op.ActiveAtPhaseStart > 0 ? 1.f - static_cast<float>(ActiveUnits(Op.Units).Num()) / Op.ActiveAtPhaseStart : 0.f;
	FVector Center, Enemy;
	FMilUnitId EnemyUnit;
	if (Centroid(Op.Units, Center) && FindNearestContact(Op.Faction, Center, TNumericLimits<float>::Max(), Enemy, EnemyUnit))
	{
		Snapshot.NearestEnemyDistance = static_cast<float>(FVector::Dist2D(Center, Enemy));
	}
	const int32 Transition = MilSim::Tactics::FindTransition(Phase, Snapshot);
	if (Transition == INDEX_NONE)
	{
		return true;
	}
	const int32 Next = Phase.Transitions[Transition].NextPhase;
	if (!Op.Definition->Phases.IsValidIndex(Next))
	{
		return false;
	}
	StartPhase(Op, Next);
	return true;
}
