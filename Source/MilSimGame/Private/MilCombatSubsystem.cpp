#include "MilCombatSubsystem.h"
#include "MilTraining.h"
#include "MilScenarioSubsystem.h"
#include "MilBallisticShell.h"
#include "MilTacticalProfile.h"
#include "MilFatigue.h"
#include "MilStructureActor.h"
#include "MilWorldSubsystem.h"
#include "MilAir.h"
#include "MilVehicleSystemsSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilExperience.h"
#include "MilCloseCombat.h"
#include "MilCoverSubsystem.h"
#include "MilSimSettings.h"
#include "MilSmokeSubsystem.h"
#include "MilPerceptionSubsystem.h"
#include "MilCrewSubsystem.h"
#include "MilCrew.h"
#include "MilVehicleMath.h"
#include "MilVehicleDamage.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Misc/ScopeExit.h"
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

static TAutoConsoleVariable<int32> CVarMilShowImpacts(
	TEXT("MilSim.Debug.ShowImpacts"), 1,
	TEXT("1 = Einschlaege (gruener Zylinder, mind. 5 m hoch), Abschuesse (gelb) und Geschosse im Flug zeichnen."));

static TAutoConsoleVariable<int32> CVarMilShowShots(
	TEXT("MilSim.Debug.ShowShots"), 1,
	TEXT("1 = Schuesse als Leuchtspur-Linien zeichnen."));

bool UMilCombatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

// Steilfeuerwaffe ausrichten (Spieltest 2026-11-13): Seite mit TraverseRate, Hoehe mit ElevationRate (Grad/s).
// Liefert true, wenn beide Winkel bis auf 1 Grad stehen.
static bool AimStation(FMilWeaponStationState& Station, float WantYaw, float WantPitch, float StepSeconds)
{
	constexpr float TraverseRate = 30.f, ElevationRate = 12.f;
	const float DeltaYaw = FMath::FindDeltaAngleDegrees(Station.Yaw, WantYaw);
	Station.Yaw = FRotator::NormalizeAxis(Station.Yaw + FMath::Clamp(DeltaYaw, -TraverseRate * StepSeconds, TraverseRate * StepSeconds));
	Station.Pitch += FMath::Clamp(WantPitch - Station.Pitch, -ElevationRate * StepSeconds, ElevationRate * StepSeconds);
	return FMath::Abs(FMath::FindDeltaAngleDegrees(Station.Yaw, WantYaw)) <= 1.f && FMath::Abs(WantPitch - Station.Pitch) <= 1.f;
}

void UMilCombatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	OrganizationSubsystem = Collection.InitializeDependency<UMilOrganizationSubsystem>();
	SimLODSubsystem = Collection.InitializeDependency<UMilSimLODSubsystem>();
	PerceptionSubsystem = Collection.InitializeDependency<UMilPerceptionSubsystem>();
	CrewSubsystem = Collection.InitializeDependency<UMilCrewSubsystem>();
	VehicleSubsystem = Collection.InitializeDependency<UMilVehicleSubsystem>();
	EngineeringSubsystem = Collection.InitializeDependency<UMilEngineeringSubsystem>();
	CoverSubsystem = Collection.InitializeDependency<UMilCoverSubsystem>();
	SmokeSubsystem = Collection.InitializeDependency<UMilSmokeSubsystem>();
	WorldSubsystem = Collection.InitializeDependency<UMilWorldSubsystem>();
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
	CurrentStepSeconds = StepSeconds;
	UnitGridForBlast = &Grid;
	RecentLaunches.Reset();
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();

	// Waffenzustand (Abklingzeit, Nachladen)
	const TArrayView<FMilUnitWeaponState> Weapons = Store.GetWeaponStatesMutable();
	const TConstArrayView<FMilWeaponStats> WeaponStats = Store.GetWeaponStats();
	const TConstArrayView<FMilUnitHealth> Health = Store.GetHealth();
	for (int32 i = 0; i < Weapons.Num(); ++i)
	{
		if (MilSim::Health::CanAct(Health[i]))
		{
			const bool bWasReloading = Weapons[i].IsReloading();
			MilSim::Weapons::Tick(Weapons[i], WeaponStats[i], StepSeconds);
			if (!bWasReloading && Weapons[i].IsReloading())
			{
				Weapons[i].ReloadRemaining *= Store.GetExperience()[i].Factors.Reaction // Nachladen nach Erfahrung (N-M2)
					* Store.GetTraining()[i].Craft.Reload;	// und Handwerk (Kapitel AU)
			}
		}
	}

	const double Now = GetWorld()->GetTimeSeconds();
	Traces.RemoveAll([Now](const FShotTrace& T) { return Now - T.Time > 0.15; });
	// Kapitel FX: Schuesse dieses Schritts am Ende an die Darstellung (auch bei abgeschaltetem Kampf)
	FxShots.Reset();
	ON_SCOPE_EXIT
	{
		if (!FxShots.IsEmpty() && OnFxShots.IsBound())
		{
			OnFxShots.Broadcast(FxShots);
		}
		FxShots.Reset();
	};

	FMilSimProfiler* Profiler = MilSim::Profiling::Get(GetWorld());
	PrepareStepData();
	{
		MILSIM_PROFILE_SCOPE(Profiler, CombatProjectiles);
		StepProjectiles(StepSeconds, Grid);
		StepGuided(StepSeconds);
		StepAirMunitions(StepSeconds, Grid); // Luft-Boden-Waffen (C-M2): geloeste Waffen fliegen weiter, auch mit abgeschaltetem Kampf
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
		{
			MILSIM_PROFILE_SCOPE(Profiler, CombatSecondary);
			UpdateCloseAssault(Grid);
			UpdateCloseCombat(StepSeconds);
			UpdateSecondary(StepSeconds, Grid);	// Zusatzwaffen (E-M6), nach dem Nahkampf (setzt die Ansturm-Maske)
			StepGrenades(StepSeconds, Grid);
		}
		FireWeapons(Grid);
		{
			MILSIM_PROFILE_SCOPE(Profiler, CombatStations);
			UpdateStations(StepSeconds, Grid);
		}
	}
	MILSIM_PROFILE_COUNT(Profiler, LineOfSightTraces, NumLineOfSightTraces);
	MILSIM_PROFILE_COUNT(Profiler, ShotTraces, NumShotTraces);
	MILSIM_PROFILE_COUNT(Profiler, TargetSearches, NumTargetSearches);
	MILSIM_PROFILE_COUNT(Profiler, TargetSearchesDeferred, NumTargetSearchesDeferred);
	NumLineOfSightTraces = NumShotTraces = NumTargetSearches = NumTargetSearchesDeferred = 0;
}

void UMilCombatSubsystem::AddCraftForShot(int32 UnitIndex, bool bHit)
{
	const UMilTrainingDefinition* Training = UnitSubsystem->GetTrainingDefinition();
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	if (Training && Store.GetIdentities().IsValidIndex(UnitIndex))
	{
		UnitSubsystem->AddCraftPoints(Store.GetIdentities()[UnitIndex].Id, bHit ? Training->Gain.PerHit : Training->Gain.PerShot);
	}
}

