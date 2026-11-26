#include "MilVehicleRepresentation.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DecalComponent.h"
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
#include "MilForceCatalog.h"
#include "MilRealData.h"
#include "MilSceneLookSubsystem.h"
#include "MilSimLog.h"
#include "MilVehicleMovementSubsystem.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMeshSocket.h"
#include "MilVehicleModel.h"
#include "MilPerceptionSubsystem.h"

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

	// FM-1: Vorlagenmaterial und Anstrich (Nation des realen Modells, sonst allgemein)
	UMaterialInterface* LookMaterial = nullptr;
	FMilCamouflage Camouflage;
	UMilVehicleRepresentationSubsystem* Representation = GetWorld() ? GetWorld()->GetSubsystem<UMilVehicleRepresentationSubsystem>() : nullptr;
	bLookMaterial = Representation && Representation->ResolveLook(Definition, LookMaterial, Camouflage);

	// FM-3: echtes Modell, wenn der Katalog eines fuehrt (nur mit dem Vorlagenmaterial - das Modell bringt dessen
	// Instanz mit Detailkarte mit); sonst der zusammengesetzte Platzhalter
	const FMilVehicleModel* ModelEntry = bLookMaterial && Representation ? Representation->ResolveModel(Definition) : nullptr;
	UStaticMesh* HullMesh = ModelEntry ? ModelEntry->Hull.LoadSynchronous() : nullptr;
	UE_CLOG(ModelEntry && !HullMesh, LogMilSimVisual, Warning, TEXT("Fahrzeugmodell laedt nicht (%s) - Platzhalter."), *ModelEntry->Hull.ToString());
	if (HullMesh)
	{
		BuildModel(*ModelEntry, HullMesh, Definition, Visual);
	}
	else
	{
		BuildPlaceholder(Visual, Definition, Size, Color, LookMaterial);
	}

	// FM-1: Anstrich, Abrieb, Ausgangsverschmutzung. Die Wanne (Gruppen mit eigener Farbe) traegt den Anstrich, das
	// Abzeichen in Fraktionsfarbe bleibt einfarbig.
	if (bLookMaterial)
	{
		const FMilVehicleLookParams& Look = GetDefault<UMilSimSettings>()->VehicleLook;
		const bool bCamo = Camouflage.IsSet();
		PlaceholderBody->SetScalarParameterByOwnColor(TEXT("CamoAmount"), bCamo ? 1.f : 0.f, 0.f);
		if (!bCamo)
		{
			for (UMaterialInstanceDynamic* Material : PartMaterials)
			{
				Material->SetScalarParameterValue(TEXT("CamoAmount"), 0.f);
			}
		}
		for (int32 c = 0; c < 4; ++c)
		{
			SetLookVector(*FString::Printf(TEXT("CamoColor%d"), c), MilSim::VehicleLook::CamoColor(Camouflage, c, TurretColor));
		}
		SetLookScalar(TEXT("CamoScale"), Camouflage.Scale);
		if (UTexture2D* Pattern = Camouflage.Pattern.LoadSynchronous())
		{
			PlaceholderBody->SetTextureParameter(TEXT("CamoPattern"), Pattern);
			for (UMaterialInstanceDynamic* Material : PartMaterials)
			{
				Material->SetTextureParameterValue(TEXT("CamoPattern"), Pattern);
			}
		}
		SetLookScalar(TEXT("VehicleHeight"), FMath::Max(Size.Z, 100.f));
		SetLookScalar(TEXT("EdgeWear"), Look.EdgeWear);
		SetLookVector(TEXT("DirtColor"), Look.DirtColor);
		SetLookScalar(TEXT("Burn"), 0.f);
		AppliedDirt = -1.f;
		SetDirt(Look.StartDirt);
	}
#if WITH_EDITOR
	SetActorLabel(FString::Printf(TEXT("Vehicle_%s"), *VehicleId.ToString()));
#endif
}

