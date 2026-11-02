#include "MilTacticalProfile.h"
#include "MilGameplayTags.h"
#include "MilCommandTypes.h"
#include "MilOrgAI.h"

const FPrimaryAssetType UMilTacticalProfile::PrimaryAssetType = TEXT("MilTacticalProfile");

FPrimaryAssetId UMilTacticalProfile::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}

namespace MilSim::Tactical
{
	EMilContactBehavior ContactBehaviorForMarch(EMilMarchType March)
	{
		switch (March)
		{
		case EMilMarchType::Combat:		return EMilContactBehavior::Attack;		// nimmt den Kampf an
		case EMilMarchType::Covered:	return EMilContactBehavior::Avoid;		// will nicht gefunden werden
		case EMilMarchType::Forced:		return EMilContactBehavior::Avoid;		// durch, nicht kaempfen
		default:						return EMilContactBehavior::Observe;	// in Deckung, beobachten, melden
		}
	}

	float SpeedFactor(EMilAggression Aggression)
	{
		// PLATZHALTER-Werte, im Spieltest zu pruefen: Der Unterschied soll spuerbar sein, ohne dass die
		// vorsichtige Einheit stehen bleibt.
		switch (Aggression)
		{
		case EMilAggression::Cautious:   return 0.8f;
		case EMilAggression::Aggressive: return 1.15f;
		default:                         return 1.f;
		}
	}

	float CoverSuppressionThreshold(EMilCoverPriority Priority)
	{
		// Grundwert des Deckungssystems ist 0,3 - darunter sucht heute niemand Deckung.
		switch (Priority)
		{
		case EMilCoverPriority::Low:      return 0.6f;
		case EMilCoverPriority::High:     return 0.15f;
		case EMilCoverPriority::VeryHigh: return 0.05f;
		default:                          return 0.3f;
		}
	}

	bool SeeksCoverWithoutContact(EMilCoverPriority Priority)
	{
		// Sehr hohe Prioritaet: Deckung schon, wenn Gefahr in der Naehe ist - ohne auf den ersten Schuss zu warten
		return Priority == EMilCoverPriority::VeryHigh;
	}

	float AbortLossFraction(EMilLossTolerance Tolerance)
	{
		switch (Tolerance)
		{
		case EMilLossTolerance::Low:  return 0.25f;
		case EMilLossTolerance::High: return 0.8f;
		default:                      return 0.5f;
		}
	}

	FGameplayTag ROEFor(EMilFireDiscipline Discipline)
	{
		switch (Discipline)
		{
		case EMilFireDiscipline::HoldFire: return MilSimTags::ROE_HoldFire;
		case EMilFireDiscipline::Aimed:    return MilSimTags::ROE_Aimed;	// UT-M6
		default:                           return MilSimTags::ROE_FireAtWill;
		}
	}

	void ApplyToOrgAI(const UMilTacticalProfile& Profile, FMilOrgAIParams& Params)
	{
		// Aggressivitaet: Wie viel Ueberlegenheit braucht der Verband, bevor er angreift, und wie lange bleibt
		// er im Gefecht, bevor er sich loest?
		switch (Profile.Aggression)
		{
		case EMilAggression::Cautious:
			Params.AttackStrengthRatio = 3.f;
			Params.DisengageSeconds = FMath::Max(2.f, Params.DisengageSeconds * 0.6f);
			break;
		case EMilAggression::Aggressive:
			Params.AttackStrengthRatio = 1.2f;
			Params.DisengageSeconds *= 1.5f;
			break;
		default:
			break;
		}

		// Verlusttoleranz: ab welchem Anteil Verluste der Verband ausweicht
		Params.WithdrawLossFraction = AbortLossFraction(Profile.LossTolerance);

		// Munitionserhalt: Wer sparsam ist, loest sich schon bei mehr Restmunition; wer klotzt, kaempft weiter
		switch (Profile.AmmoDiscipline)
		{
		case EMilAmmoDiscipline::Sparing: Params.WithdrawAmmoFraction = 0.3f; break;
		case EMilAmmoDiscipline::Heavy:   Params.WithdrawAmmoFraction = 0.05f; break;
		default:                          Params.WithdrawAmmoFraction = 0.15f; break;
		}

		// Kontaktverhalten: Nur wer angreifen soll, greift von sich aus an. Wer meidet, weicht frueh aus.
		// Das Profil darf nur **einschraenken**: Verbietet das Szenario den Angriff, bleibt es dabei - sonst
		// setzte sich ein Profil ueber den Rahmen hinweg, den die Lage vorgibt.
		Params.bCanAttack &= Profile.ContactBehavior == EMilContactBehavior::Attack;
		if (Profile.ContactBehavior == EMilContactBehavior::Avoid)
		{
			Params.WithdrawLossFraction = FMath::Min(Params.WithdrawLossFraction, 0.1f);
		}

		// Eigenstaendigkeit: Ein streng befehlsgebundener Verband entscheidet traeger und fordert keine
		// Feuerunterstuetzung von sich aus an; ein selbststaendiger entscheidet haeufiger.
		switch (Profile.Autonomy)
		{
		case EMilAutonomy::Strict:
			Params.DecisionInterval *= 2.f;
			Params.bRequestFireSupport = false;
			break;
		case EMilAutonomy::Independent:
			Params.DecisionInterval = FMath::Max(0.25f, Params.DecisionInterval * 0.5f);
			break;
		default:
			break;
		}
	}

	float FormationTolerance(EMilFormationDiscipline Discipline)
	{
		// Grundwert der Bewegung ist 30 cm.
		switch (Discipline)
		{
		case EMilFormationDiscipline::Loose:  return 120.f;
		case EMilFormationDiscipline::Strict: return 15.f;
		default:                              return 30.f;
		}
	}

	float VariantSpeedFactor(EMilAttackVariant Variant, bool& bOutOverridesProfile)
	{
		// Nur die vorsichtige Variante sagt etwas ueber das Tempo; die anderen lassen dem Profil den Vortritt.
		bOutOverridesProfile = Variant == EMilAttackVariant::Cautious;
		return Variant == EMilAttackVariant::Cautious ? 0.75f : 1.f;
	}

	float VariantFrontageFactor(EMilAttackVariant Variant)
	{
		switch (Variant)
		{
		case EMilAttackVariant::Wide:    return 1.6f;
		case EMilAttackVariant::Focused: return 0.55f;	// schmale Front = Kraefte konzentriert; der seitliche
														// Schwerpunkt (links/rechts) kommt mit UT-M7
		default:                         return 1.f;
		}
	}

	FGameplayTag VariantFollowUpCommand(EMilAttackVariant Variant)
	{
		switch (Variant)
		{
		case EMilAttackVariant::AndHold: return MilSimTags::Command_Defend;
		case EMilAttackVariant::ToLine:  return MilSimTags::Command_Hold;
		default:                         return FGameplayTag();
		}
	}
}
