#include "MilVehicleSystemsSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilStructure.h"
#include "MilStructureActor.h"
#include "MilCommandDelay.h"
#include "MilOrganizationSubsystem.h"
#include "MilPerception.h"
#include "MilUnitSubsystem.h"
#include "MilCombatSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilReportSubsystem.h"
#include "Engine/World.h"
#include "MilGameplayTags.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleMovementSubsystem.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponDefinition.h"

namespace
{
	const FGameplayTag& TowCap() { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Tow"), false); return Tag; }
	const FGameplayTag& TrailerCap() { static const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Trailer"), false); return Tag; }
}

bool UMilVehicleSystemsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilVehicleSystemsSubsystem::Deinitialize()
{
	Tows.Reset();
	PendingHitch.Reset();
	Setups.Reset();
	ActiveMissions.Reset();
	Super::Deinitialize();
}

void UMilVehicleSystemsSubsystem::SimulateStep(float StepSeconds)
{
	UpdateTows(StepSeconds);
	UpdateSetups(StepSeconds);
	UpdateBridges(StepSeconds);
	SensorTime += StepSeconds;
	RelocationTimer += StepSeconds;
	if (RelocationTimer >= 1.f)
	{
		RelocationTimer = 0.f;
		UpdateRelocation();
		UpdateSensors();
		DirectionFindingTimer += 1.f;
		if (DirectionFindingTimer >= 10.f)
		{
			DirectionFindingTimer = 0.f;
			UpdateDirectionFinding();
		}
	}
	// Artillerieortung je Schritt (Abschuesse des letzten Schritts)
	if (!Radars.IsEmpty())
	{
		const UMilCombatSubsystem* Combat = GetWorld()->GetSubsystem<UMilCombatSubsystem>();
		UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
		const float Range = GetDefault<UMilSimSettings>()->CounterBatteryRange;
		for (const UMilCombatSubsystem::FIndirectLaunch& Launch : Combat ? Combat->GetRecentLaunches() : TConstArrayView<UMilCombatSubsystem::FIndirectLaunch>())
		{
			for (const FRadar& Radar : Radars)
			{
				if (!Radar.bCounterBattery || Radar.Faction == Launch.Faction || FVector::DistSquared2D(Radar.Location, Launch.Muzzle) > FMath::Square(Range))
				{
					continue;
				}
				if (Launch.ShooterVehicle.IsValid())
				{
					Perception->ReportVehicleSeen(Radar.Faction, Launch.ShooterVehicle, Launch.Muzzle);
				}
				else if (Launch.Shooter.IsValid())
				{
					Perception->ReportSeen(Radar.Faction, Launch.Shooter, Launch.Muzzle);
				}
				++CounterBatteryDetections;
				if (SensorTime - LastCounterBatteryReport > 30.0)
				{
					LastCounterBatteryReport = SensorTime;
					if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
					{
						Reports->AddReport(Radar.Faction, FString::Printf(TEXT("Artillerieortung: Feuerstellung bei %s"), *Launch.Muzzle.ToCompactString()), Launch.Muzzle);
					}
				}
				break;
			}
		}
	}
}

FVector UMilVehicleSystemsSubsystem::HitchPoint(FMilVehicleId Tractor, FMilVehicleId Trailer) const
{
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const FMilVehicleTransform* T = VStore.FindTransform(Trailer);
	const UMilVehicleDefinition* TractorDef = VStore.FindDefinition(Tractor);
	const UMilVehicleDefinition* TrailerDef = VStore.FindDefinition(Trailer);
	if (!T || !TractorDef || !TrailerDef)
	{
		return FVector::ZeroVector;
	}
	// vor der Deichsel des Anhaengers, Zugfahrzeug in dessen Richtung
	return T->Location + FRotator(0.f, T->Yaw, 0.f).Vector() * (TrailerDef->Dimensions.X * 0.5f + TractorDef->Dimensions.X * 0.5f + 150.f);
}

bool UMilVehicleSystemsSubsystem::StartTow(FMilVehicleId Tractor, FMilVehicleId Trailer, FString* OutReason)
{
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const UMilVehicleDefinition* TractorDef = VStore.FindDefinition(Tractor);
	const UMilVehicleDefinition* TrailerDef = VStore.FindDefinition(Trailer);
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	if (!TractorDef || !TractorDef->HasCapability(TowCap()))
	{
		return Fail(TEXT("kein Zugfahrzeug"));
	}
	// Bergepanzer (A-M10): auch bewegungsunfaehige (bzw. fahrerlose) Fahrzeuge abschleppen
	static const FGameplayTag RecoveryRole = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleRole.Recovery"), false);
	const UMilVehicleMovementSubsystem* MovementCheck = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	const bool bRecovery = TractorDef->VehicleRole == RecoveryRole && TrailerDef && MovementCheck && !MovementCheck->CanDrive(Trailer)
		&& TrailerDef->Category == EMilVehicleCategory::Land;
	if (!TrailerDef || (!TrailerDef->HasCapability(TrailerCap()) && !bRecovery))
	{
		return Fail(TEXT("kein Anhaenger bzw. nicht bewegungsunfaehig"));
	}
	if (VStore.FindIdentity(Tractor)->Faction != VStore.FindIdentity(Trailer)->Faction || VStore.FindState(Trailer)->bDestroyed)
	{
		return Fail(TEXT("fremder oder zerstoerter Anhaenger"));
	}
	if (Tows.Contains(Trailer) || GetTrailerOf(Tractor).IsValid())
	{
		return Fail(TEXT("bereits gekoppelt"));
	}
	PendingHitch.Add(Tractor, Trailer);
	if (UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>())
	{
		Movement->ExecuteMove({ Tractor }, HitchPoint(Tractor, Trailer), false);
	}
	UE_LOG(LogMilSim, Log, TEXT("Anhaengen: %s faehrt zu %s"), *Tractor.ToString(), *Trailer.ToString());
	return true;
}

bool UMilVehicleSystemsSubsystem::Unhitch(FMilVehicleId Tractor)
{
	PendingHitch.Remove(Tractor);
	const FMilVehicleId Trailer = GetTrailerOf(Tractor);
	if (!Trailer.IsValid())
	{
		return false;
	}
	Tows.Remove(Trailer);
	Setups.Remove(Trailer); // Aufbau beginnt neu
	UE_LOG(LogMilSim, Log, TEXT("Abkoppeln: %s von %s"), *Trailer.ToString(), *Tractor.ToString());
	return true;
}

FMilVehicleId UMilVehicleSystemsSubsystem::GetTrailerOf(FMilVehicleId Tractor) const
{
	for (const TPair<FMilVehicleId, FMilVehicleId>& Pair : Tows)
	{
		if (Pair.Value == Tractor)
		{
			return Pair.Key;
		}
	}
	return FMilVehicleId();
}

float UMilVehicleSystemsSubsystem::GetTowSpeedFactor(FMilVehicleId Tractor) const
{
	if (Tows.IsEmpty())
	{
		return 1.f;
	}
	const FMilVehicleId Trailer = GetTrailerOf(Tractor);
	if (!Trailer.IsValid())
	{
		return 1.f;
	}
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const UMilVehicleDefinition* TractorDef = VStore.FindDefinition(Tractor);
	const UMilVehicleDefinition* TrailerDef = VStore.FindDefinition(Trailer);
	return TractorDef && TrailerDef ? FMath::Clamp(1.f - TrailerDef->WeightTons / FMath::Max(0.5f, 2.f * TractorDef->WeightTons), 0.5f, 1.f) : 1.f;
}

void UMilVehicleSystemsSubsystem::UpdateTows(float StepSeconds)
{
	if (Tows.IsEmpty() && PendingHitch.IsEmpty())
	{
		return;
	}
	FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStoreMutable();
	UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	// Ankoppeln, sobald das Zugfahrzeug am Kupplungspunkt steht
	TArray<FMilVehicleId> Tractors;
	PendingHitch.GetKeys(Tractors);
	Tractors.Sort();
	for (const FMilVehicleId Tractor : Tractors)
	{
		const FMilVehicleId Trailer = PendingHitch[Tractor];
		const FMilVehicleTransform* T = VStore.FindTransform(Tractor);
		if (!T || !VStore.FindTransform(Trailer) || VStore.FindState(Tractor)->bDestroyed)
		{
			PendingHitch.Remove(Tractor);
			continue;
		}
		const FVector Hitch = HitchPoint(Tractor, Trailer);
		if (FVector::Dist2D(T->Location, Hitch) <= 1200.f)
		{
			PendingHitch.Remove(Tractor);
			Tows.Add(Trailer, Tractor);
			Setups.Remove(Trailer);
			UE_LOG(LogMilSim, Log, TEXT("Anhaengen: %s an %s gekoppelt"), *Trailer.ToString(), *Tractor.ToString());
		}
		else if (Movement && !Movement->IsMoving(Tractor))
		{
			Movement->ExecuteMove({ Tractor }, Hitch, false);
		}
	}
	// Gekoppelte Anhaenger folgen starr hinter dem Zugfahrzeug
	TArray<FMilVehicleId> Trailers;
	Tows.GetKeys(Trailers);
	for (const FMilVehicleId Trailer : Trailers)
	{
		const FMilVehicleId Tractor = Tows[Trailer];
		const FMilVehicleTransform* T = VStore.FindTransform(Tractor);
		FMilVehicleTransform* TT = VStore.FindTransformMutable(Trailer);
		const UMilVehicleDefinition* TractorDef = VStore.FindDefinition(Tractor);
		const UMilVehicleDefinition* TrailerDef = VStore.FindDefinition(Trailer);
		if (!T || !TT || !TractorDef || !TrailerDef || VStore.FindState(Tractor)->bDestroyed)
		{
			Tows.Remove(Trailer);
			continue;
		}
		const FVector Forward = FRotator(0.f, T->Yaw, 0.f).Vector();
		TT->Location = T->Location - Forward * (TractorDef->Dimensions.X * 0.5f + TrailerDef->Dimensions.X * 0.5f + 150.f);
		TT->Location.Z = T->Location.Z;
		TT->Yaw = T->Yaw;
	}
}

void UMilVehicleSystemsSubsystem::UpdateSetups(float StepSeconds)
{
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Def = VStore.GetDefinitions()[v];
		if (!Def || Def->SetupSeconds <= 0.f)
		{
			continue;
		}
		const FMilVehicleId Id = VStore.GetIdentities()[v].Id;
		FSetup& Setup = Setups.FindOrAdd(Id);
		const bool bMoving = Tows.Contains(Id) || (Movement && Movement->IsMoving(Id)) || FMath::Abs(VStore.GetMotions()[v].Speed) > 20.f;
		if (bMoving || VStore.GetStates()[v].bDestroyed)
		{
			// Fahrt: abgebaut (Abbauen ohne eigene Dauer)
			if (Setup.bReady)
			{
				UE_LOG(LogMilSim, Verbose, TEXT("%s abgebaut"), *Id.ToString());
			}
			Setup = FSetup();
			continue;
		}
		Setup.Still += StepSeconds;
		if (Setup.Still >= 2.f && !Setup.bReady)
		{
			Setup.Timer += StepSeconds;
			if (Setup.Timer >= Def->SetupSeconds)
			{
				Setup.bReady = true;
				UE_LOG(LogMilSim, Log, TEXT("%s (%s) betriebsbereit"), *Id.ToString(), *Def->DisplayName.ToString());
			}
		}
	}
}

bool UMilVehicleSystemsSubsystem::IsOperational(FMilVehicleId Vehicle) const
{
	if (Tows.Contains(Vehicle))
	{
		return false;
	}
	const UMilVehicleDefinition* Def = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore().FindDefinition(Vehicle);
	if (!Def || Def->SetupSeconds <= 0.f)
	{
		return true;
	}
	const FSetup* Setup = Setups.Find(Vehicle);
	return Setup && Setup->bReady;
}

float UMilVehicleSystemsSubsystem::GetSetupProgress(FMilVehicleId Vehicle) const
{
	const UMilVehicleDefinition* Def = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore().FindDefinition(Vehicle);
	if (!Def || Def->SetupSeconds <= 0.f)
	{
		return IsOperational(Vehicle) ? 1.f : 0.f;
	}
	const FSetup* Setup = Setups.Find(Vehicle);
	return Setup ? (Setup->bReady ? 1.f : FMath::Clamp(Setup->Timer / Def->SetupSeconds, 0.f, 1.f)) : 0.f;
}

void UMilVehicleSystemsSubsystem::SetRelocate(FMilOrgId Org, bool bEnabled)
{
	if (bEnabled)
	{
		NoRelocate.Remove(Org);
	}
	else
	{
		NoRelocate.Add(Org);
	}
	UE_LOG(LogMilSim, Log, TEXT("Stellungswechsel %s: %s"), *Org.ToString(), bEnabled ? TEXT("an") : TEXT("aus"));
}

float UMilVehicleSystemsSubsystem::GetCommandDelayFactor(const FGameplayTag& Faction, const FVector& Location) const
{
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	float Factor = 1.f;
	bool bJammed = false, bRelay = false;
	for (const FEmitter& E : Emitters)
	{
		const float DistSq = static_cast<float>(FVector::DistSquared2D(E.Location, Location));
		bJammed |= E.bJammer && E.Faction != Faction && DistSq <= FMath::Square(Settings->JamRange);
		const float RelayRange = E.RelayRange > 0.f ? E.RelayRange : Settings->MastRelayRange; // Fuehrungsflugzeug (C-M8)
		bRelay |= E.Faction == Faction && (E.bSatellite || (E.bMast && DistSq <= FMath::Square(RelayRange)));
	}
	Factor *= bJammed ? Settings->JamDelayFactor : 1.f;
	Factor *= bRelay ? Settings->CommsRelayFactor : 1.f;
	return Factor;
}

void UMilVehicleSystemsSubsystem::UpdateDirectionFinding()
{
	// Peilen: gegnerische Gefechtsstaende (Fuehrer ab Kompanie) und Stoersender im Umkreis -> ungefaehrer Kontakt
	const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
	const UMilOrganizationSubsystem* Orgs = GetWorld()->GetSubsystem<UMilOrganizationSubsystem>();
	const UMilUnitSubsystem* Units = GetWorld()->GetSubsystem<UMilUnitSubsystem>();
	UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	if (!Orgs || !Units || !Perception)
	{
		return;
	}
	const FMilUnitStore& Store = Units->GetStore();
	const FMilOrganizationModel& Model = Orgs->GetModel();
	for (const FEmitter& Finder : Emitters)
	{
		if (!Finder.bFinder)
		{
			continue;
		}
		auto Approx = [&](const FVector& Location, uint32 Seed)
		{
			return MilSim::Perception::HeardLocation(Location, Settings->DirectionFindingAccuracy, Seed);
		};
		FVector First = FVector::ZeroVector;
		int32 Found = 0;
		TArray<FMilOrgId> Stack(Model.GetRootOrgs());
		while (!Stack.IsEmpty())
		{
			const FMilOrgId Org = Stack.Pop(EAllowShrinking::No);
			const FMilOrgNode* Node = Model.FindOrg(Org);
			if (!Node)
			{
				continue;
			}
			Stack.Append(Node->Children);
			if (Node->Faction == Finder.Faction || MilSim::CommandDelay::OutageSeconds(Node->Echelon) <= 0.f || !Store.CanAct(Node->Commander))
			{
				continue;
			}
			const FVector Location = Store.FindTransform(Node->Commander)->Location;
			if (FVector::DistSquared2D(Location, Finder.Location) <= FMath::Square(Settings->DirectionFindingRange))
			{
				Perception->ReportUnitHeard(Finder.Faction, Node->Commander, Approx(Location, GetTypeHash(Node->Commander) ^ static_cast<uint32>(SensorTime)), Settings->DirectionFindingAccuracy);
				First = Found++ == 0 ? Location : First;
			}
		}
		for (const FEmitter& Other : Emitters)
		{
			if (Other.bJammer && Other.Faction != Finder.Faction && FVector::DistSquared2D(Other.Location, Finder.Location) <= FMath::Square(Settings->DirectionFindingRange))
			{
				Perception->ReportVehicleHeard(Finder.Faction, Other.Vehicle, Approx(Other.Location, GetTypeHash(Other.Vehicle)), Settings->DirectionFindingAccuracy);
				First = Found++ == 0 ? Other.Location : First;
			}
		}
		DirectionFindings += Found;
		if (Found > 0 && SensorTime - LastDirectionFindingReport > 30.0)
		{
			LastDirectionFindingReport = SensorTime;
			if (UMilReportSubsystem* Reports = GetWorld()->GetSubsystem<UMilReportSubsystem>())
			{
				Reports->AddReport(Finder.Faction, FString::Printf(TEXT("Peilung: %d Sender, u. a. bei %s"), Found, *First.ToCompactString()), First);
			}
		}
	}
}

bool UMilVehicleSystemsSubsystem::StartLayBridge(FMilVehicleId Vehicle, const FVector& Target, FString* OutReason)
{
	static const FGameplayTag BridgeCap = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Bridge"), false);
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const UMilVehicleDefinition* Def = VStore.FindDefinition(Vehicle);
	const UMilStructureDefinition* Bridge = GetDefault<UMilSimSettings>()->BridgeLayerStructure.LoadSynchronous();
	auto Fail = [OutReason](const TCHAR* Reason) { if (OutReason) { *OutReason = Reason; } return false; };
	if (!Def || !Def->HasCapability(BridgeCap) || !Bridge)
	{
		return Fail(TEXT("kein Brueckenlegepanzer"));
	}
	if (LaidBridges.Contains(Vehicle))
	{
		return Fail(TEXT("Bruecke liegt bereits"));
	}
	const FVector From = VStore.FindTransform(Vehicle)->Location;
	const FVector Direction = (Target - From).GetSafeNormal2D();
	FBridgeTask& Task = BridgeTasks.Add(Vehicle);
	Task.Target = Target;
	Task.Yaw = Direction.Rotation().Yaw;
	Task.Approach = Target - Direction * (Bridge->HalfExtent.X + Def->Dimensions.X * 0.5f + 200.f);
	if (UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>())
	{
		Movement->ExecuteMove({ Vehicle }, Task.Approach, false);
	}
	UE_LOG(LogMilSim, Log, TEXT("Bruecke legen: %s bei %s"), *Vehicle.ToString(), *Target.ToCompactString());
	return true;
}

bool UMilVehicleSystemsSubsystem::StartRecoverBridge(FMilVehicleId Vehicle, FString* OutReason)
{
	const int32* Laid = LaidBridges.Find(Vehicle);
	const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	if (!Laid || !Engineering || !Engineering->GetStructures().IsValidIndex(*Laid))
	{
		if (OutReason) { *OutReason = TEXT("keine eigene Bruecke"); }
		return false;
	}
	const FMilStructureState& Structure = Engineering->GetStructures()[*Laid];
	const FVector From = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore().FindTransform(Vehicle)->Location;
	const FVector Direction = (Structure.Location - From).GetSafeNormal2D();
	const UMilVehicleDefinition* Def = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore().FindDefinition(Vehicle);
	FBridgeTask& Task = BridgeTasks.Add(Vehicle);
	Task.Target = Structure.Location;
	Task.bRecover = true;
	Task.Approach = Structure.Location - Direction * (Structure.Definition->HalfExtent.X + Def->Dimensions.X * 0.5f + 200.f);
	if (UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>())
	{
		Movement->ExecuteMove({ Vehicle }, Task.Approach, false);
	}
	return true;
}

void UMilVehicleSystemsSubsystem::UpdateBridges(float StepSeconds)
{
	if (BridgeTasks.IsEmpty())
	{
		return;
	}
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
	TArray<FMilVehicleId> Keys;
	BridgeTasks.GetKeys(Keys);
	Keys.Sort();
	for (const FMilVehicleId Vehicle : Keys)
	{
		FBridgeTask& Task = BridgeTasks[Vehicle];
		const FMilVehicleTransform* T = VStore.FindTransform(Vehicle);
		if (!T || VStore.FindState(Vehicle)->bDestroyed || !Engineering)
		{
			BridgeTasks.Remove(Vehicle);
			continue;
		}
		// am Ufer angekommen und stehend: legen bzw. aufnehmen dauert BridgeSeconds
		if (FVector::Dist2D(T->Location, Task.Approach) > 1500.f || (Movement && Movement->IsMoving(Vehicle)))
		{
			Task.Timer = 0.f;
			continue;
		}
		Task.Timer += StepSeconds;
		if (Task.Timer < BridgeSeconds)
		{
			continue;
		}
		if (Task.bRecover)
		{
			if (const int32* Laid = LaidBridges.Find(Vehicle))
			{
				if (Engineering->GetStructures().IsValidIndex(*Laid))
				{
					if (AActor* Actor = Engineering->GetStructures()[*Laid].Actor.Get())
					{
						Actor->Destroy();
					}
					Engineering->DestroyStructure(*Laid);
				}
				LaidBridges.Remove(Vehicle);
				UE_LOG(LogMilSim, Log, TEXT("Bruecke aufgenommen: %s"), *Vehicle.ToString());
			}
		}
		else if (const UMilStructureDefinition* Bridge = GetDefault<UMilSimSettings>()->BridgeLayerStructure.LoadSynchronous())
		{
			const FTransform Where(FRotator(0.f, Task.Yaw, 0.f), Task.Target);
			AMilStructureActor* Actor = GetWorld()->SpawnActorDeferred<AMilStructureActor>(AMilStructureActor::StaticClass(), Where);
			int32 Index = INDEX_NONE;
			if (Actor)
			{
				Actor->Definition = Bridge;
				Actor->Faction = VStore.FindIdentity(Vehicle)->Faction;
				Actor->BuildProgress = 1.f;
				Actor->FinishSpawning(Where);
				Index = Actor->GetStructureIndex();
			}
			if (Index == INDEX_NONE)
			{
				Index = Engineering->RegisterStructure(*Bridge, Task.Target, Task.Yaw, VStore.FindIdentity(Vehicle)->Faction);
			}
			LaidBridges.Add(Vehicle, Index);
			UE_LOG(LogMilSim, Log, TEXT("Bruecke gelegt: %s bei %s (%.0f t)"), *Vehicle.ToString(), *Task.Target.ToCompactString(), Bridge->BridgeLoadTons);
		}
		BridgeTasks.Remove(Vehicle);
	}
}

bool UMilVehicleSystemsSubsystem::HasRadarCoverage(const FGameplayTag& Faction, const FVector& Location) const
{
	const float Range = GetDefault<UMilSimSettings>()->FireControlRange;
	return Radars.ContainsByPredicate([&](const FRadar& R) { return R.bAir && R.Faction == Faction && FVector::DistSquared2D(R.Location, Location) <= FMath::Square(Range); });
}

float UMilVehicleSystemsSubsystem::GetAirCoverageRange(const FGameplayTag& Faction, const FVector& Location) const
{
	const float Range = GetDefault<UMilSimSettings>()->FireControlRange;
	const float DefaultRange = GetDefault<UMilSimSettings>()->AirRadarRange;
	float Best = 0.f;
	for (const FRadar& R : Radars)
	{
		if (R.bAir && R.Faction == Faction && FVector::DistSquared2D(R.Location, Location) <= FMath::Square(Range))
		{
			Best = FMath::Max(Best, R.Range > 0.f ? R.Range : DefaultRange);
		}
	}
	return Best;
}

void UMilVehicleSystemsSubsystem::UpdateSensors()
{
	static const FGameplayTag AirRadar = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Sensor.Radar"), false);
	static const FGameplayTag CounterBattery = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Sensor.CounterBattery"), false);
	static const FGameplayTag Jamming = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.EW.Jamming"), false);
	static const FGameplayTag Finding = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.EW.DirectionFinding"), false);
	static const FGameplayTag Mast = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Comms.Mast"), false);
	static const FGameplayTag Satellite = FGameplayTag::RequestGameplayTag(TEXT("MilSim.VehicleCapability.Comms.Satellite"), false);
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	Radars.Reset();
	Emitters.Reset();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Def = VStore.GetDefinitions()[v];
		if (!Def || VStore.GetStates()[v].bDestroyed)
		{
			continue;
		}
		if ((Def->HasCapability(Jamming) || Def->HasCapability(Finding) || Def->HasCapability(Mast) || Def->HasCapability(Satellite))
			&& IsOperational(VStore.GetIdentities()[v].Id))
		{
			Emitters.Add({ VStore.GetIdentities()[v].Id, VStore.GetIdentities()[v].Faction, VStore.GetTransforms()[v].Location,
				Def->HasCapability(Jamming), Def->HasCapability(Finding), Def->HasCapability(Mast), Def->HasCapability(Satellite),
				Def->RelayRangeOverride });
		}
		if (!(Def->HasCapability(AirRadar) || Def->HasCapability(CounterBattery)))
		{
			continue;
		}
		const FMilVehicleId Id = VStore.GetIdentities()[v].Id;
		if (IsOperational(Id) && VStore.GetStates()[v].bRadarActive) // abgeschaltetes Radar erfasst nichts (C-M6)
		{
			Radars.Add({ Id, VStore.GetIdentities()[v].Faction, VStore.GetTransforms()[v].Location, Def->HasCapability(AirRadar),
				Def->HasCapability(CounterBattery), Def->SensorRangeOverride });
		}
	}
	if (Radars.IsEmpty())
	{
		return;
	}
	// Luftlage: gegnerische Luftfahrzeuge in der Luft werden Kontakte (ohne Sichtlinie)
	UMilPerceptionSubsystem* Perception = GetWorld()->GetSubsystem<UMilPerceptionSubsystem>();
	const float DefaultRange = GetDefault<UMilSimSettings>()->AirRadarRange;
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		if (!VStore.GetMotions()[v].bAirborne || VStore.GetStates()[v].bDestroyed)
		{
			continue;
		}
		const FVector Location = VStore.GetTransforms()[v].Location;
		for (const FRadar& Radar : Radars)
		{
			const float Range = Radar.Range > 0.f ? Radar.Range : DefaultRange; // Radarflugzeug sieht weiter (C-M8)
			if (Radar.bAir && Radar.Faction != VStore.GetIdentities()[v].Faction && FVector::DistSquared2D(Radar.Location, Location) <= FMath::Square(Range))
			{
				Perception->ReportVehicleSeen(Radar.Faction, VStore.GetIdentities()[v].Id, Location, MilSim::Perception::RecognizeShare);	// TA-M5: Radar erkennt die Klasse
			}
		}
	}
}