void AMilVehicleRepresentationActor::BuildPlaceholder(UMilVisualSubsystem* Visual, const UMilVehicleDefinition& Definition,
	const FVector& Size, const FLinearColor& Color, UMaterialInterface* LookMaterial)
{
	// GR-M3: Rumpf und Aufbau aus mehreren Grundkoerpern, wenn der Satz Teile fuehrt. Der Quader in
	// Body bleibt dann als KOLLISIONSKOERPER bestehen und wird nur unsichtbar - Auswahl und
	// Klick-Trace bleiben damit genau wie vor GR-M3.
	PlaceholderBody->SetCastShadows(true);
	if (bLookMaterial)
	{
		PlaceholderBody->SetMaterialOverride(LookMaterial);
	}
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
			if (bLookMaterial)
			{
				Turret->SetMaterial(0, LookMaterial);
			}
			if (UMaterialInstanceDynamic* TurretMaterial = Turret->CreateDynamicMaterialInstance(0))
			{
				TurretMaterial->SetVectorParameterValue(TEXT("Color"), TurretColor * 0.95f);
				// Der Turm traegt den Anstrich der Wanne
				TurretMaterial->SetScalarParameterValue(TEXT("CamoAmount"), 1.f);
				PartMaterials.Add(TurretMaterial);
			}
		}
		Turrets.Add(Turret);
		if (bLookMaterial)
		{
			Barrel->SetMaterial(0, LookMaterial);
		}
		if (UMaterialInstanceDynamic* Material = Barrel->CreateDynamicMaterialInstance(0))
		{
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.08f, 0.08f));
			// Rohr: dunkel, ohne Anstrich, aber mit Schmutz und Brand wie der Rest
			Material->SetScalarParameterValue(TEXT("CamoAmount"), 0.f);
			PartMaterials.Add(Material);
		}
		Barrels.Add(Barrel);
	}
}

UStaticMeshComponent* AMilVehicleRepresentationActor::AddModelPart(UStaticMesh* Mesh, const TCHAR* Name)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, Name);
	Part->SetStaticMesh(Mesh);
	Part->SetupAttachment(GetRootComponent());
	// Keine Kollision: Auswahl und Klick-Trace bleiben am unsichtbaren Quader (Body), wie beim Platzhalter
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetCanEverAffectNavigation(false);
	Part->SetGenerateOverlapEvents(false);
	Part->SetCastShadow(true);
	Part->RegisterComponent();
	// Werkstoffplatz 0 = Lack (Instanz von M_MilVehicle mit Detailkarte) -> eigene dynamische Instanz fuer Anstrich,
	// Schmutz und Brand; Platz 1 = Glas bleibt unberuehrt
	if (UMaterialInstanceDynamic* Material = Part->CreateDynamicMaterialInstance(0))
	{
		Material->SetVectorParameterValue(TEXT("Color"), TurretColor);
		Material->SetScalarParameterValue(TEXT("CamoAmount"), 1.f);
		PartMaterials.Add(Material);
	}
	return Part;
}

