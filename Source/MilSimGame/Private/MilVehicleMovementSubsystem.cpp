#include "MilVehicleMovementSubsystem.h"
#include "MilGroundMarksSubsystem.h"
#include "MilPerception.h"
#include "MilStructure.h"
#include "MilNavAreas.h"
#include "MilSimSettings.h"
#include "MilPerceptionSubsystem.h"
#include "MilAirLift.h"
#include "MilVehicleSystemsSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "Misc/ScopeExit.h"
#include "Engine/World.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilNavigationUtils.h"
#include "MilRouteRefine.h"
#include "MilSimLog.h"
#include "MilSurfaceSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovement.h"
#include "MilGridPath.h"
#include "MilFlight.h"
#include "MilVehicleSubsystem.h"
#include "MilWorldSubsystem.h"
#include "MilScenarioSubsystem.h"
#include "MilReportSubsystem.h"

// Abstand zwischen Landfahrzeugen (Spieltest 2026-11-20) abschaltbar - fuer Messungen der Kosten
static TAutoConsoleVariable<int32> CVarMilVehicleSpacing(TEXT("MilSim.Vehicle.Spacing"), 1,
	TEXT("1 = Landfahrzeuge halten Abstand (Spur voraus, Einfaedeln, Ueberdeckung), 0 = aus (Messung)."));

bool UMilVehicleMovementSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilVehicleMovementSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	SurfaceSubsystem = Collection.InitializeDependency<UMilSurfaceSubsystem>();
}

float UMilVehicleMovementSubsystem::ComputeMobilityFactor(int32 VehicleIndex) const
{
	// Antrieb: ab halber Beschaedigung langsamer (bis 30 %), zerstoert = bewegungsunfaehig
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const UMilVehicleDefinition* Definition = Store.GetDefinitions()[VehicleIndex];
	const int32 Zone = Definition->FindZone(MilSimTags::VehicleZone_Mobility);
	if (Zone == INDEX_NONE)
	{
		return 1.f;
	}
	const float Fraction = Store.GetRuntimes()[VehicleIndex].ZoneHealth[Zone] / FMath::Max(1.f, Definition->Zones[Zone].MaxHealth);
	if (Fraction <= 0.f)
	{
		return 0.f;
	}
	const float Factor = Fraction >= 0.5f ? 1.f : FMath::Lerp(0.3f, 1.f, Fraction / 0.5f);
	// Anhaenger (A-M6): Zuggewicht bremst
	const UMilVehicleSystemsSubsystem* Systems = GetWorld()->GetSubsystem<UMilVehicleSystemsSubsystem>();
	return Systems ? Factor * Systems->GetTowSpeedFactor(Store.GetIdentities()[VehicleIndex].Id) : Factor;
}

bool UMilVehicleMovementSubsystem::CanDriveIndex(int32 VehicleIndex) const
{
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const FMilVehicleState& State = Store.GetStates()[VehicleIndex];
	return !State.bDestroyed && State.Fuel > 0.f && ComputeMobilityFactor(VehicleIndex) > 0.f
		&& (State.bAutonomous || CrewSubsystem->CanDrive(Store.GetIdentities()[VehicleIndex].Id)); // C-M4: Einsatzflugzeug ohne Besatzung
}

bool UMilVehicleMovementSubsystem::CanDrive(FMilVehicleId Vehicle) const
{
	const int32 Index = VehicleSubsystem->GetStore().IndexOf(Vehicle);
	return Index != INDEX_NONE && CanDriveIndex(Index);
}

bool UMilVehicleMovementSubsystem::IsMoving(FMilVehicleId Vehicle) const
{
	const FMilVehicleMotion* Motion = VehicleSubsystem->GetStore().FindMotion(Vehicle);
	return Motion && (Motion->Waypoints.IsValidIndex(Motion->NextWaypoint) || FMath::Abs(Motion->Speed) > 10.f);
}

int32 UMilVehicleMovementSubsystem::ExecuteMove(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target, bool bFast, float BackOffset,
	const FVector* Facing)
{
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	TArray<int32> Indices;
	FVector Centroid = FVector::ZeroVector;
	float Spacing = 0.f;
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const int32 Index = Store.IndexOf(Vehicle);
		if (Index != INDEX_NONE && !Store.GetStates()[Index].bDestroyed && !Indices.Contains(Index))
		{
			Indices.Add(Index);
			Centroid += Store.GetTransforms()[Index].Location;
			Spacing = FMath::Max(Spacing, Store.GetDefinitions()[Index]->Dimensions.Y + 600.f);
		}
	}
	if (Indices.IsEmpty())
	{
		return 0;
	}
	CancelPlacements(Vehicles);
	// Reihenfolge nach Seitenlage (wer rechts steht, faehrt rechts) -> keine Kreuzungen
	Centroid /= Indices.Num();
	FVector Direction = Facing ? *Facing * FVector(1.f, 1.f, 0.f) : (Target - Centroid) * FVector(1.f, 1.f, 0.f);
	Direction = Direction.IsNearlyZero() ? FRotator(0.f, Store.GetTransforms()[Indices[0]].Yaw, 0.f).Vector() : Direction.GetSafeNormal();
	const FVector Right(-Direction.Y, Direction.X, 0.f);
	Indices.Sort([&](int32 A, int32 B)
	{
		const double SA = FVector::DotProduct(Store.GetTransforms()[A].Location - Centroid, Right);
		const double SB = FVector::DotProduct(Store.GetTransforms()[B].Location - Centroid, Right);
		return SA != SB ? SA < SB : A < B;
	});
	for (int32 k = 0; k < Indices.Num(); ++k)
	{
		const int32 Index = Indices[k];
		const FMilVehicleTransform& Transform = Store.GetTransforms()[Index];
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
		Motion.FollowVehicle = FMilVehicleId();
		// Vorgegebene Front: am Ziel darauf ausrichten (Landfahrzeuge; Boote legen an, Luftfahrzeuge landen)
		Motion.bHasFinalYaw = Facing != nullptr && Store.GetDefinitions()[Index]->Category == EMilVehicleCategory::Land;
		Motion.FinalYaw = static_cast<float>(Direction.Rotation().Yaw);
		FVector Goal = Target + Right * ((k - (Indices.Num() - 1) * 0.5f) * Spacing) - Direction * BackOffset;
		FVector Projected;
		if (Store.GetDefinitions()[Index]->Category == EMilVehicleCategory::Land
			&& MilSim::Navigation::ProjectForAgent(GetWorld(), Goal, NavAgentRadius, NavAgentHeight, Projected))
		{
			Goal = Projected;
		}
		Motion.Waypoints.Reset();
		Motion.NextWaypoint = 0;
		Motion.RefinedUpTo = INDEX_NONE;
		Motion.BlockedSeconds = 0.f;
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
		if (Definition->Category == EMilVehicleCategory::Water)
		{
			// Boot (P5-M6): Weg ueber Wasser, Ziel = naechster Wasserpunkt (Anlegen am Ufer)
			if (!FindWaterPath(Transform.Location, Goal, Motion.Waypoints, Definition->Movement.DraftCm))
			{
				UE_LOG(LogMilSim, Log, TEXT("%s: kein Wasserweg zu %s"), *Store.GetIdentities()[Index].Id.ToString(), *Goal.ToCompactString());
				continue;
			}
			Goal = Motion.Waypoints.Last();
		}
		else if (Definition->Category == EMilVehicleCategory::Air)
		{
			// Hubschrauber (P5-M7): gerade Linie, Landeplatz am bzw. nahe dem Ziel
			FVector Landing;
			if (FindLandingZone(Goal, Definition->Flight.LandingRadius, Definition->Flight.MaxGroundDeviation, Store.GetIdentities()[Index].Id, Landing))
			{
				Goal = Landing;
			}
			Motion.Waypoints = { Goal };
		}
		else
		{
			// H2-M1: Strassenvorzug und Flussquerung ueber tragfaehige Bruecken (inkl. bekannter Minenfelder, ENG-M7)
			bool bCoarse = false;
			PlanLandPath(Transform.Location, Goal, Motion.Waypoints, Store.GetIdentities()[Index].Faction, Definition->WeightTons, Definition->Movement.bAmphibious, &bCoarse);
			Motion.RefinedUpTo = bCoarse ? 0 : INDEX_NONE;
		}
		Motion.DesiredSpeed = bFast ? Definition->Movement.MaxSpeed : Definition->Movement.CruiseSpeed;
		Motion.TargetLocation = Goal;
	}
	UE_LOG(LogMilSim, Log, TEXT("Fahrbefehl: %d Fahrzeuge zu %s%s"), Indices.Num(), *Target.ToCompactString(),
		BackOffset > 0.f ? TEXT(" (folgen der Gruppe)") : TEXT(""));
	return Indices.Num();
}

void UMilVehicleMovementSubsystem::OnStructureDestroyed(int32 Structure)
{
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	if (Engineering && Engineering->GetStructures().IsValidIndex(Structure)
		&& UMilEngineeringSubsystem::IsBridge(Engineering->GetStructures()[Structure].Definition))
	{
		// Erst im naechsten Schritt planen: Das Ereignis kommt mitten aus dem Pionierschritt
		PendingBridgeReplans.Add({ Structure, BridgeReplanSeconds });
	}
}

int32 UMilVehicleMovementSubsystem::ReplanAroundBridge(int32 Structure)
{
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	if (!Engineering || !Engineering->GetStructures().IsValidIndex(Structure))
	{
		return 0;
	}
	const FMilStructureState& Bridge = Engineering->GetStructures()[Structure];
	if (!Bridge.bDestroyed || !UMilEngineeringSubsystem::IsBridge(Bridge.Definition))
	{
		return 0;
	}
	auto Crosses = [&Bridge](const FVector& From, TConstArrayView<FVector> Path, int32 First)
	{
		FVector Last = From;
		for (int32 w = First; w < Path.Num(); ++w)
		{
			const int32 Samples = FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(Last, Path[w]) / 200.f), 1, 200);
			for (int32 k = 0; k <= Samples; ++k)
			{
				if (MilSim::Structure::Contains(Bridge.Location, Bridge.Yaw, Bridge.Definition->HalfExtent,
					FMath::Lerp(Last, Path[w], static_cast<float>(k) / Samples), 100.f))
				{
					return true;
				}
			}
			Last = Path[w];
		}
		return false;
	};
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	int32 Still = 0;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[i];
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[i];
		const FVector Location = Store.GetTransforms()[i].Location;
		if (!Definition || Definition->Category != EMilVehicleCategory::Land || Store.GetStates()[i].bDestroyed
			|| !Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) || !Crosses(Location, Motion.Waypoints, Motion.NextWaypoint))
		{
			continue;
		}
		const FVector Goal = Motion.Waypoints.Last();
		TArray<FVector> Path;
		bool bCoarse = false;
		const bool bFound = PlanLandPath(Location, Goal, Path, Store.GetIdentities()[i].Faction, Definition->WeightTons,
			Definition->Movement.bAmphibious, &bCoarse) && !Path.IsEmpty();
		if (bFound && !Crosses(Location, Path, 0))
		{
			Motion.Waypoints = MoveTemp(Path);
			Motion.NextWaypoint = 0;
			Motion.RefinedUpTo = bCoarse ? 0 : INDEX_NONE;
			Motion.BlockedSeconds = 0.f;
			UE_LOG(LogMilSim, Log, TEXT("%s plant um: Bruecke %d gesprengt (%d Wegpunkte)"), *Store.GetIdentities()[i].Id.ToString(), Structure, Motion.Waypoints.Num());
			continue;
		}
		UE_LOG(LogMilSim, Verbose, TEXT("%s: Umplanung um Bruecke %d %s (%d Wegpunkte)"), *Store.GetIdentities()[i].Id.ToString(), Structure,
			bFound ? TEXT("fuehrt noch darueber") : TEXT("ohne Weg"), Path.Num());
		++Still;	// Navmesh kennt die Luecke noch nicht bzw. kein anderer Weg - im naechsten Schritt noch einmal
	}
	return Still;
}

