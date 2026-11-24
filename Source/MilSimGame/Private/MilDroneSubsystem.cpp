#include "MilDroneSubsystem.h"
#include "Engine/World.h"
#include "MilAirDefenseSubsystem.h"
#include "MilAirMunition.h"
#include "MilCombatSubsystem.h"
#include "MilWeaponCycle.h"
#include "MilPerceptionSubsystem.h"
#include "MilSimLog.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"

bool UMilDroneSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

const FMilDroneState* UMilDroneSubsystem::Find(FMilVehicleId Drone) const
{
	return Drones.FindByPredicate([Drone](const FMilDroneState& S) { return S.Drone == Drone; });
}

bool UMilDroneSubsystem::Deploy(FMilVehicleId Drone, FMilUnitId Operator, FString* OutReason, bool bFromGround)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const int32 Index = Vehicles ? Vehicles->GetStore().IndexOf(Drone) : INDEX_NONE;
	if (Index == INDEX_NONE)
	{
		return Fail(TEXT("Drohne nicht vorhanden"));
	}
	const UMilVehicleDefinition* Definition = Vehicles->GetStore().GetDefinitions()[Index];
	if (!Definition || Definition->Category != EMilVehicleCategory::Air || !Definition->Drone.bIsDrone)
	{
		return Fail(TEXT("kein Drohnentyp"));
	}
	if (Drones.ContainsByPredicate([Drone](const FMilDroneState& S) { return S.Drone == Drone; }))
	{
		return Fail(TEXT("Drohne schon in Betrieb"));
	}
	FMilDroneState& State = Drones.AddDefaulted_GetRef();
	State.Drone = Drone;
	State.Faction = Vehicles->GetStore().GetIdentities()[Index].Faction;
	State.Operator = Operator;
	State.RoundsLeft = Definition->Drone.Rounds;
	State.bExpendable = Definition->Drone.bExpendable;
	// Drohnen fliegen vom Start an (kein Pilot an Bord: vom Bediener gefuehrt)
	FMilVehicleStore& Store = Vehicles->GetStoreMutable();
	Store.GetStatesMutable()[Index].bAutonomous = true;
	FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
	Motion.Band = EMilAltitudeBand::Low;
	Motion.BaseBand = EMilAltitudeBand::Low;
	if (!bFromGround)
	{
		Motion.bAirborne = true;
		if (const UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>())
		{
			Motion.Altitude = Movement->GetBandAltitude(EMilAltitudeBand::Low);
		}
	}
	Motion.DesiredSpeed = Definition->Movement.CruiseSpeed;
	++Launches;
	UE_LOG(LogMilSim, Log, TEXT("Drohne %s in Betrieb (%d Waffen%s)"), *Drone.ToString(), State.RoundsLeft,
		State.bExpendable ? TEXT(", stuerzt sich ins Ziel") : TEXT(""));
	return true;
}

bool UMilDroneSubsystem::Recall(FMilVehicleId Drone)
{
	FMilDroneState* State = Drones.FindByPredicate([Drone](const FMilDroneState& S) { return S.Drone == Drone; });
	if (!State)
	{
		return false;
	}
	State->Task = EMilDroneTask::Landing;
	State->TargetVehicle = FMilVehicleId();
	UE_LOG(LogMilSim, Log, TEXT("Drohne %s kehrt zum Trupp zurueck und landet"), *Drone.ToString());
	return true;
}

bool UMilDroneSubsystem::Loiter(FMilVehicleId Drone, const FVector& Center, FString* OutReason)
{
	FMilDroneState* State = Drones.FindByPredicate([Drone](const FMilDroneState& S) { return S.Drone == Drone; });
	if (!State)
	{
		if (OutReason) { *OutReason = TEXT("Drohne nicht in Betrieb"); }
		return false;
	}
	State->Task = EMilDroneTask::Loiter;
	State->Center = Center;
	State->TargetVehicle = FMilVehicleId();
	UE_LOG(LogMilSim, Log, TEXT("Drohne %s klaert ueber %s auf"), *Drone.ToString(), *Center.ToCompactString());
	return true;
}

