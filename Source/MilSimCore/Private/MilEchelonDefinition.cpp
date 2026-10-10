#include "MilEchelonDefinition.h"
#include "MilSimLog.h"

const FPrimaryAssetType UMilEchelonDefinition::PrimaryAssetType(TEXT("MilEchelonDefinition"));

FPrimaryAssetId UMilEchelonDefinition::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

FMilEchelonRules UMilEchelonDefinition::BuildRules(TConstArrayView<const UMilEchelonDefinition*> Definitions)
{
	FMilEchelonRules Rules;
	for (const UMilEchelonDefinition* Definition : Definitions)
	{
		if (!Definition || !Definition->EchelonTag.IsValid())
		{
			continue;
		}
		if (Rules.AllowedChildren.Contains(Definition->EchelonTag))
		{
			UE_LOG(LogMilSimOrg, Warning, TEXT("Ebene %s mehrfach definiert (%s), Eintraege werden zusammengefuehrt."),
				*Definition->EchelonTag.ToString(), *Definition->GetName());
		}
		Rules.AllowedChildren.FindOrAdd(Definition->EchelonTag).AppendTags(Definition->AllowedChildEchelons);
	}
	return Rules;
}
