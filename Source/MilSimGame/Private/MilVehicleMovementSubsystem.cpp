#include "MilVehicleMovementSubsystem.h"
#include "Engine/World.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilNavigationUtils.h"
#include "MilSimLog.h"
#include "MilSurfaceSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovement.h"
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
		if (MilSim::Navigation::ProjectForAgent(GetWorld(), Goal, NavAgentRadius, NavAgentHeight, Projected))
		{
			Goal = Projected;
		}
		Motion.Waypoints.Reset();
		Motion.NextWaypoint = 0;
		if (!MilSim::Navigation::FindPathForAgent(GetWorld(), Transform.Location, Goal, NavAgentRadius, NavAgentHeight, Motion.Waypoints)
			|| Motion.Waypoints.IsEmpty())
		{
			Motion.Waypoints = { Goal }; // ohne Navmesh: gerade Linie
		}
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
		Motion.DesiredSpeed = bFast ? Definition->Movement.MaxSpeed : Definition->Movement.CruiseSpeed;
		Motion.TargetLocation = Goal;
	}
	UE_LOG(LogMilSim, Log, TEXT("Fahrbefehl: %d Fahrzeuge zu %s%s"), Indices.Num(), *Target.ToCompactString(),
		BackOffset > 0.f ? TEXT(" (folgen der Gruppe)") : TEXT(""));
	return Indices.Num();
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
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const UMilVehicleDefinition* Definition = Store.GetDefinitions()[i];
		FMilVehicleState& State = Store.GetStatesMutable()[i];
		FMilVehicleTransform& Transform = Store.GetTransformsMutable()[i];
		FMilVehicleMotion& Motion = Store.GetMotionsMutable()[i];
		if (Definition->Category != EMilVehicleCategory::Land)
		{
			continue; // Wasser/Luft folgen in P5-M6/M7
		}
		const bool bCanDrive = CanDriveIndex(i);
		// Motor laeuft, solange ein Fahrer an Bord ist und Kraftstoff vorhanden ist
		State.bEngineOn = !State.bDestroyed && State.Fuel > 0.f && CrewSubsystem->CanDrive(Store.GetIdentities()[i].Id);
		const FGameplayTag Surface = SurfaceSubsystem->GetSurfaceAt(Transform.Location);
		Surfaces[i] = Surface;
		const FMilSurfaceFactors Factors = MilSim::VehicleMovement::FindSurfaceFactors(*Definition, Surface);
		const float SpeedFactor = Factors.SpeedFactor * ComputeMobilityFactor(i);
		const MilSim::VehicleMovement::FStepResult Result = MilSim::VehicleMovement::Step(Transform, Motion, Definition->Movement, SpeedFactor, bCanDrive, StepSeconds);
		if (Result.Distance > 0.f)
		{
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
