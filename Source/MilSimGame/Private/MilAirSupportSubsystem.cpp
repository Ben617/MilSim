#include "MilAirSupportSubsystem.h"
#include "Engine/World.h"
#include "MilAirMunition.h"
#include "MilCombatSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "EngineUtils.h"

bool UMilAirSupportSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilAirSupportSubsystem::SetStock(const FMilAirSupportStock& Stock)
{
	if (FMilAirSupportStock* Existing = Stocks.FindByPredicate([&](const FMilAirSupportStock& S) { return S.Faction == Stock.Faction; }))
	{
		*Existing = Stock;
		return;
	}
	Stocks.Add(Stock);
}

const FMilAirSupportStock* UMilAirSupportSubsystem::FindStock(const FGameplayTag& Faction) const
{
	return Stocks.FindByPredicate([&](const FMilAirSupportStock& S) { return S.Faction == Faction; });
}

int32 UMilAirSupportSubsystem::GetMissionsLeft(const FGameplayTag& Faction) const
{
	const FMilAirSupportStock* Stock = FindStock(Faction);
	return Stock ? Stock->Missions : 0;
}

int32 UMilAirSupportSubsystem::NumActiveMissions() const
{
	int32 Count = 0;
	for (const FMilAirMission& Mission : Missions)
	{
		Count += Mission.State != EMilAirMissionState::Finished ? 1 : 0;
	}
	return Count;
}

const FMilAirMission* UMilAirSupportSubsystem::FindMission(int32 MissionId) const
{
	return Missions.FindByPredicate([MissionId](const FMilAirMission& M) { return M.Id == MissionId; });
}

// Eintrittspunkt am Kartenrand: vom Ziel aus nach aussen bis ueber den Rand des Navmesh-Bereichs
FVector UMilAirSupportSubsystem::MapEdgePoint(const FVector& Target) const
{
	FBox Bounds(ForceInit);
	for (TActorIterator<ANavMeshBoundsVolume> It(GetWorld()); It; ++It)
	{
		Bounds += It->GetComponentsBoundingBox(true);
	}
	const float Distance = Bounds.IsValid ? static_cast<float>(Bounds.GetExtent().GetMax()) + 20000.f : 60000.f;
	// Anflug aus Westen (fester Anflugsektor; spaeter aus dem Szenario)
	return Target + FVector(-Distance, 0.f, 0.f);
}

int32 UMilAirSupportSubsystem::RequestStrike(const FGameplayTag& Faction, const FVector& Target, FMilVehicleId TargetVehicle, FString* OutReason)
{
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung: %s"), Reason); return INDEX_NONE; };
	FMilAirSupportStock* Stock = Stocks.FindByPredicate([&](const FMilAirSupportStock& S) { return S.Faction == Faction; });
	if (!Stock || Stock->Missions <= 0)
	{
		return Fail(TEXT("keine Einsaetze mehr verfuegbar"));
	}
	const UMilVehicleDefinition* Aircraft = Stock->Aircraft.LoadSynchronous();
	const UMilAirLoadout* Loadout = Stock->Loadout.LoadSynchronous();
	if (!Aircraft || !Loadout)
	{
		return Fail(TEXT("Flugzeug oder Beladung fehlt"));
	}
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	if (!Vehicles || !Movement)
	{
		return Fail(TEXT("Fahrzeugsystem fehlt"));
	}
	--Stock->Missions;
	FMilAirMission& Mission = Missions.AddDefaulted_GetRef();
	Mission.Id = NextMissionId++;
	Mission.Faction = Faction;
	Mission.Loadout = Loadout;
	Mission.Target = Target;
	Mission.TargetVehicle = TargetVehicle;
	Mission.State = EMilAirMissionState::Approaching;
	Mission.StateSeconds = Stock->ApproachSeconds;
	Mission.StationLeft = Stock->StationSeconds;
	Mission.RoundsLeft = Loadout->TotalRounds();
	Mission.Entry = MapEdgePoint(Target);
	// Das Flugzeug erscheint erst am Ende des Anflugs (bis dahin ist es ausserhalb der Karte)
	UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung angefordert: %s auf %s, Anflug %.0f s, %d Waffen (noch %d Einsaetze)"),
		*Loadout->DisplayName.ToString(), *Target.ToCompactString(), Stock->ApproachSeconds, Mission.RoundsLeft, Stock->Missions);
	return Mission.Id;
}

