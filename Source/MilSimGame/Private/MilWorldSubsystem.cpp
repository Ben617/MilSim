#include "MilWorldSubsystem.h"
#include "MilLoadProgress.h"
#include "MilSimSettings.h"
#include "Misc/ScopeExit.h"
#include "MilInstancedStructures.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilMinimapSubsystem.h"
#include "MilWorldGenerator.h"
#include "Engine/World.h"
#include "MilRoadActor.h"
#include "MilSimLog.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilDepotActor.h"
#include "MilEngineeringSubsystem.h"
#include "MilLineSimplify.h"
#include "MilScenarioSubsystem.h"
#include "MilSurfaceSubsystem.h"
#include "Components/BoxComponent.h"
#include "MilGridPath.h"
#include "MilTerrainActor.h"
#include "MilVegetationComponent.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilNavigationSystem.h"
#include "NavigationSystem.h"
#include "GameFramework/PlayerController.h"
#include "Engine/LocalPlayer.h"

AMilWorldActor::AMilWorldActor()
{
	PrimaryActorTick.bCanEverTick = false;
}

void AMilWorldActor::BeginPlay()
{
	Super::BeginPlay();
	if (!Description)
	{
		// Leere Grundkarte (W-M8): die Welt wird beim Aufbau der Aufstellung erzeugt (Startwert und Parameter)
		UE_LOG(LogMilSim, Log, TEXT("Weltbauer: keine Beschreibung in der Karte - die Welt kommt aus der Aufstellung"));
		return;
	}
	UMilWorldSubsystem* WorldSubsystem = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	FString Reason;
	if (!WorldSubsystem || !WorldSubsystem->Build(Description, &Reason))
	{
		UE_LOG(LogMilSim, Error, TEXT("Weltbauer: %s"), *Reason);
	}
}

bool UMilWorldSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilWorldSubsystem::Clear()
{
	if (AMilTerrainActor* Actor = Terrain.Get())
	{
		Actor->Destroy();
	}
	for (const TWeakObjectPtr<AMilRoadActor>& Road : Roads)
	{
		if (Road.IsValid())
		{
			Road->Destroy();
		}
	}
	for (const TWeakObjectPtr<AMilStructureActor>& Structure : Structures)
	{
		if (Structure.IsValid())
		{
			Structure->Destroy();
		}
	}
	if (AMilInstancedStructures* Instanced = InstancedStructures.Get())
	{
		Instanced->Destroy();
	}
	InstancedStructures.Reset();
	for (const TWeakObjectPtr<AMilDepotActor>& Depot : Depots)
	{
		if (Depot.IsValid())
		{
			Depot->Destroy();
		}
	}
	Depots.Reset();
	for (const TWeakObjectPtr<AMilSurfaceVolume>& Volume : WaterVolumes)
	{
		if (Volume.IsValid())
		{
			Volume->Destroy();
		}
	}
	WaterVolumes.Reset();
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		for (AActor* Invoker : Invokers)
		{
			if (Invoker)
			{
				Navigation->UnregisterInvoker(*Invoker);
				Invoker->Destroy();
			}
		}
	}
	Invokers.Reset();
	InterestPoints.Reset();
	Terrain.Reset();
	Roads.Reset();
	Structures.Reset();
	Description.Reset();
}

