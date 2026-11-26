// Zusatzwaffen (Kapitel Ausruestung und Spezialisierung, E-M6): Panzerfaust (Hohlladung), Granatpistole (Splitter),
// Signal- und Leuchtpistole, Sprengladung. Teil von UMilCombatSubsystem (gleiche Schrittdaten: Bases, Raster, Fahrzeugraster).
#include "MilBattery.h"
#include "MilTraining.h"
#include "MilCombatSubsystem.h"
#include "MilVehicleSystemsSubsystem.h"
#include "MilCloseCombat.h"
#include "MilCoverSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMorale.h"
#include "MilOrganizationSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilPosture.h"
#include "MilSimLog.h"
#include "MilSimSettings.h"
#include "MilSpatialGrid.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilWeaponCycle.h"

namespace
{
	FMilGrenadeParams BlastParams(const FMilSecondaryWeaponParams& P)
	{
		FMilGrenadeParams Params;
		Params.Damage = P.BlastDamage;
		Params.LethalRadius = P.LethalRadius;
		Params.FragRadius = FMath::Max(P.BlastRadius, P.LethalRadius + 1.f);
		Params.FragmentPenetration = P.FragmentPenetration;
		return Params;
	}

	bool IsDirectFire(EMilSecondaryEffect Effect)
	{
		return Effect == EMilSecondaryEffect::ShapedCharge || Effect == EMilSecondaryEffect::Fragmentation;
	}
}

bool UMilCombatSubsystem::SecondaryFits(const UMilWeaponDefinition& Weapon, bool bVehicleTarget, const FGameplayTag& WeaponClass)
{
	const EMilSecondaryEffect Effect = Weapon.Secondary.Effect;
	if (Effect == EMilSecondaryEffect::None || (WeaponClass.IsValid() && Weapon.Stats.WeaponClass != WeaponClass))
	{
		return false;
	}
	// Fahrzeug als Ziel: Panzerfaust und Sprengladung (Granatpistole nur auf ausdruecklichen Wunsch)
	return !bVehicleTarget || Effect == EMilSecondaryEffect::ShapedCharge || Effect == EMilSecondaryEffect::Demolition || WeaponClass.IsValid();
}

bool UMilCombatSubsystem::HasFriendlyNear(const FGameplayTag& Faction, const FVector& Location, float Radius, int32 IgnoreIndex) const
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	TArray<int32> Near;
	if (!UnitGridForBlast)
	{
		return false;
	}
	UnitGridForBlast->QueryRadius(Location, Radius, Near);
	for (const int32 j : Near)
	{
		if (j != IgnoreIndex && Store.GetIdentities().IsValidIndex(j) && Store.GetIdentities()[j].Faction == Faction && MilSim::Health::CanAct(Store.GetHealth()[j])
			&& !CrewSubsystem->IsHiddenInVehicle(j) && FVector::DistSquared2D(Store.GetTransforms()[j].Location, Location) < FMath::Square(Radius))
		{
			return true;
		}
	}
	return false;
}

bool UMilCombatSubsystem::OrderSecondary(int32 UnitIndex, const FVector& Location, FMilVehicleId TargetVehicle)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	if (!Store.GetIdentities().IsValidIndex(UnitIndex) || !MilSim::Health::CanAct(Store.GetHealth()[UnitIndex]) || CrewSubsystem->IsInVehicle(UnitIndex))
	{
		return false;
	}
	FMilUnitSecondary& Secondary = Store.GetSecondaryMutable()[UnitIndex];
	if (!Secondary.Weapon || Secondary.Ammo <= 0)
	{
		return false;
	}
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const int32 VehicleIndex = VStore.IndexOf(TargetVehicle);
	if (TargetVehicle.IsValid() && (VehicleIndex == INDEX_NONE || VStore.GetStates()[VehicleIndex].bDestroyed))
	{
		return false;
	}
	const FVector Target = VehicleIndex != INDEX_NONE ? VStore.GetTransforms()[VehicleIndex].Location : Location;
	const FVector From = Store.GetTransforms()[UnitIndex].Location;
	const FMilSecondaryWeaponParams& P = Secondary.Weapon->Secondary;
	if (FVector::Dist2D(From, Target) > Secondary.Weapon->Stats.MaxRange)
	{
		return false;
	}
	// Feuerdisziplin wie bei der Handgranate: keine Eigenen im Wirkungsradius (die Sprengladung wird erst nach dem Zurueckgehen gezuendet)
	const FGameplayTag& Faction = Store.GetIdentities()[UnitIndex].Faction;
	if (IsDirectFire(P.Effect) && UnitGridForBlast && HasFriendlyNear(Faction, Target, P.BlastRadius, INDEX_NONE))
	{
		return false;
	}
	Secondary.TargetLocation = Target;
	Secondary.TargetVehicle = VehicleIndex != INDEX_NONE ? TargetVehicle : FMilVehicleId();
	if (P.Effect == EMilSecondaryEffect::Demolition)
	{
		Secondary.Phase = EMilSecondaryPhase::Approach;
		Store.GetPathsMutable()[UnitIndex].Reset();
		MilSim::Posture::Request(Store.GetPosturesMutable()[UnitIndex], MilSimTags::Posture_Standing, Store.GetStats()[UnitIndex]);
	}
	else
	{
		Secondary.Phase = EMilSecondaryPhase::Aim;
		Secondary.PhaseSeconds = P.ReadySeconds * Store.GetExperience()[UnitIndex].Factors.Reaction
			* Store.GetTraining()[UnitIndex].Craft.Handling;	// Kapitel AU
	}
	return true;
}

