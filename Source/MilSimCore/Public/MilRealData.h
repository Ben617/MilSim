#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MilVehicleLook.h"
#include "MilRealData.generated.h"

class UMilVehicleDefinition;
class UMilWeaponDefinition;

// Realdaten (Block E aus docs/CONCEPT_CONTENT.md §4). Ein reales Modell ist ein Data Asset derselben Klasse wie
// der generische Typ, von dem es erbt: Das Einfuhrskript `Scripts/Python/import_real_data.py` kopiert die
// Typvorlage und ueberschreibt nur, was die CSV-Zeile nennt. Generische Typen bleiben unveraendert und tragen
// eine leere Kennung.

// Kennung eines realen Modells (E-M2). Leer (Nation ungueltig) = generischer Typ wie bisher.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilRealIdentity
{
	GENERATED_BODY()

	// MilSim.Nation.*
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real", meta = (Categories = "MilSim.Nation"))
	FGameplayTag Nation;

	// Typbezeichnung fuer die Anzeige, z. B. "Leopard 2A7"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real")
	FText Designation;

	// Stand des Modells (Baujahr/Version); Kennung eines Modells ist Nation + Bezeichnung + Stand (CONCEPT_CONTENT §10.11)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real", meta = (ClampMin = "0"))
	int32 ServiceYear = 0;

	// Generische Typvorlage, von der geerbt wurde (Asset-Name, z. B. DA_Vehicle_Tank)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real")
	FName Template;

	// Herkunft der Werte (Kurzbeleg); die Werte sind Spielwerte, abgeleitet aus offenen Angaben
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real", meta = (MultiLine = true))
	FString SourceNote;

	bool IsReal() const { return Nation.IsValid(); }
};

// Nation (E-M2): Name, Kurzzeichen, Fraktionsfarben, Sprache und Stand. Keine Hoheitszeichen (CONCEPT_CONTENT §4.6).
UCLASS(BlueprintType)
class MILSIMCORE_API UMilNationDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation", meta = (Categories = "MilSim.Nation"))
	FGameplayTag Nation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation")
	FText DisplayName;

	// Dreibuchstabiges Kurzzeichen (ISO 3166-1 alpha-3), z. B. DEU
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation")
	FString ShortCode;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation")
	FLinearColor PrimaryColor = FLinearColor::Gray;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation")
	FLinearColor SecondaryColor = FLinearColor::White;

	// Sprache (Kulturkennung, z. B. "de"); vorerst nur Angabe, Meldungen bleiben Text (CONCEPT_CONTENT §10.7)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation")
	FString Language;

	// Stand der Ausstattung (vorerst ein Stand je Nation, §10.11)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation", meta = (ClampMin = "0"))
	int32 ServiceYear = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation", meta = (MultiLine = true))
	FString SourceNote;

	// Anstrich der Fahrzeuge (FM-1): eigenes, nur gattungsaehnliches Muster mit den Farben der Nation
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Nation|Look")
	FMilCamouflage Camouflage;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }
};

// Umrechnung reale Groesse -> Spielwert (E-M3). Reine Funktionen; jede an den generischen Typen geeicht, damit ein
// reales Modell mit "typischen" Werten seinen Vorlagenwert ungefaehr wiedertrifft. Keine Funktion veraendert einen
// generischen Typ - sie wirken nur auf die Zeilen der CSV.
namespace MilSim::RealData
{
	// km/h -> cm/s
	MILSIMCORE_API float SpeedFromKmh(float Kmh);

	// m -> cm (Reichweiten, Abmessungen, Sichtweite)
	inline float CmFromMeters(float Meters) { return Meters * 100.f; }

	// Bezugsenergie des Standardschuetzen: 5,56 x 45 mm, 4,0 g bei 935 m/s; Schaden 35 (DA_Weapon_Rifle)
	constexpr float ReferenceEnergyJoule = 1748.45f;
	constexpr float ReferenceDamage = 35.f;
	constexpr float DamageEnergyExponent = 0.3f;

	// Muendungsenergie in Joule
	MILSIMCORE_API float MuzzleEnergy(float ProjectileGrams, float MuzzleVelocityMps);

	// Schaden eines Wuchtgeschosses aus der Muendungsenergie: 35 x (E / E_ref)^0,3. Geeicht an 9 mm, 5,56, 7,62,
	// 12,7 und 30 mm (alle innerhalb 10 % des generischen Werts). Gilt fuer Wuchtgeschosse bis 40 mm; Sprengwirkung,
	// Hohlladung und Wuchtpfeile grosser Kaliber gehoeren als Schaden direkt in die CSV.
	MILSIMCORE_API float KineticDamage(float ProjectileGrams, float MuzzleVelocityMps);

