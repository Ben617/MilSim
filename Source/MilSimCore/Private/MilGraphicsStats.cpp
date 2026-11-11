#include "MilGraphicsStats.h"

namespace MilSim::Graphics
{
	FMilSeriesStats Summarize(TConstArrayView<double> Values)
	{
		FMilSeriesStats Stats;
		if (Values.IsEmpty())
		{
			return Stats;
		}
		TArray<double> Sorted(Values.GetData(), Values.Num());
		Sorted.Sort();
		double Sum = 0.0;
		for (const double Value : Sorted)
		{
			Sum += Value;
		}
		auto Percentile = [&Sorted](double Fraction)
		{
			const int32 Rank = FMath::Clamp(FMath::CeilToInt(Fraction * Sorted.Num()) - 1, 0, Sorted.Num() - 1);
			return Sorted[Rank];
		};
		Stats.Mean = Sum / Sorted.Num();
		Stats.P50 = Percentile(0.50);
		Stats.P95 = Percentile(0.95);
		Stats.P99 = Percentile(0.99);
		Stats.Max = Sorted.Last();
		return Stats;
	}

	FMilGraphicsSummary Summarize(TConstArrayView<FMilFrameSample> Samples)
	{
		FMilGraphicsSummary Summary;
		Summary.Frames = Samples.Num();
		TArray<double> Values;
		Values.Reserve(Samples.Num());
		auto Series = [&](TFunctionRef<double(const FMilFrameSample&)> Get)
		{
			Values.Reset();
			for (const FMilFrameSample& Sample : Samples)
			{
				Values.Add(Get(Sample));
			}
			return Summarize(Values);
		};
		Summary.Frame = Series([](const FMilFrameSample& S) { return static_cast<double>(S.FrameMs); });
		Summary.Game = Series([](const FMilFrameSample& S) { return static_cast<double>(S.GameMs); });
		Summary.Render = Series([](const FMilFrameSample& S) { return static_cast<double>(S.RenderMs); });
		Summary.Gpu = Series([](const FMilFrameSample& S) { return static_cast<double>(S.GpuMs); });
		Summary.DrawCalls = Series([](const FMilFrameSample& S) { return static_cast<double>(S.DrawCalls); });
		Summary.Triangles = Series([](const FMilFrameSample& S) { return static_cast<double>(S.Triangles); });
		Summary.FpsMean = Summary.Frame.Mean > 0.0 ? 1000.0 / Summary.Frame.Mean : 0.0;
		Summary.FpsP99 = Summary.Frame.P99 > 0.0 ? 1000.0 / Summary.Frame.P99 : 0.0;
		return Summary;
	}

	bool MeetsFrameBudget(const FMilGraphicsSummary& Summary, double TargetFps)
	{
		return Summary.Frames > 0 && TargetFps > 0.0 && Summary.Frame.P95 <= 1000.0 / TargetFps;
	}
}
