#include "MilSelectionComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilGameplayTags.h"
#include "MilSimSettings.h"
#include "MilBallistics.h"
#include "MilWeaponCycle.h"
#include "MilUnitSubsystem.h"
#include "MilPosture.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMath.h"
#include "MilVehicleSubsystem.h"
#include "MilCrewSubsystem.h"

UMilSelectionComponent::UMilSelectionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UMilSelectionComponent::BeginPlay()
{
	Super::BeginPlay();
	PlayerFaction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
	UnitSubsystem = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.AddUObject(this, &UMilSelectionComponent::HandleUnitRemoved);
		UnitSubsystem->OnUnitConditionChanged.AddUObject(this, &UMilSelectionComponent::HandleUnitConditionChanged);
	}
	VehicleSubsystem = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	if (VehicleSubsystem)
	{
		VehicleSubsystem->OnVehicleRemoved.AddUObject(this, &UMilSelectionComponent::HandleVehicleRemoved);
	}
}

void UMilSelectionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
		UnitSubsystem->OnUnitConditionChanged.RemoveAll(this);
	}
	if (VehicleSubsystem)
	{
		VehicleSubsystem->OnVehicleRemoved.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UMilSelectionComponent::SelectAtScreenPosition(const FVector2D& ScreenPosition, EMilSelectionMode Mode)
{
	float UnitDistance = TNumericLimits<float>::Max();
	float VehicleDistance = TNumericLimits<float>::Max();
	FMilUnitId Hit = TraceUnitAt(ScreenPosition, &UnitDistance);
	// Spieltest 2026-11-27: Kampfunfaehige und Tote sind nicht auswaehlbar
	if (Hit.IsValid() && UnitSubsystem && !UnitSubsystem->GetStore().CanAct(Hit))
	{
		Hit = FMilUnitId();
		UnitDistance = TNumericLimits<float>::Max();
	}
	const FMilVehicleId VehicleHit = TraceVehicleAt(ScreenPosition, &VehicleDistance);
	if (VehicleHit.IsValid() && (!Hit.IsValid() || VehicleDistance < UnitDistance))
	{
		// Fahrzeug liegt vorn (P5-M2)
		bool bChanged = ApplyVehicles(MakeArrayView(&VehicleHit, 1), Mode);
		if (Mode == EMilSelectionMode::Replace)
		{
			bChanged |= Selection.Clear();
		}
		NotifyIfChanged(bChanged);
		return;
	}
	if (!Hit.IsValid())
	{
		TArray<FMilScreenCandidate> Candidates;
		GatherScreenCandidates(Candidates, false, true);
		Hit = MilSim::Selection::FindNearest(Candidates, ScreenPosition, ClickTolerancePixels);
	}

	if (Hit.IsValid())
	{
		SetSelection(MakeArrayView(&Hit, 1), Mode);
	}
	else if (Mode == EMilSelectionMode::Replace)
	{
		ClearSelection(); // Klick ins Leere hebt die Auswahl auf
	}
}

void UMilSelectionComponent::SelectInScreenRect(const FVector2D& Start, const FVector2D& End, EMilSelectionMode Mode)
{
	TArray<FMilScreenCandidate> Candidates;
	GatherScreenCandidates(Candidates, true, true);	// Ausgefallene nicht mitnehmen (S4-6)
	TArray<FMilUnitId> Hits;
	const FBox2D Rect = MilSim::Selection::MakeRect(Start, End);
	MilSim::Selection::CollectInRect(Candidates, Rect, Hits);
	// Eigene Fahrzeuge, deren Mitte im Rahmen liegt
	TArray<FMilVehicleId> VehicleHits;
	const APlayerController* PC = GetPlayerController();
	if (VehicleSubsystem && PC)
	{
		const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
		for (int32 i = 0; i < Store.Num(); ++i)
		{
			if (Store.GetIdentities()[i].Faction != PlayerFaction)
			{
				continue;
			}
			FVector2D Screen;
			const FVector Center = Store.GetTransforms()[i].Location + FVector(0.f, 0.f, Store.GetDefinitions()[i]->Dimensions.Z * 0.5f);
			if (PC->ProjectWorldLocationToScreen(Center, Screen, true) && Rect.IsInside(Screen))
			{
				VehicleHits.Add(Store.GetIdentities()[i].Id);
			}
		}
	}
	bool bChanged = Selection.Apply(Hits, Mode);
	bChanged |= ApplyVehicles(VehicleHits, Mode);
	NotifyIfChanged(bChanged);
}

void UMilSelectionComponent::SetSelection(TConstArrayView<FMilUnitId> Units, EMilSelectionMode Mode)
{
	bool bChanged = Selection.Apply(Units, Mode);
	if (Mode == EMilSelectionMode::Replace && !SelectedVehicles.IsEmpty())
	{
		SelectedVehicles.Reset();
		bChanged = true;
	}
	NotifyIfChanged(bChanged);
}

void UMilSelectionComponent::SelectVehicles(TConstArrayView<FMilVehicleId> Vehicles, EMilSelectionMode Mode)
{
	bool bChanged = ApplyVehicles(Vehicles, Mode);
	if (Mode == EMilSelectionMode::Replace)
	{
		bChanged |= Selection.Clear();
	}
	NotifyIfChanged(bChanged);
}

bool UMilSelectionComponent::ApplyVehicles(TConstArrayView<FMilVehicleId> Vehicles, EMilSelectionMode Mode)
{
	const TArray<FMilVehicleId> Before = SelectedVehicles;
	switch (Mode)
	{
	case EMilSelectionMode::Replace:
		SelectedVehicles.Reset();
		[[fallthrough]];
	case EMilSelectionMode::Add:
		for (const FMilVehicleId Vehicle : Vehicles)
		{
			if (Vehicle.IsValid())
			{
				SelectedVehicles.AddUnique(Vehicle);
			}
		}
		break;
	case EMilSelectionMode::Remove:
		for (const FMilVehicleId Vehicle : Vehicles)
		{
			SelectedVehicles.Remove(Vehicle);
		}
		break;
	}
	return Before != SelectedVehicles;
}

void UMilSelectionComponent::CollectVehiclesOfCoveredOrgs(TArray<FMilVehicleId>& OutVehicles) const
{
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	if (!Orgs || Selection.IsEmpty())
	{
		return;
	}
	TArray<FMilOrgId> Covered;
	Orgs->GetModel().FindOrgsFullyCovered(Selection.GetUnits(), Covered);
	for (const FMilOrgId Org : Covered)
	{
		if (const FMilOrgNode* Node = Orgs->GetModel().FindOrg(Org))
		{
			for (const FMilVehicleId Vehicle : Node->Vehicles)
			{
				OutVehicles.AddUnique(Vehicle);
			}
		}
	}
}

void UMilSelectionComponent::SelectComparableVehicles(FMilVehicleId Vehicle, EMilSelectionMode Mode)
{
	const APlayerController* PC = GetPlayerController();
	if (!VehicleSubsystem || !PC)
	{
		return;
	}
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Reference = Store.FindDefinition(Vehicle);
	const FMilVehicleIdentity* Identity = Store.FindIdentity(Vehicle);
	if (!Reference || !Identity)
	{
		return;
	}
	TArray<FMilVehicleId> Comparable;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		FVector2D Screen;
		if (Store.GetDefinitions()[i] == Reference && Store.GetIdentities()[i].Faction == Identity->Faction && !Store.GetStates()[i].bDestroyed
			&& PC->ProjectWorldLocationToScreen(Store.GetTransforms()[i].Location, Screen, true))
		{
			Comparable.Add(Store.GetIdentities()[i].Id);
		}
	}
	SelectVehicles(Comparable, Mode);
}

