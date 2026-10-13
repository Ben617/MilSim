#pragma once

#include "CoreMinimal.h"

// Kurvenlaufen nach dem Nachfolgerprinzip (Kapitel Korrekturen, K-M1): Jeder laufende Anker legt eine Spur ab; die Plaetze
// seiner Folger liegen in Bewegung auf dieser Spur (Tiefe = Strecke hinter dem Anker), quer zur Spurrichtung an dieser
// Stelle versetzt. So biegt jedes Element dort ab, wo der Vordermann abgebogen ist.
namespace MilSim::Formation
{
	struct MILSIMCORE_API FTrail
	{
		static constexpr float Spacing = 100.f;		// Abstand der Spurpunkte (cm)
		static constexpr int32 MaxPoints = 200;		// Spurlaenge hoechstens ~200 m
		static constexpr float SeedLength = 6000.f;	// beim Losgehen gerade nach hinten vorbelegt (60 m)

		TArray<FVector> Points;		// aelteste zuerst
		TArray<float> Distances;	// Strecke je Punkt (aufsteigend)
		// Je Schritt (UpdateStraightness): Spur ueber StraightLength gerade -> Plaetze mit der einfachen Formel (Leistung)
		bool bStraight = true;
		float HeadingYaw = 0.f;
		static constexpr float StraightLength = 8000.f;

		// Prueft, ob die Spur hinter Current ueber StraightLength gerade ist (Richtungen weichen < 10 Grad ab), und setzt die Laufrichtung
		void UpdateStraightness(const FVector& Current);

		bool IsEmpty() const { return Points.IsEmpty(); }

		// Neu beginnen: gerade Spur hinter dem Anker (Blickrichtung Yaw) - beim Losgehen kein Sprung der Plaetze
		void Reset(const FVector& Location, float YawDegrees);

		// Punkt anhaengen, sobald der Anker mindestens Spacing vom letzten Punkt entfernt ist
		void Record(const FVector& Location);

		// Ort und Richtung (Einheitsvektor, Laufrichtung) Back cm hinter dem aktuellen Ort Current entlang der Spur;
		// hinter dem Spurende geradlinig verlaengert
		void Sample(const FVector& Current, float Back, FVector& OutLocation, FVector& OutDirection) const;

		// Ort Back cm hinter Current entlang der Spur (Binaersuche)
		FVector PointAt(const FVector& Current, float Back) const;
	};

	// Platz eines Folgers in Bewegung: Versatz (X vorn, Y rechts; Tiefe = -X) in Spur-Koordinaten.
	// Elemente vor dem Anker (X > 0) liegen geradlinig in Laufrichtung. Querversatz in engen Kurven auf der Innenseite
	// auf 80 % des Kurvenradius begrenzt (Innenflügel laeuft nicht rueckwaerts).
	MILSIMCORE_API FVector TrailSlot(const FTrail& Trail, const FVector& AnchorLocation, const FVector2D& Offset);
}
