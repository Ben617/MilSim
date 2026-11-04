#include "MilCoverSubsystem.h"
#include "MilCoverBuild.h"
#include "MilCombatSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilTacticalProfile.h"
#include "MilCrewSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilSimSettings.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "NavigationSystem.h"
#include "MilGameplayTags.h"
#include "MilNavigationUtils.h"
#include "MilOrder.h"
#include "MilPosture.h"
#include "MilOrganizationSubsystem.h"
#include "MilSimLODSubsystem.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

static TAutoConsoleVariable<int32> CVarMilCoverEnabled(
	TEXT("MilSim.Cover.Enabled"), 1, TEXT("1 = Soldaten suchen unter Beschuss/im Gefecht selbststaendig Deckung (P4-M7)."));
static TAutoConsoleVariable<int32> CVarMilShowCover(
	TEXT("MilSim.Debug.ShowCover"), 0, TEXT("1 = Deckungspunkte zeichnen (gruen niedrig, blau hoch, rot belegt)."));

bool UMilCoverSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilCoverSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	PointGrid.SetCellSize(2000.f);
}

void UMilCoverSubsystem::Deinitialize()
{
	Points.Reset();
	PendingPoints.Reset();
	PendingProject.Reset();
	Users.Reset();
	ThreatMaps.Reset();
	Super::Deinitialize();
}

int32 UMilCoverSubsystem::GeneratePoints()
{
	Points.Reset();
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!Navigation)
	{
		return 0;
	}
	constexpr float SampleSpacing = 200.f;
	constexpr float Offset = 100.f;
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		const UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
		if (!Mesh || Mesh->Mobility != EComponentMobility::Static || Mesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
		{
			continue;
		}
		const FBox Box = Mesh->Bounds.GetBox();
		const FVector Size = Box.GetSize();
		// Boden (sehr gross, flach) und Kleinkram ausschliessen
		if (Size.X > 10000.f || Size.Y > 10000.f || Size.Z < 50.f)
		{
			continue;
		}
		const EMilCoverHeight Height = Size.Z >= 160.f ? EMilCoverHeight::High : EMilCoverHeight::Low;
		// Vier Seiten abtasten: Punkt Offset vor der Seite, Schutzrichtung zur Seite hin
		struct FSide { FVector Start, End, Outward; };
		const FSide Sides[] = {
			{ FVector(Box.Min.X, Box.Min.Y, 0.f), FVector(Box.Max.X, Box.Min.Y, 0.f), FVector(0.f, -1.f, 0.f) },
			{ FVector(Box.Min.X, Box.Max.Y, 0.f), FVector(Box.Max.X, Box.Max.Y, 0.f), FVector(0.f, 1.f, 0.f) },
			{ FVector(Box.Min.X, Box.Min.Y, 0.f), FVector(Box.Min.X, Box.Max.Y, 0.f), FVector(-1.f, 0.f, 0.f) },
			{ FVector(Box.Max.X, Box.Min.Y, 0.f), FVector(Box.Max.X, Box.Max.Y, 0.f), FVector(1.f, 0.f, 0.f) },
		};
		for (const FSide& Side : Sides)
		{
			const float Length = static_cast<float>(FVector::Dist2D(Side.Start, Side.End));
			const int32 Samples = FMath::Max(1, FMath::FloorToInt32(Length / SampleSpacing));
			for (int32 s = 0; s < Samples; ++s)
			{
				const float T = (s + 0.5f) / Samples;
				const FVector Candidate = FMath::Lerp(Side.Start, Side.End, T) + Side.Outward * Offset + FVector(0.f, 0.f, Box.Min.Z + 50.f);
				FNavLocation Projected;
				if (!Navigation->ProjectPointToNavigation(Candidate, Projected, FVector(60.f, 60.f, 300.f))
					|| FVector::Dist2D(Projected.Location, Candidate) > 60.f)
				{
					continue; // nicht erreichbar (z. B. an ein anderes Hindernis angrenzend)
				}
				FMilCoverPoint& Point = Points.AddDefaulted_GetRef();
				Point.Location = Projected.Location;
				Point.ProtectDirection = -Side.Outward;
				Point.Height = Height;
				// Hindernis im Gelaende: deckt gegen Feuer von jenseits des Hindernisses fast vollstaendig (KA-M3)
				Point.Exposure = MilSim::Cover::WallExposure;
			}
		}
	}
	Points.Append(ExtraPoints); // Bauwerke: Plaetze und Aussenwaende (ENG-M1, KA-M2)
	RebuildGrid();
	bGenerated = true;
	UE_LOG(LogMilSimMovement, Log, TEXT("Deckung: %d Deckungspunkte erzeugt"), Points.Num());
	return Points.Num();
}

