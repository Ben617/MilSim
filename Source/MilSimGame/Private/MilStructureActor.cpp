#include "MilStructureActor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "MilDebrisSubsystem.h"
#include "MilTerrainActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "NavigationSystem.h"
#include "MilNavAreas.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilStructureParts.h"
#include "MilBuildingLayout.h"
#include "MilVisualSubsystem.h"
#include "MilVehicleModel.h"
#include "MilSimSettings.h"
#include "MilGameplayTags.h"
#include "MilFxSubsystem.h"
#include "MilWorldSubsystem.h"
#include "ProceduralMeshComponent.h"

AMilStructureActor::AMilStructureActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	// GR-M2: Alle Meshes dieses Actors kommen aus den Darstellungssaetzen MilSim.Visual.Structure
	// (Huelle, Oeffnungen, Grundriss, Flammen) und MilSim.Visual.StructurePart (Bauteile je
	// Werkstoff), gesetzt in ApplyVisuals aus UpdateMesh. Im Konstruktor gibt es keine Welt.
	// Soldaten stehen im Bauwerk: keine Kollision mit Einheiten/Navigation (Navmesh-Sperren erst bei Sperren, ENG-M4)
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);
	NavBox = CreateDefaultSubobject<UBoxComponent>(TEXT("NavBox"));
	NavBox->SetupAttachment(Mesh);
	NavBox->SetAbsolute(false, false, true); // Groesse unabhaengig von der Mesh-Skalierung
	NavBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NavBox->SetCanEverAffectNavigation(false);
	Openings = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Openings"));
	Openings->SetupAttachment(Mesh);
	Openings->SetAbsolute(false, false, true);
	Openings->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Openings->SetCanEverAffectNavigation(false);
	Openings->SetCastShadow(false);
	// S-M1: je Werkstoff ein Instanzsatz fuer die Bauteile; ebenfalls von Anfang an vorhanden
	for (int32 Index = 0; Index < static_cast<int32>(MilSim::Parts::EMaterial::Count); ++Index)
	{
		UInstancedStaticMeshComponent* Set = CreateDefaultSubobject<UInstancedStaticMeshComponent>(
			*FString::Printf(TEXT("Parts%d"), Index));
		Set->SetupAttachment(Mesh);
		Set->SetAbsolute(false, false, true);	// Groesse unabhaengig von der Skalierung des Quaders
		Set->SetCollisionEnabled(ECollisionEnabled::NoCollision);	// Sicht und Schuss weiterhin ueber den Quader (S-M2)
		Set->SetCanEverAffectNavigation(false);
		PartSets.Add(Set);
	}
	// H2-M4/M6: Grundriss (Schnittansicht) und Flammen von Anfang an (unsichtbar) - Komponenten zur Laufzeit anzumelden stoert das Navmesh
	FloorPlan = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("FloorPlan"));
	Flames = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flames"));
	for (UStaticMeshComponent* Extra : { static_cast<UStaticMeshComponent*>(FloorPlan), Flames.Get() })
	{
		Extra->SetupAttachment(Mesh);
		Extra->SetAbsolute(false, false, true);
		Extra->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Extra->SetCanEverAffectNavigation(false);
		Extra->SetCastShadow(false);
		Extra->SetVisibility(false);
	}
	// Kapitel FM: Modell (von Anfang an vorhanden, unsichtbar - Komponenten zur Laufzeit anzumelden stoert das Navmesh)
	Model = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Model"));
	Model->SetupAttachment(Mesh);
	Model->SetAbsolute(false, false, true);
	Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);	// Sicht und Schuss weiter ueber den Quader
	Model->SetCanEverAffectNavigation(false);
	Model->SetVisibility(false);
	// K7-4: Grabennetz (Weltkoordinaten: Ort, Drehung und Skalierung absolut)
	SliceMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("SliceMesh"));
	SliceMesh->SetupAttachment(Mesh);
	SliceMesh->SetAbsolute(true, true, true);
	SliceMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SliceMesh->SetCanEverAffectNavigation(false);
	SliceMesh->SetVisibility(false);
}

UStaticMesh* AMilStructureActor::FindModel(const TCHAR* Suffix) const
{
	if (!Definition)
	{
		return nullptr;
	}
	// Katalog einmal laden (klein, nur weiche Verweise)
	static TWeakObjectPtr<UMilVehicleModelCatalog> Cached;
	static bool bTried = false;
	if (!bTried || (!Cached.IsValid() && !GetDefault<UMilSimSettings>()->StructureModels.IsNull()))
	{
		bTried = true;
		Cached = GetDefault<UMilSimSettings>()->StructureModels.LoadSynchronous();
	}
	const FName Key = Suffix ? FName(Definition->GetName() + Suffix) : Definition->GetFName();
	const FMilVehicleModel* Entry = Cached.IsValid() ? Cached->Find(Key) : nullptr;
	return Entry ? Entry->Hull.LoadSynchronous() : nullptr;
}

void AMilStructureActor::HideModel()
{
	if (bModelShown)
	{
		Model->SetVisibility(false);
		bModelShown = false;
	}
	SliceMesh->SetVisibility(false);
	UpdateDig(false);
}

void AMilStructureActor::SetTrenchSlice(const FMilTrenchSlice& InSlice)
{
	Slice = InSlice;
	bSliceBuilt = false;
	UpdateMesh();
}

void AMilStructureActor::SetTrenchCover(float CoverA, float CoverB, float DigCoverA, float DigCoverB)
{
	Slice.bCover = true;
	Slice.CoverA = CoverA;
	Slice.CoverB = CoverB;
	Slice.DigCoverA = DigCoverA;
	Slice.DigCoverB = DigCoverB;
	bSliceBuilt = false;
	UpdateMesh();
}

void AMilStructureActor::SetAttachVariant(uint8 Variant)
{
	if (AttachVariant != Variant)
	{
		AttachVariant = Variant;
		UpdateMesh();
	}
}

bool AMilStructureActor::IsSliceShown() const
{
	return SliceMesh && SliceMesh->IsVisible() && SliceTriangles > 0;
}

