#include "MilFormationSubsystem.h"
#include "Engine/World.h"
#include "MilEchelonDefinition.h"
#include "MilFormationDefinition.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"
#include "MilPosture.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimProfiling.h"
#include "MilSimLODSubsystem.h"
#include "MilNavClearanceSubsystem.h"
#include "MilNavigationUtils.h"
#include "MilMorale.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"

bool UMilFormationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilFormationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	ClearanceSubsystem = Collection.InitializeDependency<UMilNavClearanceSubsystem>();
	OrganizationSubsystem->OnHierarchyChanged.AddUObject(this, &UMilFormationSubsystem::MarkDirty);
	UnitSubsystem->OnUnitRemoved.AddWeakLambda(this, [this](FMilUnitId) { MarkDirty(); });
	// Nur Ausfaelle aendern die Zuordnung (verwundet bleibt handlungsfaehig); gebuendelt hoechstens jeden 4. Schritt (P3-M6)
	UnitSubsystem->OnUnitConditionChanged.AddWeakLambda(this, [this](FMilUnitId, const FGameplayTag& Before, const FGameplayTag& After)
	{
		const bool bCouldAct = Before != MilSimTags::Condition_Incapacitated && Before != MilSimTags::Condition_Dead;
		const bool bCanAct = After != MilSimTags::Condition_Incapacitated && After != MilSimTags::Condition_Dead;
		if (bCouldAct != bCanAct)
		{
			bCasualtyDirty = true;
		}
	});

	for (const TSoftObjectPtr<UMilFormationDefinition>& Soft : GetDefault<UMilSimSettings>()->FormationDefinitions)
	{
		const UMilFormationDefinition* Definition = Soft.LoadSynchronous();
		if (!Definition || !Definition->FormationTag.IsValid())
		{
			UE_LOG(LogMilSimMovement, Warning, TEXT("Formationsdefinition %s fehlt oder hat keinen Tag."), *Soft.ToString());
			continue;
		}
		Definitions.Add(Definition->FormationTag, Definition);
		HotkeyFormations.Add(Definition);
	}
	UE_LOG(LogMilSimMovement, Log, TEXT("%d Formationen geladen."), Definitions.Num());
}

void UMilFormationSubsystem::Deinitialize()
{
	if (OrganizationSubsystem)
	{
		OrganizationSubsystem->OnHierarchyChanged.RemoveAll(this);
	}
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
	}
	OnUnitFormationSettled.Clear();
	Super::Deinitialize();
}

FGameplayTag UMilFormationSubsystem::GetEffectiveFormationTag(FMilOrgId Org) const
{
	if (const FMilOrgNode* Node = OrganizationSubsystem->GetModel().FindOrg(Org))
	{
		if (Node->Formation.IsValid())
		{
			return Node->Formation;
		}
		if (const UMilEchelonDefinition* Echelon = OrganizationSubsystem->FindEchelonDefinition(Node->Echelon))
		{
			if (Echelon->DefaultFormation.IsValid())
			{
				return Echelon->DefaultFormation;
			}
		}
	}
	return GetDefault<UMilSimSettings>()->DefaultFormation;
}

FMilFormationParams UMilFormationSubsystem::GetParamsForOrg(FMilOrgId Org) const
{
	const UMilFormationDefinition* Definition = FindDefinition(GetEffectiveFormationTag(Org));
	FMilFormationParams Params = Definition ? Definition->Params : FMilFormationParams();
	if (Definition && !SpreadRoots.IsEmpty())
	{
		// Oberster Verband im Gefecht -> groessere Abstaende
		const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
		FMilOrgId Root = Org;
		while (const FMilOrgNode* Node = Model.FindOrg(Root))
		{
			if (!Node->Parent.IsValid())
			{
				break;
			}
			Root = Node->Parent;
		}
		if (SpreadRoots.Contains(Root))
		{
			Params.Spacing *= Definition->ContactSpacingFactor;
			Params.DepthSpacing *= Definition->ContactSpacingFactor;
		}
	}
	return Params;
}