bool UMilWorldSubsystem::Build(const UMilWorldDescription* InDescription, FString* OutReason)
{
	auto Fail = [OutReason](const FString& Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	UWorld* World = GetWorld();
	if (!InDescription || !World)
	{
		return Fail(TEXT("keine Weltbeschreibung"));
	}
	TArray<FString> Problems;
	if (!InDescription->Validate(Problems))
	{
		return Fail(FString::Printf(TEXT("Weltbeschreibung fehlerhaft: %s"), *FString::Join(Problems, TEXT("; "))));
	}
	Clear();
	Description = InDescription;
	// Spieltest 2026-11-16 ("Uebergang ins Gefecht dauert ueber eine Minute"): Dauer je Abschnitt im Log
	double PhaseStart = FPlatformTime::Seconds();
	TArray<FString> Phases;
	auto Phase = [&PhaseStart, &Phases](const TCHAR* Name)
	{
		const double Now = FPlatformTime::Seconds();
		Phases.Add(FString::Printf(TEXT("%s %.0f ms"), Name, (Now - PhaseStart) * 1000.0));
		PhaseStart = Now;
	};

	// KG-M2: Fortschritt (Anteile siehe MilLoadProgress.h)
	namespace LP = MilSim::LoadProgress;
	LP::Report(LP::GeneratorEnd, FText::FromString(TEXT("Gelaende wird aufgebaut")));

	// Gelaende
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector2D Origin = InDescription->OriginCm();
	AMilTerrainActor* TerrainActor = World->SpawnActor<AMilTerrainActor>(AMilTerrainActor::StaticClass(),
		FTransform(FVector(Origin.X, Origin.Y, 0.f)), Params);
	if (!TerrainActor)
	{
		return Fail(TEXT("Gelaende konnte nicht erzeugt werden"));
	}
	TerrainActor->BuildFrom(*InDescription, InDescription->bStreamTerrain);
	Terrain = TerrainActor;
	Phase(TEXT("Gelaende"));

	// Bruecken (Kapitel BR, BR-M2): Die Fahrbahn liegt auf Uferhoehe - auf dem hoeheren der beiden Enden der
	// Querachse -, nicht auf der Gelaendehoehe der Mitte (die ist die Flusssohle). Das Strassenband laeuft im
	// Grundriss einer Bruecke ueber die Fahrbahn statt hinab ins Bett.
	struct FDeck { FVector2D Location; float Yaw; FVector2D Half; float Z; };
	TArray<FDeck> Decks;
	for (const FMilWorldStructure& Entry : InDescription->Structures)
	{
		const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (Definition && Definition->BridgeLoadTons > 0.f)
		{
			const FVector2D Axis(FMath::Cos(FMath::DegreesToRadians(Entry.Yaw)), FMath::Sin(FMath::DegreesToRadians(Entry.Yaw)));
			const FVector2D EndA = Entry.Location - Axis * Definition->HalfExtent.X;
			const FVector2D EndB = Entry.Location + Axis * Definition->HalfExtent.X;
			const float Z = FMath::Max(GetHeightAt(FVector(EndA, 0.f)), GetHeightAt(FVector(EndB, 0.f)));
			Decks.Add({ Entry.Location, Entry.Yaw, Definition->HalfExtent, Z + FMath::Max(Definition->Height, 10.f) });
		}
	}
	auto RoadHeightAt = [this, &Decks](const FVector2D& At)
	{
		for (const FDeck& Deck : Decks)
		{
			if (MilSim::Structure::Contains(FVector(Deck.Location, 0.f), Deck.Yaw, Deck.Half, FVector(At, 0.f), 0.f))
			{
				return Deck.Z;
			}
		}
		return GetHeightAt(FVector(At.X, At.Y, 0.f));
	};
	// Strassen: Punkte folgen dem Gelaende
	LP::Report(LP::TerrainEnd, FText::FromString(TEXT("Strassen werden gebaut")));
	int32 RoadNumber = 0;
	for (const FMilWorldRoad& Road : InDescription->Roads)
	{
		if (++RoadNumber % 16 == 0)
		{
			LP::ReportWithin(LP::TerrainEnd, FMath::Lerp(LP::TerrainEnd, LP::RoadsEnd, 0.8f), static_cast<float>(RoadNumber) / InDescription->Roads.Num(),
				FText::FromString(FString::Printf(TEXT("Strassen werden gebaut (%d von %d)"), RoadNumber, InDescription->Roads.Num())));
		}
		if (Road.Points.Num() < 2)
		{
			continue;
		}
		const FVector First(Road.Points[0].X, Road.Points[0].Y, RoadHeightAt(Road.Points[0]));
		AMilRoadActor* Actor = World->SpawnActor<AMilRoadActor>(AMilRoadActor::StaticClass(), FTransform(First), Params);
		if (!Actor)
		{
			continue;
		}
		Actor->RoadClass = static_cast<EMilRoadClass>(FMath::Clamp(Road.RoadClass, 0, 3));
		Actor->Width = Road.Width;
		// KG-M4: auf gestreamten Karten baut die Strasse ihre Abschnitte erst nahe den Interessenpunkten
		Actor->bStreamChunks = InDescription->bStreamTerrain;
		// Spieltest-Befund S3-7: Das Strassenband laeuft zwischen seinen Stuetzpunkten **gerade**, die Hoehe
		// kommt aber nur an den Punkten aus dem Gelaende. Gemessen auf einer erzeugten Welt: Der laengste
		// Abschnitt war 1088 m lang, das Band lag bis zu 6,7 m unter und 1,2 m ueber dem Boden. Darum werden
		// lange Abschnitte unterteilt - je RoadSampleCm ein Stuetzpunkt, der das Gelaende abtastet.
		Actor->Points.Reset();
		for (int32 p = 0; p < Road.Points.Num(); ++p)
		{
			const FVector2D& Point = Road.Points[p];
			const FVector At(Point.X, Point.Y, RoadHeightAt(Point));
			Actor->Points.Add(At - First);
			if (p + 1 >= Road.Points.Num())
			{
				break;
			}
			const FVector2D& Next = Road.Points[p + 1];
			const float Length = static_cast<float>(FVector2D::Distance(Point, Next));
			const int32 Steps = FMath::FloorToInt(Length / RoadSampleCm);
			for (int32 k = 1; k <= Steps; ++k)
			{
				const FVector2D Between = FMath::Lerp(Point, Next, static_cast<float>(k) / (Steps + 1));
				const FVector Sample(Between.X, Between.Y, RoadHeightAt(Between));
				Actor->Points.Add(Sample - First);
			}
		}
		Actor->RerunConstructionScripts();
		Roads.Add(Actor);
	}
	// Vegetation (GR-M5): nicht auf den Strassen
	LP::Report(FMath::Lerp(LP::TerrainEnd, LP::RoadsEnd, 0.8f), FText::FromString(TEXT("Bewuchs wird gesetzt")));
	if (TerrainActor->Vegetation)
	{
		TerrainActor->Vegetation->SetRoads(Roads);
	}
	Phase(TEXT("Strassen"));
	LP::Report(LP::RoadsEnd, FText::FromString(TEXT("Bauwerke werden gesetzt")));

	// Bauwerke: auf dem Gelaende. Gelaendeobjekte mit Daten-Schalter (Hecken) als Instanzen in einem Actor.
	AMilInstancedStructures* Instanced = World->SpawnActor<AMilInstancedStructures>(AMilInstancedStructures::StaticClass(), FTransform::Identity, Params);
	InstancedStructures = Instanced;
	int32 StructureNumber = 0;
	for (const FMilWorldStructure& Entry : InDescription->Structures)
	{
		if (++StructureNumber % 2000 == 0)
		{
			LP::ReportWithin(LP::RoadsEnd, LP::StructuresEnd, static_cast<float>(StructureNumber) / InDescription->Structures.Num(),
				FText::FromString(FString::Printf(TEXT("Bauwerke werden gesetzt (%d von %d)"), StructureNumber, InDescription->Structures.Num())));
		}
		const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Definition)
		{
			UE_LOG(LogMilSim, Warning, TEXT("Weltbauer: Bauwerksdefinition fehlt (%s)"), *Entry.Definition.ToString());
			continue;
		}
		float Height = FMath::Max(Definition->Height, 10.f);
		if (Definition->Floors > 0)
		{
			Height = Definition->Floors * Definition->FloorHeight;
		}
		FVector Ground(Entry.Location.X, Entry.Location.Y, GetHeightAt(FVector(Entry.Location.X, Entry.Location.Y, 0.f)));
		if (Definition->BridgeLoadTons > 0.f)
		{
			// Bruecke auf Uferhoehe (BR-M2): hoeheres Ende der Querachse
			const FVector2D Axis(FMath::Cos(FMath::DegreesToRadians(Entry.Yaw)), FMath::Sin(FMath::DegreesToRadians(Entry.Yaw)));
			Ground.Z = FMath::Max(GetHeightAt(FVector(Entry.Location - Axis * Definition->HalfExtent.X, 0.f)),
				GetHeightAt(FVector(Entry.Location + Axis * Definition->HalfExtent.X, 0.f)));
		}
		if (Instanced && Definition->bWorldInstance && Instanced->Add(*Definition, Ground, Entry.Yaw))
		{
			continue;
		}
		const FTransform Where(FRotator(0.f, Entry.Yaw, 0.f), Ground + FVector(0.f, 0.f, Height * 0.5f));
		// Aufgeschoben erzeugen und die Definition **vor** FinishSpawning setzen: AMilStructureActor meldet
		// sich in BeginPlay beim Pioniersubsystem an und braucht seine Definition dafuer. Mit einem gewoehnlichen
		// SpawnActor lief BeginPlay, bevor die Definition stand - die erzeugten Gebaeude waren der Simulation
		// dann unbekannt: keine Deckung, kein Schutz, kein Besetzen (Spieltest 2026-10-27).
		AMilStructureActor* Actor = World->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Where);
		if (!Actor)
		{
			continue;
		}
		Actor->Definition = Definition;
		Actor->FinishSpawning(Where);
		Structures.Add(Actor);
	}

	Phase(TEXT("Bauwerke"));
	LP::Report(LP::StructuresEnd, FText::FromString(TEXT("Navigation und Gewaesser")));

	// Depots (W-M10): auf dem Gelaende. Aufgeschoben erzeugen wie die Bauwerke - AMilDepotActor meldet sich
	// in BeginPlay bei der Logistik an und braucht Fraktion und Bestand dafuer VORHER.
	// Die Fraktion kommt aus der Aufstellung (Seite 0/1); ohne Aufstellung (Tests, Editorvorschau) gilt die
	// uebliche Zuordnung Blau/Rot.
	{
		const UMilScenarioSubsystem* Scenario = World->GetSubsystem<UMilScenarioSubsystem>();
		static const FGameplayTag DefaultFactions[2] = {
			FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"), false),
			FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"), false) };
		for (const FMilWorldDepot& Entry : InDescription->Depots)
		{
			if (Entry.Side != 0 && Entry.Side != 1)
			{
				UE_LOG(LogMilSim, Warning, TEXT("Weltbauer: Depot ohne Seite uebersprungen"));
				continue;
			}
			const FVector Ground(Entry.Location.X, Entry.Location.Y, GetHeightAt(FVector(Entry.Location.X, Entry.Location.Y, 0.f)));
			const FTransform Where(FRotator::ZeroRotator, Ground + FVector(0.f, 0.f, 75.f));
			AMilDepotActor* Actor = World->SpawnActorDeferred<AMilDepotActor>(AMilDepotActor::StaticClass(), Where);
			if (!Actor)
			{
				continue;
			}
			const bool bFromSetup = Scenario && Scenario->GetSetup().Sides.IsValidIndex(Entry.Side)
				&& Scenario->GetSetup().Sides[Entry.Side].Faction.IsValid();
			Actor->Faction = bFromSetup ? Scenario->GetSetup().Sides[Entry.Side].Faction : DefaultFactions[Entry.Side];
			Actor->DepotName = Entry.DisplayName.IsEmpty() ? FString(TEXT("Depot")) : Entry.DisplayName.ToString();
			Actor->Radius = Entry.Radius;
			Actor->StartStock = Entry.Stock;
			Actor->FinishSpawning(Where);
			Depots.Add(Actor);
		}

		// Befestigungen und Minenfelder der Karte (KE-M4): Front vom eigenen Aufstellungsraum weg (ohne Raum: von der
		// Kartenmitte weg)
		if (!InDescription->Fortifications.IsEmpty() || !InDescription->Minefields.IsEmpty())
		{
			FVector2D Rear[2] = { InDescription->Center, InDescription->Center };
			for (const FMilWorldZone& Zone : InDescription->Zones)
			{
				if (Zone.Side == 0 || Zone.Side == 1)
				{
					Rear[Zone.Side] = Zone.Center;
				}
			}
			const int32 Placed = PlaceFortifications(InDescription->Fortifications, InDescription->Minefields, Rear[0], Rear[1], InDescription->Center);
			UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %d Befestigungen (%d Bauwerke), %d Minenfelder fertig gesetzt"),
				InDescription->Fortifications.Num(), Placed, InDescription->Minefields.Num());
		}
	}
	Phase(TEXT("Depots und Befestigungen"));
	// Grosse Karte (W-M3): Navmesh nur um die Rufer. Das gilt seit dem Spieltest-Befund S3-4 auch fuer grosse
	// Welten **ohne** Gelaende-Streaming: Es haengt an der Flaeche, nicht daran, wie das Gelaende geladen wird.
	if (UsesNavInvokers())
	{
		if (UMilNavigationSystem* Navigation = Cast<UMilNavigationSystem>(FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)))
		{
			const UMilSimSettings* NavSettings = GetDefault<UMilSimSettings>();
			Navigation->ConfigureInvokerNavMesh(NavSettings->InvokerNavTileSize, NavSettings->InvokerNavVehicleCellSize,
				UMilVehicleMovementSubsystem::NavAgentRadius);
		}
		else
		{
			UE_LOG(LogMilSim, Warning, TEXT("Weltbauer: Navigationssystem ist nicht UMilNavigationSystem - das Navmesh waechst ueber die ganze Karte"));
		}
		UpdateInterestPoints();
		UpdateInvokers();
		UE_LOG(LogMilSim, Log, TEXT("Weltbauer: Navmesh nur um %d Rufer (%.0f m Umkreis, Welt %.0f x %.0f m)"),
			Invokers.Num(), InDescription->NavInvokerRadius / 100.f,
			InDescription->HeightField.SizeCm().X / 100.f, InDescription->HeightField.SizeCm().Y / 100.f);
	}
	else if (UMilNavigationSystem* Navigation = Cast<UMilNavigationSystem>(FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)))
	{
		// Kleine Welt: wieder ueber die ganze Karte. Die Einstellung haengt am Navigationssystem, nicht an der
		// Welt - ohne dieses Zuruecksetzen behielte eine kleine Karte die Rufer der vorigen grossen.
		Navigation->SetGenerateOnlyAroundInvokers(false);
	}
	// Gelaende nur um die Interessenpunkte (davon unabhaengig)
	if (InDescription->bStreamTerrain)
	{
		StreamingChanges += TerrainActor->UpdateStreaming(InterestPoints, InDescription->NearRadius, InDescription->FarRadius);
		StreamingChanges += UpdateRoadStreaming(true);
	}
	Phase(TEXT("Navmesh-Rufer"));
	BuildWaterVolumes(*InDescription);
	Phase(TEXT("Wasser"));
	LP::Report(LP::WorldEnd, FText::FromString(TEXT("Kraefte werden aufgestellt")));
	// Die Minimap richtet sich nach der Spielfeldgroesse - sie muss ihren Ausschnitt jetzt neu bestimmen
	if (UMilMinimapSubsystem* Minimap = World->GetSubsystem<UMilMinimapSubsystem>())
	{
		Minimap->Invalidate();
	}
	UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %s gebaut (%.0f x %.0f m, %d Eckpunkte, %d Strassen, %d Bauwerke)"),
		*InDescription->GetName(), InDescription->SizeMeters().X, InDescription->SizeMeters().Y,
		TerrainActor->NumVertices, Roads.Num(), NumBuiltStructures());
	UE_LOG(LogMilSim, Log, TEXT("Weltbauer: davon %d Gelaendeobjekte als Instanzen"), NumInstancedStructures());
	UE_LOG(LogMilSim, Log, TEXT("Weltbauer: Dauer %s"), *FString::Join(Phases, TEXT(", ")));
	return true;
}

