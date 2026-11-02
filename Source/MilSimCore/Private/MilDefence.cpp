#include "MilDefence.h"

namespace MilSim::Defence
{
	namespace
	{
		// Die Bauwerke der Stellung liegen als Data Assets vor; hier steht nur ihre Art. Wie im uebrigen
		// Code werden Bauwerkstags bei Bedarf angefordert, nicht fest deklariert.
		FGameplayTag StructureTag(const TCHAR* Name)
		{
			return FGameplayTag::RequestGameplayTag(FName(*FString::Printf(TEXT("MilSim.Structure.%s"), Name)), false);
		}
	}

	float VariantEngageRangeFactor(EMilDefenceVariant Variant)
	{
		switch (Variant)
		{
		case EMilDefenceVariant::Screen:	return 0.6f;	// beobachten, nicht binden
		case EMilDefenceVariant::Reverse:	return 0.35f;	// hinter der Kante: der Gegner kommt erst auf kurze Entfernung in Sicht
		case EMilDefenceVariant::Mobile:	return 0.8f;
		default:							return 1.f;
		}
	}

	bool VariantSwitchesPositions(EMilDefenceVariant Variant)
	{
		return Variant == EMilDefenceVariant::Mobile || Variant == EMilDefenceVariant::Screen;
	}

	EMilFortifyLevel VariantFortifyLevel(EMilDefenceVariant Variant)
	{
		switch (Variant)
		{
		case EMilDefenceVariant::StrongPoint:	return EMilFortifyLevel::Connected;
		case EMilDefenceVariant::Hold:			return EMilFortifyLevel::Foxhole;
		case EMilDefenceVariant::Reverse:		return EMilFortifyLevel::Foxhole;
		default:								return EMilFortifyLevel::Scrape;	// wer wechselt, graebt nicht tief
		}
	}

	bool VariantHoldsGround(EMilDefenceVariant Variant)
	{
		return Variant != EMilDefenceVariant::Screen;
	}

	float VariantSentryFraction(EMilDefenceVariant Variant)
	{
		switch (Variant)
		{
		case EMilDefenceVariant::Screen:		return 1.f;		// Sichern heisst beobachten, nicht graben
		case EMilDefenceVariant::StrongPoint:	return 0.25f;	// die Mehrheit baut aus
		default:								return 0.5f;
		}
	}

	const TCHAR* VariantName(EMilDefenceVariant Variant)
	{
		switch (Variant)
		{
		case EMilDefenceVariant::Hold:			return TEXT("Stellung halten");
		case EMilDefenceVariant::Mobile:		return TEXT("Wechselstellungen");
		case EMilDefenceVariant::Screen:		return TEXT("Sichern");
		case EMilDefenceVariant::StrongPoint:	return TEXT("Stuetzpunkt");
		case EMilDefenceVariant::Reverse:		return TEXT("Hinterhang");
		}
		return TEXT("Stellung halten");
	}

	EMilReleaseReason ShouldReleasePosition(const FMilHoldConditions& Conditions, EMilDefenceVariant Variant,
		float LossFraction, float HeldSeconds, float EnemyRatio)
	{
		// Der Stuetzpunkt ist der Auftrag, nicht die Einheit: Er weicht nicht, weil der Gegner stark ist.
		// Verluste und Zeit gelten weiter - sonst waere er nicht aufgebbar.
		const bool bYieldsToStrength = Variant != EMilDefenceVariant::StrongPoint;
		if (Conditions.ReleaseLossFraction > 0.f && LossFraction >= Conditions.ReleaseLossFraction)
		{
			return EMilReleaseReason::Losses;
		}
		if (Conditions.HoldSeconds > 0.f && HeldSeconds >= Conditions.HoldSeconds)
		{
			return EMilReleaseReason::TimeElapsed;
		}
		if (bYieldsToStrength && Conditions.ReleaseEnemyRatio > 0.f && EnemyRatio >= Conditions.ReleaseEnemyRatio)
		{
			return EMilReleaseReason::Overmatched;
		}
		// Sichern haelt den Raum, nicht den Punkt: Es weicht schon bei klarer Ueberlegenheit, auch ohne Vorgabe.
		if (Variant == EMilDefenceVariant::Screen && EnemyRatio >= 2.f)
		{
			return EMilReleaseReason::Overmatched;
		}
		return EMilReleaseReason::None;
	}

	bool MayPursue(const FMilHoldConditions& Conditions, EMilDefenceVariant Variant)
	{
		// Nachstossen gibt die Stellung auf. Wer den Punkt haelt, darf das nur auf ausdrueckliche Erlaubnis;
		// wer sichert, braucht sie nicht - er folgt dem Gegner ohnehin beobachtend.
		return Conditions.bAllowPursuit || !VariantHoldsGround(Variant);
	}

	const TCHAR* ReleaseReasonName(EMilReleaseReason Reason)
	{
		switch (Reason)
		{
		case EMilReleaseReason::Losses:		return TEXT("Verlustgrenze");
		case EMilReleaseReason::TimeElapsed:	return TEXT("Haltezeit abgelaufen");
		case EMilReleaseReason::Overmatched:	return TEXT("Gegner zu stark");
		default:							return TEXT("-");
		}
	}