float UMilCombatSubsystem::PostureVisibilityOf(int32 Index) const
{
	if (PostureVisibility.IsValidIndex(Index))
	{
		return PostureVisibility[Index];
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	return Store.GetCurrentPostureModifiers(Index).VisibilityFactor;
}

void UMilCombatSubsystem::PrepareStepData()
{
	// Fahrzeugraster (P5-M9)
	{
		const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
		VehiclePositions.SetNumUninitialized(VStore.Num());
		MaxVehicleHalfDiagonal = 0.f;
		for (int32 v = 0; v < VStore.Num(); ++v)
		{
			VehiclePositions[v] = VStore.GetTransforms()[v].Location;
			const FVector D = VStore.GetDefinitions()[v]->Dimensions;
			MaxVehicleHalfDiagonal = FMath::Max(MaxVehicleHalfDiagonal, 0.5f * FMath::Sqrt(D.X * D.X + D.Y * D.Y));
		}
		VehicleGrid.Rebuild(VehiclePositions);
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const int32 Num = Store.Num();
	Bases.SetNumUninitialized(Num);
	Radii.SetNumUninitialized(Num);
	Heights.SetNumUninitialized(Num);
	PostureVisibility.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitStats& UnitStats = Store.GetStats()[i];
		Bases[i] = Store.GetTransforms()[i].Location;
		Radii[i] = UnitStats.Radius;
		const FMilPostureModifiers& Modifiers = Store.GetCurrentPostureModifiers(i);
		PostureVisibility[i] = Modifiers.VisibilityFactor;
		Heights[i] = MilSim::Health::CanAct(Store.GetHealth()[i]) ? Modifiers.Height : DownedBodyHeight;
		if (CrewSubsystem->IsHiddenInVehicle(i))
		{
			// Verdeckt im Fahrzeug (P5-M3): kein Trefferkoerper (Fahrzeugtreffer folgen in P5-M5)
			Radii[i] = 0.f;
			Heights[i] = 0.f;
		}
	}
	// Teildeckung (KA-M3): Wer an einem Deckungspunkt angekommen ist, nimmt dessen Schutzrichtung, freien Anteil
	// und Schussfeld mit in die Trefferrechnung. Nur die Maske wird durchlaufen - in Deckung stehen wenige.
	CoverShields.SetNum(Num);
	HasCoverShield.Init(0, Num);
	ExposureScratch.Init(1.f, Num);
	if (CoverSubsystem)
	{
		const TConstArrayView<uint8> Mask = CoverSubsystem->GetCoverMask();
		const TArray<FMilCoverPoint>& CoverPoints = CoverSubsystem->GetCoverPoints();
		for (int32 i = 0; i < Num; ++i)
		{
			if (!Mask.IsValidIndex(i) || !Mask[i])
			{
				continue;
			}
			const FMilUnitId Id = Store.GetIdentities()[i].Id;
			const int32 Point = CoverSubsystem->IsInCover(Id) ? CoverSubsystem->GetCoverPointOf(Id) : INDEX_NONE;
			if (!CoverPoints.IsValidIndex(Point))
			{
				continue; // noch auf dem Weg: deckt nichts
			}
			CoverShields[i] = CoverPoints[Point];
			CoverShields[i].Location = Bases[i]; // Richtung des Punktes, gemessen am Ort des Soldaten
			HasCoverShield[i] = 1;
		}
	}
}

static TAutoConsoleVariable<int32> CVarMilPartialCover(
	TEXT("MilSim.Combat.PartialCover"), 1,
	TEXT("1 = Teildeckung wirkt auf die Trefferflaeche (KA-M3); 0 = ganzer Koerper wie vor Kapitel KA."));

float UMilCombatSubsystem::ExposureOf(int32 Index, const FVector& Origin) const
{
	return HasCoverShield.IsValidIndex(Index) && HasCoverShield[Index] && CVarMilPartialCover.GetValueOnGameThread() != 0
		? MilSim::Cover::ExposureAgainst(CoverShields[Index], Origin) : 1.f;
}

FVector UMilCombatSubsystem::GetUnitAimPoint(int32 Index, const FVector& Origin) const
{
	// Mitte des freien Anteils: voller Koerper -> halbe Hoehe wie bisher; Fensterplatz -> Kopf und Schultern
	const float Exposed = FMath::Max(ExposureOf(Index, Origin), 0.05f);
	return Bases[Index] + FVector(0.f, 0.f, Heights[Index] * (1.f - 0.5f * Exposed));
}

// Kapitel Leistung (L-M2): Ziel behalten - nur die Sichtlinie des bisherigen Ziels pruefen (0 = immer vollstaendig suchen)
static TAutoConsoleVariable<int32> CVarMilRetainTargets(TEXT("MilSim.Combat.RetainTargets"), 1,
	TEXT("Zielsuche: bisheriges Ziel bestaetigen statt neu suchen (jede dritte Suche vollstaendig)"), ECVF_Default);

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
		// Grundlast (2026-11-15): Ohne Ziel gibt es nichts zu pruefen - die meisten Soldaten haben in den meisten
		// Schritten keins, und jede Pruefung kostete zwei bis drei Nachschlagevorgaenge.
		if (Combat[i].Target.IsValid())
		{
			const int32 TargetIndex = Store.IndexOf(Combat[i].Target);
			const bool bValid = TargetIndex != INDEX_NONE && MilSim::Health::CanAct(Store.GetHealth()[TargetIndex])
				&& FVector::Dist(Bases[i], Bases[TargetIndex]) <= Store.GetWeaponStats()[i].MaxRange;
			if (!bValid)
			{
				Combat[i].Target = FMilUnitId();
			}
		}
		if (Combat[i].OrderedTarget.IsValid()
			&& (Store.IndexOf(Combat[i].OrderedTarget) == INDEX_NONE || !Store.CanAct(Combat[i].OrderedTarget)))
		{
			Combat[i].OrderedTarget = FMilUnitId();
		}
		if (Combat[i].OrderedTargetVehicle.IsValid())
		{
			const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
			const int32 V = VStore.IndexOf(Combat[i].OrderedTargetVehicle);
			if (V == INDEX_NONE || VStore.GetStates()[V].bDestroyed)
			{
				Combat[i].OrderedTargetVehicle = FMilVehicleId();
			}
		}
		if (Combat[i].TargetVehicle.IsValid())
		{
			const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
			const int32 V = VStore.IndexOf(Combat[i].TargetVehicle);
			// Ein befohlenes Fahrzeug bleibt Ziel, auch wenn ein Soldat naeher ist
			const bool bOrdered = Combat[i].OrderedTargetVehicle == Combat[i].TargetVehicle;
			if (V == INDEX_NONE || VStore.GetStates()[V].bDestroyed || (Combat[i].Target.IsValid() && !bOrdered)
				|| FVector::Dist(Bases[i], VStore.GetTransforms()[V].Location) > Store.GetWeaponStats()[i].MaxRange)
			{
				Combat[i].TargetVehicle = FMilVehicleId();
			}
		}
		if (Combat[i].Target.IsValid())
		{
			FocusTargets.FindOrAdd(Model.GetOrgOfUnit(Identities[i].Id), Combat[i].Target);
		}
	}

	TArray<MilSim::Ballistics::FTargetCandidate> Visible;
	TArray<TPair<float, int32>> Candidates;
	float NightCondition[3];
	float NightRevealed = 1.f;
	PerceptionSubsystem->ComputeConditions(NightCondition, nullptr, nullptr, &NightRevealed);	// NA-M1/M3
	// NA-M3: Leuchtkugeln direkt aus der eigenen Liste (vorher je Kandidat ueber die Wahrnehmung: 1 ms je Schritt)
	auto IsLitByFlare = [this](const FVector& P)
	{
		for (const FMilMarker& Flare : Flares)
		{
			if (Flare.SecondsLeft > 0.f && FVector::DistSquared2D(Flare.Location, P) <= FMath::Square(Flare.Radius))
			{
				return true;
			}
		}
		return false;
	};
	float NightDarkness = 0.f;	// NA-M5: Feuerdisziplin
	float NightHour = 12.f;
	if (const UMilScenarioSubsystem* NightScenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>())
	{
		NightHour = NightScenario->GetSetup().Options.HourOfDay;
		NightDarkness = MilSim::Perception::Darkness(NightHour);
	}
	// NA-Rest: Generationen des Waermebilds (Index = Generation) und Blendung an Braenden und Leuchtkugeln
	const float GenerationFactor[4] = { 1.f,
		MilSim::Perception::NightGenerationFactor(EMilNightDevice::Thermal, 1, NightHour),
		MilSim::Perception::NightGenerationFactor(EMilNightDevice::Thermal, 2, NightHour),
		MilSim::Perception::NightGenerationFactor(EMilNightDevice::Thermal, 3, NightHour) };
	const bool bAnyGlare = NightDarkness > 0.f && PerceptionSubsystem->HasGlareSources();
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
		UnitCombat.SearchCooldown += SearchInterval * Store.GetExperience()[i].Factors.Reaction; // Reaktion (N-M2)

		const FMilWeaponStats& Weapon = Store.GetWeaponStats()[i];
		// Zielprioritaet des Verbandes (UT-M6): einmal je Schuetze, nicht je Kandidat
		bool bPreferDangerous = false;
		if (const UMilTacticalProfile* Profile = OrganizationSubsystem
			? OrganizationSubsystem->GetProfileOfUnit(Identities[i].Id) : nullptr)
		{
			bPreferDangerous = Profile->TargetPriority == EMilTargetPriority::Dangerous;
		}
		// Zielsuche nur innerhalb der Wirkweite (Waffe); erkannt wird nach Sichtweite x Sichtbarkeit x Signatur (P5-M1).
		// Kontakte jenseits der Wirkweite meldet die Aufklaerung des UMilPerceptionSubsystem (je Verband, gestaffelt).
		const float SearchRadius = UnitCombat.OrderedTarget.IsValid() ? Weapon.MaxRange : Weapon.EffectiveRange;
		// NA-M1: Tageszeit, Wetter und Nachtsichtgeraet auch in der Zielwahl (vorher schoss man nachts wie am Tag)
		const EMilNightDevice ShooterDevice = Store.GetStats()[i].Perception.NightDevice;
		const bool bThermalShooter = ShooterDevice == EMilNightDevice::Thermal;
		const float ShooterCondition = NightCondition[FMath::Clamp(static_cast<int32>(ShooterDevice), 0, 2)]
			* (bThermalShooter && NightDarkness > 0.f ? GenerationFactor[FMath::Clamp<int32>(Store.GetStats()[i].Perception.ThermalGeneration, 1, 3)] : 1.f);
		// NA-M5: nachts nur auf kurze Entfernung eroeffnen, solange man selbst nicht unter Feuer liegt
		const bool bNightHoldFire = NightDarkness >= MilSim::Perception::NightHoldFireDarkness
			&& Store.GetMorale()[i].Suppression < MilSim::Perception::NightHoldFireSuppression;
		const float SightRange = Store.GetStats()[i].Perception.SightRange * Store.GetExperience()[i].Factors.Detection // Erfahrung (N-M2)
			* ShooterCondition;
		const FGameplayTag& OwnFaction = Identities[i].Faction;
		// Simulations-LOD: kein Gegnerverband naeher als die Suchreichweite (Rand zu Rand) -> kein Kandidat moeglich
		if (SimLODSubsystem->GetEnemyDistance(i) > SearchRadius)
		{
			continue;
		}
		++NumTargetSearches;
		const FMilUnitId Focus = FocusTargets.FindRef(Model.GetOrgOfUnit(Identities[i].Id));
		const FVector Eye = Bases[i] + FVector(0.f, 0.f, Heights[i] * 0.9f);

		// Ziel behalten (L-M2): bisheriges Ziel weiter gueltig und kein anderes Vorrangziel -> nur dessen Sichtlinie pruefen;
		// jede (MaxRetainedSearches + 1)-te Suche vollstaendig (naehere Bedrohungen)
		if (CVarMilRetainTargets.GetValueOnGameThread() != 0 && UnitCombat.Target.IsValid() && UnitCombat.RetainedSearches < MaxRetainedSearches
			&& (!UnitCombat.OrderedTarget.IsValid() || UnitCombat.OrderedTarget == UnitCombat.Target) && (!Focus.IsValid() || Focus == UnitCombat.Target))
		{
			const int32 TargetIndex = Store.IndexOf(UnitCombat.Target);
			--LineOfSightBudget;
			if (TargetIndex != INDEX_NONE && EngineeringSubsystem->IsInFireArc(i, Eye, Bases[TargetIndex])
				&& HasLineOfSight(Eye, Bases[TargetIndex] + FVector(0.f, 0.f, Heights[TargetIndex] * 0.6f)))
			{
				PerceptionSubsystem->ReportSeen(OwnFaction, UnitCombat.Target, Bases[TargetIndex]);
				++UnitCombat.RetainedSearches;
				continue;
			}
		}
		UnitCombat.RetainedSearches = 0;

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
		// Flugabwehr (KA-M8/C3): Luftziele zuerst. "Zuerst" heisst hier: Die Soldatensuche wird uebersprungen,
		// sobald ein erfassbares Luftziel in Wirkweite ist - dann greift unten die Fahrzeugsuche. Eine Waffe
		// nur fuer Luftziele laesst Bodenziele immer liegen.
		const bool bAirTargetsOnly = Weapon.bAirTargetsOnly;
		bool bAirFirst = bAirTargetsOnly;
		if (!bAirFirst && Weapon.bPreferAirTargets)
		{
			const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
			VehicleGrid.QueryRadius(Bases[i], Weapon.EffectiveRange, VehicleQueryScratch);
			for (const int32 v : VehicleQueryScratch)
			{
				if (VStore.GetIdentities()[v].Faction == OwnFaction || VStore.GetStates()[v].bDestroyed
					|| !VStore.GetMotions()[v].bAirborne
					|| Weapon.Penetration < VStore.GetDefinitions()[v]->Armor.Minimum())
				{
					continue;
				}
				const float Distance = static_cast<float>(FVector::Dist(Bases[i], VStore.GetTransforms()[v].Location));
				if (Distance <= Weapon.EffectiveRange && CanEngageAirTarget(v, Weapon.AirReach, Distance, SightRange))
				{
					bAirFirst = true;
					break;
				}
			}
		}
		if (Weapon.bGuided || bAirFirst)
		{
			QueryScratch.Reset(); // Lenkflugkoerper (A-M4) und Flugabwehr (KA-M8): nur Fahrzeuge
			UnitCombat.Target = FMilUnitId();
		}
		Candidates.Reset();
		const float EffectiveSquared = FMath::Square(Weapon.EffectiveRange);
		const float MaxSquared = FMath::Square(Weapon.MaxRange);
		for (const int32 j : QueryScratch)
		{
			if (j >= Identities.Num() || Identities[j].Faction == OwnFaction || !MilSim::Health::CanAct(Store.GetHealth()[j])
				|| CrewSubsystem->IsHiddenInVehicle(j))
			{
				continue;
			}
			// Guenstige Pruefung zuerst (L-M2): ausserhalb der Wirkweite nur Vorrangziele bis zur Maximalreichweite
			const bool bPriority = Identities[j].Id == UnitCombat.OrderedTarget || Identities[j].Id == Focus;
			const float DistanceSquared = static_cast<float>(FVector::DistSquared(Bases[i], Bases[j]));
			if (DistanceSquared > (bPriority ? MaxSquared : EffectiveSquared))
			{
				continue;
			}
			const float Distance = FMath::Sqrt(DistanceSquared);
			// NA-M5: Feuerdisziplin vor der teuren Sichtbarkeit pruefen - weiter als 150 m kommt nur ein Vorrangziel
			// oder ein feuernder Gegner in Frage (gleiches Ergebnis, nachts sonst 4 ms Zielsuche je Schritt)
			if (bNightHoldFire && !bPriority && Distance > MilSim::Perception::NightHoldFireRange && !PerceptionSubsystem->HasFiredRecently(j))
			{
				continue;
			}
			// Erkennbar: innerhalb der Erkennungsreichweite (Sichtweite x Sichtbarkeit x Signatur)
			const float Visibility = PostureVisibilityOf(j) * EngineeringSubsystem->ConcealmentFactor(j); // Tarnung (H-M5: Wald, Gebaeude)
			const bool bMoving = Store.GetMovements()[j].Velocity.SizeSquared2D() > FMath::Square(30.f);
			const bool bTargetFiring = PerceptionSubsystem->HasFiredRecently(j);
			float Detection = MilSim::Perception::DetectionRange(SightRange, Visibility, bMoving, bTargetFiring,
				Store.GetStats()[j].Perception);
			// NA-Rest: Blendung im Waermebild - an Brand oder Leuchtkugel nur wie mit Restlichtverstaerker
			float TargetCondition = ShooterCondition;
			if (bAnyGlare && bThermalShooter && ShooterCondition > 0.f && PerceptionSubsystem->IsThermalGlare(Bases[j]))
			{
				TargetCondition = FMath::Min(ShooterCondition, NightCondition[static_cast<int32>(EMilNightDevice::Intensifier)]);
				Detection *= TargetCondition / ShooterCondition;
			}
			// NA-M3: Muendungsfeuer und Leuchtkugel heben die Dunkelheit auf (SightRange enthaelt schon den Nachtfaktor)
			if (TargetCondition < NightRevealed && TargetCondition > 0.f && (bTargetFiring || IsLitByFlare(Bases[j])))
			{
				Detection *= MilSim::Perception::RevealedCondition(TargetCondition, NightRevealed) / TargetCondition;
			}
			// Vorrangziele (befohlen, Verbandsziel) bis zur Maximalreichweite, auch ohne eigene Erkennung, wenn die Fraktion
			// sie gesehen hat; sonst Erkennung und Effektivreichweite
			const bool bDetectable = Distance <= Detection;
			const bool bPriorityKnown = bPriority && Distance <= Weapon.MaxRange && (bDetectable || PerceptionSubsystem->IsSeenBy(OwnFaction, Identities[j].Id));
			if (bPriorityKnown || (bDetectable && Distance <= Weapon.EffectiveRange
				&& (!bNightHoldFire || bTargetFiring || Distance <= MilSim::Perception::NightHoldFireRange)))
			{
				// Bevorzugte Rollen (E-M7, z. B. Scharfschuetze gegen Fuehrer/MG) zaehlen naeher
				const bool bPreferred = !Weapon.PreferredTargetRoles.IsEmpty() && Weapon.PreferredTargetRoles.HasTagExact(Identities[j].Role);
				float Weight = bPreferred ? Weapon.PreferredTargetFactor : 1.f;
				// Zielprioritaet aus dem taktischen Profil (UT-M6): Wer auf den gefaehrlichsten Gegner zielt,
				// nimmt den, der selbst gerade im Gefecht steht oder eine Zusatzwaffe traegt - auch wenn ein
				// anderer naeher ist.
				if (bPreferDangerous)
				{
					const bool bEngaged = Store.GetCombat()[j].Target.IsValid() || Store.GetCombat()[j].TargetVehicle.IsValid();
					const bool bHeavy = Store.GetSecondary().IsValidIndex(j) && Store.GetSecondary()[j].Ammo > 0;
					if (bEngaged || bHeavy)
					{
						Weight *= 0.5f;
					}
				}
				Candidates.Add({ bPriorityKnown ? -1.f : Distance * Weight, j });
			}
		}
		// Nur die besten MaxCandidatesPerSearch brauchen eine Reihenfolge (L-M2): Teilauswahl statt vollstaendiger Sortierung
		auto Less = [](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; };
		if (Candidates.Num() > MaxCandidatesPerSearch)
		{
			for (int32 k = 0; k < MaxCandidatesPerSearch; ++k)
			{
				int32 Best = k;
				for (int32 m = k + 1; m < Candidates.Num(); ++m)
				{
					Best = Less(Candidates[m], Candidates[Best]) ? m : Best;
				}
				Candidates.Swap(k, Best);
			}
			Candidates.SetNum(MaxCandidatesPerSearch, EAllowShrinking::No);
		}
		else
		{
			Candidates.Sort(Less);
		}

		// Sichtlinie fuer die naechsten Kandidaten (Budget)
		Visible.Reset();
		for (int32 k = 0; k < Candidates.Num() && k < MaxCandidatesPerSearch && LineOfSightBudget > 0; ++k)
		{
			const int32 j = Candidates[k].Value;
			--LineOfSightBudget;
			// Schussfeld (S-M2): wer am Fenster steht, sieht nur in seinen Sektor
			if (EngineeringSubsystem->IsInFireArc(i, Eye, Bases[j])
				&& HasLineOfSight(Eye, Bases[j] + FVector(0.f, 0.f, Heights[j] * 0.6f)))
			{
				// Gesehen -> Kontakt der Fraktion
				PerceptionSubsystem->ReportSeen(OwnFaction, Identities[j].Id, Bases[j]);
				const bool bPreferred = !Weapon.PreferredTargetRoles.IsEmpty() && Weapon.PreferredTargetRoles.HasTagExact(Identities[j].Role);
				Visible.Add({ Identities[j].Id, static_cast<float>(FVector::DistSquared(Bases[i], Bases[j])) * (bPreferred ? FMath::Square(Weapon.PreferredTargetFactor) : 1.f) });
			}
		}
		UnitCombat.Target = MilSim::Ballistics::SelectTarget(Visible, UnitCombat.OrderedTarget, Focus, UnitCombat.Target);
		// Befohlenes Fahrzeug (Angriffsbefehl auf ein gegnerisches Fahrzeug): geht allem anderen vor, solange es lebt
		// und die Waffe es erreicht - genauso wie ein befohlener Soldat.
		if (UnitCombat.OrderedTargetVehicle.IsValid())
		{
			const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
			const int32 Ordered = VStore.IndexOf(UnitCombat.OrderedTargetVehicle);
			if (Ordered != INDEX_NONE && !VStore.GetStates()[Ordered].bDestroyed
				&& Weapon.Penetration >= VStore.GetDefinitions()[Ordered]->Armor.Minimum()
				&& CanEngageAirTarget(Ordered, Weapon.AirReach, static_cast<float>(FVector::Dist(Bases[i], VStore.GetTransforms()[Ordered].Location)), SightRange)
				&& FVector::Dist(Bases[i], VStore.GetTransforms()[Ordered].Location) <= Weapon.MaxRange)
			{
				UnitCombat.Target = FMilUnitId();
				UnitCombat.TargetVehicle = UnitCombat.OrderedTargetVehicle;
				continue;
			}
		}
		if (!UnitCombat.Target.IsValid() && LineOfSightBudget > 0)
		{
			const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
			FMilVehicleId Best;
			VehicleGrid.QueryRadius(Bases[i], Weapon.EffectiveRange, VehicleQueryScratch);
			// Erkennbare gegnerische Fahrzeuge in Wirkweite; Sichtlinie nur fuer die zwei naechsten (P5-M9)
			TArray<TPair<float, int32>, TInlineAllocator<8>> VehicleCandidates;
			for (const int32 v : VehicleQueryScratch)
			{
				const UMilVehicleDefinition* VehicleDef = VStore.GetDefinitions()[v];
				if (VStore.GetIdentities()[v].Faction == OwnFaction || VStore.GetStates()[v].bDestroyed || Weapon.Penetration < VehicleDef->Armor.Minimum())
				{
					continue;
				}
				// Flugabwehr (KA-M8/C3): Eine Waffe nur fuer Luftziele schiesst nicht auf Panzer
				if (bAirTargetsOnly && !VStore.GetMotions()[v].bAirborne)
				{
					continue;
				}
				const float Distance = FVector::Dist(Bases[i], VStore.GetTransforms()[v].Location);
				if (Distance < Weapon.MinRange)
				{
					continue;
				}
				const bool bMoving = FMath::Abs(VStore.GetMotions()[v].Speed) > 50.f;
				// Flugabwehr (A-M12): Hoehenstufe und Zielgroesse entscheiden, ob der Soldat das Luftziel bekaempfen kann
				if (!CanEngageAirTarget(v, Weapon.AirReach, Distance, SightRange))
				{
					continue;
				}
				// TA-M6: dieselbe Sichtbarkeit wie die Wahrnehmung (Silhouette, Staub, Wald, Tarnung) statt fest 1,0;
				// gelenkte Waffen nur auf Ziele, die die eigene Seite mindestens erkannt hat
				// (Luftziele ausgenommen: ein Luftfahrzeug am Himmel ist sofort als solches erkannt - Test AirTargetPriority)
				if (Weapon.bGuided && !VStore.GetMotions()[v].bAirborne && PerceptionSubsystem->GetVehicleSeenLevel(OwnFaction, VStore.GetIdentities()[v].Id) < 1)
				{
					continue;
				}
				if (Distance <= Weapon.EffectiveRange
					&& Distance <= MilSim::Perception::DetectionRange(SightRange, PerceptionSubsystem->GetVehicleVisibility(v, Store.GetStats()[i].Perception.NightDevice), bMoving, false, VehicleDef->Perception))
				{
					VehicleCandidates.Add({ Distance, v });
				}
			}
			VehicleCandidates.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
			for (int32 k = 0; k < VehicleCandidates.Num() && k < 2 && LineOfSightBudget > 0 && !Best.IsValid(); ++k)
			{
				--LineOfSightBudget;
				const FVector Aim = GetVehicleAimPoint(VehicleCandidates[k].Value);
				if (EngineeringSubsystem->IsInFireArc(i, Eye, Aim) && HasLineOfSight(Eye, Aim) && !PerceptionSubsystem->IsBlockedByForest(Eye, Aim))
				{
					Best = VStore.GetIdentities()[VehicleCandidates[k].Value].Id;
				}
			}
			UnitCombat.TargetVehicle = Best;
		}
	}
}