FMilVehicleId UMilSelectionComponent::TraceVehicleAt(const FVector2D& ScreenPosition, float* OutDistance) const
{
	const APlayerController* PC = GetPlayerController();
	FVector Origin, Direction;
	if (!PC || !VehicleSubsystem || !PC->DeprojectScreenPositionToWorld(ScreenPosition.X, ScreenPosition.Y, Origin, Direction))
	{
		return FMilVehicleId();
	}
	constexpr float MaxDistance = 2000000.f;
	float Limit = MaxDistance;
	FHitResult WorldHit;
	if (GetWorld()->LineTraceSingleByObjectType(WorldHit, Origin, Origin + Direction * MaxDistance, FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		Limit = WorldHit.Distance + 1.f;
	}
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	FMilVehicleId Best;
	float BestDistance = Limit;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const float Distance = MilSim::VehicleMath::IntersectRay(Origin, Direction, BestDistance, Store.GetTransforms()[i].Location,
			Store.GetTransforms()[i].Yaw, Store.GetDefinitions()[i]->Dimensions);
		if (Distance >= 0.f && Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Store.GetIdentities()[i].Id;
		}
	}
	if (OutDistance && Best.IsValid())
	{
		*OutDistance = BestDistance;
	}
	return Best;
}

void UMilSelectionComponent::SelectOrganization(FMilOrgId Org, EMilSelectionMode Mode)
{
	if (const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		TArray<FMilUnitId> Units;
		Orgs->GetModel().CollectUnitsRecursive(Org, Units);
		// Ausgefallene gehoeren nicht in die Auswahl (S4-6): Sie nehmen keinen Befehl an, verfaelschen aber
		// jede Zaehlung in Panel und Befehlsleiste.
		if (const UMilUnitSubsystem* UnitSys = GetWorld()->GetSubsystem<UMilUnitSubsystem>())
		{
			const FMilUnitStore& Store = UnitSys->GetStore();
			Units.RemoveAll([&Store](FMilUnitId Unit) { return !Store.CanAct(Unit); });
		}
		TArray<FMilVehicleId> Vehicles;
		Orgs->GetModel().CollectVehiclesRecursive(Org, Vehicles);
		bool bChanged = Selection.Apply(Units, Mode);
		bChanged |= ApplyVehicles(Vehicles, Mode);
		NotifyIfChanged(bChanged);
	}
}

