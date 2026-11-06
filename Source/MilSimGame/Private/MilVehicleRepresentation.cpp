#include "MilVehicleRepresentation.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "MilSimSettings.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilVisualSubsystem.h"
#include "MilGameplayTags.h"
#include "MilPlaceholderBodyComponent.h"

namespace
{
	void ConfigureQueryOnly(UStaticMeshComponent* Mesh)
	{
		// Nur Abfragen (Klick-Trace ueber Visibility), keine Physik, kein Einfluss auf Navigation/Sichtlinien (WorldStatic)
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetGenerateOverlapEvents(false);
	}
}

AMilVehicleRepresentationActor::AMilVehicleRepresentationActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetCanBeDamaged(false);
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	// GR-M2: Mesh in InitializeRepresentation statt im Konstruktor (dort gibt es keine Welt)
	// GR-M3: Traeger des zusammengesetzten Platzhalters (Rumpf und Aufbau)
	PlaceholderBody = CreateDefaultSubobject<UMilPlaceholderBodyComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(Root);
	ConfigureQueryOnly(Body);
}

void AMilVehicleRepresentationActor::InitializeRepresentation(FMilVehicleId InVehicle, const UMilVehicleDefinition& Definition, const FLinearColor& Color)
{
	VehicleId = InVehicle;
	BaseColor = Color;
	// GR-M2: Darstellung ueber den Austauschpunkt, vor Skalierung und dynamischem Material
	UMilVisualSubsystem* Visual = GetWorld() ? GetWorld()->GetSubsystem<UMilVisualSubsystem>() : nullptr;
	if (Visual)
	{
		Visual->ApplyTo(Body, MilSimTags::Visual_Vehicle);
	}
	// Basiswuerfel 100 cm, Pivot in der Mitte -> Unterkante auf den Actor-Ursprung
	const FVector Size = Definition.Dimensions;
	Body->SetRelativeScale3D(Size / 100.f);
	Body->SetRelativeLocation(FVector(0.f, 0.f, Size.Z * 0.5f));
	if (!BodyMaterial)
	{
		BodyMaterial = Body->CreateDynamicMaterialInstance(0);
	}
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}

	// GR-M3: Rumpf und Aufbau aus mehreren Grundkoerpern, wenn der Satz Teile fuehrt. Der Quader in
	// Body bleibt dann als KOLLISIONSKOERPER bestehen und wird nur unsichtbar - Auswahl und
	// Klick-Trace bleiben damit genau wie vor GR-M3.
	if (Visual && PlaceholderBody->Build(Visual, MilSimTags::Visual_Vehicle, Size))
	{
		PlaceholderBody->SetBaseColor(Color);
		Body->SetVisibility(false);
	}

	// Waffenrohre: eigener Schluessel, damit GR-M8 Turm und Rohr getrennt austauschen kann
	UStaticMesh* Cylinder = Visual ? Visual->ResolveMesh(MilSimTags::Visual_VehicleTurret) : nullptr;
	// Turm als ZYLINDER, nicht als Wuerfel (Korrektur 2026-11-05): mit Wanne, Aufbau und Laufwerk aus
	// Quadern sah das Fahrzeug wie ein Kistenstapel aus. Die runde Form bricht das auf und macht die
	// Drehung ausserdem besser erkennbar.
	UStaticMesh* TurretMesh = Visual ? Visual->GetPlaceholderMesh(EMilPlaceholderShape::Cylinder) : nullptr;
	// Farbe der Koerpergruppe (1 = Wanne/Aufbau im Satz); ohne zusammengesetzten Koerper die Fraktionsfarbe
	TurretColor = PlaceholderBody->IsBuilt() ? PlaceholderBody->ResolveGroupColor(1) : Color;
	for (int32 i = 0; i < Definition.WeaponStations.Num(); ++i)
	{
		const FMilWeaponStationDef& Station = Definition.WeaponStations[i];
		UStaticMeshComponent* Barrel = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Barrel%d"), i));
		Barrel->SetStaticMesh(Cylinder);
		Barrel->SetupAttachment(GetRootComponent());
		ConfigureQueryOnly(Barrel);
		// Zylinder liegend (entlang X), 120 cm lang, 10 cm dick, auf Lafettenhoehe
		Barrel->SetRelativeScale3D(FVector(0.1f, 0.1f, 1.2f));
		Barrel->SetRelativeLocation(FVector(0.f, 0.f, Station.MountHeight));
		Barrel->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		Barrel->RegisterComponent();

		// GR-M3: Turmkoerper unter dem Rohr. Vorher schwebte das Rohr frei, die Drehung war kaum
		// zu erkennen. Breite und Tiefe aus der Fahrzeugbreite, damit es zu jedem Typ passt.
		UStaticMeshComponent* Turret = nullptr;
		if (TurretMesh)
		{
			Turret = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Turret%d"), i));
			Turret->SetStaticMesh(TurretMesh);
			Turret->SetupAttachment(GetRootComponent());
			ConfigureQueryOnly(Turret);
			const float TurretWidth = FMath::Max(Size.Y * 0.6f, 60.f);
			const float TurretHeight = FMath::Max(Size.Z * 0.35f, 40.f);
			Turret->SetRelativeScale3D(FVector(TurretWidth * 1.2f, TurretWidth, TurretHeight) / 100.f);
			Turret->SetRelativeLocation(FVector(0.f, 0.f, Station.MountHeight - TurretHeight * 0.4f));
			Turret->RegisterComponent();
			if (UMaterialInstanceDynamic* TurretMaterial = Turret->CreateDynamicMaterialInstance(0))
			{
				TurretMaterial->SetVectorParameterValue(TEXT("Color"), TurretColor * 0.95f);
			}
		}
		Turrets.Add(Turret);
		if (UMaterialInstanceDynamic* Material = Barrel->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.08f, 0.08f));
		}
		Barrels.Add(Barrel);
	}