bool UMilCombatSubsystem::FindAutoSecondaryTarget(int32 UnitIndex, const FMilSpatialGrid& Grid, FVector& OutLocation, FMilVehicleId& OutVehicle)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilUnitSecondary& Secondary = Store.GetSecondary()[UnitIndex];
	const FMilWeaponStats& W = Secondary.Weapon->Stats;
	const FMilSecondaryWeaponParams& P = Secondary.Weapon->Secondary;
	const FGameplayTag& Faction = Store.GetIdentities()[UnitIndex].Faction;
	const FVector Eye = Bases[UnitIndex] + FVector(0.f, 0.f, Heights[UnitIndex] * 0.9f);
	if (P.Effect == EMilSecondaryEffect::ShapedCharge)
	{
		// Panzerabwehr: naechstes gegnerisches, nicht zerstoertes Fahrzeug in Reichweite und Sicht
		const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
		VehicleGrid.QueryRadius(Bases[UnitIndex], W.MaxRange, VehicleQueryScratch);
		int32 Best = INDEX_NONE;
		float BestDistance = W.MaxRange;
		for (const int32 v : VehicleQueryScratch)
		{
			const FGameplayTag& VehicleFaction = VStore.GetIdentities()[v].Faction;
			if (!VehicleFaction.IsValid() || VehicleFaction == Faction || VStore.GetStates()[v].bDestroyed)
			{
				continue;
			}
			const float Distance = static_cast<float>(FVector::Dist2D(Bases[UnitIndex], VStore.GetTransforms()[v].Location));
			if (Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = v;
			}
		}
		if (Best == INDEX_NONE || !HasLineOfSight(Eye, GetVehicleAimPoint(Best)) || HasFriendlyNear(Faction, VStore.GetTransforms()[Best].Location, P.BlastRadius, INDEX_NONE))
		{
			return false;
		}
		OutVehicle = VStore.GetIdentities()[Best].Id;
		OutLocation = VStore.GetTransforms()[Best].Location;
		return true;
	}
	if (P.Effect == EMilSecondaryEffect::Fragmentation)
	{
		// Granatpistole: das bekaempfte Ziel liegt in Deckung jenseits der Handgranatenweite
		const int32 Target = Store.IndexOf(Store.GetCombat()[UnitIndex].Target);
		if (Target == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[Target]))
		{
			return false;
		}
		const float Distance = static_cast<float>(FVector::Dist2D(Bases[UnitIndex], Bases[Target]));
		const bool bInCover = CoverSubsystem->IsInCover(Store.GetIdentities()[Target].Id) || Store.GetPostures()[Target].Current == MilSimTags::Posture_Prone;
		if (!bInCover || Distance < GetDefault<UMilSimSettings>()->Grenade.Range || Distance > W.MaxRange
			|| HasFriendlyNear(Faction, Bases[Target], P.BlastRadius, INDEX_NONE))
		{
			return false;
		}
		OutVehicle = FMilVehicleId();
		OutLocation = Bases[Target];
		return true;
	}
	return false; // Signal, Leuchtkugel, Sprengladung nur auf Befehl
}

bool UMilCombatSubsystem::MoveDirect(int32 UnitIndex, const FVector& Target, float Reach, float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilUnitTransform& Transform = Store.GetTransformsMutable()[UnitIndex];
	const FVector ToTarget = (Target - Transform.Location) * FVector(1.f, 1.f, 0.f);
	const float Distance = static_cast<float>(ToTarget.Size());
	if (Distance <= Reach)
	{
		Store.GetMovementsMutable()[UnitIndex].Velocity = FVector::ZeroVector;
		return true;
	}
	const float Step = FMath::Min(Distance - Reach * 0.5f, Store.GetStats()[UnitIndex].FastMoveSpeed * StepSeconds);
	Transform.Location += ToTarget / Distance * Step;
	Transform.Yaw = ToTarget.Rotation().Yaw;
	Store.GetMovementsMutable()[UnitIndex].Velocity = ToTarget / Distance * (Step / StepSeconds);
	return false;
}