void UMilSelectionComponent::SelectParentLevel()
{
	if (const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		TArray<FMilUnitId> Units;
		MilSim::Selection::ExpandToParentLevel(Orgs->GetModel(), Selection.GetUnits(), Units);
		SetSelection(Units, EMilSelectionMode::Replace);
		TArray<FMilVehicleId> Vehicles;
		CollectVehiclesOfCoveredOrgs(Vehicles);
		NotifyIfChanged(ApplyVehicles(Vehicles, EMilSelectionMode::Replace));
	}
}

void UMilSelectionComponent::SelectChildLevel()
{
	if (const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		TArray<FMilUnitId> Units;
		MilSim::Selection::NarrowToChildLevel(Orgs->GetModel(), Selection.GetUnits(), Units);
		SetSelection(Units, EMilSelectionMode::Replace);
		TArray<FMilVehicleId> Vehicles;
		CollectVehiclesOfCoveredOrgs(Vehicles);
		NotifyIfChanged(ApplyVehicles(Vehicles, EMilSelectionMode::Replace));
	}
}

void UMilSelectionComponent::SelectComparable(FMilUnitId Unit, EMilSelectionMode Mode)
{
	const UMilUnitSubsystem* UnitSys = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const FMilUnitIdentity* Reference = UnitSys ? UnitSys->GetStore().FindIdentity(Unit) : nullptr;
	if (!Reference)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSys->GetStore();
	const FPrimaryAssetId Definition = Reference->DefinitionId;
	const FGameplayTag Faction = Reference->Faction;
	TArray<FMilScreenCandidate> Candidates;
	GatherScreenCandidates(Candidates, false);
	TArray<FMilUnitId> Units;
	MilSim::Selection::CollectComparable(Candidates, [&Store, &Definition, &Faction](FMilUnitId Id)
	{
		const FMilUnitIdentity* Identity = Store.FindIdentity(Id);
		return Identity && Identity->DefinitionId == Definition && Identity->Faction == Faction && Store.CanAct(Id);
	}, Units);
	SetSelection(Units, Mode);
}

