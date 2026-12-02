#include "MilEngineeringSubsystem.h"
#include "Algo/Unique.h"
#include "MilTraining.h"
#include "MilTerrainActor.h"
#include "MilCoverBuild.h"
#include "MilSaveGame.h"
#include "Engine/World.h"
#include "MilCover.h"
#include "MilCoverSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilSimLog.h"
#include "MilSimulationSubsystem.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilCommandSubsystem.h"
#include "MilLogisticsSubsystem.h"
#include "MilRoomFire.h"
#include "MilSimSettings.h"
#include "MilStructureActor.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilGameplayTags.h"
#include "MilSurfaceSubsystem.h"
#include "NavigationSystem.h"
#include "MilCombatSubsystem.h"
#include "MilOrgAISubsystem.h"
#include "MilOrganizationSubsystem.h"
#include "HAL/IConsoleManager.h"
#include "MilScenarioSettingsActor.h"
#include "MilFormationSubsystem.h"
#include "MilSettlement.h"
#include "Components/BoxComponent.h"
#include "MilSmokeSubsystem.h"
#include "MilWeaponDefinition.h"
#include "MilSpatialGrid.h"
#include "MilNavigationUtils.h"
#include "MilRoadActor.h"
#include "MilWorldSubsystem.h"
#include "MilWorldDescription.h"

bool UMilEngineeringSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilEngineeringSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();
}

void UMilEngineeringSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	GetBuildableDefinitions();
}

void UMilEngineeringSubsystem::StructureGridCells(const FVector& Location, const FVector2D& Half, TArray<FIntPoint>& OutCells)
{
	OutCells.Reset();
	// Umriss unabhaengig von der Drehung: halbe Diagonale. Etwas zu gross, aber nie zu klein - eine zu kleine
	// Abdeckung wuerde eine Ueberlappung uebersehen, und das waere ein Bauwerk im anderen.
	const float Reach = Half.Size();
	const int32 MinX = FMath::FloorToInt((Location.X - Reach) / StructureGridCellCm);
	const int32 MaxX = FMath::FloorToInt((Location.X + Reach) / StructureGridCellCm);
	const int32 MinY = FMath::FloorToInt((Location.Y - Reach) / StructureGridCellCm);
	const int32 MaxY = FMath::FloorToInt((Location.Y + Reach) / StructureGridCellCm);
	for (int32 X = MinX; X <= MaxX; ++X)
	{
		for (int32 Y = MinY; Y <= MaxY; ++Y)
		{
			OutCells.Add(FIntPoint(X, Y));
		}
	}
}

void UMilEngineeringSubsystem::AddToStructureGrid(const int32 Index)
{
	if (!Structures.IsValidIndex(Index) || !Structures[Index].Definition)
	{
		return;
	}
	TArray<FIntPoint> Cells;
	StructureGridCells(Structures[Index].Location, Structures[Index].Definition->HalfExtent, Cells);
	for (const FIntPoint& Cell : Cells)
	{
		StructureGrid.FindOrAdd(Cell).Add(Index);
	}
}

int32 UMilEngineeringSubsystem::RegisterStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction,
	float BuildProgress, AActor* Actor)
{
	FMilStructureState State;
	State.Definition = &Definition;
	State.Location = Location;
	State.Yaw = Yaw;
	State.Faction = Faction;
	State.Health = Definition.MaxHealth * Definition.InitialHealthFraction; // H2-M7: Ruinen vorbeschaedigt
	State.BuildProgress = FMath::Clamp(BuildProgress, 0.f, 1.f);
	State.Actor = Actor;
	KeepDefinitions.AddUnique(&Definition);
	NumSlowingStructures += Definition.VehicleSpeedFactor < 1.f ? 1 : 0;
	const int32 Index = Structures.Add(State);
	AddToStructureGrid(Index);
	if (Definition.InitialHealthFraction < 1.f)
	{
		UpdateDamageStage(Index);
	}
	// Deckungspunkte des Bauwerks (KA-M2): Plaetze **aller** Geschosse einschliesslich Keller und Dach, dazu die
	// Aussenwaende. Vorher bekamen nur Feldbefestigungen (Floors == 0) Punkte - ein Gebaeude lieferte keinen
	// einzigen, weil der Deckungspunkt kein Geschoss kannte. Plaetze liegen im Bauwerk und werden nicht auf das
	// Navmesh projiziert, Wandpunkte schon (sie gelten nur, wenn man sie erreichen kann).
	if (CoverSubsystem)
	{
		TArray<FMilCoverPoint> SlotPoints;
		for (const FMilStructureSlot& Slot : Definition.GetSlots())
		{
			SlotPoints.Add(MilSim::Cover::PointForSlot(Slot, Location, Yaw, Definition.FloorHeight, Index));
		}
		if (!SlotPoints.IsEmpty())
		{
			CoverSubsystem->AddPoints(SlotPoints, false);
		}
		if (Definition.Floors > 0 || Definition.bSolid || Definition.GetTotalHeight() >= MilSim::Cover::HighCoverHeight)
		{
			TArray<FMilCoverPoint> WallPoints;
			MilSim::Cover::AppendWallPoints(Location, Yaw, Definition.HalfExtent, Definition.GetTotalHeight(), Index, WallPoints);
			CoverSubsystem->AddPoints(WallPoints, true);
		}
	}
	UE_LOG(LogMilSim, Verbose, TEXT("Bauwerk %s bei %s (%s, %d Plaetze)"), *Definition.DisplayName.ToString(), *Location.ToCompactString(),
		Faction.IsValid() ? *Faction.ToString() : TEXT("neutral"), Definition.Slots.Num());
	return Index;
}

void UMilEngineeringSubsystem::SimulateStep(float StepSeconds)
{
	UpdateIndoorWalkers(StepSeconds); // jeden Schritt (fluessige Bewegung), nur Soldaten auf dem Weg zum Platz
	UpdateTunnelTravelers(StepSeconds);	// FW-M6
	Accumulator += StepSeconds;
	if (Accumulator < UpdateSeconds)
	{
		return;
	}
	Accumulator -= UpdateSeconds;
	// Ohne Bauwerke, Minen und Sprengfallen nur die Pionier-KI (Z-M6: sie kann die ersten anlegen)
	if (!Structures.IsEmpty() || !Minefields.IsEmpty() || !IEDs.IsEmpty())
	{
		UpdateBuildingOccupants();
		UpdateFires();
		UpdateExtinguish();	// KA-M10
		UpdateDemolitions();	// Kapitel BR
		UpdateBridgeRepairs();
		UpdateClearing();
		UpdateTrenchAssaults();	// GK-M3
		UpdateBarricades();	// S-M3
		UpdateOccupancy();
		UpdateConstruction();
		UpdateBuildLines();	// Graben nach Zeichnung (Korrektur 2026-11-13)
		UpdateAttachments();	// FW-M4: Einbau in Graeben
		UpdateGroupPositions();	// UT-M8: zweite Bauphase der Gruppenstellung
		UpdateMinefields();
		UpdateIEDs();
		UpdateCrushing();
		UpdateLaying();
		UpdateAntiPersonnelMines();
		UpdatePlacing();
	}
	AIAccumulator += UpdateSeconds;
	if (AIAccumulator >= AIEngineeringSeconds)
	{
		AIAccumulator -= AIEngineeringSeconds;
		UpdateAIEngineering();
	}
}

void UMilEngineeringSubsystem::UpdateOccupancy()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	StructureOfUnit.Init(INDEX_NONE, Store.Num());
	for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
	{
		const int32 i = Store.IndexOf(Pair.Key);
		if (i != INDEX_NONE && Pair.Value.bInside)
		{
			StructureOfUnit[i] = Pair.Value.Structure; // Gebaeude (H-M2)
		}
	}
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	const bool bGrid = Simulation && Simulation->GetSpatialGrid().Num() == Store.Num();
	TArray<int32> Candidates;
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		const FMilStructureState& Structure = Structures[s];
		if ((Structure.bDestroyed && !Structure.IsRubble()) || !Structure.Definition
			|| Structure.Definition->bTunnel)	// FW-M6: wer ueber dem Tunnel geht, steht nicht darin
		{
			continue;
		}
		const FVector2D& Half = Structure.Definition->HalfExtent;
		// GK-M1: Stueck einer Grabenlinie - Bereich aus der Linie (Mitte und Laenge des Stuecks)
		const bool bLine = TrenchLines.IsValidIndex(Structure.TrenchLine);
		FVector QueryCenter = Structure.Location;
		float QueryRadius = static_cast<float>(Half.Size()) + 100.f;
		if (bLine)
		{
			const FMilTrenchLineState& LineState = TrenchLines[Structure.TrenchLine];
			FVector2D Pos, T, F;
			float Scale;
			LineState.Line->Frame((Structure.LineS0 + Structure.LineS1) * 0.5f, Pos, T, F, Scale);
			QueryCenter = FVector(Pos, Structure.Location.Z);
			QueryRadius = FMath::Max(QueryRadius, (Structure.LineS1 - Structure.LineS0) * 0.5f + LineState.Profile.FrontOuter + 100.f);
		}
		Candidates.Reset();
		if (bGrid)
		{
			Simulation->GetSpatialGrid().QueryRadius(QueryCenter, QueryRadius, Candidates);
		}
		else
		{
			for (int32 i = 0; i < Store.Num(); ++i) { Candidates.Add(i); }
		}
		for (const int32 i : Candidates)
		{
			if (!Store.GetIdentities().IsValidIndex(i) || StructureOfUnit[i] != INDEX_NONE || CrewSubsystem->IsInVehicle(i)
				|| (Structure.Faction.IsValid() && Store.GetIdentities()[i].Faction != Structure.Faction)
				|| (bLine ? !InTrenchPiece(Structure, Store.GetTransforms()[i].Location, 50.f)
					: !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Half, Store.GetTransforms()[i].Location, 50.f)))
			{
				continue;
			}
			StructureOfUnit[i] = s;
			// FW-M2: Wer ruhend auf dem Wall eines eingegrabenen Grabens steht, rueckt in die Grube - so stehen die
			// Soldaten einer Stellung im Graben und nicht obenauf. Nur ohne Weg (keine Ruckler beim Durchqueren).
			const float Dig = Structure.Definition->DigDepth;
			if (Dig > 0.f && Structure.BuildProgress >= 1.f && !Structure.bDestroyed && HasDigTerrain()
				&& !Store.GetPaths()[i].HasRemainingWaypoints() && MilSim::Health::CanAct(Store.GetHealth()[i]))
			{
				FMilUnitTransform& Transform = UnitSubsystem->GetStoreMutable().GetTransformsMutable()[i];
				FTrenchLocal L;
				if (bLine && GetFloorDropAt(Transform.Location) < Dig * 0.5f && TrenchLocal(Structure, Transform.Location, L))
				{
					// GK-M1: quer zur Linie an die naechste Wand der Grube (Seite bleibt), laengs in den Bereich des Stuecks
					const FMilTrenchLineState& LineState = TrenchLines[Structure.TrenchLine];
					const float Limit = FMath::Max(LineState.Profile.PitHalf - PitInsetCm, 0.f);
					const float S = FMath::Clamp(L.S, Structure.LineS0 + 1.f, Structure.LineS1 - 1.f);
					FVector2D Pos, T, F;
					float Scale;
					LineState.Line->Frame(S, Pos, T, F, Scale);
					const FVector2D Target = Pos + F * FMath::Clamp(L.Lateral, -Limit, Limit);
					Transform.Location.X = Target.X;
					Transform.Location.Y = Target.Y;
				}
				else if (!bLine && GetFloorDropAt(Transform.Location) < Dig * 0.5f)
				{
					const FVector2D Pit = Structure.Definition->GetDigHalfExtent();
					const FRotator Rotation(0.f, Structure.Yaw, 0.f);
					FVector Local = Rotation.UnrotateVector((Transform.Location - Structure.Location) * FVector(1.f, 1.f, 0.f));
					const float Limit = FMath::Max(Pit.X - PitInsetCm, 0.f);
					Local.X = FMath::Clamp(Local.X, -Limit, Limit);
					Local.Y = FMath::Clamp(Local.Y, -Pit.Y, Pit.Y);
					const FVector Target = Structure.Location + Rotation.RotateVector(Local);
					Transform.Location.X = Target.X;
					Transform.Location.Y = Target.Y;
				}
			}
			// S-M7: In einer flachen Stellung (Graben, Schuetzenloch, Sandsackstellung) geht der Soldat in Deckung -
			// er kniet. Dadurch liegt sein Auge unter dem Erdwall: gedeckte Bewegung im Graben, der Wall sperrt die
			// Sicht. Aufgerichtet wird nicht automatisch; wer die Stellung verlaesst, bekommt die Haltung zurueck.
			if (Structure.Definition->CoverSector > 0.f && Structure.Definition->GetTotalHeight() <= 150.f
				&& Structure.Definition->DigDepth < 150.f	// FW-M5: im ganz eingegrabenen Bunker steht man
				&& Store.GetPostures()[i].Current == MilSimTags::Posture_Standing)
			{
				UnitSubsystem->GetStoreMutable().GetPosturesMutable()[i].Current = MilSimTags::Posture_Kneeling;
			}
		}
	}
}

float UMilEngineeringSubsystem::DamageFactor(int32 UnitIndex, EMilStructureThreat Threat, const FVector* Impact, const FVector* From) const
{
	const int32 s = GetStructureOfUnit(UnitIndex);
	if (Structures.IsValidIndex(s) && Structures[s].IsRubble())
	{
		return RubbleProtection().For(Threat); // Truemmer (H-M4)
	}
	if (!Structures.IsValidIndex(s) || Structures[s].bDestroyed || !Structures[s].Definition)
	{
		return 1.f;
	}
	const FMilStructureState& Structure = Structures[s];
	// S-M6: Stellungen mit Deckungssektor schuetzen nur nach vorn. Kommt das Feuer von hinten oder weit von der
	// Seite, wirkt die Deckung nicht (ein Schuetzenloch ist nach hinten offen).
	// GK-M2: Grabenplatz - Front aus der Linie (bzw. umgekehrt), in Deckung zusaetzlich geschuetzt
	const FTrenchPost* Post = Store_FindPost(UnitIndex);
	float CoverYaw = Structure.Yaw;
	if (Post)
	{
		CoverYaw = Post->Yaw;
	}
	else if (TrenchLines.IsValidIndex(Structure.TrenchLine) && UnitSubsystem->GetStore().GetTransforms().IsValidIndex(UnitIndex))
	{
		FTrenchLocal L;
		if (TrenchLocal(Structure, UnitSubsystem->GetStore().GetTransforms()[UnitIndex].Location, L))
		{
			CoverYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(L.Front.Y, L.Front.X)));
		}
	}
	if (From && Structure.Definition->CoverSector > 0.f)
	{
		const FMilUnitStore& Store = UnitSubsystem->GetStore();
		if (Store.GetTransforms().IsValidIndex(UnitIndex))
		{
			const FVector At = Store.GetTransforms()[UnitIndex].Location;
			const FVector2D Delta(From->X - At.X, From->Y - At.Y);
			if (!Delta.IsNearlyZero())
			{
				const float ToShooter = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
				if (FMath::Abs(FMath::FindDeltaAngleDegrees(CoverYaw, ToShooter)) > Structure.Definition->CoverSector)
				{
					return 1.f;	// ungedeckt aus dieser Richtung
				}
			}
		}
	}
	if (Threat == EMilStructureThreat::Indirect && Impact)
	{
		const FMilUnitStore& Store = UnitSubsystem->GetStore();
		if (Store.GetTransforms().IsValidIndex(UnitIndex)
			&& FVector::DistSquared2D(*Impact, Store.GetTransforms()[UnitIndex].Location) <= FMath::Square(Structure.Definition->DirectHitRadius))
		{
			return 1.f; // Volltreffer
		}
	}
	float Factor = MilSim::Structure::DamageFactor(*Structure.Definition, Threat, Structure.BuildProgress,
		Structure.Health / FMath::Max(Structure.Definition->MaxHealth, 1.f));
	// S-M4: Das Geschoss zaehlt mit - Keller schuetzt gegen Steilfeuer und Splitter deutlich besser, Obergeschosse
	// schlechter, auf dem Dach gibt es keine Deckung. Direktes Feuer bleibt unveraendert (die Wand zaehlt dort).
	if (Threat == EMilStructureThreat::Indirect || Threat == EMilStructureThreat::Fragment)
	{
		if (const FOccupant* Occupant = Occupants.Find(UnitSubsystem->GetStore().GetIdentities()[UnitIndex].Id))
		{
			if (Occupant->bInside && Structure.Definition->GetSlots().IsValidIndex(Occupant->Slot))
			{
				const FMilStructureSlot& Slot = Structure.Definition->GetSlots()[Occupant->Slot];
				Factor = FMath::Clamp(Factor * MilFloorProtectionFactor(Slot.Kind, Slot.Floor, Structure.Definition->Floors), 0.f, 1.f);
			}
		}
	}
	if (Post && Post->bCover && Post->bArrived)
	{
		Factor *= Threat == EMilStructureThreat::Indirect || Threat == EMilStructureThreat::Fragment ? TrenchCoverBlast : TrenchCoverDirect;
	}
	return Factor;
}

int32 UMilEngineeringSubsystem::ApplyExplosion(const FVector& Location, float Radius, float BlastDamage, EMilStructureThreat Threat)
{
	int32 Hit = 0;
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		FMilStructureState& Structure = Structures[s];
		if (Structure.bDestroyed || !Structure.Definition
			|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, Radius * 0.5f))
		{
			continue;
		}
		const float Damage = BlastDamage * Structure.Definition->StructureDamage.For(Threat);
		if (Damage <= 0.f)
		{
			continue;
		}
		// FW-M6: unterirdisch (Tunnel) - nur schwere Treffer nahe dem Grundriss
		if (Structure.Definition->MinBlastDamage > 0.f && (Damage < Structure.Definition->MinBlastDamage
			|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, 150.f)))
		{
			continue;
		}
		// Durchbruch (H-M3): Panzerabwehr/Sprengladung an der Wand eines Gebaeudes -> neuer Eingang, Verteidiger unten niedergehalten
		if (Threat == EMilStructureThreat::AntiTank && Structure.Definition->Floors > 0 && !Structure.bDestroyed)
		{
			const FVector Local = FRotator(0.f, -Structure.Yaw, 0.f).RotateVector((Location - Structure.Location) * FVector(1.f, 1.f, 0.f));
			const FVector2D& H = Structure.Definition->HalfExtent;
			FVector Edge(FMath::Clamp(Local.X, -H.X, H.X), FMath::Clamp(Local.Y, -H.Y, H.Y), 0.f);
			const bool bAlongX = H.X - FMath::Abs(Edge.X) < H.Y - FMath::Abs(Edge.Y);
			if (bAlongX) { Edge.X = FMath::Sign(Edge.X == 0.f ? 1.f : Edge.X) * (H.X + 120.f); } else { Edge.Y = FMath::Sign(Edge.Y == 0.f ? 1.f : Edge.Y) * (H.Y + 120.f); }
			const FVector Breach = Structure.Location + FRotator(0.f, Structure.Yaw, 0.f).RotateVector(Edge);
			if (!Structure.Breaches.ContainsByPredicate([&](const FVector& B) { return FVector::DistSquared2D(B, Breach) < FMath::Square(300.f); }))
			{
				Structure.Breaches.Add(Breach);
				// S-M3: der Durchbruch ist jetzt eine echte Luecke - Wand offen, Sicht und Schuss gehen hindurch
				if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
				{
					Actor->AddBreach(Breach);
				}
				UE_LOG(LogMilSim, Log, TEXT("Durchbruch in %s bei %s"), *Structure.Definition->DisplayName.ToString(), *Breach.ToCompactString());
			}
			FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
			for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
			{
				const int32 i = Store.IndexOf(Pair.Key);
				if (i != INDEX_NONE && Pair.Value.Structure == s && Pair.Value.bInside && Structure.Definition->GetSlots()[Pair.Value.Slot].Floor == 0)
				{
					Store.GetMoraleMutable()[i].Suppression = 1.f;
					Store.GetMoraleMutable()[i].TimeSinceSuppressed = 0.f;
				}
			}
		}
		++Hit;
		// Brand (H2-M6): Sprengtreffer entzuenden je nach Entzuendlichkeit
		if (Structure.Definition->Flammability > 0.f && Threat != EMilStructureThreat::Rifle && Structure.Fire <= 0.f
			&& FireRandom.FRand() < FireIgniteChance * Structure.Definition->Flammability)
		{
			Ignite(s);
		}
		Structure.Health -= Damage;
		if (AMilStructureActor* Hit2 = Cast<AMilStructureActor>(Structure.Actor.Get()))
		{
			Hit2->SetCollapseFrom(Location);	// ZG-M1: Stuecke fallen vom Einschlag weg (nur Bild)
		}
		if (Structure.Health > 0.f)
		{
			UpdateDamageStage(s);
			continue;
		}
		DestroyStructure(s);
	}
	return Hit;
}

bool UMilEngineeringSubsystem::Ignite(int32 s, float Intensity, int32 Room)
{
	if (!Structures.IsValidIndex(s) || Structures[s].bDestroyed || !Structures[s].Definition || Structures[s].Fire > 0.f)
	{
		return false;
	}
	FMilStructureState& Structure = Structures[s];
	const float Start = FMath::Clamp(Intensity, 0.01f, 1.f);
	const FMilBuildingLayout& Layout = Structure.Definition->GetLayout();
	Structure.RoomFire.Reset();
	Structure.RoomSmoke.Reset();
	if (!Layout.Rooms.IsEmpty())
	{
		// KA-M10: Es brennt in **einem Raum**, nicht im ganzen Haus. Ohne Vorgabe faengt es im Eingangsraum
		// des Erdgeschosses an (dort schlaegt ein, dort wird gezuendet).
		Structure.RoomFire.Init(0.f, Layout.Rooms.Num());
		Structure.RoomSmoke.Init(0.f, Layout.Rooms.Num());
		int32 StartRoom = Room;
		if (!Layout.Rooms.IsValidIndex(StartRoom))
		{
			StartRoom = 0;
			for (int32 r = 0; r < Layout.Rooms.Num(); ++r)
			{
				if (Layout.Rooms[r].Floor == 0 && Layout.IsEntranceRoom(r))
				{
					StartRoom = r;
					break;
				}
			}
		}
		Structure.RoomFire[StartRoom] = Start;
		Structure.Fire = MilSim::RoomFire::Intensity(Structure.RoomFire);
		UE_LOG(LogMilSim, Log, TEXT("Brand: %s (%d) in Raum %d (Geschoss %d)"), *Structure.Definition->DisplayName.ToString(), s,
			StartRoom, Layout.Rooms[StartRoom].Floor);
	}
	else
	{
		Structure.Fire = Start;
		UE_LOG(LogMilSim, Log, TEXT("Brand: %s (%d) bei %s"), *Structure.Definition->DisplayName.ToString(), s, *Structure.Location.ToCompactString());
	}
	Structure.FireSmokeTimer = 0.f;
	Burning.AddUnique(s);
	return true;
}

void UMilEngineeringSubsystem::UpdateRoomFire(int32 s, float Dt, const FVector& WindDirection, float WindStrength)
{
	FMilStructureState& Structure = Structures[s];
	// Der Grundriss liegt im Gebaeuderahmen (X nach vorn), der Wind in Weltkoordinaten - also zurueckdrehen
	const FVector Local = FRotator(0.f, -Structure.Yaw, 0.f).RotateVector(WindDirection);
	MilSim::RoomFire::Step(Structure.Definition->GetLayout(), GetDefault<UMilSimSettings>()->RoomFire,
		Structure.Definition->Flammability, FVector2D(Local.X, Local.Y).GetSafeNormal(), WindStrength, Dt,
		FireRandom, Structure.RoomFire, Structure.RoomSmoke);
}

float UMilEngineeringSubsystem::GetRoomFire(int32 s, int32 Room) const
{
	return Structures.IsValidIndex(s) && Structures[s].RoomFire.IsValidIndex(Room) ? Structures[s].RoomFire[Room] : 0.f;
}

float UMilEngineeringSubsystem::GetRoomSmoke(int32 s, int32 Room) const
{
	return Structures.IsValidIndex(s) && Structures[s].RoomSmoke.IsValidIndex(Room) ? Structures[s].RoomSmoke[Room] : 0.f;
}

int32 UMilEngineeringSubsystem::NumBurningRooms(int32 s) const
{
	return Structures.IsValidIndex(s) ? MilSim::RoomFire::BurningRooms(Structures[s].RoomFire) : 0;
}

bool UMilEngineeringSubsystem::IsRoomUsable(int32 s, int32 Room) const
{
	if (!Structures.IsValidIndex(s) || Structures[s].bDestroyed)
	{
		return false;
	}
	return MilSim::RoomFire::IsRoomUsable(GetDefault<UMilSimSettings>()->RoomFire, Structures[s].RoomFire,
		Structures[s].RoomSmoke, Room);
}

void UMilEngineeringSubsystem::UpdateFires()
{
	if (Burning.IsEmpty())
	{
		return;
	}
	const float Dt = UpdateSeconds;
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const UMilSmokeSubsystem* SmokeConst = GetWorld()->GetSubsystem<UMilSmokeSubsystem>();
	UMilSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UMilSmokeSubsystem>();
	const FVector Wind = SmokeConst ? SmokeConst->GetWindVelocity() * FVector(1.f, 1.f, 0.f) : FVector::ZeroVector;
	const FVector WindDirection = Wind.GetSafeNormal();
	const float WindStrength = FMath::Clamp(static_cast<float>(Wind.Size()) / 500.f, 0.f, 1.f); // 5 m/s = voller Windeinfluss
	TArray<int32> Current = Burning;
	for (const int32 s : Current)
	{
		FMilStructureState& Structure = Structures[s];
		if (Structure.bDestroyed || Structure.Fire <= 0.f)
		{
			Structure.Fire = 0.f;
			Structure.RoomFire.Reset();
			Structure.RoomSmoke.Reset();
			Burning.Remove(s);
			if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
			{
				Actor->SetFireVisual(0.f);
			}
			continue;
		}
		// KA-M10: Gebaeude mit Grundriss brennen Raum fuer Raum; `Fire` ist dann das Mittel ueber die Raeume
		float Hottest = Structure.Fire;
		if (!Structure.RoomFire.IsEmpty())
		{
			UpdateRoomFire(s, Dt, WindDirection, WindStrength);
			Structure.Fire = MilSim::RoomFire::Intensity(Structure.RoomFire);
			const int32 HottestRoom = MilSim::RoomFire::HottestRoom(Structure.RoomFire);
			Hottest = Structure.RoomFire.IsValidIndex(HottestRoom) ? Structure.RoomFire[HottestRoom] : 0.f;
		}
		else
		{
			Structure.Fire = FMath::Min(1.f, Structure.Fire + FireGrowthPerSecond * Dt);
			Hottest = Structure.Fire;
		}
		if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
		{
			Actor->SetFireVisual(Structure.Fire);
		}
		// Rauch als Sichtsperre (Wolke treibt mit dem Wind)
		Structure.FireSmokeTimer -= Dt;
		if (Smoke && Hottest >= FireEvacuate && Structure.FireSmokeTimer <= 0.f)
		{
			Structure.FireSmokeTimer = FireSmokeSeconds;
			Smoke->AddCloud(Structure.Location + FVector(0.f, 0.f, Structure.Definition->GetTotalHeight()), Structure.Definition->HalfExtent.GetMax() * 1.5f);
		}
		// Besatzung: Schaden, ab FireEvacuate verlassen sie das Gebaeude
		TArray<FMilUnitId> Evacuate;
		for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
		{
			const int32 i = Store.IndexOf(Pair.Key);
			if (i == INDEX_NONE || Pair.Value.Structure != s || !MilSim::Health::CanAct(Store.GetHealth()[i]))
			{
				continue;
			}
			// KA-M10: Der Soldat leidet unter dem Feuer **in seinem Raum**, nicht unter dem Mittel des Hauses,
			// und raeumt, wenn sein Raum unbenutzbar wird (Feuer oder dichter Rauch).
			float Local = Structure.Fire;
			bool bLeave = Structure.Fire >= FireEvacuate;
			if (!Structure.RoomFire.IsEmpty() && Structure.Definition->GetSlots().IsValidIndex(Pair.Value.Slot))
			{
				const int32 Room = RoomOfSlot(*Structure.Definition, Structure.Definition->GetSlots()[Pair.Value.Slot]);
				Local = Structure.RoomFire.IsValidIndex(Room) ? Structure.RoomFire[Room] : 0.f;
				bLeave = Room != INDEX_NONE && !IsRoomUsable(s, Room);
			}
			if (Local > 0.f)
			{
				UnitSubsystem->ApplyDamage(Pair.Key, FireOccupantDamagePerSecond * Local * Dt);
			}
			if (bLeave)
			{
				Evacuate.Add(Pair.Key);
			}
		}
		if (!Evacuate.IsEmpty())
		{
			UE_LOG(LogMilSim, Log, TEXT("Brand: %d Soldaten verlassen %s"), Evacuate.Num(), *Structure.Definition->DisplayName.ToString());
			LeaveBuildings(Evacuate);
		}
		// Ausbreitung auf Nachbarn (Abstand der Grundrisse, mit dem Wind staerker)
		for (int32 t = 0; t < Structures.Num(); ++t)
		{
			const FMilStructureState& Other = Structures[t];
			if (t == s || Other.bDestroyed || !Other.Definition || Other.Definition->Flammability <= 0.f || Other.Fire > 0.f)
			{
				continue;
			}
			const FVector Delta = (Other.Location - Structure.Location) * FVector(1.f, 1.f, 0.f);
			const float Gap = static_cast<float>(Delta.Size()) - (Structure.Definition->HalfExtent.GetMax() + Other.Definition->HalfExtent.GetMax()) * 0.7f;
			if (Gap >= FireSpreadRange)
			{
				continue;
			}
			const float WindFactor = 1.f + 2.f * WindStrength * FMath::Max(0.f, static_cast<float>(FVector::DotProduct(Delta.GetSafeNormal(), WindDirection)));
			const float Chance = FireSpreadChancePerSecond * Structure.Fire * Other.Definition->Flammability * WindFactor
				* FMath::Clamp(1.f - FMath::Max(0.f, Gap) / FireSpreadRange, 0.f, 1.f) * Dt;
			if (FireRandom.FRand() < Chance)
			{
				UE_LOG(LogMilSim, Log, TEXT("Brand greift ueber: %d -> %d"), s, t);
				Ignite(t, 0.1f);
			}
		}
		// Ausbrennen: Schaden am Gebaeude bis zum Einsturz
		Structure.Health -= Structure.Definition->MaxHealth * FireStructureDamagePerSecond * Structure.Fire * Dt;
		if (Structure.Health <= 0.f)
		{
			UE_LOG(LogMilSim, Log, TEXT("Brand: %s (%d) ausgebrannt"), *Structure.Definition->DisplayName.ToString(), s);
			Structure.Fire = 0.f;
			Structure.RoomFire.Reset();
			Structure.RoomSmoke.Reset();
			Burning.Remove(s);
			if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
			{
				Actor->SetFireVisual(0.f);
			}
			DestroyStructure(s);
		}
		else
		{
			UpdateDamageStage(s);
		}
	}
}

const FGameplayTagContainer& UMilEngineeringSubsystem::FireFightingAbilities()
{
	// Loeschen ist Pionierarbeit. Es gibt keinen eigenen Faehigkeitstag dafuer: Ein neuer Tag muesste in jedem
	// Pionier-Data-Asset nachgetragen werden (Editor-Schritt), und jede Pionierausbildung kann einen Brand
	// bekaempfen. Darum genuegt eine der drei Pionierfaehigkeiten.
	static const FGameplayTagContainer Abilities = []()
	{
		FGameplayTagContainer Container;
		Container.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Fortify"), false));
		Container.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Obstacle"), false));
		Container.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Breaching"), false));
		return Container;
	}();
	return Abilities;
}

// ================================================================== Kapitel BR: Bruecken sprengen und instand setzen

int32 UMilEngineeringSubsystem::FindBridgeAt(const FVector& Location, float Range, bool bDestroyed) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		const FMilStructureState& S = Structures[s];
		if (!IsBridge(S.Definition) || S.bDestroyed != bDestroyed || S.BuildProgress < 1.f
			|| !MilSim::Structure::Contains(S.Location, S.Yaw, S.Definition->HalfExtent, Location, Range))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(S.Location, Location);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = s;
		}
	}
	return Best;
}

bool UMilEngineeringSubsystem::HasBridges(bool bDestroyed) const
{
	return Structures.ContainsByPredicate([bDestroyed](const FMilStructureState& S) { return IsBridge(S.Definition) && S.bDestroyed == bDestroyed && S.BuildProgress >= 1.f; });
}

int32 UMilEngineeringSubsystem::DemolitionCharges(const UMilStructureDefinition& Definition)
{
	return FMath::Clamp(FMath::CeilToInt(Definition.HalfExtent.X * 2.f / 2400.f), 1, 6);
}

FVector UMilEngineeringSubsystem::BridgeEndToward(const FMilStructureState& Bridge, const FVector& From) const
{
	const FVector Axis = FRotator(0.f, Bridge.Yaw, 0.f).Vector();
	const float Along = FMath::Max(Bridge.Definition->HalfExtent.X - 200.f, 0.f);
	const FVector EndA = Bridge.Location - Axis * Along;
	const FVector EndB = Bridge.Location + Axis * Along;
	return FVector::DistSquared2D(EndA, From) <= FVector::DistSquared2D(EndB, From) ? EndA : EndB;
}

void UMilEngineeringSubsystem::MoveUnitsTo(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction)
{
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = TArray<FMilUnitId>(Units.GetData(), Units.Num());
		Move.TargetLocation = Target;
		Commands->SubmitRequest(Move);
	}
}

int32 UMilEngineeringSubsystem::StartDemolishBridge(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Bruecke sprengen: %s"), Reason); return INDEX_NONE; };
	const int32 s = FindBridgeAt(Location, 3000.f, false);
	if (s == INDEX_NONE)
	{
		return Fail(TEXT("keine intakte Bruecke am Ziel"));
	}
	if (DemolishTasks.ContainsByPredicate([s](const FDemolishTask& T) { return T.Structure == s; }))
	{
		return Fail(TEXT("die Bruecke wird schon gesprengt"));
	}
	FGameplayTagContainer Demolition;
	Demolition.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Demolition"), false));
	Demolition.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Breaching"), false));
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Workers;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.CanAct(Unit) && !CrewSubsystem->IsInVehicle(i) && UnitSubsystem->HasAnyAbility(Unit, Demolition))
		{
			Workers.Add(Unit);
		}
	}
	if (Workers.IsEmpty())
	{
		return Fail(TEXT("keine Soldaten mit Sprengausbildung zu Fuss"));
	}
	const FMilStructureState& Bridge = Structures[s];
	FVector Centroid = Bridge.Location;
	Store.ComputeCentroid(Workers, Centroid);
	FDemolishTask& Task = DemolishTasks.AddDefaulted_GetRef();
	Task.Structure = s;
	Task.Workers = Workers;
	Task.Faction = Faction;
	Task.Charges = DemolitionCharges(*Bridge.Definition);
	Task.WorkPoint = BridgeEndToward(Bridge, Centroid);
	// Rueckzug: auf der eigenen Seite, DemolishRetreatCm hinter dem Brueckenende
	const FVector Outward = (Task.WorkPoint - Bridge.Location).GetSafeNormal2D();
	Task.Retreat = Task.WorkPoint + Outward * DemolishRetreatCm;
	MoveUnitsTo(Workers, Task.WorkPoint, Faction);
	UE_LOG(LogMilSim, Log, TEXT("Bruecke sprengen: %d Soldaten an %s (%d), %d Ladungen"), Workers.Num(),
		*Bridge.Definition->DisplayName.ToString(), s, Task.Charges);
	return s;
}

void UMilEngineeringSubsystem::UpdateDemolitions()
{
	if (DemolishTasks.IsEmpty())
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FGameplayTag Explosives = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Explosives"), false);
	for (int32 t = DemolishTasks.Num() - 1; t >= 0; --t)
	{
		FDemolishTask& Task = DemolishTasks[t];
		if (!Structures.IsValidIndex(Task.Structure) || Structures[Task.Structure].bDestroyed)
		{
			DemolishTasks.RemoveAt(t);
			continue;
		}
		// Zuender laeuft: nichts haelt die Sprengung mehr auf
		if (Task.Fuse >= 0.f)
		{
			Task.Fuse -= UpdateSeconds;
			if (Task.Fuse <= 0.f)
			{
				const int32 Structure = Task.Structure;
				DemolishTasks.RemoveAt(t);
				UE_LOG(LogMilSim, Log, TEXT("Bruecke %d gesprengt"), Structure);
				CollapseBridge(Structure);
			}
			continue;
		}
		Task.Workers.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		int32 OnSite = 0;
		for (const FMilUnitId Unit : Task.Workers)
		{
			const FMilUnitTransform* T = Store.FindTransform(Unit);
			OnSite += T && FVector::DistSquared2D(T->Location, Task.WorkPoint) <= FMath::Square(BridgeWorkRange) ? 1 : 0;
		}
		if (Task.Workers.IsEmpty() || OnSite == 0)
		{
			Task.IdleSeconds += UpdateSeconds;
			if (Task.Workers.IsEmpty() || Task.IdleSeconds > BridgeTaskAbandonSeconds)
			{
				UE_LOG(LogMilSim, Log, TEXT("Bruecke sprengen %d aufgegeben (%s)"), Task.Structure,
					Task.Workers.IsEmpty() ? TEXT("keine Soldaten mehr") : TEXT("nicht angekommen"));
				DemolishTasks.RemoveAt(t);
			}
			continue;
		}
		// Wartezeit zuruecksetzen, solange es vorangeht (nicht, waehrend Sprengmittel fehlen: dann steht Work genau
		// auf den angebrachten Ladungen)
		if (Task.Work > Task.ChargesPlaced * DemolishSecondsPerCharge + 0.01f)
		{
			Task.IdleSeconds = 0.f;
		}
		Task.Work += OnSite * UpdateSeconds;
		// Je volle DemolishSecondsPerCharge eine Ladung - Sprengmittel erst beim Anbringen
		bool bRemoved = false;
		while (Task.ChargesPlaced < Task.Charges && Task.Work >= (Task.ChargesPlaced + 1) * DemolishSecondsPerCharge)
		{
			bool bTaken = false;
			for (const FMilUnitId Unit : Task.Workers)
			{
				FMilUnitSecondary* Secondary = Store.FindSecondaryMutable(Unit);
				if (Secondary && Secondary->Weapon && Secondary->Weapon->Secondary.Effect == EMilSecondaryEffect::Demolition && Secondary->Ammo > 0)
				{
					--Secondary->Ammo;
					bTaken = true;
					break;
				}
			}
			if (!bTaken)
			{
				bTaken = TakeSupply(Task.WorkPoint, Task.Faction, Explosives, DemolishExplosivesPerCharge) >= DemolishExplosivesPerCharge - 0.01f;
			}
			if (!bTaken)
			{
				Task.Work = Task.ChargesPlaced * DemolishSecondsPerCharge;	// wartet auf Sprengmittel
				Task.IdleSeconds += UpdateSeconds;
				if (Task.IdleSeconds > BridgeTaskAbandonSeconds)
				{
					UE_LOG(LogMilSim, Log, TEXT("Bruecke sprengen %d aufgegeben (keine Sprengmittel)"), Task.Structure);
					DemolishTasks.RemoveAt(t);
					bRemoved = true;
				}
				break;
			}
			++Task.ChargesPlaced;
			UE_LOG(LogMilSim, Log, TEXT("Bruecke %d: Ladung %d/%d angebracht"), Task.Structure, Task.ChargesPlaced, Task.Charges);
		}
		if (!bRemoved && Task.ChargesPlaced >= Task.Charges)
		{
			Task.Fuse = DemolishFuseSeconds;
			MoveUnitsTo(Task.Workers, Task.Retreat, Task.Faction);
			UE_LOG(LogMilSim, Log, TEXT("Bruecke %d: Ladungen angebracht, Zuender laeuft (%.0f s)"), Task.Structure, DemolishFuseSeconds);
		}
	}
}

void UMilEngineeringSubsystem::CollapseBridge(int32 s)
{
	if (!Structures.IsValidIndex(s) || Structures[s].bDestroyed || !IsBridge(Structures[s].Definition))
	{
		return;
	}
	const FMilStructureState& Bridge = Structures[s];
	// Wer auf dem Grundriss ohne die Auflager steht, stuerzt ab
	const FVector2D Gap(FMath::Max(Bridge.Definition->HalfExtent.X - 400.f, 100.f), Bridge.Definition->HalfExtent.Y);
	int32 Fallen = 0, Wrecked = 0;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Victims;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (MilSim::Health::CanAct(Store.GetHealth()[i]) && !CrewSubsystem->IsInVehicle(i)
			&& MilSim::Structure::Contains(Bridge.Location, Bridge.Yaw, Gap, Store.GetTransforms()[i].Location))
		{
			Victims.Add(Store.GetIdentities()[i].Id);
		}
	}
	for (const FMilUnitId Victim : Victims)
	{
		if (const int32 i = Store.IndexOf(Victim); i != INDEX_NONE)
		{
			UnitSubsystem->ApplyDamage(Victim, Store.GetHealth()[i].MaxHealth * 2.f);
			++Fallen;
		}
	}
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
	if (Vehicles && Combat)
	{
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
			if (VStore.GetStates()[v].bDestroyed || !Definition || Definition->Category != EMilVehicleCategory::Land
				|| !MilSim::Structure::Contains(Bridge.Location, Bridge.Yaw, Gap, VStore.GetTransforms()[v].Location))
			{
				continue;
			}
			Combat->ApplyVehicleHit(v, 1.0e6f, 1.0e6f, FGameplayTag(), FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Explosive"), false));
			++Wrecked;
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Bruecke %s eingestuerzt: %d Soldaten abgestuerzt, %d Fahrzeuge zerstoert"),
		*Bridge.Definition->DisplayName.ToString(), Fallen, Wrecked);
	BridgeRepairTasks.RemoveAll([s](const FBridgeRepairTask& T) { return T.Structure == s; });
	DestroyStructure(s);	// sperrt auch die Luecke im Navmesh
}

void UMilEngineeringSubsystem::RestoreStructure(int32 s)
{
	if (!Structures.IsValidIndex(s) || !Structures[s].bDestroyed || !Structures[s].Definition)
	{
		return;
	}
	FMilStructureState& Structure = Structures[s];
	Structure.bDestroyed = false;
	Structure.Health = Structure.Definition->MaxHealth;
	Structure.DamageStage = 0;
	Structure.BuildProgress = 1.f;
	if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
	{
		Actor->SetGapBlocked(false);
		Actor->SetRestoredVisual();
		Actor->SetObstacleActive(true);
	}
	UE_LOG(LogMilSim, Log, TEXT("Bauwerk %s bei %s instand gesetzt"), *Structure.Definition->DisplayName.ToString(), *Structure.Location.ToCompactString());
	OnStructureRestored.Broadcast(s);
}

int32 UMilEngineeringSubsystem::StartRepairBridge(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Bruecke instand setzen: %s"), Reason); return INDEX_NONE; };
	const int32 s = FindBridgeAt(Location, 3000.f, true);
	if (s == INDEX_NONE)
	{
		return Fail(TEXT("keine gesprengte Bruecke am Ziel"));
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Workers;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.CanAct(Unit) && !CrewSubsystem->IsInVehicle(i) && UnitSubsystem->HasAnyAbility(Unit, FireFightingAbilities()))
		{
			Workers.Add(Unit);
		}
	}
	if (Workers.IsEmpty())
	{
		return Fail(TEXT("keine Pioniere zu Fuss"));
	}
	FVector Centroid = Structures[s].Location;
	Store.ComputeCentroid(Workers, Centroid);
	FBridgeRepairTask* Task = BridgeRepairTasks.FindByPredicate([s](const FBridgeRepairTask& T) { return T.Structure == s; });
	if (!Task)
	{
		Task = &BridgeRepairTasks.AddDefaulted_GetRef();
		Task->Structure = s;
	}
	Task->Workers = Workers;	// neue Arbeiter loesen die alten ab, der Fortschritt bleibt
	Task->Faction = Faction;
	Task->WorkPoint = BridgeEndToward(Structures[s], Centroid);
	Task->IdleSeconds = 0.f;
	MoveUnitsTo(Workers, Task->WorkPoint, Faction);
	UE_LOG(LogMilSim, Log, TEXT("Bruecke instand setzen: %d Pioniere an %s (%d), %.0f %% erledigt"), Workers.Num(),
		*Structures[s].Definition->DisplayName.ToString(), s, Task->Progress * 100.f);
	return s;
}

void UMilEngineeringSubsystem::UpdateBridgeRepairs()
{
	if (BridgeRepairTasks.IsEmpty())
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	FGameplayTagContainer Fortify;
	Fortify.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Fortify"), false));
	const FGameplayTag Material = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.BuildMaterial"), false);
	for (int32 t = BridgeRepairTasks.Num() - 1; t >= 0; --t)
	{
		FBridgeRepairTask& Task = BridgeRepairTasks[t];
		if (!Structures.IsValidIndex(Task.Structure) || !Structures[Task.Structure].bDestroyed || !Structures[Task.Structure].Definition)
		{
			BridgeRepairTasks.RemoveAt(t);
			continue;
		}
		const FMilStructureState& Bridge = Structures[Task.Structure];
		Task.Workers.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		float Rate = 0.f;
		int32 OnSite = 0;
		for (const FMilUnitId Unit : Task.Workers)
		{
			const FMilUnitTransform* T = Store.FindTransform(Unit);
			if (T && FVector::DistSquared2D(T->Location, Task.WorkPoint) <= FMath::Square(BridgeWorkRange))
			{
				Rate += UnitSubsystem->HasAnyAbility(Unit, Fortify) ? BuildRateFortify : 1.f;
				++OnSite;
			}
		}
		Task.WorkersOnSite = OnSite;
		if (Rate <= 0.f)
		{
			Task.bMaterialShort = false;
			Task.IdleSeconds += UpdateSeconds;
			if (Task.IdleSeconds > BridgeTaskAbandonSeconds)
			{
				UE_LOG(LogMilSim, Log, TEXT("Bruecke instand setzen %d unterbrochen (%.0f %%, keine Pioniere)"), Task.Structure, Task.Progress * 100.f);
				BridgeRepairTasks.RemoveAt(t);
			}
			continue;
		}
		Task.IdleSeconds = 0.f;
		const float Meters = Bridge.Definition->HalfExtent.X * 2.f / 100.f;
		float Progress = Rate * UpdateSeconds / FMath::Max(Meters * BridgeRepairSecondsPerMeter, 1.f);
		// Baumaterial anteilig (wie beim Bauen): bis zum neuen Stand muss Stand x Bedarf bezahlt sein
		const float Total = Meters * BridgeRepairMaterialPerMeter;
		const float Needed = FMath::Min(Task.Progress + Progress, 1.f) * Total - Task.MaterialPaid;
		const float Paid = Needed > 0.f ? TakeSupply(Task.WorkPoint, Task.Faction, Material, Needed) : 0.f;
		Task.MaterialPaid += Paid;
		Task.bMaterialShort = Needed > 0.f && Paid < Needed - 0.001f;
		if (Task.bMaterialShort)
		{
			Progress = FMath::Max(0.f, Task.MaterialPaid / FMath::Max(Total, 0.001f) - Task.Progress);
		}
		Task.Progress = FMath::Min(1.f, Task.Progress + Progress);
		if (Task.Progress >= 1.f)
		{
			const int32 Structure = Task.Structure;
			BridgeRepairTasks.RemoveAt(t);
			RestoreStructure(Structure);
		}
	}
}

float UMilEngineeringSubsystem::GetDemolishProgress(int32 Structure) const
{
	const FDemolishTask* Task = DemolishTasks.FindByPredicate([Structure](const FDemolishTask& T) { return T.Structure == Structure; });
	return !Task ? -1.f : Task->Fuse >= 0.f ? 1.f : static_cast<float>(Task->ChargesPlaced) / FMath::Max(Task->Charges, 1);
}

float UMilEngineeringSubsystem::GetBridgeRepairProgress(int32 Structure) const
{
	const FBridgeRepairTask* Task = BridgeRepairTasks.FindByPredicate([Structure](const FBridgeRepairTask& T) { return T.Structure == Structure; });
	return Task ? Task->Progress : -1.f;
}

FString UMilEngineeringSubsystem::DescribeBridgeAt(const FVector& Location) const
{
	int32 s = FindBridgeAt(Location, 0.f, false);
	if (s == INDEX_NONE)
	{
		s = FindBridgeAt(Location, 0.f, true);
	}
	if (s == INDEX_NONE)
	{
		return FString();
	}
	const FMilStructureState& Bridge = Structures[s];
	FString State;
	if (Bridge.bDestroyed)
	{
		const float Repair = GetBridgeRepairProgress(s);
		State = Repair >= 0.f ? FString::Printf(TEXT("gesprengt, Instandsetzung %.0f %%"), Repair * 100.f) : FString(TEXT("gesprengt - nicht befahrbar"));
	}
	else
	{
		const float Demolish = GetDemolishProgress(s);
		const float Health = Bridge.Definition->MaxHealth > 0.f ? Bridge.Health / Bridge.Definition->MaxHealth : 1.f;
		State = Demolish >= 1.f ? FString(TEXT("Zuender laeuft!"))
			: Demolish >= 0.f ? FString::Printf(TEXT("Sprengung wird vorbereitet (%.0f %%)"), Demolish * 100.f)
			: Health < 0.99f ? FString::Printf(TEXT("beschaedigt (%.0f %%)"), Health * 100.f) : FString(TEXT("intakt"));
	}
	return FString::Printf(TEXT("%s: %.0f m, Traglast %.0f t, %s"), *Bridge.Definition->DisplayName.ToString(),
		Bridge.Definition->HalfExtent.X * 2.f / 100.f, Bridge.Definition->BridgeLoadTons, *State);
}

bool UMilEngineeringSubsystem::IsExtinguishing(int32 Structure) const
{
	return ExtinguishTasks.ContainsByPredicate([Structure](const FExtinguishTask& T) { return T.Structure == Structure; });
}

int32 UMilEngineeringSubsystem::GetExtinguishWorkers(int32 Structure) const
{
	const FExtinguishTask* Task = ExtinguishTasks.FindByPredicate([Structure](const FExtinguishTask& T) { return T.Structure == Structure; });
	return Task ? Task->Workers.Num() : 0;
}

bool UMilEngineeringSubsystem::StartExtinguish(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Loeschen: %s"), Reason); return false; };
	// brennendes Gebaeude am Ziel, sonst das naechste brennende in 30 m
	int32 s = FindBuildingAt(Location);
	if (!Structures.IsValidIndex(s) || Structures[s].Fire <= 0.f)
	{
		s = INDEX_NONE;
		double Best = FMath::Square(3000.0);
		for (const int32 b : Burning)
		{
			const double Distance = FVector::DistSquared2D(Structures[b].Location, Location);
			if (Distance < Best)
			{
				Best = Distance;
				s = b;
			}
		}
	}
	if (s == INDEX_NONE)
	{
		return Fail(TEXT("kein brennendes Gebaeude am Ziel"));
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Workers;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.CanAct(Unit) && !CrewSubsystem->IsInVehicle(i) && UnitSubsystem->HasAnyAbility(Unit, FireFightingAbilities()))
		{
			Workers.Add(Unit);
		}
	}
	if (Workers.IsEmpty())
	{
		return Fail(TEXT("keine Pioniere zu Fuss"));
	}
	ExtinguishTasks.RemoveAll([s](const FExtinguishTask& T) { return T.Structure == s; });
	FExtinguishTask& Task = ExtinguishTasks.AddDefaulted_GetRef();
	Task.Structure = s;
	Task.Workers = Workers;
	Task.Faction = Faction;
	FVector Centroid = Structures[s].Location;
	Store.ComputeCentroid(Workers, Centroid);
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = Workers;
		Move.TargetLocation = NearestEntrance(Structures[s], Centroid);
		Commands->SubmitRequest(Move);
	}
	UE_LOG(LogMilSim, Log, TEXT("Loeschen: %d Pioniere an %s (%d), %d Raeume brennen"), Workers.Num(),
		*Structures[s].Definition->DisplayName.ToString(), s, NumBurningRooms(s));
	return true;
}

void UMilEngineeringSubsystem::UpdateExtinguish()
{
	if (ExtinguishTasks.IsEmpty())
	{
		return;
	}
	const FMilRoomFireParams& Params = GetDefault<UMilSimSettings>()->RoomFire;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 t = ExtinguishTasks.Num() - 1; t >= 0; --t)
	{
		FExtinguishTask& Task = ExtinguishTasks[t];
		if (!Structures.IsValidIndex(Task.Structure) || Structures[Task.Structure].bDestroyed || !Structures[Task.Structure].Definition)
		{
			ExtinguishTasks.RemoveAt(t);
			continue;
		}
		FMilStructureState& Structure = Structures[Task.Structure];
		Task.Workers.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		if (Task.Workers.IsEmpty() || Structure.Fire <= 0.f)
		{
			UE_LOG(LogMilSim, Log, TEXT("Loeschen %d beendet: %s (%.2f Feuer genommen)"), Task.Structure,
				Structure.Fire <= 0.f ? TEXT("Brand aus") : TEXT("keine Pioniere mehr"), Task.Doused);
			if (Structure.Fire <= 0.f)
			{
				Structure.RoomFire.Reset();
				Structure.RoomSmoke.Reset();
				Burning.Remove(Task.Structure);
				if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
				{
					Actor->SetFireVisual(0.f);
				}
			}
			ExtinguishTasks.RemoveAt(t);
			continue;
		}
		// Wer am Gebaeude bzw. darin ist, loescht; die anderen sind noch auf dem Weg
		int32 AtWork = 0;
		for (const FMilUnitId U : Task.Workers)
		{
			const int32 i = Store.IndexOf(U);
			if (i == INDEX_NONE)
			{
				continue;
			}
			const FVector Location = Store.GetTransforms()[i].Location;
			if (FVector::DistSquared2D(NearestEntrance(Structure, Location), Location) <= FMath::Square(EnterRange)
				|| MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, 300.f))
			{
				++AtWork;
			}
		}
		Task.WaitSeconds += UpdateSeconds;
		if (AtWork == 0)
		{
			if (Task.WaitSeconds > 180.f)
			{
				UE_LOG(LogMilSim, Log, TEXT("Loeschen %d aufgegeben (niemand am Gebaeude)"), Task.Structure);
				ExtinguishTasks.RemoveAt(t);
			}
			continue;
		}
		// Sie loeschen den heissesten Raum zuerst - der gibt das Feuer weiter
		const float Work = Params.ExtinguishPerSecond * AtWork * UpdateSeconds;
		if (!Structure.RoomFire.IsEmpty())
		{
			Task.Room = MilSim::RoomFire::HottestRoom(Structure.RoomFire);
			if (Structure.RoomFire.IsValidIndex(Task.Room))
			{
				const float Before = Structure.RoomFire[Task.Room];
				Structure.RoomFire[Task.Room] = FMath::Max(0.f, Before - Work);
				Task.Doused += Before - Structure.RoomFire[Task.Room];
			}
			Structure.Fire = MilSim::RoomFire::Intensity(Structure.RoomFire);
		}
		else
		{
			const float Before = Structure.Fire;
			Structure.Fire = FMath::Max(0.f, Before - Work);
			Task.Doused += Before - Structure.Fire;
		}
	}
}

void UMilEngineeringSubsystem::DestroyStructure(int32 s)
{
	if (!Structures.IsValidIndex(s) || Structures[s].bDestroyed || !Structures[s].Definition)
	{
		return;
	}
	FMilStructureState& Structure = Structures[s];
	{
		// Zerstoert: Einsturz trifft die Soldaten darin, Schutz entfaellt
		Structure.Health = 0.f;
		Structure.bDestroyed = true;
		if (Structure.Tunnel != INDEX_NONE)
		{
			OnTunnelSectionDestroyed(s);	// FW-M6
		}
		if (Structure.Definition->CollapseDamageFraction > 0.f)
		{
			const FMilUnitStore& Store = UnitSubsystem->GetStore();
			for (int32 i = 0; i < StructureOfUnit.Num() && i < Store.Num(); ++i)
			{
				if (StructureOfUnit[i] == s && MilSim::Health::CanAct(Store.GetHealth()[i]))
				{
					UnitSubsystem->ApplyDamage(Store.GetIdentities()[i].Id, Store.GetHealth()[i].MaxHealth * Structure.Definition->CollapseDamageFraction);
				}
			}
		}
		for (int32& Owner : StructureOfUnit)
		{
			Owner = Owner == s ? INDEX_NONE : Owner;
		}
		// Gebaeude (H-M2): Besetzer stehen in den Truemmern
		TArray<FMilUnitId> Inside;
		for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
		{
			if (Pair.Value.Structure == s) { Inside.Add(Pair.Key); }
		}
		LeaveBuildings(Inside);
		BuildTasks.RemoveAll([s](const FBuildTask& Task) { return Task.Structure == s; });
		if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
		{
			Actor->SetDestroyedVisual();
			Actor->SetObstacleActive(false); // Sperre beseitigt (ENG-M4)
			if (Structure.Definition->Floors > 0)
			{
				Actor->SetRubble(); // Truemmer (H-M4): Infanterie passiert, Fahrzeuge gesperrt
			}
			if (IsBridge(Structure.Definition))
			{
				Actor->SetGapBlocked(true); // Kapitel BR: Luecke im Navmesh sperren (Sprengung wie Beschuss)
			}
		}
		Structure.DamageStage = 3;
		if (Structure.Definition->ExplosionRadius > 0.f)
		{
			// Explosion (H-M4, Tankstelle): trifft Soldaten, Fahrzeuge und Bauwerke im Umkreis
			if (UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>())
			{
				const float Radius = Structure.Definition->ExplosionRadius;
				UE_LOG(LogMilSim, Log, TEXT("%s explodiert (%.0f m)"), *Structure.Definition->DisplayName.ToString(), Radius / 100.f);
				Combat->DetonateAt(Structure.Location, Structure.Definition->ExplosionDamage, Radius * 0.3f, Radius, FGameplayTag());
			}
		}
		UE_LOG(LogMilSim, Log, TEXT("Bauwerk %s bei %s zerstoert"), *Structure.Definition->DisplayName.ToString(), *Structure.Location.ToCompactString());
		OnStructureDestroyed.Broadcast(s);
	}
}

void UMilEngineeringSubsystem::UpdateCrushing()
{
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	if (!Vehicles)
	{
		return;
	}
	const FMilVehicleStore& VStore = Vehicles->GetStore();
	TArray<int32> Near;
	// Pionierpanzer (A-M9): Sperren (auch Panzersperren, Barrikaden) in Reichweite werden geraeumt
	static const FGameplayTag ClearObstacles = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.ClearObstacles"), false);
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		if (!Definition || !ClearObstacles.IsValid() || !Definition->HasCapability(ClearObstacles) || VStore.GetStates()[v].bDestroyed)
		{
			continue;
		}
		const FVector Location = VStore.GetTransforms()[v].Location;
		GatherStructuresNear(Location, Definition->Dimensions.X * 0.5f + 400.f, Near);	// KG-M1: Raster, aufsteigend wie zuvor
		for (const int32 s : Near)
		{
			const FMilStructureState& Structure = Structures[s];
			if (Structure.bDestroyed || !Structure.Definition || Structure.Definition->ObstacleNav == EMilObstacleNav::None || Structure.Definition->Floors > 0
				|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, Definition->Dimensions.X * 0.5f + 400.f))
			{
				continue;
			}
			float& Progress = ObstacleClearProgress.FindOrAdd(s);
			Progress += UpdateSeconds;
			if (Progress >= VehicleObstacleClearSeconds)
			{
				UE_LOG(LogMilSim, Log, TEXT("%s raeumt %s"), *VStore.GetIdentities()[v].Id.ToString(), *Structure.Definition->DisplayName.ToString());
				ObstacleClearProgress.Remove(s);
				DestroyStructure(s);
			}
		}
	}
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		if (!Definition || !Definition->Movement.bTracked || VStore.GetStates()[v].bDestroyed || FMath::Abs(VStore.GetMotions()[v].Speed) < 50.f)
		{
			continue;
		}
		const FVector Location = VStore.GetTransforms()[v].Location;
		GatherStructuresNear(Location, Definition->Dimensions.X * 0.5f, Near);
		for (const int32 s : Near)
		{
			const FMilStructureState& Structure = Structures[s];
			if (!Structure.bDestroyed && Structure.Definition && Structure.Definition->ObstacleNav == EMilObstacleNav::Costly
				&& MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, Definition->Dimensions.X * 0.5f))
			{
				UE_LOG(LogMilSim, Log, TEXT("%s walzt %s nieder"), *VStore.GetIdentities()[v].Id.ToString(), *Structure.Definition->DisplayName.ToString());
				DestroyStructure(s);
			}
		}
	}
}

TConstArrayView<const UMilStructureDefinition*> UMilEngineeringSubsystem::GetBuildableDefinitions() const
{
	if (!bBuildableLoaded)
	{
		bBuildableLoaded = true;
		for (const TSoftObjectPtr<UMilStructureDefinition>& Soft : GetDefault<UMilSimSettings>()->StructureDefinitions)
		{
			if (const UMilStructureDefinition* Definition = Soft.LoadSynchronous())
			{
				Buildable.Add(Definition);
				KeepDefinitions.AddUnique(Definition);
			}
		}
	}
	return Buildable;
}

const UMilStructureDefinition* UMilEngineeringSubsystem::FindDefinition(const FGameplayTag& StructureType) const
{
	for (const UMilStructureDefinition* Definition : GetBuildableDefinitions())
	{
		if (Definition->StructureType == StructureType)
		{
			return Definition;
		}
	}
	return nullptr;
}

bool UMilEngineeringSubsystem::CanBuild(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (const FMilUnitId Unit : Units)
	{
		if (Store.CanAct(Unit) && (Definition.RequiredAbilities.IsEmpty() || UnitSubsystem->HasAnyAbility(Unit, Definition.RequiredAbilities)))
		{
			return true;
		}
	}
	return false;
}

bool UMilEngineeringSubsystem::IsUnderConstruction(int32 Structure) const
{
	return BuildTasks.ContainsByPredicate([&](const FBuildTask& Task) { return Task.Structure == Structure; });
}

int32 UMilEngineeringSubsystem::StartBuild(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition, const FVector& Location, float Yaw,
	const FGameplayTag& Faction)
{
	if (!CanBuild(Units, Definition) || Definition.bTunnel)	// Tunnel nur als Linie zwischen zwei Zielen (StartBuildLine)
	{
		return INDEX_NONE;
	}
	// FW-M5: eingegrabenes Bauwerk mit Eingangsgraben - Bauwerk und Graben als eine Folge derselben Soldaten
	TArray<FMilLineSegment> Entrance;
	PlanEntrance(Definition, Location, Yaw, Entrance);
	if (!Entrance.IsEmpty())
	{
		FBuildLine Line;
		Line.Workers = PickWorkers(Units, Definition);
		Line.Faction = Faction;
		if (Line.Workers.IsEmpty())
		{
			return INDEX_NONE;
		}
		auto Queue = [&](const UMilStructureDefinition& Def, const FVector& At, float AtYaw)
		{
			const int32 Site = CreateSite(Def, At, AtYaw, Faction);
			FBuildTask& Queued = BuildTasks.AddDefaulted_GetRef();
			Queued.Structure = Site;
			Queued.bQueued = true;
			Line.Structures.Add(Site);
			return Site;
		};
		const int32 Main = Queue(Definition, Location, Yaw);
		SetAttachVariant(Main, AttachVariantFor(EMilTrenchAttach::Rear, Entrance[0].Definition->DigDepth));	// K7-5: Tuer zum Eingangsgraben
		for (const FMilLineSegment& Segment : Entrance)
		{
			Queue(*Segment.Definition, Segment.Location, Segment.Yaw);
		}
		UE_LOG(LogMilSim, Log, TEXT("Baustelle %s bei %s mit Eingangsgraben (%d Stuecke): %d Arbeiter"), *Definition.DisplayName.ToString(),
			*Location.ToCompactString(), Entrance.Num(), Line.Workers.Num());
		BuildLines.Add(MoveTemp(Line));
		UpdateBuildLines();
		return Main;
	}
	const int32 Index = CreateSite(Definition, Location, Yaw, Faction);
	FBuildTask& Task = BuildTasks.AddDefaulted_GetRef();
	Task.Structure = Index;
	Task.Workers = PickWorkers(Units, Definition);
	// Arbeiter gehen zur Baustelle (normaler Befehlsweg)
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = Task.Workers;
		Move.TargetLocation = Location;
		Commands->SubmitRequest(Move);
	}
	UE_LOG(LogMilSim, Log, TEXT("Baustelle %s bei %s: %d Arbeiter"), *Definition.DisplayName.ToString(), *Location.ToCompactString(), Task.Workers.Num());
	return Index;
}

int32 UMilEngineeringSubsystem::CreateSite(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, const FGameplayTag& Faction)
{
	// Baustelle mit Darstellung (Hoehe waechst mit dem Fortschritt). Location ist der Boden; der Actor steht wie bei
	// Szenario und Ortschaften in halber Hoehe (BeginPlay rechnet den Boden zurueck, das Modell haengt -Hoehe/2 darunter).
	// Vorher stand er am Boden - jedes gebaute Bauwerk steckte um die halbe Hoehe im Gelaende (FW-M3, Bunker 1,1 m).
	const FTransform Where(FRotator(0.f, Yaw, 0.f), Location + FVector(0.f, 0.f, FMath::Max(Definition.GetTotalHeight(), 10.f) * 0.5f));
	AMilStructureActor* Actor = GetWorld()->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Where);
	int32 Index = INDEX_NONE;
	if (Actor)
	{
		Actor->Definition = &Definition;
		Actor->Faction = Faction;
		Actor->BuildProgress = 0.f;
		Actor->FinishSpawning(Where);
		Index = Actor->GetStructureIndex();
	}
	if (Index == INDEX_NONE)
	{
		Index = RegisterStructure(Definition, Location, Yaw, Faction, 0.f);
	}
	return Index;
}

TArray<FMilUnitId> UMilEngineeringSubsystem::PickWorkers(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition) const
{
	// Arbeiter: hoechstens zwei je Platz (mindestens zwei), mit Faehigkeit zuerst
	TArray<FMilUnitId> Workers;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 MaxWorkers = FMath::Max(2, Definition.Slots.Num() * MaxWorkersPerSlot);
	FGameplayTagContainer Fortify;
	Fortify.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Fortify"), false));
	TArray<FMilUnitId> Sorted(Units.GetData(), Units.Num());
	Sorted.StableSort([&](FMilUnitId A, FMilUnitId B) { return UnitSubsystem->HasAnyAbility(A, Fortify) && !UnitSubsystem->HasAnyAbility(B, Fortify); });
	for (const FMilUnitId Unit : Sorted)
	{
		if (Workers.Num() < MaxWorkers && Store.CanAct(Unit)
			&& (Definition.RequiredAbilities.IsEmpty() || UnitSubsystem->HasAnyAbility(Unit, Definition.RequiredAbilities)))
		{
			Workers.Add(Unit);
		}
	}
	return Workers;
}

void UMilEngineeringSubsystem::PlanStructureLine(const UMilStructureDefinition& Definition, TConstArrayView<FVector> Points,
	const FVector& From, bool bFlip, TArray<FMilLineSegment>& OutSegments, int32 MaxSegments) const
{
	OutSegments.Reset();
	// Doppelte Punkte entfernen (Zeichnung mit stehender Maus)
	TArray<FVector> P;
	for (const FVector& Point : Points)
	{
		if (P.IsEmpty() || FVector::DistSquared2D(P.Last(), Point) > 1.0)
		{
			P.Add(Point);
		}
	}
	if (P.Num() < 2)
	{
		return;
	}
	// K7-5: Tunnel beginnen erst am Rand der Bauwerke an seinen Enden (sonst laege der Gang in deren Innenraum)
	int32 TunnelEndA = INDEX_NONE, TunnelEndB = INDEX_NONE;
	if (Definition.bTunnel)
	{
		TunnelEndA = SnapTunnelEnd(P[0]);	// GK-M5
		TunnelEndB = SnapTunnelEnd(P.Last(), TunnelEndA);
		auto Trim = [this](FVector& End, const FVector& Toward, int32 s)
		{
			if (!Structures.IsValidIndex(s) || !Structures[s].Definition)
			{
				return;
			}
			if (IsTrenchLinePiece(s))
			{
				// Spieltest 2026-11-14: Mundloch an der Grabenwand (nicht auf der Achse - sonst laege das erste Stueck im Graben)
				const float Wall = TrenchLines[Structures[s].TrenchLine].Profile.PitHalf + 30.f;
				const FVector Dir = (Toward - End).GetSafeNormal2D();
				if (FVector::Dist2D(End, Toward) > Wall + 100.f)
				{
					End += Dir * Wall;
				}
				return;
			}
			const FMilStructureState& S = Structures[s];
			FVector Lo = End, Hi = Toward;	// Lo innen, Hi aussen (Halbierung)
			if (MilSim::Structure::Contains(S.Location, S.Yaw, S.Definition->HalfExtent, Hi, 0.f))
			{
				return;
			}
			for (int32 k = 0; k < 20; ++k)
			{
				const FVector Mid = (Lo + Hi) * 0.5;
				(MilSim::Structure::Contains(S.Location, S.Yaw, S.Definition->HalfExtent, Mid, 0.f) ? Lo : Hi) = Mid;
			}
			End = Hi;
		};
		Trim(P[0], P[1], TunnelEndA);
		Trim(P.Last(), P[P.Num() - 2], TunnelEndB);
		if (FVector::DistSquared2D(P[0], P.Last()) < FMath::Square(100.0))
		{
			return;
		}
	}
	// Abzweig (Benutzer 2026-12-01): Enden an einem vorhandenen Graben rasten an dessen Wand ein
	bool bBranch0 = false, bBranch1 = false;
	if (IsTrenchBranchLine(Definition))
	{
		bBranch0 = SnapTrenchBranch(P[0], P[1]) != INDEX_NONE;
		bBranch1 = SnapTrenchBranch(P.Last(), P[P.Num() - 2]) != INDEX_NONE;
		if (FVector::DistSquared2D(P[0], P.Last()) < FMath::Square(100.0))
		{
			return;
		}
	}
	const double Piece = FMath::Max(static_cast<double>(Definition.GetLineSegmentLength()), 100.0);
	const UMilStructureDefinition* Corner = Definition.LineCorner;
	auto Add = [&](const FVector& Location, const FVector& Along, const UMilStructureDefinition* Def, bool bCorner)
	{
		FMilLineSegment& Segment = OutSegments.AddDefaulted_GetRef();
		Segment.Location = Location;
		// Laengsachse (Y) entlang der Linie; die Front (+X) zunaechst nach links der Zeichnung (Seite folgt unten)
		Segment.Yaw = static_cast<float>(Along.GetSafeNormal2D().Rotation().Yaw) + 90.f;
		Segment.Definition = Def == &Definition ? nullptr : Def;
		Segment.HalfExtent = Def->HalfExtent;
		Segment.bCorner = bCorner;
	};
	if (!Corner)
	{
		// Ohne Eckstueck (bisheriges Verhalten): gleich lange Abschnitte ueber die ganze Bogenlaenge
		TArray<double> Arc;
		Arc.Add(0.0);
		for (int32 i = 1; i < P.Num(); ++i)
		{
			Arc.Add(Arc.Last() + FVector::Dist2D(P[i - 1], P[i]));
		}
		const double Total = Arc.Last();
		const int32 Count = FMath::Clamp(FMath::CeilToInt(Total / Piece), 1, MaxSegments);
		const double Step = Total / Count;
		auto At = [&](double S)
		{
			int32 i = 1;
			while (i < Arc.Num() - 1 && Arc[i] < S)
			{
				++i;
			}
			const double Length = FMath::Max(Arc[i] - Arc[i - 1], 1e-3);
			return FMath::Lerp(P[i - 1], P[i], FMath::Clamp((S - Arc[i - 1]) / Length, 0.0, 1.0));
		};
		for (int32 k = 0; k < Count; ++k)
		{
			const FVector A = At(k * Step);
			const FVector B = At((k + 1) * Step);
			Add((A + B) * 0.5, B - A, &Definition, false);
		}
	}
	else
	{
		// FW-M1: je Strecke der Zeichnung eigene Abschnitte; an jedem Knick ein Eckstueck, das die Strecken verbindet
		// (Laengsachse auf der Winkelhalbierenden). Die Strecken enden an der Kante des Eckstuecks.
		const double CornerHalf = Corner->HalfExtent.Y;	// entlang der Linie (X ist die Breite samt Waellen)
		for (int32 e = 0; e + 1 < P.Num() && OutSegments.Num() < MaxSegments; ++e)
		{
			const FVector Dir = (P[e + 1] - P[e]).GetSafeNormal2D();
			const double Start = e > 0 ? CornerHalf : 0.0;
			const double End = FVector::Dist2D(P[e], P[e + 1]) - (e + 2 < P.Num() ? CornerHalf : 0.0);
			if (e > 0)
			{
				const FVector In = (P[e] - P[e - 1]).GetSafeNormal2D();
				Add(P[e], In + Dir, Corner, true);
			}
			if (End - Start < 50.0)
			{
				continue;	// Strecke kuerzer als die Ecke: nur das Eckstueck
			}
			// Aufrunden (mit 10 % Spielraum): Ein laengerer Abstand als das Modell liesse Luecken in Grube und Wand (FW-M2)
			const int32 Count = FMath::Max(FMath::CeilToInt((End - Start) / Piece - 0.1), 1);
			const double Step = (End - Start) / Count;
			for (int32 k = 0; k < Count && OutSegments.Num() < MaxSegments; ++k)
			{
				Add(P[e] + Dir * (Start + (k + 0.5) * Step), Dir, &Definition, false);
			}
		}
	}
	// Einheitliche Front (Spieltest 2026-11-13: Abschnitte zeigten in verschiedene Richtungen): eine Seite der Zeichnung
	// fuer die ganze Linie - die Seite, die ueberwiegend (nach Laenge) von den Bauenden weg zeigt; bFlip dreht sie um.
	double Away = 0.0;
	for (const FMilLineSegment& Segment : OutSegments)
	{
		const FVector Front = FRotator(0.f, Segment.Yaw, 0.f).Vector();
		Away += FVector::DotProduct(Front, (Segment.Location - From) * FVector(1.f, 1.f, 0.f)) >= 0.0 ? Segment.HalfExtent.Y : -Segment.HalfExtent.Y;
	}
	const bool bTurn = (Away < 0.0) != bFlip;
	// Am Abzweig ueberlappen die ersten Stuecke den vorhandenen Graben - dort zaehlen Grabenstuecke nicht
	const double BranchReach = 2.0 * Definition.HalfExtent.X + Piece * 0.5 + 100.0;
	auto NearBranch = [&](const FVector& At)
	{
		return (bBranch0 && FVector::Dist2D(At, P[0]) < BranchReach) || (bBranch1 && FVector::Dist2D(At, P.Last()) < BranchReach);
	};
	for (FMilLineSegment& Segment : OutSegments)
	{
		Segment.Yaw = FRotator::NormalizeAxis(Segment.Yaw + (bTurn ? 180.f : 0.f));
		const UMilStructureDefinition& Def = Segment.Definition ? *Segment.Definition : Definition;
		Segment.bValid = CanPlaceStructure(Def, Segment.Location, Segment.Yaw, &Segment.Reason, NearBranch(Segment.Location));
	}
	// FW-M6: ein Tunnel braucht an beiden Enden ein eingegrabenes Bauwerk bzw. einen Graben (verschiedene)
	if (Definition.bTunnel)
	{
		const int32 A = TunnelEndA;
		int32 B = TunnelEndB;
		if (A != INDEX_NONE && B == INDEX_NONE)
		{
			FVector Probe = P.Last();
			B = SnapTunnelEnd(Probe);	// ohne Ausschluss: dasselbe Ziel wie der Anfang? (dann diesen Grund nennen)
		}
		if (A == INDEX_NONE || B == INDEX_NONE || SameTunnelEnd(A, B))
		{
			for (FMilLineSegment& Segment : OutSegments)
			{
				Segment.bValid = false;
				Segment.Reason = A != INDEX_NONE && B != INDEX_NONE ? TEXT("Tunnel braucht zwei verschiedene Ziele (nicht zweimal derselbe Graben bzw. dasselbe Bauwerk)")
					: TEXT("Tunnel braucht an beiden Enden ein eingegrabenes Bauwerk oder einen Graben");
			}
		}
	}
	// FW-M4: Stirnwand an beiden offenen Enden (Stueck mit geschlossener Seite nach aussen; +Y des Stuecks zeigt hinaus)
	if (Corner && Definition.LineEnd && P.Num() >= 2 && OutSegments.Num() + 2 <= MaxSegments)
	{
		const UMilStructureDefinition* End = Definition.LineEnd;
		auto AddEnd = [&](const FVector& At, const FVector& Outward)
		{
			FMilLineSegment& Segment = OutSegments.AddDefaulted_GetRef();
			Segment.Location = At + Outward * End->HalfExtent.Y;
			Segment.Yaw = FRotator::NormalizeAxis(static_cast<float>(Outward.Rotation().Yaw) - 90.f);
			Segment.Definition = End;
			Segment.HalfExtent = End->HalfExtent;
			Segment.bEnd = true;
			Segment.bValid = CanPlaceStructure(*End, Segment.Location, Segment.Yaw, &Segment.Reason);
		};
		// am Abzweig keine Stirnwand - dort geht es in den vorhandenen Graben
		if (!bBranch0)
		{
			AddEnd(P[0], -(P[1] - P[0]).GetSafeNormal2D());
		}
		if (!bBranch1)
		{
			AddEnd(P.Last(), (P.Last() - P[P.Num() - 2]).GetSafeNormal2D());
		}
	}
}

int32 UMilEngineeringSubsystem::PlaceFinishedLine(const UMilStructureDefinition& Definition, TConstArrayView<FVector> Points,
	const FVector& From, bool bFlip, const FGameplayTag& Faction)
{
	TArray<FMilLineSegment> Segments;
	PlanStructureLine(Definition, Points, From, bFlip, Segments, MaxFinishedLineSegments);
	int32 Placed = 0;
	TArray<int32> Sections;
	for (const FMilLineSegment& Segment : Segments)
	{
		if (Definition.bTunnel && !Segment.bValid)
		{
			UE_LOG(LogMilSim, Warning, TEXT("Tunnel nicht gesetzt: %s"), *Segment.Reason);
			return 0;
		}
	}
	for (const FMilLineSegment& Segment : Segments)
	{
		const int32 Index = PlaceFinishedStructure(Segment.Definition ? *Segment.Definition : Definition, Segment.Location, Segment.Yaw, Faction);
		Placed += Index != INDEX_NONE ? 1 : 0;
		if (Index != INDEX_NONE)
		{
			Sections.Add(Index);
		}
	}
	if (Definition.bTunnel && !Sections.IsEmpty())
	{
		TArray<FVector> Ends(Points);
		SnapTunnelEnds(Ends);	// GK-M5
		RegisterTunnel(Sections, Ends[0], Ends.Last(), Faction);	// FW-M6
	}
	else if (Definition.LineCorner && Definition.DigDepth > 0.f && !Sections.IsEmpty())
	{
		RegisterTrenchLine(Definition, Points, Sections);	// K7-4
	}
	UE_LOG(LogMilSim, Log, TEXT("Linie %s fertig gesetzt: %d Abschnitte"), *Definition.DisplayName.ToString(), Placed);
	return Placed;
}

void UMilEngineeringSubsystem::PlanEntrance(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw,
	TArray<FMilLineSegment>& OutSegments) const
{
	OutSegments.Reset();
	const UMilStructureDefinition* Piece = Definition.EntranceTrench;
	if (!Piece || Definition.EntranceTrenchLength <= 0.f)
	{
		return;
	}
	// Vom Eingang (Rueckseite, -X) gerade nach hinten: Stuecke laengs (Y des Stuecks entlang -X des Bauwerks), am Ende
	// die Stirnwand mit der geschlossenen Seite (+Y) nach aussen - wie das Linienende (FW-M4)
	const FRotator Rotation(0.f, Yaw, 0.f);
	const FVector2D Entrance = Definition.GetEntrance();
	const FVector Outward = Rotation.RotateVector(FVector(-1.f, 0.f, 0.f));
	const FVector Start = Location + Rotation.RotateVector(FVector(Entrance.X, Entrance.Y, 0.f));
	const float PieceLength = FMath::Max(2.f * Piece->HalfExtent.Y - 10.f, 50.f);
	const int32 Count = FMath::Max(FMath::CeilToInt(Definition.EntranceTrenchLength / PieceLength), 1);
	const float Length = Count * PieceLength;
	for (int32 k = 0; k < Count; ++k)
	{
		FMilLineSegment& Segment = OutSegments.AddDefaulted_GetRef();
		Segment.Location = Start + Outward * ((k + 0.5f) * PieceLength);
		Segment.Yaw = FRotator::NormalizeAxis(Yaw + 90.f);
		Segment.Definition = Piece;
		Segment.HalfExtent = Piece->HalfExtent;
		Segment.bEnd = true;
		Segment.bValid = true;
	}
	if (const UMilStructureDefinition* End = Definition.EntranceTrenchEnd)
	{
		FMilLineSegment& Segment = OutSegments.AddDefaulted_GetRef();
		Segment.Location = Start + Outward * (Length + End->HalfExtent.Y - 10.f);
		// K7-5: Das Modell kommt aus Blender an Y gespiegelt an - seine Wand liegt im Spiel bei -Y; -Y zeigt nach aussen
		// (= -X des Bauwerks). Vorher zeigte die Wand nach innen und das Grabenende war offen (blaues Loch).
		Segment.Yaw = FRotator::NormalizeAxis(Yaw - 90.f);
		Segment.Definition = End;
		Segment.HalfExtent = End->HalfExtent;
		Segment.bEnd = true;
		Segment.bValid = true;
	}
}

int32 UMilEngineeringSubsystem::PlaceFinishedStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw,
	const FGameplayTag& Faction, bool bEntrance)
{
	if (bEntrance && Definition.EntranceTrench)
	{
		TArray<FMilLineSegment> Entrance;
		PlanEntrance(Definition, Location, Yaw, Entrance);
		for (const FMilLineSegment& Segment : Entrance)
		{
			PlaceFinishedStructure(*Segment.Definition, Segment.Location, Segment.Yaw, Faction, false);
		}
	}
	const FTransform Where(FRotator(0.f, Yaw, 0.f), Location + FVector(0.f, 0.f, FMath::Max(Definition.GetTotalHeight(), 10.f) * 0.5f));
	AMilStructureActor* Actor = GetWorld()->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Where);
	if (!Actor)
	{
		return INDEX_NONE;
	}
	Actor->Definition = &Definition;
	Actor->Faction = Faction;
	Actor->BuildProgress = 1.f;
	Actor->FinishSpawning(Where);
	if (bEntrance && Definition.EntranceTrench)
	{
		SetAttachVariant(Actor->GetStructureIndex(), AttachVariantFor(EMilTrenchAttach::Rear, Definition.EntranceTrench->DigDepth));	// K7-5
	}
	return Actor->GetStructureIndex();
}

// ---------------------------------------------------------------- FW-M4: Einbau in Graeben

bool UMilEngineeringSubsystem::SnapToTrench(const UMilStructureDefinition& Definition, const FVector& Cursor, bool bOver, FMilTrenchSnap& Out) const
{
	Out = FMilTrenchSnap();
	if (!Definition.bTrenchAttach)
	{
		return false;
	}
	if (SnapToTrenchLine(Definition, Cursor, bOver, Out))
	{
		return true;	// GK-M4
	}
	Out = FMilTrenchSnap();
	// Naechster fertiger Grabenabschnitt (keine Ecken, Enden, Verbindungsstuecke) in Reichweite des Mauszeigers
	const FVector2D Half = Definition.HalfExtent;
	TArray<FIntPoint> Cells;
	StructureGridCells(Cursor, FVector2D(800.f + Half.X * 2.f, 800.f + Half.X * 2.f), Cells);
	float Best = TNumericLimits<float>::Max();
	FVector BestLocal = FVector::ZeroVector;
	TSet<int32> Seen;
	for (const FIntPoint& Cell : Cells)
	{
		const TArray<int32>* InCell = StructureGrid.Find(Cell);
		if (!InCell)
		{
			continue;
		}
		for (const int32 s : *InCell)
		{
			if (Seen.Contains(s))
			{
				continue;
			}
			Seen.Add(s);
			const FMilStructureState& S = Structures[s];
			if (!S.Definition || S.bDestroyed || S.BuildProgress < 1.f || !IsTrenchWork(*S.Definition) || S.Definition->LineSegmentLength <= 0.f
				|| S.TrenchVariant != 0 || IsTrenchLinePiece(s))
			{
				continue;
			}
			const FVector Local = FRotator(0.f, -S.Yaw, 0.f).RotateVector((Cursor - S.Location) * FVector(1.f, 1.f, 0.f));
			const FVector2D& SH = S.Definition->HalfExtent;
			const float OutAlong = FMath::Max(0.f, FMath::Abs(static_cast<float>(Local.Y)) - SH.Y);
			if (OutAlong > 50.f || FMath::Abs(Local.X) > SH.X + Half.X * 2.f + 200.f)
			{
				continue;
			}
			const float Distance = FMath::Abs(static_cast<float>(Local.X)) + OutAlong * 4.f;
			if (Distance < Best)
			{
				Best = Distance;
				Out.Trench = s;
				BestLocal = Local;
			}
		}
	}
	if (Out.Trench == INDEX_NONE)
	{
		return false;
	}
	const FMilStructureState& Trench = Structures[Out.Trench];
	const UMilStructureDefinition& TrenchDef = *Trench.Definition;
	const FVector2D Pit = TrenchDef.GetDigHalfExtent();
	const FRotator Rotation(0.f, Trench.Yaw, 0.f);
	Out.Mode = bOver ? EMilTrenchAttach::Over : FMath::Abs(BestLocal.X) <= Pit.X + 60.f ? EMilTrenchAttach::Into
		: BestLocal.X > 0.f ? EMilTrenchAttach::Front : EMilTrenchAttach::Rear;
	// Ort: hinein/darueber auf der Mitte des Abschnitts; davor/dahinter neben dem Abschnitt, dahinter mit dem Eingang
	// zum Graben (Unterstand) - so trifft der Verbindungsgraben die Mitte des Abschnitts (dort wird er zum Abzweig)
	const float Side = TrenchDef.HalfExtent.X + Half.X;
	const float X = Out.Mode == EMilTrenchAttach::Front ? Side : Out.Mode == EMilTrenchAttach::Rear ? -Side : 0.f;
	Out.Location = Trench.Location + Rotation.RotateVector(FVector(X, 0.f, 0.f));
	Out.Location.Z = Cursor.Z;
	Out.Yaw = FRotator::NormalizeAxis(Trench.Yaw + (Out.Mode == EMilTrenchAttach::Rear ? 180.f : 0.f));
	if (Out.Mode == EMilTrenchAttach::Into)
	{
		// Ueberbaut: alle Grabenstuecke, deren Mitte im Grundriss liegt (mindestens der eingerastete Abschnitt)
		Out.Covered.Add(Out.Trench);
		TArray<FIntPoint> Near;
		StructureGridCells(Out.Location, Half, Near);
		for (const FIntPoint& Cell : Near)
		{
			if (const TArray<int32>* InCell = StructureGrid.Find(Cell))
			{
				for (const int32 s : *InCell)
				{
					const FMilStructureState& S = Structures[s];
					if (S.Definition && !S.bDestroyed && IsTrenchWork(*S.Definition) && S.TrenchVariant == 0
						&& MilSim::Structure::Contains(Out.Location, Out.Yaw, Half, S.Location, -20.f))
					{
						Out.Covered.AddUnique(s);
					}
				}
			}
		}
	}
	else if ((Out.Mode == EMilTrenchAttach::Front || Out.Mode == EMilTrenchAttach::Rear) && TrenchDef.LineConnector)
	{
		// Verbindungsgraben quer zur Achse: vom Rand der Grube bis in den Eingang
		const UMilStructureDefinition* Piece = TrenchDef.LineConnector;
		const FVector Entrance = Out.Location + FRotator(0.f, Out.Yaw, 0.f).RotateVector(FVector(Definition.GetEntrance(), 0.f));
		const FVector Local = Rotation.UnrotateVector((Entrance - Trench.Location) * FVector(1.f, 1.f, 0.f));
		const float Sign = Local.X >= 0.f ? 1.f : -1.f;
		const float Start = Pit.X;
		const float Length = FMath::Max(FMath::Abs(static_cast<float>(Local.X)) + 30.f - Start, 50.f);
		const float PieceLength = FMath::Max(2.f * Piece->HalfExtent.Y - 10.f, 50.f);
		const int32 Count = FMath::Max(FMath::CeilToInt(Length / PieceLength), 1);
		for (int32 k = 0; k < Count; ++k)
		{
			const float Along = Start + (k + 0.5f) * Length / Count;
			FMilLineSegment& Segment = Out.Connectors.AddDefaulted_GetRef();
			Segment.Location = Trench.Location + Rotation.RotateVector(FVector(Sign * Along, Local.Y, 0.f));
			Segment.Location.Z = Cursor.Z;
			Segment.Yaw = FRotator::NormalizeAxis(Trench.Yaw - 90.f);	// Laengsachse (Y) des Stuecks quer zum Graben
			Segment.Definition = Piece;
			Segment.HalfExtent = Piece->HalfExtent;
			Segment.bEnd = true;
			Segment.bValid = true;
		}
		Out.JunctionVariant = Sign > 0.f ? 2 : 3;
	}
	return true;
}

bool UMilEngineeringSubsystem::SnapToTrenchLine(const UMilStructureDefinition& Definition, const FVector& Cursor, bool bOver, FMilTrenchSnap& Out) const
{
	// Naechstes fertiges Stueck einer Linie in Reichweite (quer: Brustwehr + doppelte Tiefe des Bauwerks + 2 m)
	const FVector2D Half = Definition.HalfExtent;
	const int32 Piece = FindTrenchPieceAt(Cursor, Half.X * 2.f + 200.f, true);
	if (Piece == INDEX_NONE)
	{
		return false;
	}
	const FMilStructureState& Clicked = Structures[Piece];
	const FMilTrenchLineState& LineState = TrenchLines[Clicked.TrenchLine];
	const MilSim::TrenchMesh::FLine& Line = *LineState.Line;
	const MilSim::TrenchMesh::FProfile& Profile = LineState.Profile;
	FTrenchLocal L;
	if (!TrenchLocal(Clicked, Cursor, L) || L.Overshoot > 50.f)
	{
		return false;
	}
	Out.Mode = bOver ? EMilTrenchAttach::Over : FMath::Abs(L.Lateral) <= Profile.PitHalf + 60.f ? EMilTrenchAttach::Into
		: L.Lateral > 0.f ? EMilTrenchAttach::Front : EMilTrenchAttach::Rear;
	// Lage auf der Linie: hinein/darueber am Mauszeiger (so, dass das Bauwerk ganz auf der Linie liegt); davor/dahinter
	// an der Mitte des Stuecks - dort setzt die Oeffnung des Abzweigs an (FMilTrenchSlice::SCenter)
	float S = L.S;
	if (Out.Mode == EMilTrenchAttach::Front || Out.Mode == EMilTrenchAttach::Rear)
	{
		if (Clicked.TrenchVariant != 0)
		{
			return false;	// dort ist schon ein Abzweig bzw. ueberbaut
		}
		S = Line.Project(Clicked.Location);
	}
	else
	{
		const float Margin = Half.Y + 60.f;
		if (Line.Length() < Margin * 2.f)
		{
			return false;
		}
		S = FMath::Clamp(S, Margin, Line.Length() - Margin);
	}
	// Benutzer 2026-11-14: Kampfstaende (Bauwerke mit Scharten bzw. Plaetzen an der Brustwehr) schauen auch dahinter zur
	// Front; der Verbindungsgraben fuehrt dann neben dem Bauwerk vorbei zum Eingang hinten. Unterstaende (nur Innenplaetze)
	// drehen sich wie bisher mit dem Eingang zum Graben.
	bool bRearFacingFront = false;
	// Spieltest 2026-11-14: nur Kampfstaende (klein) - Bunker behalten den geraden Verbindungsgraben zum Eingang hinten
	if (Out.Mode == EMilTrenchAttach::Rear && Half.X <= 200.f && Half.Y <= 200.f)
	{
		for (const FMilStructureSlot& Slot : Definition.GetSlots())
		{
			bRearFacingFront |= Slot.Kind == EMilSlotKind::Window;
		}
	}
	const float Junction = S;	// Abzweig an der Mitte des Stuecks
	if (bRearFacingFront)
	{
		// Bauwerk seitlich versetzt, so dass der Verbindungsgraben neben ihm vorbeifuehrt
		const float Off = Half.Y + 110.f;
		const float Lo = Half.Y + 60.f, Hi = Line.Length() - Half.Y - 60.f;
		S = Junction + Off <= Hi ? Junction + Off : Junction - Off >= Lo ? Junction - Off : FMath::Clamp(Junction + Off, Lo, Hi);
	}
	FVector2D Pos, Tangent, Front;
	float Scale;
	Line.Frame(S, Pos, Tangent, Front, Scale);
	Front = Front.GetSafeNormal();
	const float FrontYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Front.Y, Front.X)));
	const int32 AtS = TrenchPieceAtS(Clicked.TrenchLine, S);
	Out.Trench = AtS != INDEX_NONE ? AtS : Piece;
	const float Side = (Out.Mode == EMilTrenchAttach::Front ? Profile.FrontOuter : Profile.RearOuter) + Half.X;
	const float X = Out.Mode == EMilTrenchAttach::Front ? Side : Out.Mode == EMilTrenchAttach::Rear ? -Side : 0.f;
	const FVector Origin(Pos, Cursor.Z);
	const FRotator Rotation(0.f, FrontYaw, 0.f);
	Out.Location = Origin + Rotation.RotateVector(FVector(X, 0.f, 0.f));
	Out.Yaw = FRotator::NormalizeAxis(FrontYaw + (Out.Mode == EMilTrenchAttach::Rear && !bRearFacingFront ? 180.f : 0.f));
	if (bRearFacingFront)
	{
		const UMilStructureDefinition* Connector = nullptr;
		for (const int32 p : LineState.Pieces)
		{
			if (Structures[p].Definition && Structures[p].Definition->LineConnector)
			{
				Connector = Structures[p].Definition->LineConnector;
				break;
			}
		}
		if (!Connector)
		{
			return false;
		}
		// Abzweig am Stueck: erst quer zur Linie nach hinten bis auf Hoehe des Eingangs, dann laengs zum Eingang
		FVector2D PosJ, TanJ, FrontJ;
		Line.Frame(Junction, PosJ, TanJ, FrontJ, Scale);
		FrontJ = FrontJ.GetSafeNormal();
		TanJ = TanJ.GetSafeNormal();
		// Lage und Ausrichtung vom Abzweig aus gerade zur Seite (nicht vom versetzten Linienpunkt - hinter einem Knick
		// stuende das Bauwerk sonst schief zum Abzweig)
		{
			const float JunctionYawDeg = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(FrontJ.Y, FrontJ.X)));
			const float Along = S >= Junction ? 1.f : -1.f;
			const FVector2D At = PosJ - FrontJ * (Profile.RearOuter + Half.X) + TanJ * Along * (Half.Y + 110.f);
			Out.Location = FVector(At, Cursor.Z);
			Out.Yaw = FRotator::NormalizeAxis(JunctionYawDeg);
		}
		const FVector Entrance = Out.Location + FRotator(0.f, Out.Yaw, 0.f).RotateVector(FVector(Definition.GetEntrance(), 0.f));
		const FVector2D E(Entrance);
		const float Back = FMath::Max(static_cast<float>(FVector2D::DotProduct(PosJ - E, FrontJ)), Profile.PitHalf + 60.f);
		const FVector2D Corner = PosJ - FrontJ * Back;
		const float Sideways = static_cast<float>(FVector2D::DotProduct(E - Corner, TanJ));
		const float PieceLength = FMath::Max(2.f * Connector->HalfExtent.Y - 10.f, 50.f);
		const float JunctionYaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(FrontJ.Y, FrontJ.X)));
		auto Leg = [&](const FVector2D& From, const FVector2D& Dir, float Length, float Yaw)
		{
			const int32 Count = FMath::Max(FMath::CeilToInt(Length / PieceLength), 1);
			for (int32 k = 0; k < Count; ++k)
			{
				FMilLineSegment& Segment = Out.Connectors.AddDefaulted_GetRef();
				Segment.Location = FVector(From + Dir * ((k + 0.5f) * Length / Count), Cursor.Z);
				Segment.Yaw = Yaw;
				Segment.Definition = Connector;
				Segment.HalfExtent = Connector->HalfExtent;
				Segment.bEnd = true;
				Segment.bValid = true;
			}
		};
		// quer: Laengsachse (Y) des Stuecks quer zum Graben; laengs: Laengsachse entlang der Linie
		Leg(PosJ - FrontJ * Profile.PitHalf, -FrontJ, Back - Profile.PitHalf + (FMath::Abs(Sideways) > 60.f ? 30.f : 60.f), FRotator::NormalizeAxis(JunctionYaw - 90.f));
		// Stirnwand am Knick (aussen hinter dem laengs laufenden Stueck) - sonst bleibt dort ein Loch in der Grube
		const UMilStructureDefinition* EndWall = nullptr;
		for (const int32 p : LineState.Pieces)
		{
			if (Structures[p].Definition && Structures[p].Definition->LineEnd)
			{
				EndWall = Structures[p].Definition->LineEnd;
				break;
			}
		}
		if (EndWall && FMath::Abs(Sideways) > 60.f)
		{
			const FVector2D Outward = -FrontJ;
			FMilLineSegment& Segment = Out.Connectors.AddDefaulted_GetRef();
			Segment.Location = FVector(Corner + Outward * (Profile.PitHalf + EndWall->HalfExtent.Y - 30.f), Cursor.Z);
			Segment.Yaw = FRotator::NormalizeAxis(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Outward.Y, Outward.X))) - 90.f);
			Segment.Definition = EndWall;
			Segment.HalfExtent = EndWall->HalfExtent;
			Segment.bEnd = true;
			Segment.bValid = true;
		}
		if (FMath::Abs(Sideways) > 60.f)
		{
			const FVector2D Dir = Sideways >= 0.f ? TanJ : -TanJ;
			Leg(Corner + Dir * 60.f, Dir, FMath::Abs(Sideways) - 60.f + 30.f, JunctionYaw);
		}
		Out.Trench = TrenchPieceAtS(Clicked.TrenchLine, Junction) != INDEX_NONE ? TrenchPieceAtS(Clicked.TrenchLine, Junction) : Piece;
		Out.JunctionVariant = 3;
		return true;
	}
	if (Out.Mode == EMilTrenchAttach::Into)
	{
		// Ueberbaut: alle Stuecke der Linie, deren Bereich unter den Grundriss reicht (laengs Y des Bauwerks)
		for (const int32 p : LineState.Pieces)
		{
			const FMilStructureState& P = Structures[p];
			if (P.Definition && !P.bDestroyed && P.TrenchVariant == 0 && P.LineS1 > S - Half.Y + 20.f && P.LineS0 < S + Half.Y - 20.f)
			{
				Out.Covered.AddUnique(p);
			}
		}
	}
	else if ((Out.Mode == EMilTrenchAttach::Front || Out.Mode == EMilTrenchAttach::Rear) && Structures[Out.Trench].Definition)
	{
		// Verbindungsgraben quer zur Linie: vom Rand der Grube bis in den Eingang
		const UMilStructureDefinition* TrenchDef = Structures[Out.Trench].Definition;
		const UMilStructureDefinition* Connector = TrenchDef->LineConnector;
		if (!Connector)
		{
			// Eckstuecke tragen kein Verbindungsstueck - das der Linie (erstes Stueck mit einem)
			for (const int32 p : LineState.Pieces)
			{
				if (Structures[p].Definition && Structures[p].Definition->LineConnector)
				{
					Connector = Structures[p].Definition->LineConnector;
					break;
				}
			}
		}
		if (Connector)
		{
			const FVector Entrance = Out.Location + FRotator(0.f, Out.Yaw, 0.f).RotateVector(FVector(Definition.GetEntrance(), 0.f));
			const FVector Local = Rotation.UnrotateVector((Entrance - Origin) * FVector(1.f, 1.f, 0.f));
			const float Sign = Local.X >= 0.f ? 1.f : -1.f;
			const float Start = Profile.PitHalf;
			const float Length = FMath::Max(FMath::Abs(static_cast<float>(Local.X)) + 30.f - Start, 50.f);
			const float PieceLength = FMath::Max(2.f * Connector->HalfExtent.Y - 10.f, 50.f);
			const int32 Count = FMath::Max(FMath::CeilToInt(Length / PieceLength), 1);
			for (int32 k = 0; k < Count; ++k)
			{
				const float Along = Start + (k + 0.5f) * Length / Count;
				FMilLineSegment& Segment = Out.Connectors.AddDefaulted_GetRef();
				Segment.Location = Origin + Rotation.RotateVector(FVector(Sign * Along, Local.Y, 0.f));
				Segment.Location.Z = Cursor.Z;
				Segment.Yaw = FRotator::NormalizeAxis(FrontYaw - 90.f);	// Laengsachse (Y) des Stuecks quer zum Graben
				Segment.Definition = Connector;
				Segment.HalfExtent = Connector->HalfExtent;
				Segment.bEnd = true;
				Segment.bValid = true;
			}
			Out.JunctionVariant = Sign > 0.f ? 2 : 3;
		}
	}
	return true;
}

int32 UMilEngineeringSubsystem::StartBuildAttached(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition, const FVector& Cursor,
	bool bOver, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const FString& Reason) { if (OutReason) { *OutReason = Reason; } return 0; };
	if (!CanBuild(Units, Definition))
	{
		return Fail(TEXT("keine geeigneten Soldaten"));
	}
	FMilTrenchSnap Snap;
	if (!SnapToTrench(Definition, Cursor, bOver, Snap))
	{
		return Fail(TEXT("kein Graben in der Naehe"));
	}
	FString Reason;
	if (!CanPlaceStructure(Definition, Snap.Location, Snap.Yaw, &Reason, true))
	{
		return Fail(Reason);
	}
	FBuildLine Line;
	Line.Workers = PickWorkers(Units, Definition);
	Line.Faction = Faction;
	if (Line.Workers.IsEmpty())
	{
		return Fail(TEXT("keine Arbeiter"));
	}
	auto Queue = [&](const UMilStructureDefinition& Def, const FVector& Location, float Yaw)
	{
		const int32 Index = CreateSite(Def, Location, Yaw, Faction);
		FBuildTask& Task = BuildTasks.AddDefaulted_GetRef();
		Task.Structure = Index;
		Task.bQueued = true;
		Line.Structures.Add(Index);
		return Index;
	};
	FAttachment Attachment;
	Attachment.Structure = Queue(Definition, Snap.Location, Snap.Yaw);
	SetAttachVariant(Attachment.Structure, AttachVariantFor(Snap.Mode, Structures[Snap.Trench].Definition->DigDepth));	// K7-5
	for (const FMilLineSegment& Segment : Snap.Connectors)
	{
		Queue(*Segment.Definition, Segment.Location, Segment.Yaw);
	}
	Attachment.Covered = Snap.Covered;
	Attachment.Junction = Snap.JunctionVariant != 0 ? Snap.Trench : INDEX_NONE;
	Attachment.JunctionVariant = Snap.JunctionVariant;
	Attachments.Add(MoveTemp(Attachment));
	const int32 Sites = Line.Structures.Num();
	UE_LOG(LogMilSim, Log, TEXT("Bauen am Graben: %s (%s), %d Verbindungsstuecke, %d Arbeiter"), *Definition.DisplayName.ToString(),
		*UEnum::GetValueAsString(Snap.Mode), Snap.Connectors.Num(), Line.Workers.Num());
	BuildLines.Add(MoveTemp(Line));
	UpdateBuildLines();
	return Sites;
}

int32 UMilEngineeringSubsystem::PlaceFinishedAttached(const UMilStructureDefinition& Definition, const FVector& Cursor, bool bOver,
	const FGameplayTag& Faction, FMilTrenchSnap* OutSnap)
{
	FMilTrenchSnap Snap;
	if (!SnapToTrench(Definition, Cursor, bOver, Snap))
	{
		return INDEX_NONE;
	}
	const int32 Index = PlaceFinishedStructure(Definition, Snap.Location, Snap.Yaw, Faction, false);
	SetAttachVariant(Index, AttachVariantFor(Snap.Mode, Structures[Snap.Trench].Definition->DigDepth));	// K7-5
	for (const FMilLineSegment& Segment : Snap.Connectors)
	{
		PlaceFinishedStructure(*Segment.Definition, Segment.Location, Segment.Yaw, Faction);
	}
	for (const int32 Covered : Snap.Covered)
	{
		SetTrenchVariant(Covered, 1);
		ApplyCover(Covered, Index);
	}
	if (Snap.JunctionVariant != 0)
	{
		SetTrenchVariant(Snap.Trench, Snap.JunctionVariant);
	}
	if (OutSnap)
	{
		*OutSnap = MoveTemp(Snap);
	}
	return Index;
}

void UMilEngineeringSubsystem::UpdateAttachments()
{
	for (int32 a = Attachments.Num() - 1; a >= 0; --a)
	{
		const FAttachment& Attachment = Attachments[a];
		if (!Structures.IsValidIndex(Attachment.Structure) || Structures[Attachment.Structure].bDestroyed)
		{
			Attachments.RemoveAt(a);
			continue;
		}
		const bool bTask = BuildTasks.ContainsByPredicate([&](const FBuildTask& T) { return T.Structure == Attachment.Structure; });
		if (Structures[Attachment.Structure].BuildProgress < 1.f)
		{
			if (!bTask)
			{
				Attachments.RemoveAt(a);	// aufgegeben
			}
			continue;
		}
		for (const int32 Covered : Attachment.Covered)
		{
			SetTrenchVariant(Covered, 1);
			ApplyCover(Covered, Attachment.Structure);
		}
		if (Attachment.Junction != INDEX_NONE)
		{
			SetTrenchVariant(Attachment.Junction, Attachment.JunctionVariant);
		}
		Attachments.RemoveAt(a);
	}
}

void UMilEngineeringSubsystem::SetTrenchVariant(int32 Structure, uint8 Variant)
{
	if (!Structures.IsValidIndex(Structure))
	{
		return;
	}
	Structures[Structure].TrenchVariant = Variant;
	if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structures[Structure].Actor.Get()))
	{
		Actor->SetTrenchVariant(Variant);
	}
}

// FW-M3: Bunker und Kampfstaende (Holz/Beton) in einer Reihe 25 m vor der Kamera, Scharten von der Kamera weg
static FAutoConsoleCommandWithWorld GMilFwPositionsCommand(
	TEXT("MilSim.Fw.Positions"),
	TEXT("Kapitel FW: Bunker Holz/Beton und die sechs Kampfstaende fertig in einer Reihe vor die Kamera setzen."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		if (!Engineering || !Pawn)
		{
			return;
		}
		const TCHAR* Tags[] = { TEXT("Bunker"), TEXT("BunkerConcrete"), TEXT("FightPosRifleWood"), TEXT("FightPosRifleConcrete"),
			TEXT("FightPosMGWood"), TEXT("FightPosMGConcrete"), TEXT("FightPosATWood"), TEXT("FightPosATConcrete") };
		const FRotator Yaw(0.f, Pawn->GetActorRotation().Yaw, 0.f);
		float Y = -1800.f;
		for (const TCHAR* Tag : Tags)
		{
			const UMilStructureDefinition* Def = Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false));
			if (!Def)
			{
				continue;
			}
			Y += Def->HalfExtent.Y;
			const FVector At = Pawn->GetActorLocation() + Yaw.RotateVector(FVector(2500.f, Y, 0.f));
			Engineering->PlaceFinishedStructure(*Def, At, Yaw.Yaw, FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"), false));
			Y += Def->HalfExtent.Y + 300.f;
		}
	}));

// FW-M4: tiefer Zickzackgraben vor der Kamera mit eingebauten Stellungen - Schuetzenkampfstand hinein, MG-Kampfstand
// davor, Panzerabwehr-Kampfstand davor, Bunker dahinter; Stirnwaende an beiden Enden
static FAutoConsoleCommandWithWorld GMilFwAttachCommand(
	TEXT("MilSim.Fw.Attach"),
	TEXT("Kapitel FW: tiefen Graben mit eingebauten Kampfstaenden (hinein, davor) und Bunker (dahinter) vor die Kamera setzen."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering ? Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false)) : nullptr;
		};
		const UMilStructureDefinition* Deep = Def(TEXT("TrenchDeep"));
		if (!Deep || !Pawn)
		{
			return;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"), false);
		const FRotator Yaw(0.f, Pawn->GetActorRotation().Yaw, 0.f);
		const FVector Base = Pawn->GetActorLocation() + Yaw.RotateVector(FVector(2500.f, 0.f, 0.f));
		auto P = [&](float X, float Y) { return Base + Yaw.RotateVector(FVector(X, Y, 0.f)); };
		const TArray<FVector> Points = { P(0.f, -2000.f), P(0.f, -400.f), P(-700.f, 300.f), P(-700.f, 2000.f) };
		TArray<FMilLineSegment> Plan;
		Engineering->PlanStructureLine(*Deep, Points, Pawn->GetActorLocation(), false, Plan);
		Engineering->PlaceFinishedLine(*Deep, Points, Pawn->GetActorLocation(), false, Blue);
		TArray<const FMilLineSegment*> Pieces;
		for (const FMilLineSegment& Segment : Plan)
		{
			if (!Segment.bCorner && !Segment.bEnd)
			{
				Pieces.Add(&Segment);
			}
		}
		struct FItem { const TCHAR* Tag; int32 Piece; float Offset; };
		const FItem Items[] = { { TEXT("FightPosRifleWood"), 1, 0.f }, { TEXT("FightPosMGConcrete"), 3, 350.f },
			{ TEXT("Bunker"), 7, -500.f }, { TEXT("FightPosATWood"), 9, 400.f } };
		for (const FItem& Item : Items)
		{
			const UMilStructureDefinition* Structure = Def(Item.Tag);
			if (Structure && Pieces.IsValidIndex(Item.Piece))
			{
				const FMilLineSegment& At = *Pieces[Item.Piece];
				Engineering->PlaceFinishedAttached(*Structure, At.Location + FRotator(0.f, At.Yaw, 0.f).Vector() * Item.Offset, false, Blue);
			}
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GMilFwTrenchCommand(
	TEXT("MilSim.Fw.Trench"),
	TEXT("Kapitel FW: fertigen Zickzack-Graben 25 m vor dem Kamerafokus setzen (MilSim.Fw.Trench [0 flach | 1 tief])."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		const bool bDeep = Args.Num() > 0 && FCString::Atoi(*Args[0]) != 0;
		const UMilStructureDefinition* Def = Engineering ? Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(
			bDeep ? TEXT("MilSim.Structure.TrenchDeep") : TEXT("MilSim.Structure.TrenchShallow"), false)) : nullptr;
		if (!Def || !Pawn)
		{
			UE_LOG(LogMilSim, Warning, TEXT("MilSim.Fw.Trench: Grabendefinition oder Kamera fehlt"));
			return;
		}
		const FRotator Yaw(0.f, Pawn->GetActorRotation().Yaw, 0.f);
		const FVector Base = Pawn->GetActorLocation() + Yaw.RotateVector(FVector(2500.f, 0.f, 0.f));
		auto P = [&](float X, float Y) { return Base + Yaw.RotateVector(FVector(X, Y, 0.f)); };
		const TArray<FVector> Points = { P(0.f, -2000.f), P(0.f, -700.f), P(-800.f, 100.f), P(-800.f, 900.f), P(0.f, 1700.f) };
		Engineering->PlaceFinishedLine(*Def, Points, Pawn->GetActorLocation(), false,
			FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"), false));
	}));

int32 UMilEngineeringSubsystem::StartBuildLine(TConstArrayView<FMilUnitId> Units, const UMilStructureDefinition& Definition,
	TConstArrayView<FVector> Points, bool bFlip, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const FString& Reason) { if (OutReason) { *OutReason = Reason; } return 0; };
	if (!CanBuild(Units, Definition))
	{
		return Fail(TEXT("keine geeigneten Soldaten"));
	}
	FVector From = Points.IsEmpty() ? FVector::ZeroVector : Points[0];
	UnitSubsystem->GetStore().ComputeCentroid(Units, From);
	TArray<FMilLineSegment> Segments;
	PlanStructureLine(Definition, Points, From, bFlip, Segments);
	FBuildLine Line;
	Line.Workers = PickWorkers(Units, Definition);
	Line.Faction = Faction;
	FString FirstReason;
	if (Definition.bTunnel)
	{
		// FW-M6: ein Tunnel mit Luecke waere keiner - nur ganz
		for (const FMilLineSegment& Segment : Segments)
		{
			if (!Segment.bValid)
			{
				return Fail(Segment.Reason);
			}
		}
		if (Segments.IsEmpty())
		{
			return Fail(TEXT("Tunnel zu kurz"));
		}
	}
	for (const FMilLineSegment& Segment : Segments)
	{
		if (!Segment.bValid)
		{
			FirstReason = FirstReason.IsEmpty() ? Segment.Reason : FirstReason;
			continue;
		}
		const int32 Index = CreateSite(Segment.Definition ? *Segment.Definition : Definition, Segment.Location, Segment.Yaw, Faction);
		FBuildTask& Task = BuildTasks.AddDefaulted_GetRef();
		Task.Structure = Index;
		Task.bQueued = true;
		Line.Structures.Add(Index);
	}
	if (Line.Structures.IsEmpty() || Line.Workers.IsEmpty())
	{
		return Fail(FirstReason.IsEmpty() ? FString(TEXT("kein gueltiger Abschnitt")) : FirstReason);
	}
	if (OutReason && !FirstReason.IsEmpty())
	{
		*OutReason = FString::Printf(TEXT("%d Abschnitte ausgelassen (%s)"), Segments.Num() - Line.Structures.Num(), *FirstReason);
	}
	const int32 Built = Line.Structures.Num();
	if (Definition.bTunnel)
	{
		TArray<FVector> Ends(Points);
		SnapTunnelEnds(Ends);	// GK-M5
		RegisterTunnel(Line.Structures, Ends[0], Ends.Last(), Faction);
	}
	else if (Definition.LineCorner && Definition.DigDepth > 0.f)
	{
		RegisterTrenchLine(Definition, Points, Line.Structures);	// K7-4
	}
	UE_LOG(LogMilSim, Log, TEXT("Linie %s: %d von %d Abschnitten, %d Arbeiter"), *Definition.DisplayName.ToString(), Built, Segments.Num(), Line.Workers.Num());
	BuildLines.Add(MoveTemp(Line));
	UpdateBuildLines();	// ersten Abschnitt sofort beginnen
	return Built;
}

void UMilEngineeringSubsystem::UpdateBuildLines()
{
	for (int32 l = BuildLines.Num() - 1; l >= 0; --l)
	{
		FBuildLine& Line = BuildLines[l];
		auto FindTask = [this](int32 Structure) { return BuildTasks.IndexOfByPredicate([Structure](const FBuildTask& T) { return T.Structure == Structure; }); };
		// Laufender Abschnitt: noch in Arbeit -> nichts zu tun. Aufgegeben (ohne Aufgabe, nicht fertig) -> Linie endet.
		if (Line.Active != INDEX_NONE)
		{
			const int32 Structure = Line.Structures[Line.Active];
			const bool bDone = !Structures.IsValidIndex(Structure) || Structures[Structure].bDestroyed || Structures[Structure].BuildProgress >= 1.f;
			if (!bDone && FindTask(Structure) != INDEX_NONE)
			{
				continue;
			}
			if (!bDone)
			{
				// Aufgegeben: die wartenden Abschnitte werden normale Baustellen ohne Arbeiter (und spaeter aufgegeben)
				for (int32 k = Line.Active + 1; k < Line.Structures.Num(); ++k)
				{
					const int32 TaskIndex = FindTask(Line.Structures[k]);
					if (TaskIndex != INDEX_NONE)
					{
						BuildTasks[TaskIndex].bQueued = false;
					}
				}
				UE_LOG(LogMilSim, Log, TEXT("Linie abgebrochen (Abschnitt %d aufgegeben)"), Line.Active + 1);
				BuildLines.RemoveAt(l);
				continue;
			}
		}
		// Naechster Abschnitt, der noch eine Aufgabe hat
		int32 Next = Line.Active + 1;
		while (Next < Line.Structures.Num() && FindTask(Line.Structures[Next]) == INDEX_NONE)
		{
			++Next;
		}
		TArray<FMilUnitId> Workers;
		for (const FMilUnitId Unit : Line.Workers)
		{
			if (UnitSubsystem->GetStore().CanAct(Unit))
			{
				Workers.Add(Unit);
			}
		}
		if (Next >= Line.Structures.Num() || Workers.IsEmpty())
		{
			BuildLines.RemoveAt(l);
			continue;
		}
		Line.Active = Next;
		FBuildTask& Task = BuildTasks[FindTask(Line.Structures[Next])];
		Task.bQueued = false;
		Task.Workers = Workers;
		Task.IdleSeconds = 0.f;
		if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
		{
			FMilCommandRequest Move;
			Move.IssuerFaction = Line.Faction;
			Move.CommandType = MilSimTags::Command_Move;
			Move.bImmediate = true;
			Move.Units = Workers;
			Move.TargetLocation = Structures[Line.Structures[Next]].Location;
			Commands->SubmitRequest(Move);
		}
	}
}

void UMilEngineeringSubsystem::GetBuildSites(TArray<FMilBuildSite>& OutSites, const FGameplayTag& Faction) const
{
	OutSites.Reset();
	for (const FBuildTask& Task : BuildTasks)
	{
		if (!Structures.IsValidIndex(Task.Structure))
		{
			continue;
		}
		const FMilStructureState& Structure = Structures[Task.Structure];
		// Zerstoert oder fertig: keine Baustelle mehr. Fertig kann vorkommen, bevor der Bauschritt die
		// Aufgabe entfernt - dann ist die Leiste schon weg und nicht einen Augenblick lang voll.
		if (Structure.bDestroyed || !Structure.Definition || Structure.BuildProgress >= 1.f)
		{
			continue;
		}
		if (Faction.IsValid() && Structure.Faction != Faction)
		{
			continue;
		}

		FMilBuildSite& Site = OutSites.AddDefaulted_GetRef();
		Site.Structure = Task.Structure;
		Site.Location = Structure.Location;
		Site.Height = Structure.Definition->GetTotalHeight();
		Site.Progress = Structure.BuildProgress;
		Site.Faction = Structure.Faction;
		Site.DisplayName = Structure.Definition->DisplayName;
		Site.Workers = Task.Workers.Num();
		Site.WorkersOnSite = Task.WorkersOnSite;
		Site.bMaterialShort = Task.bMaterialShort;
		Site.MaterialSupply = Structure.Definition->GetBuildSupply();
		Site.IdleSeconds = Task.IdleSeconds;
	}
	// Kapitel BR: Instandsetzung einer Bruecke erscheint wie eine Baustelle
	for (const FBridgeRepairTask& Task : BridgeRepairTasks)
	{
		if (!Structures.IsValidIndex(Task.Structure) || !Structures[Task.Structure].Definition
			|| (Faction.IsValid() && Task.Faction != Faction))
		{
			continue;
		}
		const FMilStructureState& Structure = Structures[Task.Structure];
		FMilBuildSite& Site = OutSites.AddDefaulted_GetRef();
		Site.Structure = Task.Structure;
		Site.Location = Structure.Location;
		Site.Height = Structure.Definition->GetTotalHeight();
		Site.Progress = Task.Progress;
		Site.Faction = Task.Faction;
		Site.DisplayName = Structure.Definition->DisplayName;
		Site.Workers = Task.Workers.Num();
		Site.WorkersOnSite = Task.WorkersOnSite;
		Site.bMaterialShort = Task.bMaterialShort;
		Site.MaterialSupply = Structure.Definition->GetBuildSupply();
		Site.IdleSeconds = Task.IdleSeconds;
	}
}

void UMilEngineeringSubsystem::UpdateConstruction()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	WorkersOnSite.Reset();
	FGameplayTagContainer Fortify;
	Fortify.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Fortify"), false));
	for (int32 t = BuildTasks.Num() - 1; t >= 0; --t)
	{
		FBuildTask& Task = BuildTasks[t];
		if (!Structures.IsValidIndex(Task.Structure) || Structures[Task.Structure].bDestroyed)
		{
			BuildTasks.RemoveAt(t);
			continue;
		}
		FMilStructureState& Structure = Structures[Task.Structure];
		const UMilStructureDefinition& Definition = *Structure.Definition;
		float Rate = 0.f;
		int32 OnSite = 0;
		for (const FMilUnitId Unit : Task.Workers)
		{
			const int32 i = Store.IndexOf(Unit);
			if (i == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i)
				|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Definition.HalfExtent, Store.GetTransforms()[i].Location, WorkRange))
			{
				continue;
			}
			// Kapitel AU: Arbeitsleistung nach Handwerk; Bauen bildet aus
			Rate += (UnitSubsystem->HasAnyAbility(Unit, Fortify) ? BuildRateFortify : 1.f) * Store.GetTraining()[i].Craft.BuildSpeed;
			++OnSite;
			WorkersOnSite.Add(Unit);
			if (const UMilTrainingDefinition* Training = UnitSubsystem->GetTrainingDefinition())
			{
				UnitSubsystem->AddCraftPoints(Unit, Training->Gain.PerBuildSecond * UpdateSeconds);
			}
		}
		Task.WorkersOnSite = OnSite;
		if (Rate <= 0.f)
		{
			Task.bMaterialShort = false;
			if (Task.bQueued)
			{
				continue;	// Abschnitt einer Linie wartet auf seine Reihe
			}
			Task.IdleSeconds += UpdateSeconds;
			if (Task.IdleSeconds > AbandonSeconds)
			{
				UE_LOG(LogMilSim, Log, TEXT("Baustelle %d aufgegeben (keine Arbeiter)"), Task.Structure);
				BuildTasks.RemoveAt(t);
			}
			continue;
		}
		Task.IdleSeconds = 0.f;
		float Progress = Rate * UpdateSeconds / FMath::Max(Definition.BuildWork, 1.f);
		// Material anteilig: bis zum neuen Fortschritt muss Fortschritt x Bedarf bezahlt sein (Laderaum, sonst Depot in der Naehe)
		if (Definition.BuildMaterial > 0.f)
		{
			const float Needed = FMath::Min(Structure.BuildProgress + Progress, 1.f) * Definition.BuildMaterial - Task.MaterialPaid;
			const float Paid = Needed > 0.f ? TakeSupply(Structure.Location, Structure.Faction, Definition.GetBuildSupply(), Needed) : 0.f;
			Task.MaterialPaid += Paid;
			// Mangel heisst: es wurde weniger bezahlt als gebraucht, obwohl Arbeiter da sind. Nur dann
			// steht die Baustelle am Material und nicht an den Leuten.
			Task.bMaterialShort = Needed > 0.f && Paid < Needed;
			if (Paid < Needed)
			{
				// Fortschritt nur, soweit Material bezahlt ist
				Progress = FMath::Max(0.f, Task.MaterialPaid / Definition.BuildMaterial - Structure.BuildProgress);
			}
		}
		else
		{
			Task.bMaterialShort = false;
		}
		Structure.BuildProgress = FMath::Min(1.f, Structure.BuildProgress + Progress);
		UpdateActorVisual(Task.Structure);
		if (Structure.BuildProgress >= 1.f)
		{
			if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
			{
				Actor->SetObstacleActive(true); // Sperre wirkt ab Fertigstellung (ENG-M4)
			}
			UE_LOG(LogMilSim, Log, TEXT("Bauwerk %s fertig"), *Definition.DisplayName.ToString());
			BuildTasks.RemoveAt(t);
		}
	}
}

EMilPositionRole UMilEngineeringSubsystem::RoleOfUnit(FMilUnitId Unit) const
{
	// Die Aufgabe steht nirgends am Soldaten: Sie ergibt sich daraus, dass er einen Verband fuehrt und
	// welche Waffe er traegt. Beides ist zur Laufzeit vorhanden, eine Rollenmarkierung waere ein zweiter
	// Datenbestand.
	if (const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>())
	{
		const FMilOrganizationModel& Model = Orgs->GetModel();
		const FMilOrgNode* Node = Model.FindOrg(Model.GetOrgOfUnit(Unit));
		if (Node && Node->Commander == Unit)
		{
			return EMilPositionRole::Leader;
		}
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 Index = Store.IndexOf(Unit);
	if (Index == INDEX_NONE)
	{
		return EMilPositionRole::Rifleman;
	}
	const FGameplayTag Class = Store.GetWeaponStats()[Index].WeaponClass;
	static const FGameplayTag MachineGun = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.MachineGun"), false);
	static const FGameplayTag AntiTank = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.AntiTank"), false);
	if (MachineGun.IsValid() && Class == MachineGun)
	{
		return EMilPositionRole::MachineGunner;
	}
	if (AntiTank.IsValid() && Class == AntiTank)
	{
		return EMilPositionRole::AntiTank;
	}
	return EMilPositionRole::Rifleman;
}

int32 UMilEngineeringSubsystem::BuildPlannedWork(const FMilPlannedWork& Work, const FVector& Origin, float Yaw,
	TConstArrayView<FMilUnitId> Workers, const FGameplayTag& Faction, FString* OutReason)
{
	const UMilStructureDefinition* Definition = FindDefinition(Work.StructureType);
	if (!Definition)
	{
		if (OutReason) { *OutReason = FString::Printf(TEXT("Bauwerk %s fehlt"), *Work.StructureType.ToString()); }
		return INDEX_NONE;
	}
	const FVector At = Origin + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Work.Offset.X, Work.Offset.Y, 0.f));
	const float WorkYaw = Yaw + Work.Yaw;
	FString PlaceReason;
	if (!CanPlaceStructure(*Definition, At, WorkYaw, &PlaceReason))
	{
		if (OutReason) { *OutReason = PlaceReason; }
		return INDEX_NONE;
	}
	return StartBuild(Workers, *Definition, At, WorkYaw, Faction);
}

int32 UMilEngineeringSubsystem::StartGroupPosition(TConstArrayView<FMilUnitId> Units, const FVector& Location, float Yaw,
	const FGameplayTag& Faction, EMilFortifyLevel Level, float FrontageCm, FString* OutReason)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Members;
	TArray<EMilPositionRole> Roles;
	for (const FMilUnitId Unit : Units)
	{
		const int32 Index = Store.IndexOf(Unit);
		if (Index == INDEX_NONE || !Store.CanAct(Unit) || CrewSubsystem->IsInVehicle(Index))
		{
			continue;	// wer im Fahrzeug sitzt, graebt nicht
		}
		Members.Add(Unit);
		Roles.Add(RoleOfUnit(Unit));
	}
	if (Members.IsEmpty())
	{
		if (OutReason) { *OutReason = TEXT("keine Soldaten zu Fuss"); }
		return 0;
	}

	TArray<FMilPlannedWork> Works;
	MilSim::Defence::PlanGroupPosition(Roles, Level, FrontageCm, Works);
	FPositionTask Task;
	Task.Members = Members;
	Task.Location = Location;
	Task.Yaw = Yaw;
	Task.Faction = Faction;

	int32 Started = 0, Failed = 0;
	FString LastReason;
	for (const FMilPlannedWork& Work : Works)
	{
		if (Work.ForMember == INDEX_NONE)
		{
			Task.Later.Add(Work);	// Graeben erst, wenn die Loecher stehen
			continue;
		}
		const FMilUnitId Worker = Members[Work.ForMember];
		const int32 Structure = BuildPlannedWork(Work, Location, Yaw, { &Worker, 1 }, Faction, &LastReason);
		if (Structure == INDEX_NONE)
		{
			++Failed;
			continue;
		}
		Task.Holes.Add(Structure);
		++Started;
	}
	if (Started > 0)
	{
		PositionTasks.Add(MoveTemp(Task));
	}
	if (OutReason && Failed > 0)
	{
		*OutReason = FString::Printf(TEXT("%d von %d Plaetzen nicht nutzbar (%s)"), Failed, Started + Failed, *LastReason);
	}
	UE_LOG(LogMilSim, Log, TEXT("Gruppenstellung bei %s: %d Loecher begonnen, %d Plaetze nicht nutzbar, %d Graeben folgen"),
		*Location.ToCompactString(), Started, Failed, PositionTasks.IsEmpty() ? 0 : PositionTasks.Last().Later.Num());
	return Started;
}

void UMilEngineeringSubsystem::UpdateGroupPositions()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 t = PositionTasks.Num() - 1; t >= 0; --t)
	{
		FPositionTask& Task = PositionTasks[t];
		Task.Members.RemoveAll([&Store](FMilUnitId U) { return !Store.CanAct(U); });
		if (Task.Members.IsEmpty())
		{
			PositionTasks.RemoveAt(t);
			continue;
		}
		// Phase 1 laeuft, solange ein Loch noch im Bau ist
		const bool bHolesDone = !Task.Holes.ContainsByPredicate([this](int32 S) { return IsUnderConstruction(S); });
		if (!bHolesDone)
		{
			continue;
		}
		if (Task.Later.IsEmpty())
		{
			PositionTasks.RemoveAt(t);	// Stellung fertig
			continue;
		}
		// Phase 2: Graeben zwischen den Loechern, daran arbeitet die ganze Gruppe
		FString Reason;
		for (const FMilPlannedWork& Work : Task.Later)
		{
			BuildPlannedWork(Work, Task.Location, Task.Yaw, Task.Members, Task.Faction, &Reason);
		}
		UE_LOG(LogMilSim, Log, TEXT("Gruppenstellung bei %s: Loecher fertig, %d Grabenabschnitte begonnen"),
			*Task.Location.ToCompactString(), Task.Later.Num());
		Task.Later.Reset();
		PositionTasks.RemoveAt(t);
	}
}

void UMilEngineeringSubsystem::UpdateActorVisual(int32 Structure)
{
	if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structures[Structure].Actor.Get()))
	{
		Actor->SetVisualProgress(Structures[Structure].BuildProgress);
	}
}

int32 UMilEngineeringSubsystem::RegisterMinefield(const FMilMinefieldState& Field)
{
	const int32 Index = Minefields.Add(Field);
	Minefields[Index].KnownBy.Add(Field.Faction); // der Leger kennt sein Feld
	UE_LOG(LogMilSim, Log, TEXT("Minenfeld %d bei %s (%s, %d Minen)"), Index, *Field.Location.ToCompactString(), *Field.Faction.ToString(), Field.Mines);
	return Index;
}

bool UMilEngineeringSubsystem::IsMinefieldKnownBy(int32 Field, const FGameplayTag& Faction) const
{
	return Minefields.IsValidIndex(Field) && Minefields[Field].KnownBy.Contains(Faction);
}

bool UMilEngineeringSubsystem::IsInClearedLane(int32 Field, const FVector& Location) const
{
	if (!Minefields.IsValidIndex(Field))
	{
		return false;
	}
	for (const FMilMinefieldState::FLane& Lane : Minefields[Field].Lanes)
	{
		// geraeumter Teil: vom Start bis Start + Progress x (Ende - Start)
		const FVector Cleared = FMath::Lerp(Lane.Start, Lane.End, Lane.Progress);
		const FVector Closest = FMath::ClosestPointOnSegment(Location * FVector(1.f, 1.f, 0.f), Lane.Start * FVector(1.f, 1.f, 0.f), Cleared * FVector(1.f, 1.f, 0.f));
		if (Lane.Progress > 0.f && FVector::DistSquared2D(Closest, Location) <= FMath::Square(Lane.HalfWidth))
		{
			return true;
		}
	}
	return false;
}

bool UMilEngineeringSubsystem::StartClearLane(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction)
{
	FGameplayTagContainer Clearing;
	Clearing.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.MineClearing"), false));
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Workers;
	for (const FMilUnitId Unit : Units)
	{
		if (Store.CanAct(Unit) && UnitSubsystem->HasAnyAbility(Unit, Clearing))
		{
			Workers.Add(Unit);
		}
	}
	FVector From;
	if (Workers.IsEmpty() || !Store.ComputeCentroid(Workers, From))
	{
		return false;
	}
	// Feld, durch das die Strecke Pioniere -> Ziel fuehrt (Ziel im Feld oder dahinter)
	for (int32 f = 0; f < Minefields.Num(); ++f)
	{
		FMilMinefieldState& Field = Minefields[f];
		const float Reach = static_cast<float>(Field.HalfExtent.Size());
		if (FMath::PointDistToSegment(Field.Location, From, Target) > Reach)
		{
			continue;
		}
		// Gasse ueber die ganze Tiefe: vom Feldrand vor den Pionieren bis zum Rand dahinter
		const FVector Direction = (Target - From).GetSafeNormal2D();
		const FVector Center = Field.Location;
		const FVector Start = Center - Direction * (Reach + 200.f);
		const FVector End = Center + Direction * (Reach + 200.f);
		FMilMinefieldState::FLane Lane;
		Lane.Start = FVector(Start.X, Start.Y, Field.Location.Z);
		Lane.End = FVector(End.X, End.Y, Field.Location.Z);
		// Gasse quer verschoben auf die Linie der Pioniere
		const FVector Side(-Direction.Y, Direction.X, 0.f);
		const float Offset = static_cast<float>(FVector::DotProduct(From - Field.Location, Side));
		Lane.Start += Side * Offset;
		Lane.End += Side * Offset;
		const int32 LaneIndex = Field.Lanes.Add(Lane);
		Field.KnownBy.Add(Faction); // wer raeumt, kennt das Feld
		FLaneTask& Task = LaneTasks.AddDefaulted_GetRef();
		Task.Field = f;
		Task.Lane = LaneIndex;
		Task.Workers = Workers;
		Task.Faction = Faction;
		if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
		{
			FMilCommandRequest Move;
			Move.IssuerFaction = Faction;
			Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
			Move.Units = Workers;
			Move.TargetLocation = Lane.Start;
			Commands->SubmitRequest(Move);
		}
		UE_LOG(LogMilSim, Log, TEXT("Gasse durch Minenfeld %d: %d Pioniere"), f, Workers.Num());
		return true;
	}
	return false;
}

void UMilEngineeringSubsystem::UpdateMinefields()
{
	if (Minefields.IsEmpty())
	{
		return;
	}
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	// Fahrzeuge im Feld: Strecke seit der letzten Pruefung -> Ausloesung nach Dichte (nicht in geraeumten Gassen)
	if (Vehicles && Combat)
	{
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			const FMilVehicleId Id = VStore.GetIdentities()[v].Id;
			const FVector Location = VStore.GetTransforms()[v].Location;
			FVector& Last = LastVehicleLocation.FindOrAdd(Id, Location);
			const FVector Previous = Last;
			const float Distance = static_cast<float>(FVector::Dist2D(Last, Location));
			Last = Location;
			if (Distance < 1.f || VStore.GetStates()[v].bDestroyed || VStore.GetMotions()[v].bAirborne)
			{
				continue;
			}
			static const FGameplayTag ClearMines = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.ClearMines"), false);
			const UMilVehicleDefinition* VehicleDef = VStore.GetDefinitions()[v];
			const bool bClearer = ClearMines.IsValid() && VehicleDef && VehicleDef->HasCapability(ClearMines);
			for (int32 f = 0; f < Minefields.Num(); ++f)
			{
				FMilMinefieldState& Field = Minefields[f];
				if (bClearer && MilSim::Structure::Contains(Field.Location, Field.Yaw, Field.HalfExtent, Location, VehicleDef->Dimensions.X * 0.5f))
				{
					// Minenraeumpanzer (A-M9): Pflug raeumt eine Gasse entlang der Fahrspur (Panzer- und Schuetzenminen), ohne Ausloesung
					int32& LaneIndex = VehicleLanes.FindOrAdd({ Id, f }, INDEX_NONE);
					if (!Field.Lanes.IsValidIndex(LaneIndex) || FVector::Dist2D(Field.Lanes[LaneIndex].End, Previous) > 200.f)
					{
						FMilMinefieldState::FLane Lane;
						Lane.Start = Previous;
						Lane.HalfWidth = FMath::Max(250.f, VehicleDef->Dimensions.Y * 0.5f + 50.f);
						Lane.Progress = 1.f;
						LaneIndex = Field.Lanes.Add(Lane);
						UE_LOG(LogMilSim, Log, TEXT("%s raeumt eine Gasse durch Minenfeld %d"), *Id.ToString(), f);
					}
					Field.Lanes[LaneIndex].End = Location;
					Field.KnownBy.Add(VStore.GetIdentities()[v].Faction);
					continue;
				}
				if (Field.Mines <= 0 || Field.bAntiPersonnel || !MilSim::Structure::Contains(Field.Location, Field.Yaw, Field.HalfExtent, Location) || IsInClearedLane(f, Location))
				{
					continue;
				}
				// Seeminen (B-M7) treffen nur Wasserfahrzeuge, Landminen nur Landfahrzeuge. Die Grundmine wirkt
				// erst ab einem Mindesttiefgang - ein Schlauchboot faehrt darueber hinweg.
				const UMilVehicleDefinition* MineTargetDef = VStore.GetDefinitions()[v];
				const bool bWaterVehicle = MineTargetDef && MineTargetDef->Category == EMilVehicleCategory::Water;
				if (Field.bNaval != bWaterVehicle)
				{
					continue;
				}
				if (Field.bNaval && Field.MinDraftCm > 0.f && (!MineTargetDef || MineTargetDef->Movement.DraftCm < Field.MinDraftCm))
				{
					continue;
				}
				int32& Seed = VStore.GetStatesMutable()[v].RandomSeed;
				FRandomStream Random(Seed ^ 0x2545f491);
				const bool bTrigger = Random.FRand() < MilSim::Structure::MineTriggerChance(Field.DensityPerMeter, Distance);
				Seed = Random.GetCurrentSeed();
				if (!bTrigger)
				{
					continue;
				}
				--Field.Mines;
				Field.KnownBy.Add(VStore.GetIdentities()[v].Faction);
				Combat->ApplyMineHit(v, Field.Damage, Field.Penetration, Field.Faction);
				Combat->OnExplosion.Broadcast(Location, 300.f);
				UE_LOG(LogMilSim, Log, TEXT("Mine im Feld %d trifft %s"), f, *Id.ToString());
				OnMineTriggered.Broadcast(f, Id, Location);
				break;
			}
		}
	}
	// Aufklaeren: Soldaten mit MineClearing nahe einem Feld lernen es kennen
	FGameplayTagContainer Clearing;
	Clearing.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.MineClearing"), false));
	for (int32 f = 0; f < Minefields.Num(); ++f)
	{
		FMilMinefieldState& Field = Minefields[f];
		const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
		if (!Simulation || Simulation->GetSpatialGrid().Num() != Store.Num())
		{
			break;
		}
		TArray<int32> Near;
		Simulation->GetSpatialGrid().QueryRadius(Field.Location, static_cast<float>(Field.HalfExtent.Size()) + MineDetectRange, Near);
		for (const int32 i : Near)
		{
			const FGameplayTag& Faction = Store.GetIdentities()[i].Faction;
			if (!Field.KnownBy.Contains(Faction) && MilSim::Health::CanAct(Store.GetHealth()[i])
				&& MilSim::Structure::Contains(Field.Location, Field.Yaw, Field.HalfExtent, Store.GetTransforms()[i].Location, MineDetectRange)
				&& UnitSubsystem->HasAnyAbility(Store.GetIdentities()[i].Id, Clearing))
			{
				Field.KnownBy.Add(Faction);
				UE_LOG(LogMilSim, Log, TEXT("Minenfeld %d von %s aufgeklaert"), f, *Faction.ToString());
			}
		}
	}
	// Gassen raeumen: Pioniere am Gassenanfang bzw. in der Gasse arbeiten sich vor
	for (int32 t = LaneTasks.Num() - 1; t >= 0; --t)
	{
		FLaneTask& Task = LaneTasks[t];
		if (!Minefields.IsValidIndex(Task.Field) || !Minefields[Task.Field].Lanes.IsValidIndex(Task.Lane))
		{
			LaneTasks.RemoveAt(t);
			continue;
		}
		FMilMinefieldState::FLane& Lane = Minefields[Task.Field].Lanes[Task.Lane];
		const FVector Front = FMath::Lerp(Lane.Start, Lane.End, Lane.Progress);
		int32 Working = 0;
		for (const FMilUnitId Unit : Task.Workers)
		{
			const FMilUnitTransform* T = Store.FindTransform(Unit);
			Working += T && Store.CanAct(Unit) && FVector::DistSquared2D(T->Location, Front) <= FMath::Square(1500.f) ? 1 : 0;
		}
		const float Length = FMath::Max(100.f, static_cast<float>(FVector::Dist2D(Lane.Start, Lane.End)));
		Lane.Progress = FMath::Min(1.f, Lane.Progress + Working * LaneMetersPerSecond * 100.f * UpdateSeconds / Length);
		if (Lane.Progress >= 1.f)
		{
			UE_LOG(LogMilSim, Log, TEXT("Gasse durch Minenfeld %d geraeumt"), Task.Field);
			LaneTasks.RemoveAt(t);
		}
		else
		{
			// Pioniere folgen der Raeumfront: alle 3 s, wenn ihr Schwerpunkt weiter als 5 m vor der Front liegt
			Task.SinceMove += UpdateSeconds;
			FVector Center;
			if (Task.SinceMove >= 3.f && Store.ComputeCentroid(Task.Workers, Center) && FVector::DistSquared2D(Center, Front) > FMath::Square(500.f))
			{
				Task.SinceMove = 0.f;
				if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
				{
					FMilCommandRequest Move;
					Move.IssuerFaction = Task.Faction;
					Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
					Move.Units = Task.Workers;
					Move.TargetLocation = Front;
					Commands->SubmitRequest(Move);
				}
			}
		}
	}
}

int32 UMilEngineeringSubsystem::RegisterIED(const FMilIEDState& IED)
{
	const int32 Index = IEDs.Add(IED);
	IEDs[Index].KnownBy.Add(IED.Faction);
	UE_LOG(LogMilSim, Log, TEXT("IED %d bei %s (%s, %s)"), Index, *IED.Location.ToCompactString(), *IED.Faction.ToString(),
		IED.Trigger == EMilIEDTrigger::Vehicle ? TEXT("Fahrzeug") : IED.Trigger == EMilIEDTrigger::Remote ? TEXT("Fernzuendung") : TEXT("Annaeherung"));
	return Index;
}

bool UMilEngineeringSubsystem::IsIEDKnownBy(int32 IED, const FGameplayTag& Faction) const
{
	return IEDs.IsValidIndex(IED) && IEDs[IED].KnownBy.Contains(Faction);
}

bool UMilEngineeringSubsystem::StartDefuse(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction)
{
	FGameplayTagContainer EOD;
	EOD.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.EOD"), false));
	TArray<FMilUnitId> Workers;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (const FMilUnitId Unit : Units)
	{
		if (Store.CanAct(Unit) && UnitSubsystem->HasAnyAbility(Unit, EOD))
		{
			Workers.Add(Unit);
		}
	}
	// naechste bekannte, aktive Sprengfalle am Ziel (10 m)
	int32 Best = INDEX_NONE;
	double BestDistance = FMath::Square(1000.0);
	for (int32 k = 0; k < IEDs.Num(); ++k)
	{
		const double Distance = FVector::DistSquared2D(IEDs[k].Location, Target);
		if (IEDs[k].bActive && IEDs[k].KnownBy.Contains(Faction) && Distance < BestDistance)
		{
			Best = k;
			BestDistance = Distance;
		}
	}
	if (Workers.IsEmpty() || Best == INDEX_NONE)
	{
		return false;
	}
	// ein Entschaerfer genuegt (die anderen bleiben zurueck)
	Workers.SetNum(1);
	DefuseTasks.RemoveAll([Best](const FDefuseTask& T) { return T.IED == Best; });
	FDefuseTask& Task = DefuseTasks.AddDefaulted_GetRef();
	Task.IED = Best;
	Task.Workers = Workers;
	Task.Faction = Faction;
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = Workers;
		Move.TargetLocation = IEDs[Best].Location;
		Commands->SubmitRequest(Move);
	}
	UE_LOG(LogMilSim, Log, TEXT("IED %d: Entschaerfen durch %s"), Best, *Workers[0].ToString());
	return true;
}

void UMilEngineeringSubsystem::DetonateIED(int32 IED)
{
	FMilIEDState& Device = IEDs[IED];
	Device.bActive = false;
	DefuseTasks.RemoveAll([IED](const FDefuseTask& T) { return T.IED == IED; });
	UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	if (Vehicles && Combat)
	{
		// Fahrzeuge ueber/neben der Ladung: schwerer Treffer von unten
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			if (!VStore.GetStates()[v].bDestroyed && FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Device.Location) <= FMath::Square(Device.TriggerRadius + 200.f))
			{
				Combat->ApplyMineHit(v, Device.VehicleDamage, Device.VehiclePenetration, Device.Faction);
			}
		}
	}
	const int32 Casualties = Combat ? Combat->DetonateAt(Device.Location, Device.BlastDamage, Device.LethalRadius, Device.FragRadius, Device.Faction) : 0;
	UE_LOG(LogMilSim, Log, TEXT("IED %d detoniert bei %s: %d Ausfaelle"), IED, *Device.Location.ToCompactString(), Casualties);
	OnIEDDetonated.Broadcast(IED, Device.Location);
}

void UMilEngineeringSubsystem::UpdateIEDs()
{
	if (IEDs.IsEmpty())
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	// Z-M6: Sprengfallen im Legen sind noch nicht scharf (bActive = false bis fertig)
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	const bool bGrid = Simulation && Simulation->GetSpatialGrid().Num() == Store.Num();
	FGameplayTagContainer EOD;
	EOD.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.EOD"), false));
	// Entschaerfer schuetzen ihre Sprengfalle vor dem eigenen Ausloesen
	TSet<FMilUnitId> Defusers;
	for (const FDefuseTask& Task : DefuseTasks)
	{
		Defusers.Append(Task.Workers);
	}
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	for (int32 k = 0; k < IEDs.Num(); ++k)
	{
		FMilIEDState& Device = IEDs[k];
		if (!Device.bActive)
		{
			continue;
		}
		// Ausloesen: Fahrzeuge (beide Arten), Soldaten zu Fuss (nur Annaeherung)
		bool bTrigger = false;
		if (Vehicles)
		{
			const FMilVehicleStore& VStore = Vehicles->GetStore();
			for (int32 v = 0; v < VStore.Num() && !bTrigger; ++v)
			{
				bTrigger = Device.Trigger != EMilIEDTrigger::Remote && VStore.GetIdentities()[v].Faction != Device.Faction && !VStore.GetStates()[v].bDestroyed && !VStore.GetMotions()[v].bAirborne
					&& FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Device.Location) <= FMath::Square(Device.TriggerRadius);
			}
		}
		TArray<int32> Near;
		if (bGrid)
		{
			Simulation->GetSpatialGrid().QueryRadius(Device.Location, IEDDetectRange, Near);
		}
		for (const int32 i : Near)
		{
			if (bTrigger)
			{
				break;
			}
			const FGameplayTag& Faction = Store.GetIdentities()[i].Faction;
			if (Faction == Device.Faction || !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i))
			{
				continue;
			}
			const FMilUnitId Unit = Store.GetIdentities()[i].Id;
			const double Distance = FVector::DistSquared2D(Store.GetTransforms()[i].Location, Device.Location);
			if (Device.Trigger == EMilIEDTrigger::Proximity && Distance <= FMath::Square(Device.TriggerRadius) && !Defusers.Contains(Unit))
			{
				bTrigger = true;
				break;
			}
			// Aufklaeren: Wahrscheinlichkeit je Pruefung, EOD vierfach, laufend halbiert (reproduzierbar ueber den Zufall des Soldaten)
			if (!Device.KnownBy.Contains(Faction))
			{
				const bool bEOD = UnitSubsystem->HasAnyAbility(Unit, EOD);
				const bool bMoving = Store.GetMovements()[i].Velocity.SizeSquared2D() > FMath::Square(200.f);
				const float Chance = IEDDetectChance * (bEOD ? 4.f : 1.f) * (bMoving ? 0.5f : 1.f);
				FRandomStream Random(Store.GetCombat()[i].RandomSeed ^ (0x51ed270b + k));
				if (Random.FRand() < Chance)
				{
					Device.KnownBy.Add(Faction);
					UE_LOG(LogMilSim, Log, TEXT("IED %d von %s erkannt (%s)"), k, *Unit.ToString(), bEOD ? TEXT("EOD") : TEXT("Zufall"));
				}
				Store.GetCombatMutable()[i].RandomSeed = Random.GetCurrentSeed();
			}
		}
		if (bTrigger)
		{
			DetonateIED(k);
		}
	}
	// Entschaerfen: Arbeiter am Ort sammeln Zeit
	for (int32 t = DefuseTasks.Num() - 1; t >= 0; --t)
	{
		FDefuseTask& Task = DefuseTasks[t];
		if (!IEDs.IsValidIndex(Task.IED) || !IEDs[Task.IED].bActive)
		{
			DefuseTasks.RemoveAt(t);
			continue;
		}
		const FMilUnitTransform* T = Store.FindTransform(Task.Workers[0]);
		if (T && Store.CanAct(Task.Workers[0]) && FVector::DistSquared2D(T->Location, IEDs[Task.IED].Location) <= FMath::Square(DefuseRange))
		{
			Task.Progress += UpdateSeconds;
		}
		if (Task.Progress >= DefuseSeconds)
		{
			IEDs[Task.IED].bActive = false;
			UE_LOG(LogMilSim, Log, TEXT("IED %d entschaerft"), Task.IED);
			OnIEDDefused.Broadcast(Task.IED, IEDs[Task.IED].Location);
			DefuseTasks.RemoveAt(t);
		}
	}
}

void UMilEngineeringSubsystem::AvoidKnownMinefields(const FGameplayTag& Faction, const FVector& From, TArray<FVector>& InOutWaypoints) const
{
	for (int32 f = 0; f < Minefields.Num(); ++f)
	{
		const FMilMinefieldState& Field = Minefields[f];
		if (Field.Mines <= 0 || !Field.KnownBy.Contains(Faction))
		{
			continue;
		}
		const FRotator ToLocal(0.f, -Field.Yaw, 0.f);
		const FVector2D Half = Field.HalfExtent + FVector2D(MinefieldAvoidMargin, MinefieldAvoidMargin);
		const FBox Box(FVector(-Field.HalfExtent.X, -Field.HalfExtent.Y, -1.f), FVector(Field.HalfExtent.X, Field.HalfExtent.Y, 1.f));
		auto Local = [&](const FVector& World) { const FVector L = ToLocal.RotateVector((World - Field.Location) * FVector(1.f, 1.f, 0.f)); return L; };
		for (int32 k = 0; k < InOutWaypoints.Num(); ++k)
		{
			const FVector A = Local(k == 0 ? From : InOutWaypoints[k - 1]);
			const FVector B = Local(InOutWaypoints[k]);
			// Ziel bzw. Start im Feld: nicht umleiten (bewusst hinein bzw. heraus)
			if (Box.IsInsideXY(A) || Box.IsInsideXY(B))
			{
				continue;
			}
			FVector HitLocation, HitNormal;
			float HitTime;
			if (!FMath::LineExtentBoxIntersection(Box, A, B, FVector::ZeroVector, HitLocation, HitNormal, HitTime))
			{
				continue;
			}
			// Umweg ueber die Seite (lokal +/-Y bzw. +/-X), die der Strecke naeher liegt, zwei Ecken in Fahrtrichtung
			const FVector Mid = (A + B) * 0.5f;
			const FVector Dir = (B - A).GetSafeNormal2D();
			const bool bAlongX = FMath::Abs(Dir.X) >= FMath::Abs(Dir.Y);
			FVector C1, C2;
			if (bAlongX)
			{
				const float Side = Mid.Y >= 0.f ? Half.Y : -Half.Y;
				C1 = FVector(-Half.X, Side, 0.f);
				C2 = FVector(Half.X, Side, 0.f);
				if (Dir.X < 0.f) { Swap(C1, C2); }
			}
			else
			{
				const float Side = Mid.X >= 0.f ? Half.X : -Half.X;
				C1 = FVector(Side, -Half.Y, 0.f);
				C2 = FVector(Side, Half.Y, 0.f);
				if (Dir.Y < 0.f) { Swap(C1, C2); }
			}
			const FRotator ToWorld(0.f, Field.Yaw, 0.f);
			const float Z = InOutWaypoints[k].Z;
			const FVector W1 = Field.Location + ToWorld.RotateVector(C1), W2 = Field.Location + ToWorld.RotateVector(C2);
			InOutWaypoints.Insert({ FVector(W1.X, W1.Y, Z), FVector(W2.X, W2.Y, Z) }, k);
			UE_LOG(LogMilSim, Verbose, TEXT("Umweg um Minenfeld %d"), f);
			k += 2;
		}
	}
}

static TAutoConsoleVariable<int32> CVarMilAIEngineering(TEXT("MilSim.AI.Engineering"), 1,
	TEXT("Pionier- und Ortskampf-KI (Eingraben, Minen, Gebaeude besetzen/raeumen): 1 = an, 0 = aus (Lastfall Idle)"));

void UMilEngineeringSubsystem::UpdateAIEngineering()
{
	const IConsoleVariable* AIEnabled = IConsoleManager::Get().FindConsoleVariable(TEXT("MilSim.AI.Enabled"));
	if ((AIEnabled && AIEnabled->GetInt() == 0) || CVarMilAIEngineering.GetValueOnGameThread() == 0)
	{
		return;
	}
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilOrgAISubsystem* AI = GetWorld()->GetSubsystem<UMilOrgAISubsystem>();
	UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	if (!Orgs || !AI || !Commands)
	{
		return;
	}
	const FGameplayTag PlayerFaction = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
	const FMilOrganizationModel& Model = Orgs->GetModel();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const UMilStructureDefinition* Foxhole = FindDefinition(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Structure.Foxhole"), false));
	FGameplayTagContainer Breaching;
	Breaching.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Breaching"), false));
	int32 BuildsStarted = 0; // Z-M6: hoechstens AIBuildsPerUpdate neue Stellungen/Minenfelder je Pruefung (keine Lastspitze)
	for (const FMilOrgId Root : Model.GetRootOrgs())
	{
		const FMilOrgNode* Node = Model.FindOrg(Root);
		if (!Node || Node->Faction == PlayerFaction)
		{
			continue;
		}
		TArray<FMilUnitId> Members;
		Model.CollectUnitsRecursive(Root, Members);
		Members.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		FVector Center;
		if (Members.IsEmpty() || !Store.ComputeCentroid(Members, Center))
		{
			continue;
		}
		// Sperren beseitigen: Pioniere mit Sprengladung gegen gegnerische Sperren in der Naehe
		TArray<FMilUnitId> Breachers = Members.FilterByPredicate([&](FMilUnitId U)
		{
			const FMilUnitSecondary* Secondary = Store.FindSecondary(U);
			return UnitSubsystem->HasAnyAbility(U, Breaching) && Secondary && Secondary->Weapon && Secondary->Ammo > 0;
		});
		// Pioniere schon beim Sprengen: kein Eingraben (ein Fahrbefehl wuerde den Anmarsch abbrechen)
		const bool bBreaching = Breachers.ContainsByPredicate([&](FMilUnitId U) { return Store.FindSecondary(U)->Phase != EMilSecondaryPhase::None; });
		bool bBreachOrdered = false;
		for (int32 s = 0; s < Structures.Num() && !Breachers.IsEmpty() && !bBreaching; ++s)
		{
			const FMilStructureState& Obstacle = Structures[s];
			if (Obstacle.bDestroyed || !Obstacle.Definition || Obstacle.Definition->ObstacleNav == EMilObstacleNav::None || Obstacle.Faction == Node->Faction
				|| AIBreachTargets.Contains(s) || FVector::DistSquared2D(Obstacle.Location, Center) > FMath::Square(AIBreachRange))
			{
				continue;
			}
			FMilCommandRequest Charge;
			Charge.IssuerFaction = Node->Faction;
			Charge.CommandType = MilSimTags::Command_Secondary;
			Charge.ParameterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Explosive"), false);
			Charge.Units = Breachers;
			Charge.TargetLocation = Obstacle.Location;
			if (Commands->SubmitRequest(Charge).IsAccepted())
			{
				AIBreachTargets.Add(s);
				bBreachOrdered = true;
				UE_LOG(LogMilSim, Log, TEXT("Pionier-KI: %s sprengt %s"), *Node->Name, *Obstacle.Definition->DisplayName.ToString());
			}
			break;
		}
		if (bBreaching || bBreachOrdered)
		{
			continue;
		}
		// Eingraben (wenn nicht gesprengt wird): Verband haelt (kein Auftrag, kein Kontakt), keine eigene Stellung bzw. Baustelle in 20 m
		EMilOrgAIState State;
		const bool bIdle = !Members.ContainsByPredicate([&](FMilUnitId U) { return Store.FindOrderState(U)->CurrentCommand.IsValid(); });
		// H-M7 Ortskampf: Halten -> freies Gebaeude in der Naehe besetzen; Angriff/Gefecht -> gegnerisch besetztes Gebaeude raeumen
		const bool bInBuilding = Members.ContainsByPredicate([&](FMilUnitId U) { return Occupants.Contains(U); });
		const bool bClearing = ClearTasks.ContainsByPredicate([&](const FClearTask& Task)
			{ return Task.Attackers.ContainsByPredicate([&](FMilUnitId U) { return Members.Contains(U); }); });
		if (BuildsStarted < AIBuildsPerUpdate && !bInBuilding && !bClearing && AI->GetOrgState(Root, State))
		{
			if (State == EMilOrgAIState::Hold && bIdle)
			{
				const int32 Free = FindFreeBuildingNear(Center, AIOccupyRange, Node->Faction, FMath::Max(1, Members.Num() / 2));
				if (Free != INDEX_NONE && StartOccupy(Members, Structures[Free].Location, Node->Faction) > 0)
				{
					++BuildsStarted;
					UE_LOG(LogMilSim, Log, TEXT("Ortskampf-KI: %s besetzt %s"), *Node->Name, *Structures[Free].Definition->DisplayName.ToString());
					continue;
				}
			}
			else if (State == EMilOrgAIState::Attack || State == EMilOrgAIState::Engage)
			{
				const int32 Enemy = FindEnemyBuildingNear(Center, AIClearRange, Node->Faction);
				if (Enemy != INDEX_NONE && StartClearing(Members, Structures[Enemy].Location, Node->Faction))
				{
					++BuildsStarted;
					UE_LOG(LogMilSim, Log, TEXT("Ortskampf-KI: %s raeumt %s"), *Node->Name, *Structures[Enemy].Definition->DisplayName.ToString());
					continue;
				}
			}
		}
		if (bInBuilding || bClearing)
		{
			continue; // im Gebaeude bzw. beim Raeumen: kein Minenfeld, kein Eingraben
		}
		// Z-M6 (vor dem Eingraben): haltende Verbaende mit Minenlegern legen einmal ein Panzerminenfeld 25 m vor ihrer Stellung, wenn Minen in der Naehe sind
		FGameplayTagContainer Laying;
		Laying.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.MineLaying"), false));
		const FGameplayTag MinesAT = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Mines.AntiTank"), false);
		if (BuildsStarted >= AIBuildsPerUpdate)
		{
			break;
		}
		if (!AIMineOrgs.Contains(Root) && AI->GetOrgState(Root, State) && State == EMilOrgAIState::Hold && bIdle
			&& Members.ContainsByPredicate([&](FMilUnitId U) { return UnitSubsystem->HasAnyAbility(U, Laying); }))
		{
			const FMilUnitTransform* Leader = Store.FindTransform(Node->Commander.IsValid() ? Node->Commander : Members[0]);
			const float Yaw = Leader ? Leader->Yaw : 0.f;
			const FVector Site = Center + FRotator(0.f, Yaw, 0.f).Vector() * 2500.f;
			if (HasSupplyNear(Site, Node->Faction, MinesAT) && CanPlaceArea(MineFieldHalfExtent(), Site, Yaw + 90.f, false))
			{
				AIMineOrgs.Add(Root);
				if (StartLayMines(Members, Site, Yaw + 90.f, Node->Faction, false) != INDEX_NONE)
				{
					++BuildsStarted;
					UE_LOG(LogMilSim, Log, TEXT("Pionier-KI: %s legt ein Minenfeld vor der Stellung"), *Node->Name);
				}
			}
		}
		if (AIMineOrgs.Contains(Root) && LayTasks.ContainsByPredicate([&](const FLayTask& Task)
			{ return Task.Workers.ContainsByPredicate([&](FMilUnitId U) { return Members.Contains(U); }); }))
		{
			continue; // erst verlegen, dann eingraben
		}
		if (Foxhole && AI->GetOrgState(Root, State) && State == EMilOrgAIState::Hold && bIdle
			&& !Structures.ContainsByPredicate([&](const FMilStructureState& S) { return !S.bDestroyed && S.Faction == Node->Faction
				&& FVector::DistSquared2D(S.Location, Center) <= FMath::Square(2000.f); }))
		{
			const FMilUnitTransform* Leader = Store.FindTransform(Node->Commander.IsValid() ? Node->Commander : Members[0]);
			const float Yaw = Leader ? Leader->Yaw : 0.f;
			if (StartBuild(Members, *Foxhole, Center + FRotator(0.f, Yaw, 0.f).Vector() * 300.f, Yaw, Node->Faction) != INDEX_NONE)
			{
				++BuildsStarted;
				UE_LOG(LogMilSim, Log, TEXT("Pionier-KI: %s graebt sich ein"), *Node->Name);
			}
		}
	}
}

bool UMilEngineeringSubsystem::CanPlaceStructure(const UMilStructureDefinition& Definition, const FVector& Location, float Yaw, FString* OutReason,
	bool bIgnoreTrenchWorks) const
{
	// FW-M6: ein Tunnel liegt unter der Erde - er darf unter Bauwerken, Graeben und Hindernissen hindurch (kein Navmesh noetig),
	// nur nicht unter Wasser
	if (Definition.bTunnel)
	{
		if (const UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
		{
			static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
			if (Water.IsValid() && const_cast<UMilSurfaceSubsystem*>(Surfaces)->GetSurfaceAt(Location) == Water)
			{
				if (OutReason) { *OutReason = TEXT("unter Wasser"); }
				return false;
			}
		}
		return true;
	}
	return CanPlaceArea(Definition.HalfExtent, Location, Yaw, true, OutReason, bIgnoreTrenchWorks);
}

bool UMilEngineeringSubsystem::CanPlaceArea(const FVector2D& Half, const FVector& Location, float Yaw, bool bCheckStructures, FString* OutReason,
	bool bIgnoreTrenchWorks) const
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	const FRotator Rotation(0.f, Yaw, 0.f);
	const FVector Points[] = { Location,
		Location + Rotation.RotateVector(FVector(Half.X, Half.Y, 0.f)), Location + Rotation.RotateVector(FVector(Half.X, -Half.Y, 0.f)),
		Location + Rotation.RotateVector(FVector(-Half.X, Half.Y, 0.f)), Location + Rotation.RotateVector(FVector(-Half.X, -Half.Y, 0.f)) };
	// Wasser
	if (const UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
	{
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		if (Water.IsValid() && const_cast<UMilSurfaceSubsystem*>(Surfaces)->GetSurfaceAt(Location) == Water)
		{
			return Fail(TEXT("im Wasser"));
		}
	}
	// Navmesh (Infanterie): Mitte und Ecken
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		bool bUnbuilt = false;
		for (const FVector& Point : Points)
		{
			FNavLocation Projected;
			if (!Navigation->ProjectPointToNavigation(Point, Projected, FVector(80.f, 80.f, 400.f)))
			{
				// K8-3 (Sichttest 2026-12-02): In grossen und erzeugten Welten entsteht das Navmesh nur um die
				// Rufer. Wo im Umkreis von 30 m gar keins liegt, ist es noch nicht gebaut - das sagt nichts ueber
				// das Gelaende. Unbegehbar ist die Stelle nur, wenn ringsum Navmesh liegt, hier aber keins.
				if (Navigation->ProjectPointToNavigation(Point, Projected, FVector(UnbuiltNavProbeCm, UnbuiltNavProbeCm, 2000.f)))
				{
					return Fail(TEXT("ausserhalb des begehbaren Gelaendes"));
				}
				bUnbuilt = true;
			}
		}
		if (bUnbuilt && !CanPlaceWithoutNavmesh(Points, OutReason))
		{
			return false;
		}
	}
	// Ueberlappung mit vorhandenen Bauwerken (Ecken bzw. Mitte im anderen Grundriss). Nur die Bauwerke in den
	// Zellen des eigenen Umrisses: Zwei gedrehte Rechtecke koennen sich nur beruehren, wenn sich ihre
	// Umrisse beruehren - und beide liegen dann in derselben Zelle.
	TArray<int32, TInlineAllocator<16>> Candidates;
	if (bCheckStructures)
	{
		TArray<FIntPoint> Cells;
		StructureGridCells(Location, Half, Cells);
		for (const FIntPoint& Cell : Cells)
		{
			if (const TArray<int32>* InCell = StructureGrid.Find(Cell))
			{
				for (const int32 Index : *InCell)
				{
					Candidates.AddUnique(Index);
				}
			}
		}
	}
	for (const int32 Candidate : Candidates)
	{
		const FMilStructureState& Other = Structures[Candidate];
		if (Other.bDestroyed || !Other.Definition || (bIgnoreTrenchWorks && IsTrenchWork(*Other.Definition)))
		{
			continue;
		}
		bool bOverlap = MilSim::Structure::Contains(Other.Location, Other.Yaw, Other.Definition->HalfExtent, Location, 10.f)
			|| MilSim::Structure::Contains(Location, Yaw, Half, Other.Location, 10.f);
		for (const FVector& Point : Points)
		{
			bOverlap |= MilSim::Structure::Contains(Other.Location, Other.Yaw, Other.Definition->HalfExtent, Point, -10.f);
		}
		const FRotator OtherRotation(0.f, Other.Yaw, 0.f);
		const FVector2D& OH = Other.Definition->HalfExtent;
		for (const FVector& Corner : { FVector(OH.X, OH.Y, 0.f), FVector(OH.X, -OH.Y, 0.f), FVector(-OH.X, OH.Y, 0.f), FVector(-OH.X, -OH.Y, 0.f) })
		{
			bOverlap |= MilSim::Structure::Contains(Location, Yaw, Half, Other.Location + OtherRotation.RotateVector(Corner), -10.f);
		}
		if (bOverlap)
		{
			return Fail(TEXT("ueberlappt ein Bauwerk"));
		}
	}
	return true;
}

bool UMilEngineeringSubsystem::CanPlaceWithoutNavmesh(TConstArrayView<FVector> Points, FString* OutReason) const
{
	// Rueckfall ohne Navmesh (K8-3): Wasser an jedem Punkt und Steigung aus dem Hoehenfeld
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	if (const UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>())
	{
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		for (const FVector& Point : Points)
		{
			if (Water.IsValid() && const_cast<UMilSurfaceSubsystem*>(Surfaces)->GetSurfaceAt(Point) == Water)
			{
				return Fail(TEXT("im Wasser"));
			}
		}
	}
	// Nur in Welten mit Hoehenfeld (dort entsteht das Navmesh um die Rufer) und nur auf der Karte; hand gebaute
	// Karten haben ueberall Navmesh - dort heisst "keins" wie bisher ausserhalb
	const UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	const UMilWorldDescription* Description = WorldSubsystem ? WorldSubsystem->GetDescription() : nullptr;
	if (!Description)
	{
		return Fail(TEXT("ausserhalb des begehbaren Gelaendes"));
	}
	const FVector2D Half = Description->HeightField.SizeCm() * 0.5;
	for (const FVector& Point : Points)
	{
		const FVector2D Local = FVector2D(Point) - Description->Center;
		if (FMath::Abs(Local.X) > Half.X || FMath::Abs(Local.Y) > Half.Y)
		{
			return Fail(TEXT("ausserhalb des begehbaren Gelaendes"));
		}
	}
	if (Points.Num() > 1)
	{
		const float Center = Description->HeightAt(Points[0]);
		for (int32 k = 1; k < Points.Num(); ++k)
		{
			const float Run = FVector::Dist2D(Points[k], Points[0]);
			if (Run > 1.f && FMath::Abs(Description->HeightAt(Points[k]) - Center) / Run > MaxPlaceSlopeWithoutNavmesh)
			{
				return Fail(TEXT("zu steil"));
			}
		}
	}
	return true;
}

float UMilEngineeringSubsystem::TakeSupply(const FVector& Location, const FGameplayTag& Faction, const FGameplayTag& Supply, float Amount)
{
	float Paid = 0.f;
	if (UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		FMilVehicleStore& VStore = Vehicles->GetStoreMutable();
		for (int32 v = 0; v < VStore.Num() && Paid < Amount; ++v)
		{
			if (VStore.GetIdentities()[v].Faction == Faction && !VStore.GetStates()[v].bDestroyed
				&& FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Location) <= FMath::Square(MaterialRange))
			{
				Paid += VStore.GetRuntimesMutable()[v].Cargo.Remove(Supply, Amount - Paid);
			}
		}
	}
	UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>();
	if (Logistics && Paid < Amount)
	{
		const int32 Depot = Logistics->FindDepotAt(Location, Faction);
		if (FMilDepotState* State = Logistics->GetDepotMutable(Depot); State
			&& FVector::DistSquared2D(State->Location, Location) <= FMath::Square(State->Radius + MaterialRange))
		{
			Paid += State->Stock.Remove(Supply, Amount - Paid);
		}
	}
	return Paid;
}

bool UMilEngineeringSubsystem::AntiPersonnelMinesAllowed(const UWorld* World)
{
	const AMilScenarioSettingsActor* Settings = AMilScenarioSettingsActor::Find(World);
	return Settings && Settings->bAntiPersonnelMines;
}

bool UMilEngineeringSubsystem::IsLayingMines(int32 Field) const
{
	return LayTasks.ContainsByPredicate([Field](const FLayTask& Task) { return Task.Field == Field; });
}

int32 UMilEngineeringSubsystem::StartLayMines(TConstArrayView<FMilUnitId> Units, const FVector& Location, float Yaw, const FGameplayTag& Faction,
	bool bAntiPersonnel, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Minen verlegen: %s"), Reason); return INDEX_NONE; };
	if (bAntiPersonnel && !AntiPersonnelMinesAllowed(GetWorld()))
	{
		return Fail(TEXT("Schuetzenminen im Szenario nicht erlaubt"));
	}
	FGameplayTagContainer Laying;
	Laying.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.MineLaying"), false));
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Workers;
	for (const FMilUnitId Unit : Units)
	{
		if (Store.CanAct(Unit) && UnitSubsystem->HasAnyAbility(Unit, Laying))
		{
			Workers.Add(Unit);
		}
	}
	if (Workers.IsEmpty())
	{
		return Fail(TEXT("keine Pioniere mit Faehigkeit Minen verlegen"));
	}
	FMilMinefieldState Field;
	Field.Location = Location;
	Field.HalfExtent = MineFieldHalfExtent();
	Field.Yaw = Yaw;
	Field.Faction = Faction;
	Field.bAntiPersonnel = bAntiPersonnel;
	Field.Mines = 0;
	Field.MinesTarget = bAntiPersonnel ? AntiPersonnelMinesPerField : AntiTankMinesPerField;
	Field.FullDensityPerMeter = bAntiPersonnel ? 0.15f : 0.1f;
	Field.DensityPerMeter = 0.f;
	if (bAntiPersonnel)
	{
		Field.Damage = 120.f;
		Field.Penetration = 3.f;
	}
	Field.RandomSeed = static_cast<int32>(GetTypeHash(Location)) ^ Minefields.Num();
	Field.KnownBy.Add(Faction);
	const int32 Index = RegisterMinefield(Field);
	FLayTask& Task = LayTasks.AddDefaulted_GetRef();
	Task.Field = Index;
	Task.Workers = Workers;
	Task.Faction = Faction;
	Task.Supply = FGameplayTag::RequestGameplayTag(bAntiPersonnel ? TEXT("MilSim.Supply.Mines.AntiPersonnel") : TEXT("MilSim.Supply.Mines.AntiTank"), false);
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = Workers;
		Move.TargetLocation = Location;
		Commands->SubmitRequest(Move);
	}
	UE_LOG(LogMilSim, Log, TEXT("%s verlegen bei %s: %d Pioniere"), bAntiPersonnel ? TEXT("Schuetzenminen") : TEXT("Panzerminen"),
		*Location.ToCompactString(), Workers.Num());
	return Index;
}

void UMilEngineeringSubsystem::UpdateLaying()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 t = LayTasks.Num() - 1; t >= 0; --t)
	{
		FLayTask& Task = LayTasks[t];
		if (!Minefields.IsValidIndex(Task.Field))
		{
			LayTasks.RemoveAt(t);
			continue;
		}
		FMilMinefieldState& Field = Minefields[Task.Field];
		int32 Working = 0;
		for (const FMilUnitId Unit : Task.Workers)
		{
			const int32 i = Store.IndexOf(Unit);
			Working += i != INDEX_NONE && MilSim::Health::CanAct(Store.GetHealth()[i]) && !CrewSubsystem->IsInVehicle(i)
				&& MilSim::Structure::Contains(Field.Location, Field.Yaw, Field.HalfExtent, Store.GetTransforms()[i].Location, WorkRange) ? 1 : 0;
		}
		if (Working == 0)
		{
			Task.IdleSeconds += UpdateSeconds;
			if (Task.IdleSeconds > 180.f)
			{
				UE_LOG(LogMilSim, Log, TEXT("Minenfeld %d: Verlegen aufgegeben (keine Pioniere), %d Minen"), Task.Field, Field.Mines);
				LayTasks.RemoveAt(t);
			}
			continue;
		}
		Task.IdleSeconds = 0.f;
		Task.Work += Working * UpdateSeconds;
		bool bOutOfSupply = false;
		while (Task.Work >= LaySecondsPerMine && Field.Mines < Field.MinesTarget)
		{
			if (TakeSupply(Field.Location, Task.Faction, Task.Supply, 1.f) < 1.f)
			{
				bOutOfSupply = true;
				break;
			}
			Task.Work -= LaySecondsPerMine;
			++Field.Mines;
			Field.DensityPerMeter = Field.FullDensityPerMeter * Field.Mines / FMath::Max(1, Field.MinesTarget);
		}
		if (bOutOfSupply || Field.Mines >= Field.MinesTarget)
		{
			UE_LOG(LogMilSim, Log, TEXT("Minenfeld %d %s: %d von %d Minen"), Task.Field, bOutOfSupply ? TEXT("ohne Nachschub beendet") : TEXT("fertig"),
				Field.Mines, Field.MinesTarget);
			LayTasks.RemoveAt(t);
		}
	}
}

void UMilEngineeringSubsystem::UpdateAntiPersonnelMines()
{
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	if (!Simulation || !Combat || Simulation->GetSpatialGrid().Num() != Store.Num())
	{
		return;
	}
	TArray<int32> Near;
	for (int32 f = 0; f < Minefields.Num(); ++f)
	{
		FMilMinefieldState& Field = Minefields[f];
		if (!Field.bAntiPersonnel || Field.Mines <= 0)
		{
			continue;
		}
		Simulation->GetSpatialGrid().QueryRadius(Field.Location, static_cast<float>(Field.HalfExtent.Size()), Near);
		Near.Sort();
		for (const int32 i : Near)
		{
			const FVector Location = Store.GetTransforms()[i].Location;
			const float Moved = static_cast<float>(Store.GetMovements()[i].Velocity.Size2D()) * UpdateSeconds;
			if (Moved < 10.f || !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i)
				|| !MilSim::Structure::Contains(Field.Location, Field.Yaw, Field.HalfExtent, Location) || IsInClearedLane(f, Location))
			{
				continue;
			}
			// Leger beim Verlegen loesen nicht aus
			const FMilUnitId Unit = Store.GetIdentities()[i].Id;
			if (LayTasks.ContainsByPredicate([f, Unit](const FLayTask& Task) { return Task.Field == f && Task.Workers.Contains(Unit); }))
			{
				continue;
			}
			FRandomStream Random(Field.RandomSeed);
			const bool bTrigger = Random.FRand() < MilSim::Structure::MineTriggerChance(Field.DensityPerMeter, Moved);
			Field.RandomSeed = Random.GetCurrentSeed();
			if (!bTrigger)
			{
				continue;
			}
			--Field.Mines;
			Field.KnownBy.Add(Store.GetIdentities()[i].Faction);
			UE_LOG(LogMilSim, Log, TEXT("Schuetzenmine im Feld %d trifft %s"), f, *Unit.ToString());
			Combat->DetonateAt(Location, Field.Damage, 150.f, 500.f, Field.Faction);
			break; // je Feld und Pruefung hoechstens eine Ausloesung
		}
	}
}

bool UMilEngineeringSubsystem::HasSupplyNear(const FVector& Location, const FGameplayTag& Faction, const FGameplayTag& Supply) const
{
	if (const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		const FMilVehicleStore& VStore = Vehicles->GetStore();
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			if (VStore.GetIdentities()[v].Faction == Faction && !VStore.GetStates()[v].bDestroyed && VStore.GetRuntimes()[v].Cargo.Get(Supply) >= 1.f
				&& FVector::DistSquared2D(VStore.GetTransforms()[v].Location, Location) <= FMath::Square(MaterialRange))
			{
				return true;
			}
		}
	}
	if (UMilLogisticsSubsystem* Logistics = GetWorld()->GetSubsystem<UMilLogisticsSubsystem>())
	{
		const int32 Depot = Logistics->FindDepotAt(Location, Faction);
		if (const FMilDepotState* State = Logistics->GetDepotMutable(Depot); State && State->Stock.Get(Supply) >= 1.f
			&& FVector::DistSquared2D(State->Location, Location) <= FMath::Square(State->Radius + MaterialRange))
		{
			return true;
		}
	}
	return false;
}

bool UMilEngineeringSubsystem::IsPlacingIED(int32 IED) const
{
	return PlaceTasks.ContainsByPredicate([IED](const FPlaceTask& Task) { return Task.IED == IED; });
}

bool UMilEngineeringSubsystem::HasRemoteIEDs(const FGameplayTag& Faction) const
{
	return IEDs.ContainsByPredicate([&](const FMilIEDState& D) { return D.bActive && D.Trigger == EMilIEDTrigger::Remote && D.Faction == Faction; });
}

int32 UMilEngineeringSubsystem::StartPlaceIED(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, EMilIEDTrigger Trigger,
	FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Sprengfalle legen: %s"), Reason); return INDEX_NONE; };
	FGameplayTagContainer Demolition;
	Demolition.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Demolition"), false));
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FGameplayTag Explosives = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Explosives"), false);
	// Leger: naechster Soldat mit Demolition, der eine Sprengladung traegt oder Sprengmittel in der Naehe hat
	FMilUnitId Worker;
	double Best = TNumericLimits<double>::Max();
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitSecondary* Secondary = Store.FindSecondary(Unit);
		const bool bCharge = Secondary && Secondary->Weapon && Secondary->Weapon->Secondary.Effect == EMilSecondaryEffect::Demolition && Secondary->Ammo > 0;
		if (!Store.CanAct(Unit) || !UnitSubsystem->HasAnyAbility(Unit, Demolition) || (!bCharge && !HasSupplyNear(Location, Faction, Explosives)))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Store.FindTransform(Unit)->Location, Location);
		if (Distance < Best)
		{
			Best = Distance;
			Worker = Unit;
		}
	}
	if (!Worker.IsValid())
	{
		return Fail(TEXT("kein Soldat mit Sprengausbildung und Sprengmittel"));
	}
	FMilIEDState Device;
	Device.Location = Location;
	Device.Faction = Faction;
	Device.Trigger = Trigger;
	Device.bActive = false; // erst nach dem Legen scharf
	Device.Placer = Worker;
	const int32 Index = RegisterIED(Device);
	FPlaceTask& Task = PlaceTasks.AddDefaulted_GetRef();
	Task.IED = Index;
	Task.Worker = Worker;
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = { Worker };
		Move.TargetLocation = Location;
		Commands->SubmitRequest(Move);
	}
	UE_LOG(LogMilSim, Log, TEXT("Sprengfalle %d: %s legt sie bei %s"), Index, *Worker.ToString(), *Location.ToCompactString());
	return Index;
}

void UMilEngineeringSubsystem::UpdatePlacing()
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FGameplayTag Explosives = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Supply.Explosives"), false);
	for (int32 t = PlaceTasks.Num() - 1; t >= 0; --t)
	{
		FPlaceTask& Task = PlaceTasks[t];
		if (!IEDs.IsValidIndex(Task.IED) || !Store.CanAct(Task.Worker))
		{
			PlaceTasks.RemoveAt(t);
			continue;
		}
		FMilIEDState& Device = IEDs[Task.IED];
		const FMilUnitTransform* T = Store.FindTransform(Task.Worker);
		if (!T || FVector::DistSquared2D(T->Location, Device.Location) > FMath::Square(DefuseRange))
		{
			Task.IdleSeconds += UpdateSeconds;
			if (Task.IdleSeconds > 120.f)
			{
				UE_LOG(LogMilSim, Log, TEXT("Sprengfalle %d: Legen aufgegeben"), Task.IED);
				PlaceTasks.RemoveAt(t);
			}
			continue;
		}
		if (!Task.bExplosivesTaken)
		{
			// Sprengmittel: eigene Sprengladung, sonst aus Laderaum/Depot
			FMilUnitSecondary* Secondary = Store.FindSecondaryMutable(Task.Worker);
			if (Secondary && Secondary->Weapon && Secondary->Weapon->Secondary.Effect == EMilSecondaryEffect::Demolition && Secondary->Ammo > 0)
			{
				--Secondary->Ammo;
				Task.bExplosivesTaken = true;
			}
			else
			{
				Task.bExplosivesTaken = TakeSupply(Device.Location, Device.Faction, Explosives, PlaceIEDExplosives) >= PlaceIEDExplosives - 0.01f;
			}
			if (!Task.bExplosivesTaken)
			{
				UE_LOG(LogMilSim, Log, TEXT("Sprengfalle %d: keine Sprengmittel"), Task.IED);
				PlaceTasks.RemoveAt(t);
				continue;
			}
		}
		Task.Progress += UpdateSeconds;
		if (Task.Progress >= PlaceIEDSeconds)
		{
			Device.bActive = true;
			UE_LOG(LogMilSim, Log, TEXT("Sprengfalle %d gelegt (%s)"), Task.IED,
				Device.Trigger == EMilIEDTrigger::Remote ? TEXT("Fernzuendung") : Device.Trigger == EMilIEDTrigger::Vehicle ? TEXT("Druckplatte") : TEXT("Annaeherung"));
			PlaceTasks.RemoveAt(t);
		}
	}
}

int32 UMilEngineeringSubsystem::DetonateRemote(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Zuenden: %s"), Reason); return INDEX_NONE; };
	int32 Best = INDEX_NONE;
	double BestDistance = FMath::Square(1500.0);
	for (int32 k = 0; k < IEDs.Num(); ++k)
	{
		const double Distance = FVector::DistSquared2D(IEDs[k].Location, Target);
		if (IEDs[k].bActive && IEDs[k].Trigger == EMilIEDTrigger::Remote && IEDs[k].Faction == Faction && Distance < BestDistance)
		{
			Best = k;
			BestDistance = Distance;
		}
	}
	if (Best == INDEX_NONE)
	{
		return Fail(TEXT("keine eigene ferngezuendete Sprengfalle am Ziel"));
	}
	// Ausloesen: Funker in der Auswahl oder Sicht auf die Sprengfalle (Welt und Rauch)
	FGameplayTagContainer Radio;
	Radio.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Radio"), false));
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const UMilSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UMilSmokeSubsystem>();
	const FVector Point = IEDs[Best].Location + FVector(0.f, 0.f, 30.f);
	bool bCanTrigger = false;
	for (const FMilUnitId Unit : Units)
	{
		const FMilUnitTransform* T = Store.FindTransform(Unit);
		if (!T || !Store.CanAct(Unit))
		{
			continue;
		}
		if (UnitSubsystem->HasAnyAbility(Unit, Radio))
		{
			bCanTrigger = true;
			break;
		}
		const FVector Eye = T->Location + FVector(0.f, 0.f, 150.f);
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MilIEDSight), false);
		if (FVector::Dist(Eye, Point) <= RemoteSightRange && !(Smoke && Smoke->BlocksSight(Eye, Point))
			&& !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_WorldStatic, Params))
		{
			bCanTrigger = true;
			break;
		}
	}
	if (!bCanTrigger)
	{
		return Fail(TEXT("keine Sicht auf die Sprengfalle und kein Funker"));
	}
	DetonateIED(Best);
	return Best;
}

int32 UMilEngineeringSubsystem::FindBuildingAt(const FVector& Location, float Margin) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		const FMilStructureState& Structure = Structures[s];
		if (Structure.bDestroyed || !Structure.Definition || Structure.Definition->Floors <= 0
			|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, Margin))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Structure.Location, Location);
		if (Distance < BestDistance)
		{
			Best = s;
			BestDistance = Distance;
		}
	}
	return Best;
}

bool UMilEngineeringSubsystem::IsOccupiable(const UMilStructureDefinition& Definition)
{
	if (Definition.Floors > 0)
	{
		return true;
	}
	if (Definition.DigDepth <= 0.f)
	{
		return false;
	}
	for (const FMilStructureSlot& Slot : Definition.GetSlots())
	{
		if (Slot.Kind == EMilSlotKind::Window || Slot.Kind == EMilSlotKind::Interior)
		{
			return true;
		}
	}
	return false;
}

int32 UMilEngineeringSubsystem::FindOccupiableAt(const FVector& Location, float Margin) const
{
	const int32 Building = FindBuildingAt(Location, Margin);
	if (Building != INDEX_NONE)
	{
		return Building;
	}
	int32 Best = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	TArray<FIntPoint> Cells;
	StructureGridCells(Location, FVector2D(Margin + 500.f), Cells);
	for (const FIntPoint& Cell : Cells)
	{
		const TArray<int32>* InCell = StructureGrid.Find(Cell);
		if (!InCell)
		{
			continue;
		}
		for (const int32 s : *InCell)
		{
			const FMilStructureState& Structure = Structures[s];
			if (Structure.bDestroyed || !Structure.Definition || Structure.BuildProgress < 1.f || !IsOccupiable(*Structure.Definition)
				|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, Margin))
			{
				continue;
			}
			const double Distance = FVector::DistSquared2D(Structure.Location, Location);
			if (Distance < BestDistance)
			{
				Best = s;
				BestDistance = Distance;
			}
		}
	}
	// GK-M1: Graben als Bauwerk - wenn kein eingegrabenes Bauwerk am Ort ist. Liegt der Ort im Graben und nicht im
	// Grundriss des Bauwerks (das nur ueber den Spielraum gefunden wurde), gilt der Graben.
	const int32 Trench = FindTrenchPieceAt(Location, FMath::Min(Margin, 150.f));
	if (Best != INDEX_NONE && Trench != INDEX_NONE && InTrenchPiece(Structures[Trench], Location, 30.f)
		&& !MilSim::Structure::Contains(Structures[Best].Location, Structures[Best].Yaw, Structures[Best].Definition->HalfExtent, Location, 0.f))
	{
		return Trench;
	}
	return Best != INDEX_NONE ? Best : Trench;
}

int32 UMilEngineeringSubsystem::CountOccupants(int32 Structure, bool bInsideOnly) const
{
	int32 Count = 0;
	for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
	{
		Count += Pair.Value.Structure == Structure && (Pair.Value.bInside || !bInsideOnly) ? 1 : 0;
	}
	return Count;
}

FVector UMilEngineeringSubsystem::NearestEntrance(const FMilStructureState& Structure, const FVector& From) const
{
	const UMilStructureDefinition& Definition = *Structure.Definition;
	FVector Best = Structure.Location + FRotator(0.f, Structure.Yaw, 0.f).RotateVector(FVector(-Definition.HalfExtent.X - 150.f, 0.f, 0.f));
	if (Definition.Floors <= 0 && Definition.DigDepth > 0.f)
	{
		// FW-M5: eingegrabenes Bauwerk - hinter dem Eingang (dort endet Eingangs- bzw. Verbindungsgraben)
		const FVector2D Entrance = Definition.GetEntrance();
		Best = Structure.Location + FRotator(0.f, Structure.Yaw, 0.f).RotateVector(FVector(Entrance.X - 150.f, Entrance.Y, 0.f));
	}
	double BestDistance = TNumericLimits<double>::Max();
	for (const FMilStructureSlot& Slot : Definition.GetSlots())
	{
		if (Slot.Kind != EMilSlotKind::Door)
		{
			continue;
		}
		const FVector Door = MilSim::Structure::SlotLocation(Structure.Location, Structure.Yaw, Slot);
		const double Distance = FVector::DistSquared2D(Door, From);
		if (Distance < BestDistance)
		{
			Best = Door;
			BestDistance = Distance;
		}
	}
	for (const FVector& Breach : Structure.Breaches)
	{
		const double Distance = FVector::DistSquared2D(Breach, From);
		if (Distance < BestDistance)
		{
			Best = Breach;
			BestDistance = Distance;
		}
	}
	return Best;
}

int32 UMilEngineeringSubsystem::StartOccupy(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Gebaeude besetzen: %s"), Reason); return 0; };
	const int32 s = FindOccupiableAt(Location);	// FW-M5: auch Bunker, Kampfstand, Unterstand
	if (s == INDEX_NONE)
	{
		return Fail(TEXT("kein Gebaeude am Ziel"));
	}
	if (IsTrenchLinePiece(s))
	{
		return StartOccupyTrench(Units, s, Location, Faction, OutReason);	// GK-M1
	}
	const FMilStructureState& Structure = Structures[s];
	const UMilStructureDefinition& Definition = *Structure.Definition;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Soldiers;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.CanAct(Unit) && !CrewSubsystem->IsInVehicle(i))
		{
			Soldiers.Add(Unit);
		}
	}
	if (Soldiers.IsEmpty())
	{
		return Fail(TEXT("keine Soldaten zu Fuss"));
	}
	LeaveBuildings(Soldiers); // aus einem anderen Gebaeude heraus
	// Feindrichtung: vom Schwerpunkt der Soldaten durch das Gebaeude
	FVector Centroid = Structure.Location;
	Store.ComputeCentroid(Soldiers, Centroid);
	FVector EnemyDirection = (Structure.Location - Centroid).GetSafeNormal2D();
	if (EnemyDirection.IsNearlyZero())
	{
		EnemyDirection = FRotator(0.f, Structure.Yaw, 0.f).Vector();
	}
	// Freie Plaetze bewerten
	TSet<int32> Taken;
	for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
	{
		if (Pair.Value.Structure == s) { Taken.Add(Pair.Value.Slot); }
	}
	TArray<TPair<float, int32>> Front, Interior, Back;
	const TConstArrayView<FMilStructureSlot> UsableSlots = Definition.GetSlots();
	for (int32 k = 0; k < UsableSlots.Num(); ++k)
	{
		const FMilStructureSlot& Slot = UsableSlots[k];
		if (Taken.Contains(k) || !IsSlotUsable(Structure, k))
		{
			continue;
		}
		if (Slot.Kind == EMilSlotKind::Interior)
		{
			Interior.Add({ static_cast<float>(-Slot.Floor), k }); // unten zuerst
			continue;
		}
		const float Facing = static_cast<float>(FVector::DotProduct(FRotator(0.f, Structure.Yaw + Slot.Yaw, 0.f).Vector(), EnemyDirection))
			+ (Slot.Kind == EMilSlotKind::Roof ? 0.2f : 0.f) + Slot.Floor * 0.05f;
		(Facing > -0.2f ? Front : Back).Add({ Facing, k });
	}
	auto ByScore = [](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key > B.Key : A.Value < B.Value; };
	Front.Sort(ByScore);
	Interior.Sort(ByScore);
	Back.Sort(ByScore);
	TArray<int32> Order;
	for (const TPair<float, int32>& P : Front) { Order.Add(P.Value); }
	for (const TPair<float, int32>& P : Interior) { Order.Add(P.Value); }
	for (const TPair<float, int32>& P : Back) { Order.Add(P.Value); }
	// MG-Schuetzen und Panzerabwehr zuerst an die besten Fenster
	static const FGameplayTag MachineGunner = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.MachineGunner"), false);
	static const FGameplayTag AntiTank = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.AntiTank"), false);
	Soldiers.StableSort([&](FMilUnitId A, FMilUnitId B)
	{
		const FGameplayTag& RA = Store.GetIdentities()[Store.IndexOf(A)].Role;
		const FGameplayTag& RB = Store.GetIdentities()[Store.IndexOf(B)].Role;
		return (RA == MachineGunner || RA == AntiTank) && !(RB == MachineGunner || RB == AntiTank);
	});
	int32 Assigned = 0;
	TArray<FMilUnitId> Movers;
	FMilCommandId ApproachId;
	for (int32 n = 0; n < Soldiers.Num() && n < Order.Num(); ++n)
	{
		FOccupant& Occupant = Occupants.Add(Soldiers[n]);
		Occupant.Structure = s;
		Occupant.Slot = Order[n];
		Movers.Add(Soldiers[n]);
		++Assigned;
	}
	if (Movers.IsEmpty())
	{
		return Fail(TEXT("keine freien Plaetze"));
	}
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = Movers;
		Move.TargetLocation = NearestEntrance(Structure, Centroid);
		ApproachId = Commands->SubmitRequest(Move).CommandId;
	}
	for (const FMilUnitId Unit : Movers)
	{
		Occupants[Unit].Approach = ApproachId;
	}
	UE_LOG(LogMilSim, Log, TEXT("Gebaeude %s (%d): %d Soldaten besetzen (%d Plaetze frei gewesen)"), *Definition.DisplayName.ToString(), s, Assigned, Order.Num());
	return Assigned;
}

void UMilEngineeringSubsystem::PlaceOccupant(int32 UnitIndex, const FMilStructureState& Structure, const FMilStructureSlot& Slot)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilUnitTransform& Transform = Store.GetTransformsMutable()[UnitIndex];
	Transform.Location = MilSim::Structure::SlotLocation(Structure.Location, Structure.Yaw, Slot, Structure.Definition->FloorHeight);
	Transform.Yaw = Structure.Yaw + Slot.Yaw;
	Store.GetPathsMutable()[UnitIndex].Reset();
	Store.GetMovementsMutable()[UnitIndex].Velocity = FVector::ZeroVector;
	Store.GetMovementsMutable()[UnitIndex].DesiredSpeed = 0.f;
}

bool UMilEngineeringSubsystem::BuildIndoorRoute(const FMilStructureState& Structure, const FVector& From, const FMilStructureSlot& Slot, TArray<FVector>& OutRoute) const
{
	OutRoute.Reset();
	const UMilStructureDefinition& Definition = *Structure.Definition;
	if (Definition.Floors <= 0 || Structure.GetStandingFloors() < Definition.Floors)
	{
		return false; // Feldbefestigung bzw. teilweise eingestuerzt: direkt an den Platz
	}
	const FMilBuildingLayout& Layout = Definition.GetLayout();
	if (Layout.Rooms.IsEmpty())
	{
		return false;
	}
	const FTransform Frame(FRotator(0.f, Structure.Yaw, 0.f), Structure.Location);
	auto ToWorld = [&](const FVector2D& P, float Floor) { return Frame.TransformPosition(FVector(P.X, P.Y, Floor * Definition.FloorHeight)); };
	const FVector2D Half = Definition.HalfExtent - FVector2D(1.f);
	auto Clamp = [&](const FVector2D& P) { return FVector2D(FMath::Clamp(P.X, -Half.X, Half.X), FMath::Clamp(P.Y, -Half.Y, Half.Y)); };
	// Eingangsraum: naechste Tuer nach aussen (Durchbruch bzw. ohne Tuer: Raum am Eintrittsort)
	const FVector Local3 = Frame.InverseTransformPosition(From);
	const FVector2D Local(Local3.X, Local3.Y);
	// Der Weg beginnt **immer** an der naechsten Aussentuer, nicht dort, wo der Soldat gerade steht. Vorher
	// galt das nur innerhalb von 6 m; wer anderswo anstand - und das Eintreten laesst 25 m Spielraum -, lief
	// von dort schnurstracks zum ersten Raum, also durch die Wand (Spieltest-Befund S4-3, 2026-11-03).
	int32 Entry = INDEX_NONE;
	FVector2D EntryPoint = Clamp(Local);
	double Best = TNumericLimits<double>::Max();
	for (const FMilBuildingDoor& Door : Layout.Doors)
	{
		const double D = FVector2D::DistSquared(Door.Position, Local);
		if (Door.RoomB == INDEX_NONE && D < Best)
		{
			Best = D;
			Entry = Door.RoomA;
			EntryPoint = Door.Position;
		}
	}
	if (Entry == INDEX_NONE)
	{
		Entry = Layout.RoomAt(0, EntryPoint);
	}
	// Zielraum: Raum des Platzes; Dach = Treppenhaus im obersten Geschoss
	int32 Goal = INDEX_NONE;
	if (Slot.Floor >= Layout.Floors)
	{
		const FMilBuildingStair* Roof = Layout.Stairs.FindByPredicate([](const FMilBuildingStair& S) { return S.UpperRoom == INDEX_NONE; });
		Goal = Roof ? Roof->LowerRoom : Layout.RoomAt(Layout.Floors - 1, Clamp(Slot.Offset));
	}
	else
	{
		Goal = Layout.RoomAt(Slot.Floor, Clamp(Slot.Offset));
	}
	TArray<int32> Rooms;
	if (Entry == INDEX_NONE || Goal == INDEX_NONE || !MilSim::Building::FindRoomPath(Layout, Entry, Goal, Rooms))
	{
		return false;
	}
	OutRoute.Add(ToWorld(EntryPoint, 0.f));
	OutRoute.Add(ToWorld(Layout.Rooms[Rooms[0]].Center(), Layout.Rooms[Rooms[0]].Floor));
	for (int32 k = 1; k < Rooms.Num(); ++k)
	{
		const FMilBuildingRoom& Prev = Layout.Rooms[Rooms[k - 1]];
		const FMilBuildingRoom& Room = Layout.Rooms[Rooms[k]];
		if (Prev.Floor == Room.Floor)
		{
			// durch die Tuer
			const FMilBuildingDoor* Door = Layout.Doors.FindByPredicate([&](const FMilBuildingDoor& D)
				{ return (D.RoomA == Rooms[k - 1] && D.RoomB == Rooms[k]) || (D.RoomB == Rooms[k - 1] && D.RoomA == Rooms[k]); });
			if (Door)
			{
				OutRoute.Add(ToWorld(Door->Position, Room.Floor));
			}
		}
		// Treppe: von Treppenhaus zu Treppenhaus als Rampe (Mittelpunkt zu Mittelpunkt)
		OutRoute.Add(ToWorld(Room.Center(), Room.Floor));
	}
	if (Slot.Floor >= Layout.Floors)
	{
		OutRoute.Add(ToWorld(Layout.Rooms[Goal].Center(), static_cast<float>(Layout.Floors))); // Treppe aufs Dach
	}
	OutRoute.Add(MilSim::Structure::SlotLocation(Structure.Location, Structure.Yaw, Slot, Definition.FloorHeight));
	return true;
}

void UMilEngineeringSubsystem::UpdateIndoorWalkers(float StepSeconds)
{
	if (IndoorWalkers.IsEmpty())
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (int32 k = IndoorWalkers.Num() - 1; k >= 0; --k)
	{
		FOccupant* Occupant = Occupants.Find(IndoorWalkers[k]);
		const int32 i = Store.IndexOf(IndoorWalkers[k]);
		if (!Occupant || i == INDEX_NONE || Occupant->Route.IsEmpty() || !Structures.IsValidIndex(Occupant->Structure) || Structures[Occupant->Structure].bDestroyed
			|| !MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			if (Occupant)
			{
				Occupant->Route.Reset();
			}
			IndoorWalkers.RemoveAtSwap(k, EAllowShrinking::No);
			continue;
		}
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
		float Budget = IndoorWalkSpeed * StepSeconds;
		while (Budget > 0.f && Occupant->Route.IsValidIndex(Occupant->RouteIndex))
		{
			const FVector Delta = Occupant->Route[Occupant->RouteIndex] - Transform.Location;
			const float Distance = static_cast<float>(Delta.Size());
			if (Distance <= Budget)
			{
				Transform.Location = Occupant->Route[Occupant->RouteIndex++];
				Budget -= Distance;
			}
			else
			{
				Transform.Location += Delta / Distance * Budget;
				Transform.Yaw = Delta.Rotation().Yaw;
				Budget = 0.f;
			}
		}
		Store.GetPathsMutable()[i].Reset();
		Store.GetMovementsMutable()[i].Velocity = FVector::ZeroVector;
		Store.GetMovementsMutable()[i].DesiredSpeed = 0.f;
		if (!Occupant->Route.IsValidIndex(Occupant->RouteIndex))
		{
			Occupant->Route.Reset();
			const FMilStructureState& Structure = Structures[Occupant->Structure];
			PlaceOccupant(i, Structure, Structure.Definition->GetSlots()[Occupant->Slot]);
			IndoorWalkers.RemoveAtSwap(k, EAllowShrinking::No);
		}
	}
}

bool UMilEngineeringSubsystem::GetIndoorRoute(FMilUnitId Unit, TArray<FVector>& OutRoute) const
{
	const FOccupant* Occupant = Occupants.Find(Unit);
	OutRoute = Occupant ? Occupant->Route : TArray<FVector>();
	return !OutRoute.IsEmpty();
}

void UMilEngineeringSubsystem::LeaveBuildings(TConstArrayView<FMilUnitId> Units, FMilCommandId Except)
{
	if (Occupants.IsEmpty() && TrenchPosts.IsEmpty())
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId> Released;
	// GK-M1: Grabenplaetze freigeben (der eigene Anmarsch zum Platz nicht)
	for (const FMilUnitId Unit : Units)
	{
		if (const FTrenchPost* Post = TrenchPosts.Find(Unit); Post && !(Except.IsValid() && Post->Approach == Except))
		{
			if (Post->bArrived)
			{
				Released.Add(Unit);
			}
			TrenchPosts.Remove(Unit);
		}
	}
	for (const FMilUnitId Unit : Units)
	{
		const FOccupant* Occupant = Occupants.Find(Unit);
		if (!Occupant || (Except.IsValid() && Occupant->Approach == Except)) // eigener Anmarsch holt niemanden heraus
		{
			continue;
		}
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Occupant->bInside && Structures.IsValidIndex(Occupant->Structure))
		{
			// am naechsten Eingang auf den Boden
			const FMilStructureState& Structure = Structures[Occupant->Structure];
			const FVector From = Store.GetTransforms()[i].Location;
			FVector Door = Structure.Definition ? NearestEntrance(Structure, From) : From;
			Door.Z = Structure.Location.Z;
			Store.GetTransformsMutable()[i].Location = Door;
			Store.GetPathsMutable()[i].Reset();
		}
		Occupants.Remove(Unit);
		Released.Add(Unit);
	}
	if (!Released.IsEmpty())
	{
		if (UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>())
		{
			Formations->SetDetached(Released, false);
		}
		Store.CapturePreviousTransforms();
	}
}

void UMilEngineeringSubsystem::UpdateBuildingOccupants()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<uint8> Hidden;
	BuildingMask.Init(0, Store.Num());
	FireArcs.Init(FMilFireArc(), Store.Num());
	Hidden.Init(0, Store.Num());
	UpdateTrenchPosts(FireArcs);	// GK-M1
	if (Occupants.IsEmpty() && Travelers.IsEmpty())
	{
		CrewSubsystem->SetBuildingHidden(MoveTemp(Hidden));
		return;
	}
	TArray<FMilUnitId> Lost, Entered;
	// FW-M6: im Tunnel - verdeckt wie innen im Gebaeude
	for (const TPair<FMilUnitId, FTunnelTraveler>& Pair : Travelers)
	{
		const int32 i = Store.IndexOf(Pair.Key);
		if (i != INDEX_NONE && Pair.Value.bInside)
		{
			BuildingMask[i] = 2;
			Hidden[i] = 1;
		}
	}
	for (TPair<FMilUnitId, FOccupant>& Pair : Occupants)
	{
		FOccupant& Occupant = Pair.Value;
		const int32 i = Store.IndexOf(Pair.Key);
		if (i == INDEX_NONE || !Structures.IsValidIndex(Occupant.Structure) || Structures[Occupant.Structure].bDestroyed
			|| !MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			Lost.Add(Pair.Key);
			continue;
		}
		const FMilStructureState& Structure = Structures[Occupant.Structure];
		const FMilStructureSlot& Slot = Structure.Definition->GetSlots()[Occupant.Slot];
		if (!Occupant.bInside)
		{
			// Eintreten am Eingang (bzw. dicht am Gebaeude); wer nach 3 min nicht ankommt, gibt auf
			const FVector Location = Store.GetTransforms()[i].Location;
			// angehalten (nicht gleich nach dem Befehl) bzw. nach 10 s Anmarsch (Formationsplatz im Gebaeude) genuegt die Naehe
			const bool bStopped = (Occupant.WaitSeconds >= 2.f && !Store.GetPaths()[i].HasRemainingWaypoints()
				&& Store.GetMovements()[i].Velocity.SizeSquared2D() < FMath::Square(30.f)) || Occupant.WaitSeconds > 10.f;
			// Der Spielraum fuer Stehengebliebene (25 m) bleibt: Ohne ihn kommt ein Teil der Gruppe gar nicht
			// hinein (gemessen 2 von 4, 8 von 9) - das war Befund S3-6. Dass sie dabei durch die Wand liefen,
			// lag nicht am Eintreten, sondern am Weg danach: Der beginnt jetzt immer an der naechsten Aussentuer
			// (BuildIndoorRoute), der Soldat geht also erst zur Tuer und dann hinein (S4-3).
			const FVector Entrance = NearestEntrance(Structure, Location);
			const bool bAtDoor = FVector::DistSquared2D(Entrance, Location) <= FMath::Square(EnterRange)
				|| MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location, bStopped ? 2500.f : 300.f);
			Occupant.WaitSeconds += UpdateSeconds;
			if (bAtDoor && Occupant.EnterTimer < 0.f)
			{
				// S-M3: Zugang waehlen und Dauer setzen - Tuer und Durchbruch schnell, Fenster langsam.
				// Waehrend des Einstiegs bleibt BuildingMask 0, der Soldat hat also keinen Schutz des Gebaeudes.
				const bool bThroughDoor = FVector::DistSquared2D(Entrance, Location) <= FMath::Square(EnterRange);
				Occupant.EnterTimer = 0.f;
				Occupant.EnterSeconds = bThroughDoor ? EnterSecondsDoor : EnterSecondsWindow;
			}
			if (Occupant.EnterTimer >= 0.f)
			{
				Occupant.EnterTimer += UpdateSeconds;
			}
			if (bAtDoor && Occupant.EnterTimer >= Occupant.EnterSeconds)
			{
				Occupant.bInside = true;
				Occupant.EnterTimer = -1.f;
				Entered.Add(Pair.Key);
				// H2-M4: ueber Tueren und Treppen zum Platz laufen (ohne Grundriss wie bisher direkt an den Platz)
				Occupant.Route.Reset();
				Occupant.RouteIndex = 0;
				if (BuildIndoorRoute(Structure, Location, Slot, Occupant.Route))
				{
					IndoorWalkers.AddUnique(Pair.Key);
					UnitSubsystem->GetStoreMutable().GetPathsMutable()[i].Reset();
					UnitSubsystem->GetStoreMutable().GetMovementsMutable()[i].Velocity = FVector::ZeroVector;
					UnitSubsystem->GetStoreMutable().GetMovementsMutable()[i].DesiredSpeed = 0.f;
				}
				else
				{
					PlaceOccupant(i, Structure, Slot);
				}
			}
			else if (Occupant.WaitSeconds > 180.f)
			{
				Lost.Add(Pair.Key);
			}
			continue;
		}
		BuildingMask[i] = Slot.Kind == EMilSlotKind::Interior ? 2 : 1;
		Hidden[i] = Slot.Kind == EMilSlotKind::Interior ? 1 : 0;
		// Schussfeld des Platzes (S-M2): Fenster und Tuer decken nur ihren Sektor nach aussen
		FireArcs[i] = { Structure.Yaw + Slot.Yaw, Slot.EffectiveFireArc() };
		// Platz halten (Bewegung und Formation sind fuer Besetzer aus); unterwegs zum Platz laeuft UpdateIndoorWalkers
		if (Occupant.Route.IsEmpty() && !Store.GetTransforms()[i].Location.Equals(MilSim::Structure::SlotLocation(Structure.Location, Structure.Yaw, Slot, Structure.Definition->FloorHeight), 5.f))
		{
			PlaceOccupant(i, Structure, Slot);
		}
	}
	if (!Entered.IsEmpty())
	{
		if (UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>())
		{
			Formations->SetDetached(Entered, true);
		}
		for (const FMilUnitId Unit : Entered)
		{
			const int32 i = Store.IndexOf(Unit);
			BuildingMask[i] = Structures[Occupants[Unit].Structure].Definition->GetSlots()[Occupants[Unit].Slot].Kind == EMilSlotKind::Interior ? 2 : 1;
			Hidden[i] = BuildingMask[i] == 2 ? 1 : 0;
		}
	}
	for (const FMilUnitId Unit : Lost)
	{
		Occupants.Remove(Unit);
	}
	CrewSubsystem->SetBuildingHidden(MoveTemp(Hidden));
}

bool UMilEngineeringSubsystem::IsInFireArc(int32 UnitIndex, const FVector& From, const FVector& Target) const
{
	if (!FireArcs.IsValidIndex(UnitIndex) || FireArcs[UnitIndex].HalfAngle <= 0.f)
	{
		return true;	// kein Sektor: wie bisher frei
	}
	const FVector2D Delta(Target.X - From.X, Target.Y - From.Y);
	if (Delta.IsNearlyZero())
	{
		return true;
	}
	const float ToTarget = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
	return FMath::Abs(FMath::FindDeltaAngleDegrees(FireArcs[UnitIndex].Yaw, ToTarget)) <= FireArcs[UnitIndex].HalfAngle;
}

int32 UMilEngineeringSubsystem::ClearNavalMinesAt(const FVector& Location, float Range, float Amount, const FGameplayTag& Faction)
{
	// B-M10: Das Minenjagdboot raeumt die Sperre, in der es steht. Geraeumt wird langsam; Bruchteile sammeln sich,
	// bis eine ganze Mine zusammenkommt. Die geraeumte Sperre ist der eigenen Seite danach bekannt.
	int32 Cleared = 0;
	for (int32 f = 0; f < Minefields.Num(); ++f)
	{
		FMilMinefieldState& Field = Minefields[f];
		if (!Field.bNaval || Field.Mines <= 0)
		{
			continue;
		}
		if (FVector::DistSquared2D(Field.Location, Location) > FMath::Square(Range + Field.HalfExtent.Size()))
		{
			continue;
		}
		float& Progress = NavalClearProgress.FindOrAdd(f);
		Progress += Amount;
		while (Progress >= 1.f && Field.Mines > 0)
		{
			Progress -= 1.f;
			--Field.Mines;
			++Cleared;
		}
		Field.DensityPerMeter = Field.FullDensityPerMeter * Field.Mines / FMath::Max(1, Field.MinesTarget);
		Field.KnownBy.Add(Faction);
		if (Cleared > 0)
		{
			UE_LOG(LogMilSim, Verbose, TEXT("Minenjagd: %d Minen geraeumt, %d bleiben in Sperre %d"), Cleared, Field.Mines, f);
		}
	}
	return Cleared;
}

int32 UMilEngineeringSubsystem::RevealNavalMinefields(const FVector& Location, float Range, const FGameplayTag& Faction)
{
	int32 Found = 0;
	for (FMilMinefieldState& Field : Minefields)
	{
		if (!Field.bNaval || Field.KnownBy.Contains(Faction))
		{
			continue;
		}
		if (FVector::DistSquared2D(Field.Location, Location) <= FMath::Square(Range + Field.HalfExtent.Size()))
		{
			Field.KnownBy.Add(Faction);
			++Found;
		}
	}
	return Found;
}

int32 UMilEngineeringSubsystem::AddNavalMinefield(const FVector& Location, const FVector2D& HalfExtent, float Yaw,
	const FGameplayTag& Faction, int32 Mines, float MinDraftCm, float Damage)
{
	// B-M7: Seeminensperre - dasselbe Modell wie die Landminen (Dichte, Ausloesung je Fahrstrecke, Raeumen,
	// Gassen), nur mit Tiefgang statt Bodendruck (Entscheidung CONCEPT_SEA.md Paragraph 9 Nr. 4).
	FMilMinefieldState Field;
	Field.Location = Location;
	Field.HalfExtent = HalfExtent;
	Field.Yaw = Yaw;
	Field.Faction = Faction;
	Field.Mines = FMath::Max(1, Mines);
	Field.MinesTarget = Field.Mines;
	Field.FullDensityPerMeter = 0.04f;	// Seeminen liegen weiter auseinander als Landminen
	Field.DensityPerMeter = Field.FullDensityPerMeter;
	Field.Damage = Damage;
	Field.Penetration = 400.f;
	Field.bNaval = true;
	Field.MinDraftCm = MinDraftCm;
	Field.RandomSeed = GetTypeHash(Location) ^ Mines;
	Field.KnownBy.Add(Faction);
	const int32 Index = Minefields.Add(Field);
	UE_LOG(LogMilSim, Log, TEXT("Seeminensperre %d: %d Minen, %s"), Index, Field.Mines,
		MinDraftCm > 0.f ? TEXT("Grundminen") : TEXT("Ankertauminen"));
	return Index;
}

int32 UMilEngineeringSubsystem::StartBarricade(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return 0; };
	const int32 Index = FindBuildingAt(Target, 800.f);
	if (!Structures.IsValidIndex(Index) || Structures[Index].bDestroyed)
	{
		return Fail(TEXT("kein Gebaeude an dieser Stelle"));
	}
	AMilStructureActor* Actor = Cast<AMilStructureActor>(Structures[Index].Actor.Get());
	if (!Actor)
	{
		return Fail(TEXT("Gebaeude ohne Darstellung"));
	}
	const int32 Opening = Actor->FindOpeningAt(Target, 200.f);
	if (Opening == INDEX_NONE)
	{
		return Fail(TEXT("keine Oeffnung an dieser Stelle"));
	}
	if (Actor->GetOpeningState(Opening) == EMilOpeningState::Barricaded)
	{
		return Fail(TEXT("schon verbarrikadiert"));
	}
	// Ein Soldat muss in der Naehe sein (im Gebaeude oder davor)
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const bool bNear = Units.ContainsByPredicate([&Store, &Target](const FMilUnitId Unit)
	{
		const int32 i = Store.IndexOf(Unit);
		return i != INDEX_NONE && MilSim::Health::CanAct(Store.GetHealth()[i])
			&& FVector::DistSquared2D(Store.GetTransforms()[i].Location, Target) <= FMath::Square(1500.f);
	});
	if (!bNear)
	{
		return Fail(TEXT("niemand in der Naehe"));
	}
	if (BarricadeTasks.ContainsByPredicate([Index, Opening](const FBarricadeTask& T) { return T.Structure == Index && T.Opening == Opening; }))
	{
		return Fail(TEXT("wird schon verbarrikadiert"));
	}
	BarricadeTasks.Add({ Index, Opening, 0.f });
	return 1;
}

void UMilEngineeringSubsystem::UpdateBarricades()
{
	for (int32 k = BarricadeTasks.Num() - 1; k >= 0; --k)
	{
		FBarricadeTask& Task = BarricadeTasks[k];
		AMilStructureActor* Actor = Structures.IsValidIndex(Task.Structure)
			? Cast<AMilStructureActor>(Structures[Task.Structure].Actor.Get()) : nullptr;
		if (!Actor || Structures[Task.Structure].bDestroyed)
		{
			BarricadeTasks.RemoveAtSwap(k);
			continue;
		}
		Task.Timer += UpdateSeconds;
		if (Task.Timer >= BarricadeSeconds)
		{
			Actor->SetOpeningState(Task.Opening, EMilOpeningState::Barricaded);
			UE_LOG(LogMilSim, Log, TEXT("Oeffnung %d von %s verbarrikadiert"), Task.Opening,
				*Structures[Task.Structure].Definition->DisplayName.ToString());
			BarricadeTasks.RemoveAtSwap(k);
		}
	}
}

int32 UMilEngineeringSubsystem::CountEnemyOccupants(int32 Structure, const FGameplayTag& Faction) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	int32 Count = 0;
	for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
	{
		const int32 i = Store.IndexOf(Pair.Key);
		Count += i != INDEX_NONE && Pair.Value.Structure == Structure && Pair.Value.bInside && Store.GetIdentities()[i].Faction != Faction
			&& MilSim::Health::CanAct(Store.GetHealth()[i]) ? 1 : 0;
	}
	return Count;
}

bool UMilEngineeringSubsystem::IsClearing(int32 Structure) const
{
	return ClearTasks.ContainsByPredicate([Structure](const FClearTask& Task) { return Task.Structure == Structure; });
}

bool UMilEngineeringSubsystem::StartClearing(TConstArrayView<FMilUnitId> Units, const FVector& Location, const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Gebaeude raeumen: %s"), Reason); return false; };
	// GK-M3: auf einen gegnerischen Graben - Grabenkampf
	if (const int32 Trench = FindTrenchPieceAt(Location, 150.f); Trench != INDEX_NONE && FindBuildingAt(Location) == INDEX_NONE && IsEnemyTrench(Trench, Location, Faction))
	{
		return StartTrenchAssault(Units, Trench, Location, Faction, OutReason) > 0;
	}
	const int32 s = FindBuildingAt(Location);
	if (s == INDEX_NONE)
	{
		return Fail(TEXT("kein Gebaeude am Ziel"));
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Attackers;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.CanAct(Unit) && !CrewSubsystem->IsInVehicle(i))
		{
			Attackers.Add(Unit);
		}
	}
	if (Attackers.IsEmpty())
	{
		return Fail(TEXT("keine Soldaten zu Fuss"));
	}
	LeaveBuildings(Attackers);
	ClearTasks.RemoveAll([s](const FClearTask& T) { return T.Structure == s; });
	FClearTask& Task = ClearTasks.AddDefaulted_GetRef();
	Task.Structure = s;
	Task.Attackers = Attackers;
	Task.Faction = Faction;
	Task.RandomSeed = static_cast<int32>(GetTypeHash(Structures[s].Location)) ^ Attackers.Num();
	FVector Centroid = Structures[s].Location;
	Store.ComputeCentroid(Attackers, Centroid);
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_MoveFast;
		Move.bImmediate = true; // intern (D-M4: kein Befehlsverzug)
		Move.Units = Attackers;
		Move.TargetLocation = NearestEntrance(Structures[s], Centroid);
		Task.Approach = Commands->SubmitRequest(Move).CommandId;
	}
	UE_LOG(LogMilSim, Log, TEXT("Gebaeude %s (%d): %d Soldaten raeumen (%d Verteidiger)"), *Structures[s].Definition->DisplayName.ToString(), s, Attackers.Num(),
		CountEnemyOccupants(s, Faction));
	return true;
}

void UMilEngineeringSubsystem::UpdateClearing()
{
	if (ClearTasks.IsEmpty())
	{
		return;
	}
	UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilGrenadeParams& GrenadeParams = GetDefault<UMilSimSettings>()->Grenade;
	for (int32 t = ClearTasks.Num() - 1; t >= 0; --t)
	{
		FClearTask& Task = ClearTasks[t];
		if (!Structures.IsValidIndex(Task.Structure) || Structures[Task.Structure].bDestroyed || !Combat)
		{
			ClearTasks.RemoveAt(t);
			continue;
		}
		const FMilStructureState& Structure = Structures[Task.Structure];
		const UMilStructureDefinition& Definition = *Structure.Definition;
		Task.Attackers.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		if (Task.Attackers.IsEmpty())
		{
			UE_LOG(LogMilSim, Log, TEXT("Raeumen von %d gescheitert (keine Angreifer)"), Task.Structure);
			ClearTasks.RemoveAt(t);
			continue;
		}
		// Angreifer am Eingang (wie beim Besetzen: an der Tuer bzw. angehalten nahe dem Gebaeude)
		TArray<int32> AtDoor;
		for (const FMilUnitId U : Task.Attackers)
		{
			const int32 i = Store.IndexOf(U);
			const FVector Location = Store.GetTransforms()[i].Location;
			const bool bStopped = (Task.WaitSeconds >= 2.f && !Store.GetPaths()[i].HasRemainingWaypoints()) || Task.WaitSeconds > 10.f;
			if (FVector::DistSquared2D(NearestEntrance(Structure, Location), Location) <= FMath::Square(EnterRange)
				|| MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Definition.HalfExtent, Location, bStopped ? 1500.f : 300.f))
			{
				AtDoor.Add(i);
			}
		}
		// KA-M9: Wer einen geraeumten Raum sichert, geht nicht mit in den naechsten. Faellt der Stosstrupp
		// dabei unter die Mindeststaerke (Verluste), sammelt er die Sicherungsposten wieder ein.
		if (!Task.Securing.IsEmpty())
		{
			const int32 MinStrength = GetDefault<UMilSimSettings>()->RoomFight.MinAssaultStrength;
			TArray<int32> Assault = AtDoor.FilterByPredicate([&](int32 i) { return !Task.Securing.Contains(Store.GetIdentities()[i].Id); });
			if (Assault.Num() >= MinStrength)
			{
				AtDoor = MoveTemp(Assault);
			}
			else
			{
				UE_LOG(LogMilSim, Log, TEXT("Raeumen %d: Stosstrupp zu schwach (%d), %d Sicherungsposten ruecken auf"),
					Task.Structure, Assault.Num(), Task.Securing.Num());
				Task.Securing.Reset();
			}
		}
		Task.WaitSeconds += UpdateSeconds;
		if (AtDoor.IsEmpty())
		{
			if (Task.WaitSeconds > 180.f)
			{
				ClearTasks.RemoveAt(t);
			}
			continue;
		}
		// H2-M5: Gebaeude mit Grundriss Raum fuer Raum
		if (Definition.Floors > 0 && !Definition.GetLayout().Rooms.IsEmpty())
		{
			if (StepRoomClearing(Task, AtDoor, *Combat))
			{
				UE_LOG(LogMilSim, Log, TEXT("Gebaeude %s (%d) geraeumt (%d Raeume)"), *Definition.DisplayName.ToString(), Task.Structure, Task.RoomsCleared);
				const TArray<FMilUnitId> Attackers = Task.Attackers;
				const FVector Target = Structure.Location;
				const FGameplayTag Faction = Task.Faction;
				ClearTasks.RemoveAt(t);
				StartOccupy(Attackers, Target, Faction);
			}
			continue;
		}
		// Verteidiger im aktuellen Geschoss (Dach zaehlt zum obersten)
		TArray<int32> Defenders;
		for (; Task.Floor <= Definition.Floors; ++Task.Floor, Task.bGrenadesThrown = false)
		{
			Defenders.Reset();
			for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
			{
				const int32 j = Store.IndexOf(Pair.Key);
				if (j == INDEX_NONE || Pair.Value.Structure != Task.Structure || !Pair.Value.bInside || Store.GetIdentities()[j].Faction == Task.Faction
					|| !MilSim::Health::CanAct(Store.GetHealth()[j]))
				{
					continue;
				}
				const int32 Floor = FMath::Min(Definition.GetSlots()[Pair.Value.Slot].Floor, FMath::Max(0, Definition.Floors - 1));
				if (Floor == FMath::Min(Task.Floor, FMath::Max(0, Definition.Floors - 1)))
				{
					Defenders.Add(j);
				}
			}
			Defenders.Sort();
			if (!Defenders.IsEmpty())
			{
				break;
			}
		}
		if (Defenders.IsEmpty())
		{
			// geraeumt: Angreifer besetzen das Gebaeude
			UE_LOG(LogMilSim, Log, TEXT("Gebaeude %s (%d) geraeumt"), *Definition.DisplayName.ToString(), Task.Structure);
			const TArray<FMilUnitId> Attackers = Task.Attackers;
			const FVector Target = Structure.Location;
			const FGameplayTag Faction = Task.Faction;
			ClearTasks.RemoveAt(t);
			StartOccupy(Attackers, Target, Faction);
			continue;
		}
		FRandomStream Random(Task.RandomSeed);
		if (!Task.bGrenadesThrown)
		{
			// Handgranaten in das Geschoss: je Angreifer am Eingang (hoechstens drei) eine, Splitter auf einen Verteidiger
			Task.bGrenadesThrown = true;
			int32 Thrown = 0;
			for (const int32 i : AtDoor)
			{
				FMilUnitCombat& AttackerCombat = Store.GetCombatMutable()[i];
				if (Thrown >= 3 || AttackerCombat.Grenades <= 0)
				{
					continue;
				}
				--AttackerCombat.Grenades;
				++Thrown;
				const int32 Victim = Defenders[Random.RandRange(0, Defenders.Num() - 1)];
				const float Damage = MilSim::CloseCombat::GrenadeDamage(GrenadeParams, Random.FRandRange(100.f, 400.f), false, false);
				UnitSubsystem->ApplyDamage(Store.GetIdentities()[Victim].Id, Damage);
				Store.GetMoraleMutable()[Victim].Suppression = FMath::Max(Store.GetMorale()[Victim].Suppression, 0.8f);
			}
			UE_LOG(LogMilSim, Log, TEXT("Raeumen %d: %d Handgranaten in Geschoss %d (%d Verteidiger)"), Task.Structure, Thrown, Task.Floor, Defenders.Num());
			Task.Timer = 0.f;
			Task.RandomSeed = Random.GetCurrentSeed();
			continue;
		}
		Task.Timer += UpdateSeconds;
		if (Task.Timer < ClearRoundSeconds)
		{
			continue;
		}
		Task.Timer = 0.f;
		// Nahkampfrunde: Angreifer reihum gegen die Verteidiger des Geschosses (Ueberzahl je Verteidiger)
		const int32 Attackers = AtDoor.Num();
		for (int32 k = 0; k < Attackers; ++k)
		{
			const int32 Defender = Defenders[k % Defenders.Num()];
			if (!MilSim::Health::CanAct(Store.GetHealth()[AtDoor[k]]) || !MilSim::Health::CanAct(Store.GetHealth()[Defender]))
			{
				continue;
			}
			const int32 PerDefender = FMath::Max(1, Attackers / Defenders.Num());
			Combat->ResolveCloseCombat(AtDoor[k], Defender, PerDefender, false, ClearDefenderFactor); // Verteidiger in vorbereiteten Raeumen
		}
		Task.RandomSeed = Random.GetCurrentSeed();
	}
}

int32 UMilEngineeringSubsystem::RoomOfSlot(const UMilStructureDefinition& Definition, const FMilStructureSlot& Slot) const
{
	const FMilBuildingLayout& Layout = Definition.GetLayout();
	const FVector2D Half = Definition.HalfExtent - FVector2D(1.f);
	const FVector2D Inside(FMath::Clamp(Slot.Offset.X, -Half.X, Half.X), FMath::Clamp(Slot.Offset.Y, -Half.Y, Half.Y)); // Fenster/Tuer liegen vor der Wand
	return Layout.RoomAt(FMath::Clamp(Slot.Floor, 0, FMath::Max(0, Layout.Floors - 1)), Inside); // Dach zaehlt zum obersten Geschoss
}

bool UMilEngineeringSubsystem::StepRoomClearing(FClearTask& Task, const TArray<int32>& AtDoor, UMilCombatSubsystem& Combat)
{
	const FMilStructureState& Structure = Structures[Task.Structure];
	const UMilStructureDefinition& Definition = *Structure.Definition;
	const FMilBuildingLayout& Layout = Definition.GetLayout();
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FTransform Frame(FRotator(0.f, Structure.Yaw, 0.f), Structure.Location);
	auto ToWorld = [&](const FVector2D& P, int32 Floor) { return Frame.TransformPosition(FVector(P.X, P.Y, Floor * Definition.FloorHeight)); };
	if (Task.RoomOrder.IsEmpty())
	{
		// Reihenfolge: Breitensuche vom Eingangsraum nahe den Angreifern; RoomVia = Raum, aus dem der Raum betreten wird
		FVector Centroid = FVector::ZeroVector;
		for (const int32 i : AtDoor) { Centroid += Store.GetTransforms()[i].Location; }
		Centroid /= AtDoor.Num();
		const FVector LocalCentroid = Frame.InverseTransformPosition(Centroid);
		int32 Entry = INDEX_NONE;
		double Best = TNumericLimits<double>::Max();
		for (const FMilBuildingDoor& Door : Layout.Doors)
		{
			const double D = FVector2D::DistSquared(Door.Position, FVector2D(LocalCentroid.X, LocalCentroid.Y));
			if (Door.RoomB == INDEX_NONE && D < Best)
			{
				Best = D;
				Entry = Door.RoomA;
			}
		}
		Entry = Entry == INDEX_NONE ? 0 : Entry;
		Task.RoomOrder = { Entry };
		Task.RoomVia = { INDEX_NONE };
		TArray<int32> Neighbors;
		for (int32 Head = 0; Head < Task.RoomOrder.Num(); ++Head)
		{
			Layout.GetNeighbors(Task.RoomOrder[Head], Neighbors);
			for (const int32 N : Neighbors)
			{
				if (N != INDEX_NONE && !Task.RoomOrder.Contains(N))
				{
					Task.RoomOrder.Add(N);
					Task.RoomVia.Add(Task.RoomOrder[Head]);
				}
			}
		}
		Task.RoomStep = 0;
		Task.RoomSeconds = 0.f;
		Task.bGrenadesThrown = false;
		if (UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>())
		{
			Formations->SetDetached(Task.Attackers, true);
		}
	}
	// Verteidiger: alle noch im Gebaeude bzw. die im aktuellen Raum
	TArray<int32> Defenders;
	int32 Remaining = 0;
	const int32 Room = Task.RoomOrder.IsValidIndex(Task.RoomStep) ? Task.RoomOrder[Task.RoomStep] : INDEX_NONE;
	for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
	{
		const int32 j = Store.IndexOf(Pair.Key);
		if (j == INDEX_NONE || Pair.Value.Structure != Task.Structure || !Pair.Value.bInside || Store.GetIdentities()[j].Faction == Task.Faction
			|| !MilSim::Health::CanAct(Store.GetHealth()[j]))
		{
			continue;
		}
		++Remaining;
		if (RoomOfSlot(Definition, Definition.GetSlots()[Pair.Value.Slot]) == Room)
		{
			Defenders.Add(j);
		}
	}
	Defenders.Sort();
	if (Remaining == 0 || Room == INDEX_NONE)
	{
		return true;
	}
	// KA-M10: In einen brennenden oder verrauchten Raum geht niemand hinein - der Stosstrupp laesst ihn aus
	if (!IsRoomUsable(Task.Structure, Room))
	{
		UE_LOG(LogMilSim, Log, TEXT("Raeumen %d: Raum %d brennt (%.2f) bzw. ist verraucht (%.2f) - uebersprungen"),
			Task.Structure, Room, GetRoomFire(Task.Structure, Room), GetRoomSmoke(Task.Structure, Room));
		++Task.RoomsCleared;
		++Task.RoomStep;
		Task.RoomSeconds = 0.f;
		Task.bGrenadesThrown = false;
		Task.bFireExchanged = false;
		return false;
	}
	// Tueraufstellung: Angreifer stehen an der Tuer bzw. Treppe zum aktuellen Raum (bzw. im Raum, sobald er leer ist)
	const FMilBuildingRoom& Target = Layout.Rooms[Room];
	const int32 Via = Task.RoomVia[Task.RoomStep];
	FVector2D Stack = Target.Center();
	int32 StackFloor = Target.Floor;
	const bool bStairs = Via != INDEX_NONE && Layout.Rooms[Via].Floor != Target.Floor;
	if (Via != INDEX_NONE && !bStairs)
	{
		if (const FMilBuildingDoor* Door = Layout.Doors.FindByPredicate([&](const FMilBuildingDoor& D) { return (D.RoomA == Via && D.RoomB == Room) || (D.RoomB == Via && D.RoomA == Room); }))
		{
			Stack = Door->Position;
		}
	}
	else if (bStairs)
	{
		Stack = Layout.Rooms[Via].Center();
		StackFloor = Layout.Rooms[Via].Floor;
	}
	else if (const FMilBuildingDoor* Door = Layout.Doors.FindByPredicate([&](const FMilBuildingDoor& D) { return D.RoomA == Room && D.RoomB == INDEX_NONE; }))
	{
		Stack = Door->Position;
	}
	for (int32 k = 0; k < AtDoor.Num(); ++k)
	{
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[AtDoor[k]];
		const FVector2D Offset(FMath::Cos(k * 2.1f) * 60.f * (1 + k / 3), FMath::Sin(k * 2.1f) * 60.f * (1 + k / 3));
		Transform.Location = ToWorld(Stack + (Defenders.IsEmpty() ? FVector2D::ZeroVector : Offset), Defenders.IsEmpty() ? Target.Floor : StackFloor);
		Store.GetPathsMutable()[AtDoor[k]].Reset();
		Store.GetMovementsMutable()[AtDoor[k]].Velocity = FVector::ZeroVector;
	}
	Task.RoomSeconds += UpdateSeconds;
	if (Defenders.IsEmpty())
	{
		// leerer Raum: kurz durchsuchen, dann weiter
		if (Task.RoomSeconds >= ClearEmptyRoomSeconds)
		{
			++Task.RoomsCleared;
			++Task.RoomStep;
			Task.RoomSeconds = 0.f;
			Task.bGrenadesThrown = false;
			Task.bFireExchanged = false;
			// Sicherung (KA-M9): Der geraeumte Raum bleibt besetzt, solange der Stosstrupp stark genug
			// bleibt. Vorher zog der ganze Verband als Klumpen weiter und liess alles hinter sich offen.
			const int32 MinStrength = GetDefault<UMilSimSettings>()->RoomFight.MinAssaultStrength;
			if (MinStrength > 0 && AtDoor.Num() > MinStrength)
			{
				const int32 Guard = AtDoor.Last();
				Task.Securing.Add(Store.GetIdentities()[Guard].Id);
				Store.GetTransformsMutable()[Guard].Location = ToWorld(Target.Center(), Target.Floor);
				Store.GetPathsMutable()[Guard].Reset();
				Store.GetMovementsMutable()[Guard].DesiredSpeed = 0.f;
				UE_LOG(LogMilSim, Log, TEXT("Raeumen %d: %s sichert Raum %d (Geschoss %d), %d im Stosstrupp"),
					Task.Structure, *Store.GetIdentities()[Guard].Id.ToString(), Room, Target.Floor, AtDoor.Num() - 1);
			}
			else
			{
				UE_LOG(LogMilSim, Verbose, TEXT("Raeumen %d: Raum %d leer, %d Angreifer am Zugang (keine Sicherung)"),
					Task.Structure, Room, AtDoor.Num());
			}
		}
		return false;
	}
	FRandomStream Random(Task.RandomSeed);
	const FMilGrenadeParams& GrenadeParams = GetDefault<UMilSimSettings>()->Grenade;
	if (!Task.bGrenadesThrown)
	{
		// Handgranate in den Raum (hoechstens zwei), Splitter auf Verteidiger im Raum
		Task.bGrenadesThrown = true;
		int32 Thrown = 0;
		for (const int32 i : AtDoor)
		{
			FMilUnitCombat& AttackerCombat = Store.GetCombatMutable()[i];
			if (Thrown >= 2 || AttackerCombat.Grenades <= 0)
			{
				continue;
			}
			--AttackerCombat.Grenades;
			++Thrown;
			const int32 Victim = Defenders[Random.RandRange(0, Defenders.Num() - 1)];
			UnitSubsystem->ApplyDamage(Store.GetIdentities()[Victim].Id, MilSim::CloseCombat::GrenadeDamage(GrenadeParams, Random.FRandRange(100.f, 300.f), false, false));
			Store.GetMoraleMutable()[Victim].Suppression = FMath::Max(Store.GetMorale()[Victim].Suppression, 0.8f);
		}
		UE_LOG(LogMilSim, Log, TEXT("Raeumen %d: Raum %d (Geschoss %d), %d Handgranaten, %d Verteidiger%s"), Task.Structure, Room, Target.Floor, Thrown, Defenders.Num(),
			bStairs ? TEXT(", Treppe") : TEXT(""));
		Task.Timer = 0.f;
		Task.RandomSeed = Random.GetCurrentSeed();
		return false;
	}
	// Feuerkampf beim Eintritt (KA-M9): einmal je Raum, nach der Handgranate und vor dem Nahkampf. Der
	// Verteidiger ist auf die Tuer eingerichtet und schiesst zuerst; wer getroffen wird, erwidert nicht mehr.
	if (!Task.bFireExchanged)
	{
		Task.bFireExchanged = true;
		const FMilRoomFightParams& Fight = GetDefault<UMilSimSettings>()->RoomFight;
		const int32 Entering = FMath::Min(AtDoor.Num(), bStairs ? ClearStairAttackers : ClearDoorAttackers);
		// Treffsicherheit beider Seiten aus Erfahrung (N-M2); Unterdrueckte treffen schlechter (P4-M6)
		auto Accuracy = [&Store](TConstArrayView<int32> Side)
		{
			float Sum = 0.f;
			for (const int32 i : Side)
			{
				Sum += 1.f / FMath::Max(0.2f, Store.GetExperience()[i].Factors.Dispersion * Store.GetTraining()[i].Craft.Dispersion);	// Kapitel AU
			}
			return Side.IsEmpty() ? 1.f : Sum / Side.Num();
		};
		TArray<int32> EnteringUnits(AtDoor.GetData(), Entering);
		TArray<MilSim::RoomFight::FHit> DefenderHits, AttackerHits;
		MilSim::RoomFight::Exchange(Entering, Defenders.Num(), Fight, bStairs, Accuracy(EnteringUnits),
			Accuracy(Defenders), Random, DefenderHits, AttackerHits);
		auto ApplyHits = [&](const TArray<MilSim::RoomFight::FHit>& Hits, TConstArrayView<int32> Shooters,
			TConstArrayView<int32> Victims)
		{
			for (const MilSim::RoomFight::FHit& Hit : Hits)
			{
				const int32 Victim = Victims[Hit.Victim];
				// Schaden der Handwaffe des Schuetzen auf kuerzeste Entfernung. Deckung rechnet hier nichts mit:
				// im Raum stehen sich beide ohne Schutz gegenueber.
				UnitSubsystem->ApplyDamage(Store.GetIdentities()[Victim].Id, Store.GetWeaponStats()[Shooters[Hit.Shooter]].Damage);
				Store.GetMoraleMutable()[Victim].Suppression = FMath::Max(Store.GetMorale()[Victim].Suppression, Fight.Suppression);
			}
		};
		ApplyHits(DefenderHits, Defenders, EnteringUnits);
		ApplyHits(AttackerHits, EnteringUnits, Defenders);
		Task.FireHitsTaken += DefenderHits.Num();
		Task.FireHitsDealt += AttackerHits.Num();
		UE_LOG(LogMilSim, Log, TEXT("Raeumen %d: Feuerwechsel in Raum %d - %d Treffer der Verteidiger, %d der Angreifer%s"),
			Task.Structure, Room, DefenderHits.Num(), AttackerHits.Num(), bStairs ? TEXT(" (Treppe)") : TEXT(""));
		Task.Timer = 0.f;
		Task.RandomSeed = Random.GetCurrentSeed();
		return false;
	}
	Task.Timer += UpdateSeconds;
	if (Task.Timer < ClearRoundSeconds)
	{
		return false;
	}
	Task.Timer = 0.f;
	// Nahkampfrunde im Raum; Treppe und Tuer sind Engstellen - nur wenige Angreifer gleichzeitig (S-M3),
	// der Verteidiger im vorbereiteten Raum ist staerker
	const int32 Attackers = bStairs ? FMath::Min(AtDoor.Num(), ClearStairAttackers) : FMath::Min(AtDoor.Num(), ClearDoorAttackers);
	const float DefenderFactor = bStairs ? ClearStairDefenderFactor : ClearDefenderFactor;
	for (int32 k = 0; k < Attackers; ++k)
	{
		const int32 Defender = Defenders[k % Defenders.Num()];
		if (!MilSim::Health::CanAct(Store.GetHealth()[AtDoor[k]]) || !MilSim::Health::CanAct(Store.GetHealth()[Defender]))
		{
			continue;
		}
		Combat.ResolveCloseCombat(AtDoor[k], Defender, FMath::Max(1, Attackers / Defenders.Num()), false, DefenderFactor);
	}
	Task.RandomSeed = Random.GetCurrentSeed();
	return false;
}

int32 UMilEngineeringSubsystem::GetSecuringCount(int32 Structure) const
{
	const FClearTask* Task = ClearTasks.FindByPredicate([Structure](const FClearTask& T) { return T.Structure == Structure; });
	return Task ? Task->Securing.Num() : 0;
}

int32 UMilEngineeringSubsystem::GetClearingFireHitsTaken(int32 Structure) const
{
	const FClearTask* Task = ClearTasks.FindByPredicate([Structure](const FClearTask& T) { return T.Structure == Structure; });
	return Task ? Task->FireHitsTaken : 0;
}

int32 UMilEngineeringSubsystem::GetClearingFireHitsDealt(int32 Structure) const
{
	const FClearTask* Task = ClearTasks.FindByPredicate([Structure](const FClearTask& T) { return T.Structure == Structure; });
	return Task ? Task->FireHitsDealt : 0;
}

int32 UMilEngineeringSubsystem::GetClearedRooms(int32 Structure) const
{
	const FClearTask* Task = ClearTasks.FindByPredicate([Structure](const FClearTask& T) { return T.Structure == Structure; });
	return Task ? Task->RoomsCleared : 0;
}

int32 UMilEngineeringSubsystem::GetClearingRoom(int32 Structure) const
{
	const FClearTask* Task = ClearTasks.FindByPredicate([Structure](const FClearTask& T) { return T.Structure == Structure; });
	return Task && Task->RoomOrder.IsValidIndex(Task->RoomStep) ? Task->RoomOrder[Task->RoomStep] : INDEX_NONE;
}

bool UMilEngineeringSubsystem::IsSlotUsable(const FMilStructureState& Structure, int32 SlotIndex) const
{
	if (!Structure.Definition || !Structure.Definition->GetSlots().IsValidIndex(SlotIndex) || Structure.bDestroyed)
	{
		return false;
	}
	const FMilStructureSlot& Slot = Structure.Definition->GetSlots()[SlotIndex];
	if (Slot.Floor >= Structure.GetStandingFloors() && Structure.DamageStage >= 2)
	{
		return false; // eingestuerztes Geschoss bzw. Dach
	}
	// KA-M10: Der Raum hinter dem Platz brennt oder ist voller Rauch - dort haelt es niemand aus
	if (!Structure.RoomFire.IsEmpty())
	{
		const int32 Room = RoomOfSlot(*Structure.Definition, Slot);
		if (Room != INDEX_NONE && !MilSim::RoomFire::IsRoomUsable(GetDefault<UMilSimSettings>()->RoomFire,
			Structure.RoomFire, Structure.RoomSmoke, Room))
		{
			return false;
		}
	}
	// beschaedigt: jedes dritte Fenster verschuettet
	return !(Structure.DamageStage >= 1 && Slot.Kind == EMilSlotKind::Window && SlotIndex % 3 == 2);
}

void UMilEngineeringSubsystem::UpdateDamageStage(int32 s)
{
	FMilStructureState& Structure = Structures[s];
	const UMilStructureDefinition* Definition = Structure.Definition;
	if (!Definition || Definition->Floors <= 0 || Structure.bDestroyed)
	{
		return;
	}
	const float Fraction = Structure.Health / FMath::Max(Definition->MaxHealth, 1.f);
	const uint8 Stage = Fraction > 0.66f ? 0 : Fraction > 0.33f ? 1 : 2;
	if (Stage <= Structure.DamageStage)
	{
		return;
	}
	Structure.DamageStage = Stage;
	if (AMilStructureActor* Damaged = Cast<AMilStructureActor>(Structure.Actor.Get()))
	{
		Damaged->SetDamageVisual(Stage);	// S-M8: Loecher in den Waenden, rauchige Farben
	}
	UE_LOG(LogMilSim, Log, TEXT("%s (%d): %s"), *Definition->DisplayName.ToString(), s, Stage == 1 ? TEXT("beschaedigt") : TEXT("teilweise eingestuerzt"));
	TArray<FMilUnitId> Displaced;
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	if (Stage >= 2)
	{
		// obere Haelfte der Geschosse stuerzt ein: Besatzung dort verletzt bzw. verschuettet, muss hinaus
		Structure.StandingFloors = FMath::Max(1, Definition->Floors / 2);
		if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structure.Actor.Get()))
		{
			Actor->SetStandingFloors(Structure.StandingFloors);
		}
	}
	for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
	{
		if (Pair.Value.Structure != s || IsSlotUsable(Structure, Pair.Value.Slot))
		{
			continue;
		}
		Displaced.Add(Pair.Key);
		const int32 i = Store.IndexOf(Pair.Key);
		if (i != INDEX_NONE && Pair.Value.bInside && Stage >= 2 && Definition->CollapseDamageFraction > 0.f)
		{
			UnitSubsystem->ApplyDamage(Pair.Key, Store.GetHealth()[i].MaxHealth * Definition->CollapseDamageFraction);
		}
	}
	LeaveBuildings(Displaced);
}

bool UMilEngineeringSubsystem::HasDigTerrain() const
{
	if (!bDigTerrainSearched)
	{
		bDigTerrainSearched = true;
		DigTerrain = AMilTerrainActor::Find(GetWorld());
	}
	return DigTerrain.IsValid();
}

float UMilEngineeringSubsystem::GetFloorDropAt(const FVector& Location) const
{
	if (!HasDigTerrain())
	{
		return 0.f;
	}
	const TArray<int32>* Cell = StructureGrid.Find(FIntPoint(FMath::FloorToInt(Location.X / StructureGridCellCm),
		FMath::FloorToInt(Location.Y / StructureGridCellCm)));
	if (!Cell)
	{
		return 0.f;
	}
	float Drop = 0.f;
	for (const int32 s : *Cell)
	{
		const FMilStructureState& Structure = Structures[s];
		if (!Structure.Definition || Structure.Definition->DigDepth <= 0.f || Structure.BuildProgress < 1.f || Structure.bDestroyed)
		{
			continue;
		}
		if (Structure.TrenchVariant == 1)
		{
			// K7-5: ueberbaut - im Bauwerk gilt dessen Sohle, daneben weiter die des Grabens
			const FMilStructureState* Over = Structures.IsValidIndex(Structure.CoveredBy) ? &Structures[Structure.CoveredBy] : nullptr;
			if (!Over || !Over->Definition || MilSim::Structure::Contains(Over->Location, Over->Yaw, Over->Definition->HalfExtent, Location, -10.f))
			{
				continue;
			}
		}
		// GK-M1: Stuecke einer Grabenlinie aus der Linie (die Grube folgt seit K7-4 der Zeichnung, nicht dem Grundriss)
		Drop = FMath::Max(Drop, TrenchLines.IsValidIndex(Structure.TrenchLine) ? TrenchLineFloorDrop(Structure, Location)
			: MilSim::Structure::FloorDrop(Structure.Location, Structure.Yaw, Structure.Definition->GetDigHalfExtent(),
			Structure.Definition->DigDepth, Location));
	}
	return Drop;
}

float UMilEngineeringSubsystem::GetFloorDropOfUnit(int32 UnitIndex, const FVector& Location) const
{
	if (const FTunnelTraveler* Traveler = FindTraveler(UnitIndex); Traveler && Traveler->bInside)
	{
		// FW-M6: im Tunnel auf dessen Sohle (sichtbar nur in der Schnittansicht)
		const FMilTunnelState& Tunnel = Tunnels[Traveler->Tunnel];
		const int32 Section = Tunnel.Sections.IsEmpty() ? INDEX_NONE : Tunnel.Sections[0];
		return Structures.IsValidIndex(Section) && Structures[Section].Definition ? Structures[Section].Definition->TunnelDepth : 0.f;
	}
	const int32 s = GetStructureOfUnit(UnitIndex);
	if (!Structures.IsValidIndex(s) || !Structures[s].Definition || Structures[s].Definition->DigDepth <= 0.f)
	{
		return 0.f;
	}
	return GetFloorDropAt(Location);
}

void UMilEngineeringSubsystem::SetStructureCutaway(int32 Structure, bool bCut)
{
	if (Structures.IsValidIndex(Structure))
	{
		Structures[Structure].bCutaway = bCut;
	}
}

bool UMilEngineeringSubsystem::IsShownInCutaway(int32 UnitIndex) const
{
	if (const FTunnelTraveler* Traveler = FindTraveler(UnitIndex); Traveler && Traveler->bInside)
	{
		// FW-M6: Durchgehende sieht man, wenn der Abschnitt, unter dem sie gerade sind, aufgeschnitten ist
		const FMilTunnelState& Tunnel = Tunnels[Traveler->Tunnel];
		const FVector At = Tunnel.At(Traveler->Distance);
		for (const int32 Section : Tunnel.Sections)
		{
			const FMilStructureState& S = Structures[Section];
			if (S.bCutaway && MilSim::Structure::Contains(S.Location, S.Yaw, S.Definition->HalfExtent, At, 50.f))
			{
				return true;
			}
		}
		return false;
	}
	const int32 s = GetStructureOfUnit(UnitIndex);
	return Structures.IsValidIndex(s) && Structures[s].bCutaway && !Structures[s].bDestroyed;
}

float UMilEngineeringSubsystem::ConcealmentFactor(int32 UnitIndex) const
{
	const int32 s = GetStructureOfUnit(UnitIndex);
	if (!Structures.IsValidIndex(s) || !Structures[s].Definition || Structures[s].bDestroyed)
	{
		return 1.f;
	}
	return FMath::Clamp(Structures[s].Definition->ConcealmentFactor, 0.f, 1.f);
}

float UMilEngineeringSubsystem::VehicleSpeedFactorAt(const FVector& Location, bool bTracked) const
{
	float Factor = 1.f;
	if (NumSlowingStructures == 0)
	{
		return Factor;
	}
	// KG-M1: nur die Bauwerke in der Rasterzelle des Ortes (vorher alle; auf 20 x 40 km tausende Gebaeude je Abfrage).
	// Ein Ort im Grundriss liegt immer in einer der Zellen des Bauwerks; Min ist von der Reihenfolge unabhaengig.
	const TArray<int32>* Cell = StructureGrid.Find(FIntPoint(FMath::FloorToInt(Location.X / StructureGridCellCm),
		FMath::FloorToInt(Location.Y / StructureGridCellCm)));
	if (!Cell)
	{
		return Factor;
	}
	for (const int32 s : *Cell)
	{
		const FMilStructureState& Structure = Structures[s];
		if (Structure.bDestroyed || !Structure.Definition || Structure.Definition->VehicleSpeedFactor >= 1.f
			|| !MilSim::Structure::Contains(Structure.Location, Structure.Yaw, Structure.Definition->HalfExtent, Location))
		{
			continue;
		}
		const float F = Structure.Definition->VehicleSpeedFactor;
		Factor = FMath::Min(Factor, bTracked ? FMath::Lerp(F, 1.f, 0.5f) : F);
	}
	return Factor;
}

float UMilEngineeringSubsystem::BridgeLoadAt(const FVector& Location) const
{
	const FMilStructureState* Crossing = FindCrossingAt(Location);
	return !Crossing ? -1.f : Crossing->Definition->bFord ? FordLoadTons : Crossing->Definition->BridgeLoadTons;
}

template <typename FPredicate>
const FMilStructureState* UMilEngineeringSubsystem::FindFirstStructureNear(const FVector& Location, float MarginCm, FPredicate&& Predicate) const
{
	// KG-M1: Suche ueber das Bauwerksraster statt ueber alle Bauwerke (Befund Messung 12 x 12 km: FindCrossingAt
	// 84 % des Schritts, je Wegpunkt alle 1300 Gebaeude). Liefert wie die fruehere Schleife den **ersten** Treffer in
	// der Reihenfolge von Structures (kleinster Index) - Ergebnis unveraendert. Der Ort mit Rand liegt hoechstens
	// |Rand| neben dem Umkreis des Bauwerks; die Zellen um den Ort mit diesem Abstand treffen also eine seiner Zellen.
	TArray<FIntPoint, TInlineAllocator<16>> Cells;
	const float Reach = FMath::Max(MarginCm, 0.f) * UE_SQRT_2;
	const int32 MinX = FMath::FloorToInt((Location.X - Reach) / StructureGridCellCm);
	const int32 MaxX = FMath::FloorToInt((Location.X + Reach) / StructureGridCellCm);
	const int32 MinY = FMath::FloorToInt((Location.Y - Reach) / StructureGridCellCm);
	const int32 MaxY = FMath::FloorToInt((Location.Y + Reach) / StructureGridCellCm);
	int32 Best = MAX_int32;
	for (int32 X = MinX; X <= MaxX; ++X)
	{
		for (int32 Y = MinY; Y <= MaxY; ++Y)
		{
			const TArray<int32>* InCell = StructureGrid.Find(FIntPoint(X, Y));
			if (!InCell)
			{
				continue;
			}
			for (const int32 s : *InCell)
			{
				if (s < Best && Structures.IsValidIndex(s))
				{
					const FMilStructureState& S = Structures[s];
					if (!S.bDestroyed && S.Definition && S.BuildProgress >= 1.f && Predicate(*S.Definition)
						&& MilSim::Structure::Contains(S.Location, S.Yaw, S.Definition->HalfExtent, Location, MarginCm))
					{
						Best = s;
					}
				}
			}
		}
	}
	return Best == MAX_int32 ? nullptr : &Structures[Best];
}

void UMilEngineeringSubsystem::GatherStructuresNear(const FVector& Location, float MarginCm, TArray<int32>& Out) const
{
	// KG-M1: alle Bauwerke, deren Grundriss mit Rand MarginCm den Ort enthalten **kann** (Begruendung wie in
	// FindFirstStructureNear), ohne Doppelte, aufsteigend - wer danach in dieser Reihenfolge prueft, besucht die
	// Treffer wie die fruehere Schleife ueber alle Bauwerke.
	Out.Reset();
	const float Reach = FMath::Max(MarginCm, 0.f) * UE_SQRT_2;
	const int32 MinX = FMath::FloorToInt((Location.X - Reach) / StructureGridCellCm);
	const int32 MaxX = FMath::FloorToInt((Location.X + Reach) / StructureGridCellCm);
	const int32 MinY = FMath::FloorToInt((Location.Y - Reach) / StructureGridCellCm);
	const int32 MaxY = FMath::FloorToInt((Location.Y + Reach) / StructureGridCellCm);
	for (int32 X = MinX; X <= MaxX; ++X)
	{
		for (int32 Y = MinY; Y <= MaxY; ++Y)
		{
			if (const TArray<int32>* InCell = StructureGrid.Find(FIntPoint(X, Y)))
			{
				Out.Append(*InCell);
			}
		}
	}
	Out.Sort();
	Out.SetNum(Algo::Unique(Out));
}

const FMilStructureState* UMilEngineeringSubsystem::FindCrossingAt(const FVector& Location) const
{
	return FindFirstStructureNear(Location, 100.f, [](const UMilStructureDefinition& D) { return D.BridgeLoadTons > 0.f || D.bFord; });
}

const FMilStructureState* UMilEngineeringSubsystem::FindBridgeNear(const FVector& Location, float MarginCm) const
{
	return FindFirstStructureNear(Location, MarginCm, [](const UMilStructureDefinition& D) { return D.BridgeLoadTons > 0.f && !D.bFord; });
}

bool UMilEngineeringSubsystem::PlanViaCrossing(const FVector& From, const FVector& Goal, float AgentRadius, float AgentHeight, float WeightTons,
	TSubclassOf<UNavigationQueryFilter> FilterClass, TArray<FVector>& OutWaypoints, double* OutCost) const
{
	auto Length = [](const FVector& Start, const TArray<FVector>& Path)
	{
		double Sum = 0.0;
		FVector Last = Start;
		for (const FVector& P : Path) { Sum += FVector::Dist2D(Last, P); Last = P; }
		return Sum;
	};
	double Best = TNumericLimits<double>::Max();
	for (const FMilStructureState& S : Structures)
	{
		if (S.bDestroyed || !S.Definition || S.BuildProgress < 1.f)
		{
			continue;
		}
		const bool bFord = S.Definition->bFord;
		if (!bFord && (S.Definition->BridgeLoadTons <= 0.f || (WeightTons > 0.f && WeightTons > S.Definition->BridgeLoadTons)))
		{
			continue;
		}
		// Querung laeuft entlang ihrer lokalen X-Achse; Auffahrten je 3 m hinter den Enden
		const FVector Axis = FRotator(0.f, S.Yaw, 0.f).Vector();
		const FVector EndA = S.Location - Axis * (S.Definition->HalfExtent.X + 300.f);
		const FVector EndB = S.Location + Axis * (S.Definition->HalfExtent.X + 300.f);
		for (int32 Direction = 0; Direction < 2; ++Direction)
		{
			const FVector In = Direction == 0 ? EndA : EndB, Out = Direction == 0 ? EndB : EndA;
			TArray<FVector> First, Second;
			FVector InProjected = In, OutProjected = Out;
			MilSim::Navigation::ProjectForAgent(GetWorld(), In, AgentRadius, AgentHeight, InProjected);
			MilSim::Navigation::ProjectForAgent(GetWorld(), Out, AgentRadius, AgentHeight, OutProjected);
			// Teilwege (enden vor dem Ziel, z. B. am Ufer) zaehlen nicht
			const bool bFirst = MilSim::Navigation::FindPathForAgent(GetWorld(), From, InProjected, AgentRadius, AgentHeight, First, FilterClass)
				&& !First.IsEmpty() && FVector::Dist2D(First.Last(), InProjected) <= 500.f;
			const bool bSecond = bFirst && MilSim::Navigation::FindPathForAgent(GetWorld(), OutProjected, Goal, AgentRadius, AgentHeight, Second, FilterClass)
				&& !Second.IsEmpty() && FVector::Dist2D(Second.Last(), Goal) <= 500.f;
			if (!bFirst || !bSecond)
			{
				continue;
			}
			const double Cost = Length(From, First) + FVector::Dist2D(InProjected, OutProjected) + Length(OutProjected, Second);
			if (Cost < Best)
			{
				Best = Cost;
				OutWaypoints = First;
				OutWaypoints.Add(FVector(In.X, In.Y, InProjected.Z)); // genau auf der Achse auffahren
				OutWaypoints.Add(S.Location);
				OutWaypoints.Add(FVector(Out.X, Out.Y, OutProjected.Z));
				OutWaypoints.Add(OutProjected);
				OutWaypoints.Append(Second);
			}
		}
	}
	if (OutCost)
	{
		*OutCost = Best;
	}
	return Best < TNumericLimits<double>::Max();
}

TArray<int32> UMilEngineeringSubsystem::SpawnSettlementBlock(const UMilSettlementBlock& Block, const FVector& Origin, float Yaw, const FGameplayTag& Faction)
{
	TArray<int32> Indices;
	for (const FMilSettlementEntry& Entry : Block.Entries)
	{
		if (!Entry.Structure)
		{
			continue;
		}
		FTransform Transform = MilSim::Settlement::EntryTransform(Origin, Yaw, Entry.Offset, Entry.Yaw);
		Transform.AddToTranslation(FVector(0.f, 0.f, FMath::Max(Entry.Structure->GetTotalHeight(), 10.f) * 0.5f));
		AMilStructureActor* Actor = GetWorld()->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform);
		if (!Actor)
		{
			continue;
		}
		Actor->Definition = Entry.Structure;
		Actor->Faction = Faction;
		Actor->FinishSpawning(Transform);
		if (Actor->GetStructureIndex() != INDEX_NONE)
		{
			Indices.Add(Actor->GetStructureIndex());
		}
	}
	// Ortschaftsbausteine 2.0 (H2-M8): Strassenstreifen als Strassen des Strassennetzes (Navmesh-Vorzug fuer Fahrzeuge, Untergrund Strasse);
	// die Enden der Streifen sind die Anschlusspunkte an das Strassennetz der Karte
	for (const FMilSettlementRoad& Strip : Block.Roads)
	{
		const FTransform Transform = MilSim::Settlement::EntryTransform(Origin, Yaw, Strip.Offset, Strip.Yaw);
		if (AMilRoadActor* RoadActor = GetWorld()->SpawnActorDeferred<AMilRoadActor>(AMilRoadActor::StaticClass(), Transform))
		{
			RoadActor->Points = { FVector(-Strip.HalfExtent.X, 0.f, 0.f), FVector(Strip.HalfExtent.X, 0.f, 0.f) };
			RoadActor->RoadClass = EMilRoadClass::Town;
			RoadActor->Width = Strip.HalfExtent.Y * 2.f;
			RoadActor->FinishSpawning(Transform);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Ortschaftsbaustein %s bei %s: %d Bauwerke, %d Strassen"), *Block.DisplayName.ToString(), *Origin.ToCompactString(), Indices.Num(), Block.Roads.Num());
	return Indices;
}

int32 UMilEngineeringSubsystem::FindFreeBuildingNear(const FVector& Location, float Range, const FGameplayTag& Faction, int32 MinSlots) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = FMath::Square(static_cast<double>(Range));
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		const FMilStructureState& Structure = Structures[s];
		if (Structure.bDestroyed || !Structure.Definition || Structure.Definition->Floors <= 0 || CountEnemyOccupants(s, Faction) > 0)
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Structure.Location, Location);
		if (Distance >= BestDistance)
		{
			continue;
		}
		int32 Free = 0;
		for (int32 k = 0; k < Structure.Definition->Slots.Num(); ++k)
		{
			Free += IsSlotUsable(Structure, k) ? 1 : 0;
		}
		if (Free - CountOccupants(s, false) >= MinSlots)
		{
			Best = s;
			BestDistance = Distance;
		}
	}
	return Best;
}

int32 UMilEngineeringSubsystem::FindEnemyBuildingNear(const FVector& Location, float Range, const FGameplayTag& Faction) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = FMath::Square(static_cast<double>(Range));
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		const FMilStructureState& Structure = Structures[s];
		if (Structure.bDestroyed || !Structure.Definition || Structure.Definition->Floors <= 0 || IsClearing(s))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Structure.Location, Location);
		if (Distance < BestDistance && CountEnemyOccupants(s, Faction) > 0)
		{
			Best = s;
			BestDistance = Distance;
		}
	}
	return Best;
}

void UMilEngineeringSubsystem::CaptureState(TArray<FMilSavedStructure>& OutStructures, TArray<FMilSavedMinefield>& OutMinefields,
	TArray<FMilSavedIED>& OutIEDs) const
{
	OutStructures.Reset(Structures.Num());
	for (const FMilStructureState& State : Structures)
	{
		if (!State.Definition)
		{
			continue;	// ohne Definition liesse sich das Bauwerk nicht wieder aufbauen
		}
		FMilSavedStructure& Saved = OutStructures.AddDefaulted_GetRef();
		Saved.Definition = FSoftObjectPath(State.Definition.Get());
		Saved.Location = State.Location;
		Saved.Yaw = State.Yaw;
		Saved.Faction = State.Faction;
		Saved.Health = State.Health;
		Saved.BuildProgress = State.BuildProgress;
		Saved.bDestroyed = State.bDestroyed;
		Saved.Breaches = State.Breaches;
		Saved.DamageStage = State.DamageStage;
		Saved.StandingFloors = State.StandingFloors;
		Saved.TrenchVariant = State.TrenchVariant;
		Saved.Tunnel = State.Tunnel;	// FW-M6
		Saved.TrenchLine = State.TrenchLine;	// K7-4
		Saved.AttachVariant = State.AttachVariant;	// K7-5
		Saved.CoveredBy = State.CoveredBy;
		if (TrenchLines.IsValidIndex(State.TrenchLine) && TrenchLines[State.TrenchLine].Pieces.IsValidIndex(0)
			&& &Structures[TrenchLines[State.TrenchLine].Pieces[0]] == &State)
		{
			Saved.TrenchLinePoints = TrenchLines[State.TrenchLine].RawPoints;	// die Zeichnung beim ersten Stueck
			Saved.TrenchSectionOwners = TrenchLines[State.TrenchLine].SectionOwner;	// GK-M3
			Saved.TrenchSectionBlocked = TrenchLines[State.TrenchLine].SectionBlocked;
		}
		Saved.Fire = State.Fire;
		Saved.RoomFire = State.RoomFire;	// KA-M10
		Saved.RoomSmoke = State.RoomSmoke;
	}
	OutMinefields.Reset(Minefields.Num());
	for (const FMilMinefieldState& Field : Minefields)
	{
		FMilSavedMinefield& Saved = OutMinefields.AddDefaulted_GetRef();
		Saved.Location = Field.Location;
		Saved.HalfExtent = Field.HalfExtent;
		Saved.Yaw = Field.Yaw;
		Saved.Faction = Field.Faction;
		Saved.DensityPerMeter = Field.DensityPerMeter;
		Saved.Mines = Field.Mines;
		Saved.Damage = Field.Damage;
		Saved.Penetration = Field.Penetration;
		Saved.bAntiPersonnel = Field.bAntiPersonnel;
		Saved.bNaval = Field.bNaval;
		Saved.MinDraftCm = Field.MinDraftCm;
		Saved.MinesTarget = Field.MinesTarget;
		Saved.FullDensityPerMeter = Field.FullDensityPerMeter;
		Saved.RandomSeed = Field.RandomSeed;
		Saved.KnownBy = Field.KnownBy.Array();
		for (const FMilMinefieldState::FLane& Lane : Field.Lanes)
		{
			FMilSavedLane& SavedLane = Saved.Lanes.AddDefaulted_GetRef();
			SavedLane.Start = Lane.Start;
			SavedLane.End = Lane.End;
			SavedLane.HalfWidth = Lane.HalfWidth;
			SavedLane.Progress = Lane.Progress;
		}
	}
	OutIEDs.Reset(IEDs.Num());
	for (const FMilIEDState& IED : IEDs)
	{
		FMilSavedIED& Saved = OutIEDs.AddDefaulted_GetRef();
		Saved.Location = IED.Location;
		Saved.Faction = IED.Faction;
		Saved.Trigger = static_cast<uint8>(IED.Trigger);
		Saved.TriggerRadius = IED.TriggerRadius;
		Saved.BlastDamage = IED.BlastDamage;
		Saved.LethalRadius = IED.LethalRadius;
		Saved.FragRadius = IED.FragRadius;
		Saved.VehicleDamage = IED.VehicleDamage;
		Saved.VehiclePenetration = IED.VehiclePenetration;
		Saved.KnownBy = IED.KnownBy.Array();
		Saved.bActive = IED.bActive;
		Saved.Placer = IED.Placer;
	}
}

void UMilEngineeringSubsystem::RestoreState(const TArray<FMilSavedStructure>& InStructures, const TArray<FMilSavedMinefield>& InMinefields,
	const TArray<FMilSavedIED>& InIEDs)
{
	// Alles Gebaute abraeumen: die Actors der bisherigen Bauwerke und die reinen Datenstaende.
	for (const FMilStructureState& State : Structures)
	{
		if (AActor* Actor = State.Actor.Get())
		{
			Actor->Destroy();
		}
	}
	Structures.Reset();
	StructureGrid.Reset();
	Burning.Reset();	// KG-M6: wird unten aus dem Stand neu aufgebaut (vorher brannte nach dem Laden nichts weiter)
	Tunnels.Reset();	// FW-M6
	Travelers.Reset();
	TrenchLines.Reset();	// K7-4
	TrenchPosts.Reset();	// Kapitel GK (RestoreTrenchState setzt sie danach)
	TrenchAssaults.Reset();
	RestoredLineIndex.Reset();
	TMap<int32, TPair<TArray<FGameplayTag>, TArray<uint8>>> LineOwners;
	TMap<int32, TArray<int32>> LinePieces;
	TMap<int32, TArray<FVector>> LinePoints;
	Minefields.Reset();
	IEDs.Reset();
	BuildTasks.Reset();
	PlaceTasks.Reset();
	ClearTasks.Reset();
	DefuseTasks.Reset();
	Occupants.Reset();
	NavalClearProgress.Reset();

	int32 MissingDefinitions = 0;
	for (const FMilSavedStructure& Saved : InStructures)
	{
		const UMilStructureDefinition* Definition = Cast<UMilStructureDefinition>(Saved.Definition.TryLoad());
		if (!Definition)
		{
			++MissingDefinitions;
			continue;
		}
		// Mit Actor, damit das Bauwerk auch zu sehen ist; der Actor meldet sich selbst an. Er steht wie beim Bauen in halber
		// Hoehe (BeginPlay rechnet den Boden zurueck) - vorher sank jedes geladene Bauwerk um die halbe Hoehe ein (FW-M6).
		const FTransform Transform(FRotator(0.f, Saved.Yaw, 0.f),
			Saved.Location + FVector(0.f, 0.f, FMath::Max(Definition->GetTotalHeight(), 10.f) * 0.5f));
		int32 Index = INDEX_NONE;
		if (AMilStructureActor* Actor = GetWorld() ? GetWorld()->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Transform) : nullptr)
		{
			Actor->Definition = Definition;
			Actor->Faction = Saved.Faction;
			Actor->BuildProgress = Saved.BuildProgress;
			Actor->FinishSpawning(Transform);
			Index = Actor->GetStructureIndex();
		}
		if (Index == INDEX_NONE)
		{
			Index = RegisterStructure(*Definition, Saved.Location, Saved.Yaw, Saved.Faction, Saved.BuildProgress);
		}
		if (!Structures.IsValidIndex(Index))
		{
			continue;
		}
		FMilStructureState& State = Structures[Index];
		State.Health = Saved.Health;
		State.Breaches = Saved.Breaches;
		State.DamageStage = Saved.DamageStage;
		State.StandingFloors = Saved.StandingFloors;
		State.Fire = Saved.Fire;
		State.RoomFire = Saved.RoomFire;	// KA-M10
		State.RoomSmoke = Saved.RoomSmoke;
		State.bDestroyed = Saved.bDestroyed;
		if (State.Fire > 0.f && !State.bDestroyed)
		{
			Burning.AddUnique(Index);
		}
		if (AMilStructureActor* Actor = Cast<AMilStructureActor>(State.Actor.Get()))
		{
			for (const FVector& Breach : State.Breaches)
			{
				Actor->AddBreach(Breach);
			}
			Actor->SetDamageVisual(State.DamageStage);
			State.TrenchVariant = Saved.TrenchVariant;	// FW-M4
		State.Tunnel = Saved.Tunnel;	// FW-M6 (Gruppe; RegisterTunnel vergibt danach neue Indizes)
		SetAttachVariant(Index, Saved.AttachVariant);	// K7-5
		State.CoveredBy = Saved.CoveredBy;
		if (Saved.TrenchLine != INDEX_NONE)
		{
			LinePieces.FindOrAdd(Saved.TrenchLine).Add(Index);	// K7-4
			if (!Saved.TrenchLinePoints.IsEmpty())
			{
				LinePoints.Add(Saved.TrenchLine, Saved.TrenchLinePoints);
				LineOwners.Add(Saved.TrenchLine, { Saved.TrenchSectionOwners, Saved.TrenchSectionBlocked });
			}
		}
			Actor->SetTrenchVariant(State.TrenchVariant);
			if (State.StandingFloors >= 0)
			{
				Actor->SetStandingFloors(State.StandingFloors);
			}
			// Kapitel BR: gesprengte Bruecke - eingestuerzt zeigen, Luecke im Navmesh sperren
			if (State.bDestroyed && IsBridge(State.Definition))
			{
				Actor->SetDestroyedVisual();
				Actor->SetGapBlocked(true);
			}
			else if (State.bDestroyed)
			{
				// ZG-M9: wie beim Zerstoeren (Befund: ein zerstoertes Haus kam ohne Truemmerhaufen und ohne Sperre fuer
				// Fahrzeuge zurueck)
				Actor->SetDestroyedVisual();
				Actor->SetObstacleActive(false);
				if (State.Definition && State.Definition->Floors > 0)
				{
					Actor->SetRubble();
				}
			}
		}
	}
	// K7-4: Grabenlinien aus der gespeicherten Zeichnung wieder anmelden
	for (const TPair<int32, TArray<int32>>& Pair : LinePieces)
	{
		const TArray<FVector>* Points = LinePoints.Find(Pair.Key);
		// Grabenart der Linie: ein gerades Stueck traegt sie; frei gezeichnete Graeben bestehen oft nur aus Eck- und
		// Endstuecken - dann die Grabenart, zu der das Eckstueck gehoert (Spieltest 2026-11-14: solche Linien gingen
		// beim Laden verloren)
		const UMilStructureDefinition* LineDefinition = nullptr;
		for (const int32 s : Pair.Value)
		{
			const UMilStructureDefinition* Def = Structures[s].Definition;
			if (Def && Def->LineCorner)
			{
				LineDefinition = Def;
				break;
			}
			for (const UMilStructureDefinition* Candidate : GetBuildableDefinitions())
			{
				if (!LineDefinition && Def && (Candidate->LineCorner == Def || Candidate->LineEnd == Def))
				{
					LineDefinition = Candidate;
				}
			}
		}
		if (Points && LineDefinition)
		{
			const int32 NewIndex = RegisterTrenchLine(*LineDefinition, *Points, Pair.Value);
			if (TrenchLines.IsValidIndex(NewIndex))
			{
				RestoredLineIndex.Add(Pair.Key, NewIndex);
				// GK-M3: Besitz der Abschnitte (aeltere Staende ohne: wie gebaut)
				const TPair<TArray<FGameplayTag>, TArray<uint8>>* Owners = LineOwners.Find(Pair.Key);
				if (Owners && Owners->Key.Num() == TrenchLines[NewIndex].SectionOwner.Num())
				{
					TrenchLines[NewIndex].SectionOwner = Owners->Key;
					if (Owners->Value.Num() == Owners->Key.Num())
					{
						TrenchLines[NewIndex].SectionBlocked = Owners->Value;
					}
				}
			}
		}
	}
	// K7-5: ueberbaute Grabenstuecke wieder dem Bauwerk darueber zuordnen (nach den Linien)
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		if (Structures[s].TrenchVariant == 1 && Structures.IsValidIndex(Structures[s].CoveredBy))
		{
			ApplyCover(s, Structures[s].CoveredBy);
		}
	}
	// FW-M6: Tunnel aus den Abschnitten (Reihenfolge wie gespeichert); Mundloecher aus dem ersten und letzten Abschnitt
	{
		TMap<int32, TArray<int32>> Groups;
		for (int32 s = 0; s < Structures.Num(); ++s)
		{
			if (Structures[s].Tunnel != INDEX_NONE)
			{
				Groups.FindOrAdd(Structures[s].Tunnel).Add(s);
			}
		}
		Groups.KeySort([](int32 A, int32 B) { return A < B; });
		for (TPair<int32, TArray<int32>>& Group : Groups)
		{
			const TArray<int32>& Sections = Group.Value;
			const FMilStructureState& First = Structures[Sections[0]];
			const FMilStructureState& Last = Structures[Sections.Last()];
			auto Along = [](const FMilStructureState& S) { return FRotator(0.f, S.Yaw - 90.f, 0.f).Vector(); };
			FVector DirA = Sections.Num() > 1 ? (Structures[Sections[1]].Location - First.Location).GetSafeNormal2D() : Along(First);
			FVector DirB = Sections.Num() > 1 ? (Last.Location - Structures[Sections[Sections.Num() - 2]].Location).GetSafeNormal2D() : Along(Last);
			const float HalfA = First.Definition->HalfExtent.Y, HalfB = Last.Definition->HalfExtent.Y;
			for (const int32 Section : Sections)
			{
				Structures[Section].Tunnel = INDEX_NONE;	// RegisterTunnel setzt neu
			}
			RegisterTunnel(Sections, First.Location - DirA * HalfA, Last.Location + DirB * HalfB, First.Faction);
		}
	}
	for (const FMilSavedMinefield& Saved : InMinefields)
	{
		FMilMinefieldState Field;
		Field.Location = Saved.Location;
		Field.HalfExtent = Saved.HalfExtent;
		Field.Yaw = Saved.Yaw;
		Field.Faction = Saved.Faction;
		Field.DensityPerMeter = Saved.DensityPerMeter;
		Field.Mines = Saved.Mines;
		Field.Damage = Saved.Damage;
		Field.Penetration = Saved.Penetration;
		Field.bAntiPersonnel = Saved.bAntiPersonnel;
		Field.bNaval = Saved.bNaval;
		Field.MinDraftCm = Saved.MinDraftCm;
		Field.MinesTarget = Saved.MinesTarget;
		Field.FullDensityPerMeter = Saved.FullDensityPerMeter;
		Field.RandomSeed = Saved.RandomSeed;
		for (const FGameplayTag& Tag : Saved.KnownBy)
		{
			Field.KnownBy.Add(Tag);
		}
		for (const FMilSavedLane& SavedLane : Saved.Lanes)
		{
			FMilMinefieldState::FLane& Lane = Field.Lanes.AddDefaulted_GetRef();
			Lane.Start = SavedLane.Start;
			Lane.End = SavedLane.End;
			Lane.HalfWidth = SavedLane.HalfWidth;
			Lane.Progress = SavedLane.Progress;
		}
		RegisterMinefield(Field);
	}
	for (const FMilSavedIED& Saved : InIEDs)
	{
		FMilIEDState IED;
		IED.Location = Saved.Location;
		IED.Faction = Saved.Faction;
		IED.Trigger = static_cast<EMilIEDTrigger>(Saved.Trigger);
		IED.TriggerRadius = Saved.TriggerRadius;
		IED.BlastDamage = Saved.BlastDamage;
		IED.LethalRadius = Saved.LethalRadius;
		IED.FragRadius = Saved.FragRadius;
		IED.VehicleDamage = Saved.VehicleDamage;
		IED.VehiclePenetration = Saved.VehiclePenetration;
		IED.bActive = Saved.bActive;
		IED.Placer = Saved.Placer;
		for (const FGameplayTag& Tag : Saved.KnownBy)
		{
			IED.KnownBy.Add(Tag);
		}
		RegisterIED(IED);
	}
	UpdateOccupancy();
	UE_LOG(LogMilSim, Log, TEXT("Spielstand: %d Bauwerke, %d Minenfelder, %d Sprengfallen wiederhergestellt%s"),
		Structures.Num(), Minefields.Num(), IEDs.Num(),
		MissingDefinitions > 0 ? *FString::Printf(TEXT(" (%d Bauwerke ohne Definition)"), MissingDefinitions) : TEXT(""));
}

// ---------------------------------------------------------------- FW-M6: Tunnel und Verbindungsgaenge

FVector FMilTunnelState::At(float Distance) const
{
	if (Path.IsEmpty())
	{
		return FVector::ZeroVector;
	}
	const float D = FMath::Clamp(Distance, 0.f, Length());
	int32 k = 1;
	while (k < Arc.Num() - 1 && Arc[k] < D)
	{
		++k;
	}
	if (k >= Path.Num())
	{
		return Path.Last();
	}
	const float Span = FMath::Max(Arc[k] - Arc[k - 1], 1.f);
	return FMath::Lerp(Path[k - 1], Path[k], FMath::Clamp((D - Arc[k - 1]) / Span, 0.f, 1.f));
}

int32 UMilEngineeringSubsystem::FindTunnelEnd(const FVector& Location) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	TArray<FIntPoint> Cells;
	StructureGridCells(Location, FVector2D(400.f), Cells);
	for (const FIntPoint& Cell : Cells)
	{
		const TArray<int32>* InCell = StructureGrid.Find(Cell);
		if (!InCell)
		{
			continue;
		}
		for (const int32 s : *InCell)
		{
			const FMilStructureState& S = Structures[s];
			if (S.bDestroyed || !S.Definition || S.Definition->DigDepth <= 0.f || S.Definition->bTunnel
				|| !(IsTrenchLinePiece(s) ? InTrenchPiece(S, Location, 150.f)
					: MilSim::Structure::Contains(S.Location, S.Yaw, S.Definition->HalfExtent, Location, 150.f)))
			{
				continue;
			}
			const double Distance = FVector::DistSquared2D(S.Location, Location);
			if (Distance < BestDistance)
			{
				Best = s;
				BestDistance = Distance;
			}
		}
	}
	return Best;
}

int32 UMilEngineeringSubsystem::SnapTunnelEnd(FVector& InOutPoint, int32 Exclude) const
{
	// Naechstes Ziel: eingegrabenes Bauwerk (Abstand zum Grundriss, bis 8 m) bzw. Grabenlinie (Abstand zur Grubenwand,
	// bis 6 m); Exclude = Ziel des anderen Endes (dieselbe Linie bzw. dasselbe Bauwerk zaehlt nicht)
	int32 Best = INDEX_NONE;
	float BestDistance = TNumericLimits<float>::Max();
	FVector BestPoint = InOutPoint;
	TArray<FIntPoint> Cells;
	StructureGridCells(InOutPoint, FVector2D(1000.f), Cells);
	TSet<int32> Seen;
	for (const FIntPoint& Cell : Cells)
	{
		const TArray<int32>* InCell = StructureGrid.Find(Cell);
		if (!InCell)
		{
			continue;
		}
		for (const int32 s : *InCell)
		{
			if (Seen.Contains(s))
			{
				continue;
			}
			Seen.Add(s);
			const FMilStructureState& S = Structures[s];
			if (S.bDestroyed || !S.Definition || S.Definition->DigDepth <= 0.f || S.Definition->bTunnel || S.BuildProgress < 1.f
				|| (Exclude != INDEX_NONE && SameTunnelEnd(s, Exclude)))
			{
				continue;
			}
			if (IsTrenchLinePiece(s))
			{
				FTrenchLocal L;
				if (!TrenchLocal(S, InOutPoint, L) || L.S < S.LineS0 - 1.f || L.S > S.LineS1 + 1.f)
				{
					continue;
				}
				const float Distance = FMath::Max(FMath::Abs(L.Lateral) - TrenchLines[S.TrenchLine].Profile.PitHalf, 0.f) + L.Overshoot;
				if (Distance <= 600.f && Distance < BestDistance)
				{
					Best = s;
					BestDistance = Distance;
					BestPoint = FVector(L.Pos, InOutPoint.Z);	// Mundloch auf der Grabenachse
				}
			}
			else if (S.Definition->ObstacleNav != EMilObstacleNav::Trench)
			{
				const FVector Local = FRotator(0.f, -S.Yaw, 0.f).RotateVector((InOutPoint - S.Location) * FVector(1.f, 1.f, 0.f));
				const float Dx = FMath::Max(FMath::Abs(static_cast<float>(Local.X)) - S.Definition->HalfExtent.X, 0.f);
				const float Dy = FMath::Max(FMath::Abs(static_cast<float>(Local.Y)) - S.Definition->HalfExtent.Y, 0.f);
				const float Distance = FMath::Sqrt(Dx * Dx + Dy * Dy);
				if (Distance <= 800.f && Distance < BestDistance)
				{
					Best = s;
					BestDistance = Distance;
					BestPoint = FVector(FVector2D(S.Location), InOutPoint.Z);	// Mitte; der Gang beginnt am Rand
				}
			}
		}
	}
	if (Best == INDEX_NONE)
	{
		const int32 Loose = FindTunnelEnd(InOutPoint);	// lose Grabenstuecke ohne Linie wie bisher
		return Loose != INDEX_NONE && (Exclude == INDEX_NONE || !SameTunnelEnd(Loose, Exclude)) ? Loose : INDEX_NONE;
	}
	InOutPoint = BestPoint;
	return Best;
}

void UMilEngineeringSubsystem::SnapTunnelEnds(TArray<FVector>& InOutPoints) const
{
	if (InOutPoints.Num() >= 2)
	{
		const int32 A = SnapTunnelEnd(InOutPoints[0]);
		SnapTunnelEnd(InOutPoints.Last(), A);
	}
}

bool UMilEngineeringSubsystem::SameTunnelEnd(int32 A, int32 B) const
{
	if (A == B)
	{
		return true;
	}
	return IsTrenchLinePiece(A) && IsTrenchLinePiece(B) && Structures[A].TrenchLine == Structures[B].TrenchLine;
}

FString UMilEngineeringSubsystem::DescribeTunnelLine(TConstArrayView<FVector> Points) const
{
	if (Points.Num() < 2)
	{
		return TEXT("Anfang an einem Bunker, Unterstand oder Graben setzen");
	}
	TArray<FVector> P(Points);
	const int32 A = SnapTunnelEnd(P[0]);
	int32 B = SnapTunnelEnd(P.Last(), A);
	if (A != INDEX_NONE && B == INDEX_NONE)
	{
		FVector Probe = Points.Last();
		B = SnapTunnelEnd(Probe);	// dasselbe Ziel wie der Anfang?
	}
	auto Name = [this](int32 s)
	{
		return !Structures.IsValidIndex(s) ? FString(TEXT("nichts"))
			: IsTrenchLinePiece(s) ? FString::Printf(TEXT("Graben %d"), Structures[s].TrenchLine + 1)
			: Structures[s].Definition->DisplayName.ToString();
	};
	if (A == INDEX_NONE)
	{
		return TEXT("Anfang liegt an keinem Bunker, Unterstand oder Graben");
	}
	if (B == INDEX_NONE)
	{
		return FString::Printf(TEXT("von %s - Ende an einen anderen Graben bzw. ein eingegrabenes Bauwerk ziehen"), *Name(A));
	}
	if (SameTunnelEnd(A, B))
	{
		return FString::Printf(TEXT("beide Enden an %s - der Tunnel braucht zwei verschiedene Ziele"), *Name(A));
	}
	return FString::Printf(TEXT("von %s nach %s, %.0f m - loslassen: bauen"), *Name(A), *Name(B), FVector::Dist2D(P[0], P.Last()) / 100.f);
}

int32 UMilEngineeringSubsystem::RegisterTunnel(const TArray<int32>& Sections, const FVector& MouthA, const FVector& MouthB, const FGameplayTag& Faction)
{
	FMilTunnelState Tunnel;
	Tunnel.Sections = Sections;
	Tunnel.Faction = Faction;
	// GK-M5: dieselben Ziele wie beim Planen (die Mundloecher sind schon eingerastet)
	FVector SnapA = MouthA, SnapB = MouthB;
	Tunnel.EndA = SnapTunnelEnd(SnapA);
	Tunnel.EndB = SnapTunnelEnd(SnapB, Tunnel.EndA);
	Tunnel.Path.Add(MouthA);
	for (const int32 s : Sections)
	{
		Tunnel.Path.Add(Structures[s].Location);
	}
	Tunnel.Path.Add(MouthB);
	Tunnel.Arc.Add(0.f);
	for (int32 k = 1; k < Tunnel.Path.Num(); ++k)
	{
		Tunnel.Arc.Add(Tunnel.Arc.Last() + static_cast<float>(FVector::Dist2D(Tunnel.Path[k - 1], Tunnel.Path[k])));
	}
	const int32 Index = Tunnels.Add(MoveTemp(Tunnel));
	for (const int32 s : Sections)
	{
		Structures[s].Tunnel = Index;
		Tunnels[Index].bCollapsed |= Structures[s].bDestroyed;
	}
	UE_LOG(LogMilSim, Log, TEXT("Tunnel %d: %d Abschnitte, %.0f m, Enden %d und %d"), Index, Sections.Num(), Tunnels[Index].Length() / 100.f,
		Tunnels[Index].EndA, Tunnels[Index].EndB);
	return Index;
}

bool UMilEngineeringSubsystem::IsTunnelOpen(int32 Index) const
{
	if (!Tunnels.IsValidIndex(Index))
	{
		return false;
	}
	const FMilTunnelState& Tunnel = Tunnels[Index];
	if (Tunnel.bCollapsed || Tunnel.Sections.IsEmpty() || !Structures.IsValidIndex(Tunnel.EndA) || !Structures.IsValidIndex(Tunnel.EndB)
		|| Structures[Tunnel.EndA].bDestroyed || Structures[Tunnel.EndB].bDestroyed)
	{
		return false;
	}
	for (const int32 s : Tunnel.Sections)
	{
		if (Structures[s].bDestroyed || Structures[s].BuildProgress < 1.f)
		{
			return false;
		}
	}
	return true;
}

bool UMilEngineeringSubsystem::IsInTunnel(FMilUnitId Unit) const
{
	return Travelers.Contains(Unit);
}

bool UMilEngineeringSubsystem::IsInsideTunnel(FMilUnitId Unit) const
{
	const FTunnelTraveler* Traveler = Travelers.Find(Unit);
	return Traveler && Traveler->bInside;
}

const UMilEngineeringSubsystem::FTunnelTraveler* UMilEngineeringSubsystem::FindTraveler(int32 UnitIndex) const
{
	if (Travelers.IsEmpty() || !UnitSubsystem)
	{
		return nullptr;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	return Store.GetIdentities().IsValidIndex(UnitIndex) ? Travelers.Find(Store.GetIdentities()[UnitIndex].Id) : nullptr;
}

int32 UMilEngineeringSubsystem::StartTunnelTransit(TConstArrayView<FMilUnitId> Units, const FVector& Target, const FGameplayTag& Faction,
	bool bOccupy, TArray<FMilUnitId>* OutSent)
{
	if (Tunnels.IsEmpty())
	{
		return 0;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	// Tunnel mit einem Ende am Ziel (Mundloch nah oder Ziel im Bauwerk am Ende)
	struct FCandidate { int32 Tunnel; bool bForward; };
	TArray<FCandidate> Candidates;
	for (int32 t = 0; t < Tunnels.Num(); ++t)
	{
		const FMilTunnelState& Tunnel = Tunnels[t];
		if (!IsTunnelOpen(t) || (Tunnel.Faction.IsValid() && Faction.IsValid() && Tunnel.Faction != Faction))
		{
			continue;
		}
		// Abstand des Ziels zu jedem Ende (im Bauwerk am Ende = 0); das naehere Ende ist das Ziel des Durchgangs
		auto EndDistance = [&](int32 End, const FVector& Mouth)
		{
			const FMilStructureState& S = Structures[End];
			return MilSim::Structure::Contains(S.Location, S.Yaw, S.Definition->HalfExtent, Target, 300.f) ? 0.f
				: static_cast<float>(FVector::Dist2D(Mouth, Target));
		};
		const float ToB = EndDistance(Tunnel.EndB, Tunnel.Path.Last());
		const float ToA = EndDistance(Tunnel.EndA, Tunnel.Path[0]);
		if (FMath::Min(ToA, ToB) <= TunnelTargetReach && FMath::Abs(ToA - ToB) > 500.f)
		{
			Candidates.Add({ t, ToB < ToA });
		}
	}
	if (Candidates.IsEmpty())
	{
		return 0;
	}
	TMap<int32, TArray<FMilUnitId>> Approach;	// je Tunnel*2+Richtung: zum Mundloch
	int32 Sent = 0;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i == INDEX_NONE || !Store.CanAct(Unit) || CrewSubsystem->IsInVehicle(i) || Travelers.Contains(Unit))
		{
			continue;
		}
		const FVector Location = Store.GetTransforms()[i].Location;
		int32 Best = INDEX_NONE;
		double BestDistance = FMath::Square(static_cast<double>(TunnelReach));
		for (int32 c = 0; c < Candidates.Num(); ++c)
		{
			const FMilTunnelState& Tunnel = Tunnels[Candidates[c].Tunnel];
			const FVector Mouth = Candidates[c].bForward ? Tunnel.Path[0] : Tunnel.Path.Last();
			const FVector Exit = Candidates[c].bForward ? Tunnel.Path.Last() : Tunnel.Path[0];
			const double Distance = FVector::DistSquared2D(Mouth, Location);
			// lohnt nur, wenn der Soldat nicht schon am Ziel steht
			if (Distance < BestDistance && FVector::DistSquared2D(Location, Target) > FVector::DistSquared2D(Exit, Target) + FMath::Square(500.0))
			{
				Best = c;
				BestDistance = Distance;
			}
		}
		if (Best == INDEX_NONE)
		{
			continue;
		}
		FTunnelTraveler& Traveler = Travelers.Add(Unit);
		Traveler.Tunnel = Candidates[Best].Tunnel;
		Traveler.bForward = Candidates[Best].bForward;
		Traveler.Distance = Traveler.bForward ? 0.f : Tunnels[Traveler.Tunnel].Length();
		Traveler.bOccupy = bOccupy;
		Traveler.Target = Target;
		Traveler.Faction = Faction;
		// Besetzer des Bauwerks am Mundloch und wer schon dort steht, gehen gleich hinein
		const FOccupant* Occupant = Occupants.Find(Unit);
		const int32 Start = Traveler.bForward ? Tunnels[Traveler.Tunnel].EndA : Tunnels[Traveler.Tunnel].EndB;
		if ((Occupant && Occupant->Structure == Start) || BestDistance <= FMath::Square(300.0))
		{
			Occupants.Remove(Unit);
			IndoorWalkers.Remove(Unit);
			Traveler.bInside = true;
		}
		else
		{
			Approach.FindOrAdd(Traveler.Tunnel * 2 + (Traveler.bForward ? 1 : 0)).Add(Unit);
		}
		if (OutSent)
		{
			OutSent->Add(Unit);
		}
		++Sent;
	}
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		for (const TPair<int32, TArray<FMilUnitId>>& Pair : Approach)
		{
			const FMilTunnelState& Tunnel = Tunnels[Pair.Key / 2];
			FMilCommandRequest Move;
			Move.IssuerFaction = Faction;
			Move.CommandType = MilSimTags::Command_Move;
			Move.bImmediate = true;	// intern
			Move.Units = Pair.Value;
			Move.TargetLocation = (Pair.Key % 2) ? Tunnel.Path[0] : Tunnel.Path.Last();
			Commands->SubmitRequest(Move);
		}
	}
	if (Sent > 0)
	{
		UE_LOG(LogMilSim, Log, TEXT("Tunnel: %d Soldaten gehen hindurch (%s)"), Sent, bOccupy ? TEXT("besetzen") : TEXT("bewegen"));
	}
	return Sent;
}

void UMilEngineeringSubsystem::UpdateTunnelTravelers(float StepSeconds)
{
	if (Travelers.IsEmpty())
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId> Done;
	TMap<FIntPoint, TArray<FMilUnitId>> Follow;	// (Tunnel*2+Richtung, besetzen) -> am Mundloch angekommen
	TMap<FIntPoint, FVector> FollowTarget;
	TMap<FIntPoint, FGameplayTag> FollowFaction;
	for (TPair<FMilUnitId, FTunnelTraveler>& Pair : Travelers)
	{
		FTunnelTraveler& Traveler = Pair.Value;
		const int32 i = Store.IndexOf(Pair.Key);
		if (i == INDEX_NONE || !Tunnels.IsValidIndex(Traveler.Tunnel) || !MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			Done.Add(Pair.Key);
			continue;
		}
		const FMilTunnelState& Tunnel = Tunnels[Traveler.Tunnel];
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
		if (!Traveler.bInside)
		{
			// Anmarsch zum Mundloch
			Traveler.WaitSeconds += StepSeconds;
			const FVector Mouth = Traveler.bForward ? Tunnel.Path[0] : Tunnel.Path.Last();
			const float Distance = static_cast<float>(FVector::Dist2D(Mouth, Transform.Location));
			const bool bStopped = Traveler.WaitSeconds > 2.f && !Store.GetPaths()[i].HasRemainingWaypoints();
			if (!IsTunnelOpen(Traveler.Tunnel) || Traveler.WaitSeconds > 120.f)
			{
				Done.Add(Pair.Key);
			}
			else if (Distance < 250.f || (bStopped && Distance < 1000.f))
			{
				Traveler.bInside = true;
				Occupants.Remove(Pair.Key);
			}
			continue;
		}
		// im Tunnel: gebueckt entlang des Weges; Ort an der Oberflaeche ueber dem Tunnel (fuer Lage und Zuordnung)
		Traveler.Distance += (Traveler.bForward ? 1.f : -1.f) * TunnelWalkSpeed * StepSeconds;
		const FVector At = Tunnel.At(Traveler.Distance);
		const FVector Ahead = Tunnel.At(Traveler.Distance + (Traveler.bForward ? 50.f : -50.f));
		Transform.Location = At;
		if (!Ahead.Equals(At, 1.f))
		{
			Transform.Yaw = static_cast<float>((Ahead - At).Rotation().Yaw);
		}
		Store.GetPathsMutable()[i].Reset();
		Store.GetMovementsMutable()[i].Velocity = FVector::ZeroVector;
		Store.GetMovementsMutable()[i].DesiredSpeed = 0.f;
		const bool bArrived = Traveler.bForward ? Traveler.Distance >= Tunnel.Length() : Traveler.Distance <= 0.f;
		if (!bArrived)
		{
			continue;
		}
		Done.Add(Pair.Key);
		if (!Traveler.bReturning)
		{
			const FIntPoint Key(Traveler.Tunnel * 2 + (Traveler.bForward ? 1 : 0), Traveler.bOccupy ? 1 : 0);
			Follow.FindOrAdd(Key).Add(Pair.Key);
			FollowTarget.Add(Key, Traveler.Target);
			FollowFaction.Add(Key, Traveler.Faction);
		}
	}
	for (const FMilUnitId Unit : Done)
	{
		Travelers.Remove(Unit);
	}
	// Am anderen Ende: Auftrag fortsetzen (besetzen bzw. weiter zum Ziel)
	UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	for (const TPair<FIntPoint, TArray<FMilUnitId>>& Pair : Follow)
	{
		const FVector Target = FollowTarget[Pair.Key];
		const FGameplayTag Faction = FollowFaction[Pair.Key];
		if (Pair.Key.Y)
		{
			StartOccupy(Pair.Value, Target, Faction);
		}
		else if (Commands)
		{
			FMilCommandRequest Move;
			Move.IssuerFaction = Faction;
			Move.CommandType = MilSimTags::Command_Move;
			Move.bImmediate = true;
			Move.Units = Pair.Value;
			Move.TargetLocation = Target;
			Commands->SubmitRequest(Move);
		}
		UE_LOG(LogMilSim, Log, TEXT("Tunnel %d: %d Soldaten am anderen Ende"), Pair.Key.X / 2, Pair.Value.Num());
	}
}

void UMilEngineeringSubsystem::OnTunnelSectionDestroyed(int32 Section)
{
	const int32 Index = Structures[Section].Tunnel;
	if (!Tunnels.IsValidIndex(Index))
	{
		return;
	}
	FMilTunnelState& Tunnel = Tunnels[Index];
	Tunnel.bCollapsed = true;
	const int32 k = Tunnel.Sections.Find(Section);
	const float Collapse = Tunnel.Arc.IsValidIndex(k + 1) ? Tunnel.Arc[k + 1] : 0.f;	// Path[k+1] = Mitte des Abschnitts
	const float Half = Structures[Section].Definition ? Structures[Section].Definition->HalfExtent.Y : 150.f;
	int32 Buried = 0, Turned = 0;
	for (TPair<FMilUnitId, FTunnelTraveler>& Pair : Travelers)
	{
		FTunnelTraveler& Traveler = Pair.Value;
		if (Traveler.Tunnel != Index || !Traveler.bInside)
		{
			continue;
		}
		if (FMath::Abs(Traveler.Distance - Collapse) <= Half + 50.f)
		{
			const int32 i = UnitSubsystem->GetStore().IndexOf(Pair.Key);
			if (i != INDEX_NONE)
			{
				UnitSubsystem->ApplyDamage(Pair.Key, UnitSubsystem->GetStore().GetHealth()[i].MaxHealth * TunnelBuryFraction);
				++Buried;
			}
		}
		// Wer auf den Einsturz zugeht, kehrt um; wer ihn hinter sich hat, geht weiter
		const bool bTowards = Traveler.bForward ? Traveler.Distance < Collapse : Traveler.Distance > Collapse;
		if (bTowards)
		{
			Traveler.bForward = !Traveler.bForward;
			Traveler.bReturning = true;
			++Turned;
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Tunnel %d eingestuerzt (Abschnitt %d): %d verschuettet, %d kehren um"), Index, Section, Buried, Turned);
}

// FW-M6: tiefer Graben und Bunker vor der Kamera, dazwischen ein fertiger Tunnel
static FAutoConsoleCommandWithWorld GMilFwTunnelCommand(
	TEXT("MilSim.Fw.Tunnel"),
	TEXT("Kapitel FW: tiefen Graben und Bunker 25 m vor die Kamera setzen und mit einem fertigen Tunnel verbinden."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UMilEngineeringSubsystem* Engineering = World ? World->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
		const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Controller ? Controller->GetPawn() : nullptr;
		auto Def = [Engineering](const TCHAR* Tag)
		{
			return Engineering ? Engineering->FindDefinition(FGameplayTag::RequestGameplayTag(*(FString(TEXT("MilSim.Structure.")) + Tag), false)) : nullptr;
		};
		const UMilStructureDefinition* Deep = Def(TEXT("TrenchDeep"));
		const UMilStructureDefinition* Bunker = Def(TEXT("Bunker"));
		const UMilStructureDefinition* Tunnel = Def(TEXT("Tunnel"));
		if (!Deep || !Bunker || !Tunnel || !Pawn)
		{
			UE_LOG(LogMilSim, Warning, TEXT("MilSim.Fw.Tunnel: Definitionen oder Kamera fehlen"));
			return;
		}
		const FGameplayTag Blue = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Faction.Blue"), false);
		const FRotator Yaw(0.f, Pawn->GetActorRotation().Yaw, 0.f);
		const FVector Base = Pawn->GetActorLocation() + Yaw.RotateVector(FVector(2500.f, 0.f, 0.f));
		auto P = [&](float X, float Y) { return Base + Yaw.RotateVector(FVector(X, Y, 0.f)); };
		const TArray<FVector> TrenchLine = { P(0.f, -1200.f), P(0.f, 1200.f) };
		const TArray<FVector> TunnelLine = { P(0.f, 0.f), P(2500.f, 0.f) };
		Engineering->PlaceFinishedLine(*Deep, TrenchLine, Pawn->GetActorLocation(), false, Blue);
		Engineering->PlaceFinishedStructure(*Bunker, P(2500.f, 0.f), Yaw.Yaw, Blue);
		Engineering->PlaceFinishedLine(*Tunnel, TunnelLine, Pawn->GetActorLocation(), false, Blue);
	}));

// ---------------------------------------------------------------- K7-4: Grabennetz

int32 UMilEngineeringSubsystem::RegisterTrenchLine(const UMilStructureDefinition& Definition, TConstArrayView<FVector> RawPoints, const TArray<int32>& Pieces)
{
	using namespace MilSim::TrenchMesh;
	TArray<FVector> P;
	for (const FVector& Point : RawPoints)
	{
		if (P.IsEmpty() || FVector::DistSquared2D(P.Last(), Point) > 1.0)
		{
			P.Add(Point);
		}
	}
	if (P.Num() < 2 || Pieces.IsEmpty())
	{
		return INDEX_NONE;
	}
	// Abzweig (Benutzer 2026-12-01): wie beim Planen an die Wand des vorhandenen Grabens einrasten (die gespeicherte
	// Zeichnung liegt schon dort - das Einrasten aendert sie dann nicht mehr)
	int32 BranchLine[2] = { INDEX_NONE, INDEX_NONE };
	float BranchS[2] = { 0.f, 0.f };
	int32 BranchSide[2] = { 1, 1 };
	if (IsTrenchBranchLine(Definition))
	{
		BranchLine[0] = SnapTrenchBranch(P[0], P[1], &BranchS[0], &BranchSide[0]);
		BranchLine[1] = SnapTrenchBranch(P.Last(), P[P.Num() - 2], &BranchS[1], &BranchSide[1]);
	}
	FMilTrenchLineState State;
	State.RawPoints = P;
	State.Pieces = Pieces;
	TSharedPtr<FLine> Line = MakeShared<FLine>();
	// Enden verlaengert um die Stirnwandstuecke (sie liegen vor dem ersten bzw. hinter dem letzten Zeichenpunkt);
	// am Abzweig gibt es keine
	const float EndLength = Definition.LineEnd ? 2.f * Definition.LineEnd->HalfExtent.Y : 0.f;
	Line->Points = P;
	if (EndLength > 0.f && BranchLine[0] == INDEX_NONE)
	{
		Line->Points.Insert(P[0] - (P[1] - P[0]).GetSafeNormal2D() * EndLength, 0);
	}
	if (EndLength > 0.f && BranchLine[1] == INDEX_NONE)
	{
		Line->Points.Add(P.Last() + (P.Last() - P[P.Num() - 2]).GetSafeNormal2D() * EndLength);
	}
	Line->Finish();
	State.DrawnS0 = BranchLine[0] == INDEX_NONE ? EndLength : 0.f;
	State.DrawnS1 = Line->Length() - (BranchLine[1] == INDEX_NONE ? EndLength : 0.f);
	// Front der Linie aus einem Abschnitt (einheitliche Front, FW-M1)
	// Spieltest 2026-11-14: frei gezeichnete Graeben bestehen fast nur aus Eckstuecken - dann bestimmt das erste Eckstueck
	// die Front (vorher blieb sie ohne geraden Abschnitt immer links der Zeichnung)
	for (const int32 s : Pieces)
	{
		const FMilStructureState& Piece = Structures[s];
		if (Piece.Definition && Piece.Definition != Definition.LineEnd && Piece.Definition != Definition.LineConnector)
		{
			FVector2D Pos, T, F;
			float Scale;
			Line->FrontSign = 1.f;
			Line->Frame(Line->Project(Piece.Location), Pos, T, F, Scale);
			Line->FrontSign = FVector2D::DotProduct(FVector2D(FRotator(0.f, Piece.Yaw, 0.f).Vector()), F) >= 0.f ? 1.f : -1.f;
			break;
		}
	}
	// Querschnitt aus der Grabendefinition (gleich fuer alle Stuecke, damit die Fugen passen)
	State.Profile.Depth = Definition.DigDepth;
	State.Profile.PitHalf = Definition.GetDigHalfExtent().X;
	State.Profile.FrontOuter = Definition.HalfExtent.X;
	State.Profile.FrontHeight = FMath::Max(Definition.Height, 20.f);
	State.Profile.RearOuter = Definition.HalfExtent.X * 0.85f;
	State.Profile.RearHeight = FMath::Max(Definition.Height * 0.6f, 12.f);
	State.Profile.bDeep = Definition.DigDepth >= 140.f;
	// Stuecke nach ihrer Lage auf der Linie ordnen; Grenze zweier Nachbarn in der Mitte ihrer Ueberlappung bzw. Luecke
	struct FItem { int32 Structure; float C; float H; };
	TArray<FItem> Items;
	for (const int32 s : Pieces)
	{
		const FMilStructureState& Piece = Structures[s];
		Items.Add({ s, Line->Project(Piece.Location), Piece.Definition ? static_cast<float>(Piece.Definition->HalfExtent.Y) : 150.f });
	}
	Items.Sort([](const FItem& A, const FItem& B) { return A.C < B.C; });
	State.Line = Line;
	// GK-M3: Abschnitte gehoeren zunaechst der Seite, die den Graben gebaut hat
	State.SectionOwner.Init(Structures[Pieces[0]].Faction, FMath::Max(1, FMath::CeilToInt(Line->Length() / TrenchSectionLength)));
	State.SectionBlocked.Init(0, State.SectionOwner.Num());
	const int32 Index = TrenchLines.Add(State);
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FItem& It = Items[i];
		float S0 = FMath::Max(It.C - It.H, 0.f);
		float S1 = FMath::Min(It.C + It.H, Line->Length());
		if (i > 0)
		{
			const FItem& Prev = Items[i - 1];
			S0 = FMath::Max((Prev.C + Prev.H + It.C - It.H) * 0.5f, It.C - It.H - 30.f);
		}
		if (i + 1 < Items.Num())
		{
			const FItem& Next = Items[i + 1];
			S1 = FMath::Min((It.C + It.H + Next.C - Next.H) * 0.5f, It.C + It.H + 30.f);
		}
		FMilStructureState& Piece = Structures[It.Structure];
		Piece.TrenchLine = Index;
		Piece.LineS0 = S0;
		Piece.LineS1 = S1;
		// GK-M1: im Bauwerksraster auch dort, wohin das Stueck entlang der Linie reicht (Knicke, Gehrung)
		for (const float S : { S0, (S0 + S1) * 0.5f, S1 })
		{
			FVector2D Pos, T, F;
			float Scale;
			Line->Frame(S, Pos, T, F, Scale);
			TArray<FIntPoint> Cells;
			StructureGridCells(FVector(Pos, 0.f), FVector2D(State.Profile.FrontOuter + 50.f), Cells);
			for (const FIntPoint& Cell : Cells)
			{
				StructureGrid.FindOrAdd(Cell).AddUnique(It.Structure);
			}
		}
		if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Piece.Actor.Get()))
		{
			FMilTrenchSlice Slice;
			Slice.Line = Line;
			Slice.Profile = TrenchLines[Index].Profile;
			Slice.S0 = S0;
			Slice.S1 = S1;
			Slice.SCenter = It.C;
			const bool bEndPiece = Piece.Definition && Piece.Definition == Definition.LineEnd;
			Slice.bEnd0 = bEndPiece && i == 0;
			Slice.bEnd1 = bEndPiece && i + 1 == Items.Num();
			Actor->SetTrenchSlice(Slice);
		}
	}
	// Abzweig: Oeffnung in der Wand des vorhandenen Grabens, dessen Stuecke dort neu zeichnen
	for (int32 e = 0; e < 2; ++e)
	{
		if (!TrenchLines.IsValidIndex(BranchLine[e]) || !TrenchLines[BranchLine[e]].Line.IsValid())
		{
			continue;
		}
		FMilTrenchLineState& Other = TrenchLines[BranchLine[e]];
		FOpening Opening;
		Opening.S = BranchS[e];
		Opening.Side = BranchSide[e];
		Opening.Half = TrenchLines[Index].Profile.PitHalf + 8.f;
		Other.Line->Branches.Add(Opening);
		for (const int32 s : Other.Pieces)
		{
			const FMilStructureState& Piece = Structures[s];
			if (Piece.LineS1 > Opening.S - Opening.Half && Piece.LineS0 < Opening.S + Opening.Half)
			{
				if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Piece.Actor.Get()))
				{
					Actor->RefreshTrenchSlice();
				}
			}
		}
		UE_LOG(LogMilSim, Log, TEXT("Grabenlinie %d zweigt %s von Linie %d ab (%.1f m, %s)"), Index, e == 0 ? TEXT("am Anfang") : TEXT("am Ende"),
			BranchLine[e], Opening.S / 100.f, Opening.Side > 0 ? TEXT("vorn") : TEXT("hinten"));
	}
	UE_LOG(LogMilSim, Log, TEXT("Grabenlinie %d: %d Stuecke, %.0f m, Front %+.0f"), Index, Items.Num(), Line->Length() / 100.f, Line->FrontSign);
	return Index;
}

int32 UMilEngineeringSubsystem::SnapTrenchBranch(FVector& End, const FVector& Toward, float* OutS, int32* OutSide, int32 ExcludeLine) const
{
	using namespace MilSim::TrenchMesh;
	int32 Best = INDEX_NONE;
	float BestDistance = BranchSnapCm;
	float BestS = 0.f;
	FVector2D BestPos = FVector2D::ZeroVector, BestFront = FVector2D::ZeroVector;
	for (int32 l = 0; l < TrenchLines.Num(); ++l)
	{
		const FMilTrenchLineState& State = TrenchLines[l];
		if (l == ExcludeLine || !State.Line.IsValid())
		{
			continue;
		}
		const FLine& Line = *State.Line;
		const float S = Line.Project(End);
		// nur zwischen den Stirnwaenden (am Ende waere es eine Verlaengerung durch die Stirnwand)
		const float Margin = State.Profile.PitHalf + 30.f;
		if (S < State.DrawnS0 + Margin || S > State.DrawnS1 - Margin)
		{
			continue;
		}
		FVector2D Pos, Tangent, Front;
		float Scale = 1.f;
		Line.Frame(S, Pos, Tangent, Front, Scale);
		const float Distance = static_cast<float>(FVector2D::Distance(Pos, FVector2D(End)));
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = l;
			BestS = S;
			BestPos = Pos;
			BestFront = Front.GetSafeNormal();
		}
	}
	if (Best == INDEX_NONE)
	{
		return INDEX_NONE;
	}
	// Seite: wohin die Zeichnung vom Graben weg fuehrt; laeuft sie nur am Graben entlang, ist es kein Abzweig
	const float Lateral = static_cast<float>(FVector2D::DotProduct(FVector2D(Toward) - BestPos, BestFront));
	const float Wall = TrenchLines[Best].Profile.PitHalf;
	if (FMath::Abs(Lateral) < Wall + 100.f)
	{
		return INDEX_NONE;
	}
	const int32 Side = Lateral >= 0.f ? 1 : -1;
	End = FVector(BestPos + BestFront * (Side * Wall), End.Z);
	if (OutS) { *OutS = BestS; }
	if (OutSide) { *OutSide = Side; }
	return Best;
}

// ---------------------------------------------------------------- GK-M1: Graben als Bauwerk

bool UMilEngineeringSubsystem::TrenchLocal(const FMilStructureState& Piece, const FVector& Point, FTrenchLocal& Out) const
{
	if (!TrenchLines.IsValidIndex(Piece.TrenchLine) || !TrenchLines[Piece.TrenchLine].Line.IsValid())
	{
		return false;
	}
	const MilSim::TrenchMesh::FLine& Line = *TrenchLines[Piece.TrenchLine].Line;
	Out.S = Line.Project(Point);
	float Scale = 1.f;
	Line.Frame(Out.S, Out.Pos, Out.Tangent, Out.Front, Scale);
	const FVector2D Delta = FVector2D(Point) - Out.Pos;
	const bool bAtEnd = Out.S <= 0.5f || Out.S >= Line.Length() - 0.5f;
	if (bAtEnd)
	{
		// Am Linienende: quer ueber die Front, laengs ueber das Ende hinaus
		Out.Lateral = static_cast<float>(FVector2D::DotProduct(Delta, Out.Front.GetSafeNormal()));
		Out.Overshoot = FMath::Abs(static_cast<float>(FVector2D::DotProduct(Delta, Out.Tangent.GetSafeNormal())));
	}
	else
	{
		// Innen ist der naechste Linienpunkt der Fusspunkt - sein Abstand ist der Abstand zur Achse (auch am Knick)
		const float Distance = static_cast<float>(Delta.Size());
		Out.Lateral = FVector2D::DotProduct(Delta, Out.Front) >= 0.0 ? Distance : -Distance;
		Out.Overshoot = 0.f;
	}
	Out.Front = Out.Front.GetSafeNormal();
	return true;
}

bool UMilEngineeringSubsystem::InTrenchPiece(const FMilStructureState& Piece, const FVector& Point, float Margin) const
{
	FTrenchLocal L;
	if (!TrenchLocal(Piece, Point, L))
	{
		return false;
	}
	const MilSim::TrenchMesh::FProfile& Profile = TrenchLines[Piece.TrenchLine].Profile;
	const float Wall = L.Lateral >= 0.f ? Profile.FrontOuter : Profile.RearOuter;
	return L.S >= Piece.LineS0 - 1.f && L.S <= Piece.LineS1 + 1.f && FMath::Abs(L.Lateral) <= Wall + Margin && L.Overshoot <= Margin;
}

float UMilEngineeringSubsystem::TrenchLineFloorDrop(const FMilStructureState& Piece, const FVector& Point) const
{
	FTrenchLocal L;
	if (!TrenchLocal(Piece, Point, L) || L.S < Piece.LineS0 - 1.f || L.S > Piece.LineS1 + 1.f)
	{
		return 0.f;
	}
	const MilSim::TrenchMesh::FProfile& Profile = TrenchLines[Piece.TrenchLine].Profile;
	// wie MilSim::Structure::FloorDrop: voll bis 15 cm vor der Wand, dann ueber 35 cm auslaufend; am Linienende 40 cm
	const float Across = FMath::Clamp((Profile.PitHalf + 20.f - FMath::Abs(L.Lateral)) / 35.f, 0.f, 1.f);
	const float Along = FMath::Clamp(1.f - L.Overshoot / 40.f, 0.f, 1.f);
	return Profile.Depth * FMath::Min(Across, Along);
}

int32 UMilEngineeringSubsystem::TrenchPieceAtS(int32 Line, float S) const
{
	if (!TrenchLines.IsValidIndex(Line))
	{
		return INDEX_NONE;
	}
	for (const int32 p : TrenchLines[Line].Pieces)
	{
		const FMilStructureState& Piece = Structures[p];
		if (Piece.TrenchLine == Line && S >= Piece.LineS0 && S <= Piece.LineS1)
		{
			return Piece.Definition && !Piece.bDestroyed && Piece.BuildProgress >= 1.f && Piece.TrenchVariant != 1 ? p : INDEX_NONE;
		}
	}
	return INDEX_NONE;
}

int32 UMilEngineeringSubsystem::FindTrenchPieceAt(const FVector& Location, float Margin, bool bSkipCovered) const
{
	TArray<FIntPoint> Cells;
	StructureGridCells(Location, FVector2D(Margin + 200.f), Cells);
	int32 Best = INDEX_NONE;
	float BestLateral = TNumericLimits<float>::Max();
	for (const FIntPoint& Cell : Cells)
	{
		const TArray<int32>* InCell = StructureGrid.Find(Cell);
		if (!InCell)
		{
			continue;
		}
		for (const int32 s : *InCell)
		{
			const FMilStructureState& Piece = Structures[s];
			FTrenchLocal L;
			if (!Piece.Definition || Piece.bDestroyed || Piece.BuildProgress < 1.f || Piece.Definition->DigDepth <= 0.f || !IsTrenchLinePiece(s)
				|| (bSkipCovered && Piece.TrenchVariant == 1)
				|| !InTrenchPiece(Piece, Location, Margin) || !TrenchLocal(Piece, Location, L))
			{
				continue;
			}
			if (FMath::Abs(L.Lateral) < BestLateral)
			{
				BestLateral = FMath::Abs(L.Lateral);
				Best = s;
			}
		}
	}
	return Best;
}

int32 UMilEngineeringSubsystem::StartOccupyTrench(TConstArrayView<FMilUnitId> Units, int32 PieceIndex, const FVector& Location,
	const FGameplayTag& Faction, FString* OutReason, float ExcludeS0, float ExcludeS1)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Graben besetzen: %s"), Reason); return 0; };
	if (!IsTrenchLinePiece(PieceIndex))
	{
		return Fail(TEXT("kein Graben am Ziel"));
	}
	const FMilStructureState& Clicked = Structures[PieceIndex];
	if (IsEnemyTrench(PieceIndex, Location, Faction))
	{
		return StartTrenchAssault(Units, PieceIndex, Location, Faction, OutReason);	// GK-M3
	}
	const int32 LineIndex = Clicked.TrenchLine;
	const FMilTrenchLineState& LineState = TrenchLines[LineIndex];
	const MilSim::TrenchMesh::FLine& Line = *LineState.Line;
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Soldiers;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.CanAct(Unit) && !CrewSubsystem->IsInVehicle(i))
		{
			Soldiers.Add(Unit);
		}
	}
	if (Soldiers.IsEmpty())
	{
		return Fail(TEXT("keine Soldaten zu Fuss"));
	}
	LeaveBuildings(Soldiers);	// aus Gebaeude bzw. anderem Grabenplatz heraus
	// Belegte Plaetze dieser Linie (andere Soldaten)
	TArray<float> Taken;
	for (const TPair<FMilUnitId, FTrenchPost>& Pair : TrenchPosts)
	{
		if (Pair.Value.Line == LineIndex)
		{
			Taken.Add(Pair.Value.S);
		}
	}
	auto Free = [&](float S)
	{
		const FGameplayTag Owner = GetTrenchSectionOwner(LineIndex, S);
		if (S < 60.f || S > Line.Length() - 60.f || TrenchPieceAtS(LineIndex, S) == INDEX_NONE || (Owner.IsValid() && Owner != Faction)
			|| (S >= ExcludeS0 && S <= ExcludeS1))
		{
			return false;
		}
		for (const float T : Taken)
		{
			if (FMath::Abs(T - S) < TrenchPostSpacing * 0.6f)
			{
				return false;
			}
		}
		return true;
	};
	// GK-M4: Plaetze angebauter Kampfstaende und Bunker gehoeren zum Graben - die naechsten zum angeklickten Punkt zuerst
	const float Center = Line.Project(Location);
	struct FPlace { float S; int32 Structure; int32 Slot; };
	TArray<FPlace> Places;
	{
		TArray<TPair<int32, float>> Attached;
		CollectTrenchAttachments(LineIndex, Attached);
		TSet<TPair<int32, int32>> Used;
		for (const TPair<FMilUnitId, FOccupant>& Pair : Occupants)
		{
			Used.Add({ Pair.Value.Structure, Pair.Value.Slot });
		}
		Attached.Sort([Center](const TPair<int32, float>& A, const TPair<int32, float>& B) { return FMath::Abs(A.Value - Center) < FMath::Abs(B.Value - Center); });
		for (const TPair<int32, float>& It : Attached)
		{
			const FMilStructureState& Att = Structures[It.Key];
			if (FMath::Abs(It.Value - Center) > (Soldiers.Num() + 1) * TrenchPostSpacing * 0.5f + Att.Definition->HalfExtent.Y)
			{
				continue;	// zu weit weg fuer diesen Trupp
			}
			for (int32 k = 0; k < Att.Definition->GetSlots().Num(); ++k)
			{
				if (!Used.Contains({ It.Key, k }) && IsSlotUsable(Att, k))
				{
					Places.Add({ It.Value, It.Key, k });
				}
			}
			Taken.Add(It.Value);	// kein Grabenplatz unter bzw. vor dem Bauwerk
		}
	}
	if (Places.Num() > Soldiers.Num())
	{
		Places.SetNum(Soldiers.Num());
	}
	// Grabenplaetze um den angeklickten Punkt, abwechselnd nach beiden Seiten
	TArray<float> Posts;
	for (int32 k = 0; Places.Num() + Posts.Num() < Soldiers.Num() && k * TrenchPostSpacing <= Line.Length() * 2.f + TrenchPostSpacing; ++k)
	{
		const int32 Step = (k + 1) / 2;
		const float S = Center + (k % 2 == 1 ? Step : -Step) * TrenchPostSpacing;
		if (Free(S))
		{
			Posts.Add(S);
			Taken.Add(S);
		}
	}
	for (const float S : Posts)
	{
		Places.Add({ S, INDEX_NONE, INDEX_NONE });
	}
	if (Places.IsEmpty())
	{
		return Fail(TEXT("keine freien Plaetze im Graben"));
	}
	// Reihenfolge wie sie stehen: der linke Soldat an den linken Platz - so kreuzt keiner den anderen
	Places.StableSort([](const FPlace& A, const FPlace& B) { return A.S < B.S; });
	TArray<TPair<float, FMilUnitId>> Order;
	for (const FMilUnitId Unit : Soldiers)
	{
		Order.Add({ Line.Project(Store.FindTransform(Unit)->Location), Unit });
	}
	Order.Sort([](const TPair<float, FMilUnitId>& A, const TPair<float, FMilUnitId>& B) { return A.Key < B.Key; });
	// Mehr Soldaten als Plaetze: die mittleren bekommen einen Platz, die aeusseren bleiben, wo sie sind
	const int32 Count = FMath::Min(Places.Num(), Order.Num());
	const int32 Skip = (Order.Num() - Count) / 2;
	UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>();
	for (int32 n = 0; n < Count; ++n)
	{
		const FMilUnitId Unit = Order[Skip + n].Value;
		if (Places[n].Structure != INDEX_NONE)
		{
			AssignOccupant(Unit, Places[n].Structure, Places[n].Slot, Faction);	// GK-M4: Kampfstand bzw. Bunker am Graben
			continue;
		}
		FTrenchPost& Post = TrenchPosts.Add(Unit);
		Post.Line = LineIndex;
		Post.S = Places[n].S;
		// GK-M2: Platzart nach Rolle - MG und Panzerabwehr an MG-Plaetze, Fuehrer und Funker beobachten
		{
			static const FGameplayTag MachineGunner = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.MachineGunner"), false);
			static const FGameplayTag AntiTank = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.AntiTank"), false);
			static const FGameplayTag Leader = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.Leader"), false);
			static const FGameplayTag Radio = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Role.Radio"), false);
			const FGameplayTag& Role = Store.FindIdentity(Unit)->Role;
			Post.Kind = Role == MachineGunner || Role == AntiTank ? EMilTrenchPost::MG : Role == Leader || Role == Radio ? EMilTrenchPost::Observer
				: EMilTrenchPost::FireStep;
		}
		PlaceTrenchPost(Post);
		if (Post.Location.Z == 0.0)
		{
			Post.Location.Z = Location.Z;
		}
		if (Commands)
		{
			// Jeder zu seinem Platz (intern ohne Befehlsverzug); Blick zur Front nach der Ankunft
			FMilCommandRequest Move;
			Move.IssuerFaction = Faction;
			Move.CommandType = MilSimTags::Command_Move;
			Move.bImmediate = true;
			Move.Units = { Unit };
			Move.TargetLocation = Post.Location;
			Move.bHasTargetYaw = true;
			Move.TargetYaw = Post.Yaw;
			Post.Approach = Commands->SubmitRequest(Move).CommandId;
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Graben besetzen: Linie %d, %d Soldaten auf %.0f m (Platz bei %.0f m)"), LineIndex, Count,
		(Places.Last().S - Places[0].S) / 100.f, Center / 100.f);
	return Count;
}

void UMilEngineeringSubsystem::CollectTrenchAttachments(int32 LineIndex, TArray<TPair<int32, float>>& Out) const
{
	Out.Reset();
	if (!TrenchLines.IsValidIndex(LineIndex) || TrenchLines[LineIndex].Pieces.IsEmpty())
	{
		return;
	}
	const FMilTrenchLineState& LineState = TrenchLines[LineIndex];
	const FMilStructureState& Any = Structures[LineState.Pieces[0]];
	for (int32 s = 0; s < Structures.Num(); ++s)
	{
		const FMilStructureState& S = Structures[s];
		if (!S.Definition || S.bDestroyed || S.BuildProgress < 1.f || S.AttachVariant == 0 || !S.Definition->bTrenchAttach
			|| !IsOccupiable(*S.Definition))
		{
			continue;
		}
		FTrenchLocal L;
		if (TrenchLocal(Any, S.Location, L) && L.Overshoot <= 100.f
			&& FMath::Abs(L.Lateral) <= LineState.Profile.FrontOuter + S.Definition->HalfExtent.X * 2.f + 150.f)
		{
			Out.Add({ s, L.S });
		}
	}
}

bool UMilEngineeringSubsystem::AssignOccupant(FMilUnitId Unit, int32 StructureIndex, int32 Slot, const FGameplayTag& Faction)
{
	if (!Structures.IsValidIndex(StructureIndex) || !Structures[StructureIndex].Definition)
	{
		return false;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilUnitTransform* Transform = Store.FindTransform(Unit);
	if (!Transform)
	{
		return false;
	}
	FOccupant& Occupant = Occupants.Add(Unit);
	Occupant.Structure = StructureIndex;
	Occupant.Slot = Slot;
	if (UMilCommandSubsystem* Commands = GetWorld()->GetSubsystem<UMilCommandSubsystem>())
	{
		FMilCommandRequest Move;
		Move.IssuerFaction = Faction;
		Move.CommandType = MilSimTags::Command_Move;
		Move.bImmediate = true;
		Move.Units = { Unit };
		Move.TargetLocation = NearestEntrance(Structures[StructureIndex], Transform->Location);
		Occupant.Approach = Commands->SubmitRequest(Move).CommandId;
	}
	return true;
}

void UMilEngineeringSubsystem::UpdateTrenchPosts(TArray<FMilFireArc>& InOutFireArcs)
{
	if (TrenchPosts.IsEmpty())
	{
		return;
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId> Lost, Arrived;
	for (TPair<FMilUnitId, FTrenchPost>& Pair : TrenchPosts)
	{
		FTrenchPost& Post = Pair.Value;
		const int32 i = Store.IndexOf(Pair.Key);
		if (i == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[i]) || !TrenchLines.IsValidIndex(Post.Line)
			|| CrewSubsystem->IsInVehicle(i))
		{
			Lost.Add(Pair.Key);
			continue;
		}
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
		const bool bMoving = Store.GetPaths()[i].HasRemainingWaypoints();
		const double Distance = FVector::Dist2D(Transform.Location, Post.Location);
		if (!Post.bArrived)
		{
			Post.WaitSeconds += UpdateSeconds;
			// angekommen bzw. stehengeblieben nahe am Platz (Navmesh-Ende knapp daneben)
			if (!bMoving && (Distance <= 250.0 || (Post.WaitSeconds > 3.f && Distance <= 600.0)))
			{
				Post.bArrived = true;
				Arrived.Add(Pair.Key);
			}
			else if (Post.WaitSeconds > 150.f)
			{
				Lost.Add(Pair.Key);
				continue;
			}
			else
			{
				continue;
			}
		}
		// Platz halten: Schussfeld zur Front, zurueck an den Platz, wenn er verschoben wurde (Formation ist aus)
		// GK-M2: in Deckung kein Schussfeld (feuert nicht), sonst je Platzart
		InOutFireArcs[i] = { Post.Yaw, Post.bCover ? 0.01f : Post.Kind == EMilTrenchPost::MG ? TrenchMGArc
			: Post.Kind == EMilTrenchPost::Observer ? TrenchObserverArc : TrenchPostFireArc };
		if (!bMoving && Distance > 30.0)
		{
			Transform.Location.X = Post.Location.X;
			Transform.Location.Y = Post.Location.Y;
			Transform.Yaw = Post.Yaw;
			Store.GetMovementsMutable()[i].Velocity = FVector::ZeroVector;
			Store.GetMovementsMutable()[i].DesiredSpeed = 0.f;
		}
	}
	UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>();
	if (Formations && !Arrived.IsEmpty())
	{
		Formations->SetDetached(Arrived, true);
	}
	for (const FMilUnitId Unit : Arrived)
	{
		ApplyTrenchPosture(Unit, TrenchPosts[Unit]);
	}
	TArray<FMilUnitId> Release;
	for (const FMilUnitId Unit : Lost)
	{
		if (TrenchPosts[Unit].bArrived)
		{
			Release.Add(Unit);
		}
		TrenchPosts.Remove(Unit);
	}
	if (Formations && !Release.IsEmpty())
	{
		Formations->SetDetached(Release, false);
	}
}

bool UMilEngineeringSubsystem::GetTrenchPost(FMilUnitId Unit, FVector& OutLocation, float& OutYaw, bool* bOutArrived) const
{
	const FTrenchPost* Post = TrenchPosts.Find(Unit);
	if (!Post)
	{
		return false;
	}
	OutLocation = Post->Location;
	OutYaw = Post->Yaw;
	if (bOutArrived)
	{
		*bOutArrived = Post->bArrived;
	}
	return true;
}

int32 UMilEngineeringSubsystem::CountTrenchOccupants(int32 Line, bool bArrivedOnly) const
{
	int32 Count = 0;
	for (const TPair<FMilUnitId, FTrenchPost>& Pair : TrenchPosts)
	{
		Count += Pair.Value.Line == Line && (Pair.Value.bArrived || !bArrivedOnly) ? 1 : 0;
	}
	return Count;
}

// ---------------------------------------------------------------- GK-M2: Stellungsmoeglichkeiten im Graben

void UMilEngineeringSubsystem::PlaceTrenchPost(FTrenchPost& Post) const
{
	if (!TrenchLines.IsValidIndex(Post.Line))
	{
		return;
	}
	const FMilTrenchLineState& LineState = TrenchLines[Post.Line];
	FVector2D Pos, T, F;
	float Scale;
	LineState.Line->Frame(Post.S, Pos, T, F, Scale);
	const FVector2D Front = F.GetSafeNormal() * (Post.bRear ? -1.f : 1.f);
	const float Inset = FMath::Max(LineState.Profile.PitHalf - PitInsetCm, 0.f);
	const int32 p = TrenchPieceAtS(Post.Line, Post.S);
	Post.Location = FVector(Pos + Front * Inset, Structures.IsValidIndex(p) ? Structures[p].Location.Z : Post.Location.Z);
	Post.Yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Front.Y, Front.X)));
}

void UMilEngineeringSubsystem::ApplyTrenchPosture(FMilUnitId Unit, const FTrenchPost& Post)
{
	FMilUnitPosture* Posture = UnitSubsystem->GetStoreMutable().FindPostureMutable(Unit);
	if (!Posture || !TrenchLines.IsValidIndex(Post.Line))
	{
		return;
	}
	// In Deckung liegt (duckt) sich der Soldat; feuerbereit kniet er im flachen Graben bzw. steht im tiefen auf dem Auftritt
	const FGameplayTag Wanted = Post.bCover ? MilSimTags::Posture_Prone
		: TrenchLines[Post.Line].Profile.bDeep ? MilSimTags::Posture_Standing : MilSimTags::Posture_Kneeling;
	Posture->Current = Posture->Target = Wanted;
}

const UMilEngineeringSubsystem::FTrenchPost* UMilEngineeringSubsystem::Store_FindPost(int32 UnitIndex) const
{
	if (TrenchPosts.IsEmpty() || !UnitSubsystem->GetStore().GetIdentities().IsValidIndex(UnitIndex))
	{
		return nullptr;
	}
	return TrenchPosts.Find(UnitSubsystem->GetStore().GetIdentities()[UnitIndex].Id);
}

int32 UMilEngineeringSubsystem::SetTrenchCover(TConstArrayView<FMilUnitId> Units, bool bCover)
{
	int32 Count = 0;
	for (const FMilUnitId Unit : Units)
	{
		if (FTrenchPost* Post = TrenchPosts.Find(Unit))
		{
			Post->bCover = bCover;
			if (Post->bArrived)
			{
				ApplyTrenchPosture(Unit, *Post);
			}
			++Count;
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Graben: %d Soldaten %s"), Count, bCover ? TEXT("in Deckung") : TEXT("feuerbereit"));
	return Count;
}

int32 UMilEngineeringSubsystem::ReverseTrenchFront(TConstArrayView<FMilUnitId> Units)
{
	int32 Count = 0;
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const FMilUnitId Unit : Units)
	{
		FTrenchPost* Post = TrenchPosts.Find(Unit);
		if (!Post)
		{
			continue;
		}
		Post->bRear = !Post->bRear;
		PlaceTrenchPost(*Post);
		if (Post->bArrived)
		{
			if (FMilUnitTransform* Transform = Store.FindTransformMutable(Unit))
			{
				Transform->Location.X = Post->Location.X;
				Transform->Location.Y = Post->Location.Y;
				Transform->Yaw = Post->Yaw;
			}
		}
		++Count;
	}
	return Count;
}

bool UMilEngineeringSubsystem::GetTrenchPostState(FMilUnitId Unit, EMilTrenchPost& OutKind, bool& bOutCover, bool& bOutRear) const
{
	const FTrenchPost* Post = TrenchPosts.Find(Unit);
	if (!Post)
	{
		return false;
	}
	OutKind = Post->Kind;
	bOutCover = Post->bCover;
	bOutRear = Post->bRear;
	return true;
}

FString UMilEngineeringSubsystem::DescribeTrenchPost(FMilUnitId Unit) const
{
	const FTrenchPost* Post = TrenchPosts.Find(Unit);
	if (!Post)
	{
		return FString();
	}
	const TCHAR* Kind = Post->Kind == EMilTrenchPost::MG ? TEXT("MG-Platz") : Post->Kind == EMilTrenchPost::Observer ? TEXT("Beobachter")
		: TEXT("Schuetzenauftritt");
	return FString::Printf(TEXT("%s%s%s%s"), Kind, Post->bCover ? TEXT(", in Deckung") : TEXT(", feuerbereit"),
		Post->bRear ? TEXT(", Front nach hinten") : TEXT(""), Post->bArrived ? TEXT("") : TEXT(" (unterwegs)"));
}

// ---------------------------------------------------------------- GK-M3: Grabenkampf abschnittsweise

int32 UMilEngineeringSubsystem::NumSections(int32 Line) const
{
	return TrenchLines.IsValidIndex(Line) ? TrenchLines[Line].SectionOwner.Num() : 0;
}

int32 UMilEngineeringSubsystem::TrenchSectionAt(int32 Line, float S) const
{
	const int32 Count = NumSections(Line);
	return Count > 0 ? FMath::Clamp(FMath::FloorToInt(S / TrenchSectionLength), 0, Count - 1) : INDEX_NONE;
}

FGameplayTag UMilEngineeringSubsystem::GetTrenchSectionOwner(int32 Line, float S) const
{
	const int32 k = TrenchSectionAt(Line, S);
	return k != INDEX_NONE ? TrenchLines[Line].SectionOwner[k] : FGameplayTag();
}

bool UMilEngineeringSubsystem::IsEnemyTrench(int32 Piece, const FVector& Location, const FGameplayTag& Faction) const
{
	if (!IsTrenchLinePiece(Piece))
	{
		return false;
	}
	const int32 Line = Structures[Piece].TrenchLine;
	const FGameplayTag Owner = GetTrenchSectionOwner(Line, TrenchLines[Line].Line->Project(Location));
	return Owner.IsValid() && Owner != Faction;
}

FVector UMilEngineeringSubsystem::SectionPoint(int32 Line, int32 Section) const
{
	const MilSim::TrenchMesh::FLine& L = *TrenchLines[Line].Line;
	const float S = FMath::Clamp((Section + 0.5f) * TrenchSectionLength, 60.f, FMath::Max(L.Length() - 60.f, 60.f));
	FVector2D Pos, T, F;
	float Scale;
	L.Frame(S, Pos, T, F, Scale);
	const int32 p = TrenchPieceAtS(Line, S);
	return FVector(Pos, Structures.IsValidIndex(p) ? Structures[p].Location.Z : Structures[TrenchLines[Line].Pieces[0]].Location.Z);
}

void UMilEngineeringSubsystem::SectionDefenders(int32 Line, int32 Section, const FGameplayTag& Attacker, TArray<int32>& Out) const
{
	Out.Reset();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilTrenchLineState& LineState = TrenchLines[Line];
	const FMilStructureState& Any = Structures[LineState.Pieces[0]];
	const float S0 = Section * TrenchSectionLength, S1 = (Section + 1) * TrenchSectionLength;
	const FVector Center = SectionPoint(Line, Section);
	const UMilSimulationSubsystem* Simulation = GetWorld()->GetSubsystem<UMilSimulationSubsystem>();
	TArray<int32> Candidates;
	if (Simulation && Simulation->GetSpatialGrid().Num() == Store.Num())
	{
		Simulation->GetSpatialGrid().QueryRadius(Center, TrenchSectionLength + LineState.Profile.FrontOuter, Candidates);
	}
	else
	{
		for (int32 i = 0; i < Store.Num(); ++i) { Candidates.Add(i); }
	}
	for (const int32 i : Candidates)
	{
		const FGameplayTag& Faction = Store.GetIdentities()[i].Faction;
		if (!Faction.IsValid() || Faction == Attacker || !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i))
		{
			continue;
		}
		FTrenchLocal L;
		if (TrenchLocal(Any, Store.GetTransforms()[i].Location, L) && L.S >= S0 && L.S < S1 && L.Overshoot <= 100.f
			&& FMath::Abs(L.Lateral) <= LineState.Profile.FrontOuter + 50.f)
		{
			Out.Add(i);
		}
	}
	Out.Sort();
}

int32 UMilEngineeringSubsystem::StartTrenchAssault(TConstArrayView<FMilUnitId> Units, int32 Piece, const FVector& Location,
	const FGameplayTag& Faction, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Grabenkampf: %s"), Reason); return 0; };
	if (!IsTrenchLinePiece(Piece))
	{
		return Fail(TEXT("kein Graben am Ziel"));
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Attackers;
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.CanAct(Unit) && !CrewSubsystem->IsInVehicle(i) && Store.GetIdentities()[i].Faction == Faction)
		{
			Attackers.Add(Unit);
		}
	}
	if (Attackers.IsEmpty())
	{
		return Fail(TEXT("keine Soldaten zu Fuss"));
	}
	LeaveBuildings(Attackers);
	const int32 Line = Structures[Piece].TrenchLine;
	// Wer schon einen Angriff auf diese Linie fuehrt, wird neu eingeteilt
	for (FTrenchAssault& Other : TrenchAssaults)
	{
		Other.Attackers.RemoveAll([&](FMilUnitId U) { return Attackers.Contains(U); });
	}
	TrenchAssaults.RemoveAll([](const FTrenchAssault& A) { return A.Attackers.IsEmpty(); });
	FTrenchAssault& Task = TrenchAssaults.AddDefaulted_GetRef();
	Task.Line = Line;
	Task.Attackers = Attackers;
	Task.Faction = Faction;
	const float S = TrenchLines[Line].Line->Project(Location);
	Task.Section = TrenchSectionAt(Line, S);
	FVector2D Pos, T, F;
	float Scale;
	TrenchLines[Line].Line->Frame(S, Pos, T, F, Scale);
	Task.Entry = FVector(Pos, Location.Z);
	Task.Seed = 7919 + Line * 31 + Task.Section;
	MoveUnitsTo(Attackers, Task.Entry, Faction);
	UE_LOG(LogMilSim, Log, TEXT("Grabenkampf: %d Angreifer auf Graben %d, Einbruch in Abschnitt %d"), Attackers.Num(), Line, Task.Section);
	return Attackers.Num();
}

int32 UMilEngineeringSubsystem::StartTrenchBlock(TConstArrayView<FMilUnitId> Units, FString* OutReason)
{
	// Je Linie: Abschnitt des Angriffs (bzw. naechster gegnerischer Abschnitt) -> einen Abschnitt weiter weg ausweichen
	TMap<int32, TArray<FMilUnitId>> ByLine;
	for (const FMilUnitId Unit : Units)
	{
		if (const FTrenchPost* Post = TrenchPosts.Find(Unit))
		{
			ByLine.FindOrAdd(Post->Line).Add(Unit);
		}
	}
	int32 Moved = 0;
	for (TPair<int32, TArray<FMilUnitId>>& Pair : ByLine)
	{
		const int32 Line = Pair.Key;
		const FMilUnitStore& Store = UnitSubsystem->GetStore();
		const FGameplayTag Own = Store.FindIdentity(Pair.Value[0])->Faction;
		const float MyS = TrenchPosts[Pair.Value[0]].S;
		const int32 Mine = TrenchSectionAt(Line, MyS);
		// Bedrohung: laufender Angriff des Gegners auf die Linie, sonst naechster gegnerischer Abschnitt
		int32 Threat = INDEX_NONE;
		for (const FTrenchAssault& Task : TrenchAssaults)
		{
			if (Task.Line == Line && Task.Faction != Own && (Threat == INDEX_NONE || FMath::Abs(Task.Section - Mine) < FMath::Abs(Threat - Mine)))
			{
				Threat = Task.Section;
			}
		}
		for (int32 k = 0; Threat == INDEX_NONE && k < NumSections(Line); ++k)
		{
			const FGameplayTag& Owner = TrenchLines[Line].SectionOwner[k];
			if (Owner.IsValid() && Owner != Own && (Threat == INDEX_NONE || FMath::Abs(k - Mine) < FMath::Abs(Threat - Mine)))
			{
				Threat = k;
			}
		}
		if (Threat == INDEX_NONE)
		{
			if (OutReason) { *OutReason = TEXT("kein Gegner im Graben - nichts abzuriegeln"); }
			continue;
		}
		// weg vom Angriff; steht der Angriff im eigenen Abschnitt, die Seite mit einem eigenen Nachbarabschnitt
		auto OwnSection = [&](int32 k)
		{
			return k >= 0 && k < NumSections(Line) && (!TrenchLines[Line].SectionOwner[k].IsValid() || TrenchLines[Line].SectionOwner[k] == Own);
		};
		int32 Target = INDEX_NONE;
		if (Mine != Threat)
		{
			Target = OwnSection(Mine + (Mine > Threat ? 1 : -1)) ? Mine + (Mine > Threat ? 1 : -1) : INDEX_NONE;
		}
		else
		{
			Target = OwnSection(Mine + 1) ? Mine + 1 : OwnSection(Mine - 1) ? Mine - 1 : INDEX_NONE;
		}
		if (Target == INDEX_NONE)
		{
			if (OutReason) { *OutReason = TEXT("kein eigener Abschnitt dahinter"); }
			continue;
		}
		// Der aufgegebene Abschnitt bleibt unbesetzt; die Soldaten nehmen Plaetze im naechsten, der gilt als abgeriegelt
		TrenchLines[Line].SectionBlocked[Target] = 1;
		const FVector Point = SectionPoint(Line, Target);
		const int32 Piece = TrenchPieceAtS(Line, TrenchLines[Line].Line->Project(Point));
		const TArray<FMilUnitId> Group = Pair.Value;
		LeaveBuildings(Group);
		Moved += Structures.IsValidIndex(Piece) ? StartOccupyTrench(Group, Piece, Point, Own, nullptr,
			Mine * TrenchSectionLength, (Mine + 1) * TrenchSectionLength) : 0;
		UE_LOG(LogMilSim, Log, TEXT("Graben %d: Abschnitt %d aufgegeben, %d riegeln in Abschnitt %d ab"), Line, Mine, Group.Num(), Target);
	}
	return Moved;
}

void UMilEngineeringSubsystem::UpdateTrenchAssaults()
{
	if (TrenchAssaults.IsEmpty())
	{
		return;
	}
	UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilGrenadeParams& GrenadeParams = GetDefault<UMilSimSettings>()->Grenade;
	const FGameplayTag Player = GetDefault<UMilSimSettings>()->DefaultPlayerFaction;
	for (int32 t = TrenchAssaults.Num() - 1; t >= 0; --t)
	{
		FTrenchAssault& Task = TrenchAssaults[t];
		if (!TrenchLines.IsValidIndex(Task.Line) || !Combat)
		{
			TrenchAssaults.RemoveAt(t);
			continue;
		}
		FMilTrenchLineState& LineState = TrenchLines[Task.Line];
		Task.Attackers.RemoveAll([&](FMilUnitId U) { return !Store.CanAct(U); });
		if (Task.Attackers.IsEmpty())
		{
			UE_LOG(LogMilSim, Log, TEXT("Grabenkampf auf Graben %d gescheitert (keine Angreifer), %d Abschnitte genommen"), Task.Line, Task.Cleared);
			TrenchAssaults.RemoveAt(t);
			continue;
		}
		const FVector Target = Task.bEntered ? SectionPoint(Task.Line, Task.Section) : Task.Entry;
		TArray<int32> Near;
		for (const FMilUnitId U : Task.Attackers)
		{
			const int32 i = Store.IndexOf(U);
			if (FVector::DistSquared2D(Store.GetTransforms()[i].Location, Target) <= FMath::Square(TrenchSectionLength * 0.7f))
			{
				Near.Add(i);
			}
		}
		Task.WaitSeconds += UpdateSeconds;
		if (Near.IsEmpty())
		{
			if (Task.WaitSeconds > 180.f)
			{
				UE_LOG(LogMilSim, Log, TEXT("Grabenkampf auf Graben %d aufgegeben (Angreifer kommen nicht heran)"), Task.Line);
				TrenchAssaults.RemoveAt(t);
			}
			continue;
		}
		if (!Task.bEntered)
		{
			Task.bEntered = true;
			UE_LOG(LogMilSim, Log, TEXT("Grabenkampf: Einbruch in Graben %d, Abschnitt %d (%d Angreifer)"), Task.Line, Task.Section, Near.Num());
		}
		TArray<int32> Defenders;
		SectionDefenders(Task.Line, Task.Section, Task.Faction, Defenders);
		if (Defenders.IsEmpty())
		{
			// Abschnitt genommen: gehoert jetzt den Angreifern; naechster Abschnitt mit Verteidigern
			if (LineState.SectionOwner[Task.Section] != Task.Faction)
			{
				++Task.Cleared;
			}
			LineState.SectionOwner[Task.Section] = Task.Faction;
			LineState.SectionBlocked[Task.Section] = 0;
			auto DefendersFrom = [&](int32 From, int32 Dir)
			{
				int32 Count = 0;
				TArray<int32> Found;
				for (int32 k = From; k >= 0 && k < NumSections(Task.Line); k += Dir)
				{
					SectionDefenders(Task.Line, k, Task.Faction, Found);
					Count += Found.Num();
				}
				return Count;
			};
			int32 Dir = Task.Dir;
			if (Dir == 0 || DefendersFrom(Task.Section + Dir, Dir) == 0)
			{
				const int32 Up = DefendersFrom(Task.Section + 1, 1), Down = DefendersFrom(Task.Section - 1, -1);
				Dir = Up == 0 && Down == 0 ? 0 : Up >= Down ? 1 : -1;
			}
			if (Dir == 0)
			{
				UE_LOG(LogMilSim, Log, TEXT("Grabenkampf: Graben %d genommen (%d Abschnitte), Angreifer besetzen"), Task.Line, Task.Cleared);
				const TArray<FMilUnitId> Attackers = Task.Attackers;
				const FVector Point = SectionPoint(Task.Line, Task.Section);
				const int32 Piece = TrenchPieceAtS(Task.Line, LineState.Line->Project(Point));
				const FGameplayTag Faction = Task.Faction;
				TrenchAssaults.RemoveAt(t);
				if (Structures.IsValidIndex(Piece))
				{
					StartOccupyTrench(Attackers, Piece, Point, Faction);
				}
				continue;
			}
			Task.Dir = Dir;
			Task.Section += Dir;
			Task.bGrenades = false;
			Task.Timer = 0.f;
			Task.WaitSeconds = 0.f;
			MoveUnitsTo(Task.Attackers, SectionPoint(Task.Line, Task.Section), Task.Faction);
			UE_LOG(LogMilSim, Log, TEXT("Grabenkampf: Graben %d, weiter in Abschnitt %d"), Task.Line, Task.Section);
			continue;
		}
		// KI-Verteidiger riegeln ab, wenn sie deutlich unterlegen sind (der Spieler entscheidet selbst: Befehl Abriegeln)
		const FGameplayTag DefenderFaction = Store.GetIdentities()[Defenders[0]].Faction;
		if (DefenderFaction != Player && Defenders.Num() * 2 <= Near.Num() && !Task.bGrenades)
		{
			TArray<FMilUnitId> Posted;
			for (const int32 j : Defenders)
			{
				if (TrenchPosts.Contains(Store.GetIdentities()[j].Id))
				{
					Posted.Add(Store.GetIdentities()[j].Id);
				}
			}
			if (!Posted.IsEmpty() && StartTrenchBlock(Posted) > 0)
			{
				continue;	// der Abschnitt ist geraeumt, im naechsten Takt gehoert er den Angreifern
			}
		}
		FRandomStream Random(Task.Seed);
		if (!Task.bGrenades)
		{
			// Handgranaten in den Abschnitt: je Angreifer vorn (hoechstens drei) eine, Splitter auf einen Verteidiger
			Task.bGrenades = true;
			int32 Thrown = 0;
			for (const int32 i : Near)
			{
				FMilUnitCombat& AttackerCombat = Store.GetCombatMutable()[i];
				if (Thrown >= 3 || AttackerCombat.Grenades <= 0)
				{
					continue;
				}
				--AttackerCombat.Grenades;
				++Thrown;
				const int32 Victim = Defenders[Random.RandRange(0, Defenders.Num() - 1)];
				const float Damage = MilSim::CloseCombat::GrenadeDamage(GrenadeParams, Random.FRandRange(100.f, 400.f), false, false);
				UnitSubsystem->ApplyDamage(Store.GetIdentities()[Victim].Id, Damage);
				Store.GetMoraleMutable()[Victim].Suppression = FMath::Max(Store.GetMorale()[Victim].Suppression, 0.8f);
			}
			UE_LOG(LogMilSim, Log, TEXT("Grabenkampf: %d Handgranaten in Abschnitt %d von Graben %d (%d Verteidiger)"), Thrown, Task.Section, Task.Line, Defenders.Num());
			Task.Timer = 0.f;
			Task.Seed = Random.GetCurrentSeed();
			continue;
		}
		Task.Timer += UpdateSeconds;
		if (Task.Timer < ClearRoundSeconds)
		{
			continue;
		}
		Task.Timer = 0.f;
		// Nahkampfrunde: Angreifer reihum gegen die Verteidiger (Ueberzahl je Verteidiger); im Graben haben die
		// Verteidiger den Vorteil der Traverse, abgeriegelt mehr
		const float Factor = LineState.SectionBlocked[Task.Section] ? TrenchBlockedFactor : TrenchDefenderFactor;
		for (int32 k = 0; k < Near.Num(); ++k)
		{
			const int32 Defender = Defenders[k % Defenders.Num()];
			if (!MilSim::Health::CanAct(Store.GetHealth()[Near[k]]) || !MilSim::Health::CanAct(Store.GetHealth()[Defender]))
			{
				continue;
			}
			Combat->ResolveCloseCombat(Near[k], Defender, FMath::Max(1, Near.Num() / Defenders.Num()), false, Factor);
		}
		Task.Seed = Random.GetCurrentSeed();
	}
}

// ---------------------------------------------------------------- Abrundung GK: KI und Speichern

int32 UMilEngineeringSubsystem::FindOwnTrenchNear(const FVector& Center, float Radius, const FGameplayTag& Faction, FVector& OutPoint) const
{
	int32 Best = INDEX_NONE;
	double BestDistance = TNumericLimits<double>::Max();
	for (int32 Line = 0; Line < TrenchLines.Num(); ++Line)
	{
		const FMilTrenchLineState& LineState = TrenchLines[Line];
		if (!LineState.Line.IsValid() || LineState.Pieces.IsEmpty())
		{
			continue;
		}
		const float S = LineState.Line->Project(Center);
		FVector2D Pos, T, F;
		float Scale;
		LineState.Line->Frame(S, Pos, T, F, Scale);
		const double Distance = FVector2D::Distance(Pos, FVector2D(Center));
		const FGameplayTag Owner = GetTrenchSectionOwner(Line, S);
		const int32 Piece = TrenchPieceAtS(Line, S);
		// frei: weniger Besatzung als Plaetze auf der Linie
		const int32 Capacity = FMath::Max(1, FMath::FloorToInt32(LineState.Line->Length() / TrenchPostSpacing));
		if (Distance > Radius || Distance >= BestDistance || Piece == INDEX_NONE || (Owner.IsValid() && Owner != Faction)
			|| CountTrenchOccupants(Line, false) >= Capacity)
		{
			continue;
		}
		Best = Piece;
		BestDistance = Distance;
		OutPoint = FVector(Pos, Structures[Piece].Location.Z);
	}
	return Best;
}

int32 UMilEngineeringSubsystem::FindEnemyTrenchNear(const FVector& Center, float Radius, const FGameplayTag& Faction, FVector& OutPoint) const
{
	// Grabenplaetze des Gegners im Umkreis: der naechste davon ist das Ziel des Sturms
	int32 Best = INDEX_NONE;
	double BestDistance = FMath::Square(static_cast<double>(Radius));
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (const TPair<FMilUnitId, FTrenchPost>& Pair : TrenchPosts)
	{
		const FMilUnitIdentity* Identity = Store.FindIdentity(Pair.Key);
		if (!Identity || Identity->Faction == Faction || !Store.CanAct(Pair.Key) || !TrenchLines.IsValidIndex(Pair.Value.Line))
		{
			continue;
		}
		const double Distance = FVector::DistSquared2D(Pair.Value.Location, Center);
		const int32 Piece = TrenchPieceAtS(Pair.Value.Line, Pair.Value.S);
		if (Distance < BestDistance && Piece != INDEX_NONE)
		{
			Best = Piece;
			BestDistance = Distance;
			OutPoint = Pair.Value.Location;
		}
	}
	return Best;
}

void UMilEngineeringSubsystem::CaptureTrenchState(TArray<FMilSavedTrenchPost>& OutPosts, TArray<FMilSavedTrenchAssault>& OutAssaults) const
{
	OutPosts.Reset();
	for (const TPair<FMilUnitId, FTrenchPost>& Pair : TrenchPosts)
	{
		FMilSavedTrenchPost& Saved = OutPosts.AddDefaulted_GetRef();
		Saved.Unit = Pair.Key;
		Saved.Line = Pair.Value.Line;
		Saved.S = Pair.Value.S;
		Saved.Kind = static_cast<uint8>(Pair.Value.Kind);
		Saved.bCover = Pair.Value.bCover;
		Saved.bRear = Pair.Value.bRear;
		Saved.bArrived = Pair.Value.bArrived;
	}
	OutAssaults.Reset();
	for (const FTrenchAssault& Task : TrenchAssaults)
	{
		FMilSavedTrenchAssault& Saved = OutAssaults.AddDefaulted_GetRef();
		Saved.Line = Task.Line;
		Saved.Attackers = Task.Attackers;
		Saved.Faction = Task.Faction;
		Saved.Section = Task.Section;
		Saved.Dir = Task.Dir;
		Saved.bEntered = Task.bEntered;
		Saved.Cleared = Task.Cleared;
		Saved.Entry = Task.Entry;
	}
}

void UMilEngineeringSubsystem::RestoreTrenchState(const TArray<FMilSavedTrenchPost>& InPosts, const TArray<FMilSavedTrenchAssault>& InAssaults)
{
	TrenchPosts.Reset();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<FMilUnitId> Arrived;
	for (const FMilSavedTrenchPost& Saved : InPosts)
	{
		const int32* Line = RestoredLineIndex.Find(Saved.Line);
		if (!Line || !TrenchLines.IsValidIndex(*Line) || Store.IndexOf(Saved.Unit) == INDEX_NONE)
		{
			continue;
		}
		FTrenchPost& Post = TrenchPosts.Add(Saved.Unit);
		Post.Line = *Line;
		Post.S = Saved.S;
		Post.Kind = static_cast<EMilTrenchPost>(Saved.Kind);
		Post.bCover = Saved.bCover;
		Post.bRear = Saved.bRear;
		Post.bArrived = Saved.bArrived;
		PlaceTrenchPost(Post);
		if (Post.bArrived)
		{
			Arrived.Add(Saved.Unit);
		}
	}
	if (UMilFormationSubsystem* Formations = GetWorld()->GetSubsystem<UMilFormationSubsystem>(); Formations && !Arrived.IsEmpty())
	{
		Formations->SetDetached(Arrived, true);
	}
	TrenchAssaults.Reset();
	for (const FMilSavedTrenchAssault& Saved : InAssaults)
	{
		const int32* Line = RestoredLineIndex.Find(Saved.Line);
		if (!Line || !TrenchLines.IsValidIndex(*Line))
		{
			continue;
		}
		FTrenchAssault& Task = TrenchAssaults.AddDefaulted_GetRef();
		Task.Line = *Line;
		Task.Attackers = Saved.Attackers;
		Task.Faction = Saved.Faction;
		Task.Section = FMath::Clamp(Saved.Section, 0, FMath::Max(0, NumSections(*Line) - 1));
		Task.Dir = Saved.Dir;
		Task.bEntered = Saved.bEntered;
		Task.Cleared = Saved.Cleared;
		Task.Entry = Saved.Entry;
		Task.Seed = 7919 + *Line * 31 + Task.Section;
	}
}

// ---------------------------------------------------------------- K7-5: Einbau je Grabentiefe

void UMilEngineeringSubsystem::SetAttachVariant(int32 Structure, uint8 Variant)
{
	if (!Structures.IsValidIndex(Structure))
	{
		return;
	}
	Structures[Structure].AttachVariant = Variant;
	if (AMilStructureActor* Actor = Cast<AMilStructureActor>(Structures[Structure].Actor.Get()))
	{
		Actor->SetAttachVariant(Variant);
	}
}

void UMilEngineeringSubsystem::ApplyCover(int32 Piece, int32 Structure)
{
	if (!Structures.IsValidIndex(Piece) || !Structures.IsValidIndex(Structure) || !Structures[Structure].Definition)
	{
		return;
	}
	FMilStructureState& State = Structures[Piece];
	State.CoveredBy = Structure;
	if (!TrenchLines.IsValidIndex(State.TrenchLine))
	{
		return;	// ohne Grabennetz: das Stueck wird wie bisher ganz ausgeblendet
	}
	const FMilStructureState& Over = Structures[Structure];
	const MilSim::TrenchMesh::FLine& Line = *TrenchLines[State.TrenchLine].Line;
	// Das Bauwerk steht quer zur Linie mittig auf ihr (Einbau "hinein", Laengsachse Y entlang des Grabens)
	const float C = Line.Project(Over.Location);
	const float Walls = FMath::Max(Over.Definition->HalfExtent.Y - 20.f, 50.f);		// Grabenwaende enden ausserhalb des Koerpers
	const float Pit = FMath::Max(Over.Definition->GetDigHalfExtent().Y - 2.f, 40.f);	// Grube bis an die Innenkante
	UE_LOG(LogMilSim, Log, TEXT("Ueberbaut: Stueck %d [%.0f, %.0f] unter %s (Mitte %.0f, Waende +-%.0f, Grube +-%.0f)"), Piece, State.LineS0, State.LineS1,
		*Over.Definition->GetName(), C, Walls, Pit);
	if (AMilStructureActor* Actor = Cast<AMilStructureActor>(State.Actor.Get()))
	{
		Actor->SetTrenchCover(C - Walls, C + Walls, C - Pit, C + Pit);
	}
}
