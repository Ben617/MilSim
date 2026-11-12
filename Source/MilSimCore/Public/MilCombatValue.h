#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MilCombatValue.generated.h"

class UMilVehicleDefinition;

// Kampfwert (Kapitel KA, KA-M6). Die Fuehrungs-KI rechnete bisher mit Kopfzahlen: Ein Panzerzug und ein
// Moersertrupp waren gleich stark, solange sie gleich viele Koepfe hatten (`FMilCommandAIPerception::ActiveUnits`
// gegen `Enemies[].Count`, Schwelle `AttackStrengthRatio`). Hier entsteht daraus ein Wert, der Bewaffnung,
// Panzerung, Munition, Moral, Erfahrung, Erschoepfung und die Lage (Deckung, Erhoehung) einbezieht.
//
// **Normierung:** Ein handlungsfaehiger Schuetze mit Standardgewehr, voller Munition, unerschuetterter Moral,
// mittlerer Erfahrung und ausgeruht hat den Wert **1,0**. Damit behalten die bestehenden Schwellen
// (`AttackStrengthRatio` 2,0, `AttackRatio` 2,0) ihre Bedeutung: Zwei gleichartige Schuetzentrupps verhalten
// sich wie vorher, und erst ungleiche Verbaende rechnen sich anders.
//
// Alle Zahlen sind Platzhalter in einem Data Asset, nicht im Code.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCombatValueWeights
{
	GENERATED_BODY()

	// --- Bezugsgroessen des Standardgewehrs (Normierung auf 1,0) ---

	// Schaden je Minute eines Gewehrs (35 Schaden x 600 Schuss/min)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reference", meta = (ClampMin = "1"))
	float ReferenceDamagePerMinute = 21000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reference", meta = (ClampMin = "100", Units = "Centimeters"))
	float ReferenceRange = 30000.f;

	// Durchschlag eines Gewehrs (mm)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reference", meta = (ClampMin = "0.1"))
	float ReferencePenetration = 5.f;

	// --- Anteile der Waffenbewertung (Summe 1,0, damit das Gewehr genau 1,0 ergibt) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", ClampMax = "1"))
	float FirepowerShare = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", ClampMax = "1"))
	float RangeShare = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", ClampMax = "1"))
	float AntiArmorShare = 0.2f;

	// Obergrenzen: Ein Moerser hat die 20-fache Reichweite, eine Panzerfaust den 100-fachen Durchschlag -
	// ohne Deckel waere ein einzelner Soldat wertvoller als eine Kompanie
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	float MaxRangeFactor = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	float MaxAntiArmorFactor = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	float MaxFirepowerFactor = 8.f;

	// Soldat ohne schussbereite Waffe (Fahrer, Verwundeter mit leerem Magazin)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", ClampMax = "1"))
	float UnarmedFactor = 0.15f;

	// --- Zustand (jeweils 1,0 im Bestzustand) ---

	// Munition: bei leerem Bestand bleibt dieser Anteil (Mann mit Bajonett, nicht null)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "0", ClampMax = "1"))
	float EmptyAmmoFactor = 0.4f;

	// Unterdrueckung: voll unterdrueckt bleibt dieser Anteil
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "0", ClampMax = "1"))
	float SuppressedFactor = 0.5f;

	// Gebrochene Moral
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "0", ClampMax = "1"))
	float BrokenFactor = 0.2f;

	// Voellig erschoepft bleibt dieser Anteil
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "0", ClampMax = "1"))
	float ExhaustedFactor = 0.7f;

	// --- Lage des Verbandes (KA-A: Deckung und Erhoehung aus `MilSim::Cover::PositionValue`) ---

	// Zuschlag, wenn der ganze Verband gut gedeckt steht
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Position", meta = (ClampMin = "0", ClampMax = "2"))
	float CoverBonus = 0.5f;

	// Zuschlag fuer erhoehte Stellungen (Obergeschoss, Dach, Hang)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Position", meta = (ClampMin = "0", ClampMax = "2"))
	float ElevationBonus = 0.25f;

	// --- Fahrzeuge ---

	// Grundwert eines kampffaehigen Fahrzeugs (ohne Besatzung gerechnet - die zaehlt als Soldat)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "0"))
	float VehicleBase = 4.f;

	// Bezugspanzerung (mm) fuer den Panzerungsanteil
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "1"))
	float ReferenceArmor = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "0", ClampMax = "1"))
	float ArmorShare = 0.4f;

	// Fahrzeug ohne Antrieb bzw. ohne wirksame Waffen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "0", ClampMax = "1"))
	float ImmobileFactor = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "0", ClampMax = "1"))
	float DisarmedFactor = 0.3f;

	// --- Schaetzung der Gegenseite (die KI kennt nur Kontakte, keine Ausruestung) ---

	// Angenommener Wert je erkanntem Soldaten
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Estimate", meta = (ClampMin = "0"))
	float EnemySoldierEstimate = 1.f;

	// Angenommener Wert je erkanntem Fahrzeug (nicht einsehbar, ob Panzer oder Lastwagen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Estimate", meta = (ClampMin = "0"))
	float EnemyVehicleEstimate = 5.f;
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilCombatValueDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	FMilCombatValueWeights Weights;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};

