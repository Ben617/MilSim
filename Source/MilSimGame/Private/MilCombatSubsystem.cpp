#include "MilCombatSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilCrewSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "MilGameplayTags.h"
#include "MilOrganizationSubsystem.h"
#include "MilPosture.h"
#include "MilSimLog.h"
#include "MilSimProfiling.h"
#include "MilSimLODSubsystem.h"
#include "MilMorale.h"
#include "MilSpatialGrid.h"
#include "MilUnitSubsystem.h"
#include "MilWeaponCycle.h"

static TAutoConsoleVariable<int32> CVarMilCombatEnabled(
	TEXT("MilSim.Combat.Enabled"), 1,
	TEXT("0 = Zielsuche und Feuern abgeschaltet (z. B. fuer Bewegungstests)."));

static TAutoConsoleVariable<int32> CVarMilShowShots(
	TEXT("MilSim.Debug.ShowShots"), 1,
	TEXT("1 = Schuesse als Leuchtspur-Linien zeichnen."));

bool UMilCombatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilCombatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	PerceptionSubsystem = Collection.InitializeDependency<UMilPerceptionSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
}

void UMilCombatSubsystem::Deinitialize()
{
	Projectiles.Reset();
	Traces.Reset();
	Stats.Reset();
	Super::Deinitialize();
}

UMilCombatSubsystem::FFactionStats UMilCombatSubsystem::GetFactionStats(const FGameplayTag& Faction) const
{
	const FFactionStats* Found = Stats.Find(Faction);
	return Found ? *Found : FFactionStats();
}

void UMilCombatSubsystem::SimulateStep(float StepSeconds, const FMilSpatialGrid& Grid, TConstArrayView<uint8> GridGroups)
{
	CurrentGridGroups = GridGroups;
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();

	// Waffenzustand (Abklingzeit, Nachladen)
	const TArrayView<FMilUnitWeaponState> Weapons = Store.GetWeaponStatesMutable();
	const TConstArrayView<FMilWeaponStats> WeaponStats = Store.GetWeaponStats();
	const TConstArrayView<FMilUnitHealth> Health = Store.GetHealth();
	for (int32 i = 0; i < Weapons.Num(); ++i)
	{
		if (MilSim::Health::CanAct(Health[i]))
		{
			MilSim::Weapons::Tick(Weapons[i], WeaponStats[i], StepSeconds);
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	Traces.RemoveAll([Now](const FShotTrace& T) { return Now - T.Time > 0.15; });

	FMilSimProfiler* Profiler = MilSim::Profiling::Get(GetWorld());
	PrepareStepData();
	{
		MILSIM_PROFILE_SCOPE(Profiler, CombatProjectiles);
		StepProjectiles(StepSeconds, Grid);
	}
	if (CVarMilCombatEnabled.GetValueOnGameThread() == 0)
	{
		return;
	}
	{
		MILSIM_PROFILE_SCOPE(Profiler, CombatTargets);
		UpdateTargets(StepSeconds, Grid);
	}
	{
		MILSIM_PROFILE_SCOPE(Profiler, CombatFire);
		FireWeapons(Grid);
	}
	MILSIM_PROFILE_COUNT(Profiler, LineOfSightTraces, NumLineOfSightTraces);
	MILSIM_PROFILE_COUNT(Profiler, ShotTraces, NumShotTraces);
	MILSIM_PROFILE_COUNT(Profiler, TargetSearches, NumTargetSearches);
	MILSIM_PROFILE_COUNT(Profiler, TargetSearchesDeferred, NumTargetSearchesDeferred);
	NumLineOfSightTraces = NumShotTraces = NumTargetSearches = NumTargetSearchesDeferred = 0;
}

void UMilCombatSubsystem::PrepareStepData()
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 Num = Store.Num();
	Bases.SetNumUninitialized(Num);
	Radii.SetNumUninitialized(Num);
	Heights.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitStats& UnitStats = Store.GetStats()[i];
		Bases[i] = Store.GetTransforms()[i].Location;
		Radii[i] = UnitStats.Radius;
		Heights[i] = MilSim::Health::CanAct(Store.GetHealth()[i])
			? MilSim::Posture::FindModifiers(UnitStats, Store.GetPostures()[i].Current).Height
			: DownedBodyHeight;
		if (CrewSubsystem->IsHiddenInVehicle(i))
		{
			// Verdeckt im Fahrzeug (P5-M3): kein Trefferkoerper (Fahrzeugtreffer folgen in P5-M5)
			Radii[i] = 0.f;
			Heights[i] = 0.f;
		}
	}
}

