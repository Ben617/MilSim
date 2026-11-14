#include "MilFxSubsystem.h"
#include "MilRepresentationSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "MilSimSettings.h"
#include "MilSimLog.h"
#include "MilSmokeSubsystem.h"
#include "MilGraphicsSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "MilWorldSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilSmoke.h"

// ================================================================== Darstellung

AMilFxActor::AMilFxActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	static const TCHAR* Names[3] = { TEXT("Additive"), TEXT("Translucent"), TEXT("Debris") };
	for (int32 l = 0; l < 3; ++l)
	{
		UInstancedStaticMeshComponent* Set = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Names[l]);
		Set->SetupAttachment(GetRootComponent());
		Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Set->SetCanEverAffectNavigation(false);
		Set->SetCastShadow(false);
		Set->SetMobility(EComponentMobility::Movable);
		Set->NumCustomDataFloats = NumCustomData;
		Set->bDisableCollision = true;
		Sets.Add(Set);
	}
	for (int32 k = 0; k < MaxLights; ++k)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light%d"), k));
		Light->SetupAttachment(GetRootComponent());
		Light->SetCastShadows(false);
		Light->SetVisibility(false);
		Light->SetMobility(EComponentMobility::Movable);
		Lights.Add(Light);
	}
}

void AMilFxActor::Setup(const UMilFxCatalog& Catalog)
{
	UStaticMesh* Quad = Catalog.QuadMesh.LoadSynchronous();
	UStaticMesh* Chunk = Catalog.DebrisMesh.LoadSynchronous();
	UMaterialInterface* Materials[3] = { Catalog.AdditiveMaterial.LoadSynchronous(), Catalog.TranslucentMaterial.LoadSynchronous(),
		Catalog.DebrisMaterial.LoadSynchronous() };
	for (int32 l = 0; l < 3; ++l)
	{
		Sets[l]->SetStaticMesh(l == 2 ? (Chunk ? Chunk : Quad) : Quad);
		if (Materials[l])
		{
			Sets[l]->SetMaterial(0, Materials[l]);
		}
		Sets[l]->SetCastShadow(l == 2);
	}
}

int32 AMilFxActor::NumInstances(EMilFxLayer Layer) const
{
	return Used[static_cast<int32>(Layer)];
}

void AMilFxActor::Render(TConstArrayView<MilSim::Fx::FParticle> Particles, const FVector& CameraLocation)
{
	using namespace MilSim::Fx;
	for (int32 l = 0; l < 3; ++l)
	{
		Transforms[l].Reset();
		Data[l].Reset();
	}
	for (const FParticle& P : Particles)
	{
		const FLook Look = Evaluate(P);
		if (!Look.bVisible)
		{
			continue;
		}
		const int32 l = static_cast<int32>(P.Layer);
		const FVector ToCamera = (CameraLocation - P.Position).GetSafeNormal();
		FTransform T;
		if (P.Layer == EMilFxLayer::Debris)
		{
			const float Spin = P.Age * (200.f + 500.f * P.Seed);
			T = FTransform(FRotator(Spin, Spin * 0.7f, P.Seed * 360.f), P.Position, FVector(Look.Size / 100.f));
		}
		else if (P.Shape == EMilFxShape::Streak && !P.Velocity.IsNearlyZero())
		{
			// Streifen: Y entlang der Flugrichtung, Vorderseite (+X) moeglichst zur Kamera; Kopf am Teilchenort
			const FVector Along = P.Velocity.GetSafeNormal();
			const FMatrix M = FRotationMatrix::MakeFromYX(Along, ToCamera);
			T = FTransform(M.Rotator(), P.Position - Along * Look.Length * 0.5f, FVector(1.f, Look.Length / 100.f, Look.Size / 100.f));
		}
		else
		{
			// weiche Flaeche zur Kamera, um die Blickachse gedreht (Seed), damit Rauch nicht gleich aussieht
			FRotator R = FRotationMatrix::MakeFromX(ToCamera).Rotator();
			R.Roll = P.Seed * 360.f + P.Age * (P.Seed - 0.5f) * 40.f;
			T = FTransform(R, P.Position, FVector(1.f, Look.Size / 100.f, Look.Size / 100.f));
		}
		Transforms[l].Add(T);
		Data[l].Append({ Look.Color.R, Look.Color.G, Look.Color.B, Look.Color.A, P.Seed,
			P.Shape == EMilFxShape::Streak ? 1.f : 0.f });
	}
	for (int32 l = 0; l < 3; ++l)
	{
		UInstancedStaticMeshComponent* Set = Sets[l];
		const int32 Need = Transforms[l].Num();
		const int32 Have = Set->GetInstanceCount();
		if (Need == 0 && Have == 0)
		{
			Used[l] = 0;
			continue;
		}
		if (Have < Need)
		{
			TArray<FTransform> Extra;
			Extra.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Need - Have);
			Set->AddInstances(Extra, false, true, false);
		}
		else if (Have > Need * 2 + 64)
		{
			// viele ungenutzte Instanzen: Satz neu aufbauen (selten, nach grossen Gefechten)
			Set->ClearInstances();
			if (Need > 0)
			{
				Set->AddInstances(Transforms[l], false, true, false);
			}
		}
		// ungenutzte Instanzen unsichtbar (Groesse null)
		const int32 Count = Set->GetInstanceCount();
		for (int32 k = Need; k < Count; ++k)
		{
			Transforms[l].Add(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector));
			Data[l].Append({ 0.f, 0.f, 0.f, 0.f, 0.f, 0.f });
		}
		if (Count > 0)
		{
			// Kein MarkRenderStateDirty: Der Instanzdaten-Verwalter der Engine meldet geaenderte Instanzen selbst
			// (MarkRenderInstancesDirty) - ein voller Neuaufbau je Bild kostete rund 3 ms Spiel-Thread (FX-M6)
			Set->BatchUpdateInstancesTransforms(0, Transforms[l], true, false, true);
			Set->SetCustomData(0, Count - 1, Data[l], false);
		}
		Used[l] = Need;
	}
}