bool AMilStructureActor::ShowSlice()
{
	AMilTerrainActor* Terrain = AMilTerrainActor::Find(GetWorld());
	const UMilWorldSubsystem* WorldSubsystem = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	if (!Terrain || !Slice.Line.IsValid() || !WorldSubsystem)
	{
		return false;
	}
	if (!bSliceBuilt || SliceVariant != TrenchVariant)
	{
		using namespace MilSim::TrenchMesh;
		TArray<FOpening> Open;
		if (TrenchVariant == 2 || TrenchVariant == 3)
		{
			FOpening& O = Open.AddDefaulted_GetRef();	// FW-M4: Abzweig zum Verbindungsgraben
			O.S = Slice.SCenter;
			O.Side = TrenchVariant == 2 ? 1 : -1;
		}
		// Benutzer 2026-12-01: abzweigende Grabenlinien, soweit ihre Oeffnung in dieses Stueck reicht
		for (const FOpening& Branch : Slice.Line->Branches)
		{
			if (Branch.S + Branch.Half > Slice.S0 && Branch.S - Branch.Half < Slice.S1)
			{
				Open.Add(Branch);
			}
		}
		FMesh Out;
		auto Ground = [WorldSubsystem](const FVector2D& P) { return WorldSubsystem->GetHeightAt(FVector(P, 0.f)); };
		// Bereiche: ganz, bzw. beim Ueberbauen (K7-5) die Teile ausserhalb des Bauwerks
		TArray<TPair<float, float>> Ranges, DigRanges;
		const bool bCovered = TrenchVariant == 1;
		if (!bCovered)
		{
			Ranges.Add({ Slice.S0, Slice.S1 });
			DigRanges.Add({ Slice.S0, Slice.S1 });
		}
		else if (Slice.bCover)
		{
			for (const TPair<float, float>& R : { TPair<float, float>(Slice.S0, FMath::Min(Slice.S1, Slice.CoverA)), TPair<float, float>(FMath::Max(Slice.S0, Slice.CoverB), Slice.S1) })
			{
				if (R.Value > R.Key + 5.f)
				{
					Ranges.Add(R);
				}
			}
			for (const TPair<float, float>& R : { TPair<float, float>(Slice.S0, FMath::Min(Slice.S1, Slice.DigCoverA)), TPair<float, float>(FMath::Max(Slice.S0, Slice.DigCoverB), Slice.S1) })
			{
				if (R.Value > R.Key + 5.f)
				{
					DigRanges.Add(R);
				}
			}
		}
		for (const TPair<float, float>& R : Ranges)
		{
			BuildSlice(*Slice.Line, R.Key, R.Value, Slice.Profile, Open, Slice.bEnd0 && R.Key <= Slice.S0, Slice.bEnd1 && R.Value >= Slice.S1, Ground, Out);
		}
		SliceMesh->CreateMeshSection_LinearColor(0, Out.Positions, Out.Triangles, Out.Normals, TArray<FVector2D>(), Out.Colors,
			TArray<FProcMeshTangent>(), false, false);	// Farben wie die Modelle (linear, ohne sRGB-Umrechnung)
		if (UMaterialInterface* Prop = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MilSim/Materials/M_MilProp.M_MilProp")))
		{
			SliceMesh->SetMaterial(0, Prop);
		}
		SliceMesh->SetWorldTransform(FTransform::Identity);
		SliceTriangles = Out.NumTriangles();
		// Grube in kurzen Stuecken entlang der Linie (deckt auch die Knicke)
		TArray<AMilTerrainActor::FDig> Digs;
		for (const TPair<float, float>& Range : DigRanges)
		{
			TArray<FRect> Rects;
			PitRects(*Slice.Line, Range.Key, Range.Value, Slice.Profile.PitHalf, Rects);
			for (const FRect& R : Rects)
			{
				AMilTerrainActor::FDig& Dig = Digs.AddDefaulted_GetRef();
				Dig.Center = R.Center;
				Dig.Yaw = R.Yaw;
				Dig.Half = R.Half;
			}
		}
		if (Digs.IsEmpty())
		{
			Terrain->RemoveDig(GetUniqueID());
		}
		else
		{
			Terrain->SetDigGroup(GetUniqueID(), Digs);
		}
		bDigRegistered = !Digs.IsEmpty();
		bSliceBuilt = true;
		SliceVariant = TrenchVariant;
	}
	SliceMesh->SetVisibility(SliceTriangles > 0);	// ueberbaut ohne Bereich: das Bauwerk bringt Waende und Sohle mit
	return true;
}

bool AMilStructureActor::UpdateDig(bool bDug)
{
	AMilTerrainActor* Terrain = AMilTerrainActor::Find(GetWorld());
	if (!Terrain)
	{
		bDigRegistered = false;
		return false;
	}
	const int32 Key = GetUniqueID();
	if (bDug && Definition)
	{
		// K7-5: 8 cm innerhalb der Grube - die Maske schneidet mit weichem Rand etwas weiter; so bleibt der Rand ueber dem
		// Boden des Modells (vorher sah man zwischen Boden und Wand durch das Gelaende)
		const FVector2D Half = Definition->GetDigHalfExtent();
		Terrain->SetDig(Key, GetActorLocation(), GetActorRotation().Yaw, FVector2D(FMath::Max(Half.X - 8.f, 10.f), FMath::Max(Half.Y - 8.f, 10.f)));
		bDigRegistered = true;
	}
	else if (bDigRegistered)
	{
		Terrain->RemoveDig(Key);
		bDigRegistered = false;
	}
	return true;
}

void AMilStructureActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bDigRegistered && Reason == EEndPlayReason::Destroyed)
	{
		UpdateDig(false);
	}
	Super::EndPlay(Reason);
}

