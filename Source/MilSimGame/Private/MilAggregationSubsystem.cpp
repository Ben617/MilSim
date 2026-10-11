#include "MilAggregationSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "MilFormationSubsystem.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLODSubsystem.h"
#include "MilNavClearanceSubsystem.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

static TAutoConsoleVariable<int32> CVarMilAggregationEnabled(
	TEXT("MilSim.Aggregation.Enabled"), 1,
	TEXT("1 = ferne Verbaende ohne Gegner im Umkreis als Datensatz fuehren (P3-M5)."));

namespace
{
	const FVector NavProjectionExtent(500.f, 500.f, 500.f);
	// Mitglieder waehrend der Aggregation: kleinere Suchbox (billiger); ausserhalb -> beim Anker bleiben
	const FVector MemberProjectionExtent(200.f, 200.f, 300.f);
	// Aggregations-Kandidaten werden nur in jedem n-ten Schritt gesucht (nicht zeitkritisch)
	constexpr int64 CandidateInterval = 20;
}

bool UMilAggregationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilAggregationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	FormationSubsystem = Collection.InitializeDependency<UMilFormationSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	ClearanceSubsystem = Collection.InitializeDependency<UMilNavClearanceSubsystem>();
	UnitSubsystem->OnUnitRemoved.AddUObject(this, &UMilAggregationSubsystem::HandleUnitRemoved);
}

void UMilAggregationSubsystem::Deinitialize()
{
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
	}
	Records.Reset();
	Super::Deinitialize();
}

int32 UMilAggregationSubsystem::NumFrozenUnits() const
{
	int32 Count = 0;
	for (const uint8 Frozen : FrozenMask)
	{
		Count += Frozen;
	}
	return Count;
}

bool UMilAggregationSubsystem::CanAggregate(FMilOrgId Root, FMilUnitId& OutAnchor, TArray<FMilUnitId>& OutUnits) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	OutUnits.Reset();
	OrganizationSubsystem->GetModel().CollectUnitsRecursive(Root, OutUnits);
	int32 Active = 0;
	int32 Anchors = 0;
	for (const FMilUnitId Unit : OutUnits)
	{
		if (!Store.CanAct(Unit))
		{
			continue;
		}
		++Active;
		const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
		const FMilUnitPath* Path = Store.FindPath(Unit);
		// Nur geschlossene Formation: keine abgekoppelten Einheiten, genau ein Anker, keine laufenden Umwege
		if (!Slot || Slot->bDetached || (Path && Path->bFormationRoute))
		{
			return false;
		}
		if (!Slot->Anchor.IsValid())
		{
			OutAnchor = Unit;
			++Anchors;
		}
	}
	return Active >= 2 && Anchors == 1;
}

void UMilAggregationSubsystem::UpdateStep()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const bool bEnabled = CVarMilAggregationEnabled.GetValueOnGameThread() != 0;

	// Disaggregieren: Gegner naeher, Kontakt, Anker ausgefallen, Formationszuordnung geaendert, abgeschaltet
	TArray<FMilOrgId> ToRelease;
	for (const TPair<FMilOrgId, FMilAggregateRecord>& Pair : Records)
	{
		const int32 AnchorIndex = Store.IndexOf(Pair.Value.Anchor);
		const bool bAnchorOk = AnchorIndex != INDEX_NONE && Store.CanAct(Pair.Value.Anchor);
		const bool bNear = !bAnchorOk || SimLODSubsystem->GetEnemyDistance(AnchorIndex) < AggregateDistance * DisaggregateFactor;
		const bool bChanged = RecordFormationRevision.FindRef(Pair.Key) != FormationSubsystem->GetAssignmentRevision();
		if (!bEnabled || bNear || bChanged || (bAnchorOk && SimLODSubsystem->GetLevel(AnchorIndex) == EMilSimLOD::High))
		{
			ToRelease.Add(Pair.Key);
		}
	}
	for (const FMilOrgId Org : ToRelease)
	{
		Disaggregate(Org);
	}

	// Aggregieren: oberste Verbaende fern vom Gegner, ohne Kontakt, geschlossene Formation (alle CandidateInterval Schritte)
	if (bEnabled && SimLODSubsystem->GetStepIndex() % CandidateInterval == 0)
	{
		TArray<FMilUnitId> Units;
		for (const FMilOrgId Root : OrganizationSubsystem->GetModel().GetRootOrgs())
		{
			if (Records.Contains(Root))
			{
				continue;
			}
			FMilUnitId Anchor;
			if (!CanAggregate(Root, Anchor, Units))
			{
				continue;
			}
			const int32 AnchorIndex = Store.IndexOf(Anchor);
			if (SimLODSubsystem->GetLevel(AnchorIndex) == EMilSimLOD::High || SimLODSubsystem->GetEnemyDistance(AnchorIndex) < AggregateDistance)
			{
				continue;
			}
			FMilAggregateRecord Record;
			if (MilSim::Aggregate::Build(Store, Root, Anchor, Units, Record) && !Record.Members.IsEmpty())
			{
				UE_LOG(LogMilSimOrg, Verbose, TEXT("Verband %s aggregiert (%d Soldaten, Kampfwert %.1f)"), *Root.ToString(), Record.Strength, Record.CombatValue);
				Records.Add(Root, MoveTemp(Record));
				RecordFormationRevision.Add(Root, FormationSubsystem->GetAssignmentRevision());
				bMaskDirty = true;
			}
		}
	}

	if (bMaskDirty || FrozenMask.Num() != Store.Num())
	{
		RebuildFrozenMask();
	}
}

