#pragma once

#include "CoreMinimal.h"
#include "MilAir.generated.h"

// Luftstreitkraefte (Kapitel C, C-M1): Hoehenstufen der Luftfahrzeuge, Reichweite der Waffen nach oben, Erfassbarkeit und
// Taeuschkoerper. Rein und testbar (keine Welt).

// Hoehenstufe eines Luftfahrzeugs (Hoehe ueber Grund aus FMilAirBands)
UENUM(BlueprintType)
enum class EMilAltitudeBand : uint8
{
	Ground,			// am Boden (gelandet)
	NapOfEarth,		// Tiefflug, Gelaendefolge: schwer zu erfassen, hinter Deckung verborgen, aber jede Waffe erreicht ihn
	Low,			// normale Einsatzhoehe
	High,			// hoch: ausserhalb leichter Waffen, fuer Radar gut sichtbar
};

// Wie hoch eine Waffe wirkt (Definition der Waffe)
UENUM(BlueprintType)
enum class EMilAirReach : uint8
{
	None,			// keine Wirkung gegen Luftziele (Panzerkanone, Steilfeuer)
	NapOfEarth,		// nur Tiefflug (Gewehr, leichtes MG)
	Low,			// bis zur normalen Hoehe (schweres MG, Maschinenkanone)
	High,			// alle Hoehen (Flugabwehr-Flugkoerper, Flugabwehrkanone mit Feuerleitung)
};

// Hoehen der Stufen ueber Grund (Projekteinstellung)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilAirBands
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "0", Units = "Centimeters"))
	float NapOfEarth = 2500.f;		// 25 m

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "0", Units = "Centimeters"))
	float Low = 10000.f;			// 100 m

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "0", Units = "Centimeters"))
	float High = 50000.f;			// 500 m
};

namespace MilSim::Air
{
	// Hoehe ueber Grund der Stufe
	MILSIMCORE_API float BandAltitude(EMilAltitudeBand Band, const FMilAirBands& Bands);
	// Stufe zu einer Hoehe ueber Grund (naechstgelegene Stufe nach unten)
	MILSIMCORE_API EMilAltitudeBand BandOfAltitude(float Altitude, const FMilAirBands& Bands);
	// Erreicht die Waffe die Stufe? (am Boden erreicht jede Waffe das Luftfahrzeug)
	MILSIMCORE_API bool CanReach(EMilAirReach Reach, EMilAltitudeBand Band);
	// Faktor auf die Erkennungsweite gegen das Luftfahrzeug: Tiefflug schlecht zu sehen (Gelaende deckt), hoch gut sichtbar
	MILSIMCORE_API float DetectionFactor(EMilAltitudeBand Band);
	// Taeuschkoerper (Flares/Chaff): true = der Flugkoerper verliert das Ziel. Verbraucht bei Erfolg und Misserfolg einen Satz.
	MILSIMCORE_API bool DefeatsMissile(int32& Remaining, float Chance, FRandomStream& Random);
	// Notlandung statt Absturz: Dreh- oder Starrfluegler mit noch vorhandener Steuerung sinkt und landet
	MILSIMCORE_API bool CanForceLand(bool bRotaryWing, float HealthFraction);
	constexpr float ForceLandHealthFraction = 0.35f;	// darunter Notlandung (Dreh), Absturz (Starr)
}
