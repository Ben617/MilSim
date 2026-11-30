#include "MilLoadProgress.h"
#include "Misc/ScopeLock.h"

namespace MilSim::LoadProgress
{
	namespace
	{
		FCriticalSection& Lock()
		{
			static FCriticalSection Section;
			return Section;
		}
		int32 Depth = 0;
		float Fraction = 0.f;
		FText Text;
		TFunction<void(float, const FText&)> Listener;
	}

	void Begin()
	{
		FScopeLock Guard(&Lock());
		if (Depth++ == 0)
		{
			Fraction = 0.f;
			Text = FText::GetEmpty();
		}
	}

	void End()
	{
		FScopeLock Guard(&Lock());
		Depth = FMath::Max(0, Depth - 1);
	}

	bool IsActive()
	{
		FScopeLock Guard(&Lock());
		return Depth > 0;
	}

	void Report(float InFraction, const FText& InText)
	{
		TFunction<void(float, const FText&)> Call;
		float Now = 0.f;
		{
			FScopeLock Guard(&Lock());
			Fraction = FMath::Max(Fraction, FMath::Clamp(InFraction, 0.f, 1.f));
			Text = InText;
			Now = Fraction;
			Call = Listener;
		}
		if (Call)
		{
			Call(Now, InText);
		}
	}

	void ReportWithin(float From, float To, float Inner, const FText& InText)
	{
		Report(FMath::Lerp(From, To, FMath::Clamp(Inner, 0.f, 1.f)), InText);
	}

	void Get(float& OutFraction, FText& OutText)
	{
		FScopeLock Guard(&Lock());
		OutFraction = Fraction;
		OutText = Text;
	}

	void SetListener(TFunction<void(float, const FText&)> InListener)
	{
		FScopeLock Guard(&Lock());
		Listener = MoveTemp(InListener);
	}
}