float UMilVehicleMovementSubsystem::TraceGround(const FVector& Location, float Fallback) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilVehicleGround), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 200.f), Location - FVector(0.f, 0.f, 100000.f), ECC_WorldStatic, Params))
	{
		return Hit.ImpactPoint.Z;
	}
	return Fallback;
}

bool UMilVehicleMovementSubsystem::LoadVehicle(FMilVehicleId Carrier, FMilVehicleId Cargo, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	const int32 CarrierIndex = Store.IndexOf(Carrier);
	const int32 CargoIndex = Store.IndexOf(Cargo);
	if (CarrierIndex == INDEX_NONE || CargoIndex == INDEX_NONE || Carrier == Cargo)
	{
		return Fail(TEXT("Fahrzeug nicht gefunden"));
	}
	const UMilVehicleDefinition* CarrierDef = Store.GetDefinitions()[CarrierIndex];
	const UMilVehicleDefinition* CargoDef = Store.GetDefinitions()[CargoIndex];
	if (!CarrierDef || !CargoDef || CarrierDef->Cargo.VehicleBays <= 0)
	{
		return Fail(TEXT("kein Fahrzeugdeck"));
	}
	if (NumCarried(Carrier) >= CarrierDef->Cargo.VehicleBays)
	{
		return Fail(TEXT("Fahrzeugdeck voll"));
	}
	if (CarrierDef->Cargo.MaxVehicleWeightTons > 0.f && CargoDef->WeightTons > CarrierDef->Cargo.MaxVehicleWeightTons)
	{
		return Fail(TEXT("Fahrzeug zu schwer"));
	}
	if (Store.GetStates()[CargoIndex].Carrier.IsValid())
	{
		return Fail(TEXT("Fahrzeug ist schon geladen"));
	}
	Store.GetStatesMutable()[CargoIndex].Carrier = Carrier;
	FMilVehicleMotion& Motion = Store.GetMotionsMutable()[CargoIndex];
	Motion.Waypoints.Reset();
	Motion.NextWaypoint = 0;
	Motion.Speed = 0.f;
	Motion.DesiredSpeed = 0.f;
	UE_LOG(LogMilSim, Log, TEXT("Fahrzeugdeck: %s geladen auf %s"), *Cargo.ToString(), *Carrier.ToString());
	return true;
}

int32 UMilVehicleMovementSubsystem::NumCarried(FMilVehicleId Carrier) const
{
	int32 Count = 0;
	for (const FMilVehicleState& State : VehicleSubsystem->GetStore().GetStates())
	{
		Count += State.Carrier == Carrier ? 1 : 0;
	}
	return Count;
}

int32 UMilVehicleMovementSubsystem::UnloadVehicles(FMilVehicleId Carrier, const FVector& Target)
{
	// Rampe (B-M3): Die Fahrzeuge kommen vor dem Traeger heraus und fahren zum Ziel. Amphibische Fahrzeuge
	// koennen dabei noch im Wasser stehen, alle anderen brauchen Land unter den Ketten.
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	const int32 CarrierIndex = Store.IndexOf(Carrier);
	if (CarrierIndex == INDEX_NONE)
	{
		return 0;
	}
	const FMilVehicleTransform& CarrierTransform = Store.GetTransforms()[CarrierIndex];
	const FVector Forward = FRotator(0.f, CarrierTransform.Yaw, 0.f).Vector();
	TArray<FMilVehicleId> Unloaded;
	int32 Slot = 0;
	for (int32 Index = 0; Index < Store.Num(); ++Index)
	{
		if (Store.GetStates()[Index].Carrier != Carrier)
		{
			continue;
		}
		Store.GetStatesMutable()[Index].Carrier = FMilVehicleId();
		FMilVehicleTransform& Transform = Store.GetTransformsMutable()[Index];
		Transform.Location = CarrierTransform.Location + Forward * (600.f + 500.f * Slot);
		Transform.Yaw = CarrierTransform.Yaw;
		if (const UMilWorldSubsystem* World = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
			World && World->HasRelief())
		{
			Transform.Location.Z = World->GetHeightAt(Transform.Location, Transform.Location.Z);
		}
		Unloaded.Add(Store.GetIdentities()[Index].Id);
		++Slot;
	}
	if (!Unloaded.IsEmpty())
	{
		ExecuteMove(Unloaded, Target, false);
	}
	UE_LOG(LogMilSim, Log, TEXT("Rampe: %s setzt %d Fahrzeuge ab"), *Carrier.ToString(), Unloaded.Num());
	return Unloaded.Num();
}

int32 UMilVehicleMovementSubsystem::OrderBeach(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target)
{
	// Anlanden (B-M2): Das Boot faehrt an die Stelle im Wasser, die dem Ziel an Land am naechsten liegt, und
	// setzt dort ab. Der Tiefgang entscheidet, wie dicht es herankommt - ein Schlauchboot geht fast bis auf den
	// Strand, ein groesseres Boot bleibt davor liegen.
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	int32 Started = 0;
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const int32 Index = Store.IndexOf(Vehicle);
		if (Index == INDEX_NONE || !CanDriveIndex(Index))
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
		if (!Definition || Definition->Category != EMilVehicleCategory::Water)
		{
			continue;
		}
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
		FVector Shore;
		if (!FindNearestWater(Target, BeachSearchRadius, Shore))
		{
			UE_LOG(LogMilSim, Log, TEXT("Anlanden: kein Wasser bei %s"), *Target.ToCompactString());
			continue;
		}
		Motion.Waypoints.Reset();
		Motion.NextWaypoint = 0;
		Motion.FollowVehicle = FMilVehicleId();
		if (!FindWaterPath(Store.GetTransforms()[Index].Location, Shore, Motion.Waypoints, Definition->Movement.DraftCm))
		{
			UE_LOG(LogMilSim, Log, TEXT("Anlanden: kein Wasserweg zum Ufer bei %s"), *Target.ToCompactString());
			continue;
		}
		Motion.TargetLocation = Motion.Waypoints.Last();
		Motion.DesiredSpeed = Definition->Movement.CruiseSpeed;
		Motion.bBeaching = true;
		Motion.BeachTarget = Target;
		// Rampe zum Ufer: am Ziel in Richtung Land ausrichten
		const FVector ToShore = (Target - Motion.TargetLocation) * FVector(1.f, 1.f, 0.f);
		Motion.bHasFinalYaw = ToShore.SizeSquared() > 1.f;
		Motion.FinalYaw = Motion.bHasFinalYaw ? static_cast<float>(ToShore.Rotation().Yaw) : 0.f;
		++Started;
	}
	UE_LOG(LogMilSim, Log, TEXT("Anlanden: %d von %d Booten fahren ans Ufer bei %s"), Started, Vehicles.Num(), *Target.ToCompactString());
	return Started;
}

int32 UMilVehicleMovementSubsystem::NumBeaching() const
{
	int32 Count = 0;
	for (const FMilVehicleMotion& Motion : VehicleSubsystem->GetStore().GetMotions())
	{
		Count += Motion.bBeaching ? 1 : 0;
	}
	return Count;
}

bool UMilVehicleMovementSubsystem::IsWater(const FVector& Location)
{
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"));
	return SurfaceSubsystem->GetSurfaceAt(Location) == Water;
}

bool UMilVehicleMovementSubsystem::FindNearestWater(const FVector& Location, float Radius, FVector& OutLocation)
{
	auto CellCenter = [&](const FIntPoint& C) { return FVector((C.X + 0.5f) * WaterCellSize, (C.Y + 0.5f) * WaterCellSize, Location.Z); };
	const FIntPoint From(FMath::FloorToInt(Location.X / WaterCellSize), FMath::FloorToInt(Location.Y / WaterCellSize));
	FIntPoint Cell;
	if (!MilSim::GridPath::FindNearestPassable(From, FMath::CeilToInt(Radius / WaterCellSize), [&](const FIntPoint& C) { return IsWater(CellCenter(C)); }, Cell))
	{
		return false;
	}
	OutLocation = CellCenter(Cell);
	return true;
}

bool UMilVehicleMovementSubsystem::FindWaterPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints, float DraftCm)
{
	OutWaypoints.Reset();
	auto CellOf = [](const FVector& L) { return FIntPoint(FMath::FloorToInt(L.X / WaterCellSize), FMath::FloorToInt(L.Y / WaterCellSize)); };
	auto CellCenter = [&](const FIntPoint& C) { return FVector((C.X + 0.5f) * WaterCellSize, (C.Y + 0.5f) * WaterCellSize, Start.Z); };
	// Tiefgang (B-M1): Ein Boot faehrt nur, wo das Wasser tief genug ist. Ohne Weltbeschreibung (alte Karten)
	// zaehlt wie bisher nur die Flaechenkarte.
	const UMilWorldSubsystem* World = GetWorld() ? GetWorld()->GetSubsystem<UMilWorldSubsystem>() : nullptr;
	const UMilWorldDescription* Description = World ? World->GetDescription() : nullptr;
	auto Passable = [&](const FIntPoint& C)
	{
		const FVector At = CellCenter(C);
		if (!IsWater(At))
		{
			return false;
		}
		return !Description || DraftCm <= 0.f || Description->WaterDepthAt(At) >= DraftCm;
	};
	FIntPoint StartCell, GoalCell;
	if (!MilSim::GridPath::FindNearestPassable(CellOf(Start), 4, Passable, StartCell)
		|| !MilSim::GridPath::FindNearestPassable(CellOf(Goal), 60, Passable, GoalCell))
	{
		return false;
	}
	TArray<FIntPoint> Cells;
	if (!MilSim::GridPath::FindPath(StartCell, GoalCell, Passable, 20000, Cells))
	{
		return false;
	}
	MilSim::GridPath::Smooth(Cells, Passable);
	for (int32 k = 1; k < Cells.Num(); ++k)
	{
		OutWaypoints.Add(CellCenter(Cells[k]));
	}
	if (OutWaypoints.IsEmpty())
	{
		OutWaypoints.Add(CellCenter(GoalCell));
	}
	return true;
}

bool UMilVehicleMovementSubsystem::IsLandingZoneValid(const FVector& Location, float Radius, float MaxDeviation, FMilVehicleId Ignore, float& OutGroundZ) const
{
	// Mitte und 8 Punkte auf dem Kreis: Boden in gleicher Hoehe (keine Hindernisse, keine Kante)
	const float CenterZ = TraceGround(FVector(Location.X, Location.Y, Location.Z + 20000.f), TNumericLimits<float>::Lowest());
	if (CenterZ == TNumericLimits<float>::Lowest())
	{
		return false;
	}
	TArray<float, TInlineAllocator<9>> Heights;
	for (int32 k = 0; k < 8; ++k)
	{
		const FVector Probe = Location + FRotator(0.f, k * 45.f, 0.f).Vector() * Radius;
		const float Z = TraceGround(FVector(Probe.X, Probe.Y, Location.Z + 20000.f), TNumericLimits<float>::Lowest());
		if (Z == TNumericLimits<float>::Lowest())
		{
			return false;
		}
		Heights.Add(Z);
	}
	if (!MilSim::Flight::IsLandingZoneValid(Heights, CenterZ, MaxDeviation))
	{
		return false;
	}
	// Keine anderen Fahrzeuge auf dem Platz
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	for (int32 v = 0; v < Store.Num(); ++v)
	{
		if (Store.GetIdentities()[v].Id != Ignore && FVector::Dist2D(Store.GetTransforms()[v].Location, Location) < Radius + Store.GetDefinitions()[v]->Dimensions.X * 0.5f)
		{
			return false;
		}
	}
	OutGroundZ = CenterZ;
	return true;
}

bool UMilVehicleMovementSubsystem::FindLandingZone(const FVector& Goal, float Radius, float MaxDeviation, FMilVehicleId Ignore, FVector& OutLocation) const
{
	// Ziel selbst, dann Ringe (15 m Schritte bis 75 m, 8 Richtungen)
	float GroundZ = 0.f;
	if (IsLandingZoneValid(Goal, Radius, MaxDeviation, Ignore, GroundZ))
	{
		OutLocation = FVector(Goal.X, Goal.Y, GroundZ);
		return true;
	}
	for (float Ring = 1500.f; Ring <= 7500.f; Ring += 1500.f)
	{
		for (int32 k = 0; k < 8; ++k)
		{
			const FVector Candidate = Goal + FRotator(0.f, k * 45.f, 0.f).Vector() * Ring;
			if (IsLandingZoneValid(Candidate, Radius, MaxDeviation, Ignore, GroundZ))
			{
				OutLocation = FVector(Candidate.X, Candidate.Y, GroundZ);
				return true;
			}
		}
	}
	return false;
}