bool UMilCombatSubsystem::CanEngageAirTarget(int32 VehicleIndex, EMilAirReach Reach, float Distance, float SightRange) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const FMilVehicleMotion& Motion = VStore.GetMotions()[VehicleIndex];
	if (!Motion.bAirborne)
	{
		return true;
	}
	// Hoehenstufe (C-M1): die Waffe muss so hoch wirken
	if (!MilSim::Air::CanReach(Reach, Motion.Band))
	{
		return false;
	}
	// Erfassbarkeit (A-M12): Tiefflug deckt, Hoehe zeigt - und eine Kleindrohne faellt erst dicht vor dem Posten auf
	const float Range = SightRange * MilSim::Air::DetectionFactor(Motion.Band)
		* MilSim::Air::SizeDetectionFactor(VStore.GetDefinitions()[VehicleIndex]->Flight.AirSize);
	return Distance <= Range;
}

float UMilCombatSubsystem::AirTargetDispersion(FMilVehicleId Target, bool bSmallTargetCapable) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const int32 Index = VStore.IndexOf(Target);
	if (Index == INDEX_NONE || !VStore.GetMotions()[Index].bAirborne)
	{
		return 1.f;
	}
	return MilSim::Air::SizeDispersionFactor(VStore.GetDefinitions()[Index]->Flight.AirSize, bSmallTargetCapable);
}

FVector UMilCombatSubsystem::GetVehicleAimPoint(int32 VehicleIndex) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	return VStore.GetTransforms()[VehicleIndex].Location + FVector(0.f, 0.f, VStore.GetDefinitions()[VehicleIndex]->Dimensions.Z * 0.5f);
}

FVector UMilCombatSubsystem::GetVehicleLeadPoint(int32 VehicleIndex, const FVector& Muzzle, float ProjectileSpeed) const
{
	const FVector Aim = GetVehicleAimPoint(VehicleIndex);
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	if (ProjectileSpeed <= 0.f || !VStore.GetMotions().IsValidIndex(VehicleIndex))
	{
		return Aim;
	}
	// Geschwindigkeit liegt als Betrag entlang der Fahrzeugachse vor (negativ = rueckwaerts); die Hoehenaenderung
	// eines steigenden Luftfahrzeugs bleibt unberuecksichtigt (waagerechter Vorhalt).
	const FMilVehicleMotion& Motion = VStore.GetMotions()[VehicleIndex];
	const FVector Velocity = FRotator(0.f, VStore.GetTransforms()[VehicleIndex].Yaw, 0.f).Vector() * Motion.Speed;
	return MilSim::Ballistics::LeadPoint(Muzzle, Aim, Velocity, ProjectileSpeed);
}

int32 UMilCombatSubsystem::TraceVehicles(const FVector& Origin, const FVector& Direction, float MaxDistance, FMilVehicleId Exclude, float& OutDistance) const
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	int32 Best = INDEX_NONE;
	OutDistance = MaxDistance;
	if (VStore.Num() == 0)
	{
		return Best;
	}
	// Nur Fahrzeuge nahe der Strecke (Raster), Rand = groesste halbe Diagonale
	VehicleGrid.QuerySegment(Origin, Origin + Direction * MaxDistance, MaxVehicleHalfDiagonal + 100.f, VehicleQueryScratch);
	for (const int32 v : VehicleQueryScratch)
	{
		if (!VStore.GetIdentities().IsValidIndex(v) || VStore.GetIdentities()[v].Id == Exclude)
		{
			continue;
		}
		const FMilVehicleTransform& T = VStore.GetTransforms()[v];
		const float Distance = MilSim::VehicleMath::IntersectRay(Origin, Direction, OutDistance, T.Location, T.Yaw, VStore.GetDefinitions()[v]->Dimensions);
		if (Distance >= 0.f && Distance < OutDistance)
		{
			OutDistance = Distance;
			Best = v;
		}
	}
	return Best;
}

void UMilCombatSubsystem::ApplyVehicleHit(int32 VehicleIndex, float Damage, float Penetration, const FGameplayTag& ShooterFaction,
	const FGameplayTag& WeaponClass, const FVector& ShotDirection)
{
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[VehicleIndex];
	FMilVehicleState& State = VStore.GetStatesMutable()[VehicleIndex];
	FMilVehicleRuntime& Runtime = VStore.GetRuntimesMutable()[VehicleIndex];
	if (State.bDestroyed)
	{
		return; // Wrack: haelt Geschosse auf, nimmt keinen Schaden mehr
	}
	const FMilVehicleId Vehicle = VStore.GetIdentities()[VehicleIndex].Id;
	FRandomStream Random(State.RandomSeed);
	// Waffenkategorie (leer = Gewehr) und getroffene Seite (E-M5)
	static const FGameplayTag Rifle = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Rifle"), false);
	const FVector Local = FRotator(0.f, VStore.GetTransforms()[VehicleIndex].Yaw, 0.f).UnrotateVector(ShotDirection);
	const float SideArmor = ShotDirection.IsNearlyZero() ? Definition->Armor.Minimum() : Definition->Armor.ForShotDirection(Local);
	const MilSim::VehicleDamage::FHitOutcome Outcome = MilSim::VehicleDamage::ApplyHit(*Definition, Runtime, State, Damage, Penetration, Random,
		WeaponClass.IsValid() ? WeaponClass : Rifle, SideArmor);
	State.RandomSeed = Random.GetCurrentSeed();
	FFactionStats& FactionStats = Stats.FindOrAdd(ShooterFaction);
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	// Nebelwurfanlage (Z-M4): Nebelwand in Richtung des Schuetzen, wenn dort noch keine Wolke steht
	if (Runtime.SmokeSalvosUsed < Definition->SmokeLauncherSalvos && SmokeSubsystem && !ShotDirection.IsNearlyZero() && !Outcome.bDestroyed)
	{
		const FVector Wall = VStore.GetTransforms()[VehicleIndex].Location - ShotDirection.GetSafeNormal2D() * 1500.f;
		bool bCovered = false;
		for (const MilSim::Smoke::FCloud& Cloud : SmokeSubsystem->GetClouds())
		{
			bCovered |= FVector::Dist2D(Cloud.Center, Wall) < Cloud.MaxRadius;
		}
		if (!bCovered)
		{
			++Runtime.SmokeSalvosUsed;
			SmokeSubsystem->AddCloud(Wall, GetDefault<UMilSimSettings>()->Smoke.ShellRadius);
			UE_LOG(LogMilSim, Log, TEXT("%s: Nebelwurfanlage (noch %d)"), *Vehicle.ToString(), Definition->SmokeLauncherSalvos - Runtime.SmokeSalvosUsed);
		}
	}
	// Insassen: Unterdrueckung durch den Einschlag
	for (const FMilUnitId Occupant : Runtime.Seats)
	{
		if (FMilUnitMorale* Morale = Store.FindMoraleMutable(Occupant))
		{
			Morale->Suppression = FMath::Min(1.f, Morale->Suppression + (Outcome.bPenetrated ? 0.3f : 0.15f));
			Morale->TimeSinceSuppressed = 0.f;
		}
	}
	if (!Outcome.bPenetrated)
	{
		FactionStats.VehicleHitsNoEffect++;
		return;
	}
	FactionStats.VehicleHits++;
	if (Outcome.CrewDamage > 0.f)
	{
		// Ein verdeckter Insasse wird verwundet (reproduzierbar gewaehlt)
		TArray<FMilUnitId> Inside;
		for (int32 Seat = 0; Seat < Runtime.Seats.Num(); ++Seat)
		{
			if (Runtime.Seats[Seat].IsValid() && Store.CanAct(Runtime.Seats[Seat]) && !(Definition->Seats.IsValidIndex(Seat) && Definition->Seats[Seat].bExposed))
			{
				Inside.Add(Runtime.Seats[Seat]);
			}
		}
		if (!Inside.IsEmpty())
		{
			UnitSubsystem->ApplyDamage(Inside[Random.RandRange(0, Inside.Num() - 1)], Outcome.CrewDamage);
			State.RandomSeed = Random.GetCurrentSeed();
		}
	}
	if (Outcome.bDestroyed)
	{
		FactionStats.VehiclesDestroyed++;
		UE_LOG(LogMilSim, Log, TEXT("Fahrzeug %s zerstoert"), *Vehicle.ToString());
		CrewSubsystem->EjectAll(Vehicle, 50.f); // Insassen steigen verwundet aus
		return;
	}
	// Luftfahrzeug (C-M1): schwer getroffen geht es zu Boden - Drehfluegler notlanden, Starrfluegler stuerzen ab (Besatzung kann aussteigen)
	if (Definition->Category == EMilVehicleCategory::Air && VStore.GetMotions()[VehicleIndex].bAirborne && !State.bForcedLanding)
	{
		float Total = 0.f, Maximum = 0.f;
		for (int32 z = 0; z < Runtime.ZoneHealth.Num() && z < Definition->Zones.Num(); ++z)
		{
			Total += Runtime.ZoneHealth[z];
			Maximum += Definition->Zones[z].MaxHealth;
		}
		const float Fraction = Maximum > 0.f ? Total / Maximum : 1.f;
		if (MilSim::Air::CanForceLand(Definition->Flight.bRotaryWing, Fraction))
		{
			State.bForcedLanding = true;
			VStore.GetMotionsMutable()[VehicleIndex].Waypoints.Reset();
			VStore.GetMotionsMutable()[VehicleIndex].NextWaypoint = 0;
			UE_LOG(LogMilSim, Log, TEXT("Luftfahrzeug %s geht zur Notlandung (%.0f %% Zustand)"), *Vehicle.ToString(), Fraction * 100.f);
		}
		else if (!Definition->Flight.bRotaryWing && Fraction < MilSim::Air::ForceLandHealthFraction)
		{
			UE_LOG(LogMilSim, Log, TEXT("Luftfahrzeug %s abgestuerzt"), *Vehicle.ToString());
			State.bDestroyed = true;
			FactionStats.VehiclesDestroyed++;
			CrewSubsystem->EjectAll(Vehicle, 60.f); // Besatzung kann den Absturz ueberleben
		}
	}
}

void UMilCombatSubsystem::FireWeapons(const FMilSpatialGrid& Grid)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const int32 Num = Store.Num();
	if (FriendlyBlockSteps.Num() != Num)
	{
		FriendlyBlockSteps.Init(0, Num);
	}
	for (int32 i = 0; i < Num; ++i)
	{
		FMilUnitCombat& UnitCombat = Store.GetCombatMutable()[i];
		// Unterdruecken (T-M2): Feuerschlag endet nach seiner Dauer (zaehlt auch in Feuerpausen)
		if (UnitCombat.FireMode == EMilFireMode::Neutralize)
		{
			UnitCombat.FireModeSeconds -= CurrentStepSeconds;
			if (UnitCombat.FireModeSeconds <= 0.f || !Store.CanAct(UnitCombat.OrderedTarget))
			{
				UnitCombat.FireMode = EMilFireMode::Normal;
				UnitCombat.OrderedTarget = FMilUnitId();
			}
		}
		if (FriendlyBlockSteps[i] > 0)
		{
			--FriendlyBlockSteps[i];
			continue; // eigene Leute standen eben noch in der Schusslinie (Feuerpause, siehe unten)
		}
		const int32 Target = Store.IndexOf(UnitCombat.Target);
		const int32 TargetVehicle = Target == INDEX_NONE ? VehicleSubsystem->GetStore().IndexOf(UnitCombat.TargetVehicle) : INDEX_NONE;
		// Niederhalten ohne sichtbares Ziel (T-M2): Feuer auf den Ort (bzw. den zuletzt gesehenen Ort des befohlenen Ziels)
		bool bAreaFire = false;
		if (Target == INDEX_NONE && TargetVehicle == INDEX_NONE && UnitCombat.FireMode == EMilFireMode::Suppress && UnitCombat.FireRadius > 0.f)
		{
			const int32 Ordered = Store.IndexOf(UnitCombat.OrderedTarget);
			if (Ordered != INDEX_NONE && Store.CanAct(UnitCombat.OrderedTarget) && PerceptionSubsystem->IsSeenBy(Store.GetIdentities()[i].Faction, UnitCombat.OrderedTarget))
			{
				UnitCombat.FireLocation = Bases[Ordered];
			}
			UnitCombat.FireModeSeconds -= CurrentStepSeconds;
			bAreaFire = UnitCombat.FireModeSeconds <= 0.f;
			if (!bAreaFire)
			{
				continue;
			}
		}
		if ((Target == INDEX_NONE && TargetVehicle == INDEX_NONE && !bAreaFire) || !MilSim::Health::CanAct(Store.GetHealth()[i]) || Store.GetPostures()[i].IsTransitioning()
			|| CrewSubsystem->IsInVehicle(i))
		{
			continue;
		}
		FVector AimPoint;
		if (bAreaFire)
		{
			// Zufaelliger Punkt im Bereich (reproduzierbar je Einheit), etwa Koerpermitte ueber dem Boden
			FRandomStream Random(UnitCombat.RandomSeed);
			const float Angle = Random.FRandRange(0.f, 2.f * UE_PI);
			const float Radius = UnitCombat.FireRadius * FMath::Sqrt(Random.FRand());
			UnitCombat.RandomSeed = Random.GetCurrentSeed();
			AimPoint = UnitCombat.FireLocation + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 60.f);
		}
		else
		{
			// Vorhalt auf fahrende Fahrzeuge (KA-M8/C2); gegen Soldaten bleibt es der Koerperpunkt
			AimPoint = Target != INDEX_NONE ? GetUnitAimPoint(Target, Bases[i])
				: GetVehicleLeadPoint(TargetVehicle, Bases[i], Store.GetWeaponStats()[i].MuzzleVelocity);
		}
		// Einsatzregel (UT-M6): "Feuer frei" schiesst auf alles Sichtbare, "nur sichere Ziele" erst in
		// wirksamer Schussweite (auf weite Entfernung verraet man nur seine Stellung), "Feuer halten" nur auf
		// ausdruecklichen Befehl. Ein befohlenes Ziel geht in jedem Fall vor.
		const bool bOrderedTarget = (UnitCombat.OrderedTarget.IsValid() && UnitCombat.OrderedTarget == UnitCombat.Target)
			|| (UnitCombat.OrderedTargetVehicle.IsValid() && UnitCombat.OrderedTargetVehicle == UnitCombat.TargetVehicle);
		const float TargetDistance = Target != INDEX_NONE ? static_cast<float>(FVector::Dist(Bases[i], Bases[Target]))
			: static_cast<float>(FVector::Dist(Bases[i], AimPoint));
		bool bMayFire = UnitCombat.ROE == MilSimTags::ROE_FireAtWill || bAreaFire
			|| UnitCombat.FireMode != EMilFireMode::Normal || bOrderedTarget;
		if (!bMayFire && UnitCombat.ROE == MilSimTags::ROE_Aimed)
		{
			bMayFire = TargetDistance <= Store.GetWeaponStats()[i].EffectiveRange;
		}
		// Feuereroeffnungsentfernung aus dem Auftrag (UT-M6): Hinterhalt - erst feuern, wenn er nah genug ist
		if (bMayFire && !bOrderedTarget && UnitCombat.FireAtRangeCm > 0.f && TargetDistance > UnitCombat.FireAtRangeCm)
		{
			bMayFire = false;
		}
		if (!bMayFire)
		{
			continue;
		}

		// Stehende Schuetzen drehen sich zum Ziel
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
		if (Store.GetOrderStates()[i].State == MilSimTags::UnitState_Idle)
		{
			Transform.Yaw = (AimPoint - Bases[i]).GetSafeNormal2D().Rotation().Yaw;
		}

		// Feuerdisziplin (P4-M7): nicht durch eigene Leute schiessen (nur pruefen, wenn die Waffe schussbereit ist)
		const FMilUnitWeaponState& WeaponState = Store.GetWeaponStates()[i];
		if (WeaponState.bHasWeapon && !WeaponState.IsReloading() && WeaponState.RoundsLoaded() > 0 && WeaponState.CooldownRemaining <= 0.f)
		{
			const FVector Muzzle = Bases[i] + FVector(0.f, 0.f, Heights[i] * 0.85f);
			const FVector Aim = AimPoint;
			Grid.QuerySegment(Muzzle, Aim, 300.f, QueryScratch);
			const FGameplayTag& OwnFaction = Store.GetIdentities()[i].Faction;
			const bool bBlocked = MilSim::Ballistics::IsLineOfFireBlocked(Muzzle, Aim, QueryScratch, Bases, Radii, Heights, 30.f, 80.f,
				[&Store, &OwnFaction, i](int32 j) { return j != i && Store.GetIdentities()[j].Faction == OwnFaction && MilSim::Health::CanAct(Store.GetHealth()[j]); });
			if (bBlocked)
			{
				Stats.FindOrAdd(OwnFaction).FriendlyBlocked++;
				FriendlyBlockSteps[i] = FriendlyBlockRecheckSteps;
				continue;
			}
		}
		const EMilFireResult Result = MilSim::Weapons::TryFire(Store.GetWeaponStatesMutable()[i], Store.GetWeaponStats()[i]);
		if (Result == EMilFireResult::Fired)
		{
			PerceptionSubsystem->NotifyShot(i);
			ResolveShot(i, AimPoint, Grid);
			if (bAreaFire)
			{
				Store.GetCombatMutable()[i].FireModeSeconds = SuppressAreaInterval;
			}
			else if (UnitCombat.FireMode == EMilFireMode::Neutralize)
			{
				Store.GetWeaponStatesMutable()[i].CooldownRemaining *= NeutralizeCadenceFactor; // erhoehte Kadenz
			}
		}
	}
}