bool AMilStructureActor::ApplyNavigation(bool bActive)
{
	const bool bNav = bActive && Definition && (Definition->ObstacleNav != EMilObstacleNav::None || Definition->bSolid);
	if (NavBox->CanEverAffectNavigation() == bNav)
	{
		return false;
	}
	NavBox->bDynamicObstacle = bNav;
	if (bNav)
	{
		// FW-M2: Beim eingegrabenen Graben ist nur die Grube Grabenweg - der gedeckte Marsch laeuft dann entlang der
		// Achse auf der Sohle, nicht obenauf ueber die Waelle
		const bool bPitOnly = Definition->DigDepth > 0.f && Definition->ObstacleNav == EMilObstacleNav::Trench && !Definition->bSolid;
		const FVector2D Half = bPitOnly ? Definition->GetDigHalfExtent() : Definition->HalfExtent;
		NavBox->SetBoxExtent(FVector(Half.X, Half.Y, FMath::Max(Definition->GetTotalHeight(), 100.f)));
		switch (Definition->bSolid ? EMilObstacleNav::Blocked : Definition->ObstacleNav)
		{
		case EMilObstacleNav::VehicleBlocked: NavBox->SetAreaClassOverride(UMilNavArea_VehicleBlocked::StaticClass()); break;
		case EMilObstacleNav::Costly: NavBox->SetAreaClassOverride(UMilNavArea_Wire::StaticClass()); break;
		case EMilObstacleNav::Trench: NavBox->SetAreaClassOverride(UMilNavArea_Trench::StaticClass()); break;	// S-M7
		default: NavBox->SetAreaClassOverride(UNavArea_Null::StaticClass()); break;
		}
		NavBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		NavBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	}
	else
	{
		NavBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	NavBox->SetCanEverAffectNavigation(bNav);
	return true;
}

static TAutoConsoleVariable<int32> CVarMilBridgeDeckNav(TEXT("MilSim.Bridges.DeckNav"), 1,
	TEXT("N-1: Navmesh-Flaeche auf Brueckendecks (1), damit zu schwere Fahrzeuge um die Bruecke planen koennen; 0 = aus"));

void AMilStructureActor::SetDeckNavigation(bool bActive)
{
	const bool bBridge = Definition && Definition->BridgeLoadTons > 0.f && !Definition->bFord;
	const bool bOn = bActive && bBridge && CVarMilBridgeDeckNav.GetValueOnGameThread() != 0;
	if (!DeckBox)
	{
		if (!bOn)
		{
			return;
		}
		// nur Bruecken bekommen die Komponente (zur Laufzeit angelegt)
		DeckBox = NewObject<UBoxComponent>(this, TEXT("DeckBox"), RF_Transient);
		DeckBox->SetupAttachment(GetRootComponent());
		DeckBox->SetAbsolute(false, false, true);
		DeckBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		DeckBox->SetCanEverAffectNavigation(false);
		DeckBox->RegisterComponent();
	}
	if (DeckBox->CanEverAffectNavigation() == bOn)
	{
		return;
	}
	if (bOn)
	{
		// Deck auf Hoehe des Bodens des Bauwerks (wie CollapseBridgeDeck); nur das Deck, nicht der Grund darunter
		const float Deck = bGroundKnown ? GroundZ : GetActorLocation().Z - FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f;
		DeckBox->SetWorldLocation(FVector(GetActorLocation().X, GetActorLocation().Y, Deck + 50.f));
		DeckBox->SetBoxExtent(FVector(Definition->HalfExtent.X, Definition->HalfExtent.Y, 150.f));
		DeckBox->bDynamicObstacle = true;
		DeckBox->SetAreaClassOverride(UMilNavArea_Bridge::StaticClass());
		DeckBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		DeckBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	}
	else
	{
		DeckBox->bDynamicObstacle = false;
		DeckBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	DeckBox->SetCanEverAffectNavigation(bOn);
	FNavigationSystem::UpdateComponentData(*DeckBox);
}

void AMilStructureActor::SetObstacleActive(bool bActive)
{
	if (ApplyNavigation(bActive))
	{
		FNavigationSystem::UpdateComponentData(*NavBox);
	}
}

// GR-M2: Darstellung aus den Saetzen holen. Laeuft aus UpdateMesh, das sowohl OnConstruction als
// auch BeginPlay aufrufen - also in jedem Fall vor dem ersten Bild und vor BuildParts.
// Das Material der Bauteilsaetze muss gesetzt werden, weil es den Parameter "Color" braucht;
// ohne ihn bleiben die Bauteile grau. Es steht deshalb im Satz MilSim.Visual.StructurePart.
void AMilStructureActor::ApplyVisuals()
{
	if (bVisualsApplied)
	{
		return;
	}
	UWorld* W = GetWorld();
	UMilVisualSubsystem* Visual = W ? W->GetSubsystem<UMilVisualSubsystem>() : nullptr;
	if (!Visual)
	{
		return;	// kein Merker gesetzt: beim naechsten Aufruf noch einmal versuchen
	}
	bVisualsApplied = true;

	Visual->ApplyTo(Mesh, MilSimTags::Visual_Structure);
	Visual->ApplyTo(Openings, MilSimTags::Visual_Structure);
	Visual->ApplyTo(FloorPlan, MilSimTags::Visual_Structure);
	Visual->ApplyTo(Flames, MilSimTags::Visual_Structure);
	for (UInstancedStaticMeshComponent* Set : PartSets)
	{
		const FMilVisualResult Part = Visual->ApplyTo(Set, MilSimTags::Visual_StructurePart);
		if (!Part.Material)
		{
			// Das Material der Engine-Grundkoerper hat den Parameter "Color"; ohne ein Material mit
			// diesem Parameter bleiben die Bauteile grau. Solange der Satz keines nennt, nehmen wir
			// das Platzhaltermaterial.
			Set->SetMaterial(0, Visual->GetPlaceholderMaterial());
		}
	}
}

void AMilStructureActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateMesh();
	ApplyNavigation(BuildProgress >= 1.f); // Szenario: fertige Sperre wirkt schon beim Navmesh-Aufbau
}

void AMilStructureActor::UpdateMesh()
{
	// KG-M3: Sichtweite der Darstellung (nur Bild; Sicht und Schuss laufen ueber Kollision und sind nicht betroffen).
	// Auf 20 x 40 km stehen bis 20 000 Gebaeude - ferne wurden bisher alle gezeichnet.
	ON_SCOPE_EXIT
	{
		TInlineComponentArray<UPrimitiveComponent*> Primitives(this);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			if (Primitive && Primitive->LDMaxDrawDistance != StructureDrawDistanceCm)
			{
				Primitive->SetCullDistance(StructureDrawDistanceCm);
			}
		}
	};
	ApplyVisuals();
	if (!Definition)
	{
		return;
	}
	// PLATZHALTER: Wuerfel 1 m -> Grundriss x Hoehe, auf dem Boden
	const float Visible = FMath::Clamp(BuildProgress, 0.1f, 1.f);
	const float TotalHeight = FMath::Max(Definition->GetTotalHeight(), 10.f);
	Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.f / 100.f, Definition->HalfExtent.Y * 2.f / 100.f, TotalHeight * Visible / 100.f));
	// Gebaeude (H-M1): Waende sperren Sicht und Schuesse (WorldStatic-Abfragen), keine Physik
	if (Definition->bSolid || Definition->bBlocksSight)
	{
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Mesh->SetCanEverAffectNavigation(false); // Navmesh nur ueber die NavBox (bSolid bzw. ObstacleNav)
	}
	if (Definition->PlaceholderColor.A > 0.f)
	{
		Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Definition->PlaceholderColor.R, Definition->PlaceholderColor.G, Definition->PlaceholderColor.B));
	}
	// Kapitel FM: echtes Modell fuer Feldbefestigungen und Gelaendeobjekte - fertig, unbeschaedigt, ohne Geschosse
	if (BuildProgress >= 1.f && Definition->Floors <= 0 && DamageVisual == 0)
	{
		// K7-4: Stueck des Grabennetzes statt festem Modell
		if (Slice.Line.IsValid() && ShowSlice())
		{
			Model->SetVisibility(false);
			bModelShown = true;
			Mesh->SetVisibility(false, false);
			ClearParts();
			Openings->ClearInstances();
			return;
		}
		UStaticMesh* ModelMesh = TrenchVariant == 2 ? FindModel(TEXT("_JunctionFront")) : TrenchVariant == 3 ? FindModel(TEXT("_JunctionRear")) : nullptr;
		if (!ModelMesh && TrenchVariant != 2 && TrenchVariant != 3)
		{
			// K7-5: Einbau-Variante (je Grabentiefe), mit Schnittansicht zuerst
			static const TCHAR* AttachSuffix[] = { TEXT(""), TEXT("_InShallow"), TEXT("_InDeep"), TEXT("_DoorShallow"), TEXT("_DoorDeep") };
			const FString Suffix = AttachSuffix[FMath::Min<int32>(AttachVariant, 4)];
			if (bRoofCut && !Suffix.IsEmpty())
			{
				ModelMesh = FindModel(*(Suffix + TEXT("_Cut")));
			}
			if (!ModelMesh && bRoofCut)
			{
				ModelMesh = FindModel(TEXT("_Cut"));
			}
			if (!ModelMesh && !Suffix.IsEmpty())
			{
				ModelMesh = FindModel(*Suffix);
			}
		}
		if (!ModelMesh)
		{
			ModelMesh = FindModel();
		}
		if (ModelMesh)
		{
			Model->SetStaticMesh(ModelMesh);
			// Kapitel FW: eingegrabene Bauwerke schneiden das Gelaende aus; ohne Gelaende (Bodenplatte) steht das Modell
			// um die Grabtiefe hoeher - aufgesetzt wie vor FW-M1, damit Graben und Sohle sichtbar bleiben
			// FW-M6: Tunnel nur in der Schnittansicht ausgeschnitten (sonst liegt er unter dem Gelaende)
			const bool bWantDig = Definition->DigDepth > 0.f || (Definition->bTunnel && bRoofCut);
			const bool bDug = bWantDig && UpdateDig(true);
			if (!bWantDig && bDigRegistered)
			{
				UpdateDig(false);
			}
			const float Lift = Definition->DigDepth > 0.f && !bDug ? Definition->DigDepth : 0.f;
			// Ursprung des Modells = Boden. Das Modell haengt am skalierten Quader (Skalierung absolut, Ort aber relativ):
			// der Versatz wird mit dessen Hoehenskalierung multipliziert und muss darum durch sie geteilt werden. Vorher
			// stand ein 2,2-m-Bunker 1,3 m zu tief, ein Graben 12 cm zu hoch (FW-M3).
			Model->SetRelativeLocation(FVector(0.f, 0.f, (-TotalHeight * 0.5f + Lift) / FMath::Max(Mesh->GetRelativeScale3D().Z, 0.01f)));
			Model->SetVisibility(TrenchVariant != 1);	// FW-M4: ueberbaut - das Bauwerk darueber bringt Waende und Sohle mit
			bModelShown = true;
			Mesh->SetVisibility(false, false);
			ClearParts();
			Openings->ClearInstances();
			return;
		}
	}
	HideModel();
	// Gebaeude aus Bauteilen (S-M1); der Quader bleibt als unsichtbarer Koerper fuer Sicht und Schuss stehen.
	// Erst ab einem fertigen Bau: eine Baustelle bleibt der wachsende Quader.
	if (BuildProgress >= 1.f && BuildParts(-1))
	{
		Mesh->SetVisibility(false, false);
		Openings->ClearInstances();
		return;
	}
	ClearParts();
	Mesh->SetVisibility(!bCutaway, false);
	// Marken an Fenstern/Tueren (relativ zum Mittelpunkt des Wuerfels, Weltmassstab)
	Openings->ClearInstances();
	if (Definition->Floors > 0)
	{
		for (const FMilStructureSlot& Slot : Definition->Slots)
		{
			if (Slot.Kind != EMilSlotKind::Window && Slot.Kind != EMilSlotKind::Door)
			{
				continue;
			}
			const FVector Local(Slot.Offset.X, Slot.Offset.Y, Slot.Floor * Definition->FloorHeight + (Slot.Kind == EMilSlotKind::Door ? 100.f : 150.f) - TotalHeight * 0.5f);
			const FVector Size = Slot.Kind == EMilSlotKind::Door ? FVector(0.3f, 1.0f, 2.0f) : FVector(0.3f, 0.9f, 0.9f);
			Openings->AddInstance(FTransform(FRotator(0.f, Slot.Yaw, 0.f), Local, Size));
		}
		Openings->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(0.05f, 0.05f, 0.08f));
	}
}