void UMilWorldSubsystem::BuildWaterVolumes(const UMilWorldDescription& InDescription)
{
	// Wasser sperrt die Wegsuche (wie die hand gesetzten Untergrund-Volumen auf den gebauten Karten): Soldaten und
	// Landfahrzeuge planen nicht hinein, sie nehmen Bruecke oder Furt (UMilEngineeringSubsystem::PlanViaCrossung)
	// oder schwimmen. Ohne diese Quader fuehrt das Navmesh mitten durch Fluss und See.
	// Damit nicht je Zelle ein Actor entsteht, werden gleiche Zellen zu moeglichst grossen Rechtecken zusammengefasst
	// (zeilenweise Laeufe, danach gleiche Laeufe nach oben verschmolzen).
	UWorld* World = GetWorld();
	const FMilWorldSurfaceMap& Map = InDescription.SurfaceMap;
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	if (!World || !Map.IsValid() || !Water.IsValid())
	{
		return;
	}
	const int32 WaterIndex = Map.Legend.IndexOfByKey(Water);
	if (WaterIndex == INDEX_NONE)
	{
		return;
	}
	const FVector2D Origin = InDescription.OriginCm();
	TArray<uint8> Done;
	Done.Init(0, Map.Cells.Num());
	// Bruecken und Furten bleiben frei: Ueber eine Querung muss das Navmesh durchgehen, sonst endet jeder Weg am
	// Ufer (Spieltest 2026-10-25). Ihre Grundflaeche samt Rand wird aus den Wasserzellen ausgenommen.
	// Gedrehter Grundriss plus 6 m Auffahrt (Kapitel BR, 2026-11-13): Vorher ein achsparalleles Quadrat um den
	// Umkreis - bei einer 90-m-Bruecke blieb so ein Wasserquadrat von 100 x 100 m offen.
	struct FCrossingArea { FVector Location; float Yaw; FVector2D Half; };
	TArray<FCrossingArea> Crossings;
	for (const FMilWorldStructure& Entry : InDescription.Structures)
	{
		const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Definition || (Definition->BridgeLoadTons <= 0.f && !Definition->bFord))
		{
			continue;
		}
		Crossings.Add({ FVector(Entry.Location, 0.f), Entry.Yaw, Definition->HalfExtent });
	}
	auto IsCrossing = [&Crossings](const FVector2D& At)
	{
		for (const FCrossingArea& Area : Crossings)
		{
			if (MilSim::Structure::Contains(Area.Location, Area.Yaw, Area.Half, FVector(At, 0.f), 600.f))
			{
				return true;
			}
		}
		return false;
	};
	const FVector2D OriginForCells = InDescription.OriginCm();
	auto IsWater = [&Map, &Done, WaterIndex, &IsCrossing, OriginForCells](int32 X, int32 Y)
	{
		const int32 Index = Y * Map.CountX + X;
		if (Map.Cells[Index] != WaterIndex || Done[Index])
		{
			return false;
		}
		const FVector2D Centre(OriginForCells.X + (X + 0.5f) * Map.CellSize, OriginForCells.Y + (Y + 0.5f) * Map.CellSize);
		return !IsCrossing(Centre);	// Bruecke/Furt bleibt offen
	};
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	int32 Cells = 0;
	for (int32 Y = 0; Y < Map.CountY; ++Y)
	{
		for (int32 X = 0; X < Map.CountX; ++X)
		{
			if (!IsWater(X, Y))
			{
				continue;
			}
			int32 X1 = X;
			while (X1 + 1 < Map.CountX && IsWater(X1 + 1, Y))
			{
				++X1;
			}
			int32 Y1 = Y;
			bool bGrow = true;
			while (bGrow && Y1 + 1 < Map.CountY)
			{
				for (int32 Probe = X; Probe <= X1 && bGrow; ++Probe)
				{
					bGrow = IsWater(Probe, Y1 + 1);
				}
				if (bGrow)
				{
					++Y1;
				}
			}
			for (int32 Row = Y; Row <= Y1; ++Row)
			{
				for (int32 Column = X; Column <= X1; ++Column)
				{
					Done[Row * Map.CountX + Column] = 1;
					++Cells;
				}
			}
			// Rechteck in Weltkoordinaten; Hoehe aus dem Gelaende, damit der Quader die Oberflaeche wirklich schneidet
			const FVector2D Min(Origin.X + X * Map.CellSize, Origin.Y + Y * Map.CellSize);
			const FVector2D Max(Origin.X + (X1 + 1) * Map.CellSize, Origin.Y + (Y1 + 1) * Map.CellSize);
			const FVector2D Centre = (Min + Max) * 0.5;
			float Lowest = TNumericLimits<float>::Max(), Highest = -TNumericLimits<float>::Max();
			for (int32 Corner = 0; Corner < 5; ++Corner)
			{
				const FVector2D At = Corner == 4 ? Centre
					: FVector2D(Corner % 2 == 0 ? Min.X : Max.X, Corner < 2 ? Min.Y : Max.Y);
				const float Height = InDescription.HeightAt(FVector(At.X, At.Y, 0.f));
				Lowest = FMath::Min(Lowest, Height);
				Highest = FMath::Max(Highest, Height);
			}
			const float Middle = (Lowest + Highest) * 0.5f;
			const float HalfHeight = FMath::Max(400.f, (Highest - Lowest) * 0.5f + 300.f);
			// Aufgeschoben erzeugen: Untergrund und Groesse stehen, bevor OnConstruction die Navmesh-Sperre setzt
			const FTransform At(FVector(Centre.X, Centre.Y, Middle));
			AMilSurfaceVolume* Volume = World->SpawnActorDeferred<AMilSurfaceVolume>(AMilSurfaceVolume::StaticClass(), At,
				nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Volume)
			{
				continue;
			}
			Volume->Surface = Water;
			Volume->Priority = 1;
			Volume->bShowWaterPlane = false;	// die Flaeche faerbt das Gelaende schon ein
			Volume->Box->SetBoxExtent(FVector((Max.X - Min.X) * 0.5, (Max.Y - Min.Y) * 0.5, HalfHeight));
			Volume->FinishSpawning(At);
			WaterVolumes.Add(Volume);
		}
	}
	if (!WaterVolumes.IsEmpty())
	{
		UE_LOG(LogMilSim, Log, TEXT("Weltbauer: %d Wassersperren aus %d Zellen"), WaterVolumes.Num(), Cells);
	}
}