#if WITH_EDITOR
	SetActorLabel(FString::Printf(TEXT("Vehicle_%s"), *VehicleId.ToString()));
#endif
}

void AMilVehicleRepresentationActor::SetStationYaw(int32 Station, float RelativeYaw)
{
	// GR-M3: der Turm dreht mit dem Rohr
	if (Turrets.IsValidIndex(Station) && Turrets[Station])
	{
		Turrets[Station]->SetRelativeRotation(FRotator(0.f, RelativeYaw, 0.f));
	}
	if (Barrels.IsValidIndex(Station) && Barrels[Station])
	{
		// Lauf um die Lafette drehen: Mitte 60 cm vor der Drehachse
		const FRotator Yaw(0.f, RelativeYaw, 0.f);
		const float Height = Barrels[Station]->GetRelativeLocation().Z;
		Barrels[Station]->SetRelativeLocation(Yaw.RotateVector(FVector(60.f, 0.f, 0.f)) + FVector(0.f, 0.f, Height));
		Barrels[Station]->SetRelativeRotation(FRotator(-90.f, RelativeYaw, 0.f));
	}
}

void AMilVehicleRepresentationActor::SetDestroyed(bool bDestroyed)
{
	const FLinearColor Color = bDestroyed ? FLinearColor(0.1f, 0.1f, 0.1f) : BaseColor;
	if (BodyMaterial)
	{
		BodyMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
	// Zerstoert ist eine TOENUNG (Korrektur 2026-11-05), damit der ausgebrannte Rumpf dunkel wird,
	// ohne die Farben des Satzes zu verlieren - auch der Turm.
	if (PlaceholderBody && PlaceholderBody->IsBuilt())
	{
		PlaceholderBody->SetTint(bDestroyed ? FLinearColor(0.15f, 0.15f, 0.15f) : FLinearColor::White);
	}
	for (UStaticMeshComponent* Turret : Turrets)
	{
		if (UMaterialInstanceDynamic* M = Turret ? Cast<UMaterialInstanceDynamic>(Turret->GetMaterial(0)) : nullptr)
		{
			M->SetVectorParameterValue(TEXT("Color"), TurretColor * (bDestroyed ? 0.15f : 0.95f));
		}
	}
}

bool UMilVehicleRepresentationSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilVehicleRepresentationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	VehicleSubsystem->OnVehicleCreated.AddUObject(this, &UMilVehicleRepresentationSubsystem::HandleVehicleCreated);
	VehicleSubsystem->OnVehicleRemoved.AddUObject(this, &UMilVehicleRepresentationSubsystem::HandleVehicleRemoved);
}

void UMilVehicleRepresentationSubsystem::Deinitialize()
{
	if (VehicleSubsystem)
	{
		VehicleSubsystem->OnVehicleCreated.RemoveAll(this);
		VehicleSubsystem->OnVehicleRemoved.RemoveAll(this);
	}
	Actors.Reset();
	Super::Deinitialize();
}

void UMilVehicleRepresentationSubsystem::HandleVehicleCreated(FMilVehicleId Vehicle)
{
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Definition = Store.FindDefinition(Vehicle);
	const FMilVehicleTransform* Transform = Store.FindTransform(Vehicle);
	if (!Definition || !Transform || !GetWorld())
	{
		return;
	}
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMilVehicleRepresentationActor* Actor = GetWorld()->SpawnActor<AMilVehicleRepresentationActor>(
		AMilVehicleRepresentationActor::StaticClass(), Transform->Location, FRotator(0.f, Transform->Yaw, 0.f), SpawnParams);
	if (Actor)
	{
		Actor->InitializeRepresentation(Vehicle, *Definition, GetDefault<UMilSimSettings>()->GetFactionColor(Store.FindIdentity(Vehicle)->Faction));
		Actors.Add(Vehicle, Actor);
	}
}

void UMilVehicleRepresentationSubsystem::HandleVehicleRemoved(FMilVehicleId Vehicle)
{
	TObjectPtr<AMilVehicleRepresentationActor> Actor;
	if (Actors.RemoveAndCopyValue(Vehicle, Actor) && Actor)
	{
		Actor->Destroy();
	}
}

void UMilVehicleRepresentationSubsystem::UpdateRepresentations(float Alpha)
{
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const TObjectPtr<AMilVehicleRepresentationActor>* Found = Actors.Find(Store.GetIdentities()[i].Id);
		if (!Found || !*Found)
		{
			continue;
		}
		const FMilVehicleTransform& Previous = Store.GetPreviousTransforms().IsValidIndex(i) ? Store.GetPreviousTransforms()[i] : Store.GetTransforms()[i];
		const FMilVehicleTransform& Current = Store.GetTransforms()[i];
		const FVector Location = FMath::Lerp(Previous.Location, Current.Location, Alpha);
		const float Yaw = Previous.Yaw + FMath::FindDeltaAngleDegrees(Previous.Yaw, Current.Yaw) * Alpha;
		(*Found)->SetActorLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f));
		const FMilVehicleRuntime& Runtime = Store.GetRuntimes()[i];
		for (int32 s = 0; s < Runtime.Stations.Num(); ++s)
		{
			(*Found)->SetStationYaw(s, Runtime.Stations[s].Yaw);
		}
		(*Found)->SetDestroyed(Store.GetStates()[i].bDestroyed);
	}
}

AMilVehicleRepresentationActor* UMilVehicleRepresentationSubsystem::FindActor(FMilVehicleId Vehicle) const
{
	const TObjectPtr<AMilVehicleRepresentationActor>* Found = Actors.Find(Vehicle);
	return Found ? Found->Get() : nullptr;
}
