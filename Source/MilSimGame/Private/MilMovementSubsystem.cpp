#include "MilMovementSubsystem.h"
#include "MilPerception.h"
#include "MilScenarioSubsystem.h"
#include "MilCoverSubsystem.h"
#include "MilFatigue.h"
#include "MilGameplayTags.h"
#include "MilSimSettings.h"
#include "MilSurfaceSubsystem.h"
#include "MilEngineeringSubsystem.h"
#include "MilMorale.h"
#include "MilSimProfiling.h"
#include "MilNavClearanceSubsystem.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "MilMovement.h"
#include "MilPosture.h"
#include "MilWeaponCycle.h"
#include "MilUnitSubsystem.h"
#include "NavigationSystem.h"
#include "MilNavigationUtils.h"
#include "MilRouteRefine.h"

static TAutoConsoleVariable<int32> CVarMilShowPaths(
	TEXT("MilSim.Debug.ShowPaths"), 0,
	TEXT("1 = verbleibende Bewegungspfade aller Einheiten zeichnen."));

bool UMilMovementSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMilMovementSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UnitSubsystem = Collection.InitializeDependency<UMilUnitSubsystem>();
	ClearanceSubsystem = Collection.InitializeDependency<UMilNavClearanceSubsystem>();
}

void UMilMovementSubsystem::SimulateStep(float StepSeconds)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();

	// Haltungswechsel fortschreiben (nur handlungsfaehige Einheiten)
	const TArrayView<FMilUnitPosture> Postures = Store.GetPosturesMutable();
	const TConstArrayView<FMilUnitHealth> Health = Store.GetHealth();
	for (int32 i = 0; i < Postures.Num(); ++i)
	{
		if (MilSim::Health::CanAct(Health[i]))
		{
			MilSim::Posture::Tick(Postures[i], StepSeconds / Store.GetExperience()[i].Factors.Reaction); // Reaktion (N-M2)
		}
	}

	// Hoechstgeschwindigkeit je Einheit aus Haltung (0 waehrend eines Wechsels)
	// Grundlast 4: Werte der aktuellen Haltung aus dem Zwischenspeicher des Einheitenspeichers
	SpeedCapScratch.SetNumUninitialized(Postures.Num());
	for (int32 i = 0; i < Postures.Num(); ++i)
	{
		SpeedCapScratch[i] = Postures[i].IsTransitioning() ? 0.f : Store.GetCurrentPostureModifiers(i).SpeedFactor;
	}
	const TConstArrayView<FMilUnitStats> Stats = Store.GetStats();
	// Erschoepfung (UT-M4): Sie waechst mit Tempo, Haltung und Steigung und bremst ihrerseits. Hier, weil
	// Geschwindigkeit und Haltung in diesem Schritt ohnehin durchlaufen werden - kein zweiter Durchgang.
	const TArrayView<FMilUnitFatigue> FatigueView = Store.GetFatigueMutable();
	const UMilCoverSubsystem* Cover = GetWorld() ? GetWorld()->GetSubsystem<UMilCoverSubsystem>() : nullptr;
	const TConstArrayView<uint8> CoverMask = Cover ? Cover->GetCoverMask() : TConstArrayView<uint8>();
	const TConstArrayView<FMilUnitMovement> Movements = Store.GetMovements();
	PostureMoraleFactors.SetNumUninitialized(SpeedCapScratch.Num());
	bPostureMoraleFresh = true;
	// Kapitel G: Koerper waechst durch Fussmarsch. Aufstiege sind selten; gesammelt und nach der Schleife angewandt.
	const UMilTrainingDefinition* TrainingDefinition = UnitSubsystem->GetTrainingDefinition();
	const TConstArrayView<FMilPhysicalLevel> PhysicalLevels = TrainingDefinition ? TConstArrayView<FMilPhysicalLevel>(TrainingDefinition->PhysicalLevels)
		: TConstArrayView<FMilPhysicalLevel>();
	const TArrayView<FMilUnitTraining> TrainingView = Store.GetTrainingMutable();
	TArray<int32, TInlineAllocator<8>> PhysicalLevelUps;
	for (int32 i = 0; i < SpeedCapScratch.Num(); ++i)
	{
		// Unterdrueckung bremst (P4-M6)
		const float MoraleSpeed = MilSim::Morale::SpeedMultiplier(Store.GetMorale()[i], Stats[i].Morale);
		PostureMoraleFactors[i] = SpeedCapScratch[i] * MoraleSpeed;	// wie bisher in der Formation gerechnet
		SpeedCapScratch[i] *= Stats[i].FastMoveSpeed * MoraleSpeed;

		if (!FatigueView.IsValidIndex(i) || !MilSim::Health::CanAct(Health[i]))
		{
			continue;
		}
		// Grundlast (2026-11-15): Wer steht und ausgeruht ist, bleibt es - Erholung von 0 ergibt 0, die Bremse ist 1
		if (FatigueView[i].Value <= 0.f && Movements[i].Velocity.IsZero())
		{
			continue;
		}
		const float Fast = FMath::Max(Stats[i].FastMoveSpeed, 1.f);
		const float SpeedFraction = FMath::Clamp(Movements[i].Velocity.Size2D() / Fast, 0.f, 1.5f);
		const FGameplayTag Posture = Store.GetPostures()[i].Current;
		const float PostureFactor = Posture == MilSimTags::Posture_Prone ? Stats[i].Fatigue.ProneFactor
			: Posture == MilSimTags::Posture_Kneeling ? Stats[i].Fatigue.KneelingFactor : 1.f;
		// Steigung: aus der Bewegungsrichtung; nur bergauf strengt an
		float SlopeDegrees = 0.f;
		if (const float Horizontal = Movements[i].Velocity.Size2D(); Horizontal > 10.f)
		{
			SlopeDegrees = FMath::RadiansToDegrees(FMath::Atan2(Movements[i].Velocity.Z, Horizontal));
		}
		FatigueView[i].Value = FMath::Clamp(FatigueView[i].Value
			+ MilSim::Fatigue::Delta(Stats[i].Fatigue, SpeedFraction, SlopeDegrees, PostureFactor, StepSeconds), 0.f, 1.f);
		if (!PhysicalLevels.IsEmpty() && TrainingView.IsValidIndex(i) && SpeedFraction > 0.f)
		{
			FMilUnitTraining& UnitTraining = TrainingView[i];
			UnitTraining.PhysicalPoints += MilSim::Training::MarchPoints(TrainingDefinition->PhysicalGain,
				Movements[i].Velocity.Size2D() * StepSeconds * 1.0e-5f, FatigueView[i].Value);
			if (PhysicalLevels.IsValidIndex(UnitTraining.PhysicalLevel + 1)
				&& UnitTraining.PhysicalPoints >= PhysicalLevels[UnitTraining.PhysicalLevel + 1].Threshold - UE_KINDA_SMALL_NUMBER)
			{
				PhysicalLevelUps.Add(i);
			}
		}
		// Erschoepfung bremst - ausser auf dem Weg in die Deckung: Das ist der kurze Sprung, fuer den ein
		// Soldat auch am Ende seiner Kraefte noch alles gibt (Maske des Deckungssystems, kein Lookup je Einheit).
		if (!CoverMask.IsValidIndex(i) || CoverMask[i] == 0)
		{
			SpeedCapScratch[i] *= MilSim::Fatigue::SpeedFactor(FatigueView[i], Stats[i].Fatigue);
		}
	}
	for (const int32 i : PhysicalLevelUps)
	{
		// Die Werte gelten ab dem naechsten Schritt (die Hoechstgeschwindigkeit dieses Schritts ist schon gerechnet)
		UnitSubsystem->RaisePhysicalLevelFromPoints(Store.GetIdentities()[i].Id);
	}
	// NA-M4: nachts langsamer, ohne Geraet deutlich
	if (const UMilScenarioSubsystem* NightScenario = GetWorld()->GetSubsystem<UMilScenarioSubsystem>())
	{
		const float Hour = NightScenario->GetSetup().Options.HourOfDay;
		if (MilSim::Perception::Darkness(Hour) > 0.f)
		{
			float NightFactor[3];
			for (int32 d = 0; d < 3; ++d)
			{
				NightFactor[d] = MilSim::Perception::NightSpeedFactor(static_cast<EMilNightDevice>(d), Hour);
			}
			for (int32 i = 0; i < SpeedCapScratch.Num() && i < Stats.Num(); ++i)
			{
				SpeedCapScratch[i] *= NightFactor[FMath::Clamp(static_cast<int32>(Stats[i].Perception.NightDevice), 0, 2)];
			}
		}
	}
	// Schnee (A-M2) und Wasser (H2-M2: schwimmend, in der Furt; Bruecke nicht) bremsen die Infanterie; Pruefung nur bei vorhandenen
	// Schnee- bzw. Wasserflaechen, je Einheit einmal je Sekunde
	static const FGameplayTag Snow = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Snow"), false);
	static const FGameplayTag Water = FGameplayTag::RequestGameplayTag(TEXT("MilSim.Surface.Water"), false);
	UMilSurfaceSubsystem* Surfaces = GetWorld()->GetSubsystem<UMilSurfaceSubsystem>();
	++SurfaceStep;
	if (Snow.IsValid() && Surfaces && (SurfaceStep % 20 == 1 ? Surfaces->HasVolumeWith(Snow) || Surfaces->HasVolumeWith(Water) : !SurfaceFactors.IsEmpty()))
	{
		const UMilSimSettings* Settings = GetDefault<UMilSimSettings>();
		const float SnowFactor = Settings->InfantrySnowSpeedFactor;
		const UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>();
		auto FactorAt = [&](const FVector& Location)
		{
			const FGameplayTag Surface = Surfaces->GetSurfaceAt(Location);
			if (Surface == Snow)
			{
				return SnowFactor;
			}
			if (Water.IsValid() && Surface == Water)
			{
				const FMilStructureState* Crossing = Engineering ? Engineering->FindCrossingAt(Location) : nullptr;
				return !Crossing ? Settings->InfantrySwimSpeedFactor : Crossing->Definition->bFord ? Settings->InfantryFordSpeedFactor : 1.f;
			}
			return 1.f;
		};
		if (SurfaceFactors.Num() != SpeedCapScratch.Num())
		{
			SurfaceFactors.Init(1.f, SpeedCapScratch.Num());
		}
		const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
		for (int32 i = 0; i < SpeedCapScratch.Num(); ++i)
		{
			if ((i + SurfaceStep) % 20 == 0)
			{
				SurfaceFactors[i] = FactorAt(Transforms[i].Location);
			}
			SpeedCapScratch[i] *= SurfaceFactors[i];
		}
	}
	else if (SurfaceStep % 20 == 1)
	{
		SurfaceFactors.Reset();
	}

	// Fernweg unterwegs verfeinern (MilRouteRefine.h): nur Wege aus der Grobplanung, gestaffelt ueber die Schritte
	{
		const TArrayView<FMilUnitPath> Paths = Store.GetPathsMutable();
		const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
		const MilSim::Route::FRefineParams RefineParams;
		int32 Budget = MaxRefinesPerStep;
		for (int32 i = 0; i < Paths.Num() && Budget > 0; ++i)
		{
			FMilUnitPath& Path = Paths[i];
			if (Path.RefinedUpTo == INDEX_NONE || (i + SurfaceStep) % RefineInterval != 0)
			{
				continue;
			}
			if (!Path.HasRemainingWaypoints() || !MilSim::Health::CanAct(Health[i]))
			{
				Path.RefinedUpTo = INDEX_NONE;
				continue;
			}
			--Budget;
			MILSIM_PROFILE_COUNT(MilSim::Profiling::Get(GetWorld()), PathQueries, 1);
			MilSim::Route::Refine(Transforms[i].Location, Path.Waypoints, Path.NextWaypoint, Path.RefinedUpTo, RefineParams,
				[this](const FVector& From, const FVector& To, TArray<FVector>& OutPoints)
				{
					return MilSim::Navigation::CheckLeg(GetWorld(), From, To, 0.f, 0.f, OutPoints);
				});
		}
	}

	FinishedScratch.Reset();
	MilSim::Movement::Step(Store.GetTransformsMutable(), Store.GetMovementsMutable(), Store.GetOrderStatesMutable(),
		Store.GetPathsMutable(), StepSeconds, MilSim::Movement::FStepParams(), FinishedScratch, SpeedCapScratch);

	if (!FinishedScratch.IsEmpty())
	{
		// IDs zuerst sammeln: Empfaenger duerfen den Store veraendern
		TArray<FMilUnitId, TInlineAllocator<32>> Finished;
		for (const int32 Index : FinishedScratch)
		{
			Finished.Add(Store.GetIdentities()[Index].Id);
		}
		for (const FMilUnitId Unit : Finished)
		{
			OnUnitMovementFinished.Broadcast(Unit);
		}
	}
}