bool UMilDroneSubsystem::AssignTarget(FMilVehicleId Drone, const FVector& Target, FMilVehicleId TargetVehicle, FString* OutReason)
{
	FMilDroneState* State = Drones.FindByPredicate([Drone](const FMilDroneState& S) { return S.Drone == Drone; });
	if (!State)
	{
		if (OutReason) { *OutReason = TEXT("Drohne nicht in Betrieb"); }
		return false;
	}
	if (State->RoundsLeft <= 0 && !State->bExpendable)
	{
		if (OutReason) { *OutReason = TEXT("keine Waffen mehr an Bord"); }
		return false;
	}
	State->Task = EMilDroneTask::Attack;
	State->Center = Target;
	State->TargetVehicle = TargetVehicle;
	UE_LOG(LogMilSim, Log, TEXT("Drohne %s greift %s an"), *Drone.ToString(), *Target.ToCompactString());
	return true;
}

bool UMilDroneSubsystem::HasLink(const FMilDroneState& State) const
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const int32 Index = Vehicles ? Vehicles->GetStore().IndexOf(State.Drone) : INDEX_NONE;
	if (!Units || Index == INDEX_NONE)
	{
		return false;
	}
	// Stoergeraet der Gegenseite (A-M12): im Wirkradius bricht die Funkverbindung, auch bei Satellitenverbindung
	if (const UMilAirDefenseSubsystem* AirDefense = GetWorld()->GetSubsystem<UMilAirDefenseSubsystem>())
	{
		if (AirDefense->IsJammed(State.Faction, Vehicles->GetStore().GetTransforms()[Index].Location))
		{
			return false;
		}
	}
	const float Range = Vehicles->GetStore().GetDefinitions()[Index]->Drone.ControlRange;
	if (Range <= 0.f)
	{
		return true; // ohne Begrenzung (z. B. Satellitenverbindung)
	}
	const int32 OperatorIndex = Units->GetStore().IndexOf(State.Operator);
	if (OperatorIndex == INDEX_NONE || !Units->GetStore().CanAct(State.Operator))
	{
		return false; // Bediener ausgefallen
	}
	return FVector::DistSquared2D(Units->GetStore().GetTransforms()[OperatorIndex].Location,
		Vehicles->GetStore().GetTransforms()[Index].Location) <= FMath::Square(Range);
}

void UMilDroneSubsystem::SimulateStep(float StepSeconds)
{
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	if (!Vehicles)
	{
		return;
	}
	for (int32 d = Drones.Num() - 1; d >= 0; --d)
	{
		const int32 Index = Vehicles->GetStore().IndexOf(Drones[d].Drone);
		if (Index == INDEX_NONE || Vehicles->GetStore().GetStates()[Index].bDestroyed)
		{
			UE_LOG(LogMilSim, Log, TEXT("Drohne %s ausgefallen"), *Drones[d].Drone.ToString());
			Drones.RemoveAtSwap(d, EAllowShrinking::No);
			continue;
		}
		UpdateDrone(Drones[d], StepSeconds);
		if (Drones[d].bLanded)
		{
			// Gelandet: ohne Bediener an Bord steht sie wieder still, bis sie neu gestartet wird
			Vehicles->GetStoreMutable().GetStatesMutable()[Index].bAutonomous = false;
			++Landings;
			UE_LOG(LogMilSim, Log, TEXT("Drohne %s beim Trupp gelandet"), *Drones[d].Drone.ToString());
			Drones.RemoveAtSwap(d, EAllowShrinking::No);
		}
	}
}