bool UMilAirSupportSubsystem::AssignTarget(int32 MissionId, const FVector& Target, FMilVehicleId TargetVehicle)
{
	FMilAirMission* Mission = Missions.FindByPredicate([MissionId](const FMilAirMission& M) { return M.Id == MissionId; });
	if (!Mission || Mission->State == EMilAirMissionState::Finished || Mission->RoundsLeft <= 0)
	{
		return false;
	}
	Mission->Target = Target;
	Mission->TargetVehicle = TargetVehicle;
	Mission->bAttackPending = true;
	UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: neues Ziel %s"), MissionId, *Target.ToCompactString());
	return true;
}

bool UMilAirSupportSubsystem::MarkTarget(FMilUnitId Marker, const FVector& Location, FMilVehicleId Vehicle, float Seconds, FString* OutReason)
{
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const int32 Index = Units ? Units->GetStore().IndexOf(Marker) : INDEX_NONE;
	if (Index == INDEX_NONE || !Units->GetStore().CanAct(Marker))
	{
		if (OutReason) { *OutReason = TEXT("Markierer nicht handlungsfaehig"); }
		return false;
	}
	static const FGameplayTag Fac = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.ForwardAirControl"), false);
	FGameplayTagContainer Required;
	Required.AddTag(Fac);
	if (!Units->HasAnyAbility(Marker, Required))
	{
		if (OutReason) { *OutReason = TEXT("nur der Fliegerleittrupp kann Ziele markieren"); }
		return false;
	}
	FMilAirMark& Mark = Marks.AddDefaulted_GetRef();
	Mark.Faction = Units->GetStore().GetIdentities()[Index].Faction;
	Mark.Location = Location;
	Mark.Vehicle = Vehicle;
	Mark.Marker = Marker;
	Mark.SecondsLeft = Seconds;
	UE_LOG(LogMilSim, Log, TEXT("Ziel markiert: %s fuer %.0f s"), *Location.ToCompactString(), Seconds);
	return true;
}

bool UMilAirSupportSubsystem::IsMarked(const FGameplayTag& Faction, const FVector& Location, FMilVehicleId Vehicle) const
{
	for (const FMilAirMark& Mark : Marks)
	{
		if (Mark.Faction != Faction || Mark.SecondsLeft <= 0.f)
		{
			continue;
		}
		if ((Vehicle.IsValid() && Mark.Vehicle == Vehicle) || FVector::DistSquared2D(Mark.Location, Location) <= FMath::Square(MarkRadius))
		{
			return true;
		}
	}
	return false;
}

void UMilAirSupportSubsystem::SimulateStep(float StepSeconds)
{
	for (int32 m = Marks.Num() - 1; m >= 0; --m)
	{
		// Markierung erlischt, wenn der Markierer ausfaellt oder die Zeit ablaeuft
		const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
		Marks[m].SecondsLeft -= StepSeconds;
		if (Marks[m].SecondsLeft <= 0.f || (Units && !Units->GetStore().CanAct(Marks[m].Marker)))
		{
			Marks.RemoveAtSwap(m, EAllowShrinking::No);
		}
	}
	for (FMilAirMission& Mission : Missions)
	{
		if (Mission.State != EMilAirMissionState::Finished)
		{
			UpdateMission(Mission, StepSeconds);
		}
	}
	Missions.RemoveAll([](const FMilAirMission& M) { return M.State == EMilAirMissionState::Finished && !M.Aircraft.IsValid(); });
}

