#include "MilDepotActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "MilLogisticsSubsystem.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"

AMilDepotActor::AMilDepotActor()
{
	// Kein Takt: Beschriftung bei Einnahme ueber das Ereignis des Logistiksystems
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// GR-M2: Mesh in BeginPlay statt im Konstruktor
	Mesh->SetRelativeScale3D(FVector(3.f, 2.f, 1.5f)); // PLATZHALTER: Kistenstapel
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Mesh);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetWorldSize(120.f);
}

void AMilDepotActor::BeginPlay()
{
	Super::BeginPlay();
	// GR-M2: Darstellung ueber den Austauschpunkt
	if (UMilVisualSubsystem* Visual = GetWorld()->GetSubsystem<UMilVisualSubsystem>())
	{
		const FMilVisualResult Result = Visual->ApplyTo(Mesh, MilSimTags::Visual_Depot);
		// Kapitel FM: echtes Modell (Container, Kisten, Faesser) in Originalgroesse, Ursprung am Boden - die
		// Wuerfel-Skalierung gilt nur fuer den Platzhalter; die Beschriftung steht ueber dem Modell
		if (Result.Mesh && !Result.bPlaceholder)
		{
			Mesh->SetRelativeScale3D(FVector::OneVector);
			Label->SetRelativeLocation(FVector(0.f, 0.f, Result.Mesh->GetBoundingBox().Max.Z + 150.f));
		}
	}
	if (UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>())
	{
		FMilDepotState Depot;
		Depot.Name = DepotName;
		Depot.Faction = Faction;
		Depot.Location = GetActorLocation();
		Depot.Radius = Radius;
		Depot.CapacityKg = CapacityKg;
		for (const FMilInventoryItem& Item : StartStock)
		{
			Depot.Stock.Add(Item.Supply, Item.Amount);
		}
		Depot.Actor = this;
		DepotIndex = Logistics->RegisterDepot(Depot);
		Logistics->OnDepotCaptured.AddUObject(this, &AMilDepotActor::OnCaptured);
	}
	UpdateLabel();
}

void AMilDepotActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UMilLogisticsSubsystem* Logistics = GetWorld() ? GetWorld()->GetSubsystem<UMilLogisticsSubsystem>() : nullptr)
	{
		Logistics->OnDepotCaptured.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AMilDepotActor::OnCaptured(int32 Depot, const FGameplayTag& OldFaction, const FGameplayTag& NewFaction)
{
	if (Depot == DepotIndex)
	{
		UpdateLabel();
	}
}

void AMilDepotActor::UpdateLabel()
{
	const UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>();
	const FMilDepotState* Depot = Logistics && Logistics->GetDepots().IsValidIndex(DepotIndex) ? &Logistics->GetDepots()[DepotIndex] : nullptr;
	FString FactionName = (Depot ? Depot->Faction : Faction).ToString();
	int32 Dot;
	if (FactionName.FindLastChar(TEXT('.'), Dot))
	{
		FactionName = FactionName.Mid(Dot + 1);
	}
	Label->SetText(FText::FromString(FString::Printf(TEXT("%s (%s)"), *(Depot ? Depot->Name : DepotName), *FactionName)));
	Label->SetTextRenderColor(FactionName == TEXT("Blue") ? FColor(80, 160, 255) : FColor(255, 90, 80));
}