void AMilFxActor::RenderLights(TConstArrayView<FLightSlot> InLights)
{
	for (int32 k = 0; k < Lights.Num(); ++k)
	{
		UPointLightComponent* Light = Lights[k];
		if (!InLights.IsValidIndex(k))
		{
			if (Light->IsVisible())
			{
				Light->SetVisibility(false);
			}
			continue;
		}
		const FLightSlot& Slot = InLights[k];
		Light->SetWorldLocation(Slot.Location);
		Light->SetLightColor(Slot.Color);
		Light->SetIntensity(Slot.Intensity);
		Light->SetAttenuationRadius(Slot.Radius);
		if (!Light->IsVisible())
		{
			Light->SetVisibility(true);
		}
	}
}

// ================================================================== Subsystem

namespace
{
	TAutoConsoleVariable<int32> CVarMilFx(TEXT("MilSim.Fx.Enabled"), 1, TEXT("Effekte (Kapitel FX) an/aus"), ECVF_Default);

	FAutoConsoleCommandWithWorldAndArgs CmdFxPlay(TEXT("MilSim.Fx.Play"),
		TEXT("Effekt ausloesen: MilSim.Fx.Play <Schluessel> [Groesse] - 30 m vor der Kamera am Boden"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UMilFxSubsystem* Fx = World ? World->GetSubsystem<UMilFxSubsystem>() : nullptr;
			APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			if (!Fx || !PC || !PC->PlayerCameraManager || Args.IsEmpty())
			{
				return;
			}
			const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
			const FVector Forward = PC->PlayerCameraManager->GetCameraRotation().Vector();
			FVector At = Eye + Forward * 3000.f;
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, Eye, Eye + Forward * 200000.f, ECC_Visibility))
			{
				At = Hit.ImpactPoint;
			}
			const float Scale = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 1.f;
			const int32 N = Fx->Play(FName(*Args[0]), At, FVector::UpVector, Scale > 0.f ? Scale : 1.f);
			UE_LOG(LogMilSim, Log, TEXT("MilSim.Fx.Play %s: %d Teilchen bei %s"), *Args[0], N, *At.ToCompactString());
		}));
}

