#include "MilAirSupportSubsystem.h"
#include "Engine/World.h"
#include "MilAirMunition.h"
#include "MilOrgTemplate.h"
#include "MilCombatSubsystem.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilUnitSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleSystemsSubsystem.h"
#include "NavigationSystem.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "EngineUtils.h"

bool UMilAirSupportSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilAirSupportSubsystem::SetStock(const FMilAirSupportStock& Stock)
{
	ClearStocks(Stock.Faction);
	Stocks.Add(Stock);
}

void UMilAirSupportSubsystem::AddStock(const FMilAirSupportStock& Stock)
{
	if (FMilAirSupportStock* Same = Stocks.FindByPredicate([&](const FMilAirSupportStock& S)
		{
			return S.Faction == Stock.Faction && S.Aircraft == Stock.Aircraft && S.Loadout == Stock.Loadout && S.Kind == Stock.Kind;
		}))
	{
		Same->Missions += Stock.Missions;
		return;
	}
	Stocks.Add(Stock);
}

void UMilAirSupportSubsystem::ClearStocks(const FGameplayTag& Faction)
{
	Stocks.RemoveAll([&](const FMilAirSupportStock& S) { return S.Faction == Faction; });
}

bool UMilAirSupportSubsystem::MakeStockFromTemplate(const UMilOrgTemplate& Template, const FGameplayTag& Faction, FMilAirSupportStock& Out)
{
	if (!Template.IsAirSupport())
	{
		return false;
	}
	// Flugzeuge der Gliederung zaehlen (Unterverbaende mit ihrer Anzahl); das erste bestimmt den Typ
	const UMilVehicleDefinition* Aircraft = nullptr;
	TFunction<int32(const UMilOrgTemplate&)> Count = [&](const UMilOrgTemplate& T)
	{
		int32 N = 0;
		for (const FMilOrgTemplateVehicleSlot& Slot : T.Vehicles)
		{
			if (Slot.Vehicle)
			{
				Aircraft = Aircraft ? Aircraft : Slot.Vehicle.Get();
				N += Slot.Count;
			}
		}
		for (const FMilOrgTemplateChild& Child : T.Children)
		{
			N += Child.Template ? Child.Count * Count(*Child.Template) : 0;
		}
		return N;
	};
	const int32 Planes = Count(Template);
	if (!Aircraft || Planes <= 0)
	{
		return false;
	}
	Out = FMilAirSupportStock();
	Out.Faction = Faction;
	Out.Aircraft = const_cast<UMilVehicleDefinition*>(Aircraft);
	Out.Loadout = const_cast<UMilAirLoadout*>(Template.AirSupportLoadout.Get());
	Out.Missions = Planes * FMath::Max(1, Template.AirSupportMissionsPerAircraft);
	Out.ApproachSeconds = GetDefault<UMilSimSettings>()->DefaultAirSupportApproachSeconds;
	Out.StationSeconds = Template.AirSupportStationSeconds;
	Out.Kind = Template.bAirPatrol ? EMilAirMissionKind::AirPatrol : EMilAirMissionKind::Strike;
	return true;
}

bool UMilAirSupportSubsystem::MakeDefaultStock(const FGameplayTag& Faction, FMilAirSupportStock& Out)
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	if (!Faction.IsValid() || Settings->DefaultAirSupportMissions <= 0 || Settings->DefaultAirSupportAircraft.IsNull() || Settings->DefaultAirSupportLoadout.IsNull())
	{
		return false;
	}
	Out = FMilAirSupportStock();
	Out.Faction = Faction;
	Out.Aircraft = Settings->DefaultAirSupportAircraft;
	Out.Loadout = Settings->DefaultAirSupportLoadout;
	Out.Missions = Settings->DefaultAirSupportMissions;
	Out.ApproachSeconds = Settings->DefaultAirSupportApproachSeconds;
	return true;
}