// Ein Soldat, wie ihn der Kampfwert sieht (vom Spielmodul aus dem Store gefuellt)
struct FMilCombatValueSoldier
{
	bool bHasWeapon = true;
	float DamagePerMinute = 21000.f;	// Schaden x Schuss/min der Hauptwaffe
	float EffectiveRange = 30000.f;
	float Penetration = 5.f;
	float AmmoFraction = 1.f;			// 0..1
	float Suppression = 0.f;			// 0..1
	bool bBroken = false;
	float ExperienceFactor = 1.f;		// 1 / Streuungsfaktor (N-M2), 1 = mittlere Erfahrung
	float Fatigue = 0.f;				// 0..1
};

// Ein Fahrzeug, wie ihn der Kampfwert sieht
struct FMilCombatValueVehicle
{
	float DamagePerMinute = 0.f;	// staerkste Waffenstation
	float Penetration = 0.f;
	float EffectiveRange = 0.f;
	float ArmorMm = 0.f;			// mittlere Panzerung
	bool bMobile = true;
	bool bArmed = true;
};

namespace MilSim::Combat
{
	// Kampfwert eines Soldaten: Waffenguete x Zustand. Standardschuetze = 1,0.
	MILSIMCORE_API float Value(const FMilCombatValueSoldier& Soldier, const FMilCombatValueWeights& Weights);

	// Kampfwert eines Fahrzeugs (ohne Besatzung)
	MILSIMCORE_API float Value(const FMilCombatValueVehicle& Vehicle, const FMilCombatValueWeights& Weights);

	// Kampfwert eines Verbandes: Summe der Soldaten und Fahrzeuge, dazu die Lage.
	// CoverFraction/ElevationFraction: Anteil 0..1 (z. B. aus `MilSim::Cover::PositionValue` der Stellungen).
	MILSIMCORE_API float GroupValue(TConstArrayView<FMilCombatValueSoldier> Soldiers, TConstArrayView<FMilCombatValueVehicle> Vehicles,
		const FMilCombatValueWeights& Weights, float CoverFraction = 0.f, float ElevationFraction = 0.f);

	// Geschaetzter Kampfwert der Gegenseite aus den Kontakten (Soldaten und Fahrzeuge)
	MILSIMCORE_API float EstimateValue(int32 SoldierContacts, int32 VehicleContacts, const FMilCombatValueWeights& Weights);

	// Feste Werte eines Fahrzeugtyps (staerkste Waffenstation, mittlere Panzerung); Zustand (beweglich, Waffen
	// einsatzbereit) setzt der Aufrufer. Gemeinsam fuer die Fuehrungs-KI und den Pruefbericht der Realdaten.
	MILSIMCORE_API FMilCombatValueVehicle VehicleFromDefinition(const UMilVehicleDefinition& Definition);
}