bool UMilWorldSubsystem::IsWaterBlockedAt(const FVector& Location) const
{
	for (const TWeakObjectPtr<AMilSurfaceVolume>& Volume : WaterVolumes)
	{
		if (!Volume.IsValid())
		{
			continue;
		}
		const FVector Local = Location - Volume->GetActorLocation();
		const FVector Extent = Volume->Box->GetScaledBoxExtent();
		if (FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y)
		{
			return true;	// in der Ebene getroffen; die Hoehe deckt das Gelaende der Zelle ab
		}
	}
	return false;
}

bool UMilWorldSubsystem::UsesNavInvokers() const
{
	if (!Description.IsValid())
	{
		return false;
	}
	if (Description->bStreamTerrain)
	{
		return true;
	}
	const FVector2D Size = Description->HeightField.SizeCm() / 100.f;	// Meter
	return Size.X * Size.Y > NavInvokerFromAreaSquareMeters;
}

void UMilWorldSubsystem::SimulateStep(float StepSeconds)
{
	// Die Rufer wandern mit den Einheiten und der Kamera; das Gelaende-Streaming haengt daran nur, wenn die
	// Welt es eingeschaltet hat.
	if (!UsesNavInvokers())
	{
		return;
	}
	StreamingCooldown -= StepSeconds;
	if (StreamingCooldown > 0.f)
	{
		return;
	}
	StreamingCooldown = StreamingInterval;
	UpdateInterestPoints();
	UpdateInvokers();
	if (IsStreaming() && Terrain.IsValid())
	{
		StreamingChanges += Terrain->UpdateStreaming(InterestPoints, Description->NearRadius, Description->FarRadius);
		StreamingChanges += UpdateRoadStreaming(false);
	}
}