void UMilCombatSubsystem::UpdateSecondary(float StepSeconds, const FMilSpatialGrid& Grid)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	++SecondaryStepCounter;

	// Leuchtkugeln: Gegner im Umkreis gelten als gesehen; Signalmarken verfallen
	for (int32 f = Flares.Num() - 1; f >= 0; --f)
	{
		FMilMarker& Flare = Flares[f];
		Flare.SecondsLeft -= StepSeconds;
		if (Flare.SecondsLeft <= 0.f)
		{
			Flares.RemoveAt(f);
			continue;
		}
		if (SecondaryStepCounter % FlareRevealInterval == 0)
		{
			TArray<int32> Lit;
			Grid.QueryRadius(Flare.Location, Flare.Radius, Lit);
			for (const int32 j : Lit)
			{
				if (Store.GetIdentities().IsValidIndex(j) && Store.GetIdentities()[j].Faction != Flare.Faction && MilSim::Health::CanAct(Store.GetHealth()[j])
					&& !CrewSubsystem->IsHiddenInVehicle(j) && FVector::DistSquared2D(Bases[j], Flare.Location) < FMath::Square(Flare.Radius))
				{
					PerceptionSubsystem->ReportSeen(Flare.Faction, Store.GetIdentities()[j].Id, Bases[j]);
				}
			}
		}
	}
	for (int32 m = SignalMarkers.Num() - 1; m >= 0; --m)
	{
		SignalMarkers[m].SecondsLeft -= StepSeconds;
		if (SignalMarkers[m].SecondsLeft <= 0.f)
		{
			SignalMarkers.RemoveAt(m);
		}
	}

	// Sprengladungen: folgen ihrem Fahrzeug, Zeitzuender
	for (int32 c = Charges.Num() - 1; c >= 0; --c)
	{
		FMilCharge& Charge = Charges[c];
		const int32 Vehicle = VStore.IndexOf(Charge.Vehicle);
		if (Vehicle != INDEX_NONE)
		{
			Charge.Location = VStore.GetTransforms()[Vehicle].Location;
		}
		Charge.FuseLeft -= StepSeconds;
		if (Charge.FuseLeft <= 0.f)
		{
			const FMilCharge Done = Charge;
			Charges.RemoveAt(c);
			DetonateCharge(Done, Grid);
		}
	}

	// Soldaten mit Zusatzwaffe
	const TArrayView<FMilUnitSecondary> Secondaries = Store.GetSecondaryMutable();
	for (int32 i = 0; i < Secondaries.Num(); ++i)
	{
		FMilUnitSecondary& Secondary = Secondaries[i];
		if (!Secondary.Weapon)
		{
			continue;
		}
		Secondary.Cooldown = FMath::Max(0.f, Secondary.Cooldown - StepSeconds);
		if (!MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i))
		{
			Secondary.Phase = EMilSecondaryPhase::None;
			continue;
		}
		const FMilSecondaryWeaponParams& P = Secondary.Weapon->Secondary;
		if (P.bIndirect)
		{
			UpdateMortar(i, StepSeconds); // Steilfeuer nur auf Feueranforderung (E-M8)
			continue;
		}
		const int32 Vehicle = VStore.IndexOf(Secondary.TargetVehicle);
		if (Secondary.TargetVehicle.IsValid() && Vehicle != INDEX_NONE)
		{
			Secondary.TargetLocation = VStore.GetTransforms()[Vehicle].Location; // Ziel faehrt weiter
		}
		const bool bTargetLost = Secondary.TargetVehicle.IsValid() && (Vehicle == INDEX_NONE || VStore.GetStates()[Vehicle].bDestroyed);
		switch (Secondary.Phase)
		{
		case EMilSecondaryPhase::None:
		{
			// Selbststaendig nach Lage (gestaffelt), nur bei "Feuer frei" und nicht stark unterdrueckt
			if (!P.bAutoUse || Secondary.Ammo <= 0 || Secondary.Cooldown > 0.f || (SecondaryStepCounter + i) % SecondaryAutoInterval != 0
				|| Store.GetCombat()[i].ROE != MilSimTags::ROE_FireAtWill || Store.GetMorale()[i].Suppression > 0.7f
				|| Store.GetCombat()[i].CloseCombatTarget.IsValid())
			{
				break;
			}
			FVector Location;
			FMilVehicleId Target;
			if (FindAutoSecondaryTarget(i, Grid, Location, Target))
			{
				OrderSecondary(i, Location, Target);
			}
			break;
		}
		case EMilSecondaryPhase::Aim:
		{
			if (bTargetLost)
			{
				Secondary.Phase = EMilSecondaryPhase::None;
				break;
			}
			FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
			Transform.Yaw = (Secondary.TargetLocation - Transform.Location).GetSafeNormal2D().Rotation().Yaw;
			Secondary.PhaseSeconds -= StepSeconds;
			if (Secondary.PhaseSeconds <= 0.f)
			{
				FireSecondary(i);
				Secondary.Phase = EMilSecondaryPhase::None;
				Secondary.Cooldown = P.Cooldown;
			}
			break;
		}
		case EMilSecondaryPhase::Approach:
		{
			if (bTargetLost)
			{
				Secondary.Phase = EMilSecondaryPhase::None;
				break;
			}
			CloseCombatMask[i] = 1; // folgt nicht der Formation
			// Heran bis an die Fahrzeugwand (halbe groesste Abmessung) bzw. an den Ort
			const FVector Dimensions = Vehicle != INDEX_NONE ? VStore.GetDefinitions()[Vehicle]->Dimensions : FVector::ZeroVector;
			const float Reach = 0.5f * FMath::Max(Dimensions.X, Dimensions.Y) + 100.f;
			if (FVector::Dist2D(Store.GetTransforms()[i].Location, Secondary.TargetLocation) > Secondary.Weapon->Stats.MaxRange * 1.5f)
			{
				Secondary.Phase = EMilSecondaryPhase::None; // Ziel entkommen
			}
			else if (MoveDirect(i, Secondary.TargetLocation, Reach, StepSeconds))
			{
				Secondary.Phase = EMilSecondaryPhase::Place;
				Secondary.PhaseSeconds = P.PlaceSeconds;
				MilSim::Posture::Request(Store.GetPosturesMutable()[i], MilSimTags::Posture_Kneeling, Store.GetStats()[i]);
			}
			break;
		}
		case EMilSecondaryPhase::Place:
		{
			if (bTargetLost)
			{
				Secondary.Phase = EMilSecondaryPhase::None;
				break;
			}
			CloseCombatMask[i] = 1;
			Secondary.PhaseSeconds -= StepSeconds;
			if (Secondary.PhaseSeconds > 0.f)
			{
				break;
			}
			FMilCharge& Charge = Charges.AddDefaulted_GetRef();
			Charge.Location = Secondary.TargetLocation;
			Charge.Vehicle = Secondary.TargetVehicle;
			Charge.FuseLeft = P.FuseSeconds;
			Charge.Placer = Store.GetIdentities()[i].Id;
			Charge.Faction = Store.GetIdentities()[i].Faction;
			Charge.Weapon = Secondary.Weapon;
			--Secondary.Ammo;
			Stats.FindOrAdd(Charge.Faction).ChargesPlaced++;
			UE_LOG(LogMilSim, Log, TEXT("%s legt Sprengladung bei %s (Zuender %.0f s, noch %d)"), *Charge.Placer.ToString(), *Charge.Location.ToCompactString(),
				P.FuseSeconds, Secondary.Ammo);
			// Zurueck aus dem Wirkungsradius
			const FVector Away = (Store.GetTransforms()[i].Location - Charge.Location).GetSafeNormal2D();
			Secondary.TargetLocation = Charge.Location + (Away.IsNearlyZero() ? FVector(-1.f, 0.f, 0.f) : Away) * (P.BlastRadius + 800.f);
			Secondary.TargetVehicle = FMilVehicleId();
			Secondary.Phase = EMilSecondaryPhase::Withdraw;
			MilSim::Posture::Request(Store.GetPosturesMutable()[i], MilSimTags::Posture_Standing, Store.GetStats()[i]);
			break;
		}
		case EMilSecondaryPhase::Withdraw:
		{
			CloseCombatMask[i] = 1;
			if (MoveDirect(i, Secondary.TargetLocation, 100.f, StepSeconds))
			{
				Secondary.Phase = EMilSecondaryPhase::None;
				Secondary.Cooldown = P.Cooldown;
				MilSim::Posture::Request(Store.GetPosturesMutable()[i], MilSimTags::Posture_Prone, Store.GetStats()[i]);
			}
			break;
		}
		}
	}
}

bool UMilCombatSubsystem::FireSecondary(int32 UnitIndex)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilUnitSecondary& Secondary = Store.GetSecondaryMutable()[UnitIndex];
	if (!Secondary.Weapon || Secondary.Ammo <= 0)
	{
		return false;
	}
	const FVector Muzzle = Store.GetTransforms()[UnitIndex].Location + FVector(0.f, 0.f, FMath::Max(60.f, Heights[UnitIndex] * 0.85f));
	const int32 Vehicle = VehicleSubsystem->GetStore().IndexOf(Secondary.TargetVehicle);
	// Vorhalt auf ein fahrendes Fahrzeug (KA-M8/C2): Die Panzerfaust fliegt mit ihrer Muendungsgeschwindigkeit,
	// nicht unendlich schnell.
	const FVector Aim = Vehicle != INDEX_NONE
		? GetVehicleLeadPoint(Vehicle, Muzzle, Secondary.Weapon->Stats.MuzzleVelocity)
		: Secondary.TargetLocation;
	const FMilUnitId Shooter = Store.GetIdentities()[UnitIndex].Id;
	const FGameplayTag Faction = Store.GetIdentities()[UnitIndex].Faction;
	if (!LaunchShell(Muzzle, Aim, *Secondary.Weapon, Store.GetExperience()[UnitIndex].Factors.Dispersion * Store.GetTraining()[UnitIndex].Craft.Dispersion, Store.GetCombatMutable()[UnitIndex].RandomSeed, Shooter, Faction))
	{
		return false; // ausser Reichweite
	}
	--Secondary.Ammo;
	Stats.FindOrAdd(Faction).SecondaryShots++;
	PerceptionSubsystem->NotifyShot(UnitIndex);
	UE_LOG(LogMilSim, Log, TEXT("%s feuert %s auf %s (%.0f m, noch %d)"), *Shooter.ToString(), *Secondary.Weapon->GetName(),
		*Aim.ToCompactString(), FVector::Dist(Muzzle, Aim) / 100.f, Secondary.Ammo);
	return true;
}