void UMilFormationSubsystem::UpdateContactSpread()
{
	// Nur einmal je Sekunde (jede Aenderung kostet eine vollstaendige Neuberechnung der Plaetze)
	const int64 Step = SimLODSubsystem->GetStepIndex();
	if (Step % SpreadCheckInterval != 0)
	{
		return;
	}
	TSet<FMilOrgId> NewSpread;
	for (const FMilOrgId Root : OrganizationSubsystem->GetModel().GetRootOrgs())
	{
		if (SimLODSubsystem->IsRootInContact(Root))
		{
			LastContactStep.Add(Root, Step);
		}
		const int64* Last = LastContactStep.Find(Root);
		if (Last && Step - *Last < SpreadHoldSteps && Step >= *Last)
		{
			NewSpread.Add(Root);
		}
	}
	if (NewSpread.Num() != SpreadRoots.Num() || !NewSpread.Includes(SpreadRoots))
	{
		SpreadRoots = MoveTemp(NewSpread);
		bCasualtyDirty = true; // Abstaende geaendert -> Plaetze neu berechnen (gebuendelt wie nach Ausfaellen)
	}
}

void UMilFormationSubsystem::UpdateStalls(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		const MilSim::Movement::FFollowEntry& Entry = FollowEntries[k];
		FMilUnitOrderState& Order = Store.GetOrderStatesMutable()[Entry.UnitIndex];
		// Oberster Anker der Kette (Pfadlaeufer) bewegt sich tatsaechlich - Zwischenanker koennen selbst festhaengen und
		// im Gedraenge hin und her rutschen, ohne voranzukommen
		const bool bAnchorMoving = Store.GetMovements()[ChainRootIndex[k]].Velocity.SizeSquared2D() > FMath::Square(20.f);
		// Plaetze, die nachweislich nicht wie geplant erreichbar sind (aufs Navmesh verschoben bzw. zurueckgezogen), gelten
		// nach StallSeconds als eingenommen; sonst (Gedraenge, das sich meist von selbst loest) erst nach StallSecondsCrowded
		const bool bSlotCorrected = !SlotCorrections[k].IsNearlyZero(1.f);
		if (bAnchorMoving || Order.State != MilSimTags::UnitState_Moving || (CurrentFrozen.IsValidIndex(Entry.UnitIndex) && CurrentFrozen[Entry.UnitIndex]))
		{
			StallTimers[k] = 0.f;
			StallBestDistance[k] = TNumericLimits<float>::Max();
			continue;
		}
		const float Distance = static_cast<float>(FVector::Dist2D(Store.GetTransforms()[Entry.UnitIndex].Location, ComputeSlotLocation(k) + SlotCorrections[k]));
		if (Distance < StallBestDistance[k] - 10.f)
		{
			StallBestDistance[k] = Distance;
			StallTimers[k] = 0.f;
			continue;
		}
		StallTimers[k] += StepSeconds;
		if (StallTimers[k] >= (bSlotCorrected ? StallSeconds : StallSecondsCrowded))
		{
			// Platz nicht erreichbar (Hindernis, Navmesh-Rand, Gedraenge): bestmoegliche Position gilt als eingenommen
			Order.State = MilSimTags::UnitState_Idle;
			Store.GetMovementsMutable()[Entry.UnitIndex].Velocity = FVector::ZeroVector;
			Store.GetPathsMutable()[Entry.UnitIndex].Reset();
			StallTimers[k] = 0.f;
			SettledScratch.Add(Entry.UnitIndex);
			UE_LOG(LogMilSimMovement, Verbose, TEXT("Folger %s: Platz nicht erreichbar, gilt als eingenommen (%.0f cm entfernt)"),
				*Store.GetIdentities()[Entry.UnitIndex].Id.ToString(), Distance);
		}
	}
}

const UMilFormationDefinition* UMilFormationSubsystem::FindDefinition(const FGameplayTag& FormationTag) const
{
	const TObjectPtr<const UMilFormationDefinition>* Found = Definitions.Find(FormationTag);
	return Found ? Found->Get() : nullptr;
}

const UMilFormationDefinition* UMilFormationSubsystem::GetHotkeyFormation(int32 Index) const
{
	return HotkeyFormations.IsValidIndex(Index) ? HotkeyFormations[Index].Get() : nullptr;
}

void UMilFormationSubsystem::SetDetached(TConstArrayView<FMilUnitId> Units, bool bDetached)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const FMilUnitId Unit : Units)
	{
		if (FMilUnitFormationSlot* Slot = Store.FindFormationSlotMutable(Unit))
		{
			if (Slot->bDetached != bDetached)
			{
				Slot->bDetached = bDetached;
				bDirty = true;
			}
		}
	}
}