void UMilCombatSubsystem::ResolveShot(int32 Shooter, const FVector& Aim, const FMilSpatialGrid& Grid)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilWeaponStats& Weapon = Store.GetWeaponStats()[Shooter];
	const FGameplayTag Faction = Store.GetIdentities()[Shooter].Faction;
	FMilUnitCombat& UnitCombat = Store.GetCombatMutable()[Shooter];
	Stats.FindOrAdd(Faction).ShotsFired++;
	AddCraftForShot(Shooter, false);	// Kapitel AU: Handwerk waechst durch Schiessen

	// Streuung: Waffe x Haltung x Bewegung x Verwundung
	float Dispersion = Weapon.DispersionDegrees
		* MilSim::Posture::FindModifiers(Store.GetStats()[Shooter], Store.GetPostures()[Shooter].Current).DispersionFactor
		* MilSim::Morale::DispersionMultiplier(Store.GetMorale()[Shooter], Store.GetStats()[Shooter].Morale) // Unterdrueckung (P4-M6)
		* Store.GetExperience()[Shooter].Factors.Dispersion // Erfahrung (N-M2; seit Kapitel AU in den Daten 1,0)
		* Store.GetTraining()[Shooter].Craft.Dispersion // Treffsicherheit nach Handwerk (Kapitel AU)
		* MilSim::Fatigue::DispersionFactor(Store.GetFatigue()[Shooter], Store.GetStats()[Shooter].Fatigue); // UT-M4
	if (Store.GetMovements()[Shooter].Velocity.Size2D() > 10.f)
	{
		Dispersion *= MovingDispersionFactor;
	}
	if (Store.GetHealth()[Shooter].Condition == MilSimTags::Condition_Wounded)
	{
		Dispersion *= WoundedDispersionFactor;
	}
	Dispersion *= AirTargetDispersion(UnitCombat.TargetVehicle, Weapon.bSmallTargetCapable);	// A-M12: kleines Luftziel

	const FVector Muzzle = Bases[Shooter] + FVector(0.f, 0.f, Heights[Shooter] * 0.85f);
	const float Distance = FVector::Dist(Muzzle, Aim);

	if (Weapon.bGuided)
	{
		LaunchGuided(Muzzle, Weapon, Weapon.Damage, Weapon.Penetration, Shooter, FMilVehicleId(), UnitCombat.TargetVehicle, Faction);
		return;
	}
	FRandomStream Random(UnitCombat.RandomSeed);
	const FVector Direction = MilSim::Ballistics::DisperseDirection(Aim - Muzzle, Dispersion, Random);
	UnitCombat.RandomSeed = Random.GetCurrentSeed();
	FireRound(Muzzle, Direction, Distance, Weapon, Weapon.Damage, Weapon.Penetration, Shooter, FMilVehicleId(), Faction, Grid);
}

void UMilCombatSubsystem::FireRound(const FVector& Muzzle, const FVector& Direction, float Distance, const FMilWeaponStats& Weapon, float Damage,
	float Penetration, int32 ShooterIndex, FMilVehicleId ShooterVehicle, const FGameplayTag& Faction, const FMilSpatialGrid& Grid)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	if (Distance >= Weapon.ProjectileThresholdDistance)
	{
		FMilProjectile& Projectile = Projectiles.AddDefaulted_GetRef();
		Projectile.Origin = Muzzle;
		Projectile.Location = Muzzle;
		// Fallkurve (Kapitel KA, KA-M8 / C4): Auch die Kugel faellt. Bisher flog sie schnurgerade, waehrend
		// nur schwere Munition (`MilSim::Shell`) eine Bahn hatte - auf 600 m fehlten damit rund 2 m Fall.
		// Jetzt wird dieselbe Bahn gerechnet: flache Loesung fuer den Zielpunkt (also mit Erhoehung), und im
		// Schritt zieht die Schwerkraft. Unterhalb von `ProjectileThresholdDistance` bleibt es der
		// Sofortstrahl - auf kurze Entfernung ist der Fall bedeutungslos und die Bahn waere nur Rechenzeit.
		FVector Elevated;
		Projectile.Velocity = MilSim::Shell::VelocityForSpeed(Muzzle, Muzzle + Direction * Distance,
			Weapon.MuzzleVelocity, false, Elevated)
			? Elevated						// Erhoehung, die den Zielpunkt trifft
			: Direction * Weapon.MuzzleVelocity;	// ausserhalb der ballistischen Reichweite: gerade wie bisher
		Projectile.bBallistic = true;
		Projectile.MaxDistance = Weapon.MaxRange;
		Projectile.Damage = Damage;
		Projectile.Penetration = Penetration;
		Projectile.Shooter = Store.GetIdentities().IsValidIndex(ShooterIndex) ? Store.GetIdentities()[ShooterIndex].Id : FMilUnitId();
		Projectile.ShooterVehicle = ShooterVehicle;
		Projectile.Faction = Faction;
		Projectile.WeaponClass = Weapon.WeaponClass;
		if (OnFxShots.IsBound())
		{
			FFxShot& Shot = FxShots.AddDefaulted_GetRef();
			Shot.From = Muzzle;
			Shot.To = Muzzle + Direction * Distance;
			Shot.Velocity = Projectile.Velocity;
			Shot.WeaponClass = Weapon.WeaponClass;
			Shot.bImpact = false;	// der Einschlag kommt, wenn das Geschoss ankommt
			Shot.Shooter = ShooterVehicle.IsValid() ? FMilUnitId() : Projectile.Shooter;
		}
		return;
	}
	FVector End;
	float BlockedAt;
	const bool bHit = TraceAndHit(Muzzle, Direction, Weapon.MaxRange, ShooterIndex, Faction, Damage, Grid, End, BlockedAt, Penetration, ShooterVehicle, Weapon.WeaponClass);
	AddTrace(Muzzle, End, bHit);
	if (OnFxShots.IsBound())
	{
		FFxShot& Shot = FxShots.AddDefaulted_GetRef();
		Shot.From = Muzzle;
		Shot.To = End;
		Shot.Velocity = Direction * FMath::Max(Weapon.MuzzleVelocity, 30000.f);
		Shot.WeaponClass = Weapon.WeaponClass;
		Shot.Hit = LastFxHit;
		Shot.Shooter = !ShooterVehicle.IsValid() && Store.GetIdentities().IsValidIndex(ShooterIndex) ? Store.GetIdentities()[ShooterIndex].Id : FMilUnitId();
	}
}

bool UMilCombatSubsystem::LaunchGuided(const FVector& Muzzle, const FMilWeaponStats& Weapon, float Damage, float Penetration, int32 ShooterIndex,
	FMilVehicleId ShooterVehicle, FMilVehicleId Target, const FGameplayTag& Faction)
{
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	const int32 TV = VStore.IndexOf(Target);
	if (TV == INDEX_NONE)
	{
		return false;
	}
	FGuidedMissile& Missile = Missiles.AddDefaulted_GetRef();
	Missile.Location = Muzzle;
	// Vorhalt (KA-M8/C2): Der Flugkoerper fliegt mit GuidedSpeed und lenkt nach - er zielt auf den Punkt,
	// an dem das Fahrzeug beim Eintreffen steht, nicht auf den, an dem es jetzt ist.
	Missile.Aim = GetVehicleLeadPoint(TV, Muzzle, Weapon.GuidedSpeed);
	Missile.TargetVehicle = Target;
	Missile.Shooter = UnitSubsystem->GetStore().GetIdentities().IsValidIndex(ShooterIndex) ? UnitSubsystem->GetStore().GetIdentities()[ShooterIndex].Id : FMilUnitId();
	Missile.ShooterVehicle = ShooterVehicle;
	Missile.Faction = Faction;
	Missile.WeaponClass = Weapon.WeaponClass;
	Missile.Speed = Weapon.GuidedSpeed;
	Missile.Damage = Damage;
	Missile.Penetration = Penetration;
	Missile.Remaining = Weapon.MaxRange * 1.1f;
	Missile.bFireAndForget = Weapon.bFireAndForget;
	Missile.Seed = static_cast<int32>(Target.Value * 2654435761u) ^ Missiles.Num();
	if (ShooterIndex != INDEX_NONE)
	{
		PerceptionSubsystem->NotifyShot(ShooterIndex);
	}
	OnShellLaunched.Broadcast(Muzzle, Missile.Aim);
	UE_LOG(LogMilSim, Log, TEXT("Lenkflugkoerper auf Fahrzeug %s (%.0f m)"), *Target.ToString(), FVector::Dist(Muzzle, Missile.Aim) / 100.f);
	return true;
}

void UMilCombatSubsystem::StepGuided(float StepSeconds)
{
	if (Missiles.IsEmpty())
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	for (int32 m = Missiles.Num() - 1; m >= 0; --m)
	{
		FGuidedMissile& Missile = Missiles[m];
		const int32 TV = VStore.IndexOf(Missile.TargetVehicle);
		if (Missile.bGuided)
		{
			// Lenkung: Ziel vorhanden; Drahtlenkung zusaetzlich Schuetze handlungsfaehig, nicht niedergehalten, Sicht frei (Nebel sperrt)
			bool bKeep = TV != INDEX_NONE && !VStore.GetStates()[TV].bDestroyed;
			if (bKeep && !Missile.bFireAndForget)
			{
				const int32 S = Store.IndexOf(Missile.Shooter);
				bKeep = S != INDEX_NONE && Store.CanAct(Missile.Shooter) && Store.GetMorale()[S].Suppression < 0.7f;
				if (bKeep)
				{
					const int32 SV = VStore.IndexOf(Missile.ShooterVehicle);
					const FVector Eye = SV != INDEX_NONE ? GetVehicleAimPoint(SV) + FVector(0.f, 0.f, 50.f)
						: Bases.IsValidIndex(S) ? Bases[S] + FVector(0.f, 0.f, Heights[S] * 0.9f) : Store.GetTransforms()[S].Location;
					bKeep = HasLineOfSight(Eye, GetVehicleAimPoint(TV));
				}
			}
			if (bKeep)
			{
				Missile.Aim = GetVehicleLeadPoint(TV, Missile.Location, Missile.Speed);
			}
			else
			{
				// Lenkung verloren: fliegt am Ziel vorbei (seitlich 15-30 m), schlaegt am Ende auf
				Missile.bGuided = false;
				++GuidanceLost;
				FRandomStream Random(Missile.Seed);
				const FVector Dir = (Missile.Aim - Missile.Location).GetSafeNormal2D();
				const FVector Side(-Dir.Y, Dir.X, 0.f);
				Missile.Aim += Side * (Random.FRandRange(1500.f, 3000.f) * (Random.FRand() < 0.5f ? -1.f : 1.f)) + Dir * Random.FRandRange(0.f, 3000.f);
				Missile.Aim.Z = Missile.Location.Z - 150.f;
				UE_LOG(LogMilSim, Log, TEXT("Lenkflugkoerper: Lenkung verloren (Ziel %s)"), *Missile.TargetVehicle.ToString());
			}
		}
		// Schiffsabwehr (B-M5): Das angeflogene Schiff schiesst mit der Nahbereichsabwehr und wirft Taeuschkoerper.
		// Beides einmal je Flugkoerper - zuerst der Abschuss, dann die Ablenkung.
		if (Missile.bGuided && TV != INDEX_NONE && !Missile.bDecoyChecked
			&& VStore.GetDefinitions()[TV]->Category == EMilVehicleCategory::Water)
		{
			Missile.bDecoyChecked = true;
			const FMilShipDefenseParams& Defense = VStore.GetDefinitions()[TV]->Ship;
			FMilVehicleRuntime& TargetRuntime = VehicleSubsystem->GetStoreMutable().GetRuntimesMutable()[TV];
			FRandomStream Random(Missile.Seed ^ 0x2f71a11d);
			if (Defense.CloseInChance > 0.f && Random.FRand() < Defense.CloseInChance)
			{
				++InterceptedMissiles;
				UE_LOG(LogMilSim, Log, TEXT("Nahbereichsabwehr: %s schiesst den Flugkoerper ab"), *Missile.TargetVehicle.ToString());
				Missiles.RemoveAtSwap(m);	// Schleife laeuft rueckwaerts: kein Indexausgleich noetig
				continue;
			}
			if (Defense.DecoyChance > 0.f && TargetRuntime.Countermeasures > 0 && Random.FRand() < Defense.DecoyChance)
			{
				--TargetRuntime.Countermeasures;
				Missile.bGuided = false;
				++DecoyedMissiles;
				const FVector Away = (Missile.Aim - Missile.Location).GetSafeNormal();
				Missile.Aim = Missile.Location + Away * 3000.f;
				UE_LOG(LogMilSim, Log, TEXT("Taeuschkoerper zur See: Flugkoerper verliert %s"), *Missile.TargetVehicle.ToString());
			}
		}
		// Taeuschkoerper (C-M1): das angeflogene Luftfahrzeug wirft Flares/Chaff, der Flugkoerper kann das Ziel verlieren
		if (Missile.bGuided && TV != INDEX_NONE && VStore.GetMotions()[TV].bAirborne && !Missile.bDecoyChecked)
		{
			Missile.bDecoyChecked = true;
			FMilVehicleRuntime& TargetRuntime = VehicleSubsystem->GetStoreMutable().GetRuntimesMutable()[TV];
			FRandomStream Random(Missile.Seed ^ 0x5bf03635);
			if (MilSim::Air::DefeatsMissile(TargetRuntime.Countermeasures, VStore.GetDefinitions()[TV]->Flight.CountermeasureChance, Random))
			{
				Missile.bGuided = false;
				++DecoyedMissiles;
				const FVector Away = (Missile.Aim - Missile.Location).GetSafeNormal();
				Missile.Aim = Missile.Location + Away * 2000.f + FVector(0.f, 0.f, 1500.f);
				UE_LOG(LogMilSim, Log, TEXT("Taeuschkoerper: Flugkoerper verliert %s"), *Missile.TargetVehicle.ToString());
			}
		}
		const FVector ToAim = Missile.Aim - Missile.Location;
		const float Distance = static_cast<float>(ToAim.Size());
		const float Step = Missile.Speed * StepSeconds;
		Missile.Remaining -= Step;
		if (Distance > Step && Missile.Remaining > 0.f)
		{
			Missile.Location += ToAim / Distance * Step;
			continue;
		}
		// Einschlag
		const FVector Impact = Missile.Aim;
		if (Missile.bGuided && TV != INDEX_NONE)
		{
			ApplyVehicleHit(TV, Missile.Damage, Missile.Penetration, Missile.Faction, Missile.WeaponClass, ToAim.GetSafeNormal());
		}
		FMilGrenadeParams Blast;
		Blast.Damage = 60.f;
		Blast.LethalRadius = 150.f;
		Blast.FragRadius = 500.f;
		ApplyBlast(Impact, Blast, Missile.Faction, FGameplayTag(), TV);
		OnExplosion.Broadcast(Impact, 500.f);
		AddTrace(Missile.Location, Impact, Missile.bGuided);
		Missiles.RemoveAt(m);
	}
}