void UMilCoverSubsystem::AddPoints(TConstArrayView<FMilCoverPoint> NewPoints, bool bProjectToNavmesh)
{
	PendingPoints.Append(NewPoints.GetData(), NewPoints.Num());
	for (int32 i = 0; i < NewPoints.Num(); ++i)
	{
		PendingProject.Add(bProjectToNavmesh ? 1 : 0);
	}
}

void UMilCoverSubsystem::RebuildGrid()
{
	Reserved.SetNumZeroed(Points.Num());
	TArray<FVector> Locations;
	Locations.Reserve(Points.Num());
	for (const FMilCoverPoint& Point : Points)
	{
		Locations.Add(Point.Location);
	}
	PointGrid.Rebuild(Locations);
}

void UMilCoverSubsystem::FlushPendingPoints()
{
	UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	int32 Dropped = 0;
	TArray<FMilCoverPoint> Accepted;
	Accepted.Reserve(PendingPoints.Num());
	for (int32 i = 0; i < PendingPoints.Num(); ++i)
	{
		FMilCoverPoint Point = PendingPoints[i];
		if (PendingProject.IsValidIndex(i) && PendingProject[i])
		{
			// Gelaendepunkt (Aussenwand): nur gueltig, wenn er auf dem Navmesh liegt - sonst steht er in der
			// Nachbarwand oder im Navmesh-Loch des Gebaeudes
			FNavLocation Projected;
			if (!Navigation || !Navigation->ProjectPointToNavigation(Point.Location, Projected, FVector(60.f, 60.f, 300.f))
				|| FVector::Dist2D(Projected.Location, Point.Location) > 60.f)
			{
				++Dropped;
				continue;
			}
			Point.Location = Projected.Location;
		}
		Accepted.Add(Point);
	}
	PendingPoints.Reset();
	PendingProject.Reset();
	if (Accepted.IsEmpty())
	{
		UE_LOG(LogMilSimMovement, Verbose, TEXT("Deckung: %d Bauwerkspunkte verworfen (nicht erreichbar)"), Dropped);
		return;
	}
	ExtraPoints.Append(Accepted);		// ueberleben eine Neuerzeugung
	Points.Append(Accepted);
	RebuildGrid();
	UE_LOG(LogMilSimMovement, Log, TEXT("Deckung: %d Bauwerkspunkte uebernommen, %d verworfen (jetzt %d)"),
		Accepted.Num(), Dropped, Points.Num());
}

int32 UMilCoverSubsystem::GetCoverPointOf(FMilUnitId Unit) const
{
	const FCoverUse* Use = Users.Find(Unit);
	return Use ? Use->Point : INDEX_NONE;
}

bool UMilCoverSubsystem::IsInCover(FMilUnitId Unit) const
{
	const FCoverUse* Use = Users.Find(Unit);
	return Use && Use->bArrived;
}