void AMilVehicleRepresentationActor::BuildModel(const FMilVehicleModel& Entry, UStaticMesh* HullMesh, const UMilVehicleDefinition& Definition,
	UMilVisualSubsystem* Visual)
{
	// Der Quader bleibt als Kollisionskoerper (Auswahl), wird aber nicht gezeichnet
	Body->SetVisibility(false);
	ModelHull = AddModelPart(HullMesh, TEXT("ModelHull"));
	ModelHull->SetRelativeLocation(FVector(0.f, 0.f, Entry.ZOffset));
	for (int32 i = 0; i < Definition.WeaponStations.Num(); ++i)
	{
		UStaticMesh* StationMesh = Entry.Stations.IsValidIndex(i) ? Entry.Stations[i].LoadSynchronous() : nullptr;
		UStaticMeshComponent* Station = nullptr;
		if (StationMesh)
		{
			Station = AddModelPart(StationMesh, *FString::Printf(TEXT("ModelStation%d"), i));
			const UStaticMeshSocket* Pivot = HullMesh->FindSocket(FMilVehicleModel::TurretSocket(i));
			UE_CLOG(!Pivot, LogMilSimVisual, Warning, TEXT("Modell %s: Socket %s fehlt - Station %d am Ursprung."),
				*HullMesh->GetName(), *FMilVehicleModel::TurretSocket(i).ToString(), i);
			Station->SetRelativeLocation((Pivot ? Pivot->RelativeLocation : FVector::ZeroVector) + FVector(0.f, 0.f, Entry.ZOffset));
		}
		Turrets.Add(Station);
		Barrels.Add(nullptr);
		// Hoehenrichtteil (Rohr) am Stationsteil im Socket Elevation_<i>
		UStaticMesh* ElevationMesh = Station && Entry.Elevations.IsValidIndex(i) ? Entry.Elevations[i].LoadSynchronous() : nullptr;
		UStaticMeshComponent* Elevation = nullptr;
		if (ElevationMesh)
		{
			Elevation = AddModelPart(ElevationMesh, *FString::Printf(TEXT("ModelElevation%d"), i));
			Elevation->AttachToComponent(Station, FAttachmentTransformRules::KeepRelativeTransform);
			const UStaticMeshSocket* Trunnion = StationMesh->FindSocket(FMilVehicleModel::ElevationSocket(i));
			UE_CLOG(!Trunnion, LogMilSimVisual, Warning, TEXT("Modell %s: Socket %s fehlt - Rohr am Drehpunkt."),
				*StationMesh->GetName(), *FMilVehicleModel::ElevationSocket(i).ToString());
			Elevation->SetRelativeLocation(Trunnion ? Trunnion->RelativeLocation : FVector::ZeroVector);
		}
		Elevations.Add(Elevation);
	}
	// Rotor (Hubschrauber) im Socket "Rotor"
	if (UStaticMesh* RotorMesh = Entry.Rotor.LoadSynchronous())
	{
		const UStaticMeshSocket* Hub = HullMesh->FindSocket(FMilVehicleModel::RotorSocket());
		UE_CLOG(!Hub, LogMilSimVisual, Warning, TEXT("Modell %s: Socket Rotor fehlt - Rotor am Ursprung."), *HullMesh->GetName());
		ModelRotor = AddModelPart(RotorMesh, TEXT("ModelRotor"));
		ModelRotor->SetRelativeLocation((Hub ? Hub->RelativeLocation : FVector::ZeroVector) + FVector(0.f, 0.f, Entry.ZOffset));
		// Kapitel NR: Tandemrotor - nur wenn das Modell den Socket Rotor_1 hat
		if (const UStaticMeshSocket* Hub2 = HullMesh->FindSocket(FMilVehicleModel::SecondRotorSocket()))
		{
			ModelRotor2 = AddModelPart(RotorMesh, TEXT("ModelRotor2"));
			ModelRotor2->SetRelativeLocation(Hub2->RelativeLocation + FVector(0.f, 0.f, Entry.ZOffset));
		}
	}
	// Eigener Anstrich (Schiffe, Flugzeuge): kein Tarnmuster, feste Farbe
	if (Entry.PaintColor.A > 0.f)
	{
		for (UMaterialInstanceDynamic* Material : PartMaterials)
		{
			Material->SetScalarParameterValue(TEXT("CamoAmount"), 0.f);
			Material->SetVectorParameterValue(TEXT("Color"), Entry.PaintColor);
		}
		bOwnPaint = true;
	}
	// Spieltest 2026-11-14: Erkennungszeichen in Fraktionsfarbe als Decal, von oben auf das Heck projiziert - es liegt auf der
	// Oberflaeche des Modells (vorher schwebte eine flache Platte in Turmdrehpunkt- bzw. Dachhoehe ueber dem Aufbau).
	// Der Projektionsquader reicht nur ueber das obere Drittel, damit weder Boden noch Raeder etwas abbekommen.
	if (UMaterialInterface* Marker = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MilSim/Materials/M_MilFactionMarker.M_MilFactionMarker")))
	{
		const FBox Bounds = HullMesh->GetBoundingBox();
		const float Height = static_cast<float>(Bounds.Max.Z - Bounds.Min.Z);
		const float Depth = FMath::Max(Height * 0.35f, 40.f);
		const float Size = FMath::Clamp(static_cast<float>(Bounds.Max.Y - Bounds.Min.Y) * 0.22f, 25.f, 45.f);
		FactionDecal = NewObject<UDecalComponent>(this, TEXT("FactionDecal"));
		FactionDecal->SetupAttachment(GetRootComponent());
		FactionDecal->DecalSize = FVector(Depth * 0.5f, Size, Size);
		// Decal projiziert entlang seiner X-Achse: nach unten drehen
		FactionDecal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		FactionDecal->SetRelativeLocation(FVector(Bounds.Min.X * 0.55f, 0.f, Bounds.Max.Z - Depth * 0.5f + Entry.ZOffset));
		FLinearColor FactionColor = FLinearColor::Blue;
		if (BodyMaterial)
		{
			BodyMaterial->GetVectorParameterValue(TEXT("Color"), FactionColor);
		}
		if (UMaterialInstanceDynamic* MarkerMaterial = UMaterialInstanceDynamic::Create(Marker, this))
		{
			MarkerMaterial->SetVectorParameterValue(TEXT("Color"), FactionColor);
			FactionDecal->SetDecalMaterial(MarkerMaterial);
		}
		FactionDecal->RegisterComponent();
	}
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

void AMilVehicleRepresentationActor::SetStationPitch(int32 Station, float Pitch)
{
	if (Elevations.IsValidIndex(Station) && Elevations[Station])
	{
		Elevations[Station]->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
	}
}

void AMilVehicleRepresentationActor::UpdateRotor(float DeltaSeconds)
{
	if (!ModelRotor || CurrentBurn > 0.5f || DeltaSeconds <= 0.f)
	{
		return;
	}
	// Zwei Umdrehungen je Sekunde: schnell genug fuer den Eindruck, langsam genug gegen Flimmern bei 60 Bildern/s
	RotorAngle = FMath::Fmod(RotorAngle + 720.f * DeltaSeconds, 360.f);
	ModelRotor->SetRelativeRotation(FRotator(0.f, RotorAngle, 0.f));
	if (ModelRotor2)
	{
		// gegenlaeufig, um ein halbes Blattintervall (drei Blaetter: 60 Grad) versetzt, damit sich die Blaetter nicht treffen
		ModelRotor2->SetRelativeRotation(FRotator(0.f, 60.f - RotorAngle, 0.f));
	}
}

void AMilVehicleRepresentationActor::SetLookScalar(FName Name, float Value)
{
	PlaceholderBody->SetScalarParameter(Name, Value);
	for (UMaterialInstanceDynamic* Material : PartMaterials)
	{
		Material->SetScalarParameterValue(Name, Value);
	}
}

void AMilVehicleRepresentationActor::SetLookVector(FName Name, const FLinearColor& Value)
{
	PlaceholderBody->SetVectorParameter(Name, Value);
	for (UMaterialInstanceDynamic* Material : PartMaterials)
	{
		Material->SetVectorParameterValue(Name, Value);
	}
}

void AMilVehicleRepresentationActor::SetDirt(float Dirt, float ApplyThreshold)
{
	if (!bLookMaterial)
	{
		return;
	}
	CurrentDirt = FMath::Clamp(Dirt, 0.f, 1.f);
	// Kleinschritte sammeln: der Wert lebt im Actor, das Material bekommt ihn erst ab einer merklichen Aenderung
	// (und immer an den Grenzen 0 und 1, damit "ganz sauber" und "ganz verschmutzt" wirklich ankommen)
	const bool bEdge = (CurrentDirt <= 0.f || CurrentDirt >= 1.f) && CurrentDirt != AppliedDirt;
	if (FMath::Abs(CurrentDirt - AppliedDirt) >= FMath::Max(ApplyThreshold, 1e-4f) || bEdge)
	{
		AppliedDirt = CurrentDirt;
		SetLookScalar(TEXT("Dirt"), AppliedDirt);
	}
}

void AMilVehicleRepresentationActor::SetDestroyed(bool bDestroyed)
{
	// FM-1: mit dem Vorlagenmaterial ist "zerstoert" ein ausgebrannter Werkstoff (Russ, verbrannter Lack) statt einer
	// Toenung; der Zustand wird nur bei einer Aenderung an die Materialien gegeben.
	if (bLookMaterial)
	{
		const float Burn = bDestroyed ? 1.f : 0.f;
		if (Burn != CurrentBurn)
		{
			CurrentBurn = Burn;
			SetLookScalar(TEXT("Burn"), Burn);
		}
		return;
	}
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
	// TA-Rest: Gegner erst ab "erkannt" darstellen; Wracks bleiben sichtbar (sie bewegen sich nicht mehr)
	const UMilPerceptionSubsystem* Perception = GetWorld() ? GetWorld()->GetSubsystem<UMilPerceptionSubsystem>() : nullptr;
	const FGameplayTag Viewer = Perception ? Perception->GetViewerFaction() : FGameplayTag();
	const UMilSceneLookSubsystem* Look = GetWorld() ? GetWorld()->GetSubsystem<UMilSceneLookSubsystem>() : nullptr;
	const bool bThermalView = Look && Look->IsThermalView();	// NA-Rest
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const TObjectPtr<AMilVehicleRepresentationActor>* Found = Actors.Find(Store.GetIdentities()[i].Id);
		if (!Found || !*Found)
		{
			continue;
		}
		const bool bShow = !Viewer.IsValid() || Store.GetStates()[i].bDestroyed
			|| Perception->ShowVehicleModel(Viewer, Store.GetIdentities()[i].Faction, Store.GetIdentities()[i].Id);
		if ((*Found)->IsHidden() == bShow)
		{
			(*Found)->SetActorHiddenInGame(!bShow);
		}
		if (!bShow)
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
			(*Found)->SetStationPitch(s, Runtime.Stations[s].Pitch);
		}
		(*Found)->SetDestroyed(Store.GetStates()[i].bDestroyed);
		// NA-Rest: im Waermebild nach der Waermesignatur hell (Stencil); nur bei Aenderung setzen
		const int32 Stencil = bThermalView ? UMilSceneLookSubsystem::VehicleStencil(Store.GetStates()[i].Heat, Store.GetStates()[i].bDestroyed) : 0;
		if ((*Found)->AppliedThermalStencil != Stencil)
		{
			(*Found)->AppliedThermalStencil = Stencil;
			UMilSceneLookSubsystem::ApplyThermalStencil(static_cast<AActor*>(Found->Get()), Stencil);
		}
		if (const UWorld* World = GetWorld())
		{
			(*Found)->UpdateRotor(World->GetDeltaSeconds());
		}
	}
	if (const UWorld* World = GetWorld())
	{
		UpdateLook(World->GetDeltaSeconds());
	}
}

