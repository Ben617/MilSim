#pragma once

#include "CoreMinimal.h"

// Fehlerkorrektur FK (docs/CONCEPT_FIX_CROSSINGS.md): Engstelle im Verband. Liegt auf dem Weg des Fuehrers (oberster
// Anker) eine Bruecke oder Furt, stellen sich die Folger kurz davor in Reihe an und queren nacheinander auf der Spur
// des Fuehrers; hinter der Ausfahrt kehren sie auf ihre Plaetze zurueck. Hier nur die reine Rechnung (testbar):
// Reihenfolge, Zahl der Reihen und der Platz in der Reihe.
namespace MilSim::Formation
{
	namespace Defile
	{
		constexpr float LookAhead = 3000.f;			// so weit vor der Einfahrt geht der Verband in Reihe (cm)
		constexpr float SampleStep = 200.f;			// Abtastung des Weges bei der Suche (cm)
		constexpr float Spacing = 300.f;			// Abstand in der Reihe, Soldaten (cm)
		constexpr float FileSpacing = 250.f;		// Abstand der Reihen nebeneinander (cm)
		constexpr int32 MaxFiles = 3;
		constexpr float PassedMargin = 300.f;		// hinter der Ausfahrt gilt eine Einheit nach dieser Strecke als hinueber
		constexpr float WalkSpeed = 100.f;			// fuer die Hoechstdauer (cm/s, vorsichtig)
		constexpr float ExtraSeconds = 60.f;		// Zuschlag auf die Hoechstdauer
		constexpr float RestartSeconds = 60.f;		// dieselbe Engstelle wird so lange nicht erneut erkannt
		constexpr float FunnelDistance = 1500.f;	// ab hier vor der Einfahrt laufen die Reihen auf die Achse der Engstelle zu
		constexpr float EdgeMargin = 60.f;			// Abstand zum Rand der Querung (cm)
		constexpr float RampMargin = 400.f;			// Uebergang Deck - Gelaende hinter den Enden einer Querung (cm)
	}

	// Engstelle in Weltkoordinaten: Einfahrt und Ausfahrt auf der Mittellinie, Richtung von der Einfahrt zur Ausfahrt
	struct FDefile
	{
		FVector Entry = FVector::ZeroVector;
		FVector Exit = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;	// Einheitsvektor (2D)
		float Width = 0.f;							// nutzbare Breite (cm)

		// Aus einer Querung (Mitte, Laengsachse als Drehung, halbe Ausdehnung X laengs / Y quer) und der Laufrichtung
		MILSIMCORE_API static FDefile FromCrossing(const FVector& Center, float YawDegrees, const FVector2D& HalfExtent, const FVector& TravelDirection);

		float Length() const { return FVector::Dist2D(Entry, Exit); }
		// Strecke vor der Einfahrt (> 0 = noch davor)
		float DistanceBeforeEntry(const FVector& Location) const { return static_cast<float>(FVector::DotProduct(Entry - Location, Direction)); }
		// Hinter der Ausfahrt um mindestens Margin?
		bool HasPassed(const FVector& Location, float Margin = Defile::PassedMargin) const
		{
			return FVector::DotProduct(Location - Exit, Direction) > Margin;
		}
	};

	struct FDefilePlan
	{
		TArray<int32> Order;		// Indizes der Folger in Reihenfolge der Querung (0 = gleich hinter dem Fuehrer)
		TArray<int32> QueueOf;		// je Folger sein Platz in der Reihenfolge (Umkehrung von Order)
		int32 Files = 1;			// Reihen nebeneinander
		float Spacing = Defile::Spacing;
		float FileSpacing = Defile::FileSpacing;

		int32 Rows() const { return Files > 0 ? FMath::DivideAndRoundUp(Order.Num(), Files) : 0; }
	};

	// Reihenfolge: Wer der Einfahrt am naechsten ist, geht zuerst; bei gleichem Abstand der naeher an der Mittellinie,
	// dann der kleinere Index (reproduzierbar). Reihen nebeneinander nach der Breite (hoechstens MaxFiles).
	MILSIMCORE_API FDefilePlan PlanDefileCrossing(TConstArrayView<FVector> Positions, const FDefile& Defile,
		float Spacing = Defile::Spacing, float FileSpacing = Defile::FileSpacing);

	// Platz in der Reihe relativ zum Fuehrer auf seiner Spur (X vorn, Y rechts, wie TrailSlot): Platz Queue liegt in
	// Reihe Queue / Files + 1 hinter dem Fuehrer, die Reihen nebeneinander um die Spur zentriert.
	MILSIMCORE_API FVector2D DefileOffset(const FDefilePlan& Plan, int32 Queue);

	// Platz aus der Spur des Fuehrers auf die Achse der Engstelle fuehren: Der Fuehrer laeuft seinen Navmesh-Weg (auf
	// einer Bruecke oft schraeg nah am Rand); die Reihen sollen auf der Bruecke mittig liegen. Ab FunnelDistance vor der
	// Einfahrt gleitend, auf der Engstelle ganz; dahinter unveraendert. Lateral = Versatz der Reihe (DefileOffset.Y).
	MILSIMCORE_API FVector FunnelToDefile(const FDefile& Defile, const FVector& TrailSlot, float Lateral);

	// Hoechstdauer der Querung (s): Laenge der Reihe, der Engstelle und des Anlaufs bei vorsichtigem Schritt plus Zuschlag
	MILSIMCORE_API float DefileTimeoutSeconds(const FDefilePlan& Plan, const FDefile& Defile);
}