void UMilCombatSubsystem::UpdateTargets(float StepSeconds, const FMilSpatialGrid& Grid)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilOrganizationModel& Model = OrganizationSubsystem->GetModel();
	const TConstArrayView<FMilUnitIdentity> Identities = Store.GetIdentities();
	const TArrayView<FMilUnitCombat> Combat = Store.GetCombatMutable();
	LineOfSightBudget = MaxLineOfSightTracesPerStep;

	// Ungueltige Ziele verwerfen, gemeinsames Ziel je Verband bestimmen (erste Einheit mit Ziel, Indexreihenfolge)
	FocusTargets.Reset();
	for (int32 i = 0; i < Combat.Num(); ++i)
	{
		const int32 TargetIndex = Store.IndexOf(Combat[i].Target);
		const bool bValid = TargetIndex != INDEX_NONE && MilSim::Health::CanAct(Store.GetHealth()[TargetIndex])
			&& FVector::Dist(Bases[i], Bases[TargetIndex]) <= Store.GetWeaponStats()[i].MaxRange;
		if (!bValid)
		{
			Combat[i].Target = FMilUnitId();
		}
		if (Store.IndexOf(Combat[i].OrderedTarget) == INDEX_NONE || !Store.CanAct(Combat[i].OrderedTarget))
		{
			Combat[i].OrderedTarget = FMilUnitId();
		}
		if (Combat[i].Target.IsValid())
		{
			FocusTargets.FindOrAdd(Model.GetOrgOfUnit(Identities[i].Id), Combat[i].Target);
		}
	}

	TArray<MilSim::Ballistics::FTargetCandidate> Visible;
	TArray<TPair<float, int32>> Candidates;
	for (int32 i = 0; i < Combat.Num(); ++i)
	{
		FMilUnitCombat& UnitCombat = Combat[i];
		UnitCombat.SearchCooldown -= StepSeconds;
		if (UnitCombat.SearchCooldown > 0.f || !MilSim::Health::CanAct(Store.GetHealth()[i]) || !Store.GetWeaponStates()[i].bHasWeapon
			|| CrewSubsystem->IsInVehicle(i))
		{
			continue;
		}
		if (LineOfSightBudget <= 0)
		{
			// Rest im naechsten Schritt; faellige, verschobene Suchen zaehlen (Messgroesse fuer das Budget)
			// (Einheit i ist bereits faellig; spaetere Einheiten wuerden in diesem Schritt noch um StepSeconds verringert)
			++NumTargetSearchesDeferred;
			for (int32 Rest = i + 1; Rest < Combat.Num(); ++Rest)
			{
				const bool bDue = Combat[Rest].SearchCooldown - StepSeconds <= 0.f && MilSim::Health::CanAct(Store.GetHealth()[Rest])
					&& Store.GetWeaponStates()[Rest].bHasWeapon;
				NumTargetSearchesDeferred += bDue ? 1 : 0;
			}
			break;
		}
		UnitCombat.SearchCooldown += SearchInterval;

		const FMilWeaponStats& Weapon = Store.GetWeaponStats()[i];
		// Zielsuche nur innerhalb der Wirkweite (Waffe); erkannt wird nach Sichtweite x Sichtbarkeit x Signatur (P5-M1).
		// Kontakte jenseits der Wirkweite meldet die Aufklaerung des UMilPerceptionSubsystem (je Verband, gestaffelt).
		const float SearchRadius = UnitCombat.OrderedTarget.IsValid() ? Weapon.MaxRange : Weapon.EffectiveRange;
		const float SightRange = Store.GetStats()[i].Perception.SightRange;
		const FGameplayTag& OwnFaction = Identities[i].Faction;
		// Simulations-LOD: kein Gegnerverband naeher als die Suchreichweite (Rand zu Rand) -> kein Kandidat moeglich
		if (SimLODSubsystem->GetEnemyDistance(i) > SearchRadius)
		{
			continue;
		}
		++NumTargetSearches;
		const FMilUnitId Focus = FocusTargets.FindRef(Model.GetOrgOfUnit(Identities[i].Id));

		// Kandidaten: Gegner, handlungsfaehig, innerhalb der Erkennungsreichweite (Sichtbarkeit nach Haltung)
		// Grobes Raster, nur fremde Gruppen (P3-M6); ohne Gruppen: feines Raster, alle
		if (CurrentGridGroups.IsValidIndex(i))
		{
			Grid.QueryRadiusInGroups(Bases[i], SearchRadius, CurrentGridGroups[i], QueryScratch);
		}
		else
		{
			Grid.QueryRadius(Bases[i], SearchRadius, QueryScratch);
		}
		Candidates.Reset();
		for (const int32 j : QueryScratch)
		{
			if (j >= Identities.Num() || Identities[j].Faction == OwnFaction || !MilSim::Health::CanAct(Store.GetHealth()[j])
				|| CrewSubsystem->IsHiddenInVehicle(j))
			{
				continue;
			}
			const float Distance = FVector::Dist(Bases[i], Bases[j]);
			const bool bPriority = Identities[j].Id == UnitCombat.OrderedTarget || Identities[j].Id == Focus;
			// Erkennbar: innerhalb der Erkennungsreichweite (Sichtweite x Sichtbarkeit x Signatur)
			const float Visibility = MilSim::Posture::FindModifiers(Store.GetStats()[j], Store.GetPostures()[j].Current).VisibilityFactor;
			const bool bMoving = Store.GetMovements()[j].Velocity.SizeSquared2D() > FMath::Square(30.f);
			const float Detection = MilSim::Perception::DetectionRange(SightRange, Visibility, bMoving, PerceptionSubsystem->HasFiredRecently(j),
				Store.GetStats()[j].Perception);
			// Vorrangziele (befohlen, Verbandsziel) bis zur Maximalreichweite, auch ohne eigene Erkennung, wenn die Fraktion
			// sie gesehen hat; sonst Erkennung und Effektivreichweite
			const bool bDetectable = Distance <= Detection;
			const bool bPriorityKnown = bPriority && Distance <= Weapon.MaxRange && (bDetectable || PerceptionSubsystem->IsSeenBy(OwnFaction, Identities[j].Id));
			if (bPriorityKnown || (bDetectable && Distance <= Weapon.EffectiveRange))
			{
				Candidates.Add({ bPriorityKnown ? -1.f : Distance, j });
			}
		}
		Candidates.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });

		// Sichtlinie fuer die naechsten Kandidaten (Budget)
		Visible.Reset();
		const FVector Eye = Bases[i] + FVector(0.f, 0.f, Heights[i] * 0.9f);
		for (int32 k = 0; k < Candidates.Num() && k < MaxCandidatesPerSearch && LineOfSightBudget > 0; ++k)
		{
			const int32 j = Candidates[k].Value;
			--LineOfSightBudget;
			if (HasLineOfSight(Eye, Bases[j] + FVector(0.f, 0.f, Heights[j] * 0.6f)))
			{
				// Gesehen -> Kontakt der Fraktion
				PerceptionSubsystem->ReportSeen(OwnFaction, Identities[j].Id, Bases[j]);
				Visible.Add({ Identities[j].Id, static_cast<float>(FVector::DistSquared(Bases[i], Bases[j])) });
			}
		}
		UnitCombat.Target = MilSim::Ballistics::SelectTarget(Visible, UnitCombat.OrderedTarget, Focus, UnitCombat.Target);
	}
}