void UMilAirSupportSubsystem::UpdateMission(FMilAirMission& Mission, float StepSeconds)
{
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	const FMilAirSupportStock* Stock = FindStock(Mission.Faction);
	if (!Vehicles || !Movement || !Stock)
	{
		Mission.State = EMilAirMissionState::Finished;
		return;
	}
	// Abgeschossen bzw. zerstoert: Einsatz beendet
	if (Mission.Aircraft.IsValid())
	{
		const int32 Index = Vehicles->GetStore().IndexOf(Mission.Aircraft);
		if (Index == INDEX_NONE || Vehicles->GetStore().GetStates()[Index].bDestroyed)
		{
			UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: Flugzeug ausgefallen"), Mission.Id);
			Mission.Aircraft = FMilVehicleId();
			Mission.State = EMilAirMissionState::Finished;
			return;
		}
	}
	switch (Mission.State)
	{
	case EMilAirMissionState::Approaching:
	{
		Mission.StateSeconds -= StepSeconds;
		if (Mission.StateSeconds > 0.f)
		{
			return;
		}
		// Flugzeug erscheint am Kartenrand und fliegt das Ziel an
		const UMilVehicleDefinition* Aircraft = Stock->Aircraft.LoadSynchronous();
		FMilVehicleSpawnParams Params;
		Params.Faction = Mission.Faction;
		Params.Location = Mission.Entry + FVector(0.f, 0.f, Movement->GetBandAltitude(EMilAltitudeBand::High));
		Params.Yaw = (Mission.Target - Mission.Entry).Rotation().Yaw;
		Params.FuelFraction = 1.f;
		Mission.Aircraft = Vehicles->CreateVehicle(*Aircraft, Params);
		const int32 Index = Vehicles->GetStore().IndexOf(Mission.Aircraft);
		if (Index == INDEX_NONE)
		{
			Mission.State = EMilAirMissionState::Finished;
			return;
		}
		Vehicles->GetStoreMutable().GetStatesMutable()[Index].bAutonomous = true; // vom System gefuehrt (keine modellierte Besatzung)
		FMilVehicleMotion& Motion = Vehicles->GetStoreMutable().GetMotionsMutable()[Index];
		Motion.bAirborne = true;
		Motion.Altitude = Movement->GetBandAltitude(EMilAltitudeBand::High);
		Motion.Band = EMilAltitudeBand::High;
		Motion.BaseBand = EMilAltitudeBand::High;
		Motion.Waypoints = { Mission.Target };
		Motion.NextWaypoint = 0;
		Motion.DesiredSpeed = Aircraft->Movement.CruiseSpeed;
		Mission.State = EMilAirMissionState::OnStation;
		Mission.bAttackPending = true;
		UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: Flugzeug ueber dem Gefechtsfeld (Anflug von %s)"), Mission.Id, *Mission.Entry.ToCompactString());
		return;
	}
	case EMilAirMissionState::OnStation:
	{
		const int32 Index = Vehicles->GetStore().IndexOf(Mission.Aircraft);
		if (Index == INDEX_NONE)
		{
			Mission.State = EMilAirMissionState::Finished;
			return;
		}
		const FVector Location = Vehicles->GetStore().GetTransforms()[Index].Location;
		// Ziel nachfuehren (Fahrzeug) und loesen, sobald das Flugzeug nah genug ist
		if (const int32 TV = Vehicles->GetStore().IndexOf(Mission.TargetVehicle); TV != INDEX_NONE)
		{
			Mission.Target = Vehicles->GetStore().GetTransforms()[TV].Location;
		}
		FMilVehicleMotion& Motion = Vehicles->GetStoreMutable().GetMotionsMutable()[Index];
		// Pause nach einem Angriff: Kurve fliegen, dann erneut anfliegen, solange Waffen und Zeit reichen
		if (Mission.ReattackLeft > 0.f)
		{
			Mission.ReattackLeft -= StepSeconds;
			if (Mission.ReattackLeft <= 0.f && Mission.RoundsLeft > 0)
			{
				Mission.bAttackPending = true;
				UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: erneuter Anflug (%d Waffen)"), Mission.Id, Mission.RoundsLeft);
			}
		}
		if (Mission.bAttackPending && Mission.RoundsLeft > 0)
		{
			if (!Motion.Waypoints.IsValidIndex(Motion.NextWaypoint) || FVector::Dist2D(Motion.Waypoints.Last(), Mission.Target) > ReleaseRange)
			{
				Motion.Waypoints = { Mission.Target };	// Anflugachse auf das Ziel
				Motion.NextWaypoint = 0;
			}
			// Loesen im Anflug: in Loeseweite oder am naechsten Punkt der Bahn (ein Starrfluegler kann das Ziel nicht genau treffen)
			const float Distance = static_cast<float>(FVector::Dist2D(Location, Mission.Target));
			const bool bPastClosest = Mission.LastDistance > 0.f && Distance > Mission.LastDistance && Distance < ReleaseRange * 4.f;
			// Tiefangriff: im Anflug sinkt das Flugzeug auf die normale Hoehe (genauer, dafuer in Reichweite der Flugabwehr)
			Motion.Band = Distance <= AttackRunRange ? EMilAltitudeBand::Low : EMilAltitudeBand::High;
			if (Distance <= ReleaseRange || bPastClosest)
			{
				ReleaseOnTarget(Mission);
				Mission.bAttackPending = false;
				Mission.LastDistance = 0.f;
				Mission.ReattackLeft = ReattackSeconds;
				Motion.Band = EMilAltitudeBand::High; // wieder steigen
			}
			else
			{
				Mission.LastDistance = Distance;
			}
		}
		Mission.StationLeft -= StepSeconds;
		if (Mission.StationLeft <= 0.f || Mission.RoundsLeft <= 0)
		{
			Mission.State = EMilAirMissionState::Departing;
			Motion.Waypoints = { Mission.Entry };
			Motion.NextWaypoint = 0;
			UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: Rueckflug (%d Waffen uebrig)"), Mission.Id, Mission.RoundsLeft);
		}
		return;
	}
	case EMilAirMissionState::Departing:
	{
		const int32 Index = Vehicles->GetStore().IndexOf(Mission.Aircraft);
		if (Index == INDEX_NONE)
		{
			Mission.State = EMilAirMissionState::Finished;
			return;
		}
		// Am Kartenrand verschwindet das Flugzeug wieder
		if (FVector::Dist2D(Vehicles->GetStore().GetTransforms()[Index].Location, Mission.Entry) < 5000.f)
		{
			Vehicles->RemoveVehicle(Mission.Aircraft);
			Mission.Aircraft = FMilVehicleId();
			Mission.State = EMilAirMissionState::Finished;
			UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: abgeflogen"), Mission.Id);
		}
		return;
	}
	default:
		return;
	}
}

