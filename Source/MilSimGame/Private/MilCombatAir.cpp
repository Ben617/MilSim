#include "MilCombatSubsystem.h"
#include "Engine/World.h"
#include "MilAirMunition.h"
#include "MilEngineeringSubsystem.h"
#include "MilSimLog.h"
#include "MilSpatialGrid.h"
#include "MilStructure.h"
#include "MilUnitSubsystem.h"
#include "MilVehicleDefinition.h"
#include "MilVehicleSubsystem.h"
#include "MilVehicleSystemsSubsystem.h"

// Luft-Boden-Waffen (Kapitel C, C-M2): Loesen (Reihe bzw. Salve mit Streuung), Flug (Freifall bzw. gelenkt) und Einschlag.
// Die Wirkung laeuft ueber die vorhandene Sprengwirkung (Soldaten, Fahrzeuge, Bauwerke, Truemmer, Brand).

int32 UMilCombatSubsystem::ReleaseAirMunition(const FMilAirRelease& Release)
{
	if (!Release.Munition || Release.Count <= 0)
	{
		return 0;
	}
	const UMilAirMunitionDefinition& M = *Release.Munition;
	FRandomStream Random(Release.Seed != 0 ? Release.Seed : static_cast<int32>(GFrameCounter) ^ AirMunitions.Num());
	// Ziel: ein Fahrzeug hat Vorrang (gelenkte Waffen folgen ihm), sonst der Punkt
	FVector Aim = Release.Target;
	const int32 TargetIndex = VehicleSubsystem->GetStore().IndexOf(Release.TargetVehicle);
	if (TargetIndex != INDEX_NONE)
	{
		Aim = VehicleSubsystem->GetStore().GetTransforms()[TargetIndex].Location;
	}
	const float Altitude = FMath::Max(0.f, static_cast<float>(Release.ReleaseLocation.Z - Aim.Z));
	const float Spread = MilSim::AirMunition::Dispersion(M, Altitude, Release.Speed, Release.bMarked);
	TArray<FVector> Points;
	MilSim::AirMunition::StickPoints(Aim, Release.Direction, Release.Count, Release.Spacing, Points);
	int32 Released = 0;
	for (const FVector& Point : Points)
	{
		FMilAirWeapon& Weapon = AirMunitions.AddDefaulted_GetRef();
		Weapon.Munition = &M;
		Weapon.Faction = Release.Faction;
		Weapon.Location = Release.ReleaseLocation;
		Weapon.Target = MilSim::AirMunition::ScatterPoint(Point, Spread, Random);
		Weapon.Target.Z = Point.Z;
		Weapon.TargetVehicle = M.IsGuided() ? Release.TargetVehicle : FMilVehicleId();
		Weapon.Seed = Random.GetCurrentSeed();
		Weapon.Shooter = Release.Shooter;
		// Freifall: Fallzeit aus der Hoehe, dazu die Vorwaertsbewegung des Traegers; gelenkt: gerade Bahn mit eigener Geschwindigkeit
		if (M.Speed > 0.f)
		{
			Weapon.SecondsLeft = FVector::Dist(Weapon.Location, Weapon.Target) / M.Speed;
		}
		else
		{
			Weapon.SecondsLeft = FMath::Sqrt(2.f * FMath::Max(Altitude, 100.f) / 980.f);
		}
		Weapon.TotalSeconds = FMath::Max(Weapon.SecondsLeft, 0.1f);
		++Released;
		Random.GenerateNewSeed();
	}
	UE_LOG(LogMilSim, Log, TEXT("Luftwaffe geloest: %d x %s auf %s (Hoehe %.0f m, Streuung %.0f m)"), Released, *M.GetName(),
		*Aim.ToCompactString(), Altitude / 100.f, Spread / 100.f);
	return Released;
}

void UMilCombatSubsystem::StepAirMunitions(float StepSeconds, const FMilSpatialGrid& Grid)
{
	if (AirMunitions.IsEmpty())
	{
		return;
	}
	const FMilVehicleStore& VStore = VehicleSubsystem->GetStore();
	for (int32 m = AirMunitions.Num() - 1; m >= 0; --m)
	{
		FMilAirWeapon& Weapon = AirMunitions[m];
		// Anti-Radar-Flugkoerper (C-M6): nur ein strahlendes Radar bleibt Ziel; abgeschaltet verliert er die Lenkung
		if (Weapon.Munition->Guidance == EMilAirGuidance::AntiRadiation && Weapon.TargetVehicle.IsValid())
		{
			const UMilVehicleSystemsSubsystem* Systems = GetWorld()->GetSubsystem<UMilVehicleSystemsSubsystem>();
			if (Systems && !Systems->IsRadarActive(Weapon.TargetVehicle))
			{
				UE_LOG(LogMilSim, Log, TEXT("Anti-Radar-Flugkoerper verliert das abgeschaltete Radar %s"), *Weapon.TargetVehicle.ToString());
				Weapon.TargetVehicle = FMilVehicleId();
				FRandomStream Random(Weapon.Seed ^ 0x3f21a7);
				Weapon.Target = MilSim::AirMunition::ScatterPoint(Weapon.Target, 8000.f, Random); // schlaegt daneben ein
			}
		}
		// Gelenkt auf ein Fahrzeug: dem Ziel folgen, solange es lebt
		if (const int32 TV = VStore.IndexOf(Weapon.TargetVehicle); TV != INDEX_NONE && !VStore.GetStates()[TV].bDestroyed)
		{
			Weapon.Target = VStore.GetTransforms()[TV].Location;
		}
		Weapon.SecondsLeft -= StepSeconds;
		if (Weapon.SecondsLeft > 0.f)
		{
			// Sichtbare Bahn: zwischen Loesepunkt und Ziel (Freifall mit Bogen nach unten)
			const float Alpha = FMath::Clamp(1.f - Weapon.SecondsLeft / Weapon.TotalSeconds, 0.f, 1.f);
			Weapon.Location = FMath::Lerp(Weapon.Location, Weapon.Target, FMath::Min(1.f, StepSeconds / FMath::Max(Weapon.SecondsLeft, 0.05f)));
			Weapon.Progress = Alpha;
			continue;
		}
		ExplodeAirMunition(Weapon, Grid);
		AirMunitions.RemoveAt(m);
	}
}