bool AMilStructureActor::BuildParts(int32 StandingFloors)
{
	using namespace MilSim::Parts;
	TArray<FPart> Parts;
	if (Definition->Floors > 0)
	{
		const TArray<FMilBuildingOpening> All = GetOpenings();
		BuildBuildingWithStates(*Definition, All, OpeningStates, Parts, StandingFloors);
	}
	else
	{
		BuildPosition(*Definition, Parts);	// S-M6: Stellungen (Erdwall, Sandsaecke, Bunker)
	}
	ClearParts();
	// Sichtbarer Schaden (S-M8): je Stufe faellt ein Teil der Wandstuecke und Scheiben heraus. Die Auswahl haengt
	// am Index, ist also stabil - dasselbe Gebaeude sieht nach dem Neubauen gleich aus.
	if (DamageVisual > 0)
	{
		const int32 Drop = DamageVisual >= 2 ? 3 : 5;	// jedes dritte bzw. fuenfte Teil
		for (int32 k = Parts.Num() - 1; k >= 0; --k)
		{
			const EKind Kind = Parts[k].Kind;
			const bool bLoose = Kind == EKind::Wall || Kind == EKind::Lintel || Kind == EKind::Opening || Kind == EKind::InnerWall;
			if (bLoose && (k % Drop) == 0)
			{
				Parts.RemoveAt(k);
			}
		}
	}
	// Schnittansicht 2.0 (S-M5): Dach und obere Geschosse abtragen, die Waende des obersten sichtbaren Geschosses
	// halbhoch lassen - so sieht man in die Raeume, ohne dass das Gebaeude verschwindet.
	if (CutawayFloors >= 0)
	{
		for (int32 k = Parts.Num() - 1; k >= 0; --k)
		{
			FPart& Part = Parts[k];
			if (Part.Floor > CutawayFloors || (Part.Kind == EKind::Roof && CutawayFloors < Definition->Floors))
			{
				Parts.RemoveAtSwap(k);
				continue;
			}
			const bool bWall = Part.Kind == EKind::Wall || Part.Kind == EKind::InnerWall || Part.Kind == EKind::Lintel
				|| Part.Kind == EKind::Opening;
			if (Part.Floor == CutawayFloors && bWall)
			{
				if (Part.Kind == EKind::Lintel || Part.Kind == EKind::Opening)
				{
					Parts.RemoveAtSwap(k);	// oberhalb der Bruestung faellt weg
					continue;
				}
				const float Top = Part.Center.Z + Part.Size.Z * 0.5f;
				const float Bottom = Part.Center.Z - Part.Size.Z * 0.5f;
				const float Height = FMath::Min(Part.Size.Z, 120.f);	// halbhohe Wand
				Part.Size.Z = Height;
				Part.Center.Z = Bottom + Height * 0.5f;
				(void)Top;
			}
		}
	}
	if (Parts.IsEmpty())
	{
		return false;
	}
	// Die Bauteile stehen im System der Grundflaeche (Mitte, Hoehe 0 = Boden); der Quader steht mit seiner Mitte
	// auf halber Hoehe, deshalb liegt der Boden bei -Hoehe/2 in seinem System.
	const float Bottom = -FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f;
	for (const FPart& Part : Parts)
	{
		UInstancedStaticMeshComponent* Set = PartSets.IsValidIndex(static_cast<int32>(Part.Material))
			? PartSets[static_cast<int32>(Part.Material)].Get() : nullptr;
		if (!Set)
		{
			continue;
		}
		const FVector Centre(Part.Center.X, Part.Center.Y, Part.Center.Z + Bottom);
		Set->AddInstance(FTransform(FRotator(Part.Pitch, Part.Yaw, Part.Roll), Centre, Part.Size / 100.f));
	}
	for (int32 Index = 0; Index < PartSets.Num(); ++Index)
	{
		if (UInstancedStaticMeshComponent* Set = PartSets[Index].Get(); Set && Set->GetInstanceCount() > 0)
		{
			FLinearColor Color = MaterialColor(static_cast<EMaterial>(Index));
			Color *= DamageVisual >= 2 ? 0.55f : DamageVisual == 1 ? 0.8f : 1.f;	// Russ und Staub (S-M8)
			Set->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color.R, Color.G, Color.B));
			Set->SetVisibility(true);
		}
	}
	bHasParts = true;
	return true;
}

