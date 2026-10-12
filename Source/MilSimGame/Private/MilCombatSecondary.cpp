// Zusatzwaffen (Kapitel Ausruestung und Spezialisierung, E-M6): Panzerfaust (Hohlladung), Granatpistole (Splitter),
// Signal- und Leuchtpistole, Sprengladung. Teil von UMilCombatSubsystem (gleiche Schrittdaten: Bases, Raster, Fahrzeugraster).
#include "MilCombatSubsystem.h"
#include "MilCloseCombat.h"
#include "MilCoverSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilGameplayTags.h"
#include "MilMorale.h"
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
		Secondary.PhaseSeconds = P.ReadySeconds * Store.GetExperience()[UnitIndex].Factors.Reaction;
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
	const FMilWeaponStats& W = Secondary.Weapon->Stats;
	const FMilSecondaryWeaponParams& P = Secondary.Weapon->Secondary;
	const FVector Muzzle = Store.GetTransforms()[UnitIndex].Location + FVector(0.f, 0.f, FMath::Max(60.f, Heights[UnitIndex] * 0.85f));
	const int32 Vehicle = VehicleSubsystem->GetStore().IndexOf(Secondary.TargetVehicle);
	FVector Aim = Vehicle != INDEX_NONE ? GetVehicleAimPoint(Vehicle) : Secondary.TargetLocation;
	// Streuung (reproduzierbar je Einheit) nach Entfernung, Waffe und Erfahrung
	FMilUnitCombat& Combat = Store.GetCombatMutable()[UnitIndex];
	FRandomStream Random(Combat.RandomSeed);
	const float Distance = static_cast<float>(FVector::Dist(Muzzle, Aim));
	const float Deviation = Distance * FMath::Tan(FMath::DegreesToRadians(W.DispersionDegrees)) * Store.GetExperience()[UnitIndex].Factors.Dispersion;
	const float Angle = Random.FRandRange(0.f, 2.f * UE_PI);
	const float Radius = Deviation * FMath::Sqrt(Random.FRand());
	Combat.RandomSeed = Random.GetCurrentSeed();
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
		bSolved = MilSim::Shell::VelocityForSpeed(Muzzle, Aim, W.MuzzleVelocity, P.bHighArc, Velocity);
	}
	if (!bSolved)
	{
		return false; // ausser Reichweite
	}
	FMilGrenade& Shell = Grenades.AddDefaulted_GetRef();
	Shell.Target = Aim;
	Shell.SecondsLeft = 60.f;
	Shell.Shell.Position = Muzzle;
	Shell.Shell.Velocity = Velocity;
	Shell.Thrower = Store.GetIdentities()[UnitIndex].Id;
	Shell.Faction = Store.GetIdentities()[UnitIndex].Faction;
	Shell.Weapon = Secondary.Weapon;
	--Secondary.Ammo;
	Stats.FindOrAdd(Shell.Faction).SecondaryShots++;
	PerceptionSubsystem->NotifyShot(UnitIndex);
	UE_LOG(LogMilSim, Log, TEXT("%s feuert %s auf %s (%.0f m, noch %d)"), *Shell.Thrower.ToString(), *Secondary.Weapon->GetName(),
		*Aim.ToCompactString(), Distance / 100.f, Secondary.Ammo);
	return true;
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
	if (Shell.HitVehicle != INDEX_NONE && VehicleSubsystem->GetStore().GetIdentities().IsValidIndex(Shell.HitVehicle))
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
