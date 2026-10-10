#include "MilFormation.h"
#include "MilUnitStore.h"
#include "Algo/Sort.h"

namespace MilSim::Formation
{
	namespace
	{
		void FormationAxes(float YawDegrees, FVector& OutForward, FVector& OutRight)
		{
			const float YawRad = FMath::DegreesToRadians(YawDegrees);
			OutForward = FVector(FMath::Cos(YawRad), FMath::Sin(YawRad), 0.f);
			OutRight = FVector(-FMath::Sin(YawRad), FMath::Cos(YawRad), 0.f);
		}
	}

	FBlockLayout ComputeBlockLayout(int32 Count)
	{
		FBlockLayout Layout;
		if (Count <= 0)
		{
			return Layout;
		}
		Layout.Columns = FMath::Clamp(FMath::CeilToInt(FMath::Sqrt(2.f * Count)), 1, Count);
		Layout.Rows = FMath::DivideAndRoundUp(Count, Layout.Columns);
		return Layout;
	}

	void ComputeBlockSlots(int32 Count, const FVector& Center, float FacingYawDegrees, float Spacing, TArray<FVector>& OutSlots)
	{
		OutSlots.Reset(Count);
		if (Count <= 0)
		{
			return;
		}
		const FBlockLayout Layout = ComputeBlockLayout(Count);
		FVector Forward, Right;
		FormationAxes(FacingYawDegrees, Forward, Right);

		for (int32 Row = 0; Row < Layout.Rows; ++Row)
		{
			const int32 InRow = FMath::Min(Layout.Columns, Count - Row * Layout.Columns);
			const float ForwardOffset = ((Layout.Rows - 1) * 0.5f - Row) * Spacing;
			for (int32 Col = 0; Col < InRow; ++Col)
			{
				const float RightOffset = (Col - (InRow - 1) * 0.5f) * Spacing;
				OutSlots.Add(Center + Forward * ForwardOffset + Right * RightOffset);
			}
		}
	}

	void AssignUnitsToSlots(TConstArrayView<FMilUnitId> Units, TConstArrayView<FVector> UnitLocations,
		float FacingYawDegrees, int32 Columns, TArray<int32>& OutSlotIndexPerUnit)
	{
		const int32 Count = Units.Num();
		check(UnitLocations.Num() == Count);
		OutSlotIndexPerUnit.SetNumUninitialized(Count);
		if (Count == 0)
		{
			return;
		}
		Columns = FMath::Max(1, Columns);

		FVector Forward, Right;
		FormationAxes(FacingYawDegrees, Forward, Right);

		struct FEntry { int32 UnitIndex; float F; float R; uint32 Id; };
		TArray<FEntry> Entries;
		Entries.Reserve(Count);
		for (int32 i = 0; i < Count; ++i)
		{
			Entries.Add({ i, static_cast<float>(FVector::DotProduct(UnitLocations[i], Forward)), static_cast<float>(FVector::DotProduct(UnitLocations[i], Right)), Units[i].Value });
		}

		// Vorne zuerst
		Entries.Sort([](const FEntry& A, const FEntry& B) { return A.F != B.F ? A.F > B.F : A.Id < B.Id; });

		// In Zeilen aufteilen, innerhalb der Zeile links -> rechts; Platzreihenfolge entspricht ComputeBlockSlots
		for (int32 RowStart = 0; RowStart < Count; RowStart += Columns)
		{
			const int32 RowEnd = FMath::Min(RowStart + Columns, Count);
			TArrayView<FEntry> Row = MakeArrayView(Entries).Slice(RowStart, RowEnd - RowStart);
			Algo::Sort(Row, [](const FEntry& A, const FEntry& B) { return A.R != B.R ? A.R < B.R : A.Id < B.Id; });
			for (int32 k = 0; k < Row.Num(); ++k)
			{
				OutSlotIndexPerUnit[Row[k].UnitIndex] = RowStart + k;
			}
		}
	}

	FGroupMovePlan PlanGroupMove(const FMilUnitStore& Store, TConstArrayView<FMilUnitId> Units, const FVector& Target, float Spacing)
	{
		FGroupMovePlan Plan;
		TArray<FMilUnitId> ValidUnits;
		TArray<FVector> Locations;
		for (const FMilUnitId Unit : Units)
		{
			if (const FMilUnitTransform* Transform = Store.FindTransform(Unit))
			{
				ValidUnits.Add(Unit);
				Locations.Add(Transform->Location);
			}
		}
		if (ValidUnits.IsEmpty())
		{
			return Plan;
		}

		FVector Centroid = FVector::ZeroVector;
		for (const FVector& Location : Locations)
		{
			Centroid += Location;
		}
		Centroid /= Locations.Num();

		const FVector ToTarget = (Target - Centroid) * FVector(1.f, 1.f, 0.f);
		if (ToTarget.SizeSquared() > FMath::Square(1.f))
		{
			Plan.FacingYaw = ToTarget.Rotation().Yaw;
		}
		else
		{
			Plan.FacingYaw = Store.FindTransform(ValidUnits[0])->Yaw;
		}

		TArray<FVector> Slots;
		ComputeBlockSlots(ValidUnits.Num(), Target, Plan.FacingYaw, Spacing, Slots);
		TArray<int32> SlotIndex;
		AssignUnitsToSlots(ValidUnits, Locations, Plan.FacingYaw, ComputeBlockLayout(ValidUnits.Num()).Columns, SlotIndex);

		Plan.Goals.Reserve(ValidUnits.Num());
		for (int32 i = 0; i < ValidUnits.Num(); ++i)
		{
			Plan.Goals.Add({ ValidUnits[i], Slots[SlotIndex[i]] });
		}
		return Plan;
	}
}
