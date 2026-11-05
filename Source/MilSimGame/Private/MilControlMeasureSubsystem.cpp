#include "MilControlMeasureSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"

namespace
{
	FLinearColor MeasureColor(EMilControlMeasureType Type)
	{
		switch (Type)
		{
		case EMilControlMeasureType::PhaseLine: return FLinearColor(1.f, 0.6f, 0.05f);
		case EMilControlMeasureType::Boundary: return FLinearColor(0.05f, 0.05f, 0.05f);
		case EMilControlMeasureType::Objective: return FLinearColor(0.9f, 0.1f, 0.1f);
		case EMilControlMeasureType::Assembly: return FLinearColor(0.1f, 0.7f, 0.2f);
		default: return FLinearColor(0.2f, 0.4f, 1.f);
		}
	}
}

AMilControlMeasureActor::AMilControlMeasureActor()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Segments = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Segments"));
	Segments->SetupAttachment(RootComponent);
	// GR-M2: Mesh in Show() statt im Konstruktor
	Segments->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Segments->SetCanEverAffectNavigation(false);
	Segments->SetCastShadow(false);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(RootComponent);
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(600.f);
	Label->SetRelativeRotation(FRotator(90.f, 180.f, 0.f)); // flach, von oben lesbar
}

void AMilControlMeasureActor::Show(const FMilControlMeasure& Measure)
{
	// GR-M2: Darstellung ueber den Austauschpunkt
	if (UWorld* W = GetWorld())
	{
		if (UMilVisualSubsystem* Visual = W->GetSubsystem<UMilVisualSubsystem>())
		{
			Visual->ApplyTo(Segments, MilSimTags::Visual_ControlMeasure);
		}
	}
	TArray<FVector2D> Outline;
	MilSim::ControlMeasures::Outline(Measure, Outline);
	const FVector2D Origin = MilSim::ControlMeasures::Center(Measure);
	SetActorLocation(FVector(Origin, 60.f));
	Segments->ClearInstances();
	for (int32 k = 1; k < Outline.Num(); ++k)
	{
		const FVector2D A = Outline[k - 1] - Origin, B = Outline[k] - Origin;
		const FVector2D Mid = (A + B) * 0.5f;
		const float Length = static_cast<float>(FVector2D::Distance(A, B));
		const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X));
		Segments->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), FVector(Mid, 0.f), FVector(Length / 100.f, 0.6f, 0.15f)));
	}
	const FLinearColor Color = MeasureColor(Measure.Type);
	Segments->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color.R, Color.G, Color.B));
	Label->SetText(FText::FromString(Measure.Name));
	Label->SetTextRenderColor(Color.ToFColor(true));
	const FVector2D LabelAt = Outline.IsEmpty() ? FVector2D::ZeroVector : Outline[0] - Origin;
	Label->SetRelativeLocation(FVector(LabelAt, 100.f));
}

bool UMilControlMeasureSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

int32 UMilControlMeasureSubsystem::Add(EMilControlMeasureType Type, const FGameplayTag& Faction, TConstArrayView<FVector2D> Points, float Size, const FString& Name)
{
	if (Points.Num() < MilSim::ControlMeasures::RequiredPoints(Type))
	{
		return 0;
	}
	FMilControlMeasure& Measure = Measures.AddDefaulted_GetRef();
	Measure.Id = NextId++;
	Measure.Type = Type;
	Measure.Faction = Faction;
	// Linien und Pfeile duerfen Zwischenpunkte haben (ST-M7), Kreise nur ihren Mittelpunkt
	const int32 Keep = MilSim::ControlMeasures::RequiredPoints(Type) >= 2
		? Points.Num() : MilSim::ControlMeasures::RequiredPoints(Type);
	Measure.Points = TArray<FVector2D>(Points.GetData(), Keep);
	Measure.Size = Size >= 0.f ? Size : MilSim::ControlMeasures::DefaultSize(Type);
	Measure.Name = Name.IsEmpty() ? MilSim::ControlMeasures::DefaultName(Type, ++Counters.FindOrAdd(static_cast<uint8>(Type))) : Name;
	UpdateActor(Measure);
	UE_LOG(LogMilSim, Log, TEXT("Steuerungsmittel %d: %s (%s)"), Measure.Id, *Measure.Name, *Faction.ToString());
	const int32 Id = Measure.Id;
	OnChanged.Broadcast(Id);
	return Id;
}

