#include "MilRealData.h"
#include "MilCombatValue.h"
#include "MilVehicleDefinition.h"
#include "MilWeaponDefinition.h"

const FPrimaryAssetType UMilNationDefinition::PrimaryAssetType(TEXT("MilNationDefinition"));

namespace MilSim::RealData
{
	float SpeedFromKmh(float Kmh)
	{
		return FMath::Max(0.f, Kmh) * (100000.f / 3600.f);
	}

	float MuzzleEnergy(float ProjectileGrams, float MuzzleVelocityMps)
	{
		const float Kg = FMath::Max(0.f, ProjectileGrams) * 0.001f;
		return 0.5f * Kg * FMath::Square(FMath::Max(0.f, MuzzleVelocityMps));
	}

	float KineticDamage(float ProjectileGrams, float MuzzleVelocityMps)
	{
		const float Energy = MuzzleEnergy(ProjectileGrams, MuzzleVelocityMps);
		if (Energy <= 0.f)
		{
			return 0.f;
		}
		return ReferenceDamage * FMath::Pow(Energy / ReferenceEnergyJoule, DamageEnergyExponent);
	}

	float AccelerationFromPowerToWeight(float HorsepowerPerTon, bool bTracked)
	{
		// Stuetzpunkte (PS/t -> cm/s^2) fuer Kettenfahrzeuge
		static constexpr float X[3] = { 10.f, 25.f, 40.f };
		static constexpr float Y[3] = { 120.f, 220.f, 320.f };
		const float P = FMath::Clamp(HorsepowerPerTon, X[0], X[2]);
		const int32 Segment = P <= X[1] ? 0 : 1;
		const float Alpha = (P - X[Segment]) / (X[Segment + 1] - X[Segment]);
		const float Tracked = FMath::Lerp(Y[Segment], Y[Segment + 1], Alpha);
		// Radfahrzeuge beschleunigen bei gleicher Leistung je Tonne schneller (generisch 300 statt 220)
		return bTracked ? Tracked : Tracked * (300.f / 220.f);
	}

	float SlopeDegreesFromGradient(float GradientPercent)
	{
		return FMath::RadiansToDegrees(FMath::Atan(FMath::Max(0.f, GradientPercent) / 100.f));
	}

	float FuelPerKm(float TankLiters, float RangeKm)
	{
		return RangeKm > 0.f ? FMath::Max(0.f, TankLiters) / RangeKm : 0.f;
	}

	float TerrainSpeedFactor(float RoadKmh, float TerrainKmh)
	{
		if (RoadKmh <= 0.f)
		{
			return 1.f;
		}
		return FMath::Clamp(TerrainKmh / RoadKmh, 0.05f, 1.f);
	}

	float CruiseSpeed(float NewMaxSpeed, float TemplateMaxSpeed, float TemplateCruiseSpeed)
	{
		if (TemplateMaxSpeed <= 0.f)
		{
			return NewMaxSpeed * 0.5f;
		}
		return NewMaxSpeed * FMath::Clamp(TemplateCruiseSpeed / TemplateMaxSpeed, 0.f, 1.f);
	}
}

float UMilRealDataLibrary::VehicleCombatValue(const UMilVehicleDefinition* Definition)
{
	if (!Definition)
	{
		return 0.f;
	}
	return MilSim::Combat::Value(MilSim::Combat::VehicleFromDefinition(*Definition), FMilCombatValueWeights());
}

float UMilRealDataLibrary::WeaponCombatValue(const UMilWeaponDefinition* Weapon)
{
	FMilCombatValueSoldier Soldier;
	Soldier.bHasWeapon = Weapon != nullptr;
	if (Weapon)
	{
		Soldier.DamagePerMinute = Weapon->Stats.Damage * Weapon->Stats.RoundsPerMinute;
		Soldier.EffectiveRange = Weapon->Stats.EffectiveRange;
		Soldier.Penetration = Weapon->Stats.Penetration;
	}
	return MilSim::Combat::Value(Soldier, FMilCombatValueWeights());
}

bool UMilRealDataLibrary::CopyFromTemplate(UObject* Target, const UObject* Template)
{
	if (!Target || !Template || Target == Template || Target->GetClass() != Template->GetClass())
	{
		return false;
	}
	static const FName RealName(TEXT("Real"));
	for (TFieldIterator<FProperty> It(Target->GetClass()); It; ++It)
	{
		const FProperty* Property = *It;
		// Kennung bleibt beim realen Modell; nur editierbare Daten werden geerbt (keine Laufzeit- oder Engine-Felder)
		if (Property->GetFName() == RealName || !Property->HasAnyPropertyFlags(CPF_Edit)
			|| Property->HasAnyPropertyFlags(CPF_Transient | CPF_DisableEditOnInstance))
		{
			continue;
		}
		Property->CopyCompleteValue_InContainer(Target, Template);
	}
	Target->MarkPackageDirty();
	return true;
}
