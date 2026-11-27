#include "MilGroundMarksSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/Actor.h"
#include "MilCombatSubsystem.h"
#include "MilCover.h"
#include "MilCoverSubsystem.h"
#include "MilSimLog.h"
#include "MilSurfaceSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldSubsystem.h"

static TAutoConsoleVariable<int32> CVarMilCraters(TEXT("MilSim.GroundMarks.Craters"), 1,
	TEXT("ZG-M3: grosse Einschlaege hinterlassen Krater mit Deckung und Bremswirkung (1) bzw. nur einen Fleck (0)"));

namespace
{
	const TCHAR* MeshPaths[4] = {
		TEXT("/Game/MilSim/Art/Ground/SM_Crater.SM_Crater"),
		TEXT("/Game/MilSim/Art/Ground/SM_Scorch.SM_Scorch"),
		TEXT("/Game/MilSim/Art/Ground/SM_TrackMark.SM_TrackMark"),
		TEXT("/Game/MilSim/Art/Ground/SM_TireMark.SM_TireMark"),
	};

	FIntPoint CellOf(const FVector& At, float Cell)
	{
		return FIntPoint(FMath::FloorToInt(At.X / Cell), FMath::FloorToInt(At.Y / Cell));
	}
}

bool UMilGroundMarksSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilGroundMarksSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (UMilCombatSubsystem* Combat = InWorld.GetSubsystem<UMilCombatSubsystem>(); Combat && !bBound)
	{
		Combat->OnExplosion.AddWeakLambda(this, [this](const FVector& Location, float Radius) { HandleExplosion(Location, Radius); });
		bBound = true;
	}
}

void UMilGroundMarksSubsystem::Deinitialize()
{
	for (TArray<FMilGroundMark>& List : Marks)
	{
		List.Reset();
	}
	Craters.Reset();
	CraterGrid.Reset();
	Super::Deinitialize();
}

float UMilGroundMarksSubsystem::GroundHeight(const FVector& At) const
{
	const UMilWorldSubsystem* Worlds = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	if (Worlds && Worlds->HasRelief())
	{
		return Worlds->GetHeightAt(At, At.Z);
	}
	// ohne Hoehenfeld (Testkarten mit Bodenplatte): Boden unter dem Punkt suchen
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilGroundMark), false);
	if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 100.f), At - FVector(0.f, 0.f, 100000.f), ECC_WorldStatic, Params))
	{
		return static_cast<float>(Hit.ImpactPoint.Z);
	}
	return At.Z;
}

EMilGroundMarkKind UMilGroundMarksSubsystem::HandleExplosion(const FVector& Location, float BlastRadius)
{
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	if (UMilSurfaceSubsystem* Surfaces = GetWorld() ? GetWorld()->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
		Surfaces && Water.IsValid() && Surfaces->GetSurfaceAt(Location) == Water)
	{
		return EMilGroundMarkKind::Num;
	}
	const float Ground = GroundHeight(Location);
	if (FMath::Abs(Location.Z - Ground) > 500.f)
	{
		return EMilGroundMarkKind::Num;	// Luftdetonation bzw. im Gebaeude: keine Spur am Boden
	}
	FMilGroundMark Mark;
	Mark.Location = FVector(Location.X, Location.Y, Ground);
	// Drehung fest aus dem Ort (nur Bild), damit nicht alle Krater gleich liegen
	Mark.Yaw = static_cast<float>(GetTypeHash(FIntPoint(FMath::RoundToInt(Location.X), FMath::RoundToInt(Location.Y))) % 360u);
	if (BlastRadius >= LargeBlastRadius && CVarMilCraters.GetValueOnGameThread() != 0)
	{
		Mark.Kind = EMilGroundMarkKind::Crater;
		const float R = CraterRadius(BlastRadius);
		Mark.Size = FVector2D(R, R);
		AddCrater(Mark.Location, R, true);
	}
	else
	{
		Mark.Kind = EMilGroundMarkKind::Scorch;
		const float R = ScorchRadius(BlastRadius);
		Mark.Size = FVector2D(R, R);
	}
	AddMark(Mark);
	return Mark.Kind;
}