int32 UMilWorldSubsystem::UpdateRoadStreaming(bool bUnlimited)
{
	using namespace MilSim::Roads;
	int32 Changes = 0;
	struct FWant { AMilRoadActor* Road; int32 Chunk; float Distance; };
	TArray<FWant> Wanted;
	for (const TWeakObjectPtr<AMilRoadActor>& Weak : Roads)
	{
		AMilRoadActor* Road = Weak.Get();
		if (!Road || !Road->bStreamChunks)
		{
			continue;
		}
		for (int32 c = 0; c < Road->NumChunks(); ++c)
		{
			const float Distance = Road->ChunkDistance(c, InterestPoints);
			if (Road->IsChunkBuilt(c))
			{
				if (Distance > StreamRadiusCm * StreamReleaseFactor)
				{
					Road->ReleaseChunk(c);
					++Changes;
				}
			}
			else if (Distance <= StreamRadiusCm)
			{
				Wanted.Add({ Road, c, Distance });
			}
		}
	}
	// die naechsten zuerst; im Spiel nur so viele, wie ins Zeitbudget passen (der Rest im naechsten Schritt)
	Wanted.Sort([](const FWant& A, const FWant& B) { return A.Distance < B.Distance; });
	const double Start = FPlatformTime::Seconds();
	for (const FWant& Want : Wanted)
	{
		if (!bUnlimited && Changes > 0 && (FPlatformTime::Seconds() - Start) * 1000.0 > StreamBudgetMs)
		{
			break;
		}
		Want.Road->BuildChunk(Want.Chunk);
		++Changes;
	}
	return Changes;
}