void AMilStructureActor::ClearParts()
{
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Set : PartSets)
	{
		if (Set)
		{
			Set->ClearInstances();
		}
	}
	bHasParts = false;
}

void AMilStructureActor::SetDestroyedVisual()
{
	// ZG-M2: Brueckenfelder fallen (nur Bild), bevor das Modell der eingestuerzten Bruecke erscheint
	if (!bDestroyedShown && Definition && Definition->BridgeLoadTons > 0.f && !Definition->bFord)
	{
		CollapseBridgeDeck();
	}
	bDestroyedShown = true;
	// Kapitel BR: eigenes Modell fuer den zerstoerten Zustand (eingestuerzte Bruecke)
	if (UStaticMesh* Broken = Definition ? FindModel(TEXT("_Destroyed")) : nullptr)
	{
		ClearParts();
		Openings->ClearInstances();
		Model->SetStaticMesh(Broken);
		Model->SetRelativeLocation(FVector(0.f, 0.f, -FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f / FMath::Max(Mesh->GetRelativeScale3D().Z, 0.01f)));
		Model->SetVisibility(true);
		bModelShown = true;
		Mesh->SetVisibility(false, false);
		return;
	}
	HideModel();
	CollapseParts(0);	// ZG-M1: die Bauteile fallen als Stuecke (nur Bild), bevor sie verschwinden
	ClearParts();
	Mesh->SetVisibility(true, false);
	if (Definition)
	{
		Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.2f / 100.f, Definition->HalfExtent.Y * 2.2f / 100.f, 0.15f));
		Openings->ClearInstances();
	}
	Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(0.1f, 0.1f, 0.1f));
}

void AMilStructureActor::SetRestoredVisual()
{
	bDestroyedShown = false;
	DamageVisual = 0;
	HideModel();
	UpdateMesh();
}

void AMilStructureActor::SetGapBlocked(bool bBlocked)
{
	if (!Definition)
	{
		return;
	}
	SetDeckNavigation(!bBlocked);	// N-1: eingestuerzt - kein Deck mehr
	if (bBlocked)
	{
		// Ohne die Auflager (je GapBearingCm an den Enden): Wer am Ufer steht, kommt noch an die Bruchkante
		constexpr float GapBearingCm = 400.f;
		NavBox->bDynamicObstacle = true;
		NavBox->SetBoxExtent(FVector(FMath::Max(Definition->HalfExtent.X - GapBearingCm, 100.f), Definition->HalfExtent.Y + 100.f, 1000.f));
		NavBox->SetAreaClassOverride(UNavArea_Null::StaticClass());
		NavBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		NavBox->SetCollisionResponseToAllChannels(ECR_Ignore);
		NavBox->SetCanEverAffectNavigation(true);
	}
	else
	{
		NavBox->bDynamicObstacle = false;
		NavBox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		NavBox->SetCanEverAffectNavigation(false);
		ApplyNavigation(true);	// eine Bruecke ohne Sperrwirkung bleibt dabei aus
	}
	FNavigationSystem::UpdateComponentData(*NavBox);
}

void AMilStructureActor::RefreshTrenchSlice()
{
	if (Slice.Line.IsValid())
	{
		bSliceBuilt = false;
		UpdateMesh();
	}
}

void AMilStructureActor::SetTrenchVariant(uint8 Variant)
{
	if (TrenchVariant != Variant)
	{
		TrenchVariant = Variant;
		UpdateMesh();
	}
}

void AMilStructureActor::SetVisualProgress(float Progress)
{
	BuildProgress = Progress;
	UpdateMesh();
}

int32 AMilStructureActor::CollapseParts(int32 MinFloor)
{
	UMilDebrisSubsystem* Debris = GetWorld() ? GetWorld()->GetSubsystem<UMilDebrisSubsystem>() : nullptr;
	if (!Debris || !Definition || !bHasParts)
	{
		return 0;
	}
	const float Ground = bGroundKnown ? GroundZ : GetActorLocation().Z - FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f;
	const float MinZ = Ground + FMath::Max(MinFloor, 0) * Definition->FloorHeight;
	TArray<UMilDebrisSubsystem::FPiece> Pieces;
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Set : PartSets)
	{
		if (!Set || Set->GetInstanceCount() == 0)
		{
			continue;
		}
		for (int32 i = 0; i < Set->GetInstanceCount(); ++i)
		{
			FTransform World;
			Set->GetInstanceTransform(i, World, true);
			if (MinFloor > 0 && World.GetLocation().Z < MinZ)
			{
				continue;
			}
			Pieces.Add({ Set->GetStaticMesh(), Set->GetMaterial(0), World });
		}
	}
	const FVector Center = GetActorLocation();
	// ohne bekannten Treffer: von einer Seite (fest je Bauwerk, damit es nicht immer gleich aussieht)
	const FVector From = bHasCollapseFrom ? CollapseFrom
		: Center + FRotator(0.f, static_cast<float>(GetTypeHash(GetFName()) % 360u), 0.f).Vector() * 1000.f;
	return Debris->Collapse(Pieces, Center, From, MinFloor > 0 ? Ground : Ground, Definition->HalfExtent, GetActorRotation().Yaw);
}