bool UMilFxSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilFxSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UMilCombatSubsystem* Combat = Collection.InitializeDependency<UMilCombatSubsystem>();
	ShotsHandle = Combat->OnFxShots.AddUObject(this, &UMilFxSubsystem::HandleShots);
	ExplosionHandle = Combat->OnExplosion.AddUObject(this, &UMilFxSubsystem::HandleExplosion);
	LaunchHandle = Combat->OnShellLaunched.AddUObject(this, &UMilFxSubsystem::HandleShellLaunched);
}

void UMilFxSubsystem::Deinitialize()
{
	if (UMilCombatSubsystem* Combat = GetWorld() ? GetWorld()->GetSubsystem<UMilCombatSubsystem>() : nullptr)
	{
		Combat->OnFxShots.Remove(ShotsHandle);
		Combat->OnExplosion.Remove(ExplosionHandle);
		Combat->OnShellLaunched.Remove(LaunchHandle);
	}
	Pool.Reset();
	ActiveLights.Reset();
	Super::Deinitialize();
}

TStatId UMilFxSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMilFxSubsystem, STATGROUP_Tickables);
}

bool UMilFxSubsystem::EnsureCatalog()
{
	if (!Catalog && !bCatalogTried)
	{
		bCatalogTried = true;
		Catalog = GetDefault<UMilSimSettings>()->FxCatalog.LoadSynchronous();
		if (!Catalog)
		{
			UE_LOG(LogMilSim, Log, TEXT("Effekte: kein Katalog (FxCatalog) - keine Effekte"));
		}
		else
		{
			UE_LOG(LogMilSim, Log, TEXT("Effekte: Katalog mit %d Effekten, %d Waffenklassen, %d Untergruenden"),
				Catalog->Effects.Num(), Catalog->Weapons.Num(), Catalog->Surfaces.Num());
		}
	}
	return Catalog != nullptr;
}

bool UMilFxSubsystem::EnsureActor()
{
	if (Actor)
	{
		return true;
	}
	if (!EnsureCatalog() || !GetWorld())
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Actor = GetWorld()->SpawnActor<AMilFxActor>(AMilFxActor::StaticClass(), FTransform::Identity, Params);
	if (Actor)
	{
		Actor->Setup(*Catalog);
	}
	return Actor != nullptr;
}

bool UMilFxSubsystem::GetCameraLocation(FVector& OutLocation) const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PC && PC->PlayerCameraManager)
	{
		OutLocation = PC->PlayerCameraManager->GetCameraLocation();
		return true;
	}
	return false;
}

bool UMilFxSubsystem::IsActive()
{
	return CVarMilFx.GetValueOnGameThread() != 0 && EnsureCatalog();
}

void UMilFxSubsystem::HandleShots(TConstArrayView<UMilCombatSubsystem::FFxShot> Shots)
{
	using EHit = UMilCombatSubsystem::EFxHit;
	if (!IsActive())
	{
		return;
	}
	UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
	const UMilWorldSubsystem* WorldSub = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	const bool bRelief = WorldSub && WorldSub->HasRelief();
	const UMilRepresentationSubsystem* Representation = GetWorld()->GetSubsystem<UMilRepresentationSubsystem>();
	for (const UMilCombatSubsystem::FFxShot& Shot : Shots)
	{
		const FMilFxWeapon& Weapon = Catalog->FindWeapon(Shot.WeaponClass);
		const FVector Dir = (Shot.To - Shot.From).GetSafeNormal();
		if (Shot.bMuzzle)
		{
			// Kapitel AN: bei nahen Figuren mit Skelett sitzt das Muendungsfeuer an der Waffe
			FVector From = Shot.From;
			if (Shot.Shooter.IsValid() && Representation)
			{
				Representation->GetMuzzleLocation(Shot.Shooter, From);
			}
			Play(Weapon.Muzzle, From, Dir, Weapon.MuzzleScale);
			const float Speed = static_cast<float>(Shot.Velocity.Size());
			if (!Weapon.Tracer.IsNone() && Speed > 1.f)
			{
				PlayTracer(Weapon.Tracer, From, Shot.Velocity, static_cast<float>(FVector::Dist(From, Shot.To)) / Speed);
			}
		}
		if (!Shot.bImpact || Shot.Hit == EHit::None)
		{
			continue;
		}
		// Einschlag: schraeg nach oben, gegen den Schuss
		const FVector Up = (FVector::UpVector - Dir * 0.6f).GetSafeNormal();
		FName Key;
		if (Shot.Hit == EHit::Unit)
		{
			Key = TEXT("Impact.Soldier");
		}
		else if (Shot.Hit == EHit::Vehicle)
		{
			Key = TEXT("Impact.Vehicle");
		}
		else
		{
			// Welt: Untergrund am Einschlag; deutlich ueber dem Boden = Wand bzw. Gebaeude
			const float Ground = bRelief ? WorldSub->GetHeightAt(Shot.To, Shot.To.Z) : 0.f;
			Key = Shot.To.Z > Ground + 80.f ? FName(TEXT("Impact.Wall"))
				: Catalog->FindImpact(Surfaces ? Surfaces->GetSurfaceAt(Shot.To) : FGameplayTag());
		}
		Play(Key, Shot.To, Shot.Hit == EHit::World ? Up : -Dir, FMath::Max(Weapon.ImpactScale, 0.2f));
	}
}