bool UMilCombatSubsystem::LaunchShell(const FVector& Muzzle, FVector Aim, const UMilWeaponDefinition& Weapon, float DispersionScale, int32& InOutSeed,
	FMilUnitId Shooter, const FGameplayTag& Faction, FMilVehicleId ShooterVehicle, bool bSmoke)
{
	const FMilWeaponStats& W = Weapon.Stats;
	const FMilSecondaryWeaponParams& P = Weapon.Secondary;
	// Streuung (reproduzierbar) nach Entfernung, Waffe und Faktor (Erfahrung, Einschiessen)
	FRandomStream Random(InOutSeed);
	const float Distance = static_cast<float>(FVector::Dist2D(Muzzle, Aim));
	const float Deviation = Distance * FMath::Tan(FMath::DegreesToRadians(W.DispersionDegrees)) * DispersionScale;
	const float Angle = Random.FRandRange(0.f, 2.f * UE_PI);
	const float Radius = Deviation * FMath::Sqrt(Random.FRand());
	InOutSeed = Random.GetCurrentSeed();
	Aim += FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
	FVector Velocity;
	bool bSolved = false;
	if (P.Effect == EMilSecondaryEffect::Flare)
	{
		Aim.Z += P.FlareHeight;
		bSolved = MilSim::Shell::VelocityForAngle(Muzzle, Aim, 75.f, Velocity);
	}
	else
	{
		// K7-2: Geschuetze im flachen Bogen mit Ladung nach Entfernung (wie das Ausrichten des Rohrs)
		const float Speed = P.bIndirect && !P.bHighArc ? MilSim::Shell::ChargeSpeed(Muzzle, Aim, W.MuzzleVelocity) : W.MuzzleVelocity;
		bSolved = MilSim::Shell::VelocityForSpeed(Muzzle, Aim, Speed, P.bHighArc, Velocity);
	}
	if (!bSolved)
	{
		return false;
	}
	FMilGrenade& Shell = Grenades.AddDefaulted_GetRef();
	Shell.Target = Aim;
	Shell.SecondsLeft = 120.f;
	Shell.Shell.Position = Muzzle;
	Shell.Shell.Velocity = Velocity;
	Shell.Thrower = Shooter;
	Shell.Faction = Faction;
	Shell.Weapon = &Weapon;
	Shell.ShooterVehicle = ShooterVehicle;
	Shell.bSmoke = bSmoke;
	// Leistung (E-M10): Hindernisse und Fahrzeuge nur in Bodennaehe pruefen (bis 30 m ueber Muendung bzw. Ziel)
	Shell.TraceCeilingZ = static_cast<float>(FMath::Max(Muzzle.Z, Aim.Z)) + 3000.f;
	OnShellLaunched.Broadcast(Muzzle, Aim);
	if (P.bIndirect)
	{
		RecentLaunches.Add({ Muzzle, Faction, Shooter, ShooterVehicle }); // Artillerieortung (A-M7)
	}
	return true;
}

// ---------------------------------------------------------------- Steilfeuer (E-M8)

float UMilCombatSubsystem::MissionDispersion(const FMilFireMission& Mission, const FMilSecondaryWeaponParams& P, const FGameplayTag& Faction) const
{
	// Einschiessen; beobachtet (Signalmarke der eigenen Fraktion am Ziel) genauer
	float Factor = Mission.AdjustFactor;
	for (const FMilMarker& Marker : SignalMarkers)
	{
		if (Marker.Faction == Faction && FVector::DistSquared2D(Marker.Location, Mission.Target) <= FMath::Square(Marker.Radius))
		{
			Factor *= P.ObservedFactor;
			break;
		}
	}
	return Factor;
}