void UMilGroundMarksSubsystem::AddCrater(const FVector& Location, float Radius, bool bAddCover)
{
	const int32 Index = Craters.Add(FVector4f(Location.X, Location.Y, Location.Z, Radius));
	// in alle Zellen, die der Krater beruehrt
	const FIntPoint Min = CellOf(Location - FVector(Radius), GridCell);
	const FIntPoint Max = CellOf(Location + FVector(Radius), GridCell);
	for (int32 X = Min.X; X <= Max.X; ++X)
	{
		for (int32 Y = Min.Y; Y <= Max.Y; ++Y)
		{
			CraterGrid.Add(FIntPoint(X, Y), Index);
		}
	}
	if (!bAddCover)
	{
		return;
	}
	// Deckung: vier Punkte am Innenhang, je nach aussen geschuetzt (der Rand deckt), liegend
	if (UMilCoverSubsystem* Cover = GetWorld() ? GetWorld()->GetSubsystem<UMilCoverSubsystem>() : nullptr)
	{
		TArray<FMilCoverPoint> Points;
		for (int32 k = 0; k < 4; ++k)
		{
			const FVector Out = FRotator(0.f, 90.f * k, 0.f).Vector();
			FMilCoverPoint& Point = Points.AddDefaulted_GetRef();
			Point.Location = Location + Out * Radius * 0.45f;
			Point.ProtectDirection = Out;
			Point.Height = EMilCoverHeight::Low;
			Point.Exposure = 0.35f;	// PLATZHALTER: liegend in der Mulde, Kopf und Waffe ueber dem Rand
			Point.FireArc = 80.f;
		}
		Cover->AddPoints(Points, true);
	}
}

bool UMilGroundMarksSubsystem::IsInCrater(const FVector& Location) const
{
	TArray<int32, TInlineAllocator<8>> Found;
	CraterGrid.MultiFind(CellOf(Location, GridCell), Found);
	for (const int32 Index : Found)
	{
		const FVector4f& C = Craters[Index];
		if (FVector2D::DistSquared(FVector2D(Location), FVector2D(C.X, C.Y)) <= FMath::Square(C.W))
		{
			return true;
		}
	}
	return false;
}

float UMilGroundMarksSubsystem::CraterSpeedFactor(const FVector& Location, bool bTracked) const
{
	if (Craters.IsEmpty())
	{
		return 1.f;
	}
	// PLATZHALTER: Kette kommt besser durch die Mulde als Raeder
	return IsInCrater(Location) ? (bTracked ? 0.7f : 0.45f) : 1.f;
}

bool UMilGroundMarksSubsystem::EnsureVisuals()
{
	if (Holder)
	{
		return true;
	}
	if (bVisualsTried || !GetWorld())
	{
		return false;
	}
	bVisualsTried = true;
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Holder = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Holder)
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Holder, TEXT("Root"));
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();
	for (int32 k = 0; k < 4; ++k)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, MeshPaths[k], nullptr, LOAD_NoWarn | LOAD_Quiet);
		UE_CLOG(!Mesh, LogMilSim, Warning, TEXT("Bodenspur fehlt: %s (build_ground_marks.py, import_ground_marks.py)"), MeshPaths[k]);
		UInstancedStaticMeshComponent* Set = NewObject<UInstancedStaticMeshComponent>(Holder);
		Set->SetStaticMesh(Mesh);
		Set->SetMobility(EComponentMobility::Movable);
		Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Set->SetCanEverAffectNavigation(false);
		Set->CastShadow = k == static_cast<int32>(EMilGroundMarkKind::Crater);	// nur der Kraterrand wirft Schatten
		Set->SetCullDistances(0, k >= 2 ? 60000 : 150000);	// Spuren nur aus der Naehe
		Set->SetupAttachment(Root);
		Set->RegisterComponent();
		Instances.Add(Set);
	}
	return true;
}

FTransform UMilGroundMarksSubsystem::MarkTransform(const FMilGroundMark& Mark) const
{
	// auf das Gelaende gelegt: Neigung aus dem Hoehenfeld
	FVector Normal = FVector::UpVector;
	const UMilWorldSubsystem* Worlds = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	if (Worlds && Worlds->HasRelief())
	{
		const float D = 150.f;
		const FVector& P = Mark.Location;
		const float DX = Worlds->GetHeightAt(P + FVector(D, 0.f, 0.f), P.Z) - Worlds->GetHeightAt(P - FVector(D, 0.f, 0.f), P.Z);
		const float DY = Worlds->GetHeightAt(P + FVector(0.f, D, 0.f), P.Z) - Worlds->GetHeightAt(P - FVector(0.f, D, 0.f), P.Z);
		Normal = FVector(-DX / (2.f * D), -DY / (2.f * D), 1.f).GetSafeNormal();
	}
	const FVector Forward = FRotator(0.f, Mark.Yaw, 0.f).Vector();
	const FQuat Rotation = FRotationMatrix::MakeFromZX(Normal, Forward).ToQuat();
	const bool bRound = Mark.Kind == EMilGroundMarkKind::Crater || Mark.Kind == EMilGroundMarkKind::Scorch;
	const FVector Scale = bRound ? FVector(Mark.Size.X / 100.f, Mark.Size.X / 100.f, Mark.Kind == EMilGroundMarkKind::Crater ? Mark.Size.X / 150.f : 1.f)
		: FVector(Mark.Size.X / 100.f, Mark.Size.Y / 100.f, 1.f);
	return FTransform(Rotation, Mark.Location + Normal * 2.f, Scale);
}

