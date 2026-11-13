#include "MilRepresentationSubsystem.h"
#include "MilGraphicsSubsystem.h"
#include "Engine/GameInstance.h"
#include "MilCrewSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitRepresentationActor.h"
#include "MilUnitSubsystem.h"
#include "MilPosture.h"
#include "MilGameplayTags.h"
#include "MilWeaponCycle.h"
#include "MilVisualSubsystem.h"

namespace
{
	uint8 ConditionClassOf(const FGameplayTag& Condition)
	{
		return Condition == MilSimTags::Condition_Dead ? 2 : Condition == MilSimTags::Condition_Incapacitated ? 1 : 0;
	}
}

bool UMilRepresentationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilRepresentationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	// GR-M2: Reihenfolge der Subsysteme ausdruecklich erzwingen, sonst ist der Katalog hier noch leer
	UMilVisualSubsystem* Visual = Collection.InitializeDependency<UMilVisualSubsystem>();
	UnitSubsystem->OnUnitRemoved.AddUObject(this, &UMilRepresentationSubsystem::HandleUnitRemoved);
	UnitSubsystem->OnUnitConditionChanged.AddUObject(this, &UMilRepresentationSubsystem::HandleUnitConditionChanged);

	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	RepresentationClass = Settings->UnitRepresentationClass.LoadSynchronous();
	if (!RepresentationClass)
	{
		RepresentationClass = AMilUnitRepresentationActor::StaticClass();
	}
	LODParams.ActorDistance = Settings->RepresentationActorDistance;
	LODParams.HiddenDistance = Settings->RepresentationHiddenDistance;
	LODParams.MaxActors = Settings->MaxRepresentationActors;
	// GR-M11: Hat der Spieler eine Grafikeinstellung gewaehlt, gilt sie auch fuer jede neue Welt
	if (const UGameInstance* GameInstance = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (const UMilGraphicsSubsystem* Graphics = GameInstance->GetSubsystem<UMilGraphicsSubsystem>(); Graphics && Graphics->HasChoice())
		{
			LODParams.ActorDistance = Graphics->GetCurrent().ActorDistance;
			LODParams.MaxActors = Graphics->GetCurrent().MaxActors;
			LODParams.HiddenDistance = Graphics->GetCurrent().HiddenDistance;
		}
	}
	// GR-M2: dasselbe Mesh wie der Darstellungs-Actor, aber ueber den Austauschpunkt und in der
	// Instanzstufe - so kann GR-M7 fuer die Masse ein anderes (groberes) Modell eintragen als fuer nah.
	InstanceMesh = Visual ? Visual->ResolveMesh(MilSimTags::Visual_Soldier, EMilRepresentationLevel::Instanced) : nullptr;
	// FM-6: Figuren je Haltung (nur wenn alle drei als Modell vorliegen)
	UStaticMesh* Figures[3] = { nullptr, nullptr, nullptr };
	bFigures = AMilUnitRepresentationActor::ResolveFigures(Visual, EMilRepresentationLevel::Instanced, Figures);
	for (int32 k = 0; k < 3; ++k)
	{
		FigureMeshes[k] = Figures[k];
	}
	if (bFigures)
	{
		InstanceMesh = FigureMeshes[0];
	}
	UE_LOG(LogMilSim, Log, TEXT("Darstellung: %s, Actors bis %.0f m (max. %d), Instanzen bis %.0f m."),
		*RepresentationClass->GetName(), LODParams.ActorDistance / 100.f, LODParams.MaxActors, LODParams.HiddenDistance / 100.f);
}

void UMilRepresentationSubsystem::Deinitialize()
{
	if (UnitSubsystem)
	{
		UnitSubsystem->OnUnitRemoved.RemoveAll(this);
		UnitSubsystem->OnUnitConditionChanged.RemoveAll(this);
	}
	Visuals.Reset();
	ActorPool.Reset();
	InstanceGroups.Reset();
	Super::Deinitialize();
}

void UMilRepresentationSubsystem::GatherViewers(TArray<FVector>& OutViewers) const
{
	OutViewers.Reset();
	if (bUseViewerOverride)
	{
		OutViewers = ViewerOverride;
		return;
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (PC && PC->IsLocalController())
		{
			FVector Location;
			FRotator Rotation;
			PC->GetPlayerViewPoint(Location, Rotation);
			OutViewers.Add(Location);
		}
	}
}