bool UMilCombatSubsystem::HasMortarCrew(int32 UnitIndex, const FMilSecondaryWeaponParams& P) const
{
	if (P.RequiredCrew <= 1 || !P.CrewAbility.IsValid())
	{
		return true;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilOrgNode* Org = OrganizationSubsystem->GetModel().FindOrg(OrganizationSubsystem->GetModel().GetOrgOfUnit(Store.GetIdentities()[UnitIndex].Id));
	if (!Org)
	{
		return false;
	}
	FGameplayTagContainer Required;
	Required.AddTag(P.CrewAbility);
	int32 Crew = 0;
	for (const FMilUnitId Member : Org->Units)
	{
		const FMilUnitTransform* T = Store.FindTransform(Member);
		Crew += T && Store.CanAct(Member) && UnitSubsystem->HasAnyAbility(Member, Required)
			&& FVector::DistSquared2D(T->Location, Store.GetTransforms()[UnitIndex].Location) < FMath::Square(3000.f) ? 1 : 0;
	}
	return Crew >= P.RequiredCrew;
}

void UMilCombatSubsystem::UpdateMortar(int32 UnitIndex, float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilUnitSecondary& Secondary = Store.GetSecondaryMutable()[UnitIndex];
	const FMilSecondaryWeaponParams& P = Secondary.Weapon->Secondary;
	// Aufbau: Stillstand fuer SetupSeconds; Bewegung baut ab
	if (Store.GetMovements()[UnitIndex].Velocity.SizeSquared2D() > FMath::Square(30.f))
	{
		Secondary.SetupLeft = P.SetupSeconds;
	}
	else
	{
		Secondary.SetupLeft = FMath::Max(0.f, Secondary.SetupLeft - StepSeconds);
	}
	FMilFireMission& Mission = Secondary.Mission;
	if (!Mission.IsActive() || Secondary.SetupLeft > 0.f || Secondary.Cooldown > 0.f)
	{
		return;
	}
	// Batteriesalve (KA-M8): Dieses Rohr wartet noch auf das Ende des Einschiessens bzw. auf seinen
	// Zeitversatz in der Salve.
	if (Mission.IsWaiting())
	{
		Mission.DelayLeft = FMath::Max(0.f, Mission.DelayLeft - StepSeconds);
		return;
	}
	if (Secondary.Ammo <= 0)
	{
		Mission.RoundsLeft = 0;
		return;
	}
	if (!HasMortarCrew(UnitIndex, P))
	{
		return; // wartet auf Bedienung
	}
	const FMilUnitId Shooter = Store.GetIdentities()[UnitIndex].Id;
	const FGameplayTag Faction = Store.GetIdentities()[UnitIndex].Faction;
	const FVector Muzzle = Store.GetTransforms()[UnitIndex].Location + FVector(0.f, 0.f, 80.f);
	const float Dispersion = MissionDispersion(Mission, P, Faction) * Store.GetExperience()[UnitIndex].Factors.Dispersion
		* Store.GetTraining()[UnitIndex].Craft.Dispersion;	// Kapitel AU
	if (!LaunchShell(Muzzle, Mission.Target, *Secondary.Weapon, Dispersion, Store.GetCombatMutable()[UnitIndex].RandomSeed, Shooter, Faction, FMilVehicleId(), Mission.bSmoke))
	{
		Mission.RoundsLeft = 0; // ausser Reichweite
		return;
	}
	--Secondary.Ammo;
	--Mission.RoundsLeft;
	Mission.AdjustFactor = FMath::Max(P.MinAdjust, Mission.AdjustFactor * P.AdjustPerRound);
	Secondary.Cooldown = P.Cooldown;
	Stats.FindOrAdd(Faction).IndirectShots++;
	PerceptionSubsystem->NotifyShot(UnitIndex);
	UE_LOG(LogMilSim, Log, TEXT("%s: Steilfeuer %s auf %s (noch %d im Auftrag, %d Schuss)"), *Shooter.ToString(), *Secondary.Weapon->GetName(),
		*Mission.Target.ToCompactString(), Mission.RoundsLeft, Secondary.Ammo);
}

int32 UMilCombatSubsystem::DetonateAt(const FVector& Location, float BlastDamage, float LethalRadius, float FragRadius, const FGameplayTag& Faction)
{
	FMilGrenadeParams Params;
	Params.Damage = BlastDamage;
	Params.LethalRadius = LethalRadius;
	Params.FragRadius = FMath::Max(FragRadius, LethalRadius + 1.f);
	const int32 Casualties = ApplyBlast(Location, Params, Faction, FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Explosive"), false), INDEX_NONE);
	OnExplosion.Broadcast(Location, Params.FragRadius);
	return Casualties;
}

FString UMilCombatSubsystem::RequestFireMission(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Requesters, const FVector& Target, int32 Rounds,
	FMilUnitId PreferredUnit, FMilVehicleId PreferredVehicle, bool bSmoke, bool bDirect)
{
	const FString Shooter = RequestFireMissionInternal(Faction, Requesters, Target, Rounds, PreferredUnit, PreferredVehicle, bSmoke, bDirect);
	LastFireMissionReport.Faction = Faction;
	LastFireMissionReport.Time = GetWorld()->GetTimeSeconds();
	LastFireMissionReport.Text = Shooter.IsEmpty()
		? FString(PreferredUnit.IsValid() || PreferredVehicle.IsValid()
			? (bDirect ? TEXT("Feueranforderung: gewaehlte Waffe nicht verfuegbar (Ziel ausser Reichweite oder kein Bestand)")
				: TEXT("Feueranforderung: gewaehlte Waffe nicht verfuegbar (Reichweite, Bestand, oder ohne Funker ueber 300 m Rufweite)"))
			: (bDirect ? TEXT("Feueranforderung: keine Steilfeuerwaffe hat das Ziel in Reichweite und Bestand")
				: TEXT("Feueranforderung: keine Steilfeuerwaffe erreichbar (Reichweite, Bestand, oder ohne Funker ueber 300 m Rufweite)")))
		: FString::Printf(TEXT("Feueranforderung: %s uebernimmt"), *Shooter);
	return Shooter;
}

void UMilCombatSubsystem::CollectFireSupport(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Requesters, const FVector* Target,
	TArray<FFireSupportOption>& OutOptions, bool bDirect) const
{
	OutOptions.Reset();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	// Anfordernde: handlungsfaehig; mit Funker unbegrenzt, sonst Rufweite
	FGameplayTagContainer Radio;
	Radio.AddTag(FGameplayTag::RequestGameplayTag(TEXT("MilSim.Ability.Radio"), false));
	TArray<FVector> Callers;
	bool bRadio = false;
	for (const FMilUnitId Unit : Requesters)
	{
		if (const FMilUnitTransform* T = Store.FindTransform(Unit); T && Store.CanAct(Unit))
		{
			Callers.Add(T->Location);
			bRadio |= UnitSubsystem->HasAnyAbility(Unit, Radio);
		}
	}
	// FU-M1: direkt aus dem Panel - der Spieler ist die Feuerleitstelle, Ruf- und Funkweite gelten nicht
	if (Callers.IsEmpty() && !bDirect)
	{
		return;
	}
	const FVector Reference = Target ? *Target : Callers.IsEmpty() ? FVector::ZeroVector : Callers[0];
	auto Reachable = [&](const FVector& Weapon, const FMilSecondaryWeaponParams& P)
	{
		if (bRadio || bDirect)
		{
			return true;
		}
		for (const FVector& Caller : Callers)
		{
			if (FVector::DistSquared2D(Caller, Weapon) <= FMath::Square(P.CallRange))
			{
				return true;
			}
		}
		return false;
	};
	auto InRange = [&](const FVector& Weapon, const UMilWeaponDefinition& Def)
	{
		if (!Target)
		{
			return true;
		}
		const float Distance = static_cast<float>(FVector::Dist2D(Weapon, *Target));
		return Distance >= Def.Secondary.MinRange && Distance <= Def.Stats.MaxRange;
	};
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitSecondary& Secondary = Store.GetSecondary()[i];
		if (!Secondary.Weapon || !Secondary.Weapon->Secondary.bIndirect || Secondary.Ammo <= 0 || Store.GetIdentities()[i].Faction != Faction
			|| !MilSim::Health::CanAct(Store.GetHealth()[i]) || CrewSubsystem->IsInVehicle(i))
		{
			continue;
		}
		const FVector Location = Store.GetTransforms()[i].Location;
		if (InRange(Location, *Secondary.Weapon) && Reachable(Location, Secondary.Weapon->Secondary))
		{
			FFireSupportOption& Option = OutOptions.AddDefaulted_GetRef();
			Option.Unit = Store.GetIdentities()[i].Id;
			Option.UnitIndex = i;
			Option.Name = Secondary.Weapon->DisplayName.ToString();
			Option.Distance = static_cast<float>(FVector::Dist2D(Location, Reference));
			Option.bBusy = Secondary.Mission.IsActive();
			Option.Ammo = Secondary.Ammo;
		}
	}
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		if (VStore.GetIdentities()[v].Faction != Faction || VStore.GetStates()[v].bDestroyed)
		{
			continue;
		}
		for (int32 s = 0; s < Definition->WeaponStations.Num(); ++s)
		{
			const UMilWeaponDefinition* Weapon = Definition->WeaponStations[s].Weapon;
			const FVector Location = VStore.GetTransforms()[v].Location;
			if (Weapon && Weapon->Secondary.bIndirect && InRange(Location, *Weapon) && Reachable(Location, Weapon->Secondary))
			{
				const FMilWeaponStationState& Station = VStore.GetRuntimes()[v].Stations[s];
				FFireSupportOption& Option = OutOptions.AddDefaulted_GetRef();
				Option.Vehicle = VStore.GetIdentities()[v].Id;
				Option.VehicleIndex = v;
				Option.Station = s;
				Option.Name = Weapon->DisplayName.ToString();
				Option.Distance = static_cast<float>(FVector::Dist2D(Location, Reference));
				Option.bBusy = Station.Mission.IsActive();
				for (const int32 Rounds : Station.Rounds)
				{
					Option.Ammo += Rounds;
				}
			}
		}
	}
	// Bevorzugt: nicht schon im Auftrag, dann naechste zum Ziel
	OutOptions.Sort([](const FFireSupportOption& A, const FFireSupportOption& B)
	{
		return A.bBusy != B.bBusy ? !A.bBusy
			: (A.Distance != B.Distance ? A.Distance < B.Distance : (A.UnitIndex != B.UnitIndex ? A.UnitIndex < B.UnitIndex : A.VehicleIndex < B.VehicleIndex));
	});
}