void UMilFxSubsystem::HandleExplosion(const FVector& Location, float Radius)
{
	if (!IsActive())
	{
		return;
	}
	// Groesse aus dem Wirkungsradius (10 m = 1); Wasser -> Wassersaeule, hoch ueber Grund -> Luftdetonation
	const float Scale = FMath::Clamp(Radius / 1000.f, 0.3f, 6.f);
	const UMilWorldSubsystem* WorldSub = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	const float Ground = WorldSub && WorldSub->HasRelief() ? WorldSub->GetHeightAt(Location, Location.Z) : 0.f;
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
	FName Key = TEXT("Explosion.Ground");
	if (Location.Z > Ground + 500.f)
	{
		Key = TEXT("Explosion.Air");
	}
	else if (Surfaces && Water.IsValid() && Surfaces->GetSurfaceAt(Location) == Water)
	{
		Key = TEXT("Explosion.Water");
	}
	Play(Key, Location, FVector::UpVector, Scale);
}

void UMilFxSubsystem::HandleShellLaunched(const FVector& Muzzle, const FVector& Aim)
{
	if (IsActive())
	{
		Play(TEXT("Muzzle.Mortar"), Muzzle, (Aim - Muzzle).GetSafeNormal(), 1.f);
	}
}

int32 UMilFxSubsystem::Play(FName Key, const FVector& At, const FVector& Direction, float Scale, const FVector& InheritVelocity, float Opacity)
{
	if (CVarMilFx.GetValueOnGameThread() == 0 || !EnsureCatalog())
	{
		return 0;
	}
	const FMilFxEffect* Effect = Catalog->FindEffect(Key);
	if (!Effect || (Effect->Chance < 1.f && Random.FRand() > Effect->Chance))
	{
		return 0;
	}
	FVector Camera;
	if (Effect->MaxDistance > 0.f && GetCameraLocation(Camera)
		&& FVector::DistSquared(Camera, At) > FMath::Square(Effect->MaxDistance * FMath::Max(Scale, 1.f)))
	{
		return 0;
	}
	const int32 N = Pool.Spawn(*Effect, At, Direction, Scale, Random, InheritVelocity, Opacity);
	if (Effect->LightIntensity > 0.f)
	{
		ActiveLights.Add({ At + FVector(0.f, 0.f, 100.f * Scale), Effect->LightColor, Effect->LightIntensity * FMath::Sqrt(FMath::Max(Scale, 0.01f)),
			Effect->LightRadius * Scale, 0.f, FMath::Max(Effect->LightSeconds, 0.02f) });
		ActiveLights.Last().Intensity *= Opacity;
	}
	++Played;
	return N;
}

