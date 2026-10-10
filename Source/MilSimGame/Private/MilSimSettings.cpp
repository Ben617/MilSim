#include "MilSimSettings.h"

UMilSimSettings::UMilSimSettings()
{
	SectionName = TEXT("MilSim");
}

FLinearColor UMilSimSettings::GetFactionColor(const FGameplayTag& Faction) const
{
	const FLinearColor* Color = FactionColors.Find(Faction);
	return Color ? *Color : UnknownFactionColor;
}
