#include "MilVehicleMovementSubsystem.h"
#include "Engine/World.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilNavigationUtils.h"
#include "MilSimLog.h"
#include "MilSurfaceSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovement.h"
#include "MilGridPath.h"
#include "MilFlight.h"
#include "MilVehicleSubsystem.h"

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
	return Fraction >= 0.5f ? 1.f : FMath::Lerp(0.3f, 1.f, Fraction / 0.5f);
}

bool UMilVehicleMovementSubsystem::CanDriveIndex(int32 VehicleIndex) const
{
	const FMilVehicleStore& Store = VehicleSubsystem->GetStore();
	const FMilVehicleState& State = Store.GetStates()[VehicleIndex];
	return !State.bDestroyed && State.Fuel > 0.f && ComputeMobilityFactor(VehicleIndex) > 0.f
		&& CrewSubsystem->CanDrive(Store.GetIdentities()[VehicleIndex].Id);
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

int32 UMilVehicleMovementSubsystem::ExecuteMove(TConstArrayView<FMilVehicleId> Vehicles, const FVector& Target, bool bFast, float BackOffset)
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
	// Reihenfolge nach Seitenlage (wer rechts steht, faehrt rechts) -> keine Kreuzungen
	Centroid /= Indices.Num();
	FVector Direction = (Target - Centroid) * FVector(1.f, 1.f, 0.f);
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
		FVector Goal = Target + Right * ((k - (Indices.Num() - 1) * 0.5f) * Spacing) - Direction * BackOffset;
		FVector Projected;
		if (Store.GetDefinitions()[Index]->Category == EMilVehicleCategory::Land
			&& MilSim::Navigation::ProjectForAgent(GetWorld(), Goal, NavAgentRadius, NavAgentHeight, Projected))
		{
			Goal = Projected;
		}
		Motion.Waypoints.Reset();
		Motion.NextWaypoint = 0;
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
		if (Definition->Category == EMilVehicleCategory::Water)
		{
			// Boot (P5-M6): Weg ueber Wasser, Ziel = naechster Wasserpunkt (Anlegen am Ufer)
			if (!FindWaterPath(Transform.Location, Goal, Motion.Waypoints))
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
		else if (!MilSim::Navigation::FindPathForAgent(GetWorld(), Transform.Location, Goal, NavAgentRadius, NavAgentHeight, Motion.Waypoints)
			|| Motion.Waypoints.IsEmpty())
		{
			Motion.Waypoints = { Goal }; // ohne Navmesh: gerade Linie
		}
		Motion.DesiredSpeed = bFast ? Definition->Movement.MaxSpeed : Definition->Movement.CruiseSpeed;
		Motion.TargetLocation = Goal;
	}
	UE_LOG(LogMilSim, Log, TEXT("Fahrbefehl: %d Fahrzeuge zu %s%s"), Indices.Num(), *Target.ToCompactString(),
		BackOffset > 0.f ? TEXT(" (folgen der Gruppe)") : TEXT(""));
	return Indices.Num();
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

bool UMilVehicleMovementSubsystem::FindWaterPath(const FVector& Start, const FVector& Goal, TArray<FVector>& OutWaypoints)
{
	OutWaypoints.Reset();
	auto CellOf = [](const FVector& L) { return FIntPoint(FMath::FloorToInt(L.X / WaterCellSize), FMath::FloorToInt(L.Y / WaterCellSize)); };
	auto CellCenter = [&](const FIntPoint& C) { return FVector((C.X + 0.5f) * WaterCellSize, (C.Y + 0.5f) * WaterCellSize, Start.Z); };
	auto Passable = [&](const FIntPoint& C) { return IsWater(CellCenter(C)); };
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
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		if (FMilVehicleMotion* Motion = VehicleSubsystem->GetStoreMutable().FindMotionMutable(Vehicle))
		{
			Motion->Waypoints.Reset();
			Motion->NextWaypoint = 0;
		}
	}
}

void UMilVehicleMovementSubsystem::SimulateStep(float StepSeconds)
{
	FMilVehicleStore& Store = VehicleSubsystem->GetStoreMutable();
	NoiseRanges.SetNumZeroed(Store.Num());
	Surfaces.SetNum(Store.Num());
	if (LastGroundTrace.Num() != Store.Num())
	{
		LastGroundTrace.Init(FVector(TNumericLimits<float>::Max()), Store.Num());
	}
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
			const MilSim::Flight::FStepResult Flight = MilSim::Flight::Step(Transform, Motion, Definition->Movement, Definition->Flight,
				bCanDrive && ComputeMobilityFactor(i) > 0.f, GroundZ, StepSeconds);
			MilSim::VehicleMovement::ConsumeFuel(State, Definition->Fuel, Flight.Distance, 1.f, StepSeconds);
			NoiseRanges[i] = MilSim::VehicleMovement::NoiseRange(Definition->Noise, State.bEngineOn, Motion.bAirborne, 1.f);
			continue;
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
		const bool bWaterAhead = IsWater(Ahead);
		const float MediumFactor = Definition->Category == EMilVehicleCategory::Water ? (bWaterAhead ? 1.f : 0.f) : (bWaterAhead ? 0.f : 1.f);
		const float SpeedFactor = Factors.SpeedFactor * ComputeMobilityFactor(i) * MediumFactor;
		if (MediumFactor <= 0.f && Motion.Speed > 0.f)
		{
			Motion.Speed = 0.f; // Ufer bzw. Wasserrand: anhalten
			Motion.Waypoints.Reset();
			Motion.NextWaypoint = 0;
		}
		const MilSim::VehicleMovement::FStepResult Result = MilSim::VehicleMovement::Step(Transform, Motion, Definition->Movement, SpeedFactor, bCanDrive, StepSeconds);
		if (Result.Distance > 0.f && Definition->Category == EMilVehicleCategory::Land
			&& FVector::DistSquared2D(Transform.Location, LastGroundTrace[i]) > FMath::Square(200.f))
		{
			LastGroundTrace[i] = Transform.Location;
			// Bodenhoehe (WorldStatic von oben)
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(MilVehicleGround), false);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Transform.Location + FVector(0.f, 0.f, 300.f), Transform.Location - FVector(0.f, 0.f, 1000.f), ECC_WorldStatic, Params))
			{
				Transform.Location.Z = Hit.ImpactPoint.Z;
			}
		}
		MilSim::VehicleMovement::ConsumeFuel(State, Definition->Fuel, Result.Distance, Factors.FuelFactor, StepSeconds);
		NoiseRanges[i] = MilSim::VehicleMovement::NoiseRange(Definition->Noise, State.bEngineOn, FMath::Abs(Motion.Speed) > 50.f, Factors.NoiseFactor);
	}
}
