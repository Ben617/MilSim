#include "MilUnitDefinition.h"

const FPrimaryAssetType UMilUnitDefinition::PrimaryAssetType(TEXT("MilUnitDefinition"));

FPrimaryAssetId UMilUnitDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}