void UMilCombatSubsystem::FireWeapons(const FMilSpatialGrid& Grid)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const int32 Num = Store.Num();
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitCombat& UnitCombat = Store.GetCombat()[i];
		const int32 Target = Store.IndexOf(UnitCombat.Target);
		if (Target == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[i]) || Store.GetPostures()[i].IsTransitioning()
			|| CrewSubsystem->IsInVehicle(i))
		{
			continue;
		}
		const bool bMayFire = UnitCombat.ROE == MilSimTags::ROE_FireAtWill
			|| (UnitCombat.OrderedTarget.IsValid() && UnitCombat.OrderedTarget == UnitCombat.Target);
		if (!bMayFire)
		{
			continue;
		}

		// Stehende Schuetzen drehen sich zum Ziel
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
		if (Store.GetOrderStates()[i].State == MilSimTags::UnitState_Idle)
		{
			Transform.Yaw = (Bases[Target] - Bases[i]).GetSafeNormal2D().Rotation().Yaw;
		}

		// Feuerdisziplin (P4-M7): nicht durch eigene Leute schiessen (nur pruefen, wenn die Waffe schussbereit ist)
		const FMilUnitWeaponState& WeaponState = Store.GetWeaponStates()[i];
		if (WeaponState.bHasWeapon && !WeaponState.IsReloading() && WeaponState.RoundsLoaded() > 0 && WeaponState.CooldownRemaining <= 0.f)
		{
			const FVector Muzzle = Bases[i] + FVector(0.f, 0.f, Heights[i] * 0.85f);
			const FVector Aim = Bases[Target] + FVector(0.f, 0.f, Heights[Target] * 0.5f);
			Grid.QuerySegment(Muzzle, Aim, 300.f, QueryScratch);
			const FGameplayTag& OwnFaction = Store.GetIdentities()[i].Faction;
			const bool bBlocked = MilSim::Ballistics::IsLineOfFireBlocked(Muzzle, Aim, QueryScratch, Bases, Radii, Heights, 30.f, 80.f,
				[&Store, &OwnFaction, i](int32 j) { return j != i && Store.GetIdentities()[j].Faction == OwnFaction && MilSim::Health::CanAct(Store.GetHealth()[j]); });
			if (bBlocked)
			{
				Stats.FindOrAdd(OwnFaction).FriendlyBlocked++;
				continue;
			}
		}
		const EMilFireResult Result = MilSim::Weapons::TryFire(Store.GetWeaponStatesMutable()[i], Store.GetWeaponStats()[i]);
		if (Result == EMilFireResult::Fired)
		{
			PerceptionSubsystem->NotifyShot(i);
			ResolveShot(i, Target, Grid);
		}
	}
}

