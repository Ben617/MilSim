#include "MilSettlement.h"

namespace MilSim::Settlement
{
	FTransform EntryTransform(const FVector& Origin, float BlockYaw, const FVector2D& Offset, float EntryYaw)
	{
		const FVector Location = Origin + FRotator(0.f, BlockYaw, 0.f).RotateVector(FVector(Offset.X, Offset.Y, 0.f));
		return FTransform(FRotator(0.f, FRotator::NormalizeAxis(BlockYaw + EntryYaw), 0.f), Location);
	}
}