void UMilCombatSubsystem::UpdateStations(float StepSeconds, const FMilSpatialGrid& Grid)
{
	FMilVehicleStore& VStore = VehicleSubsystem->GetStoreMutable();
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (int32 v = 0; v < VStore.Num(); ++v)
	{
		const UMilVehicleDefinition* Definition = VStore.GetDefinitions()[v];
		FMilVehicleRuntime& Runtime = VStore.GetRuntimesMutable()[v];
		const FMilVehicleState& State = VStore.GetStates()[v];
		const FMilVehicleTransform& Transform = VStore.GetTransforms()[v];
		const FMilVehicleIdentity& Identity = VStore.GetIdentities()[v];
		if (!MilSim::VehicleDamage::AreWeaponsOperational(*Definition, Runtime, State))
		{
			continue;
		}
		// Gezogen bzw. noch nicht aufgebaut (A-M6): keine Waffenwirkung
		const UMilVehicleSystemsSubsystem* Systems = GetWorld()->GetSubsystem<UMilVehicleSystemsSubsystem>();
		if (Systems && !Systems->IsOperational(Identity.Id))
		{
			// Marschlage: Steilfeuerwaffen schwenken zurueck (Turm nach vorn, Rohr ab)
			for (int32 s = 0; s < Runtime.Stations.Num() && s < Definition->WeaponStations.Num(); ++s)
			{
				const UMilWeaponDefinition* Weapon = Definition->WeaponStations[s].Weapon;
				if (Weapon && Weapon->Secondary.bIndirect)
				{
					AimStation(Runtime.Stations[s], 0.f, 0.f, StepSeconds);
				}
			}
			continue;
		}
		// NV-M2: Reichweite des zuweisenden Radars (0 = keine Zuweisung)
		const float RadarCoverRange = Systems ? Systems->GetAirCoverageRange(Identity.Faction, Transform.Location) : 0.f;
		const bool bRadarCovered = RadarCoverRange > 0.f;
		for (int32 s = 0; s < Runtime.Stations.Num() && s < Definition->WeaponStations.Num(); ++s)
		{
			FMilWeaponStationState& Station = Runtime.Stations[s];
			const FMilWeaponStationDef& StationDef = Definition->WeaponStations[s];
			// Bediener: Sitz dieser Station, handlungsfaehig
			int32 GunnerIndex = INDEX_NONE;
			const int32 SeatStation = StationDef.GunnerFromStation >= 0 ? StationDef.GunnerFromStation : s; // Koax-MG (Z-M4)
			for (int32 Seat = 0; Seat < Definition->Seats.Num() && Seat < Runtime.Seats.Num(); ++Seat)
			{
				if (Definition->Seats[Seat].WeaponStation == SeatStation && Store.CanAct(Runtime.Seats[Seat]))
				{
					GunnerIndex = Store.IndexOf(Runtime.Seats[Seat]);
					break;
				}
			}
			if (GunnerIndex == INDEX_NONE || !Station.Weapon.bHasWeapon || (StationDef.bNeedsRadar && !bRadarCovered))
			{
				Station.TargetUnit = FMilUnitId();
				Station.TargetVehicle = FMilVehicleId();
				continue;
			}
			float CycleSeconds = StepSeconds;
			if (StationDef.bNeedsLoader)
			{
				// Ladeschuetze (Z-M4): ohne handlungsfaehigen Ladeschuetzen laeuft das Nachladen langsamer
				bool bLoader = false;
				for (int32 Seat = 0; Seat < Definition->Seats.Num() && Seat < Runtime.Seats.Num() && !bLoader; ++Seat)
				{
					bLoader = Definition->Seats[Seat].Role == MilSimTags::SeatRole_Loader && Store.CanAct(Runtime.Seats[Seat]);
				}
				CycleSeconds *= bLoader ? 1.f : StationDef.NoLoaderCycleFactor;
			}
			MilSim::Weapons::Tick(Station.Weapon, Station.Stats, CycleSeconds);
			const FVector Muzzle = Transform.Location + FVector(0.f, 0.f, StationDef.MountHeight);
			const FGameplayTag& Faction = Identity.Faction;
			if (StationDef.Weapon && StationDef.Weapon->Secondary.bIndirect)
			{
				// Geschuetz (E-M8): nur Feuerauftraege, keine eigene Zielsuche
				FMilFireMission& Mission = Station.Mission;
				int32 Ammo = INDEX_NONE;
				for (int32 a = 0; a < Station.Rounds.Num() && Ammo == INDEX_NONE; ++a)
				{
					Ammo = Station.Rounds[a] > 0 ? a : INDEX_NONE;
				}
				if (!Mission.IsActive() || Ammo == INDEX_NONE)
				{
					AimStation(Station, 0.f, 0.f, StepSeconds);
					continue;
				}
				// Ausrichten (Spieltest 2026-11-13): Turm bzw. Geschuetz zum Ziel, Rohr auf die Erhoehung der Flugbahn;
				// geschossen wird erst, wenn beides steht
				{
					const float WantYaw = FRotator::NormalizeAxis((Mission.Target - Muzzle).GetSafeNormal2D().Rotation().Yaw - Transform.Yaw);
					FVector Velocity;
					const float MaxSpeed = StationDef.Weapon->Stats.MuzzleVelocity;
					const float Speed = StationDef.Weapon->Secondary.bHighArc ? MaxSpeed : MilSim::Shell::ChargeSpeed(Muzzle, Mission.Target, MaxSpeed);	// K7-2
					const float WantPitch = MilSim::Shell::VelocityForSpeed(Muzzle, Mission.Target, Speed,
						StationDef.Weapon->Secondary.bHighArc, Velocity)
						? FMath::RadiansToDegrees(FMath::Atan2(Velocity.Z, Velocity.Size2D())) : 45.f;
					if (!AimStation(Station, WantYaw, WantPitch, StepSeconds))
					{
						continue;
					}
				}
				// Batteriesalve (KA-M8): Wartezeit vor dem ersten Schuss dieses Rohrs
				if (Mission.IsWaiting())
				{
					Mission.DelayLeft = FMath::Max(0.f, Mission.DelayLeft - StepSeconds);
					continue;
				}
				if (MilSim::Weapons::TryFire(Station.Weapon, Station.Stats) != EMilFireResult::Fired)
				{
					continue;
				}
				const FMilSecondaryWeaponParams& P = StationDef.Weapon->Secondary;
				const float Dispersion = MissionDispersion(Mission, P, Faction) * Store.GetExperience()[GunnerIndex].Factors.Dispersion
					* Store.GetTraining()[GunnerIndex].Craft.Dispersion;	// Kapitel AU
				if (!LaunchShell(Muzzle, Mission.Target, *StationDef.Weapon, Dispersion, Station.RandomSeed, Store.GetIdentities()[GunnerIndex].Id, Faction, Identity.Id, Mission.bSmoke))
				{
					Mission.RoundsLeft = 0;
					continue;
				}
				--Station.Rounds[Ammo];
				++Station.ShotsFired;
				--Mission.RoundsLeft;
				Mission.AdjustFactor = FMath::Max(P.MinAdjust, Mission.AdjustFactor * P.AdjustPerRound);
				Stats.FindOrAdd(Faction).IndirectShots++;
				PerceptionSubsystem->NotifyShot(GunnerIndex);
				UE_LOG(LogMilSim, Log, TEXT("%s: Geschuetzfeuer auf %s (noch %d im Auftrag)"), *Identity.Id.ToString(), *Mission.Target.ToCompactString(), Mission.RoundsLeft);
				continue;
			}
			// NA-M1: Waermebild der Station bzw. Geraet der Definition
			float StationCondition[3];
			PerceptionSubsystem->ComputeConditions(StationCondition);
			const float OwnSightRange = Definition->Perception.SightRange * StationCondition[FMath::Clamp(static_cast<int32>(
				Definition->bThermalSight ? EMilNightDevice::Thermal : Definition->Perception.NightDevice), 0, 2)];
			// NV-M2: Startgeraet mit Zuweisung sieht so weit wie das Radar
			const float SightRange = StationDef.bNeedsRadar ? FMath::Max(OwnSightRange, RadarCoverRange) : OwnSightRange;

			// Ziel pruefen bzw. suchen (2 Hz): Soldaten zuerst, dann Fahrzeuge (Durchschlag der besten Munition)
			auto TargetPoint = [&](FVector& OutPoint) -> bool
			{
				if (const int32 T = Store.IndexOf(Station.TargetUnit); T != INDEX_NONE && Store.CanAct(Station.TargetUnit) && !CrewSubsystem->IsHiddenInVehicle(T))
				{
					OutPoint = Bases[T] + FVector(0.f, 0.f, Heights[T] * 0.5f);
					return true;
				}
				if (const int32 TV = VStore.IndexOf(Station.TargetVehicle); TV != INDEX_NONE && !VStore.GetStates()[TV].bDestroyed)
				{
					OutPoint = GetVehicleLeadPoint(TV, Muzzle, Station.Stats.MuzzleVelocity);
					return true;
				}
				return false;
			};
			FVector Aim;
			bool bHasTarget = TargetPoint(Aim) && FVector::Dist(Muzzle, Aim) <= Station.Stats.MaxRange;
			Station.SearchCooldown -= StepSeconds;
			if (Station.SearchCooldown <= 0.f && LineOfSightBudget > 0)
			{
				// Mit gueltigem Ziel erst nach 2 s erneut suchen (P5-M9), sonst im normalen Takt
				Station.SearchCooldown += bHasTarget ? 2.f : 1.f;
				Station.TargetUnit = FMilUnitId();
				Station.TargetVehicle = FMilVehicleId();
				// Befohlenes Fahrzeugziel des Richtschuetzen (Angriffsbefehl auf ein gegnerisches Fahrzeug): Vorrang
				// vor der eigenen Zielsuche, solange die Station es erreicht und durchschlaegt.
				if (const FMilVehicleId Ordered = Store.GetCombat()[GunnerIndex].OrderedTargetVehicle; Ordered.IsValid())
				{
					const int32 OrderedIndex = VStore.IndexOf(Ordered);
					float BestPenetration = Station.Stats.Penetration;
					for (const FMilAmmoLoad& Load : StationDef.Ammo)
					{
						BestPenetration = FMath::Max(BestPenetration, Load.Ammo ? Load.Ammo->Penetration : 0.f);
					}
					if (OrderedIndex != INDEX_NONE && !VStore.GetStates()[OrderedIndex].bDestroyed
						&& VStore.GetIdentities()[OrderedIndex].Faction != Faction
						&& BestPenetration >= VStore.GetDefinitions()[OrderedIndex]->Armor.Minimum()
						&& FVector::Dist(Muzzle, VStore.GetTransforms()[OrderedIndex].Location) <= Station.Stats.MaxRange
						&& CanEngageAirTarget(OrderedIndex, StationDef.Weapon ? StationDef.Weapon->Stats.AirReach : EMilAirReach::None,
							static_cast<float>(FVector::Dist(Muzzle, VStore.GetTransforms()[OrderedIndex].Location)), SightRange))
					{
						Station.TargetVehicle = Ordered;
					}
				}
				auto SearchVehicles = [&](bool bAirTargets)
				{
					float BestPenetration = Station.Stats.Penetration;
					for (const FMilAmmoLoad& Load : StationDef.Ammo)
					{
						BestPenetration = FMath::Max(BestPenetration, Load.Ammo ? Load.Ammo->Penetration : 0.f);
					}
					float BestDistance = Station.Stats.EffectiveRange;
					VehicleGrid.QueryRadius(Muzzle, Station.Stats.EffectiveRange, VehicleQueryScratch);
					for (const int32 tv : VehicleQueryScratch)
					{
						if (VStore.GetIdentities()[tv].Faction == Faction || VStore.GetStates()[tv].bDestroyed
							|| BestPenetration < VStore.GetDefinitions()[tv]->Armor.Minimum()
							|| (bAirTargets && !VStore.GetMotions()[tv].bAirborne))
						{
							continue;
						}
						const float Distance = FVector::Dist(Muzzle, VStore.GetTransforms()[tv].Location);
						// Hoehenstufe (C-M1) und Erfassbarkeit nach Zielgroesse (A-M12)
						if (!CanEngageAirTarget(tv, StationDef.Weapon ? StationDef.Weapon->Stats.AirReach : EMilAirReach::None, Distance, SightRange))
						{
							continue;
						}
						if (Distance < BestDistance && Distance >= Station.Stats.MinRange && LineOfSightBudget > 0)
						{
							--LineOfSightBudget;
							if (HasLineOfSight(Muzzle, GetVehicleAimPoint(tv)))
							{
								BestDistance = Distance;
								Station.TargetVehicle = VStore.GetIdentities()[tv].Id;
							}
						}
					}
				};
				if (!Station.TargetVehicle.IsValid() && (StationDef.bAirOnly || StationDef.bPreferAir))
				{
					SearchVehicles(true); // Flugabwehr (A-M7): Luftziele zuerst
				}
				if (!Station.TargetVehicle.IsValid() && !StationDef.bAirOnly && (StationDef.bPreferVehicles || StationDef.bVehiclesOnly))
				{
					SearchVehicles(false); // Kanone (Z-M4): Fahrzeuge zuerst; Lenkflugkoerper (A-M4): nur Fahrzeuge
				}
				QueryScratch.Reset();
				if (StationDef.bVehiclesOnly || StationDef.bAirOnly)
				{
					// keine Soldaten
				}
				else if (!Station.TargetVehicle.IsValid() && CurrentGridGroups.IsValidIndex(GunnerIndex))
				{
					Grid.QueryRadiusInGroups(Muzzle, Station.Stats.EffectiveRange, CurrentGridGroups[GunnerIndex], QueryScratch);
				}
				else if (!Station.TargetVehicle.IsValid())
				{
					Grid.QueryRadius(Muzzle, Station.Stats.EffectiveRange, QueryScratch);
				}
				TArray<TPair<float, int32>> Candidates;
				for (const int32 j : QueryScratch)
				{
					if (!Store.GetIdentities().IsValidIndex(j) || Store.GetIdentities()[j].Faction == Faction || !MilSim::Health::CanAct(Store.GetHealth()[j])
						|| CrewSubsystem->IsHiddenInVehicle(j))
					{
						continue;
					}
					// Guenstige Pruefung zuerst (L-M4): Wirkweite und Rang unter den naechsten Kandidaten vor der Erkennungsweite
					const float DistanceSquared = static_cast<float>(FVector::DistSquared(Muzzle, Bases[j]));
					if (DistanceSquared > FMath::Square(Station.Stats.EffectiveRange)
						|| (Candidates.Num() >= MaxCandidatesPerSearch && DistanceSquared > FMath::Square(Candidates.Last().Key)))
					{
						continue;
					}
					const float Distance = FMath::Sqrt(DistanceSquared);
					const float Visibility = PostureVisibilityOf(j) * EngineeringSubsystem->ConcealmentFactor(j);
					const bool bMoving = Store.GetMovements()[j].Velocity.SizeSquared2D() > FMath::Square(30.f);
					if (Distance <= MilSim::Perception::DetectionRange(SightRange, Visibility, bMoving, PerceptionSubsystem->HasFiredRecently(j), Store.GetStats()[j].Perception))
					{
						// Nur die naechsten MaxCandidatesPerSearch behalten (sortiert einfuegen, statt alle zu sortieren)
						const TPair<float, int32> Entry(Distance, j);
						int32 Insert = Candidates.Num();
						while (Insert > 0 && (Candidates[Insert - 1].Key > Entry.Key || (Candidates[Insert - 1].Key == Entry.Key && Candidates[Insert - 1].Value > Entry.Value)))
						{
							--Insert;
						}
						if (Insert < MaxCandidatesPerSearch)
						{
							Candidates.Insert(Entry, Insert);
							if (Candidates.Num() > MaxCandidatesPerSearch)
							{
								Candidates.Pop(EAllowShrinking::No);
							}
						}
					}
				}
				for (int32 k = 0; k < Candidates.Num() && k < MaxCandidatesPerSearch && LineOfSightBudget > 0; ++k)
				{
					const int32 j = Candidates[k].Value;
					--LineOfSightBudget;
					if (HasLineOfSight(Muzzle, Bases[j] + FVector(0.f, 0.f, Heights[j] * 0.6f)))
					{
						Station.TargetUnit = Store.GetIdentities()[j].Id;
						PerceptionSubsystem->ReportSeen(Faction, Station.TargetUnit, Bases[j]);
						break;
					}
				}
				if (!Station.TargetUnit.IsValid() && !Station.TargetVehicle.IsValid() && !StationDef.bPreferVehicles && !StationDef.bAirOnly)
				{
					SearchVehicles(false);
				}
				bHasTarget = TargetPoint(Aim);
				if (bHasTarget)
				{
					Station.SearchCooldown = FMath::Max(Station.SearchCooldown, 2.f - SearchInterval); // neues Ziel: 2 s halten
				}
			}
			if (!bHasTarget)
			{
				continue;
			}
			// Schwenken (relativ zur Fahrzeugfront, im Richtbereich)
			const float DesiredWorldYaw = (Aim - Muzzle).GetSafeNormal2D().Rotation().Yaw;
			const float DesiredRelative = FMath::Clamp(FMath::FindDeltaAngleDegrees(Transform.Yaw, DesiredWorldYaw), StationDef.MinYaw, StationDef.MaxYaw);
			const float Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(Station.Yaw, DesiredRelative), -StationDef.TraverseDegreesPerSecond * StepSeconds,
				StationDef.TraverseDegreesPerSecond * StepSeconds);
			Station.Yaw = FRotator::NormalizeAxis(Station.Yaw + Turn);
			const float AimError = FMath::Abs(FMath::FindDeltaAngleDegrees(Transform.Yaw + Station.Yaw, DesiredWorldYaw));
			// Feuer frei des Bedieners; ausgerichtet; Munition der gewaehlten Sorte (Fahrzeug: hoechster Durchschlag, sonst erste Sorte)
			// Feuer halten: nur auf ein befohlenes Fahrzeugziel wird trotzdem geschossen (wie beim Soldaten)
			const bool bOrderedStationTarget = Store.GetCombat()[GunnerIndex].OrderedTargetVehicle.IsValid()
				&& Store.GetCombat()[GunnerIndex].OrderedTargetVehicle == Station.TargetVehicle;
			if ((Store.GetCombat()[GunnerIndex].ROE != MilSimTags::ROE_FireAtWill && !bOrderedStationTarget) || AimError > 3.f)
			{
				continue;
			}
			int32 Ammo = INDEX_NONE;
			for (int32 a = 0; a < Station.Rounds.Num(); ++a)
			{
				if (Station.Rounds[a] <= 0)
				{
					continue;
				}
				const float Pen = StationDef.Ammo.IsValidIndex(a) && StationDef.Ammo[a].Ammo ? StationDef.Ammo[a].Ammo->Penetration : Station.Stats.Penetration;
				const float BestPen = Ammo != INDEX_NONE && StationDef.Ammo[Ammo].Ammo ? StationDef.Ammo[Ammo].Ammo->Penetration : -1.f;
				if (Ammo == INDEX_NONE || (Station.TargetVehicle.IsValid() && Pen > BestPen))
				{
					Ammo = a;
				}
			}
			if (Ammo == INDEX_NONE)
			{
				continue;
			}
			Station.SelectedAmmo = Ammo;
			if (MilSim::Weapons::TryFire(Station.Weapon, Station.Stats) != EMilFireResult::Fired)
			{
				continue;
			}
			--Station.Rounds[Ammo];
			++Station.ShotsFired;
			FFactionStats& FactionStats = Stats.FindOrAdd(Faction);
			FactionStats.ShotsFired++;
			FactionStats.StationShots++;
			PerceptionSubsystem->NotifyShot(GunnerIndex);
			const UMilAmmoDefinition* AmmoDef = StationDef.Ammo.IsValidIndex(Ammo) ? StationDef.Ammo[Ammo].Ammo.Get() : nullptr;
			const float Damage = AmmoDef ? AmmoDef->Damage : Station.Stats.Damage;
			const float Penetration = AmmoDef ? AmmoDef->Penetration : Station.Stats.Penetration;
			const float Dispersion = Station.Stats.DispersionDegrees * (FMath::Abs(VStore.GetMotions()[v].Speed) > 50.f ? MovingDispersionFactor : 1.f)
				* MilSim::Morale::DispersionMultiplier(Store.GetMorale()[GunnerIndex], Store.GetStats()[GunnerIndex].Morale)
				* AirTargetDispersion(Station.TargetVehicle, Station.Stats.bSmallTargetCapable);	// A-M12: kleines Luftziel
			if (Station.Stats.bGuided)
			{
				LaunchGuided(Muzzle, Station.Stats, Damage, Penetration, GunnerIndex, Identity.Id, Station.TargetVehicle, Faction);
				continue;
			}
			FRandomStream Random(Station.RandomSeed);
			const FVector Direction = MilSim::Ballistics::DisperseDirection(Aim - Muzzle, Dispersion, Random);
			Station.RandomSeed = Random.GetCurrentSeed();
			FireRound(Muzzle, Direction, FVector::Dist(Muzzle, Aim), Station.Stats, Damage, Penetration, GunnerIndex, Identity.Id, Faction, Grid);
			if (AmmoDef && AmmoDef->SplashRadius > 0.f && !Station.TargetVehicle.IsValid())
			{
				// Sprenggranate (Z-M4): Splitter am Einschlag (Hindernis bzw. Zielpunkt)
				const float AimDistance = static_cast<float>(FVector::Dist(Muzzle, Aim));
				const FVector Impact = Muzzle + Direction * FMath::Min(TraceWorld(Muzzle, Direction, AimDistance + 200.f), AimDistance);
				FMilGrenadeParams Blast;
				Blast.Damage = Damage;
				Blast.LethalRadius = AmmoDef->SplashRadius * 0.3f;
				Blast.FragRadius = AmmoDef->SplashRadius;
				ApplyBlast(Impact, Blast, Faction, Station.Stats.WeaponClass, INDEX_NONE); // inkl. Bauwerke
				OnExplosion.Broadcast(Impact, AmmoDef->SplashRadius);
			}
		}
	}
}