int32 AMilStructureActor::CollapseBridgeDeck()
{
	UWorld* World = GetWorld();
	UMilDebrisSubsystem* Debris = World ? World->GetSubsystem<UMilDebrisSubsystem>() : nullptr;
	if (!Debris || !Definition || Definition->BridgeLoadTons <= 0.f || Definition->bFord)
	{
		return 0;
	}
	const float Deck = bGroundKnown ? GroundZ : GetActorLocation().Z - FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f;
	const FVector2D Half = Definition->HalfExtent;
	const float Span = FMath::Max(Half.X * 2.f - BearingCm * 2.f, 100.f);
	const int32 Segments = FMath::Clamp(FMath::CeilToInt(Span / DeckSegmentCm), 1, 24);
	const float Length = Span / Segments;
	const FRotator Rotation(0.f, GetActorRotation().Yaw, 0.f);
	UStaticMesh* Cube = Mesh ? Mesh->GetStaticMesh() : nullptr;
	UMaterialInterface* Material = bModelShown && Model && Model->GetMaterial(0) ? Model->GetMaterial(0) : (Mesh ? Mesh->GetMaterial(0) : nullptr);
	TArray<UMilDebrisSubsystem::FPiece> Pieces;
	for (int32 k = 0; k < Segments; ++k)
	{
		const float X = -Span * 0.5f + Length * (k + 0.5f);
		const FVector At = GetActorLocation() * FVector(1.f, 1.f, 0.f) + Rotation.RotateVector(FVector(X, 0.f, 0.f)) + FVector(0.f, 0.f, Deck - 40.f);
		// Fahrbahnplatte und zwei Gelaender je Feld
		Pieces.Add({ Cube, Material, FTransform(Rotation, At, FVector(Length / 100.f * 0.96f, Half.Y * 2.f / 100.f, 0.7f)) });
		for (const float Side : { -1.f, 1.f })
		{
			Pieces.Add({ Cube, Material, FTransform(Rotation, At + Rotation.RotateVector(FVector(0.f, Side * (Half.Y - 15.f), 75.f)),
				FVector(Length / 100.f * 0.96f, 0.2f, 0.8f)) });
		}
	}
	// Grund unter der Bruecke: Flussbett aus dem Hoehenfeld, sonst 8 m unter der Fahrbahn
	const UMilWorldSubsystem* Heights = World->GetSubsystem<UMilWorldSubsystem>();
	const float Bed = Heights && Heights->HasRelief() ? FMath::Min(Heights->GetHeightAt(GetActorLocation(), Deck - 800.f), Deck - 200.f) : Deck - 800.f;
	const FVector Center(GetActorLocation().X, GetActorLocation().Y, Bed);
	const int32 Count = Debris->Collapse(Pieces, Center, bHasCollapseFrom ? CollapseFrom : Center + FVector(0.f, 0.f, 1000.f), Bed,
		FVector2D(Half.X, Half.Y + 600.f), Rotation.Yaw);
	if (UMilFxSubsystem* Fx = World->GetSubsystem<UMilFxSubsystem>())
	{
		for (int32 k = 0; k < Segments; k += 2)
		{
			const float X = -Span * 0.5f + Length * (k + 0.5f);
			Fx->Play(TEXT("Explosion.Water"), FVector(Center.X, Center.Y, Bed + 100.f) + Rotation.RotateVector(FVector(X, 0.f, 0.f)), FVector::UpVector, 1.2f);
		}
	}
	return Count;
}

void AMilStructureActor::BeginPlay()
{
	Super::BeginPlay();
	if (Definition)
	{
		GroundZ = GetActorLocation().Z - FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f;
		bGroundKnown = true;
	}
	UpdateMesh();
	SetDeckNavigation(BuildProgress >= 1.f);	// N-1
	if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>(); Engineering && Definition)
	{
		const FVector Ground = GetActorLocation() - FVector(0.f, 0.f, FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f);
		StructureIndex = Engineering->RegisterStructure(*Definition, Ground, GetActorRotation().Yaw, Faction, BuildProgress, this);
	}
}

void AMilStructureActor::SetRubble()
{
	if (!Definition)
	{
		return;
	}
	bRubbleShown = true;
	HideModel();
	CollapseParts(0);	// ZG-M1: die Bauteile fallen als Stuecke (nur Bild)
	ClearParts();	// Truemmerhaufen: keine Waende mehr
	Mesh->SetVisibility(true, false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// ZG-M1: flacher Schuttsockel unter den Stuecken statt des hohen Quaders
	Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.1f / 100.f, Definition->HalfExtent.Y * 2.1f / 100.f, 0.6f));
	Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(0.25f, 0.22f, 0.2f));
	Openings->ClearInstances();
	NavBox->bDynamicObstacle = true;
	NavBox->SetBoxExtent(FVector(Definition->HalfExtent.X * 1.1f, Definition->HalfExtent.Y * 1.1f, 200.f));
	NavBox->SetAreaClassOverride(UMilNavArea_VehicleBlocked::StaticClass());
	NavBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	NavBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	NavBox->SetCanEverAffectNavigation(true);
	FNavigationSystem::UpdateComponentData(*NavBox);
}

void AMilStructureActor::SetDamageVisual(uint8 Stage)
{
	if (DamageVisual == Stage)
	{
		return;
	}
	if (bDestroyedShown)
	{
		return;	// zerstoert bleibt zerstoert (Kapitel BR: eingestuerzte Bruecke)
	}
	DamageVisual = Stage;
	if (bModelShown && Stage > 0)
	{
		UpdateMesh();	// Modell weg, Bauteile mit Schadensbild
		return;
	}
	if (bHasParts)
	{
		BuildParts(-1);
		Mesh->SetVisibility(false, false);
	}
	else if (Definition && Stage > 0)
	{
		// Ohne Bauteilsatz wie bisher: der Quader wird dunkler
		const float Shade = Stage >= 2 ? 0.5f : 0.75f;
		Mesh->SetVectorParameterValueOnMaterials(TEXT("Color"),
			FVector(Definition->PlaceholderColor.R, Definition->PlaceholderColor.G, Definition->PlaceholderColor.B) * Shade);
	}
}

