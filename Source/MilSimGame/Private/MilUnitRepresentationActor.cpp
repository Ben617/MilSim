#include "MilUnitRepresentationActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "MilAnimCatalog.h"
#include "MilSoldierAnimInstance.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilUnitDefinition.h"
#include "MilGameplayTags.h"
#include "MilVisualSubsystem.h"
#include "Engine/World.h"
#include "MilPlaceholderBodyComponent.h"
#include "MilSimSettings.h"
#include "MilVisual.h"

AMilUnitRepresentationActor::AMilUnitRepresentationActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	// GR-M2: Das Mesh kommt nicht mehr aus dem Konstruktor (dort gibt es keine Welt und damit kein
	// UMilVisualSubsystem), sondern in InitializeRepresentation - also bevor der Actor sichtbar wird.

	// GR-M3: Traeger des zusammengesetzten Platzhalters. Die Komponente selbst zeichnet nichts;
	// sie baut ihre Instanzkomponenten erst, wenn der Satz Teile fuehrt.
	PlaceholderBody = CreateDefaultSubobject<UMilPlaceholderBodyComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(Root);

	// FM-6: Figur (unsichtbar, bis ein Modell vorliegt); keine Kollision - Auswahl ueber Body
	Figure = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Figure"));
	Figure->SetupAttachment(Root);
	Figure->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Figure->SetCanEverAffectNavigation(false);
	Figure->SetGenerateOverlapEvents(false);
	Figure->SetVisibility(false);

	// Kapitel AN: Figur mit Skelett; Pose nur berechnen, wenn sie gezeichnet wird
	Skeleton = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Skeleton"));
	Skeleton->SetupAttachment(Root);
	Skeleton->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Skeleton->SetCanEverAffectNavigation(false);
	Skeleton->SetGenerateOverlapEvents(false);
	Skeleton->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	// AN-M6: kleine Figuren seltener rechnen (Engine-Update-Raten-Optimierung), feste Grenzen statt Grenzen je Bild
	Skeleton->bEnableUpdateRateOptimizations = true;
	Skeleton->bComponentUseFixedSkelBounds = true;
	Skeleton->SetVisibility(false);

	// Nur Abfragen (Klick-Trace ueber Visibility), keine Physik, kein Einfluss auf Navigation
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Body->SetCanEverAffectNavigation(false);
	Body->SetGenerateOverlapEvents(false);
}