void UMilVehicleMovementSubsystem::Stop(TConstArrayView<FMilVehicleId> Vehicles)
{
	CancelPlacements(Vehicles);
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		if (FMilVehicleMotion* Motion = VehicleSubsystem->GetStoreMutable().FindMotionMutable(Vehicle))
		{
			Motion->Waypoints.Reset();
			Motion->NextWaypoint = 0;
			Motion->RefinedUpTo = INDEX_NONE;
			Motion->BlockedSeconds = 0.f;
			Motion->FollowVehicle = FMilVehicleId();
			Motion->bHasFinalYaw = false;
		}
	}
}

void UMilVehicleMovementSubsystem::CancelPlacements(TConstArrayView<FMilVehicleId> Vehicles)
{
	for (FPendingPlacement& Placement : PendingPlacements)
	{
		Placement.Vehicles.RemoveAll([&](FMilVehicleId V) { return Vehicles.Contains(V); });
	}
	PendingPlacements.RemoveAll([](const FPendingPlacement& P) { return P.Vehicles.IsEmpty(); });
}

TSubclassOf<UNavigationQueryFilter> UMilVehicleMovementSubsystem::GetPathFilter() const
{
	// Strassenvorzug nur, wenn die Karte Strassen hat: ohne Strassen plant die Suche ohne Filter (genau, wenige Knoten)
	const UMilSurfaceSubsystem* RoadSurfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
	return RoadSurfaces && RoadSurfaces->NumRoads() > 0 ? UMilNavFilter_Vehicle::StaticClass() : nullptr;
}

bool UMilVehicleMovementSubsystem::PlanAroundWater(const FVector& From, const FVector& Goal, float WeightTons,
	TArray<FVector>& OutWaypoints) const
{
	OutWaypoints.Reset();
	UMilSurfaceSubsystem* DetourSurfaces = GetWorld() ? GetWorld()->GetSubsystem<UMilSurfaceSubsystem>() : nullptr;
	const UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	if (!DetourSurfaces || !Water.IsValid())
	{
		return false;
	}
	auto CellOf = [](const FVector& L) { return FIntPoint(FMath::FloorToInt(L.X / DetourCellSize), FMath::FloorToInt(L.Y / DetourCellSize)); };
	auto CellCenter = [&](const FIntPoint& C) { return FVector((C.X + 0.5f) * DetourCellSize, (C.Y + 0.5f) * DetourCellSize, From.Z); };
	// Passierbar: alles ausser Wasser. Eine tragfaehige Bruecke oder eine Furt macht die Zelle wieder frei -
	// sonst waere schon ein schmaler Bach eine Mauer, obwohl eine Bruecke darueber fuehrt.
	auto Passable = [&](const FIntPoint& C)
	{
		// Die Zelle wird mehrfach abgetastet (Mitte und vier Viertelpunkte), wie es auch das Kostenraster der
		// Weltbeschreibung tut: Sonst faellt ein schmaler Bach zwischen zwei Abtastpunkten hindurch, und der
		// "Umweg" fuehrt schnurstracks durch das Wasser (im Test: 135 m Umfahrung bei 130 m Luftlinie).
		const FVector Centre = CellCenter(C);
		const float Quarter = DetourCellSize * 0.25f;
		const FVector Samples[5] = { Centre,
			Centre + FVector(Quarter, 0.f, 0.f), Centre - FVector(Quarter, 0.f, 0.f),
			Centre + FVector(0.f, Quarter, 0.f), Centre - FVector(0.f, Quarter, 0.f) };
		for (const FVector& At : Samples)
		{
			if (DetourSurfaces->GetSurfaceAt(At) != Water)
			{
				continue;
			}
			// Wasser an dieser Stelle: nur mit tragfaehiger Querung passierbar
			const float Load = Engineering ? Engineering->BridgeLoadAt(At) : -1.f;
			if (Load < 0.f || (WeightTons > 0.f && WeightTons > Load))
			{
				return false;
			}
		}
		return true;
	};
	FIntPoint StartCell, GoalCell;
	if (!MilSim::GridPath::FindNearestPassable(CellOf(From), 4, Passable, StartCell)
		|| !MilSim::GridPath::FindNearestPassable(CellOf(Goal), 8, Passable, GoalCell))
	{
		return false;
	}
	TArray<FIntPoint> Cells;
	if (!MilSim::GridPath::FindPath(StartCell, GoalCell, Passable, DetourMaxNodes, Cells))
	{
		return false;
	}
	MilSim::GridPath::Smooth(Cells, Passable);
	for (int32 k = 1; k < Cells.Num(); ++k)
	{
		OutWaypoints.Add(CellCenter(Cells[k]));
	}
	if (!OutWaypoints.IsEmpty())
	{
		OutWaypoints.Last() = Goal;	// der letzte Punkt ist das Ziel selbst, nicht die Zellmitte
	}
	return !OutWaypoints.IsEmpty();
}

const FMilStructureState* UMilVehicleMovementSubsystem::FindOverloadedBridgeOnPath(const FVector& Start, TConstArrayView<FVector> Path,
	float WeightTons, FVector* OutEntry) const
{
	const UMilEngineeringSubsystem* Engineering = GetWorld() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr;
	if (!Engineering || WeightTons <= 0.f || Path.IsEmpty() || Engineering->GetStructures().IsEmpty())
	{
		return nullptr;
	}
	FVector Last = Start;
	for (const FVector& P : Path)
	{
		const int32 Samples = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(Last, P) / 300.f));
		FVector Before = Last;
		for (int32 k = 1; k <= Samples; ++k)
		{
			const FVector Sample = FMath::Lerp(Last, P, static_cast<float>(k) / Samples);
			const FMilStructureState* Bridge = Engineering->FindBridgeNear(Sample, 0.f);
			// nur auf dem Deck (Wege unter einer Talbruecke hindurch zaehlen nicht)
			if (Bridge && !Bridge->bDestroyed && Bridge->BuildProgress >= 1.f && WeightTons > Bridge->Definition->BridgeLoadTons
				&& FMath::Abs(Sample.Z - Bridge->Location.Z) < DeckHeightToleranceCm)
			{
				if (OutEntry)
				{
					*OutEntry = Before;
				}
				return Bridge;
			}
			Before = Sample;
		}
		Last = P;
	}
	return nullptr;
}

bool UMilVehicleMovementSubsystem::PlanViaBridge(const FVector& From, const FVector& Goal, float WeightTons, TArray<FVector>& OutWaypoints) const
{
	// Bruecke mit ausreichender Traglast oder Furt (H2-M2), gemeinsam mit der Infanterie geplant
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	return Engineering && Engineering->PlanViaCrossing(From, Goal, NavAgentRadius, NavAgentHeight, WeightTons, GetPathFilter(), OutWaypoints);
}

void UMilVehicleMovementSubsystem::AlignCrossings(const FVector& From, TArray<FVector>& InOutWaypoints) const
{
	// Spieltest 2026-11-20 (Fahrzeuge auf der Bruecke ineinander, manche bewegen sich nicht mehr; Test VehicleCrossing):
	// Wege fuhren schraeg bzw. seitlich versetzt auf die Bruecke zu. Die Gerade zum naechsten Wegpunkt lief dann neben
	// der Fahrbahn durchs Wasser, der Blick voraus hielt das Fahrzeug an, und nach BlockedGiveUpSeconds gab es seinen
	// Weg auf. Jetzt fuehrt jede Brueckenquerung ueber die Achse: Anfahrpunkt vor, Abfahrpunkt hinter der Bruecke.
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	if (!Engineering || InOutWaypoints.IsEmpty())
	{
		return;
	}
	auto BridgeAt = [Engineering](const FVector& P) -> const FMilStructureState*
	{
		const FMilStructureState* S = Engineering->FindCrossingAt(P);
		return S && S->Definition && !S->Definition->bFord ? S : nullptr;
	};
	// Querung erkennen: auf der Fahrbahn - oder im Wasser dicht neben einer Bruecke (der Weg lief daneben vorbei)
	UMilSurfaceSubsystem* SurfaceLookup = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
	static const FGameplayTag WaterTag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	auto BridgeNear = [Engineering, SurfaceLookup, &BridgeAt](const FVector& P) -> const FMilStructureState*
	{
		if (const FMilStructureState* On = BridgeAt(P))
		{
			return On;
		}
		if (!SurfaceLookup || !WaterTag.IsValid() || SurfaceLookup->GetSurfaceAt(P) != WaterTag)
		{
			return nullptr;
		}
		return Engineering->FindBridgeNear(P, CrossingCatchCm);	// KG-M1: ueber das Bauwerksraster
	};
	// Gerade ohne Wasser (ausser auf einer Bruecke)? So prueft auch der Blick voraus beim Fahren.
	auto Dry = [SurfaceLookup, Engineering](const FVector& A, const FVector& B)
	{
		if (!SurfaceLookup || !WaterTag.IsValid())
		{
			return true;
		}
		const int32 Samples = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(A, B) / 200.f));
		for (int32 k = 0; k <= Samples; ++k)
		{
			const FVector Sample = FMath::Lerp(A, B, static_cast<float>(k) / Samples);
			if (SurfaceLookup->GetSurfaceAt(Sample) == WaterTag && Engineering->BridgeLoadAt(Sample) < 0.f)
			{
				return false;
			}
		}
		return true;
	};
	TArray<FVector> Out;
	Out.Reserve(InOutWaypoints.Num() + 4);
	FVector Last = From;
	const FMilStructureState* Current = BridgeAt(From);
	if (Current)
	{
		// Schon auf der Bruecke: ueber die Achse hinunter, in Richtung des Ziels
		const FVector Axis = FRotator(0.f, Current->Yaw, 0.f).Vector();
		const float Sign = FVector::DotProduct(InOutWaypoints.Last() - From, Axis) >= 0.f ? 1.f : -1.f;
		FVector ExitAt = FVector(Current->Location.X, Current->Location.Y, From.Z) + Axis * Sign * (Current->Definition->HalfExtent.X + CrossingApproachCm);
		for (int32 Guard = 0; Guard < 16; ++Guard)
		{
			const FMilStructureState* Next = BridgeAt(ExitAt);
			if (!Next || Next == Current)
			{
				break;
			}
			ExitAt = FVector(Next->Location.X, Next->Location.Y, From.Z) + Axis * Sign * (Next->Definition->HalfExtent.X + CrossingApproachCm);
			Current = Next;
		}
		Out.Add(ExitAt);
		Last = ExitAt;
	}
	for (const FVector& P : InOutWaypoints)
	{
		const int32 Samples = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(Last, P) / 200.f));
		for (int32 k = 1; k <= Samples; ++k)
		{
			const FVector Sample = FMath::Lerp(Last, P, static_cast<float>(k) / Samples);
			const FMilStructureState* Bridge = BridgeNear(Sample);
			if (!Bridge || Bridge == Current)
			{
				continue;
			}
			// Bruecke gequert: auf ihre Achse, in Fahrtrichtung
			const FVector Axis = FRotator(0.f, Bridge->Yaw, 0.f).Vector();
			const float Reach = Bridge->Definition->HalfExtent.X + CrossingApproachCm;
			const float Sign = FVector::DotProduct(P - Last, Axis) >= 0.f ? 1.f : -1.f;
			const FVector Center(Bridge->Location.X, Bridge->Location.Y, Sample.Z);
			// Mehrfeldrige Bruecken: weiter bis zum letzten Feld, das auf der Achse anschliesst
			FVector ExitAt = Center + Axis * Sign * Reach;
			for (int32 Guard = 0; Guard < 16; ++Guard)
			{
				const FMilStructureState* Next = BridgeAt(ExitAt);
				if (!Next || Next == Bridge)
				{
					break;
				}
				ExitAt = FVector(Next->Location.X, Next->Location.Y, Sample.Z) + Axis * Sign * (Next->Definition->HalfExtent.X + CrossingApproachCm);
				Bridge = Next;
			}
			// Anfahrpunkt: so weit vor der Bruecke, dass die Gerade dorthin trocken ist; Abfahrpunkt ebenso zum Wegpunkt
			FVector EntryAt = Center - Axis * Sign * Reach;
			for (int32 Step = 0; Step < CrossingExtendSteps && !Current && !Dry(Last, EntryAt); ++Step)
			{
				EntryAt -= Axis * Sign * CrossingExtendCm;
			}
			for (int32 Step = 0; Step < CrossingExtendSteps && !Dry(ExitAt, P); ++Step)
			{
				ExitAt += Axis * Sign * CrossingExtendCm;
			}
			if (!Current)
			{
				Out.Add(EntryAt);	// Anfahrpunkt vor der Bruecke
				Out.Add(Center);	// Mitte der (ersten) Bruecke - auf der Achse
			}
			Out.Add(ExitAt);	// Abfahrpunkt hinter der Bruecke
			Current = Bridge;
			Last = ExitAt;
			break;
		}
		// Rest des Abschnitts: vom Abfahrpunkt (bzw. vom letzten Punkt) weiter zum Wegpunkt. Ein alter Wegpunkt im
		// Wasser neben der Bruecke (der Weg lief dort vorbei) entfaellt - das Fahrzeug kaeme nie dorthin.
		const bool bLastPoint = &P == &InOutWaypoints.Last();
		if (!bLastPoint && !Dry(P, P))
		{
			continue;
		}
		if (!Current || !BridgeAt(P))
		{
			Out.Add(P);
			Last = P;
			Current = BridgeAt(P);
		}
	}
	InOutWaypoints = MoveTemp(Out);
}

