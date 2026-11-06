#include "MilUnitRepresentationActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilUnitDefinition.h"
#include "MilGameplayTags.h"
#include "MilVisualSubsystem.h"
#include "Engine/World.h"
#include "MilPlaceholderBodyComponent.h"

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

			// GR-M3: Silhouette aus mehreren Grundkoerpern, wenn der Satz Teile fuehrt.
			// Der Zylinder in Body bleibt dann als KOLLISIONSKOERPER bestehen und wird nur
			// unsichtbar - so bleiben Auswahl und Klick-Trace genau wie vor GR-M3.
			if (PlaceholderBody->Build(Visual, MilSimTags::Visual_Soldier,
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

#if WITH_EDITOR
	SetActorLabel(FString::Printf(TEXT("Unit_%s"), *UnitId.ToString()));
#endif
}

void AMilUnitRepresentationActor::SetCondition(const FGameplayTag& Condition)
{
	ShownCondition = Condition;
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