int32 UMilGroundMarksSubsystem::AddMark(const FMilGroundMark& Mark)
{
	const int32 Kind = static_cast<int32>(Mark.Kind);
	TArray<FMilGroundMark>& List = Marks[Kind];
	int32 Slot;
	bool bReplace = false;
	if (List.Num() < MaxMarks[Kind])
	{
		Slot = List.Add(Mark);
	}
	else
	{
		Slot = Next[Kind];
		List[Slot] = Mark;
		Next[Kind] = (Next[Kind] + 1) % MaxMarks[Kind];
		bReplace = true;
	}
	if (EnsureVisuals() && Instances.IsValidIndex(Kind) && Instances[Kind] && Instances[Kind]->GetStaticMesh())
	{
		UInstancedStaticMeshComponent* Set = Instances[Kind];
		const FTransform T = MarkTransform(Mark);
		if (bReplace && Slot < Set->GetInstanceCount())
		{
			Set->UpdateInstanceTransform(Slot, T, true, true, true);
		}
		else
		{
			Set->AddInstance(T, true);
		}
	}
	return Slot;
}

int32 UMilGroundMarksSubsystem::NumInstances(EMilGroundMarkKind Kind) const
{
	const int32 K = static_cast<int32>(Kind);
	return Instances.IsValidIndex(K) && Instances[K] ? Instances[K]->GetInstanceCount() : 0;
}

void UMilGroundMarksSubsystem::UpdateTracks()
{
	const UMilVehicleSubsystem* Vehicles = GetWorld() ? GetWorld()->GetSubsystem<UMilVehicleSubsystem>() : nullptr;
	UMilSurfaceSubsystem* Surfaces = GetWorld() ? GetWorld()->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
	if (!Vehicles)
	{
		return;
	}
	static const FGameplayTag Road = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Road"), false);
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	const FMilVehicleStore& Store = Vehicles->GetStore();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[i];
		const FMilVehicleState& State = Store.GetStates()[i];
		if (!Definition || Definition->Category != EMilVehicleCategory::Land || State.bDestroyed || State.Carrier.IsValid())
		{
			continue;
		}
		const FMilVehicleId Id = Store.GetIdentities()[i].Id;
		const FVector At = Store.GetTransforms()[i].Location;
		FVector* Last = LastTrack.Find(Id);
		if (!Last)
		{
			LastTrack.Add(Id, At);
			continue;
		}
		const float Distance = static_cast<float>(FVector::Dist2D(*Last, At));
		if (Distance < TrackStepCm)
		{
			continue;
		}
		const FVector From = *Last;
		*Last = At;
		if (Distance > TrackStepCm * 6.f)
		{
			continue;	// Sprung (Aufsetzen, Laden): keine Spur ueber die Luecke
		}
		const FVector Mid = (From + At) * 0.5f;
		const FGameplayTag Surface = Surfaces ? Surfaces->GetSurfaceAt(Mid) : FGameplayTag();
		if ((Road.IsValid() && Surface == Road) || (Water.IsValid() && Surface == Water))
		{
			continue;
		}
		FMilGroundMark Mark;
		Mark.Kind = Definition->Movement.bTracked ? EMilGroundMarkKind::Track : EMilGroundMarkKind::Tire;
		Mark.Location = FVector(Mid.X, Mid.Y, GroundHeight(Mid));
		Mark.Yaw = FRotator((At - From).Rotation()).Yaw;
		Mark.Size = FVector2D(Distance + 10.f, Definition->Dimensions.Y * 0.95f);
		AddMark(Mark);
	}
}

void UMilGroundMarksSubsystem::Tick(float DeltaTime)
{
	TrackTimer += DeltaTime;
	if (TrackTimer >= 0.1f)
	{
		TrackTimer = 0.f;
		UpdateTracks();
	}
}

void UMilGroundMarksSubsystem::CaptureState(FMilSavedGroundMarks& Out) const
{
	Out.Marks.Reset();
	for (const TArray<FMilGroundMark>& List : Marks)
	{
		Out.Marks.Append(List);
	}
}

void UMilGroundMarksSubsystem::RestoreState(const FMilSavedGroundMarks& In)
{
	for (int32 k = 0; k < 4; ++k)
	{
		Marks[k].Reset();
		Next[k] = 0;
		if (Instances.IsValidIndex(k) && Instances[k])
		{
			Instances[k]->ClearInstances();
		}
	}
	Craters.Reset();
	CraterGrid.Reset();
	LastTrack.Reset();
	for (const FMilGroundMark& Mark : In.Marks)
	{
		if (Mark.Kind == EMilGroundMarkKind::Crater)
		{
			AddCrater(Mark.Location, Mark.Size.X, true);
		}
		if (Mark.Kind != EMilGroundMarkKind::Num)
		{
			AddMark(Mark);
		}
	}
}