FTransform UMilRepresentationSubsystem::ComputeBodyTransform(int32 Index, float Alpha) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilUnitTransform& Previous = Store.GetPreviousTransforms()[Index];
	const FMilUnitTransform& Current = Store.GetTransforms()[Index];
	FVector Location = FMath::Lerp(Previous.Location, Current.Location, Alpha);
	// FW-M2: im Graben auf der Sohle
	if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		Location.Z -= Engineering->GetFloorDropOfUnit(Index, Location);
	}
	const float Yaw = Previous.Yaw + FMath::FindDeltaAngleDegrees(Previous.Yaw, Current.Yaw) * Alpha;

	// Wie AMilUnitRepresentationActor::UpdateBodyShape: Basiszylinder 100 x 100 cm, Pivot in der Mitte
	const FGameplayTag& Posture = Store.GetPostures()[Index].Current;
	const bool bDown = !MilSim::Health::CanAct(Store.GetHealth()[Index]);
	const bool bLying = bDown || Posture == MilSimTags::Posture_Prone;
	const float Radius = Store.GetStats()[Index].Radius;
	if (bFigures)
	{
		// Die Figur traegt Haltung und Groesse selbst - nur Ort und Blickrichtung
		return FTransform(FRotator(0.f, Yaw, 0.f), Location);
	}
	const float Height = bLying ? 180.f : MilSim::Posture::FindModifiers(Store.GetStats()[Index], Posture).Height;
	const FVector Scale(Radius * 2.f / 100.f, Radius * 2.f / 100.f, Height / 100.f);
	const FTransform Body = bLying
		? FTransform(FRotator(90.f, 0.f, 0.f), FVector(0.f, 0.f, Radius), Scale)
		: FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, Height * 0.5f), Scale);
	return Body * FTransform(FRotator(0.f, Yaw, 0.f), Location);
}