void UMilVehicleRepresentationSubsystem::UpdateLook(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.f || !VehicleSubsystem)
	{
		return;
	}
	const FMilVehicleLookParams& Params = GetDefault<UMilSimSettings>()->VehicleLook;
	const UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	const UMilSceneLookSubsystem* Scene = GetWorld()->GetSubsystem<UMilSceneLookSubsystem>();
	const float Wetness = Scene && Scene->IsActive() ? Scene->GetState().Wetness : 0.f;
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const TObjectPtr<AMilVehicleRepresentationActor>* Found = Actors.Find(Store.GetIdentities()[i].Id);
		AMilVehicleRepresentationActor* Actor = Found ? Found->Get() : nullptr;
		if (!Actor || !Actor->UsesLookMaterial() || Store.GetStates()[i].bDestroyed)
		{
			continue;
		}
		const FGameplayTag Surface = Movement ? Movement->GetSurface(i) : FGameplayTag();
		const float Dirt = MilSim::VehicleLook::UpdateDirt(Params, Actor->GetDirt(), Surface, Store.GetMotions()[i].Speed, Wetness, DeltaSeconds);
		// Erst ab einer merklichen Aenderung an die Materialien (sonst je Bild ein Aufruf je Gruppe)
		Actor->SetDirt(Dirt, Params.ApplyThreshold);
	}
}

