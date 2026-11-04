#include "MilCoverBuild.h"
#include "MilStructure.h"

namespace MilSim::Cover
{
	FMilCoverPoint PointForSlot(const FMilStructureSlot& Slot, const FVector& Center, float YawDegrees, float FloorHeight, int32 StructureIndex)
	{
		FMilCoverPoint Point;
		Point.Location = MilSim::Structure::SlotLocation(Center, YawDegrees, Slot, FloorHeight);
		// Schutzrichtung ist die Blickrichtung des Platzes: die Wand liegt vor dem Soldaten, er feuert durch die Oeffnung
		Point.ProtectDirection = FRotator(0.f, YawDegrees + Slot.Yaw, 0.f).Vector();
		Point.Floor = Slot.Kind == EMilSlotKind::Basement ? -1 : Slot.Floor;
		Point.StructureIndex = StructureIndex;
		Point.FireArc = Slot.EffectiveFireArc();
		switch (Slot.Kind)
		{
		case EMilSlotKind::Window:
			Point.Height = EMilCoverHeight::High;
			Point.Exposure = WindowExposure;
			break;
		case EMilSlotKind::Door:
			Point.Height = EMilCoverHeight::High;
			Point.Exposure = DoorExposure;
			break;
		case EMilSlotKind::Interior:
		case EMilSlotKind::Basement:
			Point.Height = EMilCoverHeight::High;
			Point.Exposure = InteriorExposure;
			Point.FireArc = 0.f; // kein Schussfeld: der Platz deckt rundum, wirkt aber auch nicht nach aussen
			break;
		case EMilSlotKind::Roof:
			Point.Height = EMilCoverHeight::Prone;
			Point.Exposure = RoofExposure;
			Point.FireArc = 0.f;
			break;
		case EMilSlotKind::Open:
		default:
			Point.Height = EMilCoverHeight::Low;
			Point.Exposure = OpenExposure;
			break;
		}
		return Point;
	}

	void AppendWallPoints(const FVector& Center, float YawDegrees, const FVector2D& HalfExtent, float TotalHeight,
		int32 StructureIndex, TArray<FMilCoverPoint>& Out)
	{
		if (HalfExtent.X <= 0.f || HalfExtent.Y <= 0.f)
		{
			return;
		}
		const FRotator Rotation(0.f, YawDegrees, 0.f);
		const EMilCoverHeight Height = TotalHeight >= HighCoverHeight ? EMilCoverHeight::High : EMilCoverHeight::Low;
		// Vier Wandmitten in lokalen Koordinaten: Normale nach aussen, Laufrichtung entlang der Wand
		struct FWall { FVector2D Outward, Along; float Half, Depth; };
		const FWall Walls[] = {
			{ FVector2D(1.f, 0.f), FVector2D(0.f, 1.f), HalfExtent.Y, HalfExtent.X },
			{ FVector2D(-1.f, 0.f), FVector2D(0.f, 1.f), HalfExtent.Y, HalfExtent.X },
			{ FVector2D(0.f, 1.f), FVector2D(1.f, 0.f), HalfExtent.X, HalfExtent.Y },
			{ FVector2D(0.f, -1.f), FVector2D(1.f, 0.f), HalfExtent.X, HalfExtent.Y },
		};
		for (const FWall& Wall : Walls)
		{
			const int32 Samples = FMath::Max(1, FMath::FloorToInt32(2.f * Wall.Half / WallSpacing));
			for (int32 s = 0; s < Samples; ++s)
			{
				const float Along = -Wall.Half + (s + 0.5f) * (2.f * Wall.Half / Samples);
				const FVector2D Local = Wall.Outward * (Wall.Depth + WallOffset) + Wall.Along * Along;
				FMilCoverPoint& Point = Out.AddDefaulted_GetRef();
				Point.Location = Center + Rotation.RotateVector(FVector(Local.X, Local.Y, 0.f));
				Point.ProtectDirection = Rotation.RotateVector(FVector(-Wall.Outward.X, -Wall.Outward.Y, 0.f));
				Point.Height = Height;
				Point.Exposure = WallExposure;
				Point.Floor = 0;
				Point.FireArc = 0.f;
				Point.StructureIndex = StructureIndex;
			}
		}
	}

	void AppendStructurePoints(const UMilStructureDefinition& Definition, const FVector& Center, float YawDegrees,
		int32 StructureIndex, TArray<FMilCoverPoint>& Out)
	{
		for (const FMilStructureSlot& Slot : Definition.GetSlots())
		{
			Out.Add(PointForSlot(Slot, Center, YawDegrees, Definition.FloorHeight, StructureIndex));
		}
		// Wand nur, wo es eine gibt: Gebaeude und Feldbefestigungen mit Hoehe, nicht Bruecke, Furt oder Minenfeld
		if (Definition.Floors > 0 || Definition.bSolid || Definition.GetTotalHeight() >= 50.f)
		{
			AppendWallPoints(Center, YawDegrees, Definition.HalfExtent, Definition.GetTotalHeight(), StructureIndex, Out);
		}
	}
}
