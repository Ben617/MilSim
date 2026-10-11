#include "MilSelectionComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitRepresentationActor.h"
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
	FHitResult Hit;
	if (PC && PC->GetHitResultAtScreenPosition(ScreenPosition, ECC_Visibility, false, Hit))
	{
		if (const AMilUnitRepresentationActor* Representation = Cast<AMilUnitRepresentationActor>(Hit.GetActor()))
		{
			return Representation->GetUnitId();
		}
	}
	return FMilUnitId();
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
