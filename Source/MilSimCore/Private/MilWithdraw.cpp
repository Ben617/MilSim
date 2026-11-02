#include "MilWithdraw.h"

namespace MilSim::Withdraw
{
	float SpeedFactor(EMilWithdrawVariant Variant)
	{
		switch (Variant)
		{
		case EMilWithdrawVariant::Covered:			return 0.6f;	// langsam, in Deckung von Deckung zu Deckung
		case EMilWithdrawVariant::Fast:				return 1.f;
		case EMilWithdrawVariant::Shielded:			return 0.8f;
		case EMilWithdrawVariant::UnderPressure:	return 1.f;
		case EMilWithdrawVariant::Infiltrate:		return 0.7f;
		}
		return 1.f;
	}

	bool UsesCover(EMilWithdrawVariant Variant)
	{
		return Variant == EMilWithdrawVariant::Covered || Variant == EMilWithdrawVariant::Shielded
			|| Variant == EMilWithdrawVariant::Infiltrate;
	}

	float CoveringFraction(EMilWithdrawVariant Variant)
	{
		// Nur das gedeckte Ausweichen laesst einen Teil halten. Unter Druck haelt niemand - das ist der
		// Unterschied zwischen geordnetem Loesen und Weglaufen.
		return Variant == EMilWithdrawVariant::Shielded ? 0.5f : 0.f;
	}

	bool KeepsFormation(EMilWithdrawVariant Variant)
	{
		return Variant != EMilWithdrawVariant::UnderPressure && Variant != EMilWithdrawVariant::Infiltrate;
	}

	EMilWithdrawPattern PatternFor(EMilWithdrawVariant Variant, bool bHasRallyPoint)
	{
		if (Variant == EMilWithdrawVariant::Infiltrate)
		{
			// Durchsickern fuehrt auf einen Sammelpunkt, wenn es einen gibt - sonst laufen die Teile
			// auseinander und finden nicht wieder zusammen.
			return bHasRallyPoint ? EMilWithdrawPattern::Rally : EMilWithdrawPattern::OutsideFirst;
		}
		switch (Variant)
		{
		case EMilWithdrawVariant::Shielded:			return EMilWithdrawPattern::OutsideFirst;
		case EMilWithdrawVariant::Covered:			return EMilWithdrawPattern::Funnel;
		case EMilWithdrawVariant::UnderPressure:	return EMilWithdrawPattern::Pack;
		default:									return EMilWithdrawPattern::Pack;
		}
	}

	const TCHAR* VariantName(EMilWithdrawVariant Variant)
	{
		switch (Variant)
		{
		case EMilWithdrawVariant::Covered:			return TEXT("verdeckt");
		case EMilWithdrawVariant::Fast:				return TEXT("schnell");
		case EMilWithdrawVariant::Shielded:			return TEXT("gedeckt");
		case EMilWithdrawVariant::UnderPressure:	return TEXT("unter Druck");
		case EMilWithdrawVariant::Infiltrate:		return TEXT("durchsickern");
		}
		return TEXT("schnell");
	}

	const TCHAR* PatternName(EMilWithdrawPattern Pattern)
	{
		switch (Pattern)
		{
		case EMilWithdrawPattern::Funnel:		return TEXT("Trichter");
		case EMilWithdrawPattern::OutsideFirst:	return TEXT("aussen zuerst");
		case EMilWithdrawPattern::Pack:			return TEXT("Rudel");
		case EMilWithdrawPattern::Rally:		return TEXT("sammeln");
		}
		return TEXT("Rudel");
	}

	void PlanWithdraw(TConstArrayView<float> LateralOrder, EMilWithdrawVariant Variant,
		EMilWithdrawPattern Pattern, float SpreadCm, TArray<FMilWithdrawStep>& OutSteps)
	{
		OutSteps.Reset();
		const int32 Count = LateralOrder.Num();
		if (Count <= 0)
		{
			return;
		}
		// Breiteste Lage der Reihe: Daran messen sich "aussen" und "Mitte"
		float Widest = 0.f;
		for (const float Lateral : LateralOrder)
		{
			Widest = FMath::Max(Widest, FMath::Abs(Lateral));
		}

		// Reihenfolge der Abgaenge: eine Rangzahl je Soldat, kleiner geht zuerst
		TArray<int32> Order;
		Order.Reserve(Count);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Order.Add(Index);
		}
		switch (Pattern)
		{
		case EMilWithdrawPattern::OutsideFirst:
			// Aussen zuerst: wer weit von der Mitte steht, loest sich zuerst - die Mitte haelt am laengsten
			Order.StableSort([&LateralOrder](int32 A, int32 B)
			{
				return FMath::Abs(LateralOrder[A]) > FMath::Abs(LateralOrder[B]);
			});
			break;
		case EMilWithdrawPattern::Funnel:
			// Trichter: die Mitte zuerst, die Flanken ziehen hinterher und laufen zusammen
			Order.StableSort([&LateralOrder](int32 A, int32 B)
			{
				return FMath::Abs(LateralOrder[A]) < FMath::Abs(LateralOrder[B]);
			});
			break;
		default:
			break;	// Rudel und Sammeln: alle zugleich, Reihenfolge bleibt
		}

		const float Covering = CoveringFraction(Variant);
		const int32 Covers = FMath::RoundToInt(Count * Covering);
		const bool bStaggered = Pattern == EMilWithdrawPattern::OutsideFirst || Pattern == EMilWithdrawPattern::Funnel;

		OutSteps.SetNum(Count);
		for (int32 Rank = 0; Rank < Count; ++Rank)
		{
			const int32 Member = Order[Rank];
			FMilWithdrawStep& Step = OutSteps[Member];
			Step.Member = Member;
			// Die letzten Raenge geben Feuerschutz: Sie gehen erst, wenn die anderen durch sind.
			Step.bCovers = Covers > 0 && Rank >= Count - Covers;
			Step.DelaySeconds = Step.bCovers ? CoveringSeconds
				: bStaggered ? Rank * StaggerSeconds : 0.f;
			switch (Pattern)
			{
			case EMilWithdrawPattern::Funnel:
				// zur Mitte hin: der Querversatz schrumpft auf ein Viertel
				Step.LateralOffsetCm = LateralOrder[Member] * 0.25f;
				break;
			case EMilWithdrawPattern::Rally:
				Step.LateralOffsetCm = 0.f;	// alle auf den Sammelpunkt
				break;
			case EMilWithdrawPattern::OutsideFirst:
				// auseinander: die Wege spreizen sich auf die vorgegebene Breite
				Step.LateralOffsetCm = Widest > 0.f && SpreadCm > 0.f
					? LateralOrder[Member] / Widest * SpreadCm * 0.5f : LateralOrder[Member];
				break;
			default:
				Step.LateralOffsetCm = LateralOrder[Member];	// Rudel: Reihe bleibt, wie sie ist
				break;
			}
		}
	}
}