void AMilStructureActor::SetStandingFloors(int32 Floors)
{
	if (!Definition || Definition->Floors <= 0)
	{
		return;
	}
	// ZG-M1: Was oberhalb der stehenden Geschosse war, faellt (nur Bild)
	if (bHasParts && !bDestroyedShown)
	{
		CollapseParts(FMath::Clamp(Floors, 1, Definition->Floors));
	}
	// Wuerfel auf die stehenden Geschosse kuerzen (Mittelpunkt sinkt mit), Marken oben entfernen
	const float Full = Definition->GetTotalHeight();
	const float Standing = FMath::Clamp(Floors, 1, Definition->Floors) * Definition->FloorHeight;
	Mesh->SetRelativeScale3D(FVector(Definition->HalfExtent.X * 2.f / 100.f, Definition->HalfExtent.Y * 2.f / 100.f, Standing / 100.f));
	AddActorWorldOffset(FVector(0.f, 0.f, -(Full - Standing) * 0.5f));
	Openings->ClearInstances();
	if (bHasParts || BuildParts(Floors))
	{
		// Bauteile der stehenden Geschosse neu setzen; der gekuerzte Quader bleibt unsichtbar (S-M1)
		ClearParts();
		const int32 Standing2 = FMath::Clamp(Floors, 1, Definition->Floors);
		TArray<MilSim::Parts::FPart> Parts;
		MilSim::Parts::BuildBuilding(*Definition, Parts, Standing2);
		const float Bottom = -Standing * 0.5f;
		for (const MilSim::Parts::FPart& Part : Parts)
		{
			UInstancedStaticMeshComponent* Set = PartSets.IsValidIndex(static_cast<int32>(Part.Material))
				? PartSets[static_cast<int32>(Part.Material)].Get() : nullptr;
			if (Set)
			{
				Set->AddInstance(FTransform(FRotator(Part.Pitch, Part.Yaw, Part.Roll),
					FVector(Part.Center.X, Part.Center.Y, Part.Center.Z + Bottom), Part.Size / 100.f));
			}
		}
		bHasParts = true;
		Mesh->SetVisibility(false, false);
		return;
	}
	for (const FMilStructureSlot& Slot : Definition->Slots)
	{
		if ((Slot.Kind == EMilSlotKind::Window || Slot.Kind == EMilSlotKind::Door) && Slot.Floor < Floors)
		{
			const FVector Local(Slot.Offset.X, Slot.Offset.Y, Slot.Floor * Definition->FloorHeight + (Slot.Kind == EMilSlotKind::Door ? 100.f : 150.f) - Standing * 0.5f);
			const FVector Size = Slot.Kind == EMilSlotKind::Door ? FVector(0.3f, 1.0f, 2.0f) : FVector(0.3f, 0.9f, 0.9f);
			Openings->AddInstance(FTransform(FRotator(0.f, Slot.Yaw, 0.f), Local, Size));
		}
	}
}

int32 AMilStructureActor::GetFloors() const
{
	return Definition ? Definition->Floors : 0;
}

void AMilStructureActor::SetRoofCut(bool bCut)
{
	if (bRoofCut == bCut || !Definition || Definition->Floors > 0)
	{
		return;
	}
	if (bCut && !FindModel(TEXT("_Cut")))
	{
		return;	// keine Schnittdarstellung fuer dieses Bauwerk
	}
	bRoofCut = bCut;
	if (UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr)
	{
		Engineering->SetStructureCutaway(StructureIndex, bCut);
	}
	if (bModelShown)
	{
		UpdateMesh();
	}
}

void AMilStructureActor::SetCutawayFloors(int32 Floors)
{
	if (Definition && Definition->Floors <= 0)
	{
		SetRoofCut(Floors >= 0);	// FW-M5: eingegrabene Bauwerke - Decke ab
		return;
	}
	if (!Definition)
	{
		return;
	}
	const int32 Wanted = Floors < 0 ? -1 : FMath::Clamp(Floors, 0, Definition->Floors);
	if (CutawayFloors == Wanted)
	{
		return;
	}
	CutawayFloors = Wanted;
	bCutaway = Wanted >= 0;
	if (bHasParts || BuildProgress >= 1.f)
	{
		BuildParts(-1);	// Bauteile mit der neuen Schnittstufe neu setzen
		Mesh->SetVisibility(false, false);
		Openings->SetVisibility(false);
		FloorPlan->SetVisibility(false);
		return;
	}
	SetCutaway(Wanted >= 0);
}

void AMilStructureActor::SetCutaway(bool bCut)
{
	if (bCutaway == bCut || !Definition || Definition->Floors <= 0)
	{
		return;
	}
	// Mit Bauteilsatz (S-M5): stufenweise abtragen statt alles auszublenden
	if (bHasParts)
	{
		SetCutawayFloors(bCut ? 0 : -1);
		return;
	}
	bCutaway = bCut;
	if (bCut && FloorPlan->GetInstanceCount() == 0)
	{
		// Grundriss des Erdgeschosses (Generator H2-M3): je Raum vier niedrige Wandstuecke (PLATZHALTER)
		const float Bottom = -Mesh->GetRelativeScale3D().Z * 50.f;
		constexpr float WallHeight = 120.f, Thickness = 20.f;
		for (const FMilBuildingRoom& Room : Definition->GetLayout().Rooms)
		{
			if (Room.Floor != 0)
			{
				continue;
			}
			const FVector2D Size = Room.Max - Room.Min;
			const FVector2D C = Room.Center();
			const float Z = Bottom + WallHeight * 0.5f;
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(C.X, Room.Min.Y, Z), FVector(Size.X, Thickness, WallHeight) / 100.f));
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(C.X, Room.Max.Y, Z), FVector(Size.X, Thickness, WallHeight) / 100.f));
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Room.Min.X, C.Y, Z), FVector(Thickness, Size.Y, WallHeight) / 100.f));
			FloorPlan->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Room.Max.X, C.Y, Z), FVector(Thickness, Size.Y, WallHeight) / 100.f));
		}
		FloorPlan->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Definition->PlaceholderColor.R, Definition->PlaceholderColor.G, Definition->PlaceholderColor.B) * 0.8f);
	}
	// Wuerfel nur unsichtbar (Kollision fuer Sicht und Schuss bleibt), Marken und Bauteile mit
	Mesh->SetVisibility(!bCut && !bHasParts, false);
	Openings->SetVisibility(!bCut);
	for (const TObjectPtr<UInstancedStaticMeshComponent>& Set : PartSets)
	{
		if (Set)
		{
			Set->SetVisibility(!bCut);	// Schnittansicht 2.0 (geschossweises Ausblenden): S-M5
		}
	}
	FloorPlan->SetVisibility(bCut);
}

TArray<FMilBuildingOpening> AMilStructureActor::GetOpenings() const
{
	TArray<FMilBuildingOpening> All;
	if (Definition && Definition->Floors > 0)
	{
		All = Definition->GetLayout().Openings;
	}
	All.Append(Breaches);
	return All;
}

EMilOpeningState AMilStructureActor::GetOpeningState(int32 Index) const
{
	return OpeningStates.IsValidIndex(Index) ? OpeningStates[Index] : EMilOpeningState::Open;
}