void UMilCoverSubsystem::SimulateStep(float StepSeconds)
{
	if (!bGenerated)
	{
		UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		if (!Navigation || Navigation->IsNavigationBuildInProgress())
		{
			return;
		}
		GeneratePoints();
	}
	if (!PendingPoints.IsEmpty())
	{
		FlushPendingPoints();
	}
	// Einschlaege merken (KA-M5). Das Kampfsystem haengt beim Start von der Deckung ab, darum wird der
	// Zuhoerer erst im Lauf gesetzt - nicht als Abhaengigkeit (das waere ein Ring).
	if (!bBlastBound)
	{
		if (UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>())
		{
			Combat->OnExplosion.AddWeakLambda(this, [this](const FVector& Location, float Radius)
				{ RecentBlasts.Emplace(Location, BlastMemorySeconds); });
			bBlastBound = true;
		}
	}
	for (int32 b = RecentBlasts.Num() - 1; b >= 0; --b)
	{
		RecentBlasts[b].Value -= StepSeconds;
		if (RecentBlasts[b].Value <= 0.f)
		{
			RecentBlasts.RemoveAtSwap(b, 1, EAllowShrinking::No);
		}
	}
	// Takt aus dem Schrittzaehler der Simulation (Szenariostart setzt ihn zurueck -> reproduzierbar)
	LocalStep = SimLODSubsystem->GetStepIndex();
	if (LocalStep % DecisionInterval == 0)
	{
		UpdateThreatMaps(StepSeconds * DecisionInterval);
	}
	UpdateUsers(StepSeconds);
	if (CVarMilCoverEnabled.GetValueOnGameThread() != 0 && !Points.IsEmpty())
	{
		SeekCover();
	}

	// Maske je Einheitenindex
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	CoverMask.Init(0, Store.Num());
	for (const TPair<FMilUnitId, FCoverUse>& Pair : Users)
	{
		const int32 Index = Store.IndexOf(Pair.Key);
		if (Index != INDEX_NONE)
		{
			CoverMask[Index] = 1;
		}
	}
}

void UMilCoverSubsystem::UpdateThreatMaps(float Seconds)
{
	// Erkannte Gegner: Ziele eigener Soldaten (Wert 1 je Erkennung, Abklingen 0,5/s)
	for (TPair<FGameplayTag, FMilThreatMap>& Pair : ThreatMaps)
	{
		Pair.Value.Decay(0.5f, Seconds);
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitId Target = Store.GetCombat()[i].Target;
		if (!Target.IsValid() || !MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			continue;
		}
		if (const FMilUnitTransform* TargetTransform = Store.FindTransform(Target))
		{
			ThreatMaps.FindOrAdd(Store.GetIdentities()[i].Faction).Add(TargetTransform->Location, 1.f);
		}
	}
	// Gehoerte Kontakte (P5-M1): ungefaehrer Ort, nur frisch gemeldete; deterministisch nach Fraktion und ID
	if (const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>())
	{
		TArray<FGameplayTag> Factions;
		for (const FMilUnitIdentity& Identity : Store.GetIdentities())
		{
			Factions.AddUnique(Identity.Faction);
		}
		Factions.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.GetTagName().LexicalLess(B.GetTagName()); });
		TArray<const FMilContact*> Sorted;
		for (const FGameplayTag& Faction : Factions)
		{
			const FMilContactList* List = Perception->FindContacts(Faction);
			if (!List)
			{
				continue;
			}
			List->GetSorted(Sorted);
			TArray<const FMilContact*> SortedVehicles;
			List->GetSortedVehicles(SortedVehicles);
			Sorted.Append(SortedVehicles); // Fahrzeuge (P5-M4)
			for (const FMilContact* Contact : Sorted)
			{
				if (!Contact->IsSeen(Perception->GetTime(), UMilPerceptionSubsystem::SeenMemorySeconds)
					&& Perception->GetTime() - Contact->LastHeardTime <= Seconds + 0.01)
				{
					ThreatMaps.FindOrAdd(Faction).Add(Contact->Location, 1.f);
				}
			}
		}
	}
}

void UMilCoverSubsystem::Release(FMilUnitId Unit)
{
	FCoverUse Use;
	if (Users.RemoveAndCopyValue(Unit, Use) && Reserved.IsValidIndex(Use.Point))
	{
		Reserved[Use.Point] = 0;
	}
	if (FMilUnitPath* Path = UnitSubsystem->GetStoreMutable().FindPathMutable(Unit); Path && Path->bFormationRoute)
	{
		Path->Reset();
	}
}

