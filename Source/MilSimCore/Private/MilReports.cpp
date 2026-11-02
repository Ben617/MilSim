#include "MilReports.h"

namespace MilSim::Reports
{
	EMilReportUrgency UrgencyOf(const EMilReportKind Kind)
	{
		switch (Kind)
		{
		// Der Spieler muss etwas tun: Sein Befehl ist nicht ausgeführt, oder der Verband steht fest.
		case EMilReportKind::OrderImpossible:
		case EMilReportKind::OrderFailed:
		case EMilReportKind::StrongResistance:
		case EMilReportKind::FlankThreat:
			return EMilReportUrgency::Urgent;
		// Der Spieler sollte hinsehen: Die Lage hat sich geändert, der Verband kommt aber zurecht.
		case EMilReportKind::HeavyFire:
		case EMilReportKind::Losses:
		case EMilReportKind::PositionChange:
		case EMilReportKind::Reserve:
		case EMilReportKind::LinkLost:
			return EMilReportUrgency::Important;
		// Feindkontakt läuft mit: In einem Gefecht ist er die Regel, nicht die Ausnahme. Das Warten auf
		// Nachzügler ebenso - es ist das, was ein Verband auf dem Marsch dauernd tut.
		case EMilReportKind::Contact:
		case EMilReportKind::Straggler:
		case EMilReportKind::Info:
		default:
			return EMilReportUrgency::Routine;
		}
	}

	float MinRepeatSeconds(const EMilReportKind Kind)
	{
		switch (Kind)
		{
		// Starkes Feuer und Kontakt halten an - sie würden sonst in jedem Takt gemeldet.
		case EMilReportKind::HeavyFire:
		case EMilReportKind::StrongResistance:
			return 60.f;
		case EMilReportKind::Contact:
		case EMilReportKind::FlankThreat:
		case EMilReportKind::LinkLost:
		case EMilReportKind::Straggler:
			return 30.f;
		case EMilReportKind::PositionChange:
			return 15.f;
		// Was einmal geschieht, braucht keine Sperre: ein abgelehnter Befehl, ein beendeter Auftrag, eine
		// erreichte Verluststufe. Eine Sperre würde hier die zweite echte Meldung verschlucken.
		case EMilReportKind::OrderImpossible:
		case EMilReportKind::OrderFailed:
		case EMilReportKind::Losses:
		case EMilReportKind::Reserve:
		case EMilReportKind::Info:
		default:
			return 0.f;
		}
	}

	bool ShouldReport(const EMilReportKind Kind, const double Now, const double LastTime)
	{
		if (LastTime < 0.0)
		{
			return true;
		}
		const float Gap = MinRepeatSeconds(Kind);
		return Gap <= 0.f || Now - LastTime >= Gap;
	}

	float DisplaySeconds(const EMilReportUrgency Urgency)
	{
		switch (Urgency)
		{
		case EMilReportUrgency::Urgent:
			return 30.f;
		case EMilReportUrgency::Important:
			return 20.f;
		case EMilReportUrgency::Routine:
		default:
			return 12.f;
		}
	}

	const TCHAR* KindName(const EMilReportKind Kind)
	{
		switch (Kind)
		{
		case EMilReportKind::Contact:			return TEXT("Feindkontakt");
		case EMilReportKind::FlankThreat:		return TEXT("Flanke");
		case EMilReportKind::HeavyFire:			return TEXT("starkes Feuer");
		case EMilReportKind::StrongResistance:	return TEXT("starker Widerstand");
		case EMilReportKind::Losses:			return TEXT("Verluste");
		case EMilReportKind::OrderImpossible:	return TEXT("nicht ausfuehrbar");
		case EMilReportKind::OrderFailed:		return TEXT("Auftrag gescheitert");
		case EMilReportKind::PositionChange:	return TEXT("Stellungswechsel");
		case EMilReportKind::Reserve:			return TEXT("Reserve");
		case EMilReportKind::LinkLost:			return TEXT("ohne Verbindung");
		case EMilReportKind::Straggler:			return TEXT("Nachzuegler");
		case EMilReportKind::Info:
		default:								return TEXT("Meldung");
		}
	}

	bool WaitsForStragglers(const EMilCohesion Cohesion, const int32 Lagging, const int32 Able)
	{
		if (Lagging <= 0 || Able <= 0)
		{
			return false;
		}
		switch (Cohesion)
		{
		case EMilCohesion::WaitForEach:
			return true;
		case EMilCohesion::WaitForGroup:
			return Lagging * 3 >= Able;
		case EMilCohesion::Continue:
		default:
			return false;
		}
	}

	float ThreatBearing(const float FacingDegrees, const FVector2D& Own, const FVector2D& Enemy)
	{
		const FVector2D To = Enemy - Own;
		if (To.IsNearlyZero())
		{
			return 0.f;
		}
		const float ToDegrees = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
		return FMath::Abs(FMath::FindDeltaAngleDegrees(FacingDegrees, ToDegrees));
	}

	bool IsFlankThreat(const float FacingDegrees, const FVector2D& Own, const FVector2D& Enemy)
	{
		if ((Enemy - Own).IsNearlyZero())
		{
			return false;
		}
		return ThreatBearing(FacingDegrees, Own, Enemy) >= FlankFromDegrees;
	}

	bool IsStrongResistance(const float EnemyRatio, const float LossFraction)
	{
		if (EnemyRatio < 0.f)
		{
			// Unbekannte Feindstärke: Nur die eigenen Verluste zählen. Eine Vermutung über den Gegner wäre
			// eine Meldung über etwas, das niemand gesehen hat.
			return LossFraction >= StrongResistanceLoss;
		}
		return EnemyRatio >= StrongResistanceRatio || LossFraction >= StrongResistanceLoss;
	}
}