int32 UMilFxSubsystem::PlayTracer(FName Key, const FVector& From, const FVector& Velocity, float Seconds)
{
	if (CVarMilFx.GetValueOnGameThread() == 0 || !EnsureCatalog() || Velocity.IsNearlyZero() || Seconds <= 0.f)
	{
		return 0;
	}
	const FMilFxEffect* Effect = Catalog->FindEffect(Key);
	if (!Effect || Effect->Emitters.IsEmpty() || (Effect->Chance < 1.f && Random.FRand() > Effect->Chance))
	{
		return 0;
	}
	FVector Camera;
	if (Effect->MaxDistance > 0.f && GetCameraLocation(Camera)
		&& FMath::PointDistToSegment(Camera, From, From + Velocity * Seconds) > Effect->MaxDistance)
	{
		return 0;
	}
	const FMilFxEmitter& E = Effect->Emitters[0];
	MilSim::Fx::FParticle P;
	P.Layer = E.Layer;
	P.Shape = EMilFxShape::Streak;
	P.Position = From;
	P.Velocity = Velocity;
	P.Life = Seconds;
	P.SizeStart = E.SizeStart;
	P.SizeEnd = E.SizeEnd;
	P.ColorStart = E.ColorStart;
	P.ColorEnd = E.ColorEnd;
	P.Stretch = E.Stretch;
	P.Seed = Random.FRand();
	++Played;
	return Pool.Add(P) ? 1 : 0;
}

void UMilFxSubsystem::Tick(float DeltaTime)
{
	if (IsActive())
	{
		EmitContinuous(DeltaTime);
	}
	Advance(DeltaTime);
}

void UMilFxSubsystem::EmitContinuous(float Seconds)
{
	EmitAccumulator += Seconds;
	if (EmitAccumulator < EmitInterval)
	{
		return;
	}
	const float Interval = EmitAccumulator;
	EmitAccumulator = 0.f;
	// Gebaeudebrand: Flammen auf dem Dach, Rauchsaeule; Groesse nach Grundriss und Brandstaerke
	if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
	{
		const TConstArrayView<FMilStructureState> Structures = Engineering->GetStructures();
		for (const int32 s : Engineering->GetBurning())
		{
			if (!Structures.IsValidIndex(s) || !Structures[s].Definition || Structures[s].Fire <= 0.f)
			{
				continue;
			}
			const FMilStructureState& S = Structures[s];
			const float Footprint = FMath::Sqrt(S.Definition->HalfExtent.X * S.Definition->HalfExtent.Y) / 500.f;
			const float Scale = FMath::Clamp(Footprint * (0.4f + 0.6f * S.Fire), 0.3f, 3.f);
			const float Top = S.bDestroyed ? 50.f : S.Definition->GetTotalHeight();
			Play(TEXT("Fire.Building"), S.Location + FVector(0.f, 0.f, Top), FVector::UpVector, Scale, FVector::ZeroVector,
				FMath::Clamp(0.4f + S.Fire, 0.4f, 1.f));
		}
	}
	// Fahrzeugwracks: beim Zerstoeren eine Verpuffung, dann Brand, danach Rauch
	if (const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		const FMilVehicleStore& Store = Vehicles->GetStore();
		for (auto It = WreckAge.CreateIterator(); It; ++It)
		{
			if (Store.IndexOf(It.Key()) == INDEX_NONE)
			{
				It.RemoveCurrent();
			}
		}
		for (int32 v = 0; v < Store.Num(); ++v)
		{
			if (!Store.GetStates()[v].bDestroyed)
			{
				continue;
			}
			const FMilVehicleId Id = Store.GetIdentities()[v].Id;
			const FVector At = Store.GetTransforms()[v].Location;
			float* Age = WreckAge.Find(Id);
			if (!Age)
			{
				// Wracks, die es schon beim ersten Blick gab (Szenario, Spielstand), brennen nicht mehr
				Age = &WreckAge.Add(Id, bWrecksScanned ? 0.f : WreckSmokeSeconds);
				if (bWrecksScanned)
				{
					Play(TEXT("Explosion.Ground"), At, FVector::UpVector, 0.6f);
				}
			}
			*Age += Interval;
			if (*Age < WreckFireSeconds)
			{
				Play(TEXT("Fire.Vehicle"), At, FVector::UpVector, 1.f, FVector::ZeroVector,
					FMath::Clamp(1.2f - *Age / WreckFireSeconds, 0.3f, 1.f));
			}
			else if (*Age < WreckSmokeSeconds)
			{
				Play(TEXT("Smoke.Wreck"), At, FVector::UpVector, 1.f, FVector::ZeroVector,
					FMath::Clamp(1.f - (*Age - WreckFireSeconds) / (WreckSmokeSeconds - WreckFireSeconds), 0.f, 1.f));
			}
		}
		bWrecksScanned = true;
	}
	// Nebelwolken: weiche Rauchballen im Volumen der Wolke, Deckkraft nach Dichte
	if (const UMilSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UMilSmokeSubsystem>())
	{
		for (const MilSim::Smoke::FCloud& Cloud : Smoke->GetClouds())
		{
			if (Cloud.Density <= 0.01f || Cloud.Radius <= 1.f)
			{
				continue;
			}
			const int32 Puffs = FMath::Clamp(FMath::RoundToInt(Cloud.Radius / 350.f), 1, 8);
			const float Scale = FMath::Clamp(Cloud.Radius / 600.f, 0.4f, 2.f);
			for (int32 k = 0; k < Puffs; ++k)
			{
				const FVector2D Disk = FVector2D(Random.FRandRange(-1.f, 1.f), Random.FRandRange(-1.f, 1.f)).GetSafeNormal()
					* Random.FRandRange(0.f, Cloud.Radius * 0.8f);
				const FVector At = Cloud.Center + FVector(Disk, Random.FRandRange(0.1f, 0.6f) * FMath::Max(Cloud.Height, 200.f));
				Play(TEXT("Smoke.Cloud"), At, FVector::UpVector, Scale, FVector::ZeroVector, FMath::Clamp(Cloud.Density, 0.f, 1.f));
			}
		}
	}
}