void UMilVehicleSystemsSubsystem::UpdateRelocation()
{
	const FMilVehicleStore& VStore = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	UMilVehicleMovementSubsystem* Movement = GetWorld()->GetSubsystem<UMilVehicleMovementSubsystem>();
	const float Distance = GetDefault<UMilSimSettings>()->ArtilleryRelocateDistance;
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Def = VStore.GetDefinitions()[v];
		if (!Def || Def->FindSeat(MilSimTags::SeatRole_Driver) == INDEX_NONE)
		{
			continue;
		}
		const FMilVehicleRuntime& Runtime = VStore.GetRuntimes()[v];
		bool bIndirect = false, bActive = false;
		FVector Target = FVector::ZeroVector;
		for (int32 s = 0; s < Runtime.Stations.Num() && s < Def->WeaponStations.Num(); ++s)
		{
			const UMilWeaponDefinition* Weapon = Def->WeaponStations[s].Weapon;
			if (Weapon && Weapon->Secondary.bIndirect)
			{
				bIndirect = true;
				if (Runtime.Stations[s].Mission.IsActive())
				{
					bActive = true;
					Target = Runtime.Stations[s].Mission.Target;
				}
			}
		}
		if (!bIndirect)
		{
			continue;
		}
		const FMilVehicleId Id = VStore.GetIdentities()[v].Id;
		if (bActive)
		{
			ActiveMissions.Add(Id, Target);
			continue;
		}
		FVector LastTarget;
		if (!ActiveMissions.RemoveAndCopyValue(Id, LastTarget))
		{
			continue;
		}
		// Feuerauftrag beendet: Stellungswechsel vom Ziel weg (Gegenbatterie), ausser abgeschaltet
		const FMilVehicleTransform& T = VStore.GetTransforms()[v];
		if (Movement && Distance > 0.f && IsRelocateEnabled(VStore.GetIdentities()[v].Org) && !VStore.GetStates()[v].bDestroyed)
		{
			const FVector Away = (T.Location - LastTarget).GetSafeNormal2D();
			const FVector NewPosition = T.Location + (Away.IsNearlyZero() ? -FRotator(0.f, T.Yaw, 0.f).Vector() : Away) * Distance;
			if (Movement->ExecuteMove({ Id }, NewPosition, true) > 0)
			{
				++Relocations;
				UE_LOG(LogMilSim, Log, TEXT("%s: Stellungswechsel nach %s"), *Id.ToString(), *NewPosition.ToCompactString());
			}
		}
	}
}

