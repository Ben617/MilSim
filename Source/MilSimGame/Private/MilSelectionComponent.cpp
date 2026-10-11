#include "MilSelectionComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilBallistics.h"
#include "MilWeaponCycle.h"
#include "MilUnitSubsystem.h"
#include "MilPosture.h"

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
	}
}

void UMilSelectionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UMilSelectionComponent::SelectAtScreenPosition(const FVector2D& ScreenPosition, EMilSelectionMode Mode)
{
	FMilUnitId Hit = TraceUnitAt(ScreenPosition);
	if (!Hit.IsValid())
	{
		TArray<FMilScreenCandidate> Candidates;
		GatherScreenCandidates(Candidates, false);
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
	GatherScreenCandidates(Candidates, true);
	TArray<FMilUnitId> Hits;
	MilSim::Selection::CollectInRect(Candidates, MilSim::Selection::MakeRect(Start, End), Hits);
	SetSelection(Hits, Mode);
}

void UMilSelectionComponent::SetSelection(TConstArrayView<FMilUnitId> Units, EMilSelectionMode Mode)
{
	NotifyIfChanged(Selection.Apply(Units, Mode));
}

void UMilSelectionComponent::SelectOrganization(FMilOrgId Org, EMilSelectionMode Mode)
{
	if (const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		TArray<FMilUnitId> Units;
		Orgs->GetModel().CollectUnitsRecursive(Org, Units);
		SetSelection(Units, Mode);
	}
}

void UMilSelectionComponent::SelectParentLevel()
{
	if (const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		TArray<FMilUnitId> Units;
		MilSim::Selection::ExpandToParentLevel(Orgs->GetModel(), Selection.GetUnits(), Units);
		SetSelection(Units, EMilSelectionMode::Replace);
	}
}

void UMilSelectionComponent::SelectChildLevel()
{
	if (const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		TArray<FMilUnitId> Units;
		MilSim::Selection::NarrowToChildLevel(Orgs->GetModel(), Selection.GetUnits(), Units);
		SetSelection(Units, EMilSelectionMode::Replace);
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
	NotifyIfChanged(Selection.Clear());
}

void UMilSelectionComponent::GatherScreenCandidates(TArray<FMilScreenCandidate>& OutCandidates, bool bOwnFactionOnly) const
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

	for (int32 Index = 0; Index < Identities.Num(); ++Index)
	{
		if (bOwnFactionOnly && Identities[Index].Faction != PlayerFaction)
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

FMilUnitId UMilSelectionComponent::TraceUnitAt(const FVector2D& ScreenPosition) const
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
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitStats& Stats = Store.GetStats()[i];
		Candidates.Add(i);
		Bases.Add(Store.GetTransforms()[i].Location);
		Radii.Add(Stats.Radius);
		Heights.Add(MilSim::Health::CanAct(Store.GetHealth()[i])
			? MilSim::Posture::FindModifiers(Stats, Store.GetPostures()[i].Current).Height
			: Stats.Radius * 2.f);
	}
	const MilSim::Ballistics::FUnitHit Hit = MilSim::Ballistics::FindFirstUnitHit(Origin, Direction, Limit, Candidates, Bases, Radii, Heights, INDEX_NONE);
	return Hit.IsValid() ? Store.GetIdentities()[Hit.Index].Id : FMilUnitId();
}

void UMilSelectionComponent::AssignControlGroup(int32 Index)
{
	if (ControlGroups.Assign(Index, Selection.GetUnits()))
	{
		UE_LOG(LogMilSimSelection, Log, TEXT("Kontrollgruppe %d: %d Einheiten gespeichert"), Index, Selection.Num());
	}
}

void UMilSelectionComponent::AddSelectionToControlGroup(int32 Index)
{
	if (ControlGroups.AddTo(Index, Selection.GetUnits()))
	{
		UE_LOG(LogMilSimSelection, Log, TEXT("Kontrollgruppe %d: jetzt %d Einheiten"), Index, ControlGroups.Get(Index).Num());
	}
}

bool UMilSelectionComponent::RecallControlGroup(int32 Index, EMilSelectionMode Mode)
{
	const TArray<FMilUnitId>& Units = ControlGroups.Get(Index);
	if (Units.IsEmpty())
	{
		return false;
	}
	SetSelection(Units, Mode);
	return true;
}

bool UMilSelectionComponent::GetSelectionCentroid(FVector& OutCentroid) const
{
	return UnitSubsystem && UnitSubsystem->GetStore().ComputeCentroid(Selection.GetUnits(), OutCentroid);
}

void UMilSelectionComponent::HandleUnitRemoved(FMilUnitId Unit)
{
	ControlGroups.RemoveUnit(Unit);
	NotifyIfChanged(Selection.Remove(Unit));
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
