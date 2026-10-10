#include "MilWeaponDefinition.h"

const FPrimaryAssetType UMilWeaponDefinition::PrimaryAssetType(TEXT("MilWeaponDefinition"));

FPrimaryAssetId UMilWeaponDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}
