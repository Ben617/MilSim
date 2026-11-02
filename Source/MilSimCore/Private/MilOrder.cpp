#include "MilOrder.h"
#include "MilGameplayTags.h"

const TCHAR* LexToString(EMilOrderStatus Status)
{
	switch (Status)
	{
	case EMilOrderStatus::Pending: return TEXT("Pending");
	case EMilOrderStatus::Active: return TEXT("Active");
	case EMilOrderStatus::Succeeded: return TEXT("Succeeded");
	case EMilOrderStatus::Failed: return TEXT("Failed");
	case EMilOrderStatus::Aborted: return TEXT("Aborted");
	default: return TEXT("?");
	}
}

namespace MilSim::Orders
{
	FMilOrderTypeTraits GetTraits(const FGameplayTag& Type)
	{
		FMilOrderTypeTraits T;
		if (Type == MilSimTags::Command_Move)
		{
			T.bIsOrder = T.bMoves = true;
		}
		else if (Type == MilSimTags::Command_MoveFast)
		{
			T.bIsOrder = T.bMoves = T.bFast = true;
		}
		else if (Type == MilSimTags::Command_MoveSlow)
		{
			// Dritte Gangart (UT-M4): langsam und gedeckt. Gebueckt, damit der Soldat weniger zu sehen ist.
			T.bIsOrder = T.bMoves = T.bSlow = true;
			T.ArrivalPosture = MilSimTags::Posture_Kneeling;
		}
		else if (Type == MilSimTags::Command_Assault)
		{
			T.bIsOrder = T.bMoves = true;
			T.ROE = MilSimTags::ROE_FireAtWill;
			T.bFocusTargetUnit = true;
		}
		else if (Type == MilSimTags::Command_Defend)
		{
			T.bIsOrder = T.bMoves = T.bPersistent = true;
			T.ArrivalPosture = MilSimTags::Posture_Kneeling;
			T.ROE = MilSimTags::ROE_FireAtWill;
		}
		else if (Type == MilSimTags::Command_Delay)
		{
			// Verzoegern (D-M3): wie Verteidigen; das Ausweichen steuert die Befehlskette
			T.bIsOrder = T.bMoves = T.bPersistent = true;
			T.ArrivalPosture = MilSimTags::Posture_Kneeling;
			T.ROE = MilSimTags::ROE_FireAtWill;
		}
		else if (Type == MilSimTags::Command_Secure)
		{
			// Sichern (D-M3): Posten beziehen, liegend beobachten, Feuer frei
			T.bIsOrder = T.bMoves = T.bPersistent = true;
			T.ArrivalPosture = MilSimTags::Posture_Prone;
			T.ROE = MilSimTags::ROE_FireAtWill;
		}
		else if (Type == MilSimTags::Command_Assembly)
		{
			// Bereitstellen (D-M3): in den Verfuegungsraum, dort knien
			T.bIsOrder = T.bMoves = true;
			T.ArrivalPosture = MilSimTags::Posture_Kneeling;
		}
		else if (Type == MilSimTags::Command_Hold)
		{
			T.bIsOrder = T.bPersistent = T.bStopsMovement = true;
		}
		else if (Type == MilSimTags::Command_Observe)
		{
			T.bIsOrder = T.bPersistent = T.bStopsMovement = true;
			T.ArrivalPosture = MilSimTags::Posture_Prone;
			T.ROE = MilSimTags::ROE_HoldFire;
		}
		else if (Type == MilSimTags::Command_Withdraw)
		{
			T.bIsOrder = T.bMoves = T.bFast = true;
		}
		else if (Type == MilSimTags::Command_Suppress)
		{
			// Niederhalten (T-M2): anhalten, dauerhaft Feuer auf Einheit bzw. Ort (auch bei "Feuer halten")
			T.bIsOrder = T.bPersistent = T.bStopsMovement = true;
			T.bFocusTargetUnit = true;
		}
		else if (Type == MilSimTags::Command_Grenade || Type == MilSimTags::Command_Smoke || Type == MilSimTags::Command_CloseCombat || Type == MilSimTags::Command_Secondary)
		{
			// Handgranate / Nahkampf (N-M4/N-M5): sofort erfuellt, Wurf bzw. Ansturm laeuft im Kampfsystem
			T.bIsOrder = true;
		}
		else if (Type == MilSimTags::Command_Neutralize)
		{
			// Unterdruecken (T-M2): Feuerschlag; der Auftrag ist sofort erfuellt, das Feuer laeuft NeutralizeSeconds
			T.bIsOrder = T.bStopsMovement = true;
			T.bFocusTargetUnit = true;
		}
		return T;
	}