void UMilSelectionComponent::ClearSelection()
{
	bool bChanged = Selection.Clear();
	if (!SelectedVehicles.IsEmpty())
	{
		SelectedVehicles.Reset();
		bChanged = true;
	}
	NotifyIfChanged(bChanged);
}

void UMilSelectionComponent::GatherScreenCandidates(TArray<FMilScreenCandidate>& OutCandidates, bool bOwnFactionOnly, bool bActingOnly) const
{
	const APlayerController* PC = GetPlayerController();
	if (!PC || !UnitSubsystem)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
	const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
	OutCandidates.Reserve(Identities.Num());

	const UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>();
	for (int32 Index = 0; Index < Identities.Num(); ++Index)
	{
		if ((bOwnFactionOnly && Identities[Index].Faction != PlayerFaction) || (Crew && Crew->IsHiddenInVehicle(Index))
			|| (bActingOnly && !MilSim::Health::CanAct(Store.GetHealth()[Index])))
		{
			continue;
		}
		FMilScreenCandidate& Candidate = OutCandidates.AddDefaulted_GetRef();
		Candidate.Id = Identities[Index].Id;
		const float Height = MilSim::Posture::FindModifiers(Store.GetStats()[Index], Store.GetPostures()[Index].Current).Height;
		const FVector WorldPosition = Transforms[Index].Location + FVector(0.f, 0.f, FMath::Min(ProjectionHeightOffset, Height * 0.5f));
		Candidate.bOnScreen = PC->ProjectWorldLocationToScreen(WorldPosition, Candidate.ScreenPosition, true);
	}
}

FMilUnitId UMilSelectionComponent::TraceUnitAt(const FVector2D& ScreenPosition, float* OutDistance) const
{
	const APlayerController* PC = GetPlayerController();
	const UMilUnitSubsystem* Units = GetWorld() ? GetWorld()->GetSubsystem<UMilUnitSubsystem>() : nullptr;
	FVector Origin, Direction;
	if (!PC || !Units || !PC->DeprojectScreenPositionToWorld(ScreenPosition.X, ScreenPosition.Y, Origin, Direction))
	{
		return FMilUnitId();
	}

	// Verdeckung durch statische Geometrie (Boden, Gebaeude)
	constexpr float MaxDistance = 2000000.f;
	float Limit = MaxDistance;
	FHitResult WorldHit;
	if (GetWorld()->LineTraceSingleByObjectType(WorldHit, Origin, Origin + Direction * MaxDistance, FCollisionObjectQueryParams(ECC_WorldStatic)))
	{
		Limit = WorldHit.Distance + 1.f;
	}

	// Koerperzylinder wie in der Darstellung: Hoehe nach Haltung, ausgefallene Einheiten liegen
	const FMilUnitStore& Store = Units->GetStore();
	const int32 Num = Store.Num();
	TArray<int32> Candidates;
	TArray<FVector> Bases;
	TArray<float> Radii, Heights;
	Candidates.Reserve(Num);
	Bases.Reserve(Num);
	Radii.Reserve(Num);
	Heights.Reserve(Num);
	const UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>();
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitStats& Stats = Store.GetStats()[i];
		if (!Crew || !Crew->IsHiddenInVehicle(i))
		{
			Candidates.Add(i); // Arrays bleiben je Index ausgerichtet
		}
		Bases.Add(Store.GetTransforms()[i].Location);
		Radii.Add(Stats.Radius);
		Heights.Add(MilSim::Health::CanAct(Store.GetHealth()[i])
			? MilSim::Posture::FindModifiers(Stats, Store.GetPostures()[i].Current).Height
			: Stats.Radius * 2.f);
	}
	const MilSim::Ballistics::FUnitHit Hit = MilSim::Ballistics::FindFirstUnitHit(Origin, Direction, Limit, Candidates, Bases, Radii, Heights, INDEX_NONE);
	if (OutDistance && Hit.IsValid())
	{
		*OutDistance = Hit.Distance;
	}
	return Hit.IsValid() ? Store.GetIdentities()[Hit.Index].Id : FMilUnitId();
}