void UMilRepresentationSubsystem::UpdateRepresentations(float Alpha)
{
	if (!UnitSubsystem)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
	const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
	const TConstArrayView<FMilUnitTransform> Previous = Store.GetPreviousTransforms();
	const int32 Num = Identities.Num();
	const float T = FMath::Clamp(Alpha, 0.f, 1.f);

	// 1) Stufen bestimmen (Abstand zur naechsten Kamera, Hysterese, Actor-Obergrenze)
	GatherViewers(ViewerScratch);
	DistanceScratch.SetNumUninitialized(Num);
	LevelScratch.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		DistanceScratch[i] = MilSim::RepresentationLOD::DistanceToNearestViewer(Transforms[i].Location, ViewerScratch);
		const FUnitVisual* Visual = Visuals.Find(Identities[i].Id);
		LevelScratch[i] = Visual ? Visual->Level : EMilRepresentationLevel::Hidden;
	}
	MilSim::RepresentationLOD::ComputeLevels(DistanceScratch, LODParams, LevelScratch);
	// Verdeckt im Fahrzeug (P5-M3): nicht darstellen
	if (const UMilCrewSubsystem* Crew = GetWorld()->GetSubsystem<UMilCrewSubsystem>())
	{
		const UMilEngineeringSubsystem* CutEngineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		for (int32 i = 0; i < Num; ++i)
		{
			// FW-M5: im aufgeschnittenen Bunker/Unterstand sieht man die Insassen (nur Darstellung - fuer den Gegner bleiben sie verdeckt)
			if (Crew->IsHiddenInVehicle(i) && !(CutEngineering && CutEngineering->IsShownInCutaway(i)))
			{
				LevelScratch[i] = EMilRepresentationLevel::Hidden;
			}
		}
	}

	// 2) Actors freigeben (zuerst, damit der Pool fuer neue Actor-Einheiten bereitsteht)
	for (int32 i = 0; i < Num; ++i)
	{
		FUnitVisual& Visual = Visuals.FindOrAdd(Identities[i].Id);
		if (LevelScratch[i] != EMilRepresentationLevel::Actor && Visual.Actor.IsValid())
		{
			ReleaseActor(Visual);
		}
		Visual.Level = LevelScratch[i];
	}

	// 3) Actors aktualisieren, Instanzen sammeln
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	for (TPair<TPair<FGameplayTag, uint8>, FInstanceGroup>& Pair : InstanceGroups)
	{
		Pair.Value.Transforms.Reset();
	}
	Stats = FStats();
	for (int32 i = 0; i < Num; ++i)
	{
		FUnitVisual& Visual = Visuals.FindChecked(Identities[i].Id);
		if (Visual.Level == EMilRepresentationLevel::Actor)
		{
			AMilUnitRepresentationActor* Actor = Visual.Actor.Get();
			if (!Actor)
			{
				Actor = AcquireActor(i);
				Visual.Actor = Actor;
			}
			if (!Actor)
			{
				continue;
			}
			++Stats.Actors;
			FVector NewLocation = FMath::Lerp(Previous[i].Location, Transforms[i].Location, T);
			if (Engineering)
			{
				NewLocation.Z -= Engineering->GetFloorDropOfUnit(i, NewLocation);	// FW-M2: im Graben auf der Sohle
			}
			const FRotator NewRotation(0.f, Previous[i].Yaw + FMath::FindDeltaAngleDegrees(Previous[i].Yaw, Transforms[i].Yaw) * T, 0.f);
			if (!Actor->GetActorLocation().Equals(NewLocation, 0.1f) || !Actor->GetActorRotation().Equals(NewRotation, 0.1f))
			{
				Actor->SetActorLocationAndRotation(NewLocation, NewRotation);
			}
			// Haltung nur bei Aenderung uebertragen
			const FGameplayTag& Posture = Store.GetPostures()[i].Current;
			if (Actor->GetShownPosture() != Posture)
			{
				const FMilPostureModifiers Modifiers = MilSim::Posture::FindModifiers(Store.GetStats()[i], Posture);
				Actor->SetPosture(Posture, Modifiers.Height, Posture == MilSimTags::Posture_Prone);
			}
		}
		else if (Visual.Level == EMilRepresentationLevel::Instanced)
		{
			++Stats.Instances;
			uint8 Code = ConditionClassOf(Store.GetHealth()[i].Condition);
			if (bFigures)
			{
				Code += 4 * AMilUnitRepresentationActor::FigureClass(Store.GetPostures()[i].Current, !MilSim::Health::CanAct(Store.GetHealth()[i]));
			}
			const TPair<FGameplayTag, uint8> Key(Identities[i].Faction, Code);
			FInstanceGroup* Group = InstanceGroups.Find(Key);
			if (!Group)
			{
				GetOrCreateInstanceComponent(Key.Key, Key.Value);
				Group = InstanceGroups.Find(Key);
			}
			if (Group)
			{
				Group->Transforms.Add(ComputeBodyTransform(i, T));
			}
		}
		else
		{
			++Stats.Hidden;
		}
	}

	// 4) Instanzen gebuendelt uebertragen (Anzahl angleichen, dann alle Transforms in einem Aufruf)
	for (TPair<TPair<FGameplayTag, uint8>, FInstanceGroup>& Pair : InstanceGroups)
	{
		UInstancedStaticMeshComponent* Component = Pair.Value.Component.Get();
		if (!Component)
		{
			continue;
		}
		const TArray<FTransform>& Wanted = Pair.Value.Transforms;
		const int32 Have = Component->GetInstanceCount();
		if (Have > Wanted.Num())
		{
			TArray<int32> ToRemove;
			for (int32 k = Have - 1; k >= Wanted.Num(); --k)
			{
				ToRemove.Add(k);
			}
			Component->RemoveInstances(ToRemove, true);
		}
		else if (Have < Wanted.Num())
		{
			Component->AddInstances(TArray<FTransform>(Wanted.GetData() + Have, Wanted.Num() - Have), false, true, false);
		}
		if (Wanted.Num() > 0)
		{
			Component->BatchUpdateInstancesTransforms(0, Wanted, true, true, false);
		}
	}
	Stats.PooledActors = ActorPool.Num();
}

AMilUnitRepresentationActor* UMilRepresentationSubsystem::AcquireActor(int32 Index)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilUnitIdentity& Identity = Store.GetIdentities()[Index];
	const FMilUnitTransform& Transform = Store.GetTransforms()[Index];

	AMilUnitRepresentationActor* Actor = nullptr;
	while (!Actor && !ActorPool.IsEmpty())
	{
		Actor = ActorPool.Pop(EAllowShrinking::No).Get();
	}
	if (Actor)
	{
		Actor->SetActorLocationAndRotation(Transform.Location, FRotator(0.f, Transform.Yaw, 0.f));
		Actor->SetActorHiddenInGame(false);
		Actor->SetActorEnableCollision(true);
	}
	else
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SpawnParams.ObjectFlags |= RF_Transient; // Darstellung wird nie gespeichert, sie folgt der Simulation
		Actor = GetWorld()->SpawnActor<AMilUnitRepresentationActor>(RepresentationClass, Transform.Location, FRotator(0.f, Transform.Yaw, 0.f), SpawnParams);
		if (!Actor)
		{
			UE_LOG(LogMilSim, Error, TEXT("Darstellung fuer %s konnte nicht erzeugt werden."), *Identity.Id.ToString());
			return nullptr;
		}
	}
	// Zustand vollstaendig aus der Simulation (Wiederverwendung ohne Altlasten)
	Actor->InitializeRepresentation(Identity.Id, Store.GetStats()[Index], GetDefault<UMilSimSettings>()->GetFactionColor(Identity.Faction));
	Actor->SetCondition(Store.GetHealth()[Index].Condition);
	const FGameplayTag& Posture = Store.GetPostures()[Index].Current;
	Actor->SetPosture(Posture, MilSim::Posture::FindModifiers(Store.GetStats()[Index], Posture).Height, Posture == MilSimTags::Posture_Prone);
	return Actor;
}