void UMilDroneSubsystem::UpdateDrone(FMilDroneState& State, float StepSeconds)
{
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	FMilVehicleStore& Store = Vehicles->GetStoreMutable();
	const int32 Index = Store.IndexOf(State.Drone);
	const UMilVehicleDefinition* Definition = Store.GetDefinitions()[Index];
	FMilVehicleMotion& Motion = Store.GetMotionsMutable()[Index];
	const FVector Location = Store.GetTransforms()[Index].Location;
	// Verbindung verloren: zurueck zum Bediener (bzw. stehen bleiben, wenn keiner da ist)
	if (State.Task != EMilDroneTask::Returning && State.Task != EMilDroneTask::Landing && !HasLink(State))
	{
		State.Task = EMilDroneTask::Returning;
		if (UMilAirDefenseSubsystem* AirDefense = GetWorld()->GetSubsystem<UMilAirDefenseSubsystem>())
		{
			AirDefense->NotifyLinkBroken();	// A-M12: Zaehler fuer die Abnahme
		}
		UE_LOG(LogMilSim, Log, TEXT("Drohne %s: Verbindung verloren, kehrt zurueck"), *State.Drone.ToString());
	}
	// Ziel nachfuehren
	if (const int32 TV = Store.IndexOf(State.TargetVehicle); TV != INDEX_NONE && !Store.GetStates()[TV].bDestroyed)
	{
		State.Center = Store.GetTransforms()[TV].Location;
	}
	switch (State.Task)
	{
	case EMilDroneTask::Loiter:
	{
		// Kreisbahn ueber dem Ort; die Drohne meldet, was sie sieht
		State.Angle = FRotator::NormalizeAxis(State.Angle + 30.f * StepSeconds);
		const FVector Point = State.Center + FRotator(0.f, State.Angle, 0.f).Vector() * LoiterRadius;
		Motion.Waypoints = { Point };
		Motion.NextWaypoint = 0;
		State.ScanSeconds -= StepSeconds;
		if (State.ScanSeconds <= 0.f)
		{
			State.ScanSeconds = ScanInterval;
			Scan(State);
		}
		return;
	}
	case EMilDroneTask::Attack:
	{
		Motion.Waypoints = { State.Center };
		Motion.NextWaypoint = 0;
		State.AttackCooldown -= StepSeconds;
		State.ScanSeconds -= StepSeconds;
		if (State.ScanSeconds <= 0.f)
		{
			State.ScanSeconds = ScanInterval;
			Scan(State);
		}
		const float Distance = static_cast<float>(FVector::Dist2D(Location, State.Center));
		if (State.bExpendable)
		{
			// Loitering Munition / FPV: stuerzt sich ins Ziel
			if (Distance <= ImpactRange)
			{
				if (UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>())
				{
					FMilAirRelease Release;
					Release.Munition = Definition->Drone.Munition;
					Release.Count = 1;
					Release.Spacing = 0.f;
					Release.ReleaseLocation = Location;
					Release.Direction = FRotator(0.f, Store.GetTransforms()[Index].Yaw, 0.f).Vector();
					Release.Target = State.Center;
					Release.TargetVehicle = State.TargetVehicle;
					Release.bMarked = true; // der Bediener steuert bis zum Einschlag
					Release.Faction = State.Faction;
					Release.Seed = Index * 104729;
					Combat->ReleaseAirMunition(Release);
				}
				UE_LOG(LogMilSim, Log, TEXT("Drohne %s schlaegt im Ziel ein"), *State.Drone.ToString());
				Vehicles->RemoveVehicle(State.Drone);
				State.Task = EMilDroneTask::Idle;
			}
			return;
		}
		if (Distance <= AttackRange && State.RoundsLeft > 0 && State.AttackCooldown <= 0.f && Definition->Drone.Munition)
		{
			if (UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>())
			{
				FMilAirRelease Release;
				Release.Munition = Definition->Drone.Munition;
				Release.Count = 1;
				Release.Spacing = 0.f;
				Release.ReleaseLocation = Location;
				Release.Direction = (State.Center - Location).GetSafeNormal2D();
				Release.Speed = FMath::Abs(Motion.Speed);
				Release.Target = State.Center;
				Release.TargetVehicle = State.TargetVehicle;
				Release.bMarked = true; // die Drohne haelt das Ziel im Visier
				Release.Faction = State.Faction;
				Release.Seed = Index * 104729 + State.RoundsLeft;
				Combat->ReleaseAirMunition(Release);
			}
			--State.RoundsLeft;
			State.AttackCooldown = AttackCooldownSeconds;
			UE_LOG(LogMilSim, Log, TEXT("Kampfdrohne %s feuert (noch %d Waffen)"), *State.Drone.ToString(), State.RoundsLeft);
			if (State.RoundsLeft <= 0)
			{
				State.Task = EMilDroneTask::Loiter; // ohne Waffen weiter aufklaeren
			}
		}
		return;
	}
	case EMilDroneTask::Landing:
	{
		// Zum Bediener; ueber ihm setzt das Schwebeflugmodell von selbst senkrecht auf
		const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
		const int32 OperatorIndex = Units ? Units->GetStore().IndexOf(State.Operator) : INDEX_NONE;
		const FVector Home = OperatorIndex != INDEX_NONE ? Units->GetStore().GetTransforms()[OperatorIndex].Location + FVector(300.f, 0.f, 0.f) : Location;
		if (FVector::Dist2D(Location, Home) > LandingRadius)
		{
			Motion.Waypoints = { Home };
			Motion.NextWaypoint = 0;
		}
		else if (Motion.Waypoints.IsEmpty() && Motion.bAirborne)
		{
			Motion.Waypoints = { Location };	// angekommen: senkrecht aufsetzen
			Motion.NextWaypoint = 0;
		}
		State.bLanded = !Motion.bAirborne && FVector::Dist2D(Location, Home) <= LandingRadius;
		return;
	}
	case EMilDroneTask::Returning:
	{
		const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
		const int32 OperatorIndex = Units ? Units->GetStore().IndexOf(State.Operator) : INDEX_NONE;
		if (OperatorIndex != INDEX_NONE)
		{
			Motion.Waypoints = { Units->GetStore().GetTransforms()[OperatorIndex].Location };
			Motion.NextWaypoint = 0;
			if (HasLink(State))
			{
				State.Task = EMilDroneTask::Loiter; // Verbindung wieder da
				State.Center = Store.GetTransforms()[Index].Location;
			}
		}
		return;
	}
	default:
		return;
	}
}