bool UMilVehicleMovementSubsystem::PlanLandPath(const FVector& From, const FVector& Goal, TArray<FVector>& OutWaypoints, const FGameplayTag& Faction,
	float WeightTons, bool bAmphibious, bool* bOutCoarse) const
{
	if (bOutCoarse)
	{
		*bOutCoarse = false;
	}
	ON_SCOPE_EXIT
	{
		if (const UMilEngineeringSubsystem* Engineering = Faction.IsValid() ? GetWorld()->GetSubsystem<UMilEngineeringSubsystem>() : nullptr)
		{
			Engineering->AvoidKnownMinefields(Faction, From, OutWaypoints); // bekannte Minenfelder umfahren (ENG-M7)
		}
		AlignCrossings(From, OutWaypoints);
	};
	FVector Target = Goal;
	FVector Projected;
	if (MilSim::Navigation::ProjectForAgent(GetWorld(), Goal, NavAgentRadius, NavAgentHeight, Projected))
	{
		Target = Projected;
	}
	OutWaypoints.Reset();
	// Fernwegplanung (W-M3): auf grossen Karten gibt es weit draussen noch kein Navmesh - erst grob ueber das
	// Kostenraster der Weltbeschreibung (Strassen billig, Steigung und Wald teuer, Wasser gesperrt), die Feinplanung
	// macht das Navmesh von Punkt zu Punkt, sobald die Kacheln da sind.
	// Spieltest-Befund S4-2: Das Tor hing am Gelaende-Streaming. Das Navmesh fehlt aber ebenso, wenn es nur um
	// die Rufer entsteht - seit S3-5 der Normalfall ab 1 km Kantenlaenge.
	if (const UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
		WorldSubsystem && (WorldSubsystem->IsStreaming() || WorldSubsystem->UsesNavInvokers())
			&& FVector::Dist2D(From, Target) > CoarsePathDistance)
	{
		TArray<FVector> Coarse;
		if (WorldSubsystem->FindCoarsePath(From, Target, CoarsePathMaxSlopeDegrees, Coarse))
		{
			OutWaypoints = MoveTemp(Coarse);
			if (bOutCoarse)
			{
				*bOutCoarse = true;
			}
			return true;
		}
	}
	// Weg fuehrt durch Wasser ohne tragfaehige Bruecke (z. B. Navmesh noch ohne Sperre)? -> wie kein Weg behandeln
	auto CrossesWater = [&](const FVector& Start, const TArray<FVector>& Path)
	{
		UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
		const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
		if (!Surfaces || !Water.IsValid() || !Surfaces->HasVolumeWith(Water))
		{
			return false;
		}
		FVector Last = Start;
		for (const FVector& P : Path)
		{
			const int32 Samples = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(Last, P) / 400.f));
			for (int32 k = 1; k <= Samples; ++k)
			{
				const FVector Sample = FMath::Lerp(Last, P, static_cast<float>(k) / Samples);
				if (Surfaces->GetSurfaceAt(Sample) == Water)
				{
					const float Load = Engineering ? Engineering->BridgeLoadAt(Sample) : -1.f;
					if (Load < 0.f || (WeightTons > 0.f && WeightTons > Load))
					{
						return true;
					}
				}
			}
			Last = P;
		}
		return false;
	};
	bool bPartial = false;
	const bool bDirect = MilSim::Navigation::FindPathForAgent(GetWorld(), From, Target, NavAgentRadius, NavAgentHeight, OutWaypoints, GetPathFilter(), &bPartial);
	if (!bDirect || OutWaypoints.IsEmpty())
	{
		// Ohne Navmesh-Weg (das Ziel liegt z. B. ausserhalb des Umkreises der Rufer): lieber grob ueber das
		// Kostenraster als die Gerade. Beides wird unterwegs verfeinert.
		if (bOutCoarse)
		{
			*bOutCoarse = true;
		}
		TArray<FVector> Coarse;
		if (const UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
			WorldSubsystem && (WorldSubsystem->IsStreaming() || WorldSubsystem->UsesNavInvokers())
				&& WorldSubsystem->FindCoarsePath(From, Target, CoarsePathMaxSlopeDegrees, Coarse))
		{
			OutWaypoints = MoveTemp(Coarse);
			return true;
		}
		OutWaypoints = { Target }; // ohne Navmesh: gerade Linie
		return false;
	}
	// N-1 Traglast: Fuehrt der Weg ueber eine Bruecke, die das Fahrzeug nicht traegt (auch ohne Wasser darunter, z. B.
	// Talbruecke), dann um sie herum: ohne Brueckendecks bzw. ueber eine tragfaehige Querung, der kuerzere Weg. Ohne
	// beides endet der Weg vor der Bruecke, und die Seite bekommt eine Meldung.
	FVector WeakEntry;
	if (const FMilStructureState* Weak = FindOverloadedBridgeOnPath(From, OutWaypoints, WeightTons, &WeakEntry))
	{
		const TSubclassOf<UNavigationQueryFilter> NoBridge = GetPathFilter() ? UMilNavFilter_VehicleNoBridge::StaticClass() : UMilNavFilter_NoBridge::StaticClass();
		auto Length = [](const FVector& Start, const TArray<FVector>& Path)
		{
			double Sum = 0.0;
			FVector L = Start;
			for (const FVector& P : Path) { Sum += FVector::Dist(L, P); L = P; }
			return Sum;
		};
		TArray<FVector> Detour, Via;
		double DetourLength = TNumericLimits<double>::Max(), ViaLength = TNumericLimits<double>::Max();
		bool bDetourPartial = false;
		if (MilSim::Navigation::FindPathForAgent(GetWorld(), From, Target, NavAgentRadius, NavAgentHeight, Detour, NoBridge, &bDetourPartial)
			&& !Detour.IsEmpty() && FVector::Dist2D(Detour.Last(), Target) <= 500.f && !FindOverloadedBridgeOnPath(From, Detour, WeightTons))
		{
			DetourLength = Length(From, Detour);
		}
		const UMilEngineeringSubsystem* ViaEngineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		if (ViaEngineering && ViaEngineering->PlanViaCrossing(From, Target, NavAgentRadius, NavAgentHeight, WeightTons, NoBridge, Via)
			&& !FindOverloadedBridgeOnPath(From, Via, WeightTons))
		{
			ViaLength = Length(From, Via);
		}
		const int32 WeakIndex = ViaEngineering ? static_cast<int32>(Weak - ViaEngineering->GetStructures().GetData()) : INDEX_NONE;
		if (DetourLength < TNumericLimits<double>::Max() || ViaLength < TNumericLimits<double>::Max())
		{
			OutWaypoints = DetourLength <= ViaLength ? MoveTemp(Detour) : MoveTemp(Via);
			++WeakBridgeDetours;
			UE_LOG(LogMilSim, Log, TEXT("Traglast: Bruecke %d traegt %.0f t, Fahrzeug %.1f t - Umweg (%d Wegpunkte)"), WeakIndex,
				Weak->Definition->BridgeLoadTons, WeightTons, OutWaypoints.Num());
			return true;
		}
		// kein Umweg: Weg endet vor der Bruecke
		TArray<FVector> Kept;
		FVector Last = From;
		for (const FVector& P : OutWaypoints)
		{
			if (FindOverloadedBridgeOnPath(Last, { P }, WeightTons))
			{
				break;
			}
			Kept.Add(P);
			Last = P;
		}
		const FVector Dir = (WeakEntry - Last).GetSafeNormal2D();
		const float Back = FMath::Min(WeakBridgeStopCm, static_cast<float>(FVector::Dist2D(Last, WeakEntry)));
		Kept.Add(WeakEntry - Dir * Back);
		OutWaypoints = MoveTemp(Kept);
		++WeakBridgeStops;
		PendingWeakBridgeNotes.Add({ Faction, WeakIndex, Weak->Location, Weak->Definition->BridgeLoadTons, WeightTons });
		UE_LOG(LogMilSim, Log, TEXT("Traglast: Bruecke %d traegt %.0f t, Fahrzeug %.1f t - kein Umweg, Weg endet davor"), WeakIndex,
			Weak->Definition->BridgeLoadTons, WeightTons);
		return true;
	}
	// Teilweg, der vor Wasser endet (Ufer), bzw. Weg durch Wasser ohne tragfaehige Bruecke (H2-M1): ueber eine tragfaehige Bruecke;
	// andere Teilwege (Ziel im Hindernis) bleiben wie bisher
	const bool bShore = FVector::Dist2D(OutWaypoints.Last(), Target) > 500.f && CrossesWater(OutWaypoints.Last(), { Target });
	// Teilweg in einer Welt mit Navmesh nur um die Rufer: bis zum Ziel fuehren und unterwegs verfeinern (wie bei
	// der Infanterie, UMilCommandSubsystem::BuildPath) - sonst endet der Weg am Rand des gerade gebauten Navmesh.
	if (bPartial && !bShore && FVector::Dist2D(OutWaypoints.Last(), Target) > 300.f && !CrossesWater(From, OutWaypoints))
	{
		const UMilWorldSubsystem* PartialWorld = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
		if (PartialWorld && PartialWorld->UsesNavInvokers() && PartialWorld->GetDescription() && PartialWorld->GetDescription()->Contains(Target))
		{
			OutWaypoints.Add(Target);
			if (bOutCoarse)
			{
				*bOutCoarse = true;
			}
			return true;
		}
	}
	if (bShore || CrossesWater(From, OutWaypoints))
	{
		TArray<FVector> Via;
		if (PlanViaBridge(From, Target, WeightTons, Via))
		{
			OutWaypoints = MoveTemp(Via);
		}
		else if (!bAmphibious && PlanAroundWater(From, Target, WeightTons, Via))
		{
			// Keine tragfaehige Querung, aber ein Weg um das Gewaesser herum: Darum fahren. Das ist, was der
			// Fahrer tun wuerde - vorher hielt das Fahrzeug nur am Ufer (Spieltest 2026-10-27), und davor fuhr
			// es geradewegs hinein.
			OutWaypoints = MoveTemp(Via);
		}
		else if (!bAmphibious)
		{
			// Weder Querung noch Umweg: Der Weg endet am Ufer. Ein amphibisches Fahrzeug schwimmt weiter.
			UMilSurfaceSubsystem* ShoreSurfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
			static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
			int32 LastDry = INDEX_NONE;
			for (int32 k = 0; k < OutWaypoints.Num(); ++k)
			{
				if (ShoreSurfaces && Water.IsValid() && ShoreSurfaces->GetSurfaceAt(OutWaypoints[k]) == Water)
				{
					break;
				}
				LastDry = k;
			}
			if (LastDry == INDEX_NONE)
			{
				OutWaypoints.Reset();	// schon der erste Punkt liegt im Wasser: gar nicht losfahren
				UE_LOG(LogMilSimMovement, Verbose, TEXT("Fahrzeug: kein Weg ohne Wasser und keine tragfaehige Querung"));
				return false;
			}
			OutWaypoints.SetNum(LastDry + 1, EAllowShrinking::No);
			UE_LOG(LogMilSimMovement, Verbose, TEXT("Fahrzeug haelt am Ufer: keine tragfaehige Querung zum Ziel"));
		}
	}
	return true;
}