void UMilCoverSubsystem::UpdateUsers(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<FMilUnitId> ToRelease;
	for (TPair<FMilUnitId, FCoverUse>& Pair : Users)
	{
		const int32 Index = Store.IndexOf(Pair.Key);
		if (Index == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[Index]) || CrewSubsystem->IsInVehicle(Index) || CrewSubsystem->IsBoarding(Pair.Key))
		{
			ToRelease.Add(Pair.Key);
			continue;
		}
		FCoverUse& Use = Pair.Value;
		const FMilUnitOrderState& Order = Store.GetOrderStates()[Index];
		// Neuer Befehl mit Marsch -> Deckung verlassen
		if (Order.CurrentCommand != Use.CommandAtEntry && MilSim::Orders::GetTraits(Order.CommandType).bMoves)
		{
			ToRelease.Add(Pair.Key);
			continue;
		}
		// Angekommen: anhalten, hinter niedriger Deckung knien
		FMilUnitPath& Path = Store.GetPathsMutable()[Index];
		const FVector PointLocation = Points[Use.Point].Location;
		if (!Use.bArrived && !Path.HasRemainingWaypoints() && FVector::Dist2D(Store.GetTransforms()[Index].Location, PointLocation) > 60.f)
		{
			// Weg verloren (z. B. Formations-Neuberechnung verwirft Umwege): neu zum Deckungspunkt
			TArray<FVector> Route;
			if (MilSim::Navigation::FindPath(GetWorld(), Store.GetTransforms()[Index].Location, PointLocation, Route, 4.0 * SearchRadius))
			{
				Path.Reset();
				Path.Waypoints = MoveTemp(Route);
				Path.bFormationRoute = true;
				Store.GetMovementsMutable()[Index].DesiredSpeed = Store.GetStats()[Index].FastMoveSpeed;
				Store.GetOrderStatesMutable()[Index].State = MilSimTags::UnitState_Moving;
			}
			else
			{
				ToRelease.Add(Pair.Key);
			}
			continue;
		}
		if (!Use.bArrived && !Path.HasRemainingWaypoints())
		{
			Use.bArrived = true;
			Store.GetOrderStatesMutable()[Index].State = MilSimTags::UnitState_Idle;
			Store.GetMovementsMutable()[Index].Velocity = FVector::ZeroVector;
			if (Points[Use.Point].Height == EMilCoverHeight::Low && Store.GetPostures()[Index].Target == MilSimTags::Posture_Standing)
			{
				MilSim::Posture::Request(Store.GetPosturesMutable()[Index], MilSimTags::Posture_Kneeling, Store.GetStats()[Index]);
			}
		}
		// Ruhe (kein Kontakt, keine Unterdrueckung) -> nach einiger Zeit verlassen
		const bool bThreat = Store.GetMorale()[Index].Suppression > 0.1f || SimLODSubsystem->GetLevel(Index) == EMilSimLOD::High && Store.GetCombat()[Index].Target.IsValid();
		Use.CalmSeconds = bThreat ? 0.f : Use.CalmSeconds + StepSeconds;
		if (Use.CalmSeconds >= CalmSecondsToLeave)
		{
			ToRelease.Add(Pair.Key);
		}
	}
	for (const FMilUnitId Unit : ToRelease)
	{
		Release(Unit);
	}
}

