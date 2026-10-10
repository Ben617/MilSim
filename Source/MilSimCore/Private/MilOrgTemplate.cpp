#include "MilOrgTemplate.h"

const FPrimaryAssetType UMilOrgTemplate::PrimaryAssetType(TEXT("MilOrgTemplate"));

FPrimaryAssetId UMilOrgTemplate::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}
