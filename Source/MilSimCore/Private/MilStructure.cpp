#include "MilStructure.h"

const FPrimaryAssetType UMilStructureDefinition::PrimaryAssetType(TEXT("MilStructureDefinition"));

const FMilBuildingLayout& UMilStructureDefinition::GetLayout() const
{
	if (!CachedLayout.IsSet())
	{
		FMilBuildingLayout Layout;
		MilSim::Building::Generate(HalfExtent, Floors, Entrances, Generator, Layout);
		CachedLayout = MoveTemp(Layout);
	}
	return CachedLayout.GetValue();
}

void UMilStructureDefinition::ApplyGeneratedSlots()
{
	CachedLayout.Reset();
	Slots = GetLayout().Slots;
}

#if WITH_EDITOR
void UMilStructureDefinition::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	CachedLayout.Reset();
}
#endif

float FMilStructureProtection::For(EMilStructureThreat Threat) const
{
	switch (Threat)
	{
	case EMilStructureThreat::Rifle: return Rifle;
	case EMilStructureThreat::Fragment: return Fragment;
	case EMilStructureThreat::Indirect: return Indirect;
	case EMilStructureThreat::AntiTank: return AntiTank;
	}
	return 1.f;
}

namespace MilSim::Structure
{
	EMilStructureThreat ThreatFor(const FGameplayTag& WeaponClass, bool bExplosion)
	{
		const FString Name = WeaponClass.ToString();
		if (Name.EndsWith(TEXT(".Mortar")) || Name.EndsWith(TEXT(".Artillery")))
		{
			return EMilStructureThreat::Indirect;
		}
		if (Name.EndsWith(TEXT(".AntiTank")) || Name.EndsWith(TEXT(".Explosive")) || Name.EndsWith(TEXT(".Cannon"))) // Panzerkanone (Z-M4)
		{
			return EMilStructureThreat::AntiTank;
		}
		return bExplosion ? EMilStructureThreat::Fragment : EMilStructureThreat::Rifle;
	}

	bool Contains(const FVector& Center, float YawDegrees, const FVector2D& HalfExtent, const FVector& Point, float Margin)
	{
		const FVector Local = FRotator(0.f, -YawDegrees, 0.f).RotateVector((Point - Center) * FVector(1.f, 1.f, 0.f));
		return FMath::Abs(Local.X) <= HalfExtent.X + Margin && FMath::Abs(Local.Y) <= HalfExtent.Y + Margin;
	}

	float MineTriggerChance(float DensityPerMeter, float DistanceCm)
	{
		const float P = FMath::Clamp(DensityPerMeter, 0.f, 1.f);
		return 1.f - FMath::Pow(1.f - P, FMath::Max(0.f, DistanceCm) / 100.f);
	}

	FVector SlotLocation(const FVector& Center, float YawDegrees, const FMilStructureSlot& Slot)
	{
		return Center + FRotator(0.f, YawDegrees, 0.f).RotateVector(FVector(Slot.Offset.X, Slot.Offset.Y, 0.f));
	}

	FVector SlotLocation(const FVector& Center, float YawDegrees, const FMilStructureSlot& Slot, float FloorHeight)
	{
		return SlotLocation(Center, YawDegrees, Slot) + FVector(0.f, 0.f, Slot.Floor * FloorHeight);
	}

	float DamageFactor(const UMilStructureDefinition& Definition, EMilStructureThreat Threat, float BuildProgress, float HealthFraction)
	{
		if (HealthFraction <= 0.f)
		{
			return 1.f;
		}
		float Full = Definition.Protection.For(Threat);
		if (HealthFraction < 0.5f)
		{
			Full = FMath::Lerp(Full, 1.f, 0.5f); // beschaedigt
		}
		if (BuildProgress < Definition.UsableFraction)
		{
			return 1.f;
		}
		const float Span = FMath::Max(1.f - Definition.UsableFraction, UE_KINDA_SMALL_NUMBER);
		const float Share = FMath::Clamp((BuildProgress - Definition.UsableFraction) / Span, 0.f, 1.f);
		// anteilig: bei UsableFraction halber Schutz, fertig voller Schutz
		return FMath::Lerp(1.f, Full, 0.5f + 0.5f * Share);
	}
}
