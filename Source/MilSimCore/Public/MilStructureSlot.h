#pragma once

#include "CoreMinimal.h"
#include "MilStructureSlot.generated.h"

// Art eines Platzes (Kapitel Strukturen, H-M1): Feldbefestigung offen; Gebaeude Fenster/Tuer/Dach (Sicht nach aussen) bzw. innen (verdeckt)
UENUM(BlueprintType)
enum class EMilSlotKind : uint8
{
	Open,		// Stellung im Gelaende (Graben, Schuetzenloch)
	Window,		// Fenster: Sicht und Feuer nach aussen im Schussfeld
	Door,		// Tuer/Eingang
	Roof,		// Dach: Rundumsicht
	Interior,	// innen: verdeckt, nicht beschiessbar (ausser Steilfeuer/Einsturz)
	Basement,	// Keller (S-M4): bester Schutz gegen Steilfeuer und Splitter, kein Schussfeld, Sammelplatz fuer Verwundete
};

// FW-M4: Wie ein Bauwerk an einen bestehenden Graben gesetzt wird (Bauvorschau rastet an der Grabenachse ein)
UENUM(BlueprintType)
enum class EMilTrenchAttach : uint8
{
	None,		// frei (kein Graben in der Naehe)
	Into,		// hinein: ersetzt die Grabenstuecke unter sich, der Graben fuehrt seitlich hinein
	Over,		// darueber: auf den Graben gesetzt, der Graben bleibt (Alt in der Vorschau)
	Front,		// davor: vor der Brustwehr, Verbindungsgraben vom Graben zum Eingang
	Rear,		// dahinter: hinter dem Graben, Eingang zum Graben (Unterstand), Verbindungsgraben
};

// Schutzfaktor des Geschosses gegen Steilfeuer und Splitter (S-M4): < 1 schuetzt besser als das Gebaeude im Mittel,
// > 1 schlechter. Keller sehr gut, Erdgeschoss wie bisher, Obergeschosse schlechter, Dach ohne Deckung.
MILSIMCORE_API float MilFloorProtectionFactor(EMilSlotKind Kind, int32 Floor, int32 Floors);

// Platz in einem Bauwerk (relativ zum Mittelpunkt, X vorn)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilStructureSlot
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot")
	FVector2D Offset = FVector2D::ZeroVector;

	// Blickrichtung relativ zum Bauwerk (Grad)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot")
	float Yaw = 0.f;

	// Geschoss (0 = Erdgeschoss; Dachplaetze liegen auf Floors) und Art (H-M1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot", meta = (ClampMin = "0"))
	int32 Floor = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot")
	EMilSlotKind Kind = EMilSlotKind::Open;

	// Schussfeld (S-M2): halber Oeffnungswinkel in Grad um Yaw. 0 = unbegrenzt (Dach, offene Stellung).
	// Ein Schuetze am Fenster sieht und schiesst nur in diesem Sektor - seitlich sperrt die Wand.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Slot", meta = (ClampMin = "0", ClampMax = "180"))
	float FireArc = 0.f;

	// Standard-Schussfeld der Platzart, wenn nichts eingetragen ist
	float EffectiveFireArc() const
	{
		if (FireArc > 0.f)
		{
			return FireArc;
		}
		return Kind == EMilSlotKind::Window ? 55.f : Kind == EMilSlotKind::Door ? 45.f : 0.f;
	}
};
