#include "MilRtsCameraPawn.h"
#include "MilStructureActor.h"
#include "MilStudioActor.h"
#include "EngineUtils.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "EngineUtils.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "MilRtsCameraMath.h"
#include "MilSimLog.h"

AMilRtsCameraPawn::AMilRtsCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(GetRootComponent());
	SpringArm->bDoCollisionTest = false;
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bEnableCameraLag = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
}

void AMilRtsCameraPawn::BeginPlay()
{
	Super::BeginPlay();
	if (bFitBoundsToLevel)
	{
		// Kartengroesse aus den Navmesh-Volumen (Karten unterschiedlicher Groesse ohne Einstellung je Karte)
		FBox2D LevelBounds(ForceInit);
		for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
		{
			const FBox Box = It->GetComponentsBoundingBox(true);
			LevelBounds += FVector2D(Box.Min);
			LevelBounds += FVector2D(Box.Max);
		}
		// Modellschauen und Fotostudio haben kein Navmesh: die Reihen des Studios gehoeren zur Karte
		for (TActorIterator<AMilStudioActor> It(GetWorld()); It; ++It)
		{
			const FBox2D Content = It->GetContentBounds();
			if (Content.bIsValid)
			{
				LevelBounds += Content;
			}
		}
		if (LevelBounds.bIsValid)
		{
			MovementBounds = LevelBounds.ExpandBy(LevelBoundsMargin);
		}
		UE_LOG(LogMilSim, Log, TEXT("Kamera-Bewegungsbereich: %.0f x %.0f m"), MovementBounds.GetSize().X / 100.f, MovementBounds.GetSize().Y / 100.f);
	}
	Yaw = GetActorRotation().Yaw;
	ResetView();
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
	SnapToGround();
}

void AMilRtsCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateCutaway(DeltaSeconds);

	// Kartenrand-Scrollen
	FVector2D Pan = PendingPan;
	if (bEnableEdgeScroll)
	{
		if (const APlayerController* PC = GetController<APlayerController>())
		{
			float MouseX, MouseY;
			int32 SizeX, SizeY;
			if (PC->GetMousePosition(MouseX, MouseY))
			{
				PC->GetViewportSize(SizeX, SizeY);
				Pan += MilSim::Camera::EdgeScrollInput(FVector2D(MouseX, MouseY), FVector2D(SizeX, SizeY), EdgeScrollMarginPixels);
			}
		}
	}

	// Drehen und Neigen
	Yaw = FRotator::NormalizeAxis(Yaw + PendingRotate * RotateSpeed * DeltaSeconds);
	Pitch = FMath::Clamp(Pitch + PendingTilt * TiltSpeed * DeltaSeconds, MinPitch, MaxPitch);
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
	SpringArm->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));

	// Zoom weich angleichen
	SpringArm->TargetArmLength = FMath::FInterpTo(SpringArm->TargetArmLength, TargetArmLength, DeltaSeconds, ZoomInterpSpeed);

	// Schwenken (Tasten/Rand + Ziehen)
	const float Speed = MilSim::Camera::PanSpeedForArmLength(SpringArm->TargetArmLength, MinArmLength, MaxArmLength, PanSpeedAtMinZoom, PanSpeedAtMaxZoom)
		* (bPendingFastPan ? FastPanMultiplier : 1.f);
	FVector Delta = MilSim::Camera::PanDelta(Pan, Yaw, Speed, DeltaSeconds);
	Delta += MilSim::Camera::PanDelta(PendingDragPan, Yaw, SpringArm->TargetArmLength * DragPanFactor, 1.f);
	if (!Delta.IsNearlyZero())
	{
		SetActorLocation(MilSim::Camera::ClampToBounds(GetActorLocation() + Delta, MovementBounds));
		SnapToGround();
	}

	PendingPan = FVector2D::ZeroVector;
	bPendingFastPan = false;
	PendingDragPan = FVector2D::ZeroVector;
	PendingRotate = 0.f;
	PendingTilt = 0.f;
}

void AMilRtsCameraPawn::AddPanInput(const FVector2D& Axis, bool bFast)
{
	PendingPan += Axis;
	bPendingFastPan |= bFast;
}

void AMilRtsCameraPawn::AddZoomInput(float Notches)
{
	TargetArmLength = MilSim::Camera::ZoomTarget(TargetArmLength, Notches, ZoomStepFraction, MinArmLength, MaxArmLength);
}

void AMilRtsCameraPawn::AddRotateInput(float Axis)
{
	PendingRotate += Axis;
}

void AMilRtsCameraPawn::AddTiltInput(float Axis)
{
	PendingTilt += Axis;
}