void UMilAirSupportSubsystem::ReleaseOnTarget(FMilAirMission& Mission)
{
	UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
	UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const int32 Index = Vehicles ? Vehicles->GetStore().IndexOf(Mission.Aircraft) : INDEX_NONE;
	if (!Combat || Index == INDEX_NONE || !Mission.Loadout || !Mission.Loadout->Entries.IsValidIndex(Mission.NextEntry))
	{
		Mission.RoundsLeft = 0;
		return;
	}
	const FMilAirLoadoutEntry& Entry = Mission.Loadout->Entries[Mission.NextEntry];
	if (!Entry.Munition)
	{
		++Mission.NextEntry;
		return;
	}
	const FMilVehicleTransform& Transform = Vehicles->GetStore().GetTransforms()[Index];
	FMilAirRelease Release;
	Release.Munition = Entry.Munition;
	Release.Count = FMath::Min(Entry.Count, Mission.RoundsLeft);
	// Bomben fallen in einer Reihe (Stock), Raketen und Flugkoerper als Salve auf einen Punkt
	const bool bStick = Entry.Munition->Kind == EMilAirMunitionKind::Bomb || Entry.Munition->Kind == EMilAirMunitionKind::ClusterBomb
		|| Entry.Munition->Kind == EMilAirMunitionKind::BunkerBuster;
	Release.Spacing = bStick ? 2000.f : 0.f;
	Release.ReleaseLocation = Transform.Location;
	Release.Direction = FRotator(0.f, Transform.Yaw, 0.f).Vector();
	Release.Speed = FMath::Abs(Vehicles->GetStore().GetMotions()[Index].Speed);
	Release.Target = Mission.Target;
	Release.TargetVehicle = Mission.TargetVehicle;
	Release.bMarked = IsMarked(Mission.Faction, Mission.Target, Mission.TargetVehicle);
	Release.Faction = Mission.Faction;
	Release.Seed = Mission.Id * 7919;
	const int32 Released = Combat->ReleaseAirMunition(Release);
	Mission.RoundsLeft = FMath::Max(0, Mission.RoundsLeft - Released);
	++Mission.NextEntry;
	UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: %d x %s geloest%s (noch %d Waffen)"), Mission.Id, Released, *Entry.Munition->GetName(),
		Release.bMarked ? TEXT(", Ziel markiert") : TEXT(""), Mission.RoundsLeft);
}