void UMilCombatSubsystem::ResolveShot(int32 Shooter, int32 Target, const FMilSpatialGrid& Grid)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilWeaponStats& Weapon = Store.GetWeaponStats()[Shooter];
	const FGameplayTag Faction = Store.GetIdentities()[Shooter].Faction;
	FMilUnitCombat& UnitCombat = Store.GetCombatMutable()[Shooter];
	Stats.FindOrAdd(Faction).ShotsFired++;

	// Streuung: Waffe x Haltung x Bewegung x Verwundung
	float Dispersion = Weapon.DispersionDegrees
		* MilSim::Posture::FindModifiers(Store.GetStats()[Shooter], Store.GetPostures()[Shooter].Current).DispersionFactor
		* MilSim::Morale::DispersionMultiplier(Store.GetMorale()[Shooter], Store.GetStats()[Shooter].Morale); // Unterdrueckung (P4-M6)
	if (Store.GetMovements()[Shooter].Velocity.Size2D() > 10.f)
	{
		Dispersion *= MovingDispersionFactor;
	}
	if (Store.GetHealth()[Shooter].Condition == MilSimTags::Condition_Wounded)
	{
		Dispersion *= WoundedDispersionFactor;
	}

	const FVector Muzzle = Bases[Shooter] + FVector(0.f, 0.f, Heights[Shooter] * 0.85f);
	const FVector Aim = Bases[Target] + FVector(0.f, 0.f, Heights[Target] * 0.5f);
	const float Distance = FVector::Dist(Muzzle, Aim);

	FRandomStream Random(UnitCombat.RandomSeed);
	const FVector Direction = MilSim::Ballistics::DisperseDirection(Aim - Muzzle, Dispersion, Random);
	UnitCombat.RandomSeed = Random.GetCurrentSeed();

	if (Distance >= Weapon.ProjectileThresholdDistance)
	{
		FMilProjectile& Projectile = Projectiles.AddDefaulted_GetRef();
		Projectile.Origin = Muzzle;
		Projectile.Location = Muzzle;
		Projectile.Velocity = Direction * Weapon.MuzzleVelocity;
		Projectile.MaxDistance = Weapon.MaxRange;
		Projectile.Damage = Weapon.Damage;
		Projectile.Shooter = Store.GetIdentities()[Shooter].Id;
		Projectile.Faction = Faction;
		return;
	}

	FVector End;
	float BlockedAt;
	const bool bHit = TraceAndHit(Muzzle, Direction, Weapon.MaxRange, Shooter, Faction, Weapon.Damage, Grid, End, BlockedAt);
	AddTrace(Muzzle, End, bHit);
}