bool UMilCombatSubsystem::TraceAndHit(const FVector& Origin, const FVector& Direction, float MaxDistance, int32 ExcludeIndex,
	const FGameplayTag& ShooterFaction, float Damage, const FMilSpatialGrid& Grid, FVector& OutEnd, float& OutBlockedAt,
	float Penetration, FMilVehicleId ExcludeVehicle, const FGameplayTag& WeaponClass)
{
	OutBlockedAt = TraceWorld(Origin, Direction, MaxDistance);
	// Nur Zellen entlang der Schussbahn (Spielraum: Koerperradius + Bewegung seit dem Rasteraufbau)
	Grid.QuerySegment(Origin, Origin + Direction * OutBlockedAt, 300.f, QueryScratch);

	// Teildeckung (KA-M3): freier Koerperanteil je Kandidat gegen diesen Schuss; nur wer in Deckung steht,
	// weicht von 1 ab. Nach dem Schuss wird das Arbeitsfeld wieder zurueckgesetzt (kein Durchlauf ueber alle).
	TArray<int32, TInlineAllocator<16>> Shielded;
	for (const int32 j : QueryScratch)
	{
		if (HasCoverShield.IsValidIndex(j) && HasCoverShield[j] && ExposureScratch.IsValidIndex(j))
		{
			ExposureScratch[j] = ExposureOf(j, Origin);
			Shielded.Add(j);
		}
	}
	MilSim::Ballistics::FUnitHit Hit = MilSim::Ballistics::FindFirstUnitHit(Origin, Direction, OutBlockedAt, QueryScratch, Bases, Radii, Heights,
		ExcludeIndex, ExposureScratch);
	for (const int32 j : Shielded)
	{
		ExposureScratch[j] = 1.f;
	}
	// Fahrzeuge (P5-M5): Quader vor dem Einheiten- bzw. Welttreffer fangen den Schuss
	float VehicleDistance = 0.f;
	const int32 VehicleHit = TraceVehicles(Origin, Direction, Hit.IsValid() ? Hit.Distance : OutBlockedAt, ExcludeVehicle, VehicleDistance);
	if (VehicleHit != INDEX_NONE)
	{
		Hit = MilSim::Ballistics::FUnitHit();
		OutBlockedAt = VehicleDistance;
	}
	OutEnd = Origin + Direction * (Hit.IsValid() ? Hit.Distance : OutBlockedAt);
	LastFxHit = VehicleHit != INDEX_NONE ? EFxHit::Vehicle : Hit.IsValid() ? EFxHit::Unit
		: OutBlockedAt < MaxDistance - 1.f ? EFxHit::World : EFxHit::None;

	// Beinahetreffer (P4-M6): Gegner nahe der Flugbahn werden unterdrueckt (Abstand Koerpermitte - Bahn); Faktor der Waffe (E-M7)
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const float WeaponSuppression = Store.GetWeaponStats().IsValidIndex(ExcludeIndex) ? Store.GetWeaponStats()[ExcludeIndex].SuppressionFactor : 1.f;
	for (const int32 j : QueryScratch)
	{
		if (j == ExcludeIndex || j == Hit.Index || !Store.GetIdentities().IsValidIndex(j) || Store.GetIdentities()[j].Faction == ShooterFaction
			|| !MilSim::Health::CanAct(Store.GetHealth()[j]))
		{
			continue;
		}
		const FVector Body = Bases[j] + FVector(0.f, 0.f, Heights[j] * 0.5f);
		const float Distance = FMath::PointDistToSegment(Body, Origin, OutEnd);
		FMilUnitMorale& Morale = Store.GetMoraleMutable()[j];
		const float Before = Morale.Suppression;
		MilSim::Morale::ApplyNearMiss(Morale, Store.GetStats()[j].Morale, Distance);
		Morale.Suppression = FMath::Min(1.f, Before + (Morale.Suppression - Before) * Store.GetExperience()[j].Factors.Suppression * WeaponSuppression); // Erfahrung (N-M2)
	}
	if (VehicleHit != INDEX_NONE)
	{
		if (VehicleSubsystem->GetStore().GetIdentities()[VehicleHit].Faction != ShooterFaction)
		{
			ApplyVehicleHit(VehicleHit, Damage, Penetration, ShooterFaction, WeaponClass, Direction);
		}
		return true;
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
		// Erfahrung fuer Wirkung (N-M3)
		const UMilExperienceDefinition* Experience = UnitSubsystem->GetExperienceDefinition();
		if (Experience && Store.GetIdentities().IsValidIndex(ExcludeIndex))
		{
			UnitSubsystem->AddExperience(Store.GetIdentities()[ExcludeIndex].Id, Experience->Gain.PerHit);
		}
		AddCraftForShot(ExcludeIndex, true);	// Kapitel AU
	}
	// Trefferzone/Schutz (E-M2), Stellung (ENG-M1); Deckungssektor der Stellung (S-M6): Feuer von hinten trifft ungedeckt
	const float StructureFactor = EngineeringSubsystem->DamageFactor(Hit.Index, MilSim::Structure::ThreatFor(WeaponClass, false),
		nullptr, &Origin);
	UnitSubsystem->ApplyDamage(Victim, ProtectDamage(Hit.Index, Damage, Penetration, false) * StructureFactor);
	return true;
}

void UMilCombatSubsystem::StepProjectiles(float StepSeconds, const FMilSpatialGrid& Grid)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	for (int32 p = Projectiles.Num() - 1; p >= 0; --p)
	{
		// Rueckwaerts iterieren und am Ende entfernen -> Reihenfolge der verbleibenden bleibt erhalten
		FMilProjectile& Projectile = Projectiles[p];
		// Fallkurve (KA-M8/C4): Schwerkraft auf die Geschwindigkeit, bevor das Wegstueck dieses Schritts
		// gerechnet wird. Innerhalb eines Schritts bleibt das Stueck eine Gerade (bei 900 m/s und 20 Hz sind
		// das 45 m; der Fall darin betraegt 1,2 mm) - die Bahn entsteht aus der Folge der Stuecke.
		if (Projectile.bBallistic)
		{
			Projectile.Velocity.Z -= MilSim::Shell::Gravity * StepSeconds;
		}
		const float Speed = Projectile.Velocity.Size();
		const float SegmentLength = FMath::Min(Speed * StepSeconds, Projectile.MaxDistance - Projectile.TraveledDistance);
		const FVector Direction = Projectile.Velocity / FMath::Max(Speed, 1.f);

		FVector End;
		float BlockedAt;
		const bool bHit = TraceAndHit(Projectile.Location, Direction, SegmentLength, Store.IndexOf(Projectile.Shooter),
			Projectile.Faction, Projectile.Damage, Grid, End, BlockedAt, Projectile.Penetration, Projectile.ShooterVehicle, Projectile.WeaponClass);
		const bool bBlocked = BlockedAt < SegmentLength - 1.f;
		Projectile.TraveledDistance += SegmentLength;
		Projectile.Location = End;

		if (bHit || bBlocked || Projectile.TraveledDistance >= Projectile.MaxDistance - 1.f)
		{
			AddTrace(Projectile.Origin, End, bHit);
			if (OnFxShots.IsBound() && (bHit || bBlocked))
			{
				FFxShot& Shot = FxShots.AddDefaulted_GetRef();
				Shot.From = Projectile.Origin;
				Shot.To = End;
				Shot.Velocity = Projectile.Velocity;
				Shot.WeaponClass = Projectile.WeaponClass;
				Shot.Hit = bHit ? LastFxHit : EFxHit::World;
				Shot.bMuzzle = false;
			}
			Projectiles.RemoveAt(p, EAllowShrinking::No);
		}
	}
}