	// Groesstes Kaliber, fuer das KineticDamage gilt
	constexpr float KineticDamageMaxCaliberMm = 40.f;

	// Beschleunigung (cm/s^2) aus Leistung je Tonne: Kennlinie mit drei Stuetzpunkten 10 / 25 / 40 PS/t ->
	// 120 / 220 / 320 (Kette), dazwischen linear, ausserhalb festgehalten. Der mittlere Stuetzpunkt trifft die
	// generischen Kettenfahrzeuge (220); Radfahrzeuge x 300/220 wie die generischen Radfahrzeuge (300).
	MILSIMCORE_API float AccelerationFromPowerToWeight(float HorsepowerPerTon, bool bTracked);

	// Steigfaehigkeit in Prozent -> groesste Hangneigung in Grad
	MILSIMCORE_API float SlopeDegreesFromGradient(float GradientPercent);

	// Verbrauch je km aus Tankinhalt und Reichweite (Strasse); 0 bei fehlender Reichweite
	MILSIMCORE_API float FuelPerKm(float TankLiters, float RangeKm);

	// Gelaendefaktor der Geschwindigkeit: Gelaende- / Strassengeschwindigkeit, auf 0,05..1 begrenzt
	MILSIMCORE_API float TerrainSpeedFactor(float RoadKmh, float TerrainKmh);

	// Marschgeschwindigkeit: Verhaeltnis Marsch/Hoechst der Vorlage auf die neue Hoechstgeschwindigkeit uebertragen
	MILSIMCORE_API float CruiseSpeed(float NewMaxSpeed, float TemplateMaxSpeed, float TemplateCruiseSpeed);
}

// Zugang fuer das Einfuhrskript (Python): dieselben Formeln wie im Code, nicht nachgebaut.
UCLASS()
class MILSIMCORE_API UMilRealDataLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float SpeedFromKmh(float Kmh) { return MilSim::RealData::SpeedFromKmh(Kmh); }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float CmFromMeters(float Meters) { return MilSim::RealData::CmFromMeters(Meters); }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float KineticDamage(float ProjectileGrams, float MuzzleVelocityMps) { return MilSim::RealData::KineticDamage(ProjectileGrams, MuzzleVelocityMps); }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float KineticDamageMaxCaliberMm() { return MilSim::RealData::KineticDamageMaxCaliberMm; }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float AccelerationFromPowerToWeight(float HorsepowerPerTon, bool bTracked) { return MilSim::RealData::AccelerationFromPowerToWeight(HorsepowerPerTon, bTracked); }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float SlopeDegreesFromGradient(float GradientPercent) { return MilSim::RealData::SlopeDegreesFromGradient(GradientPercent); }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float FuelPerKm(float TankLiters, float RangeKm) { return MilSim::RealData::FuelPerKm(TankLiters, RangeKm); }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float TerrainSpeedFactor(float RoadKmh, float TerrainKmh) { return MilSim::RealData::TerrainSpeedFactor(RoadKmh, TerrainKmh); }

	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float CruiseSpeed(float NewMaxSpeed, float TemplateMaxSpeed, float TemplateCruiseSpeed) { return MilSim::RealData::CruiseSpeed(NewMaxSpeed, TemplateMaxSpeed, TemplateCruiseSpeed); }

	// Kampfwert eines Fahrzeugtyps (unbeschaedigt, voll munitioniert; Gewichte = Grundwerte) fuer den Pruefbericht
	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float VehicleCombatValue(const UMilVehicleDefinition* Definition);

	// Kampfwert eines Soldaten mit dieser Hauptwaffe (Standardschuetze = 1,0) fuer den Pruefbericht
	UFUNCTION(BlueprintPure, Category = "MilSim|RealData")
	static float WeaponCombatValue(const UMilWeaponDefinition* Weapon);

	// Uebernimmt alle Eigenschaften der Vorlage (gleiche Klasse) ausser der Kennung `Real` - das "Erben" der Einfuhr.
	// Gibt false zurueck, wenn die Klassen nicht passen.
	UFUNCTION(BlueprintCallable, Category = "MilSim|RealData")
	static bool CopyFromTemplate(UObject* Target, const UObject* Template);
};