void UMilVehicleSystemsSubsystem::SetRadarActive(FMilVehicleId Vehicle, bool bActive)
{
	FMilVehicleStore& Store = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStoreMutable();
	const int32 Index = Store.IndexOf(Vehicle);
	if (Index == INDEX_NONE || Store.GetStates()[Index].bRadarActive == bActive)
	{
		return;
	}
	Store.GetStatesMutable()[Index].bRadarActive = bActive;
	UE_LOG(LogMilSim, Log, TEXT("Radar %s %s"), *Vehicle.ToString(), bActive ? TEXT("eingeschaltet") : TEXT("abgeschaltet"));
}

bool UMilVehicleSystemsSubsystem::IsRadarActive(FMilVehicleId Vehicle) const
{
	const FMilVehicleStore& Store = GetWorld()->GetSubsystem<UMilVehicleSubsystem>()->GetStore();
	const int32 Index = Store.IndexOf(Vehicle);
	return Index != INDEX_NONE && Store.GetStates()[Index].bRadarActive && !Store.GetStates()[Index].bDestroyed;
}

FMilVehicleId UMilVehicleSystemsSubsystem::FindEmittingRadar(const FGameplayTag& AttackerFaction, const FVector& From, float MaxRange) const
{
	FMilVehicleId Best;
	double BestDistance = FMath::Square(static_cast<double>(MaxRange));
	for (const FRadar& Radar : Radars)
	{
		const double Distance = FVector::DistSquared2D(Radar.Location, From);
		if (Radar.Faction != AttackerFaction && Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = Radar.Vehicle;
		}
	}
	return Best;
}