bool UMilCombatSubsystem::TraceAndHit(const FVector& Origin, const FVector& Direction, float MaxDistance, int32 ExcludeIndex,
	const FGameplayTag& ShooterFaction, float Damage, const FMilSpatialGrid& Grid, FVector& OutEnd, float& OutBlockedAt)
{
	OutBlockedAt = TraceWorld(Origin, Direction, MaxDistance);
	// Nur Zellen entlang der Schussbahn (Spielraum: Koerperradius + Bewegung seit dem Rasteraufbau)
	Grid.QuerySegment(Origin, Origin + Direction * OutBlockedAt, 300.f, QueryScratch);

	const MilSim::Ballistics::FUnitHit Hit = MilSim::Ballistics::FindFirstUnitHit(Origin, Direction, OutBlockedAt, QueryScratch, Bases, Radii, Heights, ExcludeIndex);
	OutEnd = Origin + Direction * (Hit.IsValid() ? Hit.Distance : OutBlockedAt);

	// Beinahetreffer (P4-M6): Gegner nahe der Flugbahn werden unterdrueckt (Abstand Koerpermitte - Bahn)
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (const int32 j : QueryScratch)
	{
		if (j == ExcludeIndex || j == Hit.Index || !Store.GetIdentities().IsValidIndex(j) || Store.GetIdentities()[j].Faction == ShooterFaction
			|| !MilSim::Health::CanAct(Store.GetHealth()[j]))
		{
			continue;
		}
		const FVector Body = Bases[j] + FVector(0.f, 0.f, Heights[j] * 0.5f);
		const float Distance = FMath::PointDistToSegment(Body, Origin, OutEnd);
		MilSim::Morale::ApplyNearMiss(Store.GetMoraleMutable()[j], Store.GetStats()[j].Morale, Distance);
	}
	if (!Hit.IsValid())
	{
		return false;
	}

	const FMilUnitId Victim = Store.GetIdentities()[Hit.Index].Id;
	FFactionStats& FactionStats = Stats.FindOrAdd(ShooterFaction);
	if (Store.GetIdentities()[Hit.Index].Faction == ShooterFaction)
	{
		FactionStats.FriendlyHits++;
	}
	else
	{
		FactionStats.EnemyHits++;
	}
	UnitSubsystem->ApplyDamage(Victim, Damage);
	return true;
}

void UMilCombatSubsystem::StepProjectiles(float StepSeconds, const FMilSpatialGrid& Grid)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 p = Projectiles.Num() - 1; p >= 0; --p)
	{
		// Rueckwaerts iterieren und am Ende entfernen -> Reihenfolge der verbleibenden bleibt erhalten
		FMilProjectile& Projectile = Projectiles[p];
		const float Speed = Projectile.Velocity.Size();
		const float SegmentLength = FMath::Min(Speed * StepSeconds, Projectile.MaxDistance - Projectile.TraveledDistance);
		const FVector Direction = Projectile.Velocity / FMath::Max(Speed, 1.f);

		FVector End;
		float BlockedAt;
		const bool bHit = TraceAndHit(Projectile.Location, Direction, SegmentLength, Store.IndexOf(Projectile.Shooter),
			Projectile.Faction, Projectile.Damage, Grid, End, BlockedAt);
		const bool bBlocked = BlockedAt < SegmentLength - 1.f;
		Projectile.TraveledDistance += SegmentLength;
		Projectile.Location = End;

		if (bHit || bBlocked || Projectile.TraveledDistance >= Projectile.MaxDistance - 1.f)
		{
			AddTrace(Projectile.Origin, End, bHit);
			Projectiles.RemoveAt(p, EAllowShrinking::No);
		}
	}
}

bool UMilCombatSubsystem::HasLineOfSight(const FVector& From, const FVector& To) const
{
	++NumLineOfSightTraces;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilLineOfSight), false);
	return !GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_WorldStatic, Params);
}

float UMilCombatSubsystem::TraceWorld(const FVector& From, const FVector& Direction, float MaxDistance) const
{
	++NumShotTraces;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilShot), false);
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, From + Direction * MaxDistance, ECC_WorldStatic, Params))
	{
		return Hit.Distance;
	}
	return MaxDistance;
}

void UMilCombatSubsystem::AddTrace(const FVector& Start, const FVector& End, bool bHitUnit)
{
	if (CVarMilShowShots.GetValueOnGameThread() != 0)
	{
		Traces.Add({ Start, End, bHitUnit, GetWorld()->GetTimeSeconds() });
	}
}

void UMilCombatSubsystem::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	const double Now = GetWorld()->GetTimeSeconds();
	for (const FShotTrace& Trace : Traces)
	{
		if (Now - Trace.Time <= 0.15)
		{
			DrawDebugLine(GetWorld(), Trace.Start, Trace.End, Trace.bHitUnit ? FColor(255, 80, 40) : FColor(255, 220, 90), false, -1.f, 0, 1.5f);
		}
	}
#endif
}