void UMilCombatSubsystem::GetFireSupportStatus(TConstArrayView<FMilUnitId> Units, TConstArrayView<FMilVehicleId> SelectedVehicles, TArray<FFireSupportStatus>& Out) const
{
	Out.Reset();
	if (!UnitSubsystem || !VehicleSubsystem)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const UMilVehicleSystemsSubsystem* Systems = GetWorld() ? GetWorld()->GetSubsystem<UMilVehicleSystemsSubsystem>() : nullptr;
	auto Fill = [](FFireSupportStatus& Line, const FMilFireMission& Mission, const FVector& From)
	{
		Line.bActive = Mission.IsActive();
		Line.bSmoke = Mission.bSmoke;
		Line.RoundsTotal = Mission.RoundsTotal;
		Line.RoundsFired = FMath::Max(Mission.RoundsTotal - Mission.RoundsLeft, 0);
		Line.Target = Mission.Target;
		Line.Distance = static_cast<float>(FVector::Dist2D(From, Mission.Target));
	};
	TSet<FMilVehicleId> Vehicles(SelectedVehicles);
	for (const FMilUnitId Unit : Units)
	{
		const int32 i = Store.IndexOf(Unit);
		if (i == INDEX_NONE)
		{
			continue;
		}
		if (CrewSubsystem)
		{
			const FMilVehicleId Vehicle = CrewSubsystem->GetVehicleOf(Unit);
			if (Vehicle.IsValid())
			{
				Vehicles.Add(Vehicle);
			}
		}
		const FMilUnitSecondary& Secondary = Store.GetSecondary()[i];
		if (!Secondary.Weapon || !Secondary.Weapon->Secondary.bIndirect)
		{
			continue;
		}
		FFireSupportStatus& Line = Out.AddDefaulted_GetRef();
		Line.Name = Secondary.Weapon->DisplayName.ToString();
		Line.Ammo = Secondary.Ammo;
		Line.Unit = Unit;
		Line.Location = Store.GetTransforms()[i].Location;
		Line.MinRange = Secondary.Weapon->Secondary.MinRange;
		Line.MaxRange = Secondary.Weapon->Stats.MaxRange;
		Line.bReady = MilSim::Health::CanAct(Store.GetHealth()[i]) && Secondary.Ammo > 0;
		Fill(Line, Secondary.Mission, Store.GetTransforms()[i].Location);
		const bool bMoving = Store.GetMovements()[i].Velocity.SizeSquared2D() > FMath::Square(30.f);
		Line.State = !MilSim::Health::CanAct(Store.GetHealth()[i]) ? TEXT("ausgefallen")
			: Secondary.Ammo <= 0 ? TEXT("keine Munition")
			: !Line.bActive ? (bMoving ? TEXT("frei, in Bewegung") : Secondary.SetupLeft > 0.f ? FString::Printf(TEXT("frei, baut auf (%.0f s)"), Secondary.SetupLeft) : TEXT("frei, feuerbereit"))
			: bMoving ? TEXT("Auftrag, in Bewegung - feuert erst im Stand")
			: Secondary.SetupLeft > 0.f ? FString::Printf(TEXT("baut auf (%.0f s)"), Secondary.SetupLeft)
			: Secondary.Mission.IsWaiting() ? FString::Printf(TEXT("wartet auf Einschiessen (%.0f s)"), Secondary.Mission.DelayLeft)
			: Secondary.Cooldown > 0.f ? TEXT("feuert (laedt)") : TEXT("feuert");
	}
	for (const FMilVehicleId Vehicle : Vehicles)
	{
		const int32 v = VStore.IndexOf(Vehicle);
		if (v == INDEX_NONE)
		{
			continue;
		}
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		for (int32 s = 0; Definition && s < Definition->WeaponStations.Num(); ++s)
		{
			const UMilWeaponDefinition* Weapon = Definition->WeaponStations[s].Weapon;
			if (!Weapon || !Weapon->Secondary.bIndirect || !VStore.GetRuntimes()[v].Stations.IsValidIndex(s))
			{
				continue;
			}
			const FMilWeaponStationState& Station = VStore.GetRuntimes()[v].Stations[s];
			FFireSupportStatus& Line = Out.AddDefaulted_GetRef();
			Line.Name = FString::Printf(TEXT("%s (%s)"), *Weapon->DisplayName.ToString(), *Definition->DisplayName.ToString());
			for (const int32 Rounds : Station.Rounds)
			{
				Line.Ammo += Rounds;
			}
			Fill(Line, Station.Mission, VStore.GetTransforms()[v].Location);
			Line.Vehicle = Vehicle;
			Line.Location = VStore.GetTransforms()[v].Location;
			Line.MinRange = Weapon->Secondary.MinRange;
			Line.MaxRange = Weapon->Stats.MaxRange;
			Line.bReady = !VStore.GetStates()[v].bDestroyed && Line.Ammo > 0;
			const float Setup = Systems ? Systems->GetSetupProgress(Vehicle) : 1.f;
			const bool bMoving = FMath::Abs(VStore.GetMotions()[v].Speed) > 50.f;
			Line.State = VStore.GetStates()[v].bDestroyed ? TEXT("zerstoert")
				: Line.Ammo <= 0 ? TEXT("keine Munition")
				: !Line.bActive ? (bMoving ? TEXT("frei, faehrt") : Setup < 1.f ? FString::Printf(TEXT("frei, baut auf (%.0f %%)"), Setup * 100.f) : TEXT("frei, feuerbereit"))
				: bMoving ? TEXT("Auftrag, Stellungswechsel")
				: Setup < 1.f ? FString::Printf(TEXT("baut auf (%.0f %%)"), Setup * 100.f)
				: Station.Mission.IsWaiting() ? FString::Printf(TEXT("wartet auf Einschiessen (%.0f s)"), Station.Mission.DelayLeft)
				: TEXT("feuert");
		}
	}
}

void UMilCombatSubsystem::GetActiveFireMissions(const FGameplayTag& Faction, TArray<FFireSupportStatus>& Out) const
{
	Out.Reset();
	if (!UnitSubsystem || !VehicleSubsystem)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	TArray<FMilUnitId> Units;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitSecondary& Secondary = Store.GetSecondary()[i];
		if (Store.GetIdentities()[i].Faction == Faction && Secondary.Weapon && Secondary.Weapon->Secondary.bIndirect && Secondary.Mission.IsActive())
		{
			Units.Add(Store.GetIdentities()[i].Id);
		}
	}
	TArray<FMilVehicleId> Vehicles;
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		if (VStore.GetIdentities()[v].Faction != Faction)
		{
			continue;
		}
		for (const FMilWeaponStationState& Station : VStore.GetRuntimes()[v].Stations)
		{
			if (Station.Mission.IsActive())
			{
				Vehicles.Add(VStore.GetIdentities()[v].Id);
				break;
			}
		}
	}
	// Nur die Waffen selbst (ohne die Fahrzeuge ihrer Besatzung), nur laufende Auftraege
	GetFireSupportStatus(Units, Vehicles, Out);
	Out.RemoveAll([](const FFireSupportStatus& Line) { return !Line.bActive; });
}