void UMilCoverSubsystem::SeekCover()
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<int32> Candidates;
	FVector Threat_Unused;	// nur fuer die Frage "ist ueberhaupt Gefahr in der Naehe?"
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitIdentity& Identity = Store.GetIdentities()[i];
		// Gestaffelt (1 Hz je Einheit), nur nahe am Gegner, nicht bereits in Deckung
		if ((LocalStep + GetTypeHash(Identity.Id)) % DecisionInterval != 0 || SimLODSubsystem->GetLevel(i) != EMilSimLOD::High
			|| !MilSim::Health::CanAct(Store.GetHealth()[i]) || Users.Contains(Identity.Id) || Store.GetMorale()[i].bBroken
			|| CrewSubsystem->IsInVehicle(i) || CrewSubsystem->IsBoarding(Identity.Id))
		{
			continue;
		}
		const FMilUnitOrderState& Order = Store.GetOrderStates()[i];
		// Kein Marsch mit Befehl (Marschierende behalten ihren Auftrag)
		if (Order.CurrentCommand.IsValid() && Order.State == MilSimTags::UnitState_Moving)
		{
			continue;
		}
		// Deckungspriorität aus dem taktischen Profil (UT-M1): Sie verschiebt die Schwelle, ab der ein Soldat
		// Deckung sucht, und erlaubt bei sehr hoher Priorität die Suche schon vor dem ersten Feindkontakt.
		float Threshold = 0.3f;
		bool bWithoutContact = false;
		if (const UMilTacticalProfile* Profile = OrganizationSubsystem
			? OrganizationSubsystem->GetProfileOfUnit(Identity.Id) : nullptr)
		{
			Threshold = MilSim::Tactical::CoverSuppressionThreshold(Profile->CoverPriority);
			bWithoutContact = MilSim::Tactical::SeeksCoverWithoutContact(Profile->CoverPriority);
		}
		const bool bSuppressed = Store.GetMorale()[i].Suppression > Threshold;
		const bool bContact = Store.GetCombat()[i].Target.IsValid();
		const bool bDangerNear = bWithoutContact && ThreatMaps.Find(Identity.Faction) != nullptr
			&& ThreatMaps[Identity.Faction].ThreatCenter(Store.GetTransforms()[i].Location, ThreatRadius, Threat_Unused);
		if (!bSuppressed && !bContact && !bDangerNear)
		{
			continue;
		}
		// Bedrohung: Schwerpunkt der Gefahrenkarte, sonst eigenes Ziel
		const FVector Location = Store.GetTransforms()[i].Location;
		FVector Threat;
		const FMilThreatMap* Map = ThreatMaps.Find(Identity.Faction);
		if (!(Map && Map->ThreatCenter(Location, ThreatRadius, Threat)))
		{
			const FMilUnitTransform* Target = Store.FindTransform(Store.GetCombat()[i].Target);
			if (!Target)
			{
				continue;
			}
			Threat = Target->Location;
		}
		PointGrid.QueryRadius(Location, SearchRadius, Candidates);
		// Lage des Soldaten (KA-M5): Geschoss und Bauwerk, Auftrag, Sprengwirkung in der Naehe
		MilSim::Cover::FMilCoverChoice Choice;
		if (const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
		{
			Choice.StructureIndex = Engineering->GetStructureOfUnit(i);
			const TConstArrayView<FMilStructureState> Structures = Engineering->GetStructures();
			if (Structures.IsValidIndex(Choice.StructureIndex) && Structures[Choice.StructureIndex].Definition)
			{
				const FMilStructureState& Structure = Structures[Choice.StructureIndex];
				const float FloorHeight = FMath::Max(100.f, Structure.Definition->FloorHeight);
				Choice.Floor = FMath::RoundToInt32((Location.Z - Structure.Location.Z) / FloorHeight);
			}
		}
		const FGameplayTag& CommandType = Order.CommandType;
		Choice.bAttacking = CommandType == MilSimTags::Command_Attack || CommandType == MilSimTags::Command_ClearBuilding;
		for (const TPair<FVector, float>& Blast : RecentBlasts)
		{
			if (FVector::DistSquared(Blast.Key, Location) <= FMath::Square(BlastRadius))
			{
				Choice.bIndirectFire = true;
				break;
			}
		}
		const int32 Best = MilSim::Cover::ChooseCover(Points, Candidates, Reserved, Location, Threat, SearchRadius, Choice);
		if (Best == INDEX_NONE)
		{
			continue;
		}
		TArray<FVector> Route;
		if (!MilSim::Navigation::FindPath(GetWorld(), Location, Points[Best].Location, Route, 4.0 * SearchRadius))
		{
			continue;
		}
		Reserved[Best] = 1;
		FCoverUse& Use = Users.Add(Identity.Id);
		Use.Point = Best;
		Use.CommandAtEntry = Order.CurrentCommand;
		FMilUnitPath& Path = Store.GetPathsMutable()[i];
		Path.Reset();
		Path.Waypoints = MoveTemp(Route);
		Path.bFormationRoute = true; // Ende ist keine "Ankunft" eines Befehls
		Store.GetMovementsMutable()[i].DesiredSpeed = Store.GetStats()[i].FastMoveSpeed;
		Store.GetOrderStatesMutable()[i].State = MilSimTags::UnitState_Moving;
	}
}

void UMilCoverSubsystem::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	if (CVarMilShowCover.GetValueOnGameThread() == 0)
	{
		return;
	}
	for (int32 i = 0; i < Points.Num(); ++i)
	{
		const FColor Color = Reserved[i] ? FColor::Red : Points[i].Height == EMilCoverHeight::High ? FColor::Blue
			: Points[i].Height == EMilCoverHeight::Low ? FColor::Green : FColor::Yellow;
		DrawDebugLine(GetWorld(), Points[i].Location + FVector(0, 0, 20), Points[i].Location + FVector(0, 0, 20) + Points[i].ProtectDirection * 80.f, Color, false, -1.f, 0, 4.f);
	}
#endif
}