bool UMilCombatSubsystem::HasLineOfSight(const FVector& From, const FVector& To, bool bSmokeBlocks) const
{
	if (bSmokeBlocks && SmokeSubsystem && SmokeSubsystem->BlocksSight(From, To))
	{
		return false; // Nebel (Z-M2): vor dem Welt-Strahl
	}
	// Gelaende (W-M3): gegen das Hoehenfeld rechnen - auf grossen Karten steht das Gelaendenetz nur um die Einheiten,
	// die Sichtlinie muss aber ueberall stimmen
	if (WorldSubsystem && WorldSubsystem->HasRelief() && !WorldSubsystem->GetDescription()->IsTerrainClear(From, To))
	{
		return false;
	}
	++NumLineOfSightTraces;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilLineOfSight), false);
	return TraceThroughOpenings(From, To, Params) >= (To - From).Size() - 1.f;
}

float UMilCombatSubsystem::TraceThroughOpenings(const FVector& From, const FVector& To, FCollisionQueryParams& Params) const
{
	// S-M2: Oeffnungen sind Luecken. Trifft der Strahl ein Gebaeude an einem Fenster oder einer Tuer, laeuft er
	// dahinter weiter (Eintritt und Austritt, also bis zu vier Treffer je Gebaeude). Trifft er die Wand, sperrt sie
	// wie bisher. Liefert die freie Strecke; >= Gesamtlaenge heisst "frei".
	const FVector Delta = To - From;
	const float Total = static_cast<float>(Delta.Size());
	if (Total < 1.f)
	{
		return Total;
	}
	const FVector Direction = Delta / Total;
	float Travelled = 0.f;
	for (int32 Step = 0; Step < 6; ++Step)
	{
		FHitResult Hit;
		const FVector Start = From + Direction * Travelled;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, To, ECC_WorldStatic, Params))
		{
			return Total;
		}
		const AMilStructureActor* Structure = Cast<AMilStructureActor>(Hit.GetActor());
		if (!Structure || !Structure->IsOpeningAt(Hit.ImpactPoint))
		{
			return Travelled + static_cast<float>(Hit.Distance);
		}
		Travelled += static_cast<float>(Hit.Distance) + 5.f;	// hinter der Oeffnung weiter
		if (Travelled >= Total)
		{
			return Total;
		}
	}
	return Total;
}

float UMilCombatSubsystem::TraceWorld(const FVector& From, const FVector& Direction, float MaxDistance) const
{
	++NumShotTraces;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MilShot), false);
	// Geschosse fliegen wie die Sichtlinie durch Fenster und Tueren (S-M2)
	return TraceThroughOpenings(From, From + Direction * MaxDistance, Params);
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
	if (CVarMilShowImpacts.GetValueOnGameThread() != 0)
	{
		// Geschosse im Flug (Handgranaten, Moerser, Geschuetz, Zusatzwaffen): leuchtender Punkt mit kurzer Spur
		for (const FMilGrenade& Grenade : Grenades)
		{
			DrawDebugSphere(GetWorld(), Grenade.Shell.Position, 80.f, 8, FColor(120, 255, 120), false, -1.f, 0, 3.f);
			DrawDebugLine(GetWorld(), Grenade.Shell.Position, Grenade.Shell.Position - Grenade.Shell.Velocity * 0.15f, FColor(120, 255, 120), false, -1.f, 0, 3.f);
		}
	}
#endif
}

// ---------------------------------------------------------------- Handgranaten (N-M4)

bool UMilCombatSubsystem::ThrowGrenade(int32 ThrowerIndex, const FVector& Target)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	if (!Store.GetIdentities().IsValidIndex(ThrowerIndex) || !MilSim::Health::CanAct(Store.GetHealth()[ThrowerIndex]) || CrewSubsystem->IsInVehicle(ThrowerIndex))
	{
		return false;
	}
	FMilUnitCombat& Combat = Store.GetCombatMutable()[ThrowerIndex];
	const FMilGrenadeParams& Params = GetDefault<UMilSimSettings>()->Grenade;
	const FVector From = Store.GetTransforms()[ThrowerIndex].Location;
	const float Distance = static_cast<float>(FVector::Dist2D(From, Target));
	if (Combat.Grenades <= 0 || Combat.GrenadeCooldown > 0.f || Distance > Params.Range)
	{
		return false;
	}
	// Feuerdisziplin: keine Eigenen (auch nicht der Werfer) im Splitterradius des Ziels
	const FGameplayTag& Faction = Store.GetIdentities()[ThrowerIndex].Faction;
	const float SafeSq = FMath::Square(Params.FragRadius);
	for (int32 j = 0; j < Store.Num(); ++j)
	{
		if (Store.GetIdentities()[j].Faction == Faction && MilSim::Health::CanAct(Store.GetHealth()[j])
			&& FVector::DistSquared2D(Store.GetTransforms()[j].Location, Target) < SafeSq)
		{
			return false;
		}
	}
	// Wurfstreuung (reproduzierbar je Einheit) nach Weite und Erfahrung
	FRandomStream Random(Combat.RandomSeed);
	const float Deviation = Distance / 100.f * Params.DeviationPerMeter * Store.GetExperience()[ThrowerIndex].Factors.Dispersion
		* Store.GetTraining()[ThrowerIndex].Craft.Dispersion;	// Kapitel AU
	const float Angle = Random.FRandRange(0.f, 2.f * UE_PI);
	const float Radius = Deviation * Random.FRand();
	Combat.RandomSeed = Random.GetCurrentSeed();
	// Wurf im Bogen (E-M3): Abwurf aus Schulterhoehe, Geschwindigkeit fuer den Abwurfwinkel zum (gestreuten) Zielpunkt
	const FVector Aim = Target + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
	const FVector Hand = From + FVector(0.f, 0.f, 150.f);
	FVector Velocity;
	if (!MilSim::Shell::VelocityForAngle(Hand, Aim, Params.ThrowAngleDegrees, Velocity))
	{
		return false;
	}
	FMilGrenade& Grenade = Grenades.AddDefaulted_GetRef();
	Grenade.Target = Aim;
	Grenade.SecondsLeft = 20.f;
	Grenade.Shell.Position = Hand;
	Grenade.Shell.Velocity = Velocity;
	Grenade.Thrower = Store.GetIdentities()[ThrowerIndex].Id;
	Grenade.Faction = Faction;
	--Combat.Grenades;
	Combat.GrenadeCooldown = Params.Cooldown;
	Stats.FindOrAdd(Faction).GrenadesThrown++;
	PerceptionSubsystem->NotifyShot(ThrowerIndex);
	UE_LOG(LogMilSim, Log, TEXT("%s wirft Handgranate (%.0f m, noch %d)"), *Grenade.Thrower.ToString(), Distance / 100.f, Combat.Grenades);
	OnGrenadeThrown.Broadcast(Grenade.Thrower);
	return true;
}

bool UMilCombatSubsystem::ThrowSmoke(int32 ThrowerIndex, const FVector& Target)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	if (!Store.GetIdentities().IsValidIndex(ThrowerIndex) || !MilSim::Health::CanAct(Store.GetHealth()[ThrowerIndex]) || CrewSubsystem->IsInVehicle(ThrowerIndex))
	{
		return false;
	}
	FMilUnitCombat& Combat = Store.GetCombatMutable()[ThrowerIndex];
	const FMilGrenadeParams& Params = GetDefault<UMilSimSettings>()->Grenade;
	const FMilSmokeParams& Smoke = GetDefault<UMilSimSettings>()->Smoke;
	if (Combat.SmokeGrenades <= 0 || Combat.GrenadeCooldown > 0.f)
	{
		return false;
	}
	const FVector From = Store.GetTransforms()[ThrowerIndex].Location;
	FVector Aim = Target;
	const FVector Offset = (Target - From) * FVector(1.f, 1.f, 0.f);
	if (Offset.Size() > Smoke.ThrowRange)
	{
		Aim = From + Offset.GetSafeNormal() * Smoke.ThrowRange;
		Aim.Z = FMath::Lerp(From.Z, Target.Z, Smoke.ThrowRange / Offset.Size());
	}
	const FVector Hand = From + FVector(0.f, 0.f, 150.f);
	FVector Velocity;
	if (!MilSim::Shell::VelocityForAngle(Hand, Aim, Params.ThrowAngleDegrees, Velocity))
	{
		return false;
	}
	FMilGrenade& Grenade = Grenades.AddDefaulted_GetRef();
	Grenade.Target = Aim;
	Grenade.SecondsLeft = 20.f;
	Grenade.Shell.Position = Hand;
	Grenade.Shell.Velocity = Velocity;
	Grenade.Thrower = Store.GetIdentities()[ThrowerIndex].Id;
	Grenade.Faction = Store.GetIdentities()[ThrowerIndex].Faction;
	Grenade.bSmoke = true;
	--Combat.SmokeGrenades;
	Combat.GrenadeCooldown = Params.Cooldown;
	UE_LOG(LogMilSim, Log, TEXT("%s wirft Nebelhandgranate (%.0f m, noch %d)"), *Grenade.Thrower.ToString(), FVector::Dist2D(From, Aim) / 100.f, Combat.SmokeGrenades);
	return true;
}

void UMilCombatSubsystem::StepGrenades(float StepSeconds, const FMilSpatialGrid& Grid)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	for (FMilUnitCombat& Combat : Store.GetCombatMutable())
	{
		Combat.GrenadeCooldown = FMath::Max(0.f, Combat.GrenadeCooldown - StepSeconds);
	}
	// Flug (E-M3): Unterschritte, Aufschlag an Boden bzw. Hindernis (WorldStatic) -> Explosion am Aufschlagpunkt
	constexpr int32 SubSteps = 4;
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(MilGrenadeFlight), false);
	for (int32 g = 0; g < Grenades.Num(); )
	{
		FMilGrenade& Grenade = Grenades[g];
		Grenade.SecondsLeft -= StepSeconds;
		bool bImpact = Grenade.SecondsLeft <= 0.f;
		for (int32 k = 0; k < SubSteps && !bImpact; ++k)
		{
			const FVector Before = Grenade.Shell.Position;
			MilSim::Shell::Step(Grenade.Shell, StepSeconds / SubSteps);
			const EMilSecondaryEffect Effect = Grenade.Weapon ? Grenade.Weapon->Secondary.Effect : EMilSecondaryEffect::None;
			if (Before.Z > Grenade.TraceCeilingZ && Grenade.Shell.Position.Z > Grenade.TraceCeilingZ && Effect != EMilSecondaryEffect::Flare)
			{
				continue; // hoch ueber Hindernissen und Fahrzeugen: kein Strahltest
			}
			if (Effect == EMilSecondaryEffect::Flare && Grenade.Shell.Velocity.Z < 0.f && Grenade.Shell.Position.Z <= Grenade.Target.Z)
			{
				Grenade.Target = Grenade.Shell.Position; // Leuchtkugel zuendet ueber dem Ziel
				bImpact = true;
				break;
			}
			if (Effect == EMilSecondaryEffect::ShapedCharge || (Effect == EMilSecondaryEffect::Fragmentation && !Grenade.Weapon->Secondary.bHighArc))
			{
				const FVector Segment = Grenade.Shell.Position - Before;
				float VehicleDistance = 0.f;
				const int32 Vehicle = TraceVehicles(Before, Segment.GetSafeNormal(), static_cast<float>(Segment.Size()), Grenade.ShooterVehicle, VehicleDistance);
				if (Vehicle != INDEX_NONE)
				{
					Grenade.Target = Before + Segment.GetSafeNormal() * VehicleDistance;
					Grenade.HitVehicle = Vehicle;
					bImpact = true;
					break;
				}
			}
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Before, Grenade.Shell.Position, ECC_WorldStatic, TraceParams))
			{
				Grenade.Target = Hit.ImpactPoint + Hit.ImpactNormal * 20.f;
				bImpact = true;
			}
			else if (Grenade.Shell.Velocity.Z < 0.f && Grenade.Shell.Position.Z < Grenade.Target.Z - 2000.f)
			{
				Grenade.Target = Grenade.Shell.Position; // kein Boden getroffen (Kartenrand): an Ort und Stelle
				bImpact = true;
			}
		}
		if (!bImpact)
		{
			++g;
			continue;
		}
		const FMilGrenade Done = Grenade;
		Grenades.RemoveAt(g);
		Explode(Done, Grid);
	}
}

void UMilCombatSubsystem::Explode(const FMilGrenade& Grenade, const FMilSpatialGrid& Grid)
{
	if (Grenade.bSmoke)
	{
		// Nebel (Z-M2): Wolke am Aufschlagpunkt, keine Splitterwirkung
		const FMilSmokeParams& Smoke = GetDefault<UMilSimSettings>()->Smoke;
		if (SmokeSubsystem)
		{
			SmokeSubsystem->AddCloud(Grenade.Target, Grenade.Weapon ? Smoke.ShellRadius : Smoke.HandGrenadeRadius);
		}
		return;
	}
	if (Grenade.Weapon)
	{
		ExplodeSecondary(Grenade, Grid); // Geschoss einer Zusatzwaffe (E-M6)
		return;
	}
	const FMilGrenadeParams& Params = GetDefault<UMilSimSettings>()->Grenade;
	// Splitter auch gegen Fahrzeuge im Wirkungsradius (Waffenkategorie Handgranate, E-M5)
	static const FGameplayTag GrenadeClass = FGameplayTag::RequestGameplayTag(TEXT("MilSim.WeaponClass.Grenade"), false);
	int32 Damaged = 0;
	const int32 Casualties = ApplyBlast(Grenade.Target, Params, Grenade.Faction, GrenadeClass, INDEX_NONE, &Damaged);
	Stats.FindOrAdd(Grenade.Faction).GrenadeCasualties += Casualties;
	OnExplosion.Broadcast(Grenade.Target, Params.FragRadius); // Effekt in der Darstellung (E-M4)
	if (Casualties > 0)
	{
		if (const UMilExperienceDefinition* Experience = UnitSubsystem->GetExperienceDefinition())
		{
			UnitSubsystem->AddExperience(Grenade.Thrower, Experience->Gain.PerHit * Casualties);
		}
	}
	UE_LOG(LogMilSim, Log, TEXT("Handgranate von %s explodiert bei %s: %d getroffen, %d Gegner ausgeschaltet"),
		*Grenade.Thrower.ToString(), *Grenade.Target.ToCompactString(), Damaged, Casualties);
}