void UMilCombatSubsystem::GetAllFireSupport(const FGameplayTag& Faction, TArray<FFireSupportStatus>& Out) const
{
	Out.Reset();
	if (!UnitSubsystem || !VehicleSubsystem)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	TArray<FMilUnitId> Units;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		const FMilUnitSecondary& Secondary = Store.GetSecondary()[i];
		if (Store.GetIdentities()[i].Faction == Faction && Secondary.Weapon && Secondary.Weapon->Secondary.bIndirect
			&& Store.GetHealth()[i].Condition != MilSimTags::Condition_Dead && Store.GetHealth()[i].Condition != MilSimTags::Condition_Captured)
		{
			Units.Add(Store.GetIdentities()[i].Id);
		}
	}
	TArray<FMilVehicleId> Vehicles;
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		if (VStore.GetIdentities()[v].Faction != Faction || VStore.GetStates()[v].bDestroyed || !Definition)
		{
			continue;
		}
		for (const FMilWeaponStationDef& Station : Definition->WeaponStations)
		{
			if (Station.Weapon && Station.Weapon->Secondary.bIndirect)
			{
				Vehicles.Add(VStore.GetIdentities()[v].Id);
				break;
			}
		}
	}
	// Nur die Waffen selbst: Soldaten in Fahrzeugen bringen ihr Fahrzeug nicht mit (es steht schon in der Liste)
	GetFireSupportStatus(Units, Vehicles, Out);
}