void UMilFxSubsystem::Advance(float DeltaSeconds)
{
	if (Pool.Num() == 0 && ActiveLights.IsEmpty() && (!Actor || (Actor->NumInstances(EMilFxLayer::Additive) == 0
		&& Actor->NumInstances(EMilFxLayer::Translucent) == 0 && Actor->NumInstances(EMilFxLayer::Debris) == 0)))
	{
		return;	// nichts zu tun (auch der Satz ist schon leer)
	}
	// Budget nach Grafikstufe (FX-M6): Niedrig 35 %, Mittel 65 %, Hoch 100 %
	if (Catalog)
	{
		const UMilGraphicsSubsystem* Graphics = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UMilGraphicsSubsystem>() : nullptr;
		const int32 Quality = Graphics ? Graphics->GetCurrent().EffectsQuality : 2;
		const float Share = Quality <= 0 ? 0.35f : Quality == 1 ? 0.65f : 1.f;
		Pool.MaxPerLayer = FMath::Max(100, FMath::RoundToInt(Catalog->MaxParticles * Share));
	}
	const UMilSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UMilSmokeSubsystem>();
	Pool.Step(DeltaSeconds, Smoke ? Smoke->GetWindVelocity() : FVector::ZeroVector);
	for (int32 k = ActiveLights.Num() - 1; k >= 0; --k)
	{
		ActiveLights[k].Age += DeltaSeconds;
		if (ActiveLights[k].Age >= ActiveLights[k].Seconds)
		{
			ActiveLights.RemoveAtSwap(k);
		}
	}
	if (!EnsureActor())
	{
		return;
	}
	FVector Camera = FVector::ZeroVector;
	GetCameraLocation(Camera);
	Actor->Render(Pool.GetParticles(), Camera);
	// Lichter: die staerksten (nach Abstand gewichtet) bekommen eine Lichtquelle
	TArray<AMilFxActor::FLightSlot> Slots;
	TArray<int32> Order;
	for (int32 k = 0; k < ActiveLights.Num(); ++k) { Order.Add(k); }
	auto Weight = [&](int32 k)
	{
		const FLight& L = ActiveLights[k];
		return L.Intensity * (1.f - L.Age / L.Seconds) / FMath::Max(1.0, FVector::Dist(Camera, L.Location) / 1000.0);
	};
	Order.Sort([&](int32 A, int32 B) { return Weight(A) > Weight(B); });
	for (int32 k = 0; k < Order.Num() && Slots.Num() < AMilFxActor::MaxLights; ++k)
	{
		const FLight& L = ActiveLights[Order[k]];
		const float Fade = 1.f - L.Age / L.Seconds;
		Slots.Add({ L.Location, L.Color, L.Intensity * Fade * Fade, L.Radius });
	}
	Actor->RenderLights(Slots);
}
