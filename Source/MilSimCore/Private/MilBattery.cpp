#include "MilBattery.h"

namespace MilSim::Battery
{
	void PlanSalvo(int32 Tubes, int32 RoundsPerTube, const FMilBatteryParams& Params, float MinAdjust,
		TArray<FTubeOrder>& OutOrders)
	{
		OutOrders.Reset();
		if (Tubes <= 0 || RoundsPerTube <= 0)
		{
			return;
		}
		const int32 Used = Params.bEnabled ? FMath::Min(Tubes, FMath::Max(1, Params.MaxTubes)) : 1;
		for (int32 i = 0; i < Used; ++i)
		{
			FTubeOrder& Order = OutOrders.AddDefaulted_GetRef();
			Order.Tube = i;
			if (i == 0)
			{
				// Das naechste Rohr schiesst sich ein. Der Zuschlag faellt nur an, wenn wirklich eine Batterie
				// darauf wartet - mit einem einzigen Rohr bleibt der Auftrag so gross wie vorher.
				Order.Rounds = RoundsPerTube + (Used > 1 ? Params.SpotRounds : 0);
				Order.Delay = 0.f;
				Order.InitialAdjust = 1.f;
			}
			else
			{
				Order.Rounds = RoundsPerTube;
				Order.Delay = Params.SpotSeconds + (i - 1) * Params.SalvoSpacingSeconds;
				Order.InitialAdjust = FMath::Clamp(MinAdjust, 0.f, 1.f);
			}
		}
	}
}