int32 UMilVehicleMovementSubsystem::ExecuteFormationMove(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target, bool bFast,
	const FMilVehicleFormationOrder& Formation, float BackOffset, const FVector* Facing)
{
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	TArray<FMilVehicleId> Others;
	TArray<FMilVehicleId> LandIds;
	TArray<int32> Land;
	FVector Centroid = FVector::ZeroVector;
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const int32 Index = Store.IndexOf(Vehicle);
		if (Index == INDEX_NONE || Store.GetStates()[Index].bDestroyed || Land.Contains(Index))
		{
			continue;
		}
		if (Store.GetDefinitions()[Index]->Category != EMilVehicleCategory::Land)
		{
			Others.Add(Vehicle);
			continue;
		}
		Land.Add(Index);
		LandIds.Add(Vehicle);
		Centroid += Store.GetTransforms()[Index].Location;
	}
	int32 Moved = Others.IsEmpty() ? 0 : ExecuteMove(Others, Target, bFast, BackOffset, Facing);
	if (Land.IsEmpty())
	{
		return Moved;
	}
	CancelPlacements(LandIds);
	Centroid /= Land.Num();
	FVector Direction = Facing ? *Facing * FVector(1.f, 1.f, 0.f) : (Target - Centroid) * FVector(1.f, 1.f, 0.f);
	// Laenge statt Komponenten pruefen: IsNearlyZero(1.f) hielt jeden Einheitsvektor entlang einer Achse fuer null
	Direction = Direction.SizeSquared() < 1e-4 ? FRotator(0.f, Store.GetTransforms()[Land[0]].Yaw, 0.f).Vector() : Direction.GetSafeNormal();
	const FVector Goal = Target - Direction * BackOffset;
	const FMilFormationParams& Travel = Formation.bStationaryOnly ? Formation.MovingParams : Formation.Params;
	if (Travel.Shape == EMilFormationShape::Column)
	{
		DriveColumn(Land, Goal, Direction, Travel.DepthSpacing, bFast);
		if (Facing)
		{
			// Vorgegebene Front (Korrektur 2026-11-13): die Kolonne richtet sich am Ziel darauf aus
			for (const int32 Index : Land)
			{
				Store.GetMotionsMutable()[Index].bHasFinalYaw = true;
				Store.GetMotionsMutable()[Index].FinalYaw = static_cast<float>(Direction.Rotation().Yaw);
			}
		}
	}
	else
	{
		DriveToSlots(Land, Goal, Direction, Travel, bFast, true); // am Platz ausrichten (Front bzw. nach aussen)
	}
	if (Formation.bStationaryOnly)
	{
		PendingPlacements.Add({ LandIds, Goal, Direction, Formation.Params });
	}
	UE_LOG(LogMilSim, Log, TEXT("Fahrzeugformation: %d Fahrzeuge, Form %d%s, Front %.0f Grad%s"), Land.Num(), static_cast<int32>(Travel.Shape),
		Formation.bStationaryOnly ? TEXT(" (Aufstellung am Ziel)") : TEXT(""), Direction.Rotation().Yaw, Facing ? TEXT(" (vorgegeben)") : TEXT(""));
	return Moved + Land.Num();
}

namespace
{
	// Weg von hinten um Length kuerzen; false, wenn nichts uebrig bleibt
	bool TrimPathEnd(TArray<FVector>& Points, float Length)
	{
		while (Length > 0.f && Points.Num() >= 2)
		{
			const FVector& A = Points[Points.Num() - 2];
			const FVector& B = Points.Last();
			const float Segment = FVector::Dist2D(A, B);
			if (Segment > Length)
			{
				Points.Last() = B + (A - B) * (Length / Segment);
				return true;
			}
			Length -= Segment;
			Points.Pop(EAllowShrinking::No);
		}
		return Length <= 0.f && Points.Num() >= 2;
	}
}

void UMilVehicleMovementSubsystem::DriveColumn(TConstArrayView<int32> InIndices, const FVector& Goal, const FVector& Direction, float Distance, bool bFast)
{
	// Kolonne (F-M4): vorderstes Fahrzeug fuehrt, die anderen fahren in seiner Spur (Weg zum Startpunkt des ersten + dessen Weg),
	// halten je Platz Distance Abstand und folgen ihrem Vorderfahrzeug mit Abstand
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	TArray<int32> Indices(InIndices);
	FVector Centroid = FVector::ZeroVector;
	for (const int32 Index : Indices)
	{
		Centroid += Store.GetTransforms()[Index].Location;
	}
	Centroid /= Indices.Num();
	Indices.Sort([&](int32 A, int32 B)
	{
		const double DA = FVector::DotProduct(Store.GetTransforms()[A].Location - Centroid, Direction);
		const double DB = FVector::DotProduct(Store.GetTransforms()[B].Location - Centroid, Direction);
		return DA != DB ? DA > DB : A < B;
	});
	const FVector LeaderStart = Store.GetTransforms()[Indices[0]].Location;
	TArray<FVector> LeaderPath;
	float ColumnWeight = 0.f; // die schwerste Kolonne bestimmt die Bruecke (H2-M1)
	for (const int32 Index : Indices) { ColumnWeight = FMath::Max(ColumnWeight, Store.GetDefinitions()[Index]->WeightTons); }
	bool bLeaderCoarse = false;
	PlanLandPath(LeaderStart, Goal, LeaderPath, Store.GetIdentities()[Indices[0]].Faction, ColumnWeight, false, &bLeaderCoarse);
	TArray<FVector> Track = LeaderPath;
	Track.Insert(LeaderStart, 0);
	for (int32 k = 0; k < Indices.Num(); ++k)
	{
		const int32 Index = Indices[k];
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
		TArray<FVector> Points;
		if (k == 0)
		{
			Points = Track;
		}
		else
		{
			// In die Spur einscheren: erster Spurpunkt, der weit genug entfernt ist (kein Wenden auf der Stelle -> nahe Punkte
			// neben dem Fahrzeug wuerden umkreist)
			const FVector Own = Store.GetTransforms()[Index].Location;
			const float MinJoin = 2.f * Store.GetDefinitions()[Index]->Movement.TurnRadius + 500.f;
			int32 Join = Track.Num() - 1;
			for (int32 j = 1; j < Track.Num(); ++j)
			{
				if (FVector::Dist2D(Own, Track[j]) > MinJoin)
				{
					Join = j;
					break;
				}
			}
			TArray<FVector> ToJoin;
			PlanLandPath(Own, Track[Join], ToJoin);
			Points = { Own };
			Points.Append(ToJoin);
			Points.Append(Track.GetData() + Join + 1, Track.Num() - Join - 1);
		}
		const bool bAny = k == 0 ? Points.Num() >= 2 : TrimPathEnd(Points, k * Distance);
		Motion.Waypoints.Reset();
		Motion.NextWaypoint = 0;
		// Die Folger fahren die Spur des Fuehrungsfahrzeugs: ist sie grob, verfeinert sie jedes Fahrzeug selbst
		Motion.RefinedUpTo = bLeaderCoarse ? 0 : INDEX_NONE;
		Motion.BlockedSeconds = 0.f;
		Motion.bHasFinalYaw = false;
		Motion.FollowVehicle = k > 0 ? Store.GetIdentities()[Indices[k - 1]].Id : FMilVehicleId();
		Motion.FollowDistance = Distance;
		if (!bAny)
		{
			continue; // Platz liegt hinter dem Fahrzeug: stehen bleiben
		}
		Motion.Waypoints.Append(Points.GetData() + 1, Points.Num() - 1);
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
		Motion.DesiredSpeed = bFast ? Definition->Movement.MaxSpeed : Definition->Movement.CruiseSpeed;
		Motion.TargetLocation = Motion.Waypoints.Last();
	}
}

void UMilVehicleMovementSubsystem::DriveToSlots(TConstArrayView<int32> Indices, const FVector& Center, const FVector& Direction,
	const FMilFormationParams& Params, bool bFast, bool bAlign)
{
	// Plaetze aus der Formationsberechnung (Fahrzeuge als Punkte), Mittelpunkt auf das Ziel, naechste Plaetze zuordnen
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	TArray<MilSim::Formation::FExtent> Points;
	Points.SetNum(Indices.Num());
	TArray<FVector2D> Offsets;
	TArray<float> Facings;
	MilSim::Formation::LayoutElements(Params, Points, Offsets, &Facings);
	FVector2D Mean = FVector2D::ZeroVector;
	for (const FVector2D& O : Offsets)
	{
		Mean += O;
	}
	Mean /= FMath::Max(1, Offsets.Num());
	const float Yaw = Direction.Rotation().Yaw;
	TArray<FVector2D> Slots, Positions;
	for (int32 k = 0; k < Offsets.Num(); ++k)
	{
		Slots.Add(FVector2D(Center + MilSim::Formation::RotateOffset(Offsets[k] - Mean, Yaw)));
		Positions.Add(FVector2D(Store.GetTransforms()[Indices[k]].Location));
	}
	TArray<int32> SlotOf;
	MilSim::Formation::AssignNearestSlots(Positions, Slots, SlotOf);
	for (int32 k = 0; k < Indices.Num(); ++k)
	{
		const int32 Index = Indices[k];
		const int32 Slot = SlotOf[k];
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
		const FVector Location = Store.GetTransforms()[Index].Location;
		const FVector Goal(Slots[Slot].X, Slots[Slot].Y, Location.Z);
		Motion.FollowVehicle = FMilVehicleId();
		Motion.bHasFinalYaw = bAlign;
		Motion.FinalYaw = FRotator::NormalizeAxis(Yaw + Facings[Slot]);
		Motion.Waypoints.Reset();
		Motion.NextWaypoint = 0;
		Motion.RefinedUpTo = INDEX_NONE;
		Motion.BlockedSeconds = 0.f;
		if (FVector::Dist2D(Location, Goal) < 300.f)
		{
			continue; // schon am Platz (nur ausrichten)
		}
		bool bCoarse = false;
		PlanLandPath(Location, Goal, Motion.Waypoints, Store.GetIdentities()[Index].Faction, Store.GetDefinitions()[Index]->WeightTons,
			Store.GetDefinitions()[Index]->Movement.bAmphibious, &bCoarse);
		Motion.RefinedUpTo = bCoarse ? 0 : INDEX_NONE;
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
		Motion.DesiredSpeed = bFast ? Definition->Movement.MaxSpeed : Definition->Movement.CruiseSpeed;
		Motion.TargetLocation = Motion.Waypoints.Last();
	}
}

void UMilVehicleMovementSubsystem::UpdatePendingPlacements()
{
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	for (int32 p = PendingPlacements.Num() - 1; p >= 0; --p)
	{
		FPendingPlacement& Placement = PendingPlacements[p];
		TArray<int32> Indices;
		bool bArrived = true;
		for (const FMilVehicleId Vehicle : Placement.Vehicles)
		{
			const int32 Index = Store.IndexOf(Vehicle);
			if (Index == INDEX_NONE || Store.GetStates()[Index].bDestroyed)
			{
				continue;
			}
			const FMilVehicleMotion& Motion = Store.GetMotions()[Index];
			// Fahrzeuge ohne Fahrer bleiben zurueck und halten die Aufstellung nicht auf
			if (CanDriveIndex(Index) && (Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) || FMath::Abs(Motion.Speed) > 10.f))
			{
				bArrived = false;
				break;
			}
			if (CanDriveIndex(Index))
			{
				Indices.Add(Index);
			}
		}
		if (!bArrived)
		{
			continue;
		}
		const FPendingPlacement Done = Placement;
		PendingPlacements.RemoveAt(p);
		if (!Indices.IsEmpty())
		{
			DriveToSlots(Indices, Done.Center, Done.Direction, Done.Params, false, true);
			UE_LOG(LogMilSim, Log, TEXT("Fahrzeugformation: %d Fahrzeuge nehmen ihre Plaetze ein"), Indices.Num());
		}
	}
}