void AMilRtsCameraPawn::AddDragInput(const FVector2D& MouseDelta, bool bRotate)
{
	if (bRotate)
	{
		Yaw = FRotator::NormalizeAxis(Yaw + MouseDelta.X * DragRotateFactor);
		Pitch = FMath::Clamp(Pitch + MouseDelta.Y * DragRotateFactor, MinPitch, MaxPitch);
	}
	else
	{
		// Welt folgt der Maus: Ziehen nach rechts schiebt die Kamera nach links
		PendingDragPan += FVector2D(-MouseDelta.X, -MouseDelta.Y);
	}
}

void AMilRtsCameraPawn::ResetView()
{
	Pitch = FMath::Clamp(DefaultPitch, MinPitch, MaxPitch);
	TargetArmLength = FMath::Clamp(DefaultArmLength, MinArmLength, MaxArmLength);
	SpringArm->TargetArmLength = TargetArmLength;
	SpringArm->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
}

void AMilRtsCameraPawn::FocusOn(const FVector& WorldLocation)
{
	SetActorLocation(MilSim::Camera::ClampToBounds(WorldLocation, MovementBounds));
	SnapToGround();
}

void AMilRtsCameraPawn::SetZoomDistance(float ArmLength)
{
	TargetArmLength = FMath::Clamp(ArmLength, MinArmLength, MaxArmLength);
	SpringArm->TargetArmLength = TargetArmLength;
}

void AMilRtsCameraPawn::SetViewAngles(float InYaw, float InPitch)
{
	Yaw = FRotator::NormalizeAxis(InYaw);
	Pitch = FMath::Clamp(InPitch, MinPitch, MaxPitch);
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
	SpringArm->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
}

float AMilRtsCameraPawn::GetCurrentArmLength() const
{
	return SpringArm->TargetArmLength;
}

void AMilRtsCameraPawn::SnapToGround()
{
	// Fokuspunkt auf Bodenhoehe halten. WorldStatic-Trace: Einheiten-Darstellungen reagieren nur auf Visibility.
	const FVector Location = GetActorLocation();
	const FVector Start(Location.X, Location.Y, Location.Z + 100000.f);
	const FVector End(Location.X, Location.Y, Location.Z - 100000.f);
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilCameraGround), false, this);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_WorldStatic, Params))
	{
		SetActorLocation(FVector(Location.X, Location.Y, Hit.ImpactPoint.Z));
	}
}

void AMilRtsCameraPawn::UpdateCutaway(float DeltaSeconds)
{
	CutawayTimer -= DeltaSeconds;
	if (CutawayTimer > 0.f)
	{
		return;
	}
	CutawayTimer = 0.25f;
	TArray<TWeakObjectPtr<AMilStructureActor>> Cut;
	if (CutawayArmLength > 0.f && GetCurrentArmLength() < CutawayArmLength)
	{
		// Schnittansicht 2.0 (S-M5): stufenweise. Dicht unter der Schwelle faellt nur das Dach, ganz nah bleibt
		// nur das Erdgeschoss stehen - dazwischen wird Geschoss fuer Geschoss abgetragen.
		const float Span = FMath::Max(CutawayArmLength - MinArmLength, 1.f);
		const float Near = FMath::Clamp((CutawayArmLength - GetCurrentArmLength()) / Span, 0.f, 1.f);
		const FVector Focus = GetActorLocation();
		for (TActorIterator<AMilStructureActor> It(GetWorld()); It; ++It)
		{
			if (FVector::DistSquared2D(It->GetActorLocation(), Focus) < FMath::Square(CutawayRadius))
			{
				const int32 Floors = It->GetFloors();
				if (Floors <= 0)
				{
					// FW-M5: eingegrabene Bauwerke (Bunker, Kampfstand, Unterstand) - Decke erst in der naeheren Haelfte ab,
					// damit man sie beim Heranzoomen noch geschlossen sieht
					It->SetCutawayFloors(Near >= 0.5f ? 0 : -1);
					Cut.Add(*It);
					continue;
				}
				const int32 Visible = FMath::Clamp(FMath::RoundToInt((1.f - Near) * FMath::Max(Floors - 1, 0)), 0, FMath::Max(Floors - 1, 0));
				It->SetCutawayFloors(Visible);
				Cut.Add(*It);
			}
		}
	}
	for (const TWeakObjectPtr<AMilStructureActor>& Actor : CutActors)
	{
		if (Actor.IsValid() && !Cut.Contains(Actor))
		{
			Actor->SetCutawayFloors(-1);
		}
	}
	CutActors = MoveTemp(Cut);
}