void UMilMovementSubsystem::DrawDebug() const
{
#if ENABLE_DRAW_DEBUG
	if (CVarMilShowPaths.GetValueOnGameThread() == 0)
	{
		return;
	}
	const FMilUnitStore& Store = UnitSubsystem->GetStore();
	const TConstArrayView<FMilUnitTransform> Transforms = Store.GetTransforms();
	const TConstArrayView<FMilUnitPath> Paths = Store.GetPaths();
	const FVector Lift(0.f, 0.f, 20.f);
	for (int32 i = 0; i < Paths.Num(); ++i)
	{
		FVector From = Transforms[i].Location;
		for (int32 w = Paths[i].NextWaypoint; w < Paths[i].Waypoints.Num(); ++w)
		{
			DrawDebugLine(GetWorld(), From + Lift, Paths[i].Waypoints[w] + Lift, FColor::Cyan, false, -1.f, 0, 2.f);
			From = Paths[i].Waypoints[w];
		}
	}
#endif
}

void UMilMovementSubsystem::ResolveSeparation(const FMilSpatialGrid& Grid, TConstArrayView<uint8> DeferredValidation, TConstArrayView<uint8> Frozen,
	TConstArrayView<float> FollowRemaining)
{
	FMilUnitStore& Store = UnitSubsystem->GetStoreMutable();
	const int32 Num = Store.Num();
	RadiusScratch.SetNumUninitialized(Num);
	MobileScratch.SetNumUninitialized(Num);
	SeparationBefore.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		RadiusScratch[i] = Store.GetStats()[i].Radius;
		MobileScratch[i] = MilSim::Health::CanAct(Store.GetHealth()[i]) && !(Frozen.IsValidIndex(i) && Frozen[i]) ? 1 : 0;
		SeparationBefore[i] = Store.GetTransforms()[i].Location;
	}

	MovedScratch.Reset();
	// Spielraum: Bewegung seit dem Rasteraufbau (letzter Schritt), grosszuegig
	// Gefallene/Kampfunfaehige liegen am Boden und blockieren nicht (sonst unerreichbare Formationsplaetze)
	TArray<FVector> Velocities;
	Velocities.Reserve(Num);
	for (const FMilUnitMovement& Movement : Store.GetMovements())
	{
		Velocities.Add(Movement.Velocity);
	}
	// Restweg je Einheit (K-M2): Folger aus dem Folgeschritt, Pfadgaenger bis zum Pfadende
	RemainingScratch.SetNumUninitialized(Num);
	for (int32 i = 0; i < Num; ++i)
	{
		const FMilUnitPath& Path = Store.GetPaths()[i];
		RemainingScratch[i] = FollowRemaining.IsValidIndex(i) && FollowRemaining[i] >= 0.f ? FollowRemaining[i]
			: Path.HasRemainingWaypoints() ? static_cast<float>(FVector::Dist2D(Store.GetTransforms()[i].Location, Path.Waypoints.Last())) : 0.f;
	}
	MilSim::Movement::ResolveSeparation(Store.GetTransformsMutable(), RadiusScratch, MobileScratch, Grid, 100.f, MovedScratch, false, Velocities, RemainingScratch);

	if (!FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		return;
	}
	int32 NumRaycasts = 0;
	for (const int32 i : MovedScratch)
	{
		if (DeferredValidation.IsValidIndex(i) && DeferredValidation[i])
		{
			continue;
		}
		FMilUnitTransform& Transform = Store.GetTransformsMutable()[i];
		if (ClearanceSubsystem->IsSegmentClear(SeparationBefore[i], Transform.Location))
		{
			continue; // vollstaendig im freien Bereich (P3-M6)
		}
		++NumRaycasts;
		FVector Hit;
		if (UNavigationSystemV1::NavigationRaycast(GetWorld(), SeparationBefore[i], Transform.Location, Hit))
		{
			Transform.Location = SeparationBefore[i]; // nicht ins Hindernis schieben
		}
	}
	MILSIM_PROFILE_COUNT(MilSim::Profiling::Get(GetWorld()), NavRaycasts, NumRaycasts);
}