void UMilVehicleMovementSubsystem::SimulateStep(float StepSeconds)
{
	++RefineStep;
	UpdatePopUp(StepSeconds); // Kampfhubschrauber (C-M3): Deckungsflug und Pop-up
	if (UMilAirLiftSubsystem* AirLift = GetWorld()->GetSubsystem<UMilAirLiftSubsystem>())
	{
		AirLift->SimulateStep(StepSeconds); // Aussenlast haengt unter dem Traeger (C-M7)
	}
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	if (!PendingPlacements.IsEmpty())
	{
		UpdatePendingPlacements();
	}
	// Kapitel BR: gesprengte Bruecke - Fahrzeuge, deren Weg darueber fuehrt, planen um
	if (!bBridgeEventsBound)
	{
		if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
		{
			Engineering->OnStructureDestroyed.AddUObject(this, &UMilVehicleMovementSubsystem::OnStructureDestroyed);
			bBridgeEventsBound = true;
		}
	}
	for (int32 p = PendingBridgeReplans.Num() - 1; p >= 0; --p)
	{
		// hoechstens einmal je Sekunde (Wegsuche je betroffenem Fahrzeug)
		const float Before = PendingBridgeReplans[p].Value;
		PendingBridgeReplans[p].Value -= StepSeconds;
		if (FMath::FloorToInt(Before) == FMath::FloorToInt(PendingBridgeReplans[p].Value))
		{
			continue;
		}
		if (ReplanAroundBridge(PendingBridgeReplans[p].Key) == 0 || PendingBridgeReplans[p].Value <= 0.f)
		{
			PendingBridgeReplans.RemoveAt(p);
		}
	}
	// N-1: Meldung "Bruecke traegt nicht" (je Seite und Bruecke hoechstens alle 60 s)
	WeakBridgeClock += StepSeconds;
	if (!PendingWeakBridgeNotes.IsEmpty())
	{
		UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>();
		for (const FWeakBridgeNote& Note : PendingWeakBridgeNotes)
		{
			double& LastTime = LastWeakBridgeReport.FindOrAdd({ Note.Faction, Note.Bridge }, -1000.0);
			if (Reports && Note.Faction.IsValid() && WeakBridgeClock - LastTime >= 60.0)
			{
				LastTime = WeakBridgeClock;
				Reports->AddReport(Note.Faction, FString::Printf(TEXT("Bruecke traegt nur %.0f t (Fahrzeug %.0f t), kein Umweg - Halt davor"),
					Note.LoadTons, Note.WeightTons), Note.Location, EMilReportKind::OrderImpossible);
			}
		}
		PendingWeakBridgeNotes.Reset();
	}
	NoiseRanges.SetNumZeroed(Store.Num());
	Surfaces.SetNum(Store.Num());
	// Weltbeschreibung (W-M2): Hoehe und Neigung des Gelaendes, einmal je Schritt geholt
	const UMilWorldSubsystem* WorldSubsystem = GetWorld()->GetSubsystem<UMilWorldSubsystem>();
	if (LastGroundTrace.Num() != Store.Num())
	{
		LastGroundTrace.Init(FVector(TNumericLimits<float>::Max()), Store.Num());
	}
	// Abstand zwischen Landfahrzeugen (Spieltest 2026-11-20): Raster der Standorte fuer die Suche nach einem Fahrzeug
	// dicht voraus - ohne das fuhren Fahrzeuge ineinander, besonders auf Bruecken
	TMap<FIntPoint, TArray<int32, TInlineAllocator<4>>> LandGrid;
	for (int32 v = 0; v < Store.Num() && CVarMilVehicleSpacing.GetValueOnGameThread() != 0; ++v)
	{
		const UMilVehicleDefinition* D = Store.GetDefinitions()[v];
		if (D && D->Category == EMilVehicleCategory::Land && !Store.GetStates()[v].Carrier.IsValid())
		{
			const FVector& L = Store.GetTransforms()[v].Location;
			LandGrid.FindOrAdd(FIntPoint(FMath::FloorToInt(L.X / SpacingCellCm), FMath::FloorToInt(L.Y / SpacingCellCm))).Add(v);
		}
	}
	// FK-4 Traglast: Gewicht der Landfahrzeuge je Bruecke (Bauwerksindex) und die Bruecke je Fahrzeug. Vor der Einfahrt
	// belegt ein Fahrzeug die Last schon (in der Reihenfolge der Indizes, reproduzierbar) - so fahren nicht zwei im
	// selben Schritt auf.
	const UMilEngineeringSubsystem* LoadEngineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	TMap<int32, float> BridgeTons;
	BridgeOfVehicle.Init(INDEX_NONE, Store.Num());
	if (LoadEngineering && !LoadEngineering->GetStructures().IsEmpty())
	{
		for (int32 v = 0; v < Store.Num(); ++v)
		{
			const UMilVehicleDefinition* D = Store.GetDefinitions()[v];
			if (!D || D->Category != EMilVehicleCategory::Land || Store.GetStates()[v].bDestroyed || Store.GetStates()[v].Carrier.IsValid())
			{
				continue;
			}
			const FMilStructureState* Bridge = LoadEngineering->FindCrossingAt(Store.GetTransforms()[v].Location);
			if (Bridge && Bridge->Definition && !Bridge->Definition->bFord && Bridge->Definition->BridgeLoadTons > 0.f)
			{
				BridgeOfVehicle[v] = static_cast<int32>(Bridge - LoadEngineering->GetStructures().GetData());
				BridgeTons.FindOrAdd(BridgeOfVehicle[v]) += D->WeightTons;
			}
		}
	}
	// Liegt Fahrzeug B in der Spur von A dicht voraus? (A faehrt in Richtung Dir)
	auto InLane = [&Store](int32 A, int32 B, const FVector& Dir, float& OutAlong)
	{
		const UMilVehicleDefinition* DA = Store.GetDefinitions()[A];
		const UMilVehicleDefinition* DB = Store.GetDefinitions()[B];
		const FVector Rel = (Store.GetTransforms()[B].Location - Store.GetTransforms()[A].Location) * FVector(1.f, 1.f, 0.f);
		OutAlong = FVector::DotProduct(Rel, Dir);
		const float Lateral = FMath::Abs(FVector::CrossProduct(Dir, Rel).Z);
		return OutAlong > 0.f && OutAlong < 0.5f * (DA->Dimensions.X + DB->Dimensions.X) + SpacingGapCm
			&& Lateral < 0.45f * (DA->Dimensions.Y + DB->Dimensions.Y);
	};
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[i];
		FMilVehicleState& State = Store.GetStatesMutable()[i];
		FMilVehicleTransform& Transform = Store.GetTransformsMutable()[i];
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[i];
		const bool bCanDrive = CanDriveIndex(i);
		// Motor laeuft, solange ein Fahrer an Bord ist und Kraftstoff vorhanden ist
		State.bEngineOn = !State.bDestroyed && State.Fuel > 0.f && CrewSubsystem->CanDrive(Store.GetIdentities()[i].Id);
		const FGameplayTag Surface = SurfaceSubsystem->GetSurfaceAt(Transform.Location);
		Surfaces[i] = Surface;
		const FMilSurfaceFactors Factors = MilSim::VehicleMovement::FindSurfaceFactors(*Definition, Surface);
		if (Definition->Category == EMilVehicleCategory::Air)
		{
			// Hubschrauber (P5-M7): Flugmodell, Boden unter dem Luftfahrzeug
			const float GroundZ = TraceGround(Transform.Location, Transform.Location.Z - Motion.Altitude);
			// Notlandung (C-M1): schwer beschaedigt geht das Luftfahrzeug zu Boden und bleibt dort
			const bool bCanFly = bCanDrive && ComputeMobilityFactor(i) > 0.f && !State.bForcedLanding;
			// Aussenlast (C-M7): der Traeger fliegt langsamer
			if (const UMilAirLiftSubsystem* AirLift = GetWorld()->GetSubsystem<UMilAirLiftSubsystem>())
			{
				Motion.DesiredSpeed *= AirLift->GetSpeedFactor(Store.GetIdentities()[i].Id);
			}
			const MilSim::Flight::FStepResult Flight = Definition->Flight.bRotaryWing
				? MilSim::Flight::Step(Transform, Motion, Definition->Movement, Definition->Flight, bCanFly, GroundZ, StepSeconds, GetBandAltitude(Motion.Band))
				: MilSim::Flight::StepFixedWing(Transform, Motion, Definition->Movement, Definition->Flight, bCanFly, GroundZ, StepSeconds,
					GetBandAltitude(Motion.Band)); // Starrfluegler (C-M4)
			MilSim::VehicleMovement::ConsumeFuel(State, Definition->Fuel, Flight.Distance, 1.f, StepSeconds);
			NoiseRanges[i] = MilSim::VehicleMovement::NoiseRange(Definition->Noise, State.bEngineOn, Motion.bAirborne, 1.f);
			continue;
		}
		// Fernweg unterwegs verfeinern (MilRouteRefine.h): den Grobweg Stueck fuer Stueck gegen das Fahrzeug-Navmesh
		// pruefen und Umwege einsetzen. Vor dem Blick voraus, damit ein eben gefundener Umweg sofort gilt.
		if (Definition->Category == EMilVehicleCategory::Land && Motion.RefinedUpTo != INDEX_NONE && (i + RefineStep) % RefineInterval == 0)
		{
			if (!Motion.Waypoints.IsValidIndex(Motion.NextWaypoint))
			{
				Motion.RefinedUpTo = INDEX_NONE;
			}
			else
			{
				const TSubclassOf<UNavigationQueryFilter> RefineFilter = GetPathFilter();
				MilSim::Route::Refine(Transform.Location, Motion.Waypoints, Motion.NextWaypoint, Motion.RefinedUpTo, MilSim::Route::FRefineParams(),
					[this, RefineFilter](const FVector& From, const FVector& To, TArray<FVector>& OutPoints)
					{
						return MilSim::Navigation::CheckLeg(GetWorld(), From, To, NavAgentRadius, NavAgentHeight, OutPoints, RefineFilter);
					});
			}
		}
		// Wasser (P5-M6): Boote nur auf Wasser, Landfahrzeuge halten am Wasserrand (Blick voraus)
		// Richtung zum naechsten Wegpunkt (so kommt ein angelegtes Boot bzw. ein Fahrzeug am Wasserrand wieder los)
		FVector AheadDirection = FRotator(0.f, Transform.Yaw, 0.f).Vector();
		if (Motion.Waypoints.IsValidIndex(Motion.NextWaypoint))
		{
			const FVector ToWaypoint = (Motion.Waypoints[Motion.NextWaypoint] - Transform.Location) * FVector(1.f, 1.f, 0.f);
			AheadDirection = ToWaypoint.IsNearlyZero() ? AheadDirection : ToWaypoint.GetSafeNormal();
		}
		const FVector Ahead = Transform.Location + AheadDirection * (Definition->Dimensions.X * 0.5f + FMath::Max(0.f, Motion.Speed) * 0.3f + 100.f);
		bool bWaterAhead = IsWater(Ahead);
		const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		if (bWaterAhead && Engineering && Definition->Category == EMilVehicleCategory::Land)
		{
			// Bruecke (H-M5): traegt Fahrzeuge bis zur Traglast
			const float Load = Engineering->BridgeLoadAt(Ahead);
			bWaterAhead = !(Load >= 0.f && Definition->WeightTons <= Load);
			// H2-M1: geplante Wege laufen am Ufer entlang bzw. ueber Bruecken - anhalten nur, wenn die Strecke zum naechsten Wegpunkt
			// durch Wasser ohne tragfaehige Bruecke fuehrt
			if (bWaterAhead && Motion.Waypoints.IsValidIndex(Motion.NextWaypoint))
			{
				const FVector& Next = Motion.Waypoints[Motion.NextWaypoint];
				const int32 Samples = FMath::Clamp(FMath::CeilToInt(FVector::Dist2D(Transform.Location, Next) / 200.f), 1, 100);
				bWaterAhead = false;
				for (int32 k = 1; k <= Samples && !bWaterAhead; ++k)
				{
					const FVector Sample = FMath::Lerp(Transform.Location, Next, static_cast<float>(k) / Samples);
					const float SampleLoad = IsWater(Sample) ? Engineering->BridgeLoadAt(Sample) : 0.f;
					bWaterAhead = IsWater(Sample) && !(SampleLoad >= 0.f && Definition->WeightTons <= SampleLoad);
				}
			}
		}
		// Amphibisch (B-M3): Ein Schwimmpanzer faehrt auch im Wasser weiter, nur langsamer
		const float MediumFactor = Definition->Category == EMilVehicleCategory::Water ? (bWaterAhead ? 1.f : 0.f)
			: (bWaterAhead ? (Definition->Movement.bAmphibious ? Definition->Movement.AmphibiousSpeedFactor : 0.f) : 1.f);
		// Steigung (W-M2): Gelaendeneigung bremst, oberhalb der zulaessigen Steigung geht es nicht weiter
		float SlopeFactor = 1.f;
		if (WorldSubsystem && WorldSubsystem->HasRelief())
		{
			SlopeFactor = MilSim::World::SlopeSpeedFactor(WorldSubsystem->GetSlopeDegreesAt(Ahead),
				Definition->Movement.MaxSlopeDegrees, Definition->Movement.bTracked);
		}
		float SpeedFactor = SlopeFactor * Factors.SpeedFactor * ComputeMobilityFactor(i) * MediumFactor
			* (Engineering && Definition->Category == EMilVehicleCategory::Land ? Engineering->VehicleSpeedFactorAt(Transform.Location, Definition->Movement.bTracked) : 1.f);
		// ZG-M3: Krater bremsen Landfahrzeuge
		if (Definition->Category == EMilVehicleCategory::Land)
		{
			if (const UMilGroundMarksSubsystem* GroundMarks = GetWorld()->GetSubsystem<UMilGroundMarksSubsystem>())
			{
				SpeedFactor *= GroundMarks->CraterSpeedFactor(Transform.Location, Definition->Movement.bTracked);
			}
		}
		// NA-M4: nachts ohne Licht langsamer (Fahrer mit dem Geraet des Fahrzeugs)
		if (Definition->Category == EMilVehicleCategory::Land && !Store.GetStates()[i].bLightsOn)
		{
			if (const UMilScenarioSubsystem* NightScenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>())
			{
				SpeedFactor *= MilSim::Perception::NightSpeedFactor(Definition->bThermalSight ? EMilNightDevice::Thermal : Definition->Perception.NightDevice,
					NightScenario->GetSetup().Options.HourOfDay);
			}
		}
		// Seegang (B-M1): bremst Wasserfahrzeuge, kleine Boote staerker
		if (Definition->Category == EMilVehicleCategory::Water)
		{
			if (const UMilScenarioSubsystem* Scenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>())
			{
				SpeedFactor *= Scenario->SeaStateSpeedFactor(Definition->WeightTons);
			}
		}
		// FK-4 Traglast: vor der Bruecke warten, bis sie das Fahrzeug noch traegt
		if (Definition->Category == EMilVehicleCategory::Land && LoadEngineering && BridgeOfVehicle[i] == INDEX_NONE
			&& Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) && !State.Carrier.IsValid())
		{
			const FVector Probe = Transform.Location + AheadDirection * (0.5f * Definition->Dimensions.X + BridgeEntryProbeCm);
			const FMilStructureState* Bridge = LoadEngineering->FindCrossingAt(Probe);
			if (Bridge && Bridge->Definition && !Bridge->Definition->bFord && Bridge->Definition->BridgeLoadTons > 0.f && !Bridge->bDestroyed)
			{
				const int32 BridgeIndex = static_cast<int32>(Bridge - LoadEngineering->GetStructures().GetData());
				float& Tons = BridgeTons.FindOrAdd(BridgeIndex);
				if (Definition->WeightTons > Bridge->Definition->BridgeLoadTons && Bridge->BuildProgress >= 1.f
					&& FMath::Abs(Transform.Location.Z - Bridge->Location.Z) < DeckHeightToleranceCm)
				{
					// N-1: traegt das Fahrzeug allein nicht (z. B. Grobweg, der noch nicht verfeinert war) - anhalten,
					// der Weg endet hier; Meldung wie in der Planung
					SpeedFactor = 0.f;
					Motion.Waypoints.Reset();
					Motion.NextWaypoint = 0;
					Motion.RefinedUpTo = INDEX_NONE;
					++WeakBridgeStops;
					PendingWeakBridgeNotes.Add({ Store.GetIdentities()[i].Faction, BridgeIndex, Bridge->Location, Bridge->Definition->BridgeLoadTons, Definition->WeightTons });
				}
				else if (Tons > 0.f && Tons + Definition->WeightTons > Bridge->Definition->BridgeLoadTons && Motion.BridgeWaitSeconds < BridgeMaxWaitSeconds)
				{
					SpeedFactor = 0.f;
					Motion.BridgeWaitSeconds += StepSeconds;
				}
				else
				{
					Tons += Definition->WeightTons;	// belegt (auch wenn es noch vor der Einfahrt ist)
					Motion.BridgeWaitSeconds = 0.f;
				}
			}
			else
			{
				Motion.BridgeWaitSeconds = 0.f;
			}
		}
		// Kolonne (F-M4): Abstand zum Vorderfahrzeug halten (unter halbem Abstand anhalten)
		if (Motion.FollowVehicle.IsValid())
		{
			const int32 Front = Store.IndexOf(Motion.FollowVehicle);
			if (Front == INDEX_NONE || !Motion.Waypoints.IsValidIndex(Motion.NextWaypoint))
			{
				Motion.FollowVehicle = FMilVehicleId();
			}
			else
			{
				const float Gap = FVector::Dist2D(Transform.Location, Store.GetTransforms()[Front].Location);
				const float Half = 0.5f * FMath::Max(1.f, Motion.FollowDistance);
				SpeedFactor *= FMath::Clamp((Gap - Half) / Half, 0.f, 1.f);
			}
		}
		// Abstand: Fahrzeug dicht voraus in der Spur -> warten. Gegenseitig in der Spur: die kleinere Nummer faehrt
		// (sonst stehen beide fuer immer). Nach SpacingMaxWaitSeconds faehrt es trotzdem (z. B. Wrack in der Spur).
		if (CVarMilVehicleSpacing.GetValueOnGameThread() != 0 && Definition->Category == EMilVehicleCategory::Land
			&& Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) && Motion.YieldSeconds < SpacingMaxWaitSeconds)
		{
			const FIntPoint Cell(FMath::FloorToInt(Transform.Location.X / SpacingCellCm), FMath::FloorToInt(Transform.Location.Y / SpacingCellCm));
			bool bYield = false;
			bool bBlockerMoving = false;
			for (int32 dx = -1; dx <= 1 && !bYield; ++dx)
			{
				for (int32 dy = -1; dy <= 1 && !bYield; ++dy)
				{
					const TArray<int32, TInlineAllocator<4>>* Others = LandGrid.Find(Cell + FIntPoint(dx, dy));
					for (int32 o = 0; Others && o < Others->Num() && !bYield; ++o)
					{
						const int32 j = (*Others)[o];
						float Along = 0.f;
						if (j == i || Store.GetStates()[j].bDestroyed)
						{
							continue;
						}
						// Einfaedeln: beide steuern denselben Wegpunkt an (Anfahrpunkt vor der Bruecke) und sind sich nah -
						// das weiter entfernte wartet, bis das andere vorbei ist (Test VehicleCrossing: liefen nebeneinander
						// zusammen und steckten ineinander, bevor die Spurpruefung griff)
						const FMilVehicleMotion& MergeMotion = Store.GetMotions()[j];
						if (MergeMotion.Waypoints.IsValidIndex(MergeMotion.NextWaypoint))
						{
							const FVector& Mine = Motion.Waypoints[Motion.NextWaypoint];
							const FVector& Theirs = MergeMotion.Waypoints[MergeMotion.NextWaypoint];
							const float Gap = static_cast<float>(FVector::Dist2D(Store.GetTransforms()[j].Location, Transform.Location));
							if (FVector::Dist2D(Mine, Theirs) < SpacingMergeCm
								&& Gap < 0.5f * (Definition->Dimensions.X + Store.GetDefinitions()[j]->Dimensions.X) + SpacingGapCm + SpacingMergeCm)
							{
								const double MyDist = FVector::Dist2D(Transform.Location, Mine);
								const double TheirDist = FVector::Dist2D(Store.GetTransforms()[j].Location, Theirs);
								if (MyDist > TheirDist + 50.0 || (FMath::Abs(MyDist - TheirDist) <= 50.0 && j < i))
								{
									bYield = true;
									bBlockerMoving = FMath::Abs(MergeMotion.Speed) > 50.f;
									continue;
								}
							}
						}
						if (!InLane(i, j, AheadDirection, Along))
						{
							// Ueberdecken sich die beiden schon (Einfaedeln von der Seite, Test VehicleCrossing: 3 m Abstand)?
							// Dann faehrt die kleinere Nummer, die groessere wartet
							const FVector Rel = (Store.GetTransforms()[j].Location - Transform.Location) * FVector(1.f, 1.f, 0.f);
							const UMilVehicleDefinition* Other = Store.GetDefinitions()[j];
							const bool bOverlap = Rel.Size() < 0.5f * (Definition->Dimensions.X + Other->Dimensions.X) * SpacingOverlapFactor
								&& FMath::Abs(FVector::CrossProduct(AheadDirection, Rel).Z) < 0.5f * (Definition->Dimensions.Y + Other->Dimensions.Y);
							if (bOverlap && j < i && FVector::DotProduct(Rel, AheadDirection) > -0.25f * Definition->Dimensions.X)
							{
								bYield = true;
								bBlockerMoving = FMath::Abs(Store.GetMotions()[j].Speed) > 50.f;
							}
							continue;
						}
						// Faehrt das andere auf uns zu und hat uns ebenfalls in der Spur? Dann Vorrang nach Nummer
						const FMilVehicleMotion& OtherMotion = Store.GetMotions()[j];
						FVector OtherDir = FRotator(0.f, Store.GetTransforms()[j].Yaw, 0.f).Vector();
						if (OtherMotion.Waypoints.IsValidIndex(OtherMotion.NextWaypoint))
						{
							const FVector To = (OtherMotion.Waypoints[OtherMotion.NextWaypoint] - Store.GetTransforms()[j].Location) * FVector(1.f, 1.f, 0.f);
							OtherDir = To.IsNearlyZero() ? OtherDir : To.GetSafeNormal();
						}
						float OtherAlong = 0.f;
						const bool bMutual = OtherMotion.Waypoints.IsValidIndex(OtherMotion.NextWaypoint) && InLane(j, i, OtherDir, OtherAlong);
						bYield = !bMutual || j < i;
						bBlockerMoving = bYield && FMath::Abs(OtherMotion.Speed) > 50.f;
					}
				}
			}
			if (bYield)
			{
				SpeedFactor = 0.f;
				// Warten hinter fahrendem Verkehr (Schlange an der Bruecke) zaehlt nicht - nur hinter einem stehenden
				Motion.YieldSeconds = bBlockerMoving ? 0.f : Motion.YieldSeconds + StepSeconds;
			}
			else
			{
				Motion.YieldSeconds = 0.f;
			}
		}
		else if (Motion.YieldSeconds >= SpacingMaxWaitSeconds)
		{
			// lange genug gewartet: einmal weiterfahren lassen, dann wieder Abstand halten
			Motion.YieldSeconds = Motion.YieldSeconds >= SpacingMaxWaitSeconds + SpacingPassSeconds ? 0.f : Motion.YieldSeconds + StepSeconds;
		}
		// Ausrichten am Platz (F-M4, z. B. 360 Grad: Front nach aussen) - vereinfacht auf der Stelle
		if (Motion.bHasFinalYaw && !Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) && FMath::Abs(Motion.Speed) < 10.f && bCanDrive)
		{
			Transform.Yaw = FMath::FixedTurn(Transform.Yaw, Motion.FinalYaw, AlignYawRate * StepSeconds);
			Motion.bHasFinalYaw = FMath::Abs(FMath::FindDeltaAngleDegrees(Transform.Yaw, Motion.FinalYaw)) > 0.5f;
		}
		const bool bBlocked = MediumFactor <= 0.f || SlopeFactor <= 0.f;
		// Auch ein schon verfeinerter Weg (RefinedUpTo = keiner) wird beim Anstossen nicht mehr sofort verworfen
		// (2026-11-13, LongRoute: Fahrzeug stand 69 m vor dem Ziel): wie beim Grobweg anhalten, den Abschnitt voraus
		// neu pruefen lassen und erst nach BlockedGiveUpSeconds aufgeben. Ausgenommen: Boote und Luftfahrzeuge.
		if (bBlocked && Motion.RefinedUpTo == INDEX_NONE && Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) && Motion.Speed > 0.f
			&& Definition->Category == EMilVehicleCategory::Land)
		{
			Motion.RefinedUpTo = Motion.NextWaypoint;
		}
		if (bBlocked && Motion.RefinedUpTo != INDEX_NONE && Motion.Waypoints.IsValidIndex(Motion.NextWaypoint))
		{
			// Grobweg vor Wasser oder Hang (Befund 2026-11-10: das Fahrzeug verwarf hier seinen Weg und blieb
			// 108 m vor dem Ziel fuer immer stehen): anhalten, den Weg **behalten** und den Abschnitt voraus neu
			// pruefen lassen - sobald das Navmesh steht, setzt die Verfeinerung den Umweg ein. Erst nach
			// BlockedGiveUpSeconds ohne Ausweg gibt das Fahrzeug auf.
			Motion.Speed = 0.f;
			Motion.BlockedSeconds += StepSeconds;
			Motion.RefinedUpTo = FMath::Min(Motion.RefinedUpTo, Motion.NextWaypoint);
			if (Motion.BlockedSeconds > BlockedGiveUpSeconds)
			{
				UE_LOG(LogMilSimMovement, Warning, TEXT("Fahrzeug %s: kein Weg an Wasser bzw. Hang vorbei gefunden - haelt bei %s"),
					*Store.GetIdentities()[i].Id.ToString(), *Transform.Location.ToCompactString());
				Motion.Waypoints.Reset();
				Motion.NextWaypoint = 0;
				Motion.RefinedUpTo = INDEX_NONE;
				Motion.BlockedSeconds = 0.f;
			}
		}
		else if (bBlocked && Motion.Speed > 0.f)
		{
			Motion.Speed = 0.f; // Ufer, Wasserrand bzw. zu steiler Hang: anhalten
			Motion.Waypoints.Reset();
			Motion.NextWaypoint = 0;
		}
		else if (!bBlocked)
		{
			Motion.BlockedSeconds = 0.f;
		}
		// Fahrzeugdeck (B-M3): Wer getragen wird, faehrt nicht selbst - er steht auf dem Traeger
		if (State.Carrier.IsValid())
		{
			const int32 CarrierIndex = Store.IndexOf(State.Carrier);
			if (CarrierIndex != INDEX_NONE)
			{
				const FMilVehicleTransform& CarrierTransform = Store.GetTransforms()[CarrierIndex];
				Transform.Location = CarrierTransform.Location;
				Transform.Yaw = CarrierTransform.Yaw;
				Motion.Speed = 0.f;
				continue;
			}
			Store.GetStatesMutable()[i].Carrier = FMilVehicleId();	// Traeger weg: Fahrzeug steht wieder selbst
		}
		const MilSim::VehicleMovement::FStepResult Result = MilSim::VehicleMovement::Step(Transform, Motion, Definition->Movement, SpeedFactor, bCanDrive, StepSeconds);
		// Tarnen (TA-M2): im Stand waechst die Tarnung, beim Fahren faellt das Netz weg (Zweige bleiben) und die Arbeit endet
		if (Definition->Category == EMilVehicleCategory::Land)
		{
			// NA-M2: Waerme - steigt in Fahrt, faellt im Stand
			State.Heat = MilSim::Perception::StepHeat(State.Heat, State.bEngineOn, FMath::Abs(Motion.Speed) > 50.f, StepSeconds);
			if (FMath::Abs(Motion.Speed) > 50.f)
			{
				State.CamoSeconds = FMath::Min(State.CamoSeconds, MilSim::Perception::MakeshiftCamoSeconds);
				State.bCamouflaging = false;
			}
			else if (State.bCamouflaging && !State.bDestroyed)
			{
				State.CamoSeconds = FMath::Min(State.CamoSeconds + StepSeconds, MilSim::Perception::NetCamoSeconds);
				State.bCamouflaging = State.CamoSeconds < MilSim::Perception::NetCamoSeconds;
			}
		}
		if (Result.Distance > 0.f && Definition->Category == EMilVehicleCategory::Land
			&& FVector::DistSquared2D(Transform.Location, LastGroundTrace[i]) > FMath::Square(200.f))
		{
			LastGroundTrace[i] = Transform.Location;
			// Bodenhoehe: aus dem Hoehenfeld der Weltbeschreibung (W-M2), sonst Spurabfrage (WorldStatic von oben)
			if (WorldSubsystem && WorldSubsystem->HasRelief())
			{
				Transform.Location.Z = WorldSubsystem->GetHeightAt(Transform.Location, Transform.Location.Z);
			}
			else
			{
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(MilVehicleGround), false);
				if (GetWorld()->LineTraceSingleByChannel(Hit, Transform.Location + FVector(0.f, 0.f, 300.f), Transform.Location - FVector(0.f, 0.f, 1000.f), ECC_WorldStatic, Params))
				{
					Transform.Location.Z = Hit.ImpactPoint.Z;
				}
			}
		}
		// Anlanden (B-M2): Am Ufer angekommen steigen Mitfahrer und Besatzung aus - der Bootsfuehrer bleibt an Bord,
		// damit das Boot wieder ablegen kann (Konzept Paragraph 2.2).
		if (Motion.bBeaching && !Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) && FMath::Abs(Motion.Speed) < 20.f)
		{
			Motion.bBeaching = false;
			if (CrewSubsystem)
			{
				const int32 Landed = CrewSubsystem->DisembarkAtShore(Store.GetIdentities()[i].Id, Motion.BeachTarget);
				UE_LOG(LogMilSim, Log, TEXT("Angelandet: %s setzt %d Soldaten bei %s ab"),
					*Store.GetIdentities()[i].Id.ToString(), Landed, *Motion.BeachTarget.ToCompactString());
			}
		}
		MilSim::VehicleMovement::ConsumeFuel(State, Definition->Fuel, Result.Distance, Factors.FuelFactor, StepSeconds);
		NoiseRanges[i] = MilSim::VehicleMovement::NoiseRange(Definition->Noise, State.bEngineOn, FMath::Abs(Motion.Speed) > 50.f, Factors.NoiseFactor);
	}
}