void UMilDroneSubsystem::Scan(FMilDroneState& State)
{
	// Aufklaerung: was die Drohne von oben sieht, wird Kontakt der eigenen Seite
	UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const int32 Index = Vehicles ? Vehicles->GetStore().IndexOf(State.Drone) : INDEX_NONE;
	if (!Perception || !Units || Index == INDEX_NONE)
	{
		return;
	}
	const float Range = Vehicles->GetStore().GetDefinitions()[Index]->Perception.SightRange;
	const FVector Eye = Vehicles->GetStore().GetTransforms()[Index].Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilDroneScan), false);
	const FMilUnitStore& Store = Units->GetStore();
	// Leistung: je Durchgang nur ein Ausschnitt (Sichtlinien sind teuer); der Zeiger wandert reihum weiter
	int32 Traces = ScanTraceBudget;
	const int32 Num = Store.Num();
	for (int32 Step = 0; Step < Num && Traces > 0; ++Step)
	{
		const int32 i = (State.ScanCursor + Step) % Num;
		State.ScanCursor = (i + 1) % Num;
		if (Store.GetIdentities()[i].Faction == State.Faction || !MilSim::Health::CanAct(Store.GetHealth()[i]))
		{
			continue;
		}
		const FVector Target = Store.GetTransforms()[i].Location + FVector(0.f, 0.f, 80.f);
		if (FVector::DistSquared(Eye, Target) > FMath::Square(Range))
		{
			continue;
		}
		FHitResult Hit;
		--Traces;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_WorldStatic, Params))
		{
			Perception->ReportSeen(State.Faction, Store.GetIdentities()[i].Id, Store.GetTransforms()[i].Location,
				static_cast<float>(FVector::Dist(Eye, Target)) / FMath::Max(1.f, Range * MilSim::Perception::DroneOpticsFactor));	// TA-M5
			++ContactsReported;
		}
	}
	const FMilVehicleStore& VStore = Vehicles->GetStore();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		if (VStore.GetIdentities()[v].Faction == State.Faction || VStore.GetStates()[v].bDestroyed)
		{
			continue;
		}
		const FVector Target = VStore.GetTransforms()[v].Location + FVector(0.f, 0.f, VStore.GetDefinitions()[v]->Dimensions.Z * 0.5f);
		if (FVector::DistSquared(Eye, Target) > FMath::Square(Range))
		{
			continue;
		}
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Target, ECC_WorldStatic, Params))
		{
			Perception->ReportVehicleSeen(State.Faction, VStore.GetIdentities()[v].Id, VStore.GetTransforms()[v].Location,
				static_cast<float>(FVector::Dist(Eye, Target)) / FMath::Max(1.f, Range * MilSim::Perception::DroneOpticsFactor));	// TA-M5
			++ContactsReported;
		}
	}
}
