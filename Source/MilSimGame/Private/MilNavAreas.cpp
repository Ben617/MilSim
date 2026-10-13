#include "MilNavAreas.h"

UMilNavArea_VehicleBlocked::UMilNavArea_VehicleBlocked(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SupportedAgentsBits = 0x2; // nur Agent 1 (Vehicle)
	DrawColor = FColor(200, 60, 0);
}

UMilNavArea_Wire::UMilNavArea_Wire(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	DefaultCost = 25.f;
	FixedAreaEnteringCost = 2000.f;
	DrawColor = FColor(120, 120, 120);
}