float UMilVehicleMovementSubsystem::GetBandAltitude(EMilAltitudeBand Band) const
{
	return MilSim::Air::BandAltitude(Band, GetDefault<UMilSimSettings>()->AirBands);
}

int32 UMilVehicleMovementSubsystem::SetAltitudeBand(TConstArrayView<FMilVehicleId> Vehicles, EMilAltitudeBand Band)
{
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	int32 Changed = 0;
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const int32 Index = Store.IndexOf(Vehicle);
		if (Index == INDEX_NONE || Store.GetStates()[Index].bDestroyed || Store.GetDefinitions()[Index]->Category != EMilVehicleCategory::Air)
		{
			continue;
		}
		Store.GetMotionsMutable()[Index].Band = Band;
		++Changed;
	}
	if (Changed > 0)
	{
		UE_LOG(LogMilSim, Log, TEXT("Hoehenstufe: %d Luftfahrzeuge auf %s"), Changed, *UEnum::GetValueAsString(Band));
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		if (const int32 Index = Store.IndexOf(Vehicle); Index != INDEX_NONE)
		{
			Store.GetMotionsMutable()[Index].BaseBand = Band; // befohlene Stufe ist auch die Deckungsstufe (C-M3)
			Store.GetMotionsMutable()[Index].PopUpLeft = 0.f;
		}
	}
	}
	return Changed;
}

