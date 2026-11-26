#include "MilStudioActor.h"

#include "MilRtsCameraPawn.h"
#include "MilSceneLookSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleRepresentation.h"
#include "MilVisualSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "MilVehicleLook.h"
#include "MilVehicleModel.h"
#include "MilStructureActor.h"
#include "MilStructure.h"
#include "Engine/StaticMeshSocket.h"

namespace
{
	// Graukarte: Albedo der drei Felder (linear) - weiss, Mittelgrau, schwarz
	constexpr float CardAlbedo[3] = { 0.9f, 0.18f, 0.04f };
	constexpr float CardFieldSize = 300.f;
	// Lage der Karte vor der Reihe (zur Kamera hin)
	const FVector CardOffset(-1500.f, 0.f, 0.f);
}

AMilStudioActor::AMilStudioActor()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Views = {
		{ TEXT("Naehe 50 m"), 5000.f, -20.f, 35.f },
		{ TEXT("Gefecht 150 m"), 15000.f, -30.f, 35.f },
		{ TEXT("Gefecht 300 m"), 30000.f, -40.f, 35.f },
		// FM-3: Abnahme des Pilotmodells aus der Naehe - so, wie das Spiel es zeichnet (erstes Fahrzeug der ersten
		// Reihe: Modell, drehbare Station, Erkennungszeichen), vorn und hinten
		{ TEXT("Spiel 12 m vorn"), 1200.f, -12.f, 145.f, -1, 0 },
		{ TEXT("Spiel 12 m hinten"), 1200.f, -12.f, -35.f, -1, 0 },
		// Bauwerke: Graben bis Bunker aus 25 m (Mitte der dritten Reihe)
		{ TEXT("Bauwerke 25 m"), 2500.f, -30.f, 145.f, -1, -1, 4 },
		{ TEXT("Bauwerke 25 m rechts"), 2500.f, -30.f, 145.f, -1, -1, 9 },
	};
	// Dritte Reihe: alle Feldbefestigungen und einige Gelaendeobjekte
	for (const TCHAR* Name : { TEXT("Structure_Trench"), TEXT("Structure_Foxhole"), TEXT("Structure_MGNest"), TEXT("Structure_Sandbag"),
		TEXT("Structure_Bunker"), TEXT("Structure_Dugout"), TEXT("Structure_Cave"), TEXT("Structure_VehiclePit"),
		TEXT("Structure_TankTrap"), TEXT("Structure_Wire"), TEXT("Structure_Barricade"), TEXT("Terrain_Checkpoint"),
		TEXT("Terrain_Hedge"), TEXT("Terrain_WallLow"), TEXT("Terrain_RockPile"), TEXT("Terrain_WoodPile"), TEXT("Terrain_Wreck") })
	{
		Structures.Add(TSoftObjectPtr<UMilStructureDefinition>(FSoftObjectPath(
			FString::Printf(TEXT("/Game/MilSim/Data/Structures/DA_%s.DA_%s"), Name, Name))));
	}
	Lights = {
		{ TEXT("Mittag"), 12.f, 0.f, 0.f },
		{ TEXT("Morgen"), 7.f, 0.f, 0.f },
		{ TEXT("Abend"), 20.f, 0.f, 0.f },
		{ TEXT("Regen"), 12.f, 1.f, 0.f },
		{ TEXT("Nebel"), 9.f, 0.f, 0.7f },
		{ TEXT("Nacht"), 1.f, 0.f, 0.f },
	};
}

void AMilStudioActor::BeginPlay()
{
	Super::BeginPlay();
	Build();
}