void UMilAggregationSubsystem::FollowAnchors()
{
	if (Records.IsEmpty())
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	TArray<FMilUnitId, TInlineAllocator<32>> Settled;
	for (TPair<FMilOrgId, FMilAggregateRecord>& Pair : Records)
	{
		FMilAggregateRecord& Record = Pair.Value;
		const int32 AnchorIndex = Store.IndexOf(Record.Anchor);
		if (AnchorIndex == INDEX_NONE)
		{
			continue;
		}
		// Gestaffelt (Takt des Simulations-LOD des Ankers): Mitgliederplaetze aufs Navmesh projizieren
		const FVector AnchorLocation = Store.GetTransforms()[AnchorIndex].Location;
		if (Navigation && SimLODSubsystem->IsDue(AnchorIndex) && FVector::DistSquared2D(AnchorLocation, Record.LastProjectedAt) > FMath::Square(100.f))
		{
			Record.LastProjectedAt = AnchorLocation;
			Record.Location = AnchorLocation;
			Record.Yaw = Store.GetTransforms()[AnchorIndex].Yaw;
			for (FMilAggregateMember& Member : Record.Members)
			{
				const FVector Raw = MilSim::Aggregate::MemberWorldLocation(Record, Member);
				FNavLocation Projected;
				if (ClearanceSubsystem->IsPointClear(Raw))
				{
					Member.Correction = FVector::ZeroVector;
				}
				else if (Navigation->ProjectPointToNavigation(Raw, Projected, MemberProjectionExtent))
				{
					Member.Correction = FVector(Projected.Location.X - Raw.X, Projected.Location.Y - Raw.Y, 0.f);
				}
				else
				{
					Member.Correction = FVector(Record.Location.X - Raw.X, Record.Location.Y - Raw.Y, 0.f); // beim Anker bleiben
				}
			}
		}
		MilSim::Aggregate::FollowAnchor(Record, Store);

		// Anker angekommen: Mitglieder gelten als eingenommen (Befehlsabschluss wie beim Formationsfolgen)
		if (Store.GetOrderStates()[AnchorIndex].State != MilSimTags::UnitState_Moving)
		{
			for (FMilAggregateMember& Member : Record.Members)
			{
				const int32 Index = MilSim::Aggregate::ResolveIndex(Member, Store);
				if (Index == INDEX_NONE)
				{
					continue;
				}
				FMilUnitOrderState& Order = Store.GetOrderStatesMutable()[Index];
				if (Order.State == MilSimTags::UnitState_Moving && MilSim::Health::CanAct(Store.GetHealth()[Index]))
				{
					Order.State = MilSimTags::UnitState_Idle;
					Store.GetMovementsMutable()[Index].Velocity = FVector::ZeroVector;
					Settled.Add(Member.Unit);
				}
			}
		}
	}
	for (const FMilUnitId Unit : Settled)
	{
		FormationSubsystem->OnUnitFormationSettled.Broadcast(Unit);
	}
}

void UMilAggregationSubsystem::Disaggregate(FMilOrgId Org)
{
	FMilAggregateRecord Record;
	if (!Records.RemoveAndCopyValue(Org, Record))
	{
		return;
	}
	RecordFormationRevision.Remove(Org);
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	TArray<int32> Indices;
	for (const FMilAggregateMember& Member : Record.Members)
	{
		const int32 Index = Store.IndexOf(Member.Unit);
		if (Index == INDEX_NONE)
		{
			continue;
		}
		Indices.Add(Index);
		// Auf das Navmesh (starr mitgefuehrte Plaetze koennen in Hindernissen liegen)
		FNavLocation Projected;
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[Index];
		if (Navigation && Navigation->ProjectPointToNavigation(Transform.Location, Projected, NavProjectionExtent))
		{
			Transform.Location = FVector(Projected.Location.X, Projected.Location.Y, Transform.Location.Z);
		}
		Store.GetMovementsMutable()[Index].Velocity = FVector::ZeroVector;
	}
	// Folger-Pruefung ab der neuen Position (sonst Strahl vom alten, laengst verlassenen Ort)
	FormationSubsystem->ResetValidatedPositions(Indices);
	bMaskDirty = true;
	UE_LOG(LogMilSimOrg, Verbose, TEXT("Verband %s disaggregiert (%d Soldaten)"), *Org.ToString(), Indices.Num() + 1);
}

void UMilAggregationSubsystem::RebuildFrozenMask()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	FrozenMask.Init(0, Store.Num());
	for (const TPair<FMilOrgId, FMilAggregateRecord>& Pair : Records)
	{
		for (const FMilAggregateMember& Member : Pair.Value.Members)
		{
			const int32 Index = Store.IndexOf(Member.Unit);
			if (Index != INDEX_NONE)
			{
				FrozenMask[Index] = 1;
			}
		}
	}
	bMaskDirty = false;
}

void UMilAggregationSubsystem::HandleUnitRemoved(FMilUnitId Unit)
{
	// Indizes verschieben sich; betroffenen Verband aufloesen
	for (const TPair<FMilOrgId, FMilAggregateRecord>& Pair : Records)
	{
		if (Pair.Value.Anchor == Unit || Pair.Value.Members.ContainsByPredicate([Unit](const FMilAggregateMember& M) { return M.Unit == Unit; }))
		{
			Records.Remove(Pair.Key);
			RecordFormationRevision.Remove(Pair.Key);
			break;
		}
	}
	bMaskDirty = true;
}
