#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilVehicleLook.generated.h"

class UTexture2D;

// Werkstoffsystem der Fahrzeuge (Kapitel FM, FM-1, docs/CONCEPT_MODELS.md §3.3): Tarnanstrich, Kantenabrieb,
// Staub und Schlamm aus dem befahrenen Untergrund, Naesse aus dem Wetter, Brand. Ein Vorlagenmaterial
// (M_MilVehicle) traegt das fuer jedes Fahrzeug - zuerst fuer die heutigen Platzhalter, spaeter fuer echte Modelle.
//
// Nur Darstellung (docs/CONCEPT_CONTENT.md §5.9): Die Verschmutzung liegt im Darstellungsteil, nie im
// Fahrzeugspeicher. Die Simulation liest sie nicht.

// Tarnanstrich: ein Muster (Masken in R, G, B fuer die Farben 1..3 ueber Farbe 0) und bis zu vier Farben.
// Die Muster sind selbst erzeugt (Scripts/Python/generate_camo.py) und keinem Originalmuster nachgebildet
// (Entscheidung des Benutzers 2026-11-12, docs/CONCEPT_MODELS.md §6/§9).
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCamouflage
{
	GENERATED_BODY()

	// Muster; leer = einfarbig in Farbe 0
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camouflage")
	TSoftObjectPtr<UTexture2D> Pattern;

	// Farben (linear). Fehlende Farben werden mit der letzten vorhandenen aufgefuellt.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camouflage")
	TArray<FLinearColor> Colors;

	// Kantenlaenge einer Musterkachel am Fahrzeug
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camouflage", meta = (ClampMin = "10", Units = "Centimeters"))
	float Scale = 400.f;

	bool IsSet() const { return Colors.Num() > 0; }
};

// Verschmutzungsrate je Untergrund
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSurfaceDirt
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook", meta = (Categories = "MilSim.Surface"))
	FGameplayTag Surface;

	// Aenderung der Verschmutzung (0..1) je Sekunde bei voller Fahrt; negativ = wird sauberer (Strasse, Wasser)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook")
	float RatePerSecond = 0.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleLookParams
{
	GENERATED_BODY()

	FMilVehicleLookParams();

	// Leer = eingebaute Vorgaben (MilSim::VehicleLook::DefaultDirtRates); ein Eintrag hier ersetzt die ganze Liste
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook")
	TArray<FMilSurfaceDirt> DirtRates;

	// Untergrund ohne Eintrag (z. B. unbekannt)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook")
	float DefaultRatePerSecond = 0.003f;

	// Ab dieser Geschwindigkeit gilt "volle Fahrt" fuer die Rate
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook", meta = (ClampMin = "1", Units = "KilometersPerHour"))
	float FullDirtSpeedKmh = 30.f;

	// Nasser Boden schmutzt staerker: Faktor auf positive Raten bei voller Naesse
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook", meta = (ClampMin = "1"))
	float WetGroundFactor = 2.f;

	// Regen waescht stehende und fahrende Fahrzeuge langsam ab (je Sekunde bei vollem Niederschlag)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook", meta = (ClampMin = "0"))
	float RainWashPerSecond = 0.001f;

	// Verschmutzung zu Beginn: ein Fahrzeug im Einsatz ist nie fabrikneu
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook", meta = (ClampMin = "0", ClampMax = "1"))
	float StartDirt = 0.2f;

	// Abrieb an Kanten (0..1), fuer alle Fahrzeuge gleich, bis echte Modelle eine Kruemmungskarte mitbringen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook", meta = (ClampMin = "0", ClampMax = "1"))
	float EdgeWear = 0.35f;

	// Farbe von Staub und Schlamm (linear)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook")
	FLinearColor DirtColor = FLinearColor(0.12f, 0.095f, 0.065f);

	// Neu an die Darstellung gegeben wird ein Wert erst ab dieser Aenderung (spart Materialaufrufe)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VehicleLook", meta = (ClampMin = "0"))
	float ApplyThreshold = 0.01f;
};

namespace MilSim::VehicleLook
{
	// Eingebaute Raten je Untergrund (Schlamm, Acker, Gelaende, Wald, Strand, Schnee, Strasse, Wasser)
	MILSIMCORE_API TConstArrayView<FMilSurfaceDirt> DefaultDirtRates();

	// Rate fuer einen Untergrund (Eintrag oder DefaultRatePerSecond)
	MILSIMCORE_API float RateFor(const FMilVehicleLookParams& Params, const FGameplayTag& Surface);

	// Verschmutzung fortschreiben: Rate des Untergrunds mal Fahrtanteil, nasser Boden schmutzt staerker, Regen waescht.
	// Speed in cm/s (Betrag zaehlt), Wetness 0..1, DeltaSeconds Spielzeit. Ergebnis in 0..1.
	MILSIMCORE_API float UpdateDirt(const FMilVehicleLookParams& Params, float Dirt, const FGameplayTag& Surface, float Speed,
		float Wetness, float DeltaSeconds);

	// Farbe i des Anstrichs; fehlende mit der letzten vorhandenen aufgefuellt, ohne Farben Fallback
	MILSIMCORE_API FLinearColor CamoColor(const FMilCamouflage& Camouflage, int32 Index, const FLinearColor& Fallback);
}