	FGameplayTag EvaluateAbort(const FMilOrderAbortConditions& Conditions, const FMilOrderProgress& Progress)
	{
		if (Conditions.MaxLossFraction < 1.f && Progress.InitialUnits > 0)
		{
			const float Losses = 1.f - static_cast<float>(Progress.ActiveUnits) / Progress.InitialUnits;
			if (Losses >= Conditions.MaxLossFraction - UE_KINDA_SMALL_NUMBER)
			{
				return MilSimTags::OrderResult_Losses;
			}
		}
		if (Conditions.TimeLimitSeconds > 0.f && Progress.ElapsedSeconds >= Conditions.TimeLimitSeconds - UE_KINDA_SMALL_NUMBER)
		{
			return MilSimTags::OrderResult_Timeout;
		}
		if (Conditions.MinAmmoFraction > 0.f && Progress.InitialRounds > 0
			&& static_cast<float>(Progress.Rounds) / Progress.InitialRounds < Conditions.MinAmmoFraction)
		{
			return MilSimTags::OrderResult_Ammo;
		}
		if (Conditions.MinMorale > 0.f && Progress.ActiveUnits > 0 && Progress.AverageMorale < Conditions.MinMorale)
		{
			return MilSimTags::OrderResult_Morale;
		}
		return FGameplayTag();
	}

	void ResolveFinalStatus(int32 Arrived, int32 Superseded, int32 Stopped, int32 Lost, EMilOrderStatus& OutStatus, FGameplayTag& OutResult)
	{
		if (Arrived > 0)
		{
			OutStatus = EMilOrderStatus::Succeeded;
			OutResult = MilSimTags::OrderResult_Completed;
		}
		else if (Lost > 0 && Superseded == 0 && Stopped == 0)
		{
			OutStatus = EMilOrderStatus::Failed;
			OutResult = MilSimTags::OrderResult_AllUnitsLost;
		}
		else if (Stopped >= Superseded)
		{
			OutStatus = EMilOrderStatus::Aborted;
			OutResult = MilSimTags::OrderResult_Stopped;
		}
		else
		{
			OutStatus = EMilOrderStatus::Aborted;
			OutResult = MilSimTags::OrderResult_Superseded;
		}
	}

	EMilOrderStatus RollUpStatus(TConstArrayView<EMilOrderStatus> Children)
	{
		bool bAnySucceeded = false;
		bool bAnyAborted = false;
		bool bAnyActive = false;
		for (const EMilOrderStatus Status : Children)
		{
			bAnySucceeded |= Status == EMilOrderStatus::Succeeded;
			bAnyAborted |= Status == EMilOrderStatus::Aborted;
			bAnyActive |= Status == EMilOrderStatus::Active || Status == EMilOrderStatus::Pending;
		}
		if (Children.IsEmpty() || bAnyActive)
		{
			return EMilOrderStatus::Active;
		}
		return bAnySucceeded ? EMilOrderStatus::Succeeded : (bAnyAborted ? EMilOrderStatus::Aborted : EMilOrderStatus::Failed);
	}

	const TCHAR* ResultText(const FGameplayTag& Result)
	{
		if (Result == MilSimTags::OrderResult_AllUnitsLost) { return TEXT("alle Einheiten ausgefallen"); }
		if (Result == MilSimTags::OrderResult_Losses) { return TEXT("Verlustgrenze erreicht"); }
		if (Result == MilSimTags::OrderResult_Timeout) { return TEXT("Zeit abgelaufen"); }
		if (Result == MilSimTags::OrderResult_Ammo) { return TEXT("Munition zu knapp"); }
		if (Result == MilSimTags::OrderResult_Morale) { return TEXT("Moral gebrochen"); }
		if (Result == MilSimTags::OrderResult_Stopped) { return TEXT("gestoppt"); }
		// Abgeloest (ein neuer Befehl) und erfuellt braucht der Spieler nicht als Grund: Das eine hat er
		// selbst getan, das andere ist kein Scheitern.
		return TEXT("");
	}
}