AMilStudioActor* AMilStudioActor::Find(UWorld* World)
{
	if (World)
	{
		for (TActorIterator<AMilStudioActor> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

FVector AMilStudioActor::GetFocus() const
{
	return GetActorLocation();
}

FBox2D AMilStudioActor::GetContentBounds()
{
	Build();
	FBox Box = GetComponentsBoundingBox(true);
	for (const TObjectPtr<AMilVehicleRepresentationActor>& Vehicle : Spawned)
	{
		if (Vehicle)
		{
			Box += Vehicle->GetComponentsBoundingBox(true);
		}
	}
	return Box.IsValid ? FBox2D(FVector2D(Box.Min), FVector2D(Box.Max)) : FBox2D(ForceInit);
}

FVector AMilStudioActor::GetGreyCardLocation() const
{
	return GetActorTransform().TransformPosition(CardOffset + FVector(0.f, 0.f, 5.f));
}

void AMilStudioActor::Build()
{
	UWorld* World = GetWorld();
	if (bBuilt || !World)
	{
		return;
	}
	bBuilt = true;

	// Fahrzeugreihe: nur Darstellung, ohne Simulation (keine Kennung im Fahrzeugspeicher)
	const FLinearColor Neutral = GetDefault<UMilSimSettings>()->UnknownFactionColor;
	const float Width = Spacing * FMath::Max(Vehicles.Num() - 1, 0);
	for (int32 i = 0; i < Vehicles.Num(); ++i)
	{
		const UMilVehicleDefinition* Definition = Vehicles[i].LoadSynchronous();
		if (!Definition)
		{
			UE_LOG(LogMilSim, Warning, TEXT("Fotostudio: Fahrzeug %d laedt nicht (%s)."), i, *Vehicles[i].ToString());
			continue;
		}
		const FVector Local(0.f, -Width * 0.5f + Spacing * i, 0.f);
		const FTransform Where(GetActorRotation(), GetActorTransform().TransformPosition(Local));
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.ObjectFlags |= RF_Transient;
		AMilVehicleRepresentationActor* Vehicle = World->SpawnActor<AMilVehicleRepresentationActor>(
			AMilVehicleRepresentationActor::StaticClass(), Where, Params);
		if (Vehicle)
		{
			Vehicle->InitializeRepresentation(FMilVehicleId(100000u + i), *Definition, Neutral);
			Spawned.Add(Vehicle);
		}
	}

	// Graukarte: drei flache Felder nebeneinander, waagerecht wie der Boden
	UMilVisualSubsystem* Visual = World->GetSubsystem<UMilVisualSubsystem>();
	UStaticMesh* Cube = Visual ? Visual->GetPlaceholderMesh(EMilPlaceholderShape::Cube) : nullptr;
	UMaterialInterface* Material = Visual ? Visual->GetPlaceholderMaterial() : nullptr;
	for (int32 k = 0; k < 3 && Cube; ++k)
	{
		UStaticMeshComponent* Field = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("GreyCard%d"), k));
		Field->SetStaticMesh(Cube);
		Field->SetupAttachment(GetRootComponent());
		Field->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Field->SetCanEverAffectNavigation(false);
		Field->SetRelativeScale3D(FVector(CardFieldSize, CardFieldSize, 10.f) / 100.f);
		Field->SetRelativeLocation(CardOffset + FVector(0.f, (k - 1) * CardFieldSize, 0.f));
		Field->RegisterComponent();
		if (Material)
		{
			Field->SetMaterial(0, Material);
		}
		if (UMaterialInstanceDynamic* Dynamic = Field->CreateDynamicMaterialInstance(0))
		{
			Dynamic->SetVectorParameterValue(TEXT("Color"), FLinearColor(CardAlbedo[k], CardAlbedo[k], CardAlbedo[k]));
		}
		CardFields.Add(Field);
	}
	// Zweite Reihe: Modelle (FM-2) mit dem Vorlagenmaterial und dem allgemeinen Anstrich
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	UMaterialInterface* LookMaterial = Settings->VehicleMaterial.LoadSynchronous();
	const FMilCamouflage& Camo = Settings->DefaultCamouflage;
	UTexture2D* Pattern = Camo.Pattern.LoadSynchronous();
	const float ModelWidth = Spacing * FMath::Max(Models.Num() - 1, 0);
	for (int32 i = 0; i < Models.Num(); ++i)
	{
		UStaticMesh* Mesh = Models[i].LoadSynchronous();
		if (!Mesh)
		{
			UE_LOG(LogMilSim, Warning, TEXT("Fotostudio: Modell %d laedt nicht (%s)."), i, *Models[i].ToString());
			continue;
		}
		UStaticMeshComponent* Model = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Model%d"), i));
		Model->SetStaticMesh(Mesh);
		Model->SetupAttachment(GetRootComponent());
		Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Model->SetCanEverAffectNavigation(false);
		Model->SetRelativeLocation(FVector(ModelRowOffset, -ModelWidth * 0.5f + Spacing * i, 0.f));
		Model->RegisterComponent();
		if (LookMaterial)
		{
			// Modelle mit eigener Instanz des Fahrzeugmaterials (FM-3: Detailkarte) behalten sie; der Abrieb kommt
			// dann aus der Kantenkarte. Grundkoerper bekommen das Vorlagenmaterial ohne Abrieb.
			UMaterialInterface* Own = Mesh->GetMaterial(0);
			const bool bOwnLook = Own && Own != LookMaterial && Own->GetBaseMaterial() == LookMaterial->GetBaseMaterial();
			if (!bOwnLook)
			{
				Model->SetMaterial(0, LookMaterial);
			}
			if (UMaterialInstanceDynamic* Dynamic = Model->CreateDynamicMaterialInstance(0))
			{
				Dynamic->SetScalarParameterValue(TEXT("CamoAmount"), Camo.IsSet() ? 1.f : 0.f);
				for (int32 c = 0; c < 4; ++c)
				{
					Dynamic->SetVectorParameterValue(*FString::Printf(TEXT("CamoColor%d"), c),
						MilSim::VehicleLook::CamoColor(Camo, c, FLinearColor(0.06f, 0.07f, 0.04f)));
				}
				Dynamic->SetScalarParameterValue(TEXT("CamoScale"), Camo.Scale);
				if (Pattern)
				{
					Dynamic->SetTextureParameterValue(TEXT("CamoPattern"), Pattern);
				}
				Dynamic->SetScalarParameterValue(TEXT("VehicleHeight"), FMath::Max(Mesh->GetBoundingBox().Max.Z, 100.f));
				Dynamic->SetScalarParameterValue(TEXT("Dirt"), Settings->VehicleLook.StartDirt);
				if (!bOwnLook)
				{
					Dynamic->SetScalarParameterValue(TEXT("EdgeWear"), 0.f);	// der Abrieb der Platzhalter passt nicht auf echte Formen
				}
			}
		}
		ModelComponents.Add(Model);

		// FM-3: Stationsteile aus dem Modellkatalog in den Drehpunkt-Sockets der Wanne (gleiche Materialinstanz)
		const UMilVehicleModelCatalog* Catalog = Settings->VehicleModels.IsNull() ? nullptr : Settings->VehicleModels.LoadSynchronous();
		const FMilVehicleModel* Entry = nullptr;
		if (Catalog)
		{
			for (const TPair<FName, FMilVehicleModel>& Pair : Catalog->Models)
			{
				if (Pair.Value.Hull.ToSoftObjectPath() == Models[i].ToSoftObjectPath())
				{
					Entry = &Pair.Value;
					break;
				}
			}
		}
		for (int32 s = 0; Entry && s < Entry->Stations.Num(); ++s)
		{
			UStaticMesh* StationMesh = Entry->Stations[s].LoadSynchronous();
			const UStaticMeshSocket* Pivot = Mesh->FindSocket(FMilVehicleModel::TurretSocket(s));
			if (!StationMesh || !Pivot)
			{
				continue;
			}
			UStaticMeshComponent* Station = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Model%dStation%d"), i, s));
			Station->SetStaticMesh(StationMesh);
			Station->SetupAttachment(Model);
			Station->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Station->SetCanEverAffectNavigation(false);
			Station->SetRelativeLocation(Pivot->RelativeLocation);
			Station->RegisterComponent();
			Station->SetMaterial(0, Model->GetMaterial(0));
		}
		// Rotor (Hubschrauber) im Socket "Rotor" - im Studio steht er still
		if (UStaticMesh* RotorMesh = Entry ? Entry->Rotor.LoadSynchronous() : nullptr)
		{
			if (const UStaticMeshSocket* Hub = Mesh->FindSocket(FMilVehicleModel::RotorSocket()))
			{
				UStaticMeshComponent* Rotor = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Model%dRotor"), i));
				Rotor->SetStaticMesh(RotorMesh);
				Rotor->SetupAttachment(Model);
				Rotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Rotor->SetCanEverAffectNavigation(false);
				Rotor->SetRelativeLocation(Hub->RelativeLocation);
				Rotor->RegisterComponent();
				Rotor->SetMaterial(0, Model->GetMaterial(0));
			}
			// Kapitel NR: Tandemrotor im Socket Rotor_1
			if (const UStaticMeshSocket* Hub2 = Mesh->FindSocket(FMilVehicleModel::SecondRotorSocket()))
			{
				UStaticMeshComponent* Rotor2 = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Model%dRotor2"), i));
				Rotor2->SetStaticMesh(RotorMesh);
				Rotor2->SetupAttachment(Model);
				Rotor2->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Rotor2->SetCanEverAffectNavigation(false);
				Rotor2->SetRelativeLocation(Hub2->RelativeLocation);
				Rotor2->SetRelativeRotation(FRotator(0.f, 60.f, 0.f));
				Rotor2->RegisterComponent();
				Rotor2->SetMaterial(0, Model->GetMaterial(0));
			}
		}
	}
	// Dritte Reihe: Bauwerke (fertig gebaut, ohne Fraktion)
	const float StructureWidth = StructureSpacing * FMath::Max(Structures.Num() - 1, 0);
	for (int32 i = 0; i < Structures.Num(); ++i)
	{
		const UMilStructureDefinition* Definition = Structures[i].LoadSynchronous();
		if (!Definition)
		{
			continue;
		}
		const FVector Local(StructureRowOffset, -StructureWidth * 0.5f + StructureSpacing * i,
			FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f);
		const FTransform Where(GetActorRotation(), GetActorTransform().TransformPosition(Local));
		AMilStructureActor* Structure = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Where,
			nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Structure)
		{
			Structure->Definition = Definition;
			Structure->BuildProgress = 1.f;
			Structure->FinishSpawning(Where);
			SpawnedStructures.Add(Structure);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Fotostudio: %d Fahrzeuge, %d Modelle, Graukarte, %d Blicke, %d Lichtlagen."), Spawned.Num(), ModelComponents.Num(), Views.Num(), Lights.Num());
}

bool AMilStudioActor::ApplyView(int32 Index)
{
	APlayerController* Controller = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	AMilRtsCameraPawn* Camera = Controller ? Cast<AMilRtsCameraPawn>(Controller->GetPawn()) : nullptr;
	if (!Views.IsValidIndex(Index) || !Camera)
	{
		return false;
	}
	const FMilStudioView& View = Views[Index];
	FVector Focus = GetFocus();
	if (SpawnedStructures.IsValidIndex(View.Structure) && SpawnedStructures[View.Structure])
	{
		Focus = SpawnedStructures[View.Structure]->GetActorLocation();
	}
	else if (Spawned.IsValidIndex(View.Vehicle) && Spawned[View.Vehicle])
	{
		Focus = Spawned[View.Vehicle]->GetActorLocation();
	}
	else if (ModelComponents.IsValidIndex(View.Model) && ModelComponents[View.Model])
	{
		Focus = ModelComponents[View.Model]->GetComponentLocation();
	}
	Camera->FocusOn(Focus);
	Camera->SetViewAngles(GetActorRotation().Yaw + View.Yaw, View.Pitch);
	Camera->SetZoomDistance(View.Distance);
	return true;
}

bool AMilStudioActor::ApplyLight(int32 Index)
{
	UMilSceneLookSubsystem* Look = GetWorld() ? GetWorld()->GetSubsystem<UMilSceneLookSubsystem>() : nullptr;
	if (!Lights.IsValidIndex(Index) || !Look || !Look->IsActive())
	{
		return false;
	}
	const FMilStudioLight& Light = Lights[Index];
	Look->SetOverride(Light.HourOfDay, Light.Precipitation, Light.Fog);
	return true;
}

// ------------------------------------------------------------------------------------------------ Konsolenbefehle

static FAutoConsoleCommandWithWorldAndArgs GMilStudioViewCommand(
	TEXT("MilSim.Studio.View"),
	TEXT("Fotostudio: festen Blick waehlen (MilSim.Studio.View <n>, 0 = erster)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AMilStudioActor* Studio = AMilStudioActor::Find(World);
		if (!Studio || Args.Num() < 1 || !Studio->ApplyView(FCString::Atoi(*Args[0])))
		{
			UE_LOG(LogMilSim, Warning, TEXT("Aufruf: MilSim.Studio.View <0..%d> (nur auf der Karte L_FM_Studio im Spiel)"), Studio ? Studio->Views.Num() - 1 : 0);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GMilStudioLightCommand(
	TEXT("MilSim.Studio.Light"),
	TEXT("Fotostudio: Lichtlage waehlen (MilSim.Studio.Light <n>, 0 = Mittag)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AMilStudioActor* Studio = AMilStudioActor::Find(World);
		if (!Studio || Args.Num() < 1 || !Studio->ApplyLight(FCString::Atoi(*Args[0])))
		{
			UE_LOG(LogMilSim, Warning, TEXT("Aufruf: MilSim.Studio.Light <0..%d> (nur auf der Karte L_FM_Studio im Spiel)"), Studio ? Studio->Lights.Num() - 1 : 0);
		}
	}));