void UMilCombatSubsystem::ExplodeAirMunition(const FMilAirWeapon& Weapon, const FMilSpatialGrid& Grid)
{
	const UMilAirMunitionDefinition& M = *Weapon.Munition;
	FRandomStream Random(Weapon.Seed);
	int32 Casualties = 0;
	// Volltreffer auf das gelenkte Ziel (Durchschlag), sonst wirkt nur die Sprengwirkung
	const int32 TV = VehicleSubsystem->GetStore().IndexOf(Weapon.TargetVehicle);
	if (TV != INDEX_NONE && !VehicleSubsystem->GetStore().GetStates()[TV].bDestroyed
		&& VehicleSubsystem->GetStore().GetIdentities()[TV].Faction != Weapon.Faction)
	{
		ApplyVehicleHit(TV, M.Blast.Damage, M.Penetration, Weapon.Faction, M.WeaponClass, FVector(0.f, 0.f, -1.f));
	}
	if (M.Submunitions > 0)
	{
		// Streubombe: viele kleine Wirkteile ueber der Flaeche; Blindgaenger bleiben als Gefahr liegen
		TArray<FVector> Live, Duds;
		MilSim::AirMunition::SubmunitionPoints(M, Weapon.Target, Random, Live, Duds);
		FMilGrenadeParams Small = M.Blast;
		Small.Damage = M.Blast.Damage / FMath::Max(1, M.Submunitions / 4);
		Small.LethalRadius = M.Blast.LethalRadius * 0.3f;
		Small.FragRadius = M.Blast.FragRadius * 0.3f;
		for (const FVector& Point : Live)
		{
			Casualties += ApplyBlast(Point, Small, Weapon.Faction, M.WeaponClass, INDEX_NONE);
		}
		if (!Duds.IsEmpty())
		{
			if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
			{
				FMilMinefieldState Field;
				Field.Location = Weapon.Target;
				Field.HalfExtent = FVector2D(M.SubmunitionRadius, M.SubmunitionRadius);
				Field.Faction = Weapon.Faction;
				Field.bAntiPersonnel = true;
				Field.Mines = Duds.Num();
				Field.MinesTarget = Duds.Num();
				Field.DensityPerMeter = FMath::Clamp(Duds.Num() / FMath::Max(1.f, M.SubmunitionRadius / 100.f) * 0.05f, 0.005f, 0.2f);
				Field.FullDensityPerMeter = Field.DensityPerMeter;
				Field.Damage = Small.Damage;
				Field.Penetration = 0.f;
				Field.RandomSeed = Random.GetCurrentSeed();
				Engineering->RegisterMinefield(Field);
				UE_LOG(LogMilSim, Log, TEXT("Streubombe: %d Blindgaenger bei %s bleiben liegen"), Duds.Num(), *Weapon.Target.ToCompactString());
			}
		}
		UE_LOG(LogMilSim, Log, TEXT("Streubombe %s bei %s: %d Wirkteile, %d Gegner ausgeschaltet"), *M.GetName(), *Weapon.Target.ToCompactString(),
			Live.Num(), Casualties);
	}
	else
	{
		Casualties = ApplyBlast(Weapon.Target, M.Blast, Weapon.Faction, M.WeaponClass, TV);
		UE_LOG(LogMilSim, Log, TEXT("%s schlaegt bei %s ein: %d Gegner ausgeschaltet"), *M.GetName(), *Weapon.Target.ToCompactString(), Casualties);
	}
	// Bunkerbrechend: zusaetzlicher Schaden an Bauwerken am Einschlag (ApplyBlast wirkt mit dem Splitterradius)
	if (M.StructureDamageFactor > 1.f)
	{
		if (UMilEngineeringSubsystem* Engineering = GetWorld()->GetSubsystem<UMilEngineeringSubsystem>())
		{
			Engineering->ApplyExplosion(Weapon.Target, M.Blast.LethalRadius, M.Blast.Damage * (M.StructureDamageFactor - 1.f),
				EMilStructureThreat::AntiTank);
		}
	}
	Stats.FindOrAdd(Weapon.Faction).AirStrikeCasualties += Casualties;
	OnExplosion.Broadcast(Weapon.Target, M.Blast.FragRadius);
}