void AMilStructureActor::SetOpeningState(int32 Index, EMilOpeningState State)
{
	const TArray<FMilBuildingOpening> All = GetOpenings();
	if (!All.IsValidIndex(Index))
	{
		return;
	}
	if (OpeningStates.Num() != All.Num())
	{
		OpeningStates.SetNum(All.Num());	// fehlende Zustaende sind offen
	}
	if (OpeningStates[Index] == State)
	{
		return;
	}
	OpeningStates[Index] = State;
	UpdateMesh();	// Darstellung: verbarrikadiert bekommt ein Brett, der Mauerbruch eine Luecke
}

int32 AMilStructureActor::FindOpeningAt(const FVector& WorldPoint, float Margin) const
{
	if (!Definition || Definition->Floors <= 0)
	{
		return INDEX_NONE;
	}
	// In das System des Bauwerks drehen; Hoehe ueber dem Gebaeudeboden
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(WorldPoint);
	const float Bottom = -FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f;
	const float Height = static_cast<float>(Local.Z) - Bottom;
	const TArray<FMilBuildingOpening> All = GetOpenings();
	for (int32 Index = 0; Index < All.Num(); ++Index)
	{
		const FMilBuildingOpening& Opening = All[Index];
		const bool bDoor = Opening.Kind == EMilSlotKind::Door;
		const bool bBreach = GetOpeningState(Index) == EMilOpeningState::Breached;
		const float Base = Opening.Floor * Definition->FloorHeight;
		const float Low = Base + (bDoor || bBreach ? 0.f : MilSim::Parts::WindowSill);
		const float High = Base + (bBreach ? MilSim::Parts::BreachHeight : bDoor ? MilSim::Parts::DoorHeight
			: MilSim::Parts::WindowSill + MilSim::Parts::WindowHeight);
		if (Height < Low - Margin || Height > High + Margin)
		{
			continue;
		}
		// Rand etwas enger als das Bauteil: an der Laibung sperrt die Wand
		const float HalfWidth = (bBreach ? MilSim::Parts::BreachWidth : bDoor ? MilSim::Parts::DoorWidth : MilSim::Parts::WindowWidth) * 0.5f - 10.f;
		if (FVector2D::Distance(FVector2D(Local.X, Local.Y), Opening.Position) <= HalfWidth + Margin)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool AMilStructureActor::IsOpeningAt(const FVector& WorldPoint) const
{
	// S-M2: Oeffnungen sind echte Luecken in der Aussenwand. Der Koerper des Gebaeudes ist weiterhin ein Quader;
	// hier wird nur geprueft, ob der getroffene Punkt in einer offenen Oeffnung liegt. So bleibt die Kollision billig
	// (ein Koerper je Gebaeude statt hunderter Wandstuecke) und die Oeffnungen wirken trotzdem.
	if (!bHasParts)
	{
		return false;	// Baustelle, Truemmer oder kein Gebaeude: der Quader sperrt wie bisher
	}
	const int32 Index = FindOpeningAt(WorldPoint);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	const EMilOpeningState State = GetOpeningState(Index);
	return State == EMilOpeningState::Open || State == EMilOpeningState::Breached;	// zu oder verbarrikadiert sperrt (S-M3)
}

int32 AMilStructureActor::AddBreach(const FVector& WorldPoint)
{
	if (!Definition || Definition->Floors <= 0)
	{
		return INDEX_NONE;
	}
	const FVector Local = GetActorTransform().InverseTransformPositionNoScale(WorldPoint);
	const float Bottom = -FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f;
	const int32 Floor = FMath::Clamp(FMath::FloorToInt((static_cast<float>(Local.Z) - Bottom) / Definition->FloorHeight), 0, Definition->Floors - 1);
	// Auf die naechste Aussenwand setzen (ein Mauerbruch sitzt in der Wand, nicht mitten im Raum)
	const FVector2D Half = Definition->HalfExtent;
	FVector2D At(Local.X, Local.Y);
	const double ToSouth = FMath::Abs(At.Y + Half.Y), ToNorth = FMath::Abs(At.Y - Half.Y);
	const double ToWest = FMath::Abs(At.X + Half.X), ToEast = FMath::Abs(At.X - Half.X);
	const double Nearest = FMath::Min(FMath::Min(ToSouth, ToNorth), FMath::Min(ToWest, ToEast));
	if (Nearest == ToSouth) { At.Y = -Half.Y; At.X = FMath::Clamp(At.X, -Half.X + MilSim::Parts::BreachWidth, Half.X - MilSim::Parts::BreachWidth); }
	else if (Nearest == ToNorth) { At.Y = Half.Y; At.X = FMath::Clamp(At.X, -Half.X + MilSim::Parts::BreachWidth, Half.X - MilSim::Parts::BreachWidth); }
	else if (Nearest == ToWest) { At.X = -Half.X; At.Y = FMath::Clamp(At.Y, -Half.Y + MilSim::Parts::BreachWidth, Half.Y - MilSim::Parts::BreachWidth); }
	else { At.X = Half.X; At.Y = FMath::Clamp(At.Y, -Half.Y + MilSim::Parts::BreachWidth, Half.Y - MilSim::Parts::BreachWidth); }

	FMilBuildingOpening Breach;
	Breach.Floor = Floor;
	Breach.Position = At;
	Breach.Kind = EMilSlotKind::Door;	// begehbar wie eine Tuer
	Breaches.Add(Breach);
	const int32 Index = GetOpenings().Num() - 1;
	OpeningStates.SetNum(Index + 1);
	OpeningStates[Index] = EMilOpeningState::Breached;
	UpdateMesh();
	return Index;
}

void AMilStructureActor::SetFireVisual(float Intensity)
{
	// Kapitel FX: Mit Effektkatalog zeigt das Effektsystem den Brand (Flammen, Rauchsaeule) statt des Quaders
	UMilFxSubsystem* Fx = GetWorld() ? GetWorld()->GetSubsystem<UMilFxSubsystem>() : nullptr;
	if (Intensity <= 0.f || (Fx && Fx->IsActive()))
	{
		Flames->SetVisibility(false);
		return;
	}
	Flames->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(1.f, 0.35f, 0.05f));
	const FVector2D Half = Definition ? Definition->HalfExtent : FVector2D(100.f);
	const float Height = 100.f + 300.f * Intensity;
	Flames->SetVisibility(true);
	Flames->SetRelativeScale3D(FVector(Half.X * 1.6f * Intensity / 100.f, Half.Y * 1.6f * Intensity / 100.f, Height / 100.f));
	Flames->SetWorldLocation(Mesh->Bounds.Origin + FVector(0.f, 0.f, Mesh->Bounds.BoxExtent.Z + Height * 0.5f)); // Dach (Elternskalierung umgehen)
}