void AMilUnitRepresentationActor::InitializeRepresentation(FMilUnitId InUnitId, const FMilUnitStats& Stats, const FLinearColor& Color)
{
	UnitId = InUnitId;

	// GR-M2: Darstellung ueber den Austauschpunkt. Vor UpdateBodyShape, weil die Skalierung sich
	// auf das Mesh bezieht, und vor dem dynamischen Material, das vom Mesh-Material abgeleitet wird.
	if (UWorld* W = GetWorld())
	{
		if (UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>())
		{
			Visual->ApplyTo(Body, MilSimTags::Visual_Soldier);

			// FM-6: Figuren je Haltung. Body behaelt den Platzhalter-Zylinder als Klickkoerper (das Modell hat keine
			// Kollision), wird aber nicht gezeichnet; der Teilekoerper entfaellt.
			UStaticMesh* Figures[3] = { nullptr, nullptr, nullptr };
			bFigures = ResolveFigures(Visual, EMilRepresentationLevel::Actor, Figures);
			for (int32 k = 0; k < 3; ++k)
			{
				FigureMeshes[k] = Figures[k];
			}
			if (bFigures)
			{
				Body->SetStaticMesh(Visual->GetPlaceholderMesh(EMilPlaceholderShape::Cylinder));
				Body->SetVisibility(false);
				Figure->SetStaticMesh(FigureMeshes[0]);
				Figure->SetVisibility(true);
				FigureMaterial = Figure->CreateDynamicMaterialInstance(0);
			}

			// Kapitel AN: Figur mit Skelett, wenn der Bewegungskatalog eine liefert (sonst bleibt die statische Figur)
			const UMilAnimCatalog* Anim = bFigures ? GetDefault<UMilSimSettings>()->AnimCatalog.LoadSynchronous() : nullptr;
			USkeletalMesh* SkeletalMesh = Anim ? Anim->Mesh.LoadSynchronous() : nullptr;
			if (SkeletalMesh)
			{
				if (!bSkeleton)
				{
					Skeleton->SetSkeletalMesh(SkeletalMesh);
					Skeleton->SetAnimInstanceClass(UMilSoldierAnimInstance::StaticClass());
					SkeletonMaterial = Skeleton->CreateDynamicMaterialInstance(0);
					bSkeleton = true;
				}
				Skeleton->SetVisibility(true);
				Skeleton->SetComponentTickEnabled(true);
				Figure->SetVisibility(false);
				bSkeletonActive = true;
				FrameMesh = nullptr;
				if (UMilSoldierAnimInstance* Instance = GetSoldierAnim())
				{
					Instance->ResetBlend();
				}
			}

			// GR-M3: Silhouette aus mehreren Grundkoerpern, wenn der Satz Teile fuehrt.
			// Der Zylinder in Body bleibt dann als KOLLISIONSKOERPER bestehen und wird nur
			// unsichtbar - so bleiben Auswahl und Klick-Trace genau wie vor GR-M3.
			if (!bFigures && PlaceholderBody->Build(Visual, MilSimTags::Visual_Soldier,
				FVector(Stats.Radius * 2.f, Stats.Radius * 2.f, BodyHeight)))
			{
				Body->SetVisibility(false);
			}
		}
	}

	// Basiszylinder: 100 cm Durchmesser, 100 cm Hoehe, Pivot in der Mitte -> Unterkante auf Actor-Ursprung
	StandingRadius = Stats.Radius;
	UpdateBodyShape(BodyHeight, false);

	if (!BodyMaterial)
	{
		BodyMaterial = Body->CreateDynamicMaterialInstance(0);
	}
	BaseColor = Color;
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
	if (PlaceholderBody && PlaceholderBody->IsBuilt())
	{
		PlaceholderBody->SetBaseColor(Color);
	}
	if (FigureMaterial)
	{
		FigureMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
	if (SkeletonMaterial)
	{
		SkeletonMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}

#if WITH_EDITOR
	SetActorLabel(FString::Printf(TEXT("Unit_%s"), *UnitId.ToString()));
#endif
}

bool AMilUnitRepresentationActor::ResolveFigures(UMilVisualSubsystem* Visual, EMilRepresentationLevel Level, UStaticMesh* OutMeshes[3])
{
	OutMeshes[0] = OutMeshes[1] = OutMeshes[2] = nullptr;
	if (!Visual || !GetDefault<UMilSimSettings>()->bUseSoldierFigures)
	{
		return false;
	}
	const FGameplayTag Keys[3] = { MilSimTags::Visual_Soldier, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Visual.SoldierKneel"), false),
		FGameplayTag::RequestGameplayTag(TEXT("MilSim.Visual.SoldierProne"), false) };
	for (int32 k = 0; k < 3; ++k)
	{
		if (!Keys[k].IsValid())
		{
			return false;
		}
		const FMilVisualResult Result = Visual->Resolve(Keys[k], Level);
		if (!Result.Mesh || Result.bPlaceholder)
		{
			return false;
		}
		OutMeshes[k] = Result.Mesh;
	}
	return true;
}

uint8 AMilUnitRepresentationActor::FigureClass(const FGameplayTag& Posture, bool bDown)
{
	return (bDown || Posture == MilSimTags::Posture_Prone) ? 2 : Posture == MilSimTags::Posture_Kneeling ? 1 : 0;
}

FLinearColor AMilUnitRepresentationActor::ConditionColor(const FGameplayTag& Condition) const
{
	return Condition == MilSimTags::Condition_Dead ? FLinearColor(0.15f, 0.15f, 0.15f)
		: Condition == MilSimTags::Condition_Incapacitated ? BaseColor * 0.35f
		: Condition == MilSimTags::Condition_Captured ? FLinearColor::LerpUsingHSV(BaseColor, FLinearColor::White, 0.7f)
		: BaseColor;
}

void AMilUnitRepresentationActor::SetCondition(const FGameplayTag& Condition)
{
	ShownCondition = Condition;
	if (FigureMaterial)
	{
		FigureMaterial->SetVectorParameterValue(TEXT("Color"), ConditionColor(Condition));
	}
	if (SkeletonMaterial)
	{
		SkeletonMaterial->SetVectorParameterValue(TEXT("Color"), ConditionColor(Condition));
	}
	const bool bDown = Condition == MilSimTags::Condition_Incapacitated || Condition == MilSimTags::Condition_Dead;
	if (bDown)
	{
		UpdateBodyShape(BodyHeight, true);
	}
	if (BodyMaterial)
	{
		const FLinearColor Color = Condition == MilSimTags::Condition_Dead ? FLinearColor(0.15f, 0.15f, 0.15f)
			: Condition == MilSimTags::Condition_Incapacitated ? BaseColor * 0.35f
			: Condition == MilSimTags::Condition_Captured ? FLinearColor::LerpUsingHSV(BaseColor, FLinearColor::White, 0.7f) // gefangen (N-M6): blass
			: BaseColor;
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
	// Der Zustand ist eine TOENUNG, keine Farbe (Korrektur 2026-11-05). Vorher setzte er die
	// Grundfarbe und faerbte damit den ganzen Koerper um - der Soldat war durchgehend blau bzw. rot.
	// Als Toenung bleibt der Koerper olivgruen, wird aber als Ganzes dunkel (gefallen, verwundet)
	// oder blass (gefangen), und das Fraktionsabzeichen behaelt seine Farbe.
	if (PlaceholderBody && PlaceholderBody->IsBuilt())
	{
		const FLinearColor Tint = ShownCondition == MilSimTags::Condition_Dead ? FLinearColor(0.2f, 0.2f, 0.2f)
			: ShownCondition == MilSimTags::Condition_Incapacitated ? FLinearColor(0.45f, 0.4f, 0.4f)
			: ShownCondition == MilSimTags::Condition_Captured ? FLinearColor(1.7f, 1.7f, 1.8f)
			: FLinearColor::White;
		PlaceholderBody->SetTint(Tint);
	}
}

void AMilUnitRepresentationActor::SetPosture(const FGameplayTag& Posture, float Height, bool bLying)
{
	ShownPosture = Posture;
	const bool bDown = ShownCondition == MilSimTags::Condition_Incapacitated || ShownCondition == MilSimTags::Condition_Dead;
	if (!bDown)
	{
		UpdateBodyShape(bLying ? BodyHeight : Height, bLying);
	}
}

void AMilUnitRepresentationActor::UpdateBodyShape(float Height, bool bLying)
{
	// GR-M3: Der zusammengesetzte Koerper folgt derselben Haltungsregel - die Teile liegen im
	// Einheitsrahmen, also genuegt die Gesamtgroesse. Liegend wird der ganze Koerper gekippt,
	// nicht jedes Teil einzeln: sonst muesste der Satz die Haltung kennen.
	if (PlaceholderBody && PlaceholderBody->IsBuilt())
	{
		const float Width = StandingRadius * 2.f;
		PlaceholderBody->SetOverallSize(FVector(Width, Width, Height));
		if (bLying)
		{
			PlaceholderBody->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
			PlaceholderBody->SetRelativeLocation(FVector(0.f, 0.f, StandingRadius));
		}
		else
		{
			PlaceholderBody->SetRelativeRotation(FRotator::ZeroRotator);
			PlaceholderBody->SetRelativeLocation(FVector::ZeroVector);
		}
	}

	// FM-6: Figur der Haltung (die Hoehe der Haltung waehlt kniend; der Zylinder darunter bleibt Klickkoerper)
	if (bFigures && (!bSkeleton || !bSkeletonActive) && !FrameMesh)
	{
		const uint8 Class = bLying ? 2 : Height < BodyHeight * 0.8f ? 1 : 0;
		if (FigureMeshes[Class] && Figure->GetStaticMesh() != FigureMeshes[Class])
		{
			Figure->SetStaticMesh(FigureMeshes[Class]);
		}
	}

	// Basiszylinder: 100 cm Durchmesser, 100 cm Hoehe, Pivot in der Mitte
	const float Diameter = StandingRadius * 2.f;
	Body->SetRelativeScale3D(FVector(Diameter / 100.f, Diameter / 100.f, Height / 100.f));
	if (bLying)
	{
		// Um die Querachse gekippt, Laenge entlang der Blickrichtung, Mitte auf Koerperradius
		Body->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		Body->SetRelativeLocation(FVector(0.f, 0.f, StandingRadius));
	}
	else
	{
		Body->SetRelativeRotation(FRotator::ZeroRotator);
		Body->SetRelativeLocation(FVector(0.f, 0.f, Height * 0.5f));
	}
}

UMilSoldierAnimInstance* AMilUnitRepresentationActor::GetSoldierAnim() const
{
	return bSkeleton ? Cast<UMilSoldierAnimInstance>(Skeleton->GetAnimInstance()) : nullptr;
}

void AMilUnitRepresentationActor::DriveAnimation(const MilSim::Anim::FTrack& Track, float DeltaSeconds, const UMilAnimCatalog& Catalog,
	const FMilAnimParams& Params)
{
	if (UMilSoldierAnimInstance* Instance = GetSoldierAnim())
	{
		Instance->Drive(Track, DeltaSeconds, Catalog, Params);
	}
}

void AMilUnitRepresentationActor::SetSkeletonActive(bool bActive, UStaticMesh* InFrameMesh)
{
	if (!bSkeleton)
	{
		return;
	}
	if (bActive != bSkeletonActive)
	{
		bSkeletonActive = bActive;
		Skeleton->SetVisibility(bActive);
		Skeleton->SetComponentTickEnabled(bActive);
		Figure->SetVisibility(!bActive);
		if (bActive)
		{
			if (UMilSoldierAnimInstance* Instance = GetSoldierAnim())
			{
				Instance->ResetBlend();
			}
		}
		else if (!FigureMaterial)
		{
			FigureMaterial = Figure->CreateDynamicMaterialInstance(0);
			if (FigureMaterial)
			{
				FigureMaterial->SetVectorParameterValue(TEXT("Color"), ConditionColor(ShownCondition));
			}
		}
	}
	if (!bActive)
	{
		FrameMesh = InFrameMesh;
		UStaticMesh* Mesh = InFrameMesh;
		if (!Mesh)
		{
			const bool bDown = ShownCondition == MilSimTags::Condition_Incapacitated || ShownCondition == MilSimTags::Condition_Dead;
			Mesh = FigureMeshes[FigureClass(ShownPosture, bDown)];
		}
		if (Mesh && Figure->GetStaticMesh() != Mesh)
		{
			Figure->SetStaticMesh(Mesh);
		}
	}
}

bool AMilUnitRepresentationActor::GetMuzzleLocation(FVector& OutLocation) const
{
	static const FName Muzzle(TEXT("muzzle"));
	if (!IsSkeletonActive() || IsHidden() || Skeleton->GetBoneIndex(Muzzle) == INDEX_NONE)
	{
		return false;
	}
	OutLocation = Skeleton->GetBoneLocation(Muzzle);
	return true;
}
