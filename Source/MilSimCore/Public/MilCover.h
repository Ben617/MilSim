#pragma once

#include "CoreMinimal.h"

// Deckung und Gefahr (P4-M7, erweitert in KA-M2/KA-M3). Rein, deterministisch, testbar.

enum class EMilCoverHeight : uint8
{
	Prone,	// schuetzt nur liegend (Bordstein, Ackerfurche, Grabenkante)
	Low,	// schuetzt kniend/liegend (z. B. niedrige Mauer, Kiste)
	High,	// schuetzt auch stehend (Gebaeude, hohe Mauer)
};

struct FMilCoverPoint
{
	FVector Location = FVector::ZeroVector;
	// Richtung vom Punkt zum Hindernis (geschuetzt gegen Bedrohungen aus dieser Richtung)
	FVector ProtectDirection = FVector::ForwardVector;
	EMilCoverHeight Height = EMilCoverHeight::Low;

	// Geschoss des Punktes (0 = Erdgeschoss bzw. Gelaende). KA-M2: Deckung gilt auch im Bauwerk.
	int32 Floor = 0;

	// Anteil des Koerpers, der aus der Schutzrichtung frei bleibt: 0 = voll gedeckt (Innenraum, Keller),
	// 1 = ungedeckt (Dach, freies Feld). Fensterbruestung und Mauer liegen dazwischen.
	float Exposure = 1.f;

	// Schussfeld des Platzes um ProtectDirection (halber Oeffnungswinkel in Grad; 0 = frei).
	// Ausserhalb davon deckt die Wand vollstaendig - der Schuetze kann dort aber auch nicht wirken.
	float FireArc = 0.f;

	// Bauwerk, zu dem der Punkt gehoert (Index im Pioniersystem; INDEX_NONE = Gelaende)
	int32 StructureIndex = INDEX_NONE;
};

namespace MilSim::Cover
{
	// Schuetzt der Punkt gegen eine Bedrohung am Ort Threat? (Bedrohungsrichtung innerhalb ~60 Grad der Schutzrichtung)
	MILSIMCORE_API bool Protects(const FMilCoverPoint& Point, const FVector& Threat, float MinDot = 0.5f);

	// Freier Anteil des Koerpers gegen einen Schuetzen bei Shooter (KA-M3):
	// - Schuss von der Seite oder von hinten (Punkt schuetzt nicht): 1 (voller Koerper);
	// - innerhalb des Schussfeldes: Exposure des Punktes (Fenster, Mauerkrone);
	// - geschuetzt, aber ausserhalb des Schussfeldes: 0 (die Wand deckt ganz).
	MILSIMCORE_API float ExposureAgainst(const FMilCoverPoint& Point, const FVector& Shooter, float MinDot = 0.5f);

	// Lage des Suchenden fuer die Deckungswahl (KA-M5). Ohne Angabe bleibt es die Bewertung nach Abstand.
	struct FMilCoverChoice
	{
		int32 Floor = 0;					// Geschoss des Soldaten (0 = Gelaende/Erdgeschoss)
		int32 StructureIndex = INDEX_NONE;	// Bauwerk, in dem er sich befindet
		bool bAttacking = false;			// Verband greift an: erhoehte Stellung mit Schussfeld ist wertvoll
		bool bIndirectFire = false;			// Steilfeuer liegt: Keller und Innenraum gehen vor, Obergeschosse meiden
	};

	// Kosten eines Geschosswechsels (Treppe) in Wegkosten-Zentimetern je Geschoss
	constexpr float FloorChangeCost = 800.f;
	// Punkte im selben Bauwerk sind naeher, als die Luftlinie sagt (Innentreppe statt ueber die Strasse)
	constexpr float SameStructureFactor = 0.8f;
	// Steilfeuer liegt: Zuschlag je Geschoss ueber dem Erdgeschoss und fuer Plaetze ohne Ueberdeckung
	constexpr float IndirectFloorPenalty = 1500.f;
	constexpr float IndirectOpenPenalty = 1000.f;