void UMilWorldSubsystem::CountRoadChunks(int32& OutBuilt, int32& OutTotal) const
{
	OutBuilt = OutTotal = 0;
	for (const TWeakObjectPtr<AMilRoadActor>& Weak : Roads)
	{
		if (const AMilRoadActor* Road = Weak.Get())
		{
			OutBuilt += Road->NumBuiltChunks();
			OutTotal += Road->NumChunks();
		}
	}
}

void UMilWorldSubsystem::UpdateInterestPoints()
{
	// Haufen bilden: Einheiten und Fahrzeuge in grobe Zellen werfen, die staerksten Zellen gewinnen; dazu die Kamera
	InterestPoints.Reset();
	// Zellgroesse (2026-11-10): hoechstens 0,7 x Umkreis der Rufer. Dann liegt jede Einheit ihrer Zelle im Umkreis
	// des Rufers, der im Schwerpunkt der Zelle steht (groesster Abstand = Zelldiagonale < Umkreis). Frueher waren
	// die Zellen so gross wie der Nahbereich des Gelaendes (1200 m) bei 600 m Umkreis - eine Einheit am Zellrand
	// stand ohne Navmesh. Das fiel nicht auf, solange faelschlich die ganze Karte gebaut wurde.
	const float Cell = FMath::Max(10000.f, FMath::Min(Description->NearRadius, Description->NavInvokerRadius * 0.7f));
	TMap<FIntPoint, TPair<int32, FVector>> Buckets;
	auto Add = [&Buckets, Cell](const FVector& Location)
	{
		TPair<int32, FVector>& Bucket = Buckets.FindOrAdd(FIntPoint(FMath::FloorToInt(Location.X / Cell), FMath::FloorToInt(Location.Y / Cell)));
		Bucket.Key += 1;
		Bucket.Value += Location;
	};
	if (const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>())
	{
		for (const FMilUnitTransform& Transform : Units->GetStore().GetTransforms())
		{
			Add(Transform.Location);
		}
	}
	if (const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		for (const FMilVehicleTransform& Transform : Vehicles->GetStore().GetTransforms())
		{
			Add(Transform.Location);
		}
	}
	Buckets.ValueSort([](const TPair<int32, FVector>& A, const TPair<int32, FVector>& B) { return A.Key > B.Key; });
	for (const TPair<FIntPoint, TPair<int32, FVector>>& Bucket : Buckets)
	{
		if (InterestPoints.Num() >= MaxInterestPoints)
		{
			break;
		}
		InterestPoints.Add(Bucket.Value.Value / FMath::Max(1, Bucket.Value.Key));
	}
	// Blickpunkt des Spielers (Kamera): damit das Gelaende auch dort steht, wo niemand ist
	if (const APlayerController* Controller = GetWorld()->GetFirstPlayerController())
	{
		FVector Location;
		FRotator Rotation;
		Controller->GetPlayerViewPoint(Location, Rotation);
		InterestPoints.Add(FVector(Location.X, Location.Y, GetHeightAt(Location)));
	}
}

