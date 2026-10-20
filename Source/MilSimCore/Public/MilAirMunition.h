#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilCloseCombat.h"
#include "MilAirMunition.generated.h"

// Luft-Boden-Waffen (Kapitel C, C-M2): Bomben, Raketen und Flugkoerper als Daten. Die Wirkung nutzt die vorhandene
// Sprengwirkung (FMilGrenadeParams: Soldaten, Fahrzeuge, Bauwerke, Truemmer, Brand). Rein und testbar.

UENUM(BlueprintType)
enum class EMilAirMunitionKind : uint8
{
	Bomb,			// Freifallbombe
	ClusterBomb,	// Streubombe mit Submunition
	BunkerBuster,	// bunkerbrechend: hoher Durchschlag, kleiner Splitterradius
	Rocket,			// ungelenkte Rakete aus dem Behaelter (Salve)
	Missile,		// Lenkflugkoerper (Panzerabwehr, Anti-Radar)
	CruiseMissile,	// Marschflugkoerper auf eine Koordinate
	AirToAir,		// Luft-Luft-Flugkoerper
};

UENUM(BlueprintType)
enum class EMilAirGuidance : uint8
{
	None,			// ungelenkt: Streuung nach Abwurfhoehe und Geschwindigkeit
	Laser,			// braucht ein markiertes Ziel; ohne Markierung grosse Streuung
	Coordinate,		// Zielpunkt zum Zeitpunkt des Loesens (Satellit/Traegheit), wetterunabhaengig
	Infrared,		// gegen Luftziele; Taeuschkoerper (Flares) wirken
	Radar,			// gegen Luftziele; Chaff wirkt
	AntiRadiation,	// fliegt auf ein strahlendes Radar; abgeschaltetes Radar wird verloren
};

UCLASS(BlueprintType)
class MILSIMCORE_API UMilAirMunitionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition")
	EMilAirMunitionKind Kind = EMilAirMunitionKind::Bomb;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition")
	EMilAirGuidance Guidance = EMilAirGuidance::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition", meta = (ClampMin = "1"))
	float MassKg = 250.f;

	// Sprengwirkung am Einschlag (Soldaten, Fahrzeuge, Bauwerke, Brand)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition")
	FMilGrenadeParams Blast;

	// Durchschlag gegen Fahrzeugpanzerung bzw. Bauwerke (mm, abstrahiert)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition", meta = (ClampMin = "0"))
	float Penetration = 100.f;

	// Waffenkategorie (MilSim.WeaponClass.*) fuer Schadensfaktoren und Bauwerksschaden
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition", meta = (Categories = "MilSim.WeaponClass"))
	FGameplayTag WeaponClass;

	// Grundstreuung bei der Bezugshoehe (unten); gelenkte Waffen klein
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition|Genauigkeit", meta = (ClampMin = "0", Units = "Centimeters"))
	float BaseDispersion = 3000.f;

	// Streubombe: Anzahl Wirkteile, Radius der Flaeche, Anteil Blindgaenger (bleiben als Gefahr liegen)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition|Submunition", meta = (ClampMin = "0"))
	int32 Submunitions = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition|Submunition", meta = (ClampMin = "0", Units = "Centimeters"))
	float SubmunitionRadius = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition|Submunition", meta = (ClampMin = "0", ClampMax = "0.5"))
	float DudFraction = 0.1f;

	// Lenkwaffen: Fluggeschwindigkeit (ungelenkte Bomben fallen frei)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float Speed = 0.f;

	// Bunkerbrechend: Schadensfaktor gegen Bauwerke
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition", meta = (ClampMin = "0.1"))
	float StructureDamageFactor = 1.f;

	// Abstandswaffe (C-M6): wird schon aus dieser Entfernung geloest (0 = erst ueber dem Ziel); haelt den Traeger aus der Flugabwehr
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Munition", meta = (ClampMin = "0", Units = "Centimeters"))
	float StandoffRange = 0.f;

	bool IsGuided() const { return Guidance != EMilAirGuidance::None; }
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }
};

// Eintrag einer Beladung: Munition und Anzahl
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilAirLoadoutEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TObjectPtr<const UMilAirMunitionDefinition> Munition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (ClampMin = "1"))
	int32 Count = 1;
};

// Benannte Beladung eines Luftfahrzeugs (Aufhaengepunkte): z. B. "Panzerjagd", "Erdkampf", "Abriegelung"
UCLASS(BlueprintType)
class MILSIMCORE_API UMilAirLoadout : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout")
	TArray<FMilAirLoadoutEntry> Entries;

	// Fuer welche Rollen die Beladung gilt (MilSim.VehicleRole.*); leer = alle
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Loadout", meta = (Categories = "MilSim.VehicleRole"))
	TArray<FGameplayTag> Roles;

	int32 TotalRounds() const { int32 N = 0; for (const FMilAirLoadoutEntry& E : Entries) { N += E.Munition ? E.Count : 0; } return N; }
	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }
};

namespace MilSim::AirMunition
{
	// Bezugshoehe der Grundstreuung (tief geworfen trifft genauer)
	constexpr float ReferenceAltitude = 10000.f;	// 100 m
	constexpr float ReferenceSpeed = 10000.f;		// 100 m/s
	// Ohne Markierung ist die Laserwaffe so ungenau wie eine ungelenkte
	constexpr float UnmarkedLaserDispersion = 4000.f;

	// Streuung (Radius in cm) einer Waffe: ungelenkt waechst sie mit Abwurfhoehe und Geschwindigkeit, gelenkt bleibt sie klein;
	// eine Laserwaffe ohne Markierung streut wie eine ungelenkte
	MILSIMCORE_API float Dispersion(const UMilAirMunitionDefinition& Munition, float ReleaseAltitude, float Speed, bool bMarked);
	// Zufaelliger Punkt im Streukreis um Aim
	MILSIMCORE_API FVector ScatterPoint(const FVector& Aim, float Dispersion, FRandomStream& Random);
	// Abwurfreihe (Stock): Count Zielpunkte entlang der Anflugachse, Mitte auf Aim
	MILSIMCORE_API void StickPoints(const FVector& Aim, const FVector& Direction, int32 Count, float Spacing, TArray<FVector>& OutPoints);
	// Submunition: Punkte in der Flaeche; liefert die Zahl der scharfen Wirkteile (ohne Blindgaenger)
	MILSIMCORE_API int32 SubmunitionPoints(const UMilAirMunitionDefinition& Munition, const FVector& Center, FRandomStream& Random,
		TArray<FVector>& OutLive, TArray<FVector>& OutDuds);
}