const FMilAirSupportStock* UMilAirSupportSubsystem::FindStock(const FGameplayTag& Faction) const
{
	if (const FMilAirSupportStock* Ready = Stocks.FindByPredicate([&](const FMilAirSupportStock& S) { return S.Faction == Faction && S.Missions > 0; }))
	{
		return Ready;
	}
	if (const FMilAirSupportStock* Own = Stocks.FindByPredicate([&](const FMilAirSupportStock& S) { return S.Faction == Faction; }))
	{
		return Own;
	}
	// Vorgabevorrat (FU-M1): erst beim ersten Abruf fest eingetragen, bis dahin nur gezeigt
	static FMilAirSupportStock Shown;
	return MakeDefaultStock(Faction, Shown) ? &Shown : nullptr;
}

int32 UMilAirSupportSubsystem::GetMissionsLeft(const FGameplayTag& Faction) const
{
	int32 Left = 0;
	bool bOwn = false;
	for (const FMilAirSupportStock& S : Stocks)
	{
		if (S.Faction == Faction)
		{
			Left += S.Missions;
			bOwn = true;
		}
	}
	if (bOwn)
	{
		return Left;
	}
	const FMilAirSupportStock* Stock = FindStock(Faction);
	return Stock ? Stock->Missions : 0;
}

