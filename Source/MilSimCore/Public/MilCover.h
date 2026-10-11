#pragma once

#include "CoreMinimal.h"

// Deckung und Gefahr (P4-M7). Rein, deterministisch, testbar.

enum class EMilCoverHeight : uint8
{
	Low,	// schuetzt kniend/liegend (z. B. niedrige Mauer, Kiste)
	High,	// schuetzt auch stehend (Gebaeude, hohe Mauer)
};

struct FMilCoverPoint
{
	FVector Location = FVector::ZeroVector;
	// Richtung vom Punkt zum Hindernis (geschuetzt gegen Bedrohungen aus dieser Richtung)
	FVector ProtectDirection = FVector::ForwardVector;
	EMilCoverHeight Height = EMilCoverHeight::Low;
};

namespace MilSim::Cover
{
	// Schuetzt der Punkt gegen eine Bedrohung am Ort Threat? (Bedrohungsrichtung innerhalb ~60 Grad der Schutzrichtung)
	MILSIMCORE_API bool Protects(const FMilCoverPoint& Point, const FVector& Threat, float MinDot = 0.5f);

	// Beste freie Deckung fuer eine Einheit: schuetzt gegen Threat, hoechstens MaxDistance entfernt, nicht reserviert;
	// Bewertung = Abstand (naeher besser), hohe Deckung bevorzugt (Abstand x 0,8); Gleichstand: kleinerer Index.
	// Liefert INDEX_NONE, wenn keine passt.
	MILSIMCORE_API int32 ChooseCover(TConstArrayView<FMilCoverPoint> Points, TConstArrayView<int32> Candidates, TConstArrayView<uint8> Reserved,
		const FVector& UnitLocation, const FVector& Threat, float MaxDistance);
}

// Gefahrenkarte einer Fraktion: grobes Raster, Bedrohungswert je Zelle aus erkannten Gegnern, klingt mit der Zeit ab.
class MILSIMCORE_API FMilThreatMap
{
public:
	explicit FMilThreatMap(float InCellSize = 5000.f) : CellSize(FMath::Max(1.f, InCellSize)) {}

	void Add(const FVector& Location, float Amount);
	// Abklingen um DecayPerSecond x DeltaSeconds je Zelle; leere Zellen werden entfernt
	void Decay(float DecayPerSecond, float DeltaSeconds);
	float Sample(const FVector& Location) const;
	// Bedrohungsgewichteter Schwerpunkt aller Zellen im Umkreis Radius um From; false, wenn keine Bedrohung
	bool ThreatCenter(const FVector& From, float Radius, FVector& OutCenter) const;
	int32 NumCells() const { return Cells.Num(); }
	void Reset() { Cells.Reset(); }

private:
	FIntPoint CellOf(const FVector& Location) const;
	FVector CellCenter(const FIntPoint& Cell) const;

	float CellSize;
	TMap<FIntPoint, float> Cells;
};
