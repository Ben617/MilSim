#include "MilFormationDefinition.h"

const FPrimaryAssetType UMilFormationDefinition::PrimaryAssetType(TEXT("MilFormationDefinition"));

FPrimaryAssetId UMilFormationDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}
