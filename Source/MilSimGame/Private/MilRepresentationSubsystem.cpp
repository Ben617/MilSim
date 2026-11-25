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
#include "MilAnimCatalog.h"
#include "MilMedicalSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilSimulationSubsystem.h"
#include "MilSceneLookSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "Animation/AnimSequence.h"

namespace
{
	// Kapitel AN: Index des Einzelbilds (Schleife x 8 + Bild) fuer einen Zustand in Bewegung, sonst INDEX_NONE
	int32 AnLoopFrameIndex(const MilSim::Anim::FTrack& Track, int32 FramesPerLoop)
	{
		const EMilAnimState State = Track.State;
		const int32 Loop = State == EMilAnimState::Walk ? 0 : State == EMilAnimState::Run ? 1 : State == EMilAnimState::KneelWalk ? 2
			: State == EMilAnimState::Crawl ? 3 : INDEX_NONE;
		return Loop == INDEX_NONE ? INDEX_NONE : Loop * FramesPerLoop + MilSim::Anim::FrameOf(Track.Phase, FramesPerLoop);
	}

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
	// Kapitel AN: Bewegungskatalog - alle Sequenzen und Einzelbilder beim Start laden und festhalten
	AnimCatalog = bFigures ? Settings->AnimCatalog.LoadSynchronous() : nullptr;
	if (AnimCatalog)
	{
		for (const TPair<FName, TSoftObjectPtr<UAnimSequence>>& Pair : AnimCatalog->Sequences)
		{
			if (UAnimSequence* Sequence = Pair.Value.LoadSynchronous())
			{
				HeldSequences.Add(Sequence);
			}
		}
		static const FName Loops[] = { TEXT("Walk"), TEXT("Run"), TEXT("KneelWalk"), TEXT("Crawl") };
		bool bComplete = true;
		for (const FName& Loop : Loops)
		{
			const FMilAnimFrames* Frames = AnimCatalog->Frames.Find(Loop);
			for (int32 k = 0; k < FramesPerLoop; ++k)
			{
				UStaticMesh* Mesh = Frames && Frames->Frames.IsValidIndex(k) ? Frames->Frames[k].LoadSynchronous() : nullptr;
				bComplete &= Mesh != nullptr;
				LoopFrames.Add(Mesh);
			}
		}
		if (!bComplete)
		{
			LoopFrames.Reset();	// unvollstaendig: mittlere Stufe ohne Einzelbilder
		}
		UE_LOG(LogMilSim, Log, TEXT("Darstellung: Bewegungskatalog mit %d Bewegungen, %d Einzelbildern."), HeldSequences.Num(), LoopFrames.Num());
	}
	if (UMilCombatSubsystem* Combat = Collection.InitializeDependency<UMilCombatSubsystem>())
	{
		ThrowHandle = Combat->OnGrenadeThrown.AddWeakLambda(this, [this](FMilUnitId Thrower) { PendingThrows.Add(Thrower); });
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
	if (UMilCombatSubsystem* Combat = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr)
	{
		Combat->OnGrenadeThrown.Remove(ThrowHandle);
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

MilSim::Anim::FSample UMilRepresentationSubsystem::MakeAnimSample(int32 Index, float StepSeconds) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	auto PoseOf = [](const FGameplayTag& Posture)
	{
		return Posture == MilSimTags::Posture_Prone ? EMilAnimPose::Prone : Posture == MilSimTags::Posture_Kneeling ? EMilAnimPose::Kneel : EMilAnimPose::Stand;
	};
	MilSim::Anim::FSample Sample;
	const FMilUnitPosture& Posture = Store.GetPostures()[Index];
	Sample.Pose = PoseOf(Posture.Current);
	Sample.TargetPose = Posture.IsTransitioning() && Posture.Target.IsValid() ? PoseOf(Posture.Target) : Sample.Pose;
	const FVector Delta = Store.GetTransforms()[Index].Location - Store.GetPreviousTransforms()[Index].Location;
	Sample.Speed = StepSeconds > 0.f ? static_cast<float>(Delta.Size2D()) / StepSeconds : 0.f;
	const FMilUnitCombat& Combat = Store.GetCombat()[Index];
	Sample.bAiming = Combat.Target.IsValid() || Combat.OrderedTarget.IsValid() || Combat.TargetVehicle.IsValid() || Combat.FireMode != EMilFireMode::Normal;
	const FMilUnitWeaponState& Weapon = Store.GetWeaponStates()[Index];
	Sample.bReloading = Weapon.IsReloading();
	Sample.Rounds = Weapon.RoundsLoaded();
	const FMilUnitHealth& Health = Store.GetHealth()[Index];
	Sample.Health = Health.Health;
	Sample.bDead = Health.Condition == MilSimTags::Condition_Dead;
	Sample.bDown = !Sample.bDead && !MilSim::Health::CanAct(Health);
	const FMilUnitId Id = Store.GetIdentities()[Index].Id;
	Sample.bThrow = PendingThrows.Contains(Id);
	// Taetigkeiten und Absitzen (Aufsitzen, Nahkampf, Schanzen, Erste Hilfe)
	Sample.bDismounted = PendingDismounts.Contains(Id);
	const UWorld* World = GetWorld();
	if (const UMilCombatSubsystem* CombatSubsystem = World->GetSubsystem<UMilCombatSubsystem>())
	{
		const TConstArrayView<uint8> Mask = CombatSubsystem->GetCloseCombatMask();
		Sample.bMelee = Mask.IsValidIndex(Index) && Mask[Index] != 0;
	}
	if (const UMilEngineeringSubsystem* Engineering = World->GetSubsystem<UMilEngineeringSubsystem>())
	{
		Sample.bDigging = Engineering->IsWorkingOnSite(Id);
	}
	if (const UMilMedicalSubsystem* Medical = World->GetSubsystem<UMilMedicalSubsystem>())
	{
		Sample.bTreating = Medical->IsTreating(Id);
	}
	if (const UMilCrewSubsystem* Crew = World->GetSubsystem<UMilCrewSubsystem>())
	{
		Sample.bBoarding = Crew->IsBoarding(Id);
	}
	return Sample;
}

UStaticMesh* UMilRepresentationSubsystem::MeshForFigure(uint8 Figure) const
{
	if (Figure < 3)
	{
		return FigureMeshes[Figure].Get();
	}
	return LoopFrames.IsValidIndex(Figure - 3) ? LoopFrames[Figure - 3].Get() : FigureMeshes[0].Get();
}

const MilSim::Anim::FTrack* UMilRepresentationSubsystem::FindAnimTrack(FMilUnitId Id) const
{
	const FUnitVisual* Visual = Visuals.Find(Id);
	return Visual && Visual->Anim.bInitialized ? &Visual->Anim : nullptr;
}

void UMilRepresentationSubsystem::UpdateRepresentations(float Alpha, float AnimDeltaSeconds)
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

	// NA-Rest: Waermebild an/aus -> alle Soldaten in den Custom-Stencil bzw. heraus
	{
		const UMilSceneLookSubsystem* Look = GetWorld()->GetSubsystem<UMilSceneLookSubsystem>();
		const int32 Wanted = Look && Look->IsThermalView() ? UMilSceneLookSubsystem::SoldierStencil : 0;
		if (Wanted != ThermalStencil)
		{
			ThermalStencil = Wanted;
			for (const TPair<FMilUnitId, FUnitVisual>& Pair : Visuals)
			{
				UMilSceneLookSubsystem::ApplyThermalStencil(static_cast<AActor*>(Pair.Value.Actor.Get()), ThermalStencil);
			}
			for (const TWeakObjectPtr<AMilUnitRepresentationActor>& Pooled : ActorPool)
			{
				UMilSceneLookSubsystem::ApplyThermalStencil(static_cast<AActor*>(Pooled.Get()), ThermalStencil);
			}
			for (const TPair<TPair<FGameplayTag, uint8>, FInstanceGroup>& Group : InstanceGroups)
			{
				UMilSceneLookSubsystem::ApplyThermalStencil(Group.Value.Component.Get(), InstanceStencil(Group.Key.Value));
			}
		}
	}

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
	// TA-Rest: Gegner erst ab "erkannt" darstellen (nur fuer den Spieler, siehe GetViewerFaction)
	if (const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>())
	{
		const FGameplayTag Viewer = Perception->GetViewerFaction();
		if (Viewer.IsValid())
		{
			for (int32 i = 0; i < Num; ++i)
			{
				if (LevelScratch[i] != EMilRepresentationLevel::Hidden
					&& !Perception->ShowUnitModel(Viewer, Identities[i].Faction, Identities[i].Id))
				{
					LevelScratch[i] = EMilRepresentationLevel::Hidden;
				}
			}
		}
	}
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
			// Kapitel AN: Absitzen als Ereignis - wer im Fahrzeug war und jetzt draussen ist
			if (FUnitVisual* Seen = Visuals.Find(Identities[i].Id))
			{
				const bool bIn = Crew->IsInVehicle(i);
				if (Seen->bWasInVehicle && !bIn)
				{
					PendingDismounts.Add(Identities[i].Id);
				}
				Seen->bWasInVehicle = bIn;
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

	// Kapitel AN: Animationszustand nah und mittel fortschreiben (nur in Spielzeit; Pause haelt ihn an)
	const FMilAnimParams& AnimParams = GetDefault<UMilSimSettings>()->Anim;
	const float FrameDistance = GetDefault<UMilSimSettings>()->AnimFrameDistance;
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	const float StepSeconds = Simulation ? Simulation->GetClock().GetStepSeconds() : 0.05f;
	int32 Animated = 0;
	if (AnimCatalog)
	{
		for (int32 i = 0; i < Num; ++i)
		{
			FUnitVisual& Visual = Visuals.FindChecked(Identities[i].Id);
			const bool bTracked = Visual.Level == EMilRepresentationLevel::Actor
				|| (Visual.Level == EMilRepresentationLevel::Instanced && LoopFrames.Num() > 0 && DistanceScratch[i] < FrameDistance);
			if (!bTracked)
			{
				Visual.Anim.bInitialized = false;	// beim Wiedereintritt keine Ereignisse aus der Zwischenzeit
				continue;
			}
			++Animated;
			if (AnimDeltaSeconds > 0.f || !Visual.Anim.bInitialized)
			{
				const MilSim::Anim::FSample Sample = MakeAnimSample(i, StepSeconds);
				MilSim::Anim::Update(Visual.Anim, Sample, AnimDeltaSeconds, Sample.Speed * AnimDeltaSeconds, Identities[i].Id.Value, AnimParams);
			}
		}
	}
	PendingThrows.Reset();
	PendingDismounts.Reset();

	// 3) Actors aktualisieren, Instanzen sammeln
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	for (TPair<TPair<FGameplayTag, uint8>, FInstanceGroup>& Pair : InstanceGroups)
	{
		Pair.Value.Transforms.Reset();
	}
	Stats = FStats();
	Stats.Animated = Animated;
	const float SkeletonDistance = GetDefault<UMilSimSettings>()->AnimSkeletonDistance;
	const int32 MaxSkeletons = GetDefault<UMilSimSettings>()->MaxAnimSkeletons;
	int32 Skeletons = 0;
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
			if (AnimCatalog && Actor->UsesSkeleton() && Visual.Anim.bInitialized)
			{
				// AN-M6: Skelett nur ganz nah (Abstand, Hoechstzahl); sonst gebackenes Einzelbild bzw. Haltungsfigur
				const bool bSkeletonNear = DistanceScratch[i] <= SkeletonDistance && Skeletons < MaxSkeletons;
				UStaticMesh* FrameMesh = nullptr;
				if (!bSkeletonNear)
				{
					const int32 Frame = AnLoopFrameIndex(Visual.Anim, FramesPerLoop);
					FrameMesh = LoopFrames.IsValidIndex(Frame) ? LoopFrames[Frame].Get() : nullptr;
				}
				Actor->SetSkeletonActive(bSkeletonNear, FrameMesh);
				if (bSkeletonNear)
				{
					++Skeletons;
					Actor->DriveAnimation(Visual.Anim, AnimDeltaSeconds, *AnimCatalog, AnimParams);
				}
			}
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
				uint8 Figure = AMilUnitRepresentationActor::FigureClass(Store.GetPostures()[i].Current, !MilSim::Health::CanAct(Store.GetHealth()[i]));
				// Kapitel AN: in Bewegung das Einzelbild der Schleife (mittlere Stufe)
				if (Visual.Anim.bInitialized && LoopFrames.Num() > 0)
				{
					const int32 Frame = AnLoopFrameIndex(Visual.Anim, FramesPerLoop);
					if (Frame != INDEX_NONE)
					{
						Figure = static_cast<uint8>(3 + Frame);
						++Stats.FrameInstances;
					}
				}
				Code += 4 * Figure;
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
	Stats.Skeletons = Skeletons;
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
	UMilSceneLookSubsystem::ApplyThermalStencil(static_cast<AActor*>(Actor), ThermalStencil);	// NA-Rest
	return Actor;
}

int32 UMilRepresentationSubsystem::InstanceStencil(uint8 Code) const
{
	// Schluessel = Zustand + 4 x Haltung; Zustand 2 = gefallen (kuehlt aus)
	return ThermalStencil == 0 ? 0 : (Code % 4 == 2 ? UMilSceneLookSubsystem::DeadStencil : ThermalStencil);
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
	UStaticMesh* Mesh = bFigures ? MeshForFigure(Code / 4) : InstanceMesh.Get();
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
	UMilSceneLookSubsystem::ApplyThermalStencil(Component, InstanceStencil(Code));	// NA-Rest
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

bool UMilRepresentationSubsystem::GetMuzzleLocation(FMilUnitId Id, FVector& OutLocation) const
{
	const AMilUnitRepresentationActor* Actor = FindRepresentation(Id);
	return Actor && Actor->GetMuzzleLocation(OutLocation);
}