TArray<const FMilAirSupportStock*> UMilAirSupportSubsystem::GetStocks(const FGameplayTag& Faction) const
{
	TArray<const FMilAirSupportStock*> Own;
	for (const FMilAirSupportStock& S : Stocks)
	{
		if (S.Faction == Faction)
		{
			Own.Add(&S);
		}
	}
	return Own;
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
	// ND-M7: mehrere Vorraete je Seite - der erste mit Einsaetzen fliegt
	FMilAirSupportStock* Stock = Stocks.FindByPredicate([&](const FMilAirSupportStock& S) { return S.Faction == Faction && S.Missions > 0; });
	Stock = Stock ? Stock : Stocks.FindByPredicate([&](const FMilAirSupportStock& S) { return S.Faction == Faction; });
	FMilAirSupportStock Default;
	if (!Stock && MakeDefaultStock(Faction, Default))
	{
		Stock = &Stocks.Add_GetRef(Default); // FU-M1: Vorgabevorrat beim ersten Abruf
	}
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
	Mission.Kind = Stock->Kind;
	Mission.StateSeconds = Stock->ApproachSeconds;
	Mission.StationLeft = Stock->StationSeconds * (HasTanker(Faction) ? TankerStationBonus : 1.f); // Tanker (C-M8)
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
			UpdateInterception(Mission, StepSeconds); // Jagdschutz der Gegenseite (C-M9)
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
		// Aufklaerung, Luftraumueberwachung, Fuehrung und Tanker wirken, solange sie oben sind: sie kreisen ueber dem Zielraum
		if (Mission.Kind != EMilAirMissionKind::Strike)
		{
			FMilVehicleMotion& StationMotion = Vehicles->GetStoreMutable().GetMotionsMutable()[Index];
			if (!StationMotion.Waypoints.IsValidIndex(StationMotion.NextWaypoint)
				|| FVector::Dist2D(StationMotion.Waypoints.Last(), Mission.Target) > 40000.f)
			{
				// Rennbahn ueber dem Zielraum
				StationMotion.Waypoints = { Mission.Target + FVector(20000.f, 0.f, 0.f), Mission.Target + FVector(-20000.f, 0.f, 0.f) };
				StationMotion.NextWaypoint = 0;
			}
			else if (!StationMotion.Waypoints.IsValidIndex(StationMotion.NextWaypoint + 1))
			{
				StationMotion.NextWaypoint = 0; // Rennbahn von vorn
			}
			if (Mission.Kind == EMilAirMissionKind::Recon)
			{
				Mission.ScanSeconds -= StepSeconds;
				if (Mission.ScanSeconds <= 0.f)
				{
					Mission.ScanSeconds = 0.5f;
					ScanFromAircraft(Mission);
				}
			}
			Mission.StationLeft -= StepSeconds;
			if (Mission.StationLeft <= 0.f)
			{
				Mission.State = EMilAirMissionState::Departing;
				StationMotion.Waypoints = { Mission.Entry };
				StationMotion.NextWaypoint = 0;
				UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: Rueckflug (Auftrag beendet)"), Mission.Id);
			}
			return;
		}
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
			// Abstandswaffen (C-M6) werden weit vor dem Ziel geloest; der Traeger bleibt dann oben und ausserhalb der Flugabwehr
			const float Standoff = Mission.Loadout && Mission.Loadout->Entries.IsValidIndex(Mission.NextEntry)
				&& Mission.Loadout->Entries[Mission.NextEntry].Munition
				? Mission.Loadout->Entries[Mission.NextEntry].Munition->StandoffRange : 0.f;
			// Tiefangriff nur ohne Abstandswaffe
			Motion.Band = Standoff <= 0.f && Distance <= AttackRunRange ? EMilAltitudeBand::Low : EMilAltitudeBand::High;
			if (Distance <= FMath::Max(ReleaseRange, Standoff) || bPastClosest)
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
	// Anti-Radar-Flugkoerper suchen sich das naechste strahlende Radar selbst
	if (Entry.Munition->Guidance == EMilAirGuidance::AntiRadiation)
	{
		if (const UMilVehicleSystemsSubsystem* Systems = GetWorld()->GetSubsystem<UMilVehicleSystemsSubsystem>())
		{
			if (const FMilVehicleId Radar = Systems->FindEmittingRadar(Mission.Faction, Transform.Location, 500000.f); Radar.IsValid())
			{
				Release.TargetVehicle = Radar;
				const int32 RadarIndex = Vehicles->GetStore().IndexOf(Radar);
				Release.Target = Vehicles->GetStore().GetTransforms()[RadarIndex].Location;
				UE_LOG(LogMilSim, Log, TEXT("Anti-Radar-Flugkoerper auf das strahlende Radar %s"), *Radar.ToString());
			}
		}
	}
	Release.Faction = Mission.Faction;
	Release.Seed = Mission.Id * 7919;
	const int32 Released = Combat->ReleaseAirMunition(Release);
	Mission.RoundsLeft = FMath::Max(0, Mission.RoundsLeft - Released);
	++Mission.NextEntry;
	UE_LOG(LogMilSim, Log, TEXT("Luftunterstuetzung %d: %d x %s geloest%s (noch %d Waffen)"), Mission.Id, Released, *Entry.Munition->GetName(),
		Release.bMarked ? TEXT(", Ziel markiert") : TEXT(""), Mission.RoundsLeft);
}

bool UMilAirSupportSubsystem::HasTanker(const FGameplayTag& Faction) const
{
	return Missions.ContainsByPredicate([&](const FMilAirMission& M)
	{
		return M.Faction == Faction && M.Kind == EMilAirMissionKind::Tanker && M.State == EMilAirMissionState::OnStation;
	});
}