void UMilFormationSubsystem::RebuildIfDirty()
{
	// Ausfaelle werden gebuendelt (hoechstens alle CasualtyRebuildInterval Schritte); Befehle/Hierarchie sofort
	if (bCasualtyDirty && !bDirty && ++CasualtyDeferSteps >= CasualtyRebuildInterval)
	{
		bDirty = true;
	}
	if (!bDirty)
	{
		return;
	}
	bDirty = false;
	bCasualtyDirty = false;
	CasualtyDeferSteps = 0;

	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<MilSim::Formation::FFollowAssignment> Assignments;
	MilSim::Formation::BuildFollowAssignments(OrganizationSubsystem->GetModel(),
		[this](FMilOrgId Org) { return GetParamsForOrg(Org); },
		[&Store](FMilUnitId Unit)
		{
			const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
			return Slot && !Slot->bDetached && Store.CanAct(Unit);
		},
		[&Store](FMilUnitId Unit, FVector2D& OutLocation, float& OutYaw)
		{
			const FMilUnitTransform* Transform = Store.FindTransform(Unit);
			if (!Transform)
			{
				return false;
			}
			OutLocation = FVector2D(Transform->Location);
			OutYaw = Transform->Yaw;
			return true;
		},
		Assignments);

	// Alle Plaetze zuruecksetzen (Abkopplung bleibt erhalten), dann neu setzen
	for (FMilUnitFormationSlot& Slot : Store.GetFormationSlotsMutable())
	{
		Slot.Anchor = FMilUnitId();
		Slot.Offset = FVector2D::ZeroVector;
	}
	// Laufende Formations-Umwege verwerfen (Zuordnung hat sich geaendert)
	for (FMilUnitPath& Path : Store.GetPathsMutable())
	{
		if (Path.bFormationRoute)
		{
			Path.Reset();
		}
	}
	FollowEntries.Reset(Assignments.Num());
	for (const MilSim::Formation::FFollowAssignment& Assignment : Assignments)
	{
		FMilUnitFormationSlot* Slot = Store.FindFormationSlotMutable(Assignment.Unit);
		Slot->Anchor = Assignment.Anchor;
		Slot->Offset = Assignment.Offset;
		if (Assignment.Anchor.IsValid())
		{
			FollowEntries.Add({ Store.IndexOf(Assignment.Unit), Store.IndexOf(Assignment.Anchor), Assignment.Offset });
		}
	}
	SlotCorrections.Init(FVector::ZeroVector, FollowEntries.Num());
	NeedsRoute.Init(0, FollowEntries.Num());
	StallTimers.Init(0.f, FollowEntries.Num());
	{
		// Oberster Anker je Kette: Anker-Kette ueber die Folge-Eintraege hinauf bis zu einer Einheit ohne Anker
		TMap<int32, int32> AnchorOfUnit;
		for (const MilSim::Movement::FFollowEntry& Entry : FollowEntries)
		{
			AnchorOfUnit.Add(Entry.UnitIndex, Entry.AnchorIndex);
		}
		ChainRootIndex.SetNumUninitialized(FollowEntries.Num());
		for (int32 k = 0; k < FollowEntries.Num(); ++k)
		{
			int32 Root = FollowEntries[k].AnchorIndex;
			for (int32 Guard = 0; Guard < 64; ++Guard)
			{
				const int32* Next = AnchorOfUnit.Find(Root);
				if (!Next)
				{
					break;
				}
				Root = *Next;
			}
			ChainRootIndex[k] = Root;
		}
	}
	StallBestDistance.Init(TNumericLimits<float>::Max(), FollowEntries.Num());
	LastValidated.SetNumUninitialized(FollowEntries.Num());
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		LastValidated[k] = Store.GetTransforms()[FollowEntries[k].UnitIndex].Location;
	}
	RouteCheckTimers.SetNumUninitialized(FollowEntries.Num());
	for (int32 k = 0; k < RouteCheckTimers.Num(); ++k)
	{
		RouteCheckTimers[k] = (k % 10) * (RouteCheckInterval / 10.f); // Pruefungen staffeln
	}
	++AssignmentRevision;
	UE_LOG(LogMilSimMovement, Verbose, TEXT("Formationen neu berechnet: %d Folger"), FollowEntries.Num());
}

