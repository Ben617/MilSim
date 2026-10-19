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
};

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
};