void UMilAirSupportSubsystem::ScanFromAircraft(FMilAirMission& Mission)
{
	// Aufklaerungsflugzeug (C-M8): was es von oben sieht, wird Kontakt der eigenen Seite
	UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	const UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	const int32 Index = Vehicles ? Vehicles->GetStore().IndexOf(Mission.Aircraft) : INDEX_NONE;
	if (!Perception || !Units || Index == INDEX_NONE)
	{
		return;
	}
	const float Range = Vehicles->GetStore().GetDefinitions()[Index]->Perception.SightRange;
	const FVector Eye = Vehicles->GetStore().GetTransforms()[Index].Location;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilAirRecon), false);
	const FMilUnitStore& Store = Units->GetStore();
	// Leistung: je Durchgang nur ein Ausschnitt (Sichtlinien sind teuer)
	int32 Traces = ScanTraceBudget;
	const int32 Num = Store.Num();
	for (int32 Step = 0; Step < Num && Traces > 0; ++Step)
	{
		const int32 i = (Mission.ScanCursor + Step) % Num;
		Mission.ScanCursor = (i + 1) % Num;
		if (Store.GetIdentities()[i].Faction == Mission.Faction || !Store.CanAct(Store.GetIdentities()[i].Id))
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
			Perception->ReportSeen(Mission.Faction, Store.GetIdentities()[i].Id, Store.GetTransforms()[i].Location);
			++ReconContacts;
		}
	}
	const FMilVehicleStore& VStore = Vehicles->GetStore();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		if (VStore.GetIdentities()[v].Faction == Mission.Faction || VStore.GetStates()[v].bDestroyed)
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
			Perception->ReportVehicleSeen(Mission.Faction, VStore.GetIdentities()[v].Id, VStore.GetTransforms()[v].Location);
			++ReconContacts;
		}
	}
}

bool UMilAirSupportSubsystem::HasAirPatrol(const FGameplayTag& Faction) const
{
	return Missions.ContainsByPredicate([&](const FMilAirMission& M)
	{
		return M.Faction == Faction && M.Kind == EMilAirMissionKind::AirPatrol && M.State == EMilAirMissionState::OnStation;
	});
}

int32 UMilAirSupportSubsystem::GetAirSuperiority(const FGameplayTag& Faction) const
{
	bool bOwn = false, bEnemy = false;
	for (const FMilAirMission& Mission : Missions)
	{
		if (Mission.Kind != EMilAirMissionKind::AirPatrol || Mission.State != EMilAirMissionState::OnStation)
		{
			continue;
		}
		(Mission.Faction == Faction ? bOwn : bEnemy) = true;
	}
	if (bOwn == bEnemy)
	{
		return 0; // beide oben (umstritten) bzw. keiner
	}
	return bOwn ? 1 : -1;
}

void UMilAirSupportSubsystem::UpdateInterception(FMilAirMission& Mission, float StepSeconds)
{
	// Jagdschutz (C-M9): wer den Luftraum beherrscht, faengt gegnerische Einsaetze ab - Jagdschutz selbst wird nicht abgefangen
	if (Mission.Kind == EMilAirMissionKind::AirPatrol || Mission.State != EMilAirMissionState::OnStation || !Mission.Aircraft.IsValid())
	{
		return;
	}
	bool bEnemyPatrol = false;
	for (const FMilAirMission& Other : Missions)
	{
		bEnemyPatrol |= Other.Kind == EMilAirMissionKind::AirPatrol && Other.State == EMilAirMissionState::OnStation
			&& Other.Faction != Mission.Faction;
	}
	if (!bEnemyPatrol || HasAirPatrol(Mission.Faction)) // eigener Jagdschutz haelt den Gegner ab
	{
		return;
	}
	if (InterceptRandom.FRand() >= InterceptChancePerSecond * StepSeconds)
	{
		return;
	}
	++Interceptions;
	UE_LOG(LogMilSim, Log, TEXT("Luftkampf: Einsatz %d vom gegnerischen Jagdschutz abgefangen"), Mission.Id);
	// Abgefangen: das Flugzeug bricht ab und fliegt zurueck
	Mission.State = EMilAirMissionState::Departing;
	Mission.bAttackPending = false;
	if (UMilVehicleSubsystem* Vehicles = GetWorld()->GetSubsystem<UMilVehicleSubsystem>())
	{
		if (const int32 Index = Vehicles->GetStore().IndexOf(Mission.Aircraft); Index != INDEX_NONE)
		{
			FMilVehicleMotion& Motion = Vehicles->GetStoreMutable().GetMotionsMutable()[Index];
			Motion.Waypoints = { Mission.Entry };
			Motion.NextWaypoint = 0;
			Motion.Band = EMilAltitudeBand::High;
		}
	}
}