void UMilWorldSubsystem::UpdateInvokers()
{
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation)
	{
		return;
	}
	const float Radius = Description->NavInvokerRadius;
	// Je Interessenpunkt ein Rufer; ueberzaehlige werden abgemeldet
	while (Invokers.Num() > InterestPoints.Num())
	{
		AActor* Invoker = Invokers.Pop();
		if (Invoker)
		{
			Navigation->UnregisterInvoker(*Invoker);
			Invoker->Destroy();
		}
	}
	for (int32 k = 0; k < InterestPoints.Num(); ++k)
	{
		if (!Invokers.IsValidIndex(k) || !Invokers[k])
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AActor* Invoker = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform(InterestPoints[k]), Params);
			if (!Invoker)
			{
				continue;
			}
			Invoker->SetRootComponent(NewObject<USceneComponent>(Invoker, TEXT("Root")));
			Invoker->GetRootComponent()->RegisterComponent();
			Invoker->GetRootComponent()->SetMobility(EComponentMobility::Movable);
			Invoker->SetActorLabel(FString::Printf(TEXT("NavInvoker_%d"), k));
			Navigation->RegisterInvoker(*Invoker, Radius, Radius * 1.5f, FNavAgentSelector(), ENavigationInvokerPriority::Default);
			Invokers.SetNum(FMath::Max(Invokers.Num(), k + 1));
			Invokers[k] = Invoker;
		}
		Invokers[k]->SetActorLocation(InterestPoints[k]);
	}
}

float UMilWorldSubsystem::CoarseCost(const FVector& Location, float MaxSlopeDegrees) const
{
	// Kosten und Wege rechnet die Weltbeschreibung (W-M4: dieselbe Quelle wie das Pruefwerkzeug im Editor)
	return HasRelief() ? Description->CoarseCost(Location, MaxSlopeDegrees, CoarseCellSize) : 0.f;
}

int32 UMilWorldSubsystem::NumBuiltStructures() const
{
	return Structures.Num() + NumInstancedStructures();
}

int32 UMilWorldSubsystem::NumInstancedStructures() const
{
	return InstancedStructures.IsValid() ? InstancedStructures->NumInstances() : 0;
}

bool UMilWorldSubsystem::FindCoarsePath(const FVector& From, const FVector& To, float MaxSlopeDegrees, TArray<FVector>& OutPoints) const
{
	OutPoints.Reset();
	return HasRelief() && Description->FindCoarsePath(From, To, MaxSlopeDegrees, CoarseCellSize, OutPoints);
}

bool UMilWorldSubsystem::GenerateAndBuild(const FMilWorldGenParams& Params, FMilWorldGenReport* OutReport, FString* OutReason)
{
	GeneratedDescription = NewObject<UMilWorldDescription>(this);
	const FMilWorldGenReport Report = UMilWorldGenerator::GenerateWorld(GeneratedDescription, Params);
	if (OutReport)
	{
		*OutReport = Report;
	}
	UE_LOG(LogMilSim, Log, TEXT("Weltgenerierung (Startwert %d): %.0f x %.0f m, %d Orte, %d Gebaeude, %.1f km Strasse, %d Bruecken, "
		"%d Waldzellen, %d Ziele in %.0f ms"), Params.Seed, Params.SizeMetersX, Params.SizeMetersY, Report.Settlements,
		Report.Buildings, Report.RoadKilometers, Report.Bridges, Report.ForestCells, Report.Objectives, Report.Seconds * 1000.f);
	return Build(GeneratedDescription, OutReason);
}

FVector UMilWorldSubsystem::GroundAt(const FVector2D& At) const
{
	if (HasRelief())
	{
		return FVector(At.X, At.Y, GetHeightAt(FVector(At.X, At.Y, 0.f)));
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilFortGround), false);
	if (GetWorld() && GetWorld()->LineTraceSingleByChannel(Hit, FVector(At.X, At.Y, 100000.f), FVector(At.X, At.Y, -100000.f), ECC_WorldStatic, Params))
	{
		return Hit.ImpactPoint;
	}
	return FVector(At.X, At.Y, 0.f);
}