bool UMilCombatSubsystem::CeaseFire(const FGameplayTag& Faction, FMilUnitId Unit, FMilVehicleId Vehicle)
{
	bool bStopped = false;
	if (Unit.IsValid())
	{
		FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
		const int32 i = Store.IndexOf(Unit);
		if (i != INDEX_NONE && Store.GetIdentities()[i].Faction == Faction && Store.GetSecondary()[i].Mission.IsActive())
		{
			FMilFireMission& Mission = Store.GetSecondaryMutable()[i].Mission;
			Mission.RoundsLeft = 0;
			Mission.DelayLeft = 0.f;
			bStopped = true;
		}
	}
	if (Vehicle.IsValid())
	{
		FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
		const int32 v = VStore.IndexOf(Vehicle);
		if (v != INDEX_NONE && VStore.GetIdentities()[v].Faction == Faction)
		{
			for (FMilWeaponStationState& Station : VStore.GetRuntimesMutable()[v].Stations)
			{
				if (Station.Mission.IsActive())
				{
					Station.Mission.RoundsLeft = 0;
					Station.Mission.DelayLeft = 0.f;
					bStopped = true;
				}
			}
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Feuer einstellen %s: %s"), Unit.IsValid() ? *Unit.ToString() : *Vehicle.ToString(),
		bStopped ? TEXT("Auftrag beendet") : TEXT("kein Auftrag"));
	return bStopped;
}

FString UMilCombatSubsystem::RequestFireMissionInternal(const FGameplayTag& Faction, TConstArrayView<FMilUnitId> Requesters, const FVector& Target, int32 Rounds,
	FMilUnitId PreferredUnit, FMilVehicleId PreferredVehicle, bool bSmoke, bool bDirect)
{
	TArray<FFireSupportOption> Candidates;
	CollectFireSupport(Faction, Requesters, &Target, Candidates, bDirect);
	// Gewaehlte Waffe (K-M6): nur diese
	if (PreferredUnit.IsValid() || PreferredVehicle.IsValid())
	{
		Candidates.RemoveAll([&](const FFireSupportOption& C)
		{
			return PreferredUnit.IsValid() ? C.Unit != PreferredUnit : C.Vehicle != PreferredVehicle;
		});
	}
	if (Candidates.IsEmpty())
	{
		return FString();
	}
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	const FFireSupportOption& Chosen = Candidates[0];
	Stats.FindOrAdd(Faction).FireMissions++;
	// Batteriesalve (KA-M8): Die Rohre desselben Verbandes uebernehmen den Auftrag mit. "Verband" ist der
	// **Elternverband** des gewaehlten Rohrs, nicht sein eigener Trupp - ein Moersertrupp hat genau ein Rohr
	// (`DA_Org_TeamMortar`: Fuehrer, Moerserschuetze, Ladeschuetze), eine Batterie entsteht erst aus den
	// Geschwistertrupps eines Zuges. Hat das Rohr keinen Elternverband, bleibt es allein.
	const TArray<int32> Battery = CollectBattery(Candidates, 0);
	const FMilBatteryParams& P = GetDefault<UMilSimSettings>()->Battery;
	auto WeaponOf = [&](const FFireSupportOption& Option) -> const UMilWeaponDefinition*
	{
		return Option.UnitIndex != INDEX_NONE
			? Store.GetSecondary()[Option.UnitIndex].Weapon
			: VStore.GetDefinitions()[Option.VehicleIndex]->WeaponStations[Option.Station].Weapon;
	};
	const FMilSecondaryWeaponParams& LeadParams = WeaponOf(Chosen)->Secondary;
	const int32 RoundsPerTube = Rounds > 0 ? Rounds : LeadParams.FireMissionRounds;
	TArray<MilSim::Battery::FTubeOrder> Orders;
	MilSim::Battery::PlanSalvo(Battery.Num(), RoundsPerTube, P, LeadParams.MinAdjust, Orders);
	FString Names;
	for (const MilSim::Battery::FTubeOrder& Order : Orders)
	{
		const FFireSupportOption& Tube = Candidates[Battery[Order.Tube]];
		const UMilWeaponDefinition* Weapon = WeaponOf(Tube);
		// Das einschiessende Rohr behaelt den gewohnten Ablauf (AdjustFactor bleibt, falls das Ziel dasselbe ist)
		const float InitialAdjust = Order.Tube == 0 ? -1.f : Order.InitialAdjust;
		if (Tube.UnitIndex != INDEX_NONE)
		{
			FMilUnitSecondary& Secondary = Store.GetSecondaryMutable()[Tube.UnitIndex];
			Secondary.Mission.Assign(Target, Order.Rounds, 5000.f, InitialAdjust, Order.Delay);
			Secondary.Mission.bSmoke = bSmoke;
			// Schuetze bleibt stehen (Aufbau)
			Store.GetPathsMutable()[Tube.UnitIndex].Reset();
			Store.GetMovementsMutable()[Tube.UnitIndex].DesiredSpeed = 0.f;
			Names += FString::Printf(TEXT("%s%s (%s)"), Names.IsEmpty() ? TEXT("") : TEXT(", "),
				*Store.GetIdentities()[Tube.UnitIndex].Id.ToString(), *Weapon->DisplayName.ToString());
		}
		else
		{
			FMilWeaponStationState& Station = VStore.GetRuntimesMutable()[Tube.VehicleIndex].Stations[Tube.Station];
			Station.Mission.Assign(Target, Order.Rounds, 5000.f, InitialAdjust, Order.Delay);
			Station.Mission.bSmoke = bSmoke;
			Names += FString::Printf(TEXT("%s%s (%s)"), Names.IsEmpty() ? TEXT("") : TEXT(", "),
				*VStore.GetIdentities()[Tube.VehicleIndex].Id.ToString(), *Weapon->DisplayName.ToString());
		}
	}
	if (Orders.Num() > 1)
	{
		UE_LOG(LogMilSim, Log, TEXT("Feuerauftrag an %d Rohre auf %s: %s"), Orders.Num(), *Target.ToCompactString(), *Names);
	}
	return Names;
}

TArray<int32> UMilCombatSubsystem::CollectBattery(TConstArrayView<FFireSupportOption> Candidates, int32 LeadIndex) const
{
	TArray<int32> Battery;
	if (!Candidates.IsValidIndex(LeadIndex))
	{
		return Battery;
	}
	Battery.Add(LeadIndex);
	if (!GetDefault<UMilSimSettings>()->Battery.bEnabled)
	{
		return Battery;
	}
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	auto ParentOf = [&Model](const FFireSupportOption& Option)
	{
		const FMilOrgId Own = Option.Unit.IsValid() ? Model.GetOrgOfUnit(Option.Unit) : Model.GetOrgOfVehicle(Option.Vehicle);
		const FMilOrgNode* Node = Model.FindOrg(Own);
		return Node ? Node->Parent : FMilOrgId();
	};
	const FMilOrgId LeadParent = ParentOf(Candidates[LeadIndex]);
	if (!LeadParent.IsValid())
	{
		return Battery;	// ohne Elternverband keine Batterie
	}
	for (int32 i = 0; i < Candidates.Num(); ++i)
	{
		// Schon im Auftrag heisst: dieses Rohr feuert gerade etwas anderes - es wird nicht umgeworfen
		if (i != LeadIndex && !Candidates[i].bBusy && ParentOf(Candidates[i]) == LeadParent)
		{
			Battery.Add(i);
		}
	}
	return Battery;
}

void UMilCombatSubsystem::ExplodeSecondary(const FMilGrenade& Shell, const FMilSpatialGrid& Grid)
{
	const FMilWeaponStats& W = Shell.Weapon->Stats;
	const FMilSecondaryWeaponParams& P = Shell.Weapon->Secondary;
	switch (P.Effect)
	{
	case EMilSecondaryEffect::Flare:
	{
		FMilMarker& Flare = Flares.AddDefaulted_GetRef();
		Flare.Location = Shell.Target;
		Flare.SecondsLeft = P.EffectSeconds;
		Flare.Radius = P.EffectRadius;
		Flare.Faction = Shell.Faction;
		OnFlare.Broadcast(Shell.Target, P.EffectRadius, P.EffectSeconds);
		UE_LOG(LogMilSim, Log, TEXT("Leuchtkugel von %s brennt bei %s (%.0f s, %.0f m)"), *Shell.Thrower.ToString(), *Shell.Target.ToCompactString(),
			P.EffectSeconds, P.EffectRadius / 100.f);
		return;
	}
	case EMilSecondaryEffect::Signal:
	{
		FMilMarker& Marker = SignalMarkers.AddDefaulted_GetRef();
		Marker.Location = Shell.Target;
		Marker.SecondsLeft = P.EffectSeconds;
		Marker.Radius = P.EffectRadius;
		Marker.Faction = Shell.Faction;
		OnSignal.Broadcast(Shell.Target, P.EffectSeconds);
		UE_LOG(LogMilSim, Log, TEXT("Signal von %s markiert %s"), *Shell.Thrower.ToString(), *Shell.Target.ToCompactString());
		return;
	}
	default:
		break;
	}
	// Hohlladung: Volltreffer mit Durchschlag gegen die getroffene Seite; Splitter im kleinen Radius (Fahrzeuge nur durch den Volltreffer)
	const bool bShaped = P.Effect == EMilSecondaryEffect::ShapedCharge;
	if (Shell.HitVehicle != INDEX_NONE && VehicleSubsystem->GetStore().GetIdentities().IsValidIndex(Shell.HitVehicle)
		&& VehicleSubsystem->GetStore().GetIdentities()[Shell.HitVehicle].Faction != Shell.Faction)
	{
		ApplyVehicleHit(Shell.HitVehicle, W.Damage, W.Penetration, Shell.Faction, W.WeaponClass, Shell.Shell.Velocity.GetSafeNormal());
	}
	const int32 Casualties = ApplyBlast(Shell.Target, BlastParams(P), Shell.Faction, bShaped ? FGameplayTag() : W.WeaponClass, Shell.HitVehicle);
	Stats.FindOrAdd(Shell.Faction).SecondaryCasualties += Casualties;
	OnExplosion.Broadcast(Shell.Target, P.BlastRadius);
	UE_LOG(LogMilSim, Log, TEXT("%s von %s schlaegt bei %s ein%s: %d Gegner ausgeschaltet"), *Shell.Weapon->GetName(), *Shell.Thrower.ToString(),
		*Shell.Target.ToCompactString(), Shell.HitVehicle != INDEX_NONE ? TEXT(" (Fahrzeugtreffer)") : TEXT(""), Casualties);
}

void UMilCombatSubsystem::DetonateCharge(const FMilCharge& Charge, const FMilSpatialGrid& Grid)
{
	const FMilWeaponStats& W = Charge.Weapon->Stats;
	const FMilSecondaryWeaponParams& P = Charge.Weapon->Secondary;
	// Das Fahrzeug, an dem die Ladung liegt, erhaelt den vollen Schaden; Umgebung die Sprengwirkung
	const int32 Vehicle = VehicleSubsystem->GetStore().IndexOf(Charge.Vehicle);
	if (Vehicle != INDEX_NONE)
	{
		ApplyVehicleHit(Vehicle, W.Damage, W.Penetration, Charge.Faction, W.WeaponClass, FVector(0.f, 0.f, -1.f));
	}
	const int32 Casualties = ApplyBlast(Charge.Location, BlastParams(P), Charge.Faction, W.WeaponClass, Vehicle);
	Stats.FindOrAdd(Charge.Faction).SecondaryCasualties += Casualties;
	OnExplosion.Broadcast(Charge.Location, P.BlastRadius);
	UE_LOG(LogMilSim, Log, TEXT("Sprengladung von %s detoniert bei %s: %d Gegner ausgeschaltet"), *Charge.Placer.ToString(), *Charge.Location.ToCompactString(), Casualties);
}