void UMilSelectionComponent::AssignControlGroup(int32 Index)
{
	VehicleControlGroups.Add(Index, SelectedVehicles);
	if (ControlGroups.Assign(Index, Selection.GetUnits()))
	{
		UE_LOG(LogMilSimSelection, Log, TEXT("Kontrollgruppe %d: %d Einheiten gespeichert"), Index, Selection.Num());
	}
}

void UMilSelectionComponent::AddSelectionToControlGroup(int32 Index)
{
	TArray<FMilVehicleId>& GroupVehicles = VehicleControlGroups.FindOrAdd(Index);
	for (const FMilVehicleId Vehicle : SelectedVehicles)
	{
		GroupVehicles.AddUnique(Vehicle);
	}
	if (ControlGroups.AddTo(Index, Selection.GetUnits()))
	{
		UE_LOG(LogMilSimSelection, Log, TEXT("Kontrollgruppe %d: jetzt %d Einheiten"), Index, ControlGroups.Get(Index).Num());
	}
}

bool UMilSelectionComponent::RecallControlGroup(int32 Index, EMilSelectionMode Mode)
{
	const TArray<FMilUnitId>& Units = ControlGroups.Get(Index);
	const TArray<FMilVehicleId>* GroupVehicles = VehicleControlGroups.Find(Index);
	if (Units.IsEmpty() && (!GroupVehicles || GroupVehicles->IsEmpty()))
	{
		return false;
	}
	bool bChanged = Selection.Apply(Units, Mode);
	bChanged |= ApplyVehicles(GroupVehicles ? TConstArrayView<FMilVehicleId>(*GroupVehicles) : TConstArrayView<FMilVehicleId>(), Mode);
	NotifyIfChanged(bChanged);
	return true;
}

bool UMilSelectionComponent::GetSelectionCentroid(FVector& OutCentroid) const
{
	FVector Sum = FVector::ZeroVector;
	int32 Count = 0;
	FVector UnitCentroid;
	if (UnitSubsystem && UnitSubsystem->GetStore().ComputeCentroid(Selection.GetUnits(), UnitCentroid))
	{
		Sum += UnitCentroid * Selection.Num();
		Count += Selection.Num();
	}
	if (VehicleSubsystem)
	{
		for (const FMilVehicleId Vehicle : SelectedVehicles)
		{
			if (const FMilVehicleTransform* Transform = VehicleSubsystem->GetStore().FindTransform(Vehicle))
			{
				Sum += Transform->Location;
				++Count;
			}
		}
	}
	if (Count == 0)
	{
		return false;
	}
	OutCentroid = Sum / Count;
	return true;
}

void UMilSelectionComponent::HandleVehicleRemoved(FMilVehicleId Vehicle)
{
	for (TPair<int32, TArray<FMilVehicleId>>& Pair : VehicleControlGroups)
	{
		Pair.Value.Remove(Vehicle);
	}
	NotifyIfChanged(SelectedVehicles.Remove(Vehicle) > 0);
}

void UMilSelectionComponent::HandleUnitRemoved(FMilUnitId Unit)
{
	ControlGroups.RemoveUnit(Unit);
	NotifyIfChanged(Selection.Remove(Unit));
}

void UMilSelectionComponent::HandleUnitConditionChanged(FMilUnitId Unit, const FGameplayTag& Before, const FGameplayTag& After)
{
	if (After == MilSimTags::Condition_Incapacitated || After == MilSimTags::Condition_Dead)
	{
		ControlGroups.RemoveUnit(Unit);
		NotifyIfChanged(Selection.Remove(Unit));
	}
}

void UMilSelectionComponent::NotifyIfChanged(bool bChanged)
{
	if (bChanged)
	{
		UE_LOG(LogMilSimSelection, Verbose, TEXT("Auswahl: %d Einheiten"), Selection.Num());
		OnSelectionChanged.Broadcast();
	}
}

APlayerController* UMilSelectionComponent::GetPlayerController() const
{
	return Cast<APlayerController>(GetOwner());
}
