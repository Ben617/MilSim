#include "MilPosture.h"
#include "MilUnitDefinition.h"

namespace MilSim::Posture
{
	FMilPostureModifiers FindModifiers(const FMilUnitStats& Stats, const FGameplayTag& Posture)
	{
		for (const FMilPostureModifiers& Modifiers : Stats.Postures)
		{
			if (Modifiers.Posture == Posture)
			{
				return Modifiers;
			}
		}
		FMilPostureModifiers Neutral;
		Neutral.Posture = Posture;
		return Neutral;
	}

	FMilUnitPosture MakeInitial(const FGameplayTag& Posture)
	{
		FMilUnitPosture State;
		State.Current = Posture;
		State.Target = Posture;
		return State;
	}

	bool Request(FMilUnitPosture& State, const FGameplayTag& Target, const FMilUnitStats& Stats)
	{
		if (!Target.IsValid() || State.Target == Target)
		{
			return false;
		}
		State.Target = Target;
		if (State.Current == Target)
		{
			// Wechsel zurueck zur Ausgangshaltung abbrechen
			State.TransitionRemaining = 0.f;
			return true;
		}
		State.TransitionRemaining = FMath::Max(UE_KINDA_SMALL_NUMBER, FindModifiers(Stats, Target).TransitionSeconds);
		return true;
	}

	bool Tick(FMilUnitPosture& State, float DeltaSeconds)
	{
		if (!State.IsTransitioning())
		{
			return false;
		}
		State.TransitionRemaining -= DeltaSeconds;
		// Toleranz gegen Gleitkomma-Reste (z. B. 1,2 - 1,0 - 0,2 > 0)
		if (State.TransitionRemaining > UE_KINDA_SMALL_NUMBER)
		{
			return false;
		}
		State.TransitionRemaining = 0.f;
		State.Current = State.Target;
		return true;
	}

	float SpeedFactor(const FMilUnitPosture& State, const FMilUnitStats& Stats)
	{
		return State.IsTransitioning() ? 0.f : FindModifiers(Stats, State.Current).SpeedFactor;
	}

	void ComputeSpeedFactors(TConstArrayView<FMilUnitPosture> Postures, TConstArrayView<FMilUnitStats> Stats, TArray<float>& OutFactors)
	{
		check(Postures.Num() == Stats.Num());
		OutFactors.SetNumUninitialized(Postures.Num());
		for (int32 i = 0; i < Postures.Num(); ++i)
		{
			OutFactors[i] = SpeedFactor(Postures[i], Stats[i]);
		}
	}
}