bool UMilControlMeasureSubsystem::Remove(int32 Id)
{
	const int32 Index = Measures.IndexOfByPredicate([Id](const FMilControlMeasure& M) { return M.Id == Id; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	UE_LOG(LogMilSim, Log, TEXT("Steuerungsmittel %d (%s) geloescht"), Id, *Measures[Index].Name);
	Measures.RemoveAt(Index);
	if (TObjectPtr<AMilControlMeasureActor>* Actor = Actors.Find(Id))
	{
		if (*Actor)
		{
			(*Actor)->Destroy();
		}
		Actors.Remove(Id);
	}
	OnChanged.Broadcast(Id);
	return true;
}

bool UMilControlMeasureSubsystem::SetPoints(int32 Id, TConstArrayView<FVector2D> Points)
{
	FMilControlMeasure* Measure = Measures.FindByPredicate([Id](const FMilControlMeasure& M) { return M.Id == Id; });
	if (!Measure || Points.Num() < MilSim::ControlMeasures::RequiredPoints(Measure->Type))
	{
		return false;
	}
	Measure->Points = TArray<FVector2D>(Points.GetData(), Points.Num());
	UpdateActor(*Measure);
	OnChanged.Broadcast(Id);
	return true;
}

bool UMilControlMeasureSubsystem::Move(int32 Id, const FVector2D& Delta)
{
	FMilControlMeasure* Measure = Measures.FindByPredicate([Id](const FMilControlMeasure& M) { return M.Id == Id; });
	if (!Measure)
	{
		return false;
	}
	for (FVector2D& Point : Measure->Points)
	{
		Point += Delta;
	}
	UpdateActor(*Measure);
	OnChanged.Broadcast(Id);
	return true;
}

bool UMilControlMeasureSubsystem::SetSize(int32 Id, float Size)
{
	FMilControlMeasure* Measure = Measures.FindByPredicate([Id](const FMilControlMeasure& M) { return M.Id == Id; });
	if (!Measure)
	{
		return false;
	}
	Measure->Size = FMath::Max(500.f, Size);
	UpdateActor(*Measure);
	OnChanged.Broadcast(Id);
	return true;
}

const FMilControlMeasure* UMilControlMeasureSubsystem::Find(int32 Id) const
{
	return Measures.FindByPredicate([Id](const FMilControlMeasure& M) { return M.Id == Id; });
}

int32 UMilControlMeasureSubsystem::FindNearest(const FVector2D& Location, const FGameplayTag& Faction, float MaxDistance, TOptional<EMilControlMeasureType> Type) const
{
	int32 Best = 0;
	float BestDistance = MaxDistance;
	for (const FMilControlMeasure& Measure : Measures)
	{
		if (Measure.Faction != Faction || (Type.IsSet() && Measure.Type != Type.GetValue()))
		{
			continue;
		}
		const float Distance = MilSim::ControlMeasures::Distance(Measure, Location);
		if (Distance <= BestDistance)
		{
			Best = Measure.Id;
			BestDistance = Distance;
		}
	}
	return Best;
}

void UMilControlMeasureSubsystem::UpdateActor(const FMilControlMeasure& Measure)
{
	// nur die eigene Fraktion sieht ihre Planung
	if (Measure.Faction != GetDefault<UMilSimSettings>()->DefaultPlayerFaction)
	{
		return;
	}
	TObjectPtr<AMilControlMeasureActor>& Actor = Actors.FindOrAdd(Measure.Id);
	if (!Actor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Actor = GetWorld()->SpawnActor<AMilControlMeasureActor>(AMilControlMeasureActor::StaticClass(), FTransform::Identity, Params);
	}
	if (Actor)
	{
		Actor->Show(Measure);
	}
}
