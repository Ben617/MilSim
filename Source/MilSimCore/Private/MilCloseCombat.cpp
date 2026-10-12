#include "MilCloseCombat.h"

namespace MilSim::CloseCombat
{
	EMilHitZone RollHitZone(int32 PostureIndex, bool bFragment, FRandomStream& Random)
	{
		// Anteile Kopf / Rumpf (Rest Gliedmassen)
		static const float Head[] = { 0.12f, 0.15f, 0.30f };
		static const float Torso[] = { 0.48f, 0.45f, 0.40f };
		const int32 P = FMath::Clamp(PostureIndex, 0, 2);
		const float HeadShare = bFragment ? 0.10f : Head[P];
		const float TorsoShare = bFragment ? 0.60f : Torso[P];
		const float Roll = Random.FRand();
		return Roll < HeadShare ? EMilHitZone::Head : Roll < HeadShare + TorsoShare ? EMilHitZone::Torso : EMilHitZone::Limbs;
	}

	float ProtectedDamage(const FMilHitZoneParams& Params, EMilHitZone Zone, float Damage, float Penetration, float Helmet, float Vest)
	{
		if (!Params.bEnabled)
		{
			return Damage;
		}
		const float ZoneFactor = Zone == EMilHitZone::Head ? Params.HeadFactor : Zone == EMilHitZone::Torso ? Params.TorsoFactor : Params.LimbsFactor;
		const float Protection = Zone == EMilHitZone::Head ? Helmet : Zone == EMilHitZone::Torso ? Vest : 0.f;
		float Factor = ZoneFactor;
		if (Protection > 0.f)
		{
			Factor *= Penetration < Protection ? Params.BlockedFactor : 1.f - Params.PenetratedReduction;
		}
		return Damage * Factor;
	}

	float GrenadeDamage(const FMilGrenadeParams& Params, float Distance, bool bCovered, bool bProne)
	{
		if (Distance > Params.FragRadius)
		{
			return 0.f;
		}
		float Factor = 1.f;
		if (Distance > Params.LethalRadius)
		{
			Factor = 1.f - (Distance - Params.LethalRadius) / FMath::Max(1.f, Params.FragRadius - Params.LethalRadius);
		}
		Factor *= bCovered ? Params.CoverFactor : 1.f;
		Factor *= bProne ? Params.ProneFactor : 1.f;
		return Params.Damage * FMath::Clamp(Factor, 0.f, 1.f);
	}

	float GrenadeSuppression(const FMilGrenadeParams& Params, float Distance)
	{
		return Distance > Params.FragRadius ? 0.f : Params.Suppression * (1.f - Distance / FMath::Max(1.f, Params.FragRadius) * 0.5f);
	}

	float Strength(float Skill, float Morale, float Suppression, float PostureFactor)
	{
		return FMath::Max(0.01f, Skill * FMath::Clamp(Morale, 0.1f, 1.f) * (1.f - 0.5f * FMath::Clamp(Suppression, 0.f, 1.f)) * PostureFactor);
	}

	float AttackerStrength(const FMilCloseCombatParams& Params, float BaseStrength, bool bFlank, int32 Attackers)
	{
		return BaseStrength * (bFlank ? Params.FlankBonus : 1.f) * (1.f + Params.OutnumberBonus * FMath::Max(0, Attackers - 1));
	}

	bool IsFlank(const FMilCloseCombatParams& Params, float DefenderYaw, const FVector& DefenderLocation, const FVector& AttackerLocation)
	{
		const FVector ToAttacker = (AttackerLocation - DefenderLocation) * FVector(1.f, 1.f, 0.f);
		if (ToAttacker.IsNearlyZero())
		{
			return false;
		}
		return FMath::Abs(FMath::FindDeltaAngleDegrees(DefenderYaw, ToAttacker.Rotation().Yaw)) > Params.FlankAngle;
	}

	EMilCloseCombatOutcome Resolve(float Attacker, float Defender, FRandomStream& Random)
	{
		const float P = Attacker / FMath::Max(0.01f, Attacker + Defender);
		const float Roll = Random.FRand();
		if (Roll < 0.8f * P)
		{
			return EMilCloseCombatOutcome::DefenderDown;
		}
		if (Roll < P)
		{
			return EMilCloseCombatOutcome::BothWounded;
		}
		return Roll < P + 0.5f * (1.f - P) ? EMilCloseCombatOutcome::AttackerRepelled : EMilCloseCombatOutcome::AttackerDown;
	}
}