void UMilRepresentationSubsystem::ReleaseActor(FUnitVisual& Visual)
{
	if (AMilUnitRepresentationActor* Actor = Visual.Actor.Get())
	{
		Actor->SetActorHiddenInGame(true);
		Actor->SetActorEnableCollision(false);
		ActorPool.Add(Actor);
	}
	Visual.Actor.Reset();
}

UInstancedStaticMeshComponent* UMilRepresentationSubsystem::GetOrCreateInstanceComponent(const FGameplayTag& Faction, uint8 ConditionClass)
{
	if (!InstanceMesh)
	{
		return nullptr;
	}
	if (!InstanceHolder)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.ObjectFlags |= RF_Transient;
		InstanceHolder = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SpawnParams);
		USceneComponent* Root = NewObject<USceneComponent>(InstanceHolder, TEXT("Root"));
		InstanceHolder->SetRootComponent(Root);
		Root->RegisterComponent();
#if WITH_EDITOR
		InstanceHolder->SetActorLabel(TEXT("MilSim_InstancedUnits"));
#endif
	}

	// FM-6: Haltungsklasse steckt im Schluessel (Zustand + 4 * Haltung)
	const uint8 Code = ConditionClass;
	UStaticMesh* Mesh = bFigures ? FigureMeshes[FMath::Min(Code / 4, 2)].Get() : InstanceMesh.Get();
	ConditionClass = Code % 4;
	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(InstanceHolder);
	Component->SetStaticMesh(Mesh);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision); // Auswahl ueber Simulationsdaten, nicht ueber Treffer
	Component->SetCanEverAffectNavigation(false);
	Component->SetGenerateOverlapEvents(false);
	Component->SetupAttachment(InstanceHolder->GetRootComponent());
	Component->RegisterComponent();

	// PLATZHALTER-Farben wie AMilUnitRepresentationActor::SetCondition
	const FLinearColor Base = GetDefault<UMilSimSettings>()->GetFactionColor(Faction);
	const FLinearColor Color = ConditionClass == 2 ? FLinearColor(0.15f, 0.15f, 0.15f) : ConditionClass == 1 ? Base * 0.35f : Base;
	if (UMaterialInstanceDynamic* Material = Component->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), Color);
	}
	FInstanceGroup& Group = InstanceGroups.Add(TPair<FGameplayTag, uint8>(Faction, Code));
	Group.Component = Component;
	return Component;
}

AMilUnitRepresentationActor* UMilRepresentationSubsystem::FindRepresentation(FMilUnitId Id) const
{
	const FUnitVisual* Visual = Visuals.Find(Id);
	return Visual ? Visual->Actor.Get() : nullptr;
}

int32 UMilRepresentationSubsystem::GetInstanceCount() const
{
	int32 Count = 0;
	for (const TPair<TPair<FGameplayTag, uint8>, FInstanceGroup>& Pair : InstanceGroups)
	{
		if (const UInstancedStaticMeshComponent* Component = Pair.Value.Component.Get())
		{
			Count += Component->GetInstanceCount();
		}
	}
	return Count;
}

EMilRepresentationLevel UMilRepresentationSubsystem::GetLevel(FMilUnitId Id) const
{
	const FUnitVisual* Visual = Visuals.Find(Id);
	return Visual ? Visual->Level : EMilRepresentationLevel::Hidden;
}

void UMilRepresentationSubsystem::HandleUnitRemoved(FMilUnitId Id)
{
	FUnitVisual Visual;
	if (Visuals.RemoveAndCopyValue(Id, Visual))
	{
		ReleaseActor(Visual);
	}
}

void UMilRepresentationSubsystem::HandleUnitConditionChanged(FMilUnitId Id, const FGameplayTag& Before, const FGameplayTag& After)
{
	if (AMilUnitRepresentationActor* Actor = FindRepresentation(Id))
	{
		Actor->SetCondition(After);
	}
}