	bool NextDelayLine(TConstArrayView<FVector2D> Lines, const FVector2D& At, const FVector2D& Forward,
		FVector2D& OutNext)
	{
		const FVector2D Direction = Forward.IsNearlyZero() ? FVector2D(1.f, 0.f) : Forward.GetSafeNormal();
		// "Dahinter" heisst: in Richtung -Forward, also mit kleinerer Projektion als die eigene Lage.
		// Gesucht ist die naechstgelegene solche Linie, nicht die hinterste.
		const float Here = FVector2D::DotProduct(At, Direction);
		bool bFound = false;
		float Best = 0.f;
		for (const FVector2D& Line : Lines)
		{
			const float There = FVector2D::DotProduct(Line, Direction);
			if (There >= Here - 1.f)
			{
				continue;	// vor uns oder auf unserer Hoehe
			}
			if (!bFound || There > Best)
			{
				Best = There;
				OutNext = Line;
				bFound = true;
			}
		}
		return bFound;
	}

	float LevelWorkFactor(EMilFortifyLevel Level)
	{
		switch (Level)
		{
		case EMilFortifyLevel::Scrape:		return 0.35f;
		case EMilFortifyLevel::Foxhole:		return 1.f;
		case EMilFortifyLevel::Connected:	return 1.f;	// die Graeben kommen als eigene Bauwerke hinzu
		}
		return 1.f;
	}

	void PlanGroupPosition(TConstArrayView<EMilPositionRole> Members, EMilFortifyLevel Level,
		float FrontageCm, TArray<FMilPlannedWork>& OutWorks)
	{
		OutWorks.Reset();
		if (Members.IsEmpty())
		{
			return;
		}
		// Die Linie steht quer zur Front (X vorn): Die Soldaten verteilen sich auf Y. Der Fuehrer zaehlt nicht
		// zur Linie, er liegt dahinter - sonst klafft in der Mitte eine Luecke.
		int32 InLine = 0, Leaders = 0;
		for (const EMilPositionRole Role : Members)
		{
			InLine += Role == EMilPositionRole::Leader ? 0 : 1;
			Leaders += Role == EMilPositionRole::Leader ? 1 : 0;
		}
		const float Spacing = InLine > 1 && FrontageCm > 0.f
			? FMath::Max(400.f, FrontageCm / (InLine - 1))
			: HoleSpacingCm;
		const float Width = Spacing * FMath::Max(0, InLine - 1);

		int32 Place = 0, LeaderPlace = 0;
		for (int32 Index = 0; Index < Members.Num(); ++Index)
		{
			FMilPlannedWork Work;
			Work.ForMember = Index;
			switch (Members[Index])
			{
			case EMilPositionRole::Leader:
				// hinter der Mitte: beobachten und fuehren, ohne im ersten Feuerschlag zu liegen. Eine Gruppe
				// hat mehrere Fuehrer (Gruppenfuehrer und Truppfuehrer) - sie stehen nebeneinander, nicht
				// uebereinander (Test MilSim.Game.Integration.GroupPosition: drei Fuehrer auf einem Platz).
				Work.Offset = FVector2D(-LeaderDepthCm,
					(LeaderPlace - (Leaders - 1) * 0.5f) * HoleSpacingCm);
				++LeaderPlace;
				Work.StructureType = StructureTag(Level == EMilFortifyLevel::Connected ? TEXT("Dugout") : TEXT("Foxhole"));
				break;
			case EMilPositionRole::MachineGunner:
				// an die Flanke, Schussfeld schraeg nach aussen: so bestreicht das MG die ganze Front
				Work.Offset = FVector2D(-200.f, Place * Spacing - Width * 0.5f);
				Work.Yaw = Work.Offset.Y >= 0.f ? -30.f : 30.f;
				Work.StructureType = StructureTag(TEXT("MGNest"));
				++Place;
				break;
			case EMilPositionRole::AntiTank:
				Work.Offset = FVector2D(-100.f, Place * Spacing - Width * 0.5f);
				Work.Yaw = Work.Offset.Y >= 0.f ? -20.f : 20.f;
				Work.StructureType = StructureTag(TEXT("Foxhole"));
				++Place;
				break;
			default:
				Work.Offset = FVector2D(0.f, Place * Spacing - Width * 0.5f);
				Work.StructureType = StructureTag(Level == EMilFortifyLevel::Scrape ? TEXT("Sandbag") : TEXT("Foxhole"));
				++Place;
				break;
			}
			OutWorks.Add(Work);
		}

		if (Level != EMilFortifyLevel::Connected || InLine < 2)
		{
			return;
		}
		// Ausgebaut: Grabenabschnitte zwischen den Loechern. Sie gehoeren keinem Soldaten, daran arbeitet,
		// wer frei ist.
		for (int32 Step = 0; Step + 1 < InLine; ++Step)
		{
			FMilPlannedWork Trench;
			Trench.Offset = FVector2D(0.f, (Step + 0.5f) * Spacing - Width * 0.5f);
			Trench.Yaw = 90.f;	// Graben laengs der Linie
			Trench.StructureType = StructureTag(TEXT("Trench"));
			OutWorks.Add(Trench);
		}
	}
}
