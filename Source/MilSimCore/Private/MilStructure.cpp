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
		if (Name.EndsWith(TEXT(".Mortar")) || Name.EndsWith(TEXT(".Artillery")) || Name.EndsWith(TEXT(".NavalGun")))
		{
			return EMilStructureThreat::Indirect;	// Schiffsgeschuetz im Steilfeuer an Land (B-M4)
		}
		// Seezielflugkoerper und Torpedo wirken wie eine Panzerabwehrwaffe gegen Bauwerke (B-M5/B-M7)
		if (Name.EndsWith(TEXT(".AntiTank")) || Name.EndsWith(TEXT(".Explosive")) || Name.EndsWith(TEXT(".Cannon"))
			|| Name.EndsWith(TEXT(".AntiShip")) || Name.EndsWith(TEXT(".Torpedo"))) // Panzerkanone (Z-M4)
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

	float FloorDrop(const FVector& Center, float YawDegrees, const FVector2D& Pit, float Depth, const FVector& Point, float RampCm)
	{
		if (Depth <= 0.f)
		{
			return 0.f;
		}
		const FVector Local = FRotator(0.f, -YawDegrees, 0.f).RotateVector((Point - Center) * FVector(1.f, 1.f, 0.f));
		const float Ramp = FMath::Max(RampCm, 1.f);
		const float Across = FMath::Clamp((Pit.X + 20.f - FMath::Abs(static_cast<float>(Local.X))) / 35.f, 0.f, 1.f);	// voll bis 15 cm vor der Wand
		const float Along = FMath::Clamp((Pit.Y + Ramp - FMath::Abs(static_cast<float>(Local.Y))) / Ramp, 0.f, 1.f);
		return Depth * FMath::Min(Across, Along);
	}

	float OverlapDepth(const FVector2D& CenterA, float YawA, const FVector2D& HalfA,
		const FVector2D& CenterB, float YawB, const FVector2D& HalfB)
	{
		// Trennachsensatz: Zwei Rechtecke ueberlappen genau dann, wenn sich ihre Schatten auf allen vier
		// Kantenrichtungen ueberlappen. Die kleinste dieser Ueberlappungen ist die Durchdringungstiefe.
		auto Corners = [](const FVector2D& Center, float Yaw, const FVector2D& Half)
		{
			const float Radians = FMath::DegreesToRadians(Yaw);
			const float Cos = FMath::Cos(Radians), Sin = FMath::Sin(Radians);
			TStaticArray<FVector2D, 4> Out;
			const FVector2D Signs[4] = { { 1.f, 1.f }, { 1.f, -1.f }, { -1.f, -1.f }, { -1.f, 1.f } };
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const FVector2D Local = Half * Signs[Index];
				Out[Index] = Center + FVector2D(Cos * Local.X - Sin * Local.Y, Sin * Local.X + Cos * Local.Y);
			}
			return Out;
		};
		const TStaticArray<FVector2D, 4> PointsA = Corners(CenterA, YawA, HalfA);
		const TStaticArray<FVector2D, 4> PointsB = Corners(CenterB, YawB, HalfB);
		float Least = TNumericLimits<float>::Max();
		for (int32 Which = 0; Which < 4; ++Which)
		{
			const float Radians = FMath::DegreesToRadians(Which < 2 ? YawA : YawB);
			const FVector2D Axis = Which % 2 == 0
				? FVector2D(FMath::Cos(Radians), FMath::Sin(Radians))
				: FVector2D(-FMath::Sin(Radians), FMath::Cos(Radians));
			float MinA = TNumericLimits<float>::Max(), MaxA = -MinA;
			float MinB = MinA, MaxB = -MinA;
			for (int32 Index = 0; Index < 4; ++Index)
			{
				const float ProjectedA = FVector2D::DotProduct(PointsA[Index], Axis);
				const float ProjectedB = FVector2D::DotProduct(PointsB[Index], Axis);
				MinA = FMath::Min(MinA, ProjectedA); MaxA = FMath::Max(MaxA, ProjectedA);
				MinB = FMath::Min(MinB, ProjectedB); MaxB = FMath::Max(MaxB, ProjectedB);
			}
			const float Depth = FMath::Min(MaxA - MinB, MaxB - MinA);
			if (Depth <= 0.f)
			{
				return 0.f;	// eine trennende Achse genuegt
			}
			Least = FMath::Min(Least, Depth);
		}
		return Least;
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
		// Keller (S-M4) liegt unter dem Erdgeschoss; alle anderen Plaetze auf ihrer Geschosshoehe
		const float Z = Slot.Kind == EMilSlotKind::Basement ? -0.8f * FloorHeight : Slot.Floor * FloorHeight;
		return SlotLocation(Center, YawDegrees, Slot) + FVector(0.f, 0.f, Z);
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

// S-M4: Schutz je Geschoss. Der Keller liegt unter der Erde (sehr guter Schutz gegen Steilfeuer und Splitter),
// das Erdgeschoss bleibt wie bisher, jedes Obergeschoss ist schlechter (duenne Decke, Einsturz), auf dem Dach
// gibt es keine Deckung.
float MilFloorProtectionFactor(EMilSlotKind Kind, int32 Floor, int32 Floors)
{
	if (Kind == EMilSlotKind::Basement)
	{
		return 0.35f;
	}
	if (Kind == EMilSlotKind::Roof || (Floors > 0 && Floor >= Floors))
	{
		return 2.f;	// freier Platz auf dem Dach
	}
	if (Floor <= 0)
	{
		return 1.f;	// Erdgeschoss wie bisher
	}
	return 1.f + 0.25f * FMath::Min(Floor, 3);	// Obergeschosse
}