void UMilFormationSubsystem::SimulateFollowStep(float StepSeconds, TConstArrayView<uint8> InFrozen)
{
	CurrentFrozen = InFrozen;
	UpdateContactSpread();
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	UpdateFollowerRouting(StepSeconds);

	// Gestaffelte Pruefung: Folger mit Medium/Low werden nicht jeden Schritt geprueft; die Abstandshaltung ueberlaesst
	// ihnen die Pruefung (Maske je Einheitenindex)
	DeferredValidationMask.Init(0, Store.Num());
	for (const MilSim::Movement::FFollowEntry& Entry : FollowEntries)
	{
		DeferredValidationMask[Entry.UnitIndex] = SimLODSubsystem->GetLevel(Entry.UnitIndex) != EMilSimLOD::High ? 1 : 0;
	}

	PositionsBeforeFollow.SetNumUninitialized(FollowEntries.Num());
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		PositionsBeforeFollow[k] = Store.GetTransforms()[FollowEntries[k].UnitIndex].Location;
	}

	SettledScratch.Reset();
	MilSim::Posture::ComputeSpeedFactors(Store.GetPostures(), Store.GetStats(), SpeedFactorScratch);
	for (int32 i = 0; i < SpeedFactorScratch.Num(); ++i)
	{
		SpeedFactorScratch[i] *= MilSim::Morale::SpeedMultiplier(Store.GetMorale()[i], Store.GetStats()[i].Morale); // Unterdrueckung (P4-M6)
	}
	// Starr mitgefuehrte Einheiten (aggregierte Verbaende) folgen nicht einzeln
	const TConstArrayView<uint8> Frozen = CurrentFrozen;
	bool bAnyFrozen = false;
	for (const MilSim::Movement::FFollowEntry& Entry : FollowEntries)
	{
		bAnyFrozen |= Frozen.IsValidIndex(Entry.UnitIndex) && Frozen[Entry.UnitIndex];
	}
	if (bAnyFrozen)
	{
		ActiveEntriesScratch.Reset();
		ActiveCorrectionsScratch.Reset();
		for (int32 k = 0; k < FollowEntries.Num(); ++k)
		{
			if (!(Frozen.IsValidIndex(FollowEntries[k].UnitIndex) && Frozen[FollowEntries[k].UnitIndex]))
			{
				ActiveEntriesScratch.Add(FollowEntries[k]);
				ActiveCorrectionsScratch.Add(SlotCorrections[k]);
			}
		}
	}
	MilSim::Movement::FollowStep(Store.GetTransformsMutable(), Store.GetMovementsMutable(), Store.GetOrderStatesMutable(),
		Store.GetPaths(), Store.GetStats(), bAnyFrozen ? ActiveEntriesScratch : FollowEntries, StepSeconds, MilSim::Movement::FFollowParams(), SettledScratch,
		SpeedFactorScratch, bAnyFrozen ? ActiveCorrectionsScratch : SlotCorrections);

	ValidateFollowerSteps();
	UpdateStalls(StepSeconds);

	if (!SettledScratch.IsEmpty())
	{
		TArray<FMilUnitId, TInlineAllocator<32>> Settled;
		for (const int32 Index : SettledScratch)
		{
			Settled.Add(Store.GetIdentities()[Index].Id);
		}
		for (const FMilUnitId Unit : Settled)
		{
			OnUnitFormationSettled.Broadcast(Unit);
		}
	}
}

void UMilFormationSubsystem::SnapOrgToFormation(FMilOrgId Org, const FTransform& Origin)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const MilSim::Formation::FOrgFormation Formation = MilSim::Formation::ComputeOrgFormation(OrganizationSubsystem->GetModel(), Org,
		[this](FMilOrgId InOrg) { return GetParamsForOrg(InOrg); },
		[&Store](FMilUnitId Unit) { return Store.CanAct(Unit); });
	if (!Formation.Anchor.IsValid())
	{
		return;
	}

	const float Yaw = Origin.Rotator().Yaw;
	const FVector AnchorLocation = Origin.GetLocation() - MilSim::Formation::RotateOffset(Formation.Center, Yaw);
	for (const TPair<FMilUnitId, FVector2D>& Pair : Formation.UnitOffsets)
	{
		if (FMilUnitTransform* Transform = Store.FindTransformMutable(Pair.Key))
		{
			Transform->Location = AnchorLocation + MilSim::Formation::RotateOffset(Pair.Value, Yaw);
			Transform->Yaw = Yaw;
			Store.FindOrderStateMutable(Pair.Key)->TargetLocation = Transform->Location;
		}
	}
	Store.CapturePreviousTransforms(); // kein Interpolieren vom alten Platz
	bDirty = true;
}