void UMilVehicleMovementSubsystem::UpdatePopUp(float StepSeconds)
{
	// Kampfhubschrauber (C-M3): Deckungsflug im Tiefflug; ist ein bekanntes gegnerisches Fahrzeug in Reichweite, aber durch Gelaende
	// bzw. Bauwerke verdeckt, steigt der Hubschrauber kurz (Pop-up), feuert und sinkt wieder ab.
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	PoppedUp = 0;
	PopUpAccumulator += StepSeconds;
	const bool bCheckNow = PopUpAccumulator >= 1.f; // Sichtpruefung nur 1 Hz
	const UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	for (int32 v = 0; v < Store.Num(); ++v)
	{
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[v];
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[v];
		if (!Definition || !Definition->Flight.bPopUpAttack || Store.GetStates()[v].bDestroyed || !Motion.bAirborne)
		{
			continue;
		}
		if (Motion.PopUpLeft > 0.f)
		{
			++PoppedUp;
			// Die Zeit im Pop-up zaehlt erst oben: das Steigen soll sie nicht aufbrauchen
			if (Motion.Altitude >= GetBandAltitude(Motion.Band) * 0.9f)
			{
				Motion.PopUpLeft -= StepSeconds;
			}
			if (Motion.PopUpLeft <= 0.f)
			{
				Motion.PopUpLeft = 0.f;
				Motion.Band = Motion.BaseBand; // wieder in Deckung
				UE_LOG(LogMilSim, Log, TEXT("%s sinkt nach dem Pop-up zurueck"), *Store.GetIdentities()[v].Id.ToString());
			}
			continue;
		}
		if (!bCheckNow || Motion.Band != EMilAltitudeBand::NapOfEarth || !CanDriveIndex(v))
		{
			continue;
		}
		// Bekanntes gegnerisches Fahrzeug in Reichweite?
		const FMilContactList* Known = Perception ? Perception->FindContacts(Store.GetIdentities()[v].Faction) : nullptr;
		if (!Known)
		{
			continue;
		}
		const FVector Eye = Store.GetTransforms()[v].Location;
		const FMilVehicleStore& ConstStore = Store;
		bool bHidden = false;
		for (int32 t = 0; t < ConstStore.Num() && !bHidden; ++t)
		{
			if (ConstStore.GetIdentities()[t].Faction == ConstStore.GetIdentities()[v].Faction || ConstStore.GetStates()[t].bDestroyed
				|| !Known->FindVehicle(ConstStore.GetIdentities()[t].Id))
			{
				continue;
			}
			const FVector Target = ConstStore.GetTransforms()[t].Location + FVector(0.f, 0.f, ConstStore.GetDefinitions()[t]->Dimensions.Z * 0.5f);
			if (FVector::DistSquared(Eye, Target) > FMath::Square(Definition->Flight.PopUpRange))
			{
				continue;
			}
			// Verdeckt? Dann lohnt das Steigen
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MilPopUp), false);
			bHidden = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_WorldStatic, Params);
		}
		if (bHidden)
		{
			Motion.BaseBand = Motion.Band;
			Motion.Band = EMilAltitudeBand::Low;
			Motion.PopUpLeft = Definition->Flight.PopUpSeconds;
			++PoppedUp;
			UE_LOG(LogMilSim, Log, TEXT("%s steigt zum Pop-up-Angriff"), *Store.GetIdentities()[v].Id.ToString());
		}
	}
	if (bCheckNow)
	{
		PopUpAccumulator = 0.f;
	}
}