bool UMilVehicleRepresentationSubsystem::ResolveLook(const UMilVehicleDefinition& Definition, UMaterialInterface*& OutMaterial,
	FMilCamouflage& OutCamouflage)
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	if (!bLookResolved)
	{
		bLookResolved = true;
		LookMaterial = Settings->VehicleMaterial.IsNull() ? nullptr : Settings->VehicleMaterial.LoadSynchronous();
		UE_CLOG(!Settings->VehicleMaterial.IsNull() && !LookMaterial, LogMilSimVisual, Warning,
			TEXT("Fahrzeugmaterial laedt nicht (%s) - Fahrzeuge bleiben einfache Platzhalter."), *Settings->VehicleMaterial.ToString());
	}
	if (!LookMaterial)
	{
		return false;
	}
	OutMaterial = LookMaterial;
	OutCamouflage = Settings->DefaultCamouflage;
	if (Definition.Real.Nation.IsValid())
	{
		if (!bNationsLoaded)
		{
			bNationsLoaded = true;
			TArray<const UMilNationDefinition*> Nations;
			UMilForceCatalog::FindNations(Nations);
			for (const UMilNationDefinition* Nation : Nations)
			{
				if (Nation && Nation->Camouflage.IsSet())
				{
					NationCamouflage.Add(Nation->Nation, Nation->Camouflage);
				}
			}
		}
		if (const FMilCamouflage* Own = NationCamouflage.Find(Definition.Real.Nation))
		{
			OutCamouflage = *Own;
		}
	}
	return true;
}

const FMilVehicleModel* UMilVehicleRepresentationSubsystem::ResolveModel(const UMilVehicleDefinition& Definition)
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	if (!Settings->bUseVehicleModels)
	{
		return nullptr;
	}
	if (!bModelsResolved)
	{
		bModelsResolved = true;
		ModelCatalog = Settings->VehicleModels.IsNull() ? nullptr : Settings->VehicleModels.LoadSynchronous();
	}
	return ModelCatalog ? ModelCatalog->Find(Definition.GetFName()) : nullptr;
}

AMilVehicleRepresentationActor* UMilVehicleRepresentationSubsystem::FindActor(FMilVehicleId Vehicle) const
{
	const TObjectPtr<AMilVehicleRepresentationActor>* Found = Actors.Find(Vehicle);
	return Found ? Found->Get() : nullptr;
}