FVector UMilFormationSubsystem::ComputeSlotLocation(int32 EntryIndex) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const MilSim::Movement::FFollowEntry& Entry = FollowEntries[EntryIndex];
	const FMilUnitTransform& Anchor = Store.GetTransforms()[Entry.AnchorIndex];
	FVector Slot = Anchor.Location + MilSim::Formation::RotateOffset(Entry.Offset, Anchor.Yaw);
	Slot.Z = Anchor.Location.Z;
	return Slot;
}

void UMilFormationSubsystem::UpdateFollowerRouting(float StepSeconds)
{
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation)
	{
		return; // ohne Navigation: reine Formationsfolge
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	int32 RouteBudget = MaxRouteRequestsPerStep;
	int32 NumProjections = 0, NumRaycasts = 0;

	const TConstArrayView<uint8> Frozen = CurrentFrozen;
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		const int32 Unit = FollowEntries[k].UnitIndex;
		if (Frozen.IsValidIndex(Unit) && Frozen[Unit])
		{
			continue;
		}
		FMilUnitPath& Path = Store.GetPathsMutable()[Unit];
		const FVector Location = Store.GetTransforms()[Unit].Location;
		const FVector RawSlot = ComputeSlotLocation(k);

		// Gestaffelte Pruefung: Platz auf das Navmesh verschieben, Umweg noch noetig?
		RouteCheckTimers[k] -= StepSeconds;
		if (RouteCheckTimers[k] <= 0.f)
		{
			RouteCheckTimers[k] += RouteCheckInterval;
			FNavLocation Projected;
			if (ClearanceSubsystem->IsPointClear(RawSlot))
			{
				SlotCorrections[k] = FVector::ZeroVector; // Platz liegt frei auf dem Navmesh (P3-M6: keine Projektion noetig)
			}
			else if (++NumProjections, Navigation->ProjectPointToNavigation(RawSlot, Projected, NavProjectionExtent))
			{
				SlotCorrections[k] = FVector(Projected.Location.X - RawSlot.X, Projected.Location.Y - RawSlot.Y, 0.f);
			}
			else
			{
				// Platz ausserhalb des Navmesh (z. B. jenseits des Kartenrands): vom Anker aus bis kurz vor den Rand
				// zurueckziehen (P4-M3), sonst beim Anker bleiben
				const FVector AnchorLocation = Store.GetTransforms()[FollowEntries[k].AnchorIndex].Location;
				FVector Hit;
				FVector Target = AnchorLocation;
				if (UNavigationSystemV1::NavigationRaycast(GetWorld(), AnchorLocation, FVector(RawSlot.X, RawSlot.Y, AnchorLocation.Z), Hit))
				{
					const FVector Back = (AnchorLocation - Hit).GetSafeNormal2D();
					Target = FVector::Dist2D(Hit, AnchorLocation) > 100.f ? Hit + Back * 100.f : AnchorLocation;
				}
				SlotCorrections[k] = FVector(Target.X - RawSlot.X, Target.Y - RawSlot.Y, 0.f);
			}

			const FVector Slot = RawSlot + SlotCorrections[k];
			if (Path.bFormationRoute && Path.HasRemainingWaypoints())
			{
				FVector Hit;
				const bool bBlocked = !ClearanceSubsystem->IsSegmentClear(Location, Slot)
					&& (++NumRaycasts, UNavigationSystemV1::NavigationRaycast(GetWorld(), Location, Slot, Hit));
				if (!bBlocked)
				{
					Path.Reset(); // direkter Weg wieder frei -> Formationsfolge
				}
				else if (FVector::Dist2D(Path.Waypoints.Last(), Slot) > 400.f)
				{
					NeedsRoute[k] = 1; // Platz hat sich deutlich verschoben -> neuer Umweg
				}
			}
		}

		// Umweg anfordern (Budget je Schritt)
		if (NeedsRoute[k] && RouteBudget > 0)
		{
			--RouteBudget;
			NeedsRoute[k] = 0;
			const FVector Slot = RawSlot + SlotCorrections[k];
			// Kurzer Umweg: Suche begrenzt (unerreichbare Plaetze durchsuchen sonst das ganze Navmesh)
			const double CostLimit = FMath::Max(6000.0, 4.0 * FVector::Dist(Location, Slot));
			if (MilSim::Navigation::FindPath(GetWorld(), Location, Slot, RoutePointsScratch, CostLimit))
			{
				Path.Reset();
				Path.Waypoints = RoutePointsScratch;
				Path.bFormationRoute = true;
				FMilUnitMovement& Movement = Store.GetMovementsMutable()[Unit];
				Movement.DesiredSpeed = Store.GetStats()[Unit].FastMoveSpeed;
				Store.GetOrderStatesMutable()[Unit].State = MilSimTags::UnitState_Moving;
			}
		}
	}

	FMilSimProfiler* Profiler = MilSim::Profiling::Get(GetWorld());
	MILSIM_PROFILE_COUNT(Profiler, NavProjections, NumProjections);
	MILSIM_PROFILE_COUNT(Profiler, NavRaycasts, NumRaycasts);
	MILSIM_PROFILE_COUNT(Profiler, PathQueries, MaxRouteRequestsPerStep - RouteBudget);
}

