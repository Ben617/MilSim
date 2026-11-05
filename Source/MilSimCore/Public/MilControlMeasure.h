#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilControlMeasure.generated.h"

// Steuerungsmittel (Kapitel D, D-M1): Planungsgrafik einer Fraktion auf der Karte. Rein, testbar.
UENUM(BlueprintType)
enum class EMilControlMeasureType : uint8
{
	PhaseLine,	// Linie (zwei Punkte): Erreichen wird gemeldet, optional Halt
	Boundary,	// Angriffs-/Verteidigungsstreifen: Achse (zwei Punkte) mit Breite
	Objective,	// Ziel: Kreis (Mitte, Radius)
	Assembly,	// Verfuegungsraum: Kreis
	Rally,		// Sammelpunkt: Punkt (kleiner Kreis)
	// Planungsgrafik des Spielers (Kapitel ST, ST-M7): was er auf der Lagekarte zeichnet
	AttackArrow,	// Angriff: Pfeil (zwei oder mehr Punkte) mit Breite
	MainAttack,		// verstaerkter Angriff (Hauptstoss): breiter Pfeil, gleiche Form, groessere Breite
	DefenceLine,	// Stellung: Linie mit Zinnen zur Feindseite (rechts der Zeichenrichtung)
};



USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilControlMeasure
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 Id = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	EMilControlMeasureType Type = EMilControlMeasureType::PhaseLine;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FString Name;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FGameplayTag Faction;

	// Linie/Achse: zwei Punkte; Kreis: Mitte
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	TArray<FVector2D> Points;

	// Streifen: Breite; Kreis: Radius
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Size = 0.f;
};

namespace MilSim::ControlMeasures
{
	// Gehoert die Art zur Planungsgrafik des Spielers (ST-M7)? Sie wird auf der Lagekarte gezeichnet,
	// verschoben und geloescht und laesst sich mit "ausfuehren" (ST-M8) in einen Auftrag verwandeln.
	inline bool IsPlanningGraphic(EMilControlMeasureType Type)
	{
		return Type == EMilControlMeasureType::AttackArrow || Type == EMilControlMeasureType::MainAttack
			|| Type == EMilControlMeasureType::DefenceLine;
	}

	// Benoetigte Klickpunkte je Art (Linie/Streifen 2, sonst 1) und Standardgroesse
	MILSIMCORE_API int32 RequiredPoints(EMilControlMeasureType Type);
	MILSIMCORE_API float DefaultSize(EMilControlMeasureType Type);
	// Mittelpunkt (Ziel eines Auftrags), Umriss als geschlossener Linienzug (fuer Darstellung)
	MILSIMCORE_API FVector2D Center(const FMilControlMeasure& Measure);
	MILSIMCORE_API void Outline(const FMilControlMeasure& Measure, TArray<FVector2D>& OutPoints);
	// Liegt Point im Streifen bzw. Kreis? (Linien: nie)
	MILSIMCORE_API bool Contains(const FMilControlMeasure& Measure, const FVector2D& Point);
	// Phasenlinie: Vorzeichen der Seite (Kreuzprodukt P0->P1 x P0->Punkt; UE: > 0 = rechts, da Y rechts)
	MILSIMCORE_API float SignedSide(const FMilControlMeasure& Measure, const FVector2D& Point);
	// Abstand eines Punktes zum Steuerungsmittel (Linie/Achse bzw. Kreisrand, innen 0)
	MILSIMCORE_API float Distance(const FMilControlMeasure& Measure, const FVector2D& Point);
	// Streifen: Punkt in Achsrichtung (AlongFraction 0..1) in der Mitte des Teilstreifens Lane (0 = links, UE: -Y bei Achse +X)
	MILSIMCORE_API FVector2D LanePoint(const FMilControlMeasure& Boundary, float AlongFraction, int32 Lane, int32 Lanes);
	// Standardname je Art und laufender Nummer (Phasenlinien nach Farben)
	MILSIMCORE_API FString DefaultName(EMilControlMeasureType Type, int32 Number);
}
