#include "MilFormationSubsystem.h"
#include "Engine/World.h"
#include "MilEchelonDefinition.h"
#include "MilFormationDefinition.h"
#include "MilPosture.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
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
	OrganizationSubsystem->OnHierarchyChanged.AddUObject(this, &UMilFormationSubsystem::MarkDirty);
	UnitSubsystem->OnUnitRemoved.AddWeakLambda(this, [this](FMilUnitId) { MarkDirty(); });
	UnitSubsystem->OnUnitConditionChanged.AddWeakLambda(this, [this](FMilUnitId, const FGameplayTag&, const FGameplayTag&) { MarkDirty(); });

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
	return Definition ? Definition->Params : FMilFormationParams();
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
	if (!bDirty)
	{
		return;
	}
	bDirty = false;

	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<MilSim::Formation::FFollowAssignment> Assignments;
	MilSim::Formation::BuildFollowAssignments(OrganizationSubsystem->GetModel(),
		[this](FMilOrgId Org) { return GetParamsForOrg(Org); },
		[&Store](FMilUnitId Unit)
		{
			const FMilUnitFormationSlot* Slot = Store.FindFormationSlot(Unit);
			return Slot && !Slot->bDetached && Store.CanAct(Unit);
		},
		Assignments);

	// Alle Plaetze zuruecksetzen (Abkopplung bleibt erhalten), dann neu setzen
	for (FMilUnitFormationSlot& Slot : Store.GetFormationSlotsMutable())
	{
		Slot.Anchor = FMilUnitId();
		Slot.Offset = FVector2D::ZeroVector;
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
	UE_LOG(LogMilSimMovement, Verbose, TEXT("Formationen neu berechnet: %d Folger"), FollowEntries.Num());
}

void UMilFormationSubsystem::SimulateFollowStep(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	SettledScratch.Reset();
	MilSim::Posture::ComputeSpeedFactors(Store.GetPostures(), Store.GetStats(), SpeedFactorScratch);
	MilSim::Movement::FollowStep(Store.GetTransformsMutable(), Store.GetMovementsMutable(), Store.GetOrderStatesMutable(),
		Store.GetPaths(), Store.GetStats(), FollowEntries, StepSeconds, MilSim::Movement::FFollowParams(), SettledScratch, SpeedFactorScratch);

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