void UMilFormationSubsystem::ResetValidatedPositions(TConstArrayView<int32> UnitIndices)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		if (UnitIndices.Contains(FollowEntries[k].UnitIndex) && LastValidated.IsValidIndex(k))
		{
			LastValidated[k] = Store.GetTransforms()[FollowEntries[k].UnitIndex].Location;
		}
	}
}

void UMilFormationSubsystem::ValidateFollowerSteps()
{
	if (!FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	int32 NumRaycasts = 0;
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		const int32 Unit = FollowEntries[k].UnitIndex;
		// Simulations-LOD: High prueft jeden Schritt (ab Position vor dem Folgeschritt), Medium/Low nur wenn faellig -
		// dann die gesamte Strecke seit der letzten bestaetigten Position (inkl. Verschiebungen der Abstandshaltung)
		const bool bEveryStep = SimLODSubsystem->GetLevel(Unit) == EMilSimLOD::High;
		if (CurrentFrozen.IsValidIndex(Unit) && CurrentFrozen[Unit])
		{
			continue;
		}
		if (!bEveryStep && !SimLODSubsystem->IsDue(Unit))
		{
			continue;
		}
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[Unit];
		const FVector Before = bEveryStep ? PositionsBeforeFollow[k] : LastValidated[k];
		if (FVector::DistSquared2D(Before, Transform.Location) >= 1.f && !ClearanceSubsystem->IsSegmentClear(Before, Transform.Location))
		{
			// Schritt ins Hindernis (Navmesh-Strahl blockiert): zuruecksetzen, Umweg anfordern
			FVector Hit;
			++NumRaycasts;
			if (UNavigationSystemV1::NavigationRaycast(GetWorld(), Before, Transform.Location, Hit))
			{
				Transform.Location = Before;
				Store.GetMovementsMutable()[Unit].Velocity = FVector::ZeroVector;
				NeedsRoute[k] = 1;
			}
		}
		LastValidated[k] = Transform.Location;
	}
	MILSIM_PROFILE_COUNT(MilSim::Profiling::Get(GetWorld()), NavRaycasts, NumRaycasts);
}

FString UMilFormationSubsystem::DescribeFollower(FMilUnitId Unit) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 UnitIndex = Store.IndexOf(Unit);
	for (int32 k = 0; k < FollowEntries.Num(); ++k)
	{
		if (FollowEntries[k].UnitIndex == UnitIndex)
		{
			return FString::Printf(TEXT("Eintrag %d: Ankerindex %d (Einheit %s), Versatz %s, Korrektur %s, Umweg angefordert %d, Pruefung in %.2f s"),
				k, FollowEntries[k].AnchorIndex, Store.GetIdentities().IsValidIndex(FollowEntries[k].AnchorIndex) ? *Store.GetIdentities()[FollowEntries[k].AnchorIndex].Id.ToString() : TEXT("-"),
				*FollowEntries[k].Offset.ToString(), SlotCorrections.IsValidIndex(k) ? *SlotCorrections[k].ToCompactString() : TEXT("-"),
				NeedsRoute.IsValidIndex(k) ? NeedsRoute[k] : -1, RouteCheckTimers.IsValidIndex(k) ? RouteCheckTimers[k] : -1.f);
		}
	}
	return TEXT("kein Folge-Eintrag");
}