int32 UMilCombatSubsystem::ApplyBlast(const FVector& Location, const FMilGrenadeParams& Params, const FGameplayTag& Faction, const FGameplayTag& VehicleClass,
	int32 SkipVehicle, int32* OutDamaged)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	TArray<int32> Candidates;
	if (UnitGridForBlast)	// vor dem ersten Kampfschritt (Kampf aus) gibt es noch kein Raster: dann keine Wirkung auf Soldaten
	{
		UnitGridForBlast->QueryRadius(Location, Params.FragRadius, Candidates);
	}
	TArray<TPair<FMilUnitId, float>> Damages;
	const FVector Blast = Location + FVector(0.f, 0.f, 50.f);
	for (const int32 j : Candidates)
	{
		if (!Store.GetIdentities().IsValidIndex(j) || !Bases.IsValidIndex(j) || !MilSim::Health::CanAct(Store.GetHealth()[j]) || CrewSubsystem->IsHiddenInVehicle(j))
		{
			continue;
		}
		const float Distance = static_cast<float>(FVector::Dist2D(Bases[j], Location));
		if (Distance > Params.FragRadius)
		{
			continue;
		}
		const bool bCovered = Distance > Params.LethalRadius * 0.5f && !HasLineOfSight(Blast, Bases[j] + FVector(0.f, 0.f, Heights[j] * 0.5f), false);
		const bool bProne = Store.GetPostures()[j].Current == MilSimTags::Posture_Prone;
		const float Damage = ProtectDamage(j, MilSim::CloseCombat::GrenadeDamage(Params, Distance, bCovered, bProne), Params.FragmentPenetration, true)
			* EngineeringSubsystem->DamageFactor(j, MilSim::Structure::ThreatFor(VehicleClass, true), &Location); // Stellung (ENG-M1)
		FMilUnitMorale& Morale = Store.GetMoraleMutable()[j];
		Morale.Suppression = FMath::Min(1.f, Morale.Suppression + MilSim::CloseCombat::GrenadeSuppression(Params, Distance) * Store.GetExperience()[j].Factors.Suppression);
		Morale.TimeSinceSuppressed = 0.f;
		if (Damage > 0.f)
		{
			Damages.Add({ Store.GetIdentities()[j].Id, Damage });
		}
	}
	// Bauwerke im Wirkungsradius (ENG-M3)
	EngineeringSubsystem->ApplyExplosion(Location, Params.FragRadius, Params.Damage, MilSim::Structure::ThreatFor(VehicleClass, true));
	int32 Casualties = 0;
	for (const TPair<FMilUnitId, float>& Pair : Damages)
	{
		const bool bEnemy = Store.FindIdentity(Pair.Key)->Faction != Faction;
		UnitSubsystem->ApplyDamage(Pair.Key, Pair.Value);
		if (bEnemy && !Store.CanAct(Pair.Key))
		{
			++Casualties;
		}
	}
	if (VehicleClass.IsValid())
	{
		VehicleGrid.QueryRadius(Location, Params.FragRadius + MaxVehicleHalfDiagonal, VehicleQueryScratch);
		const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
		for (const int32 v : TArray<int32>(VehicleQueryScratch))
		{
			const float Distance = static_cast<float>(FVector::Dist2D(VStore.GetTransforms()[v].Location, Location));
			const float Damage = MilSim::CloseCombat::GrenadeDamage(Params, Distance, false, false);
			if (v != SkipVehicle && Damage > 0.f && VStore.GetIdentities()[v].Faction != Faction)
			{
				ApplyVehicleHit(v, Damage, Params.FragmentPenetration, Faction, VehicleClass, (VStore.GetTransforms()[v].Location - Location).GetSafeNormal());
			}
		}
	}
	if (OutDamaged)
	{
		*OutDamaged = Damages.Num();
	}
	return Casualties;
}

// ---------------------------------------------------------------- Nahkampf (N-M5) und Aufgeben (N-M6)

bool UMilCombatSubsystem::StartCloseCombat(int32 AttackerIndex, FMilUnitId Target, float MaxDistance)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const int32 TargetIndex = Store.IndexOf(Target);
	if (!Store.GetIdentities().IsValidIndex(AttackerIndex) || TargetIndex == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[AttackerIndex])
		|| !Store.CanAct(Target) || Store.GetIdentities()[TargetIndex].Faction == Store.GetIdentities()[AttackerIndex].Faction
		|| CrewSubsystem->IsInVehicle(AttackerIndex) || CrewSubsystem->IsInVehicle(TargetIndex)
		|| FVector::Dist2D(Store.GetTransforms()[AttackerIndex].Location, Store.GetTransforms()[TargetIndex].Location) > MaxDistance)
	{
		return false;
	}
	Store.GetCombatMutable()[AttackerIndex].CloseCombatTarget = Target;
	Store.GetPathsMutable()[AttackerIndex].Reset();
	MilSim::Posture::Request(Store.GetPosturesMutable()[AttackerIndex], MilSimTags::Posture_Standing, Store.GetStats()[AttackerIndex]);
	return true;
}

void UMilCombatSubsystem::SetCloseAssault(TConstArrayView<FMilUnitId> Units, bool bEnabled)
{
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	if (CloseAssaultMask.Num() != Store.Num())
	{
		CloseAssaultMask.SetNumZeroed(Store.Num());
	}
	for (const FMilUnitId Unit : Units)
	{
		const int32 Index = Store.IndexOf(Unit);
		if (CloseAssaultMask.IsValidIndex(Index))
		{
			CloseAssaultMask[Index] = bEnabled ? 1 : 0;
		}
	}
}

void UMilCombatSubsystem::UpdateCloseAssault(const FMilSpatialGrid& Grid)
{
	// Einbruch (N-M7): Gegner auf kurze Distanz -> Nahkampf; Gegner in Deckung in Wurfweite -> Handgranate
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	if (CloseAssaultMask.Num() != Store.Num())
	{
		CloseAssaultMask.SetNumZeroed(Store.Num());
		return;
	}
	const FMilGrenadeParams& Grenade = GetDefault<UMilSimSettings>()->Grenade;
	const FMilCloseCombatParams& Close = GetDefault<UMilSimSettings>()->CloseCombat;
	for (int32 i = 0; i < Store.Num(); ++i)
	{
		if (!CloseAssaultMask[i] || !MilSim::Health::CanAct(Store.GetHealth()[i]) || Store.GetCombat()[i].CloseCombatTarget.IsValid()
			|| Store.GetMorale()[i].Suppression > 0.5f)
		{
			continue;
		}
		if (CurrentGridGroups.IsValidIndex(i))
		{
			Grid.QueryRadiusInGroups(Bases[i], Grenade.Range, CurrentGridGroups[i], QueryScratch);
		}
		else
		{
			Grid.QueryRadius(Bases[i], Grenade.Range, QueryScratch);
		}
		int32 Nearest = INDEX_NONE, Covered = INDEX_NONE;
		float NearestDist = TNumericLimits<float>::Max(), CoveredDist = TNumericLimits<float>::Max();
		for (const int32 j : QueryScratch)
		{
			if (!Store.GetIdentities().IsValidIndex(j) || Store.GetIdentities()[j].Faction == Store.GetIdentities()[i].Faction
				|| !MilSim::Health::CanAct(Store.GetHealth()[j]) || CrewSubsystem->IsHiddenInVehicle(j))
			{
				continue;
			}
			const float Distance = static_cast<float>(FVector::Dist2D(Bases[i], Bases[j]));
			if (Distance < NearestDist)
			{
				NearestDist = Distance;
				Nearest = j;
			}
			const bool bInCover = CoverSubsystem->IsInCover(Store.GetIdentities()[j].Id) || Store.GetPostures()[j].Current == MilSimTags::Posture_Prone;
			if (bInCover && Distance > Grenade.FragRadius && Distance < CoveredDist)
			{
				CoveredDist = Distance;
				Covered = j;
			}
		}
		if (Nearest != INDEX_NONE && NearestDist <= Close.TriggerDistance)
		{
			StartCloseCombat(i, Store.GetIdentities()[Nearest].Id, Close.TriggerDistance);
		}
		else if (Covered != INDEX_NONE)
		{
			ThrowGrenade(i, Bases[Covered]);
		}
	}
}

void UMilCombatSubsystem::UpdateCloseCombat(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const int32 Num = Store.Num();
	CloseCombatMask.Init(0, Num);
	const FMilCloseCombatParams& Params = GetDefault<UMilSimSettings>()->CloseCombat;
	// Angreifer je Gegner (Ueberzahl)
	TMap<FMilUnitId, int32> AttackersOf;
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitId Target = Store.GetCombat()[i].CloseCombatTarget;
		if (Target.IsValid())
		{
			AttackersOf.FindOrAdd(Target)++;
		}
	}
	if (AttackersOf.IsEmpty())
	{
		return;
	}
	for (int32 i = 0; i < Num; ++i)
	{
		FMilUnitCombat& Combat = Store.GetCombatMutable()[i];
		if (!Combat.CloseCombatTarget.IsValid())
		{
			continue;
		}
		const int32 j = Store.IndexOf(Combat.CloseCombatTarget);
		if (!MilSim::Health::CanAct(Store.GetHealth()[i]) || j == INDEX_NONE || !MilSim::Health::CanAct(Store.GetHealth()[j]))
		{
			Combat.CloseCombatTarget = FMilUnitId();
			continue;
		}
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
		const FVector TargetLocation = Store.GetTransforms()[j].Location;
		const FVector ToTarget = (TargetLocation - Transform.Location) * FVector(1.f, 1.f, 0.f);
		const float Distance = static_cast<float>(ToTarget.Size());
		if (Distance > Params.ChargeDistance * 1.5f)
		{
			Combat.CloseCombatTarget = FMilUnitId(); // Gegner entkommen
			continue;
		}
		CloseCombatMask[i] = 1;
		if (Distance > Params.ResolveDistance)
		{
			// Ansturm: direkt auf den Gegner zu (kurze Strecke, ohne Pfad)
			const float Step = FMath::Min(Distance - Params.ResolveDistance * 0.5f, Store.GetStats()[i].FastMoveSpeed * StepSeconds);
			Transform.Location += ToTarget / Distance * Step;
			Transform.Yaw = ToTarget.Rotation().Yaw;
			Store.GetMovementsMutable()[i].Velocity = ToTarget / Distance * (Step / StepSeconds);
			continue;
		}
		// Aufloesung
		const bool bFlank = MilSim::CloseCombat::IsFlank(Params, Store.GetTransforms()[j].Yaw, TargetLocation, Transform.Location);
		const int32 AttackerCount = AttackersOf.FindRef(Combat.CloseCombatTarget);
		Combat.CloseCombatTarget = FMilUnitId();
		ResolveCloseCombat(i, j, AttackerCount, bFlank);
	}
}

int32 UMilCombatSubsystem::ResolveCloseCombat(int32 i, int32 j, int32 Attackers, bool bFlank, float DefenderFactor)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilCloseCombatParams& Params = GetDefault<UMilSimSettings>()->CloseCombat;
	const UMilExperienceDefinition* Experience = UnitSubsystem->GetExperienceDefinition();
	auto PostureFactor = [&](int32 Index)
	{
		const FGameplayTag& Posture = Store.GetPostures()[Index].Current;
		return Posture == MilSimTags::Posture_Prone ? Params.ProneFactor : Posture == MilSimTags::Posture_Kneeling ? Params.KneelingFactor : 1.f;
	};
	FMilUnitCombat& Combat = Store.GetCombatMutable()[i];
	{
		const FMilUnitMorale& AttackerMorale = Store.GetMorale()[i];
		const FMilUnitMorale& DefenderMorale = Store.GetMorale()[j];
		const float Base = MilSim::CloseCombat::Strength(Store.GetExperience()[i].Factors.CloseCombat * Store.GetTraining()[i].Physical.CloseCombat, AttackerMorale.Morale, AttackerMorale.Suppression, PostureFactor(i));
		const float Attacker = MilSim::CloseCombat::AttackerStrength(Params, Base, bFlank, FMath::Max(1, Attackers));
		const float Defender = DefenderFactor * MilSim::CloseCombat::Strength(Store.GetExperience()[j].Factors.CloseCombat * Store.GetTraining()[j].Physical.CloseCombat, DefenderMorale.Morale, DefenderMorale.Suppression, PostureFactor(j));
		FRandomStream Random(Combat.RandomSeed);
		const EMilCloseCombatOutcome Outcome = MilSim::CloseCombat::Resolve(Attacker, Defender, Random);
		Combat.RandomSeed = Random.GetCurrentSeed();
		const FMilUnitId AttackerId = Store.GetIdentities()[i].Id;
		const FMilUnitId DefenderId = Store.GetIdentities()[j].Id;
		const FGameplayTag Faction = Store.GetIdentities()[i].Faction;
		const bool bDefenderBroken = DefenderMorale.bBroken;
		Stats.FindOrAdd(Faction).CloseCombats++;
		static const TCHAR* Names[] = { TEXT("Gegner ausgeschaltet"), TEXT("beide verwundet"), TEXT("abgewehrt"), TEXT("Angreifer ausgeschaltet") };
		UE_LOG(LogMilSim, Log, TEXT("Nahkampf %s gegen %s (%.2f : %.2f%s): %s%s"), *AttackerId.ToString(), *DefenderId.ToString(), Attacker, Defender,
			bFlank ? TEXT(", Flanke") : TEXT(""), Names[static_cast<int32>(Outcome)],
			Outcome == EMilCloseCombatOutcome::DefenderDown && bDefenderBroken ? TEXT(" - ergibt sich") : TEXT(""));
		switch (Outcome)
		{
		case EMilCloseCombatOutcome::DefenderDown:
			Stats.FindOrAdd(Faction).CloseCombatWins++;
			if (bDefenderBroken)
			{
				UnitSubsystem->CaptureUnit(DefenderId); // gebrochen: ergibt sich (N-M6)
				Stats.FindOrAdd(Faction).Surrenders++;
			}
			else
			{
				UnitSubsystem->ApplyDamage(DefenderId, Store.GetHealth()[j].MaxHealth * 10.f);
			}
			if (Experience)
			{
				UnitSubsystem->AddExperience(AttackerId, Experience->Gain.PerCloseCombatWin);
			}
			break;
		case EMilCloseCombatOutcome::BothWounded:
			UnitSubsystem->ApplyDamage(DefenderId, Store.GetHealth()[j].MaxHealth * 0.45f);
			UnitSubsystem->ApplyDamage(AttackerId, Store.GetHealth()[i].MaxHealth * 0.45f);
			break;
		case EMilCloseCombatOutcome::AttackerRepelled:
			Store.GetMoraleMutable()[i].Suppression = FMath::Max(Store.GetMorale()[i].Suppression, 0.6f);
			break;
		case EMilCloseCombatOutcome::AttackerDown:
			UnitSubsystem->ApplyDamage(AttackerId, Store.GetHealth()[i].MaxHealth * 10.f);
			if (Experience)
			{
				UnitSubsystem->AddExperience(DefenderId, Experience->Gain.PerCloseCombatWin);
			}
			break;
		}
		return static_cast<int32>(Outcome);
	}
}

// ---------------------------------------------------------------- Trefferzonen und Koerperschutz (E-M2)

float UMilCombatSubsystem::ProtectDamage(int32 VictimIndex, float Damage, float Penetration, bool bFragment)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const FMilHitZoneParams& Params = GetDefault<UMilSimSettings>()->HitZones;
	if (!Params.bEnabled || Damage <= 0.f || !Store.GetIdentities().IsValidIndex(VictimIndex))
	{
		return Damage;
	}
	const FGameplayTag& Posture = Store.GetPostures()[VictimIndex].Current;
	const int32 PostureIndex = Posture == MilSimTags::Posture_Prone ? 2 : Posture == MilSimTags::Posture_Kneeling ? 1 : 0;
	FMilUnitCombat& Combat = Store.GetCombatMutable()[VictimIndex];
	FRandomStream Random(Combat.RandomSeed ^ 0x5bd1e995);
	const EMilHitZone Zone = MilSim::CloseCombat::RollHitZone(PostureIndex, bFragment, Random);
	Combat.RandomSeed = Random.GetCurrentSeed();
	const FMilUnitProtection& Protection = Store.GetStats()[VictimIndex].Protection;
	return MilSim::CloseCombat::ProtectedDamage(Params, Zone, Damage, Penetration, Protection.Helmet, Protection.Vest);
}
