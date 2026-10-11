#include "MilRepresentationSubsystem.h"
#include "Engine/World.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitRepresentationActor.h"
#include "MilUnitSubsystem.h"
#include "MilPosture.h"
#include "MilGameplayTags.h"

bool UMilRepresentationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilRepresentationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	UnitSubsystem->OnUnitCreated.AddUObject(this, &UMilRepresentationSubsystem::HandleUnitCreated);
	UnitSubsystem->OnUnitRemoved.AddUObject(this, &UMilRepresentationSubsystem::HandleUnitRemoved);
	UnitSubsystem->OnUnitConditionChanged.AddUObject(this, &UMilRepresentationSubsystem::HandleUnitConditionChanged);

	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	RepresentationClass = Settings->UnitRepresentationClass.LoadSynchronous();
	if (!RepresentationClass)
	{
		RepresentationClass = AMilUnitRepresentationActor::StaticClass();
	}
	UE_LOG(LogMilSim, Log, TEXT("Darstellung: %s, %d Fraktionsfarben konfiguriert."), *RepresentationClass->GetName(), Settings->FactionColors.Num());
}

void UMilRepresentationSubsystem::Deinitialize()
{
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitCreated.RemoveAll(this);
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
		UnitSubsystem->OnUnitConditionChanged.RemoveAll(this);
	}
	Representations.Reset();
	Super::Deinitialize();
}

void UMilRepresentationSubsystem::UpdateRepresentations(float Alpha)
{
	if (!UnitSubsystem)
	{
		return;
	}

	// Gebuendelte Uebertragung Simulation -> Darstellung, interpoliert
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
	const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
	const TConstArrayView<FMilUnitTransform> Previous = Store.GetPreviousTransforms();
	const float T = FMath::Clamp(Alpha, 0.f, 1.f);
	for (int32 Index = 0; Index < Identities.Num(); ++Index)
	{
		const TWeakObjectPtr<AMilUnitRepresentationActor>* Found = Representations.Find(Identities[Index].Id);
		AMilUnitRepresentationActor* Actor = Found ? Found->Get() : nullptr;
		if (!Actor)
		{
			continue;
		}
		const FVector NewLocation = FMath::Lerp(Previous[Index].Location, Transforms[Index].Location, T);
		const FRotator NewRotation(0.f, Previous[Index].Yaw + FMath::FindDeltaAngleDegrees(Previous[Index].Yaw, Transforms[Index].Yaw) * T, 0.f);
		if (!Actor->GetActorLocation().Equals(NewLocation, 0.1f) || !Actor->GetActorRotation().Equals(NewRotation, 0.1f))
		{
			Actor->SetActorLocationAndRotation(NewLocation, NewRotation);
		}
		// Haltung nur bei Aenderung uebertragen
		const FGameplayTag& Posture = Store.GetPostures()[Index].Current;
		if (Actor->GetShownPosture() != Posture)
		{
			const FMilPostureModifiers Modifiers = MilSim::Posture::FindModifiers(Store.GetStats()[Index], Posture);
			Actor->SetPosture(Posture, Modifiers.Height, Posture == MilSimTags::Posture_Prone);
		}
	}
}

AMilUnitRepresentationActor* UMilRepresentationSubsystem::FindRepresentation(FMilUnitId Id) const
{
	const TWeakObjectPtr<AMilUnitRepresentationActor>* Found = Representations.Find(Id);
	return Found ? Found->Get() : nullptr;
}

void UMilRepresentationSubsystem::HandleUnitCreated(FMilUnitId Id)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilUnitTransform* Transform = Store.FindTransform(Id);
	const FMilUnitIdentity* Identity = Store.FindIdentity(Id);
	const FMilUnitStats* Stats = Store.FindStats(Id);
	if (!Transform || !Identity || !Stats)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SpawnParams.ObjectFlags |= RF_Transient; // Darstellung wird nie gespeichert, sie folgt der Simulation
	AMilUnitRepresentationActor* Actor = GetWorld()->SpawnActor<AMilUnitRepresentationActor>(
		RepresentationClass, Transform->Location, FRotator(0.f, Transform->Yaw, 0.f), SpawnParams);
	if (!Actor)
	{
		UE_LOG(LogMilSim, Error, TEXT("Darstellung fuer %s konnte nicht erzeugt werden."), *Id.ToString());
		return;
	}
	Actor->InitializeRepresentation(Id, *Stats, GetDefault<UMilSimSettings>()->GetFactionColor(Identity->Faction));
	Representations.Add(Id, Actor);
}

void UMilRepresentationSubsystem::HandleUnitRemoved(FMilUnitId Id)
{
	TWeakObjectPtr<AMilUnitRepresentationActor> Actor;
	if (Representations.RemoveAndCopyValue(Id, Actor) && Actor.IsValid())
	{
		Actor->Destroy();
	}
}

void UMilRepresentationSubsystem::HandleUnitConditionChanged(FMilUnitId Id, const FGameplayTag& Before, const FGameplayTag& After)
{
	if (AMilUnitRepresentationActor* Actor = FindRepresentation(Id))
	{
		Actor->SetCondition(After);
	}
}