int32 UMilWorldSubsystem::PlaceFortifications(TConstArrayView<FMilWorldFortification> InFortifications, TConstArrayView<FMilWorldMinefield> InMinefields,
	const FVector2D& RearBlue, const FVector2D& RearRed, const FVector2D& RearNeutral)
{
	UWorld* World = GetWorld();
	UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	if (!Engineering)
	{
		return 0;
	}
	const UMilScenarioSubsystem* Scenario = World->GetSubsystem<UMilScenarioSubsystem>();
	static const FGameplayTag DefaultFactions[2] = {
		FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"), false),
		FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Red"), false) };
	auto FactionOf = [Scenario](int32 Side)
	{
		if (Side != 0 && Side != 1)
		{
			return FGameplayTag();
		}
		const bool bFromSetup = Scenario && Scenario->GetSetup().Sides.IsValidIndex(Side) && Scenario->GetSetup().Sides[Side].Faction.IsValid();
		return bFromSetup ? Scenario->GetSetup().Sides[Side].Faction : DefaultFactions[Side];
	};
	int32 Placed = 0;
	// Gelaendekacheln mit Gruben erst am Ende einmal neu bauen (vorher je Grabenstueck - rund 45 ms je Stueck)
	AMilTerrainActor* DigTerrain = Terrain.Get();
	if (DigTerrain)
	{
		DigTerrain->BeginDigBatch();
	}
	ON_SCOPE_EXIT
	{
		if (DigTerrain)
		{
			DigTerrain->EndDigBatch();
		}
	};
	// Spieltest 2026-11-16: zwei Durchgaenge - erst die Linien (Graeben), dann die Einzelbauwerke, damit diese in einen
	// Graben eingebaut werden koennen, der in der Liste erst nach ihnen steht
	for (int32 Pass = 0; Pass < 2; ++Pass)
	for (const FMilWorldFortification& Entry : InFortifications)
	{
		if (Entry.IsLine() != (Pass == 0))
		{
			continue;
		}
		const UMilStructureDefinition* Definition = Entry.Definition.LoadSynchronous();
		if (!Definition || Entry.Points.IsEmpty())
		{
			UE_LOG(LogMilSim, Warning, TEXT("Befestigung ohne Definition bzw. Punkte uebersprungen (%s)"), *Entry.Definition.ToString());
			continue;
		}
		const FGameplayTag Faction = FactionOf(Entry.Side);
		if (Entry.IsLine())
		{
			const FVector2D From = Entry.Side == 0 ? RearBlue : Entry.Side == 1 ? RearRed : RearNeutral;
			TArray<FVector> Points;
			for (const FVector2D& Point : Entry.Points)
			{
				Points.Add(GroundAt(Point));
			}
			// Spieltest 2026-11-15: gezogene Linien ohne Zittern, zu kurze Strecken und spitze Knicke (falsche Ecken)
			MilSim::Line::Simplify(Points, 100.0, FMath::Max(800.0, 2.0 * Definition->GetLineSegmentLength()));
			Placed += Engineering->PlaceFinishedLine(*Definition, Points, GroundAt(From), Entry.bFlip, Faction);
		}
		else
		{
			// Am Graben (Reichweite wie beim Bauen im Spiel): eingebaut - hinein, davor, dahinter bzw. darueber, mit
			// Durchgang und Verbindungsgraben; sonst frei, Kampfstaende und Bunker mit Eingangsgraben
			const FVector At = GroundAt(Entry.Points[0]);
			int32 Index = Definition->bTrenchAttach ? Engineering->PlaceFinishedAttached(*Definition, At, Entry.bOver, Faction) : INDEX_NONE;
			Index = Index != INDEX_NONE ? Index : Engineering->PlaceFinishedStructure(*Definition, At, Entry.Yaw, Faction);
			Placed += Index != INDEX_NONE ? 1 : 0;
		}
	}
	for (const FMilWorldMinefield& Entry : InMinefields)
	{
		FMilMinefieldState Field;
		Field.Location = GroundAt(Entry.Center);
		Field.HalfExtent = Entry.HalfExtent;
		Field.Yaw = Entry.Yaw;
		Field.Faction = FactionOf(Entry.Side);
		Field.bAntiPersonnel = Entry.bAntiPersonnel;
		Field.Mines = Entry.Mines;
		Field.MinesTarget = Entry.Mines;
		Field.FullDensityPerMeter = Entry.bAntiPersonnel ? 0.15f : 0.1f;
		Field.DensityPerMeter = Field.FullDensityPerMeter;
		if (Entry.bAntiPersonnel)
		{
			Field.Damage = 120.f;		// wie beim Verlegen (StartLayMinefield)
			Field.Penetration = 3.f;
		}
		Field.RandomSeed = static_cast<int32>(GetTypeHash(Entry.Center));
		Engineering->RegisterMinefield(Field);
	}
	return Placed;
}

float UMilWorldSubsystem::GetHeightAt(const FVector& Location, float Fallback) const
{
	return HasRelief() ? Description->HeightAt(Location) : Fallback;
}

float UMilWorldSubsystem::GetSlopeDegreesAt(const FVector& Location) const
{
	return HasRelief() ? Description->SlopeDegreesAt(Location) : 0.f;
}

FGameplayTag UMilWorldSubsystem::GetSurfaceAt(const FVector& Location) const
{
	return HasSurfaceMap() && Description->Contains(Location) ? Description->SurfaceAt(Location) : FGameplayTag();
}

TConstArrayView<FMilWorldZone> UMilWorldSubsystem::GetZones() const
{
	return Description.IsValid() ? TConstArrayView<FMilWorldZone>(Description->Zones) : TConstArrayView<FMilWorldZone>();
}

const FMilWorldZone* UMilWorldSubsystem::FindDeploymentZone(int32 Side) const
{
	return GetZones().FindByPredicate([Side](const FMilWorldZone& Zone) { return Zone.Side == Side; });
}