	// Beste freie Deckung fuer eine Einheit: schuetzt gegen Threat, hoechstens MaxDistance entfernt, nicht reserviert.
	// Bewertung = Wegkosten statt Luftlinie (KA-M5): Abstand, Geschosswechsel, eigenes Bauwerk, Guete der Deckung,
	// dazu Auftrag und Lage (Angriff, Steilfeuer). Gleichstand: kleinerer Index. INDEX_NONE, wenn keine passt.
	MILSIMCORE_API int32 ChooseCover(TConstArrayView<FMilCoverPoint> Points, TConstArrayView<int32> Candidates, TConstArrayView<uint8> Reserved,
		const FVector& UnitLocation, const FVector& Threat, float MaxDistance, const FMilCoverChoice& Choice = FMilCoverChoice());

	// Wert einer Stellung gegen eine Bedrohung (KA-M5, Grundlage fuer die Auftragswahl in KA-B): 0 = wertlos,
	// 1 = gedeckt, mit Schussfeld auf die Bedrohung und erhoeht. Reine Funktion; die Gewichte wandern in KA-M6
	// in ein Data Asset.
	MILSIMCORE_API float PositionValue(const FMilCoverPoint& Point, const FVector& Threat);
}

// Gefahrenkarte: Raster in der Flaeche und **Hoehenbaender** (KA-M4, Band etwa ein Geschoss). Eingetragen wird
// dort, wo der Gegner steht; abgefragt wird mit dem Bandabstand gewichtet. Damit gibt es "Feuer von oben" ohne
// eigenen Begriff: Ein Gegner auf dem Dach bedroht Strasse und Geschosse, einer zwei Geschosse tiefer weniger.
// Die Baender sind absolute Welthoehen - in stark bewegtem Gelaende verschiebt sich die Zuordnung entsprechend.
// Der Wert klingt mit der Zeit ab.
class MILSIMCORE_API FMilThreatMap
{
public:
	explicit FMilThreatMap(float InCellSize = 5000.f, float InBandHeight = 300.f)
		: CellSize(FMath::Max(1.f, InCellSize)), BandHeight(FMath::Max(1.f, InBandHeight)) {}

	// Wirkung eines Gegners aus Band SourceMinusOwn (positiv = er steht hoeher) auf das eigene Band.
	// Nicht symmetrisch: Von oben nach unten wirkt Feuer weit - wer auf dem Dach liegt, beherrscht die Strasse;
	// von unten nach oben kaum, weil man aus einem Fenster steil nach oben nicht sieht.
	static float BandFactor(int32 SourceMinusOwn);
	static constexpr int32 ReachAbove = 6;	// Baender ueber mir, aus denen Feuer noch wirkt (etwa 18 m)
	static constexpr int32 ReachBelow = 2;	// Baender unter mir

	void Add(const FVector& Location, float Amount);
	// Abklingen um DecayPerSecond x DeltaSeconds je Zelle; leere Zellen werden entfernt
	void Decay(float DecayPerSecond, float DeltaSeconds);
	// Bedrohung am Ort: Zelle in der Flaeche, Baender nach Abstand gewichtet
	float Sample(const FVector& Location) const;
	// Bedrohungsgewichteter Schwerpunkt aller Zellen im Umkreis Radius um From (Gewicht x Bandfaktor zur Hoehe
	// von From); OutCenter traegt die gewichtete Bandmitte als Hoehe. false, wenn keine Bedrohung
	bool ThreatCenter(const FVector& From, float Radius, FVector& OutCenter) const;
	int32 NumCells() const { return Cells.Num(); }
	void Reset() { Cells.Reset(); }
	float GetBandHeight() const { return BandHeight; }

private:
	FIntVector CellOf(const FVector& Location) const;
	FVector CellCenter(const FIntVector& Cell) const;
	int32 BandOf(float Z) const { return FMath::FloorToInt32(Z / BandHeight); }

	float CellSize;
	float BandHeight;
	TMap<FIntVector, float> Cells;
};
