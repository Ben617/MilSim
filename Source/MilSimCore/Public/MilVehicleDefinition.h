#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilPerception.h"
#include "MilAir.h"
#include "MilSupply.h"
#include "MilRealData.h"
#include "MilVehicleDefinition.generated.h"

class UMilWeaponDefinition;

// Fahrzeuge (Phase 5, P5-M2): datengetriebene Definitionen. Die Simulation laeuft im eigenen Fahrzeugspeicher
// (FMilVehicleStore); hier stehen nur unveraenderliche Werte je Typ.

// Munitionssorte (Vollmantel, panzerbrechend, Spreng ...)
UCLASS(BlueprintType)
class MILSIMCORE_API UMilAmmoDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo")
	FText DisplayName;

	// Reales Modell (Block E Realdaten): Nation, Bezeichnung, Stand, Typvorlage, Herkunft; leer = generischer Typ
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real")
	FMilRealIdentity Real;

	// MilSim.Ammo.*
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (Categories = "MilSim.Ammo"))
	FGameplayTag AmmoType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0"))
	float Damage = 35.f;

	// Durchschlag gegen Panzerung (abstrahiert, mm Panzerstahl)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0"))
	float Penetration = 5.f;

	// Splitterwirkung (0 = keine)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0", Units = "Centimeters"))
	float SplashRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo")
	bool bTracer = false;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }
};

UENUM(BlueprintType)
enum class EMilVehicleCategory : uint8
{
	Land,
	Water,
	Air,
};

// Sitzplatz
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleSeatDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	FText DisplayName;

	// MilSim.SeatRole.Driver/Commander/Gunner/Passenger
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat", meta = (Categories = "MilSim.SeatRole"))
	FGameplayTag Role;

	// Index der bedienten Waffenstation (nur Gunner, sonst -1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	int32 WeaponStation = -1;

	// Exponiert (z. B. MG-Schuetze im Dachring): von aussen treffbar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	bool bExposed = false;

	// Aus-/Einstiegspunkt relativ zum Fahrzeug (X vorn, Y rechts)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat")
	FVector2D ExitOffset = FVector2D::ZeroVector;

	// Dauer fuer Ein- bzw. Aussteigen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat", meta = (ClampMin = "0", Units = "Seconds"))
	float MountSeconds = 2.f;

	// Sitzregel (E-M7): nur Soldaten mit einer dieser Faehigkeiten (z. B. Hubschrauber-Pilotensitz); leer = jeder
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Seat", meta = (Categories = "MilSim.Ability"))
	FGameplayTagContainer RequiredAbilities;
};

// Schadensbereich
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleZoneDef
{
	GENERATED_BODY()

	// MilSim.VehicleZone.*
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (Categories = "MilSim.VehicleZone"))
	FGameplayTag Zone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	// Anteil der Treffer, die diesen Bereich treffen (vereinfachtes Modell, P5-M5)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Zone", meta = (ClampMin = "0"))
	float HitWeight = 1.f;
};

// Panzerung je Seite (vorerst wertet die Simulation nur einen Wert aus; Daten fuer spaeteres Modell vorbereitet)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleArmor
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armor", meta = (ClampMin = "0")) float Front = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armor", meta = (ClampMin = "0")) float Side = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armor", meta = (ClampMin = "0")) float Rear = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armor", meta = (ClampMin = "0")) float Top = 0.f;

	// Vereinfachtes Modell: schwaechste Stelle
	float Minimum() const { return FMath::Min(FMath::Min(Front, Side), FMath::Min(Rear, Top)); }

	// Getroffene Seite (E-M5): Schussrichtung im Fahrzeugrahmen (X vorn); steil von oben -> Dach
	float ForShotDirection(const FVector& LocalDirection) const
	{
		const FVector D = LocalDirection.GetSafeNormal();
		if (D.Z < -0.7f)
		{
			return Top;
		}
		if (FMath::Abs(D.X) >= FMath::Abs(D.Y))
		{
			return D.X < 0.f ? Front : Rear; // Schuss nach hinten fliegend trifft die Front
		}
		return Side;
	}
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilAmmoLoad
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo")
	TObjectPtr<const UMilAmmoDefinition> Ammo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (ClampMin = "0"))
	int32 Rounds = 0;
};

// Waffenstation (Lafette, Dachring, Turm)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWeaponStationDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	TObjectPtr<const UMilWeaponDefinition> Weapon;

	// Drehgeschwindigkeit und Richtbereich relativ zur Fahrzeugfront (-180..180 = rundum)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = "0"))
	float TraverseDegreesPerSecond = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	float MinYaw = -180.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	float MaxYaw = 180.f;

	// Hoehe der Waffe ueber Grund (Schusslinie)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = "0", Units = "Centimeters"))
	float MountHeight = 200.f;

	// Mitgefuehrte Munition je Sorte
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	TArray<FMilAmmoLoad> Ammo;

	// Turm (Z-M4): Fahrzeuge vor Soldaten bekaempfen (Kanone); Soldaten uebernimmt das Koax-MG
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bPreferVehicles = false;

	// Nur Fahrzeuge bekaempfen (A-M4, Lenkflugkoerper-Werfer)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bVehiclesOnly = false;

	// Flugabwehr (A-M7): Luftziele zuerst bzw. nur Luftziele; Feuer nur mit eigener betriebsbereiter Radarabdeckung (Starter ohne Radar)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bPreferAir = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bAirOnly = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bNeedsRadar = false;

	// Bedient vom Schuetzen einer anderen Station (Koax-MG: Richtschuetze der Kanone); -1 = eigener Sitz
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	int32 GunnerFromStation = -1;

	// Ladeschuetze (Sitz MilSim.SeatRole.Loader) noetig; ohne ihn laeuft der Waffenzyklus (Nachladen) mit NoLoaderCycleFactor
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station")
	bool bNeedsLoader = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Station", meta = (ClampMin = "0.05", ClampMax = "1", EditCondition = "bNeedsLoader"))
	float NoLoaderCycleFactor = 0.5f;
};

// Faktoren je Untergrund (P5-M4)
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSurfaceFactors
{
	GENERATED_BODY()

	// MilSim.Surface.*
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (Categories = "MilSim.Surface"))
	FGameplayTag Surface;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (ClampMin = "0"))
	float SpeedFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (ClampMin = "0"))
	float FuelFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface", meta = (ClampMin = "0"))
	float NoiseFactor = 1.f;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleMovementParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MaxSpeed = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float MaxReverseSpeed = 500.f;

	// Geschwindigkeit bei "Bewegen" (Marsch); "schnell bewegen" nutzt MaxSpeed
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "CentimetersPerSecond"))
	float CruiseSpeed = 1100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1"))
	float Acceleration = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1"))
	float Deceleration = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1", Units = "Centimeters"))
	float TurnRadius = 750.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", ClampMax = "80"))
	float MaxSlopeDegrees = 30.f;

	// Tiefgang (Kapitel B, B-M1): So tief muss das Wasser mindestens sein, damit das Fahrzeug dort faehrt.
	// Ein Schlauchboot kommt fast ueberall durch, eine Korvette braucht Fahrwasser. 0 = kein Wasserfahrzeug.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", Units = "Centimeters"))
	float DraftCm = 0.f;

	// Amphibisch (B-M3): Das Landfahrzeug schwimmt auch - es faehrt im Wasser weiter, aber langsamer.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	bool bAmphibious = false;

	// Geschwindigkeit im Wasser als Anteil der Landgeschwindigkeit (nur amphibisch)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.05", ClampMax = "1"))
	float AmphibiousSpeedFactor = 0.25f;

	// Kettenfahrzeug (Z-M3): dreht auf der Stelle (PivotYawRateDegrees), bei grosser Richtungsabweichung erst wenden, dann fahren;
	// walzt Stacheldraht beim Ueberfahren nieder
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	bool bTracked = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "1", EditCondition = "bTracked"))
	float PivotYawRateDegrees = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0", ClampMax = "180", EditCondition = "bTracked"))
	float PivotHeadingDegrees = 45.f;
};

// Flug (P5-M7, Hubschrauber): senkrecht starten/landen, Reiseflughoehe, Drehen auf der Stelle
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleFlightParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0", Units = "Centimeters"))
	float CruiseAltitude = 3000.f;		// ueber Grund

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float ClimbRate = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float DescentRate = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "1"))
	float YawRateDegrees = 45.f;

	// Landeplatz: freie Kreisflaeche mit diesem Radius, Hoehenunterschied hoechstens MaxGroundDeviation
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0", Units = "Centimeters"))
	float LandingRadius = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0", Units = "Centimeters"))
	float MaxGroundDeviation = 100.f;

	// Luftstreitkraefte (C-M1): Drehfluegler koennen schweben und notlanden, Starrfluegler nicht
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	bool bRotaryWing = true;

	// Hoehenstufe beim Erzeugen bzw. ohne Befehl
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	EMilAltitudeBand DefaultBand = EMilAltitudeBand::Low;

	// Zielgroesse fuer die Flugabwehr (A-M12): bestimmt Erfassbarkeit und Treffbarkeit
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	EMilAirTargetSize AirSize = EMilAirTargetSize::Medium;

	// Taeuschkoerper (Flares/Chaff): Saetze und Wahrscheinlichkeit, dass ein Flugkoerper das Ziel verliert
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0"))
	int32 Countermeasures = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0", ClampMax = "1"))
	float CountermeasureChance = 0.5f;

	// Kampfhubschrauber (C-M3): Deckungsflug im Tiefflug, zum Schuss kurz steigen (Pop-up) und wieder absinken
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight")
	bool bPopUpAttack = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "1", Units = "Seconds"))
	float PopUpSeconds = 10.f;

	// Entfernung, bis zu der ein bekanntes Ziel einen Pop-up ausloest
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0", Units = "Centimeters"))
	float PopUpRange = 400000.f;
};

// Drohne (Kapitel C, C-M5): vom Bediener gefuehrt, Verbindung begrenzt die Reichweite
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilDroneParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone")
	bool bIsDrone = false;

	// Reichweite der Verbindung zum Bediener (0 = unbegrenzt, z. B. Satellitenverbindung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone", meta = (ClampMin = "0", Units = "Centimeters"))
	float ControlRange = 200000.f;

	// Einsatzdauer in Minuten (Anzeige; Kraftstoff bildet sie ab)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone", meta = (ClampMin = "0"))
	float EnduranceMinutes = 30.f;

	// Bewaffnung: Munition und Anzahl; bExpendable = die Drohne selbst ist die Waffe (Loitering Munition, FPV)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone")
	TObjectPtr<const class UMilAirMunitionDefinition> Munition;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone", meta = (ClampMin = "0"))
	int32 Rounds = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone")
	bool bExpendable = false;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleFuelParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	float Capacity = 95.f;			// Liter

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	float ConsumptionPerKm = 0.18f;	// Liter je km (Strasse)

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel", meta = (ClampMin = "0"))
	float IdlePerHour = 2.f;		// Liter je Stunde bei laufendem Motor
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleNoiseParams
{
	GENERATED_BODY()

	// Hoerweite mit laufendem Motor im Stand bzw. in Fahrt (Grundwert 300-800 m)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise", meta = (ClampMin = "0", Units = "Centimeters"))
	float Stationary = 30000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise", meta = (ClampMin = "0", Units = "Centimeters"))
	float Moving = 80000.f;
};

// Platzhalter fuer Vorraete und Ausruestung (Logistik in Phase 6)
// Generation einer Schiffsklasse (Entscheidung CONCEPT_SEA.md Paragraph 9 Nr. 7, B-M9): Historische Klassen gibt
// es nicht als eigene Epoche, aber alte Schiffe stehen real noch im Dienst. Die Generation aendert Sensorreichweite
// und Besatzungsstaerke; die Bewaffnung steckt ohnehin in den Waffenstationen der jeweiligen Klasse.
UENUM(BlueprintType)
enum class EMilShipGeneration : uint8
{
	Modern,		// heutige Klasse: volle Sensorreichweite
	ColdWar,	// aelter: kuerzere Reichweite, groessere Besatzung
	Veteran		// reaktiviert: deutlich kuerzere Reichweite, sehr grosse Besatzung, dafuer schwere Geschuetze
};

// Schiffsabwehr (Kapitel B, B-M5): Nahbereichsabwehr und Taeuschkoerper gegen Seezielflugkoerper.
// Beides wirkt als Wahrscheinlichkeit je anfliegendem Flugkoerper - kein eigener Flugkoerperflug.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilShipDefenseParams
{
	GENERATED_BODY()

	// Nahbereichsabwehr (Geschuetz/Flugkoerper kurzer Reichweite): Wahrscheinlichkeit, den Anflug abzuschiessen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0", ClampMax = "1"))
	float CloseInChance = 0.f;

	// Taeuschkoerper (Duesenwolke, Chaff): Wahrscheinlichkeit, den Flugkoerper abzulenken, und Vorrat
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0", ClampMax = "1"))
	float DecoyChance = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0"))
	int32 Decoys = 0;

	// Besatzungsstaerke (Entscheidung Paragraph 10 Nr. 5): zahlenmaessig gefuehrt, nicht als einzelne Soldaten.
	// 0 = so viele wie Sitze.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0"))
	int32 CrewComplement = 0;

	// Radar zur See (B-M5): Erfassungsreichweite fuer Seeziele (0 = keines)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0", Units = "Centimeters"))
	float SurfaceRadarRange = 0.f;

	// Sonar (B-M7): Reichweite unter Wasser - findet Seeminen und spaeter U-Boote (0 = keines)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0", Units = "Centimeters"))
	float SonarRange = 0.f;

	// Hubschrauberdeck (B-M6): Das Schiff kann einen Bordhubschrauber aufnehmen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	bool bHelicopterDeck = false;

	// Generation der Klasse (B-M9)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	EMilShipGeneration Generation = EMilShipGeneration::Modern;

	// Flugdeck (B-M11): So viele Luftfahrzeuge nimmt das Schiff auf (Hubschrauber, Drohnen, leichte Flugzeuge)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0"))
	int32 AircraftBays = 0;

	// Seeminen an Bord (B-M10): Minenleger legen daraus Sperren, Minenjagdboote raeumen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship", meta = (ClampMin = "0"))
	int32 NavalMines = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	bool bMineHunter = false;

	// U-Boot (B-M13): kann tauchen; getaucht nur mit Sonar zu finden
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	bool bSubmarine = false;

	// Wirksame Sensorreichweite nach Generation (B-M9)
	float GenerationFactor() const
	{
		return Generation == EMilShipGeneration::Veteran ? 0.45f : Generation == EMilShipGeneration::ColdWar ? 0.7f : 1.f;
	}
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleCargoParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	float CapacityKg = 0.f;

	// Volumen des Laderaums (m^3, P6-M1); 0 = nur Gewicht begrenzt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	float CapacityM3 = 0.f;

	// (Fahrzeugdeck, siehe unten)
	// Fahrzeugdeck (B-M3): So viele Fahrzeuge nimmt das Schiff mit (0 = keines), jedes hoechstens so schwer.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	int32 VehicleBays = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (ClampMin = "0"))
	float MaxVehicleWeightTons = 0.f;

	// Zulaessige Gueterarten (leer = alle), z. B. Tank-Lkw nur MilSim.Supply.Fuel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo", meta = (Categories = "MilSim.Supply"))
	FGameplayTagContainer AllowedSupplies;

	// Ladung beim Erzeugen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TArray<FMilInventoryItem> InitialCargo;

	bool AllowsSupply(const FGameplayTag& Supply) const { return AllowedSupplies.IsEmpty() || AllowedSupplies.HasTagExact(Supply); }

	// Vorgemerkte Ladeplaetze (Bezeichnungen, noch ohne Wirkung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	TArray<FName> Slots;
};

// Datengetriebene Definition eines Fahrzeugtyps
UCLASS(BlueprintType)
class MILSIMCORE_API UMilVehicleDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	FText DisplayName;

	// Reales Modell (Block E Realdaten): Nation, Bezeichnung, Stand, Typvorlage, Herkunft; leer = generischer Typ
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real")
	FMilRealIdentity Real;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	EMilVehicleCategory Category = EMilVehicleCategory::Land;

	// Rolle (Kapitel A, A-M1): MilSim.VehicleRole.* (Kampfpanzer, Schuetzenpanzer, Radar ...); steuert Darstellung, KI, Gattung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (Categories = "MilSim.VehicleRole"))
	FGameplayTag VehicleRole;

	// Faehigkeiten (A-M1): MilSim.VehicleCapability.* (Ziehen, Anhaenger, Bruecke, Radar, Stoeren ...)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (Categories = "MilSim.VehicleCapability"))
	FGameplayTagContainer Capabilities;

	// Aufbauzeit fuer Geraete (Mast, Radar, Schuessel, Geschuetz in Stellung); 0 = sofort betriebsbereit
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "0", Units = "Seconds"))
	float SetupSeconds = 0.f;

	// Optik-/Antennenmast (Spaehpanzer, Fernmelde): Augenhoehe der Besatzung ueber dem Fahrzeug fuer Sichtpruefungen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "0", Units = "Centimeters"))
	float MastHeight = 0.f;

	// AU-M3 (2026-11-16): Waermebildgeraet der Besatzung (Realdaten-Spalte thermal) - Sicht bei Nacht und Nebel
	// (MilSim::Perception::ConditionFactor). Der Mast wirkt nur im Stand (eingefahren in Fahrt).
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	bool bThermalSight = false;

	// NA-M2: Mehrspektral-Tarnnetz (wirkt auch im Waermebild). PLATZHALTER: noch keine Ausstattung in den Realdaten.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	bool bMultispectralCamo = false;

	bool HasCapability(const FGameplayTag& Capability) const { return Capabilities.HasTag(Capability); }

	// Abmessungen (Laenge X, Breite Y, Hoehe Z) - Trefferkoerper, Darstellung, Formation
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle")
	FVector Dimensions = FVector(490.f, 220.f, 190.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	FMilVehicleMovementParams Movement;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	TArray<FMilSurfaceFactors> Surfaces;

	// Nur Luftfahrzeuge (P5-M7)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	FMilVehicleFlightParams Flight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fuel")
	FMilVehicleFuelParams Fuel;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise")
	FMilVehicleNoiseParams Noise;

	// Sichtweite der Besatzung (Grundwert Fahrzeug 1 000 m) und Signatur als Ziel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception")
	FMilPerceptionParams Perception;

	// Drohne (C-M5): Verbindung, Einsatzdauer, Bewaffnung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drone")
	FMilDroneParams Drone;

	// Lasthaken (C-M7): Tragfaehigkeit der Aussenlast in kg (0 = kein Haken)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flight", meta = (ClampMin = "0", Units = "Kilograms"))
	float SlingLoadCapacityKg = 0.f;

	// Radarflugzeug (C-M8): eigene Radarreichweite; 0 = Wert aus den Projekteinstellungen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0", Units = "Centimeters"))
	float SensorRangeOverride = 0.f;

	// Fuehrungsflugzeug (C-M8): eigene Reichweite des Funkrelais; 0 = Wert aus den Projekteinstellungen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vehicle", meta = (ClampMin = "0", Units = "Centimeters"))
	float RelayRangeOverride = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crew")
	TArray<FMilVehicleSeatDef> Seats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	TArray<FMilVehicleZoneDef> Zones;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	FMilVehicleArmor Armor;

	// Schutzklasse (E-M5, MilSim.VehicleProtection.*) und Schadensfaktor je Waffenkategorie (fehlt = 1,0; 0 = immun)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (Categories = "MilSim.VehicleProtection"))
	FGameplayTag ProtectionClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	TMap<FGameplayTag, float> WeaponClassDamageFactors;

	// Geschuetzt: Wirkung nur, wenn der Durchschlag die Panzerung der getroffenen Seite erreicht
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	bool bArmorRequiresPenetration = false;

	// Totalverlust (E-M6): ein einzelner Treffer mit mindestens diesem Schaden (nach Waffenfaktor) zerstoert das Fahrzeug,
	// z. B. Panzerfaust bzw. Sprengladung gegen einen Jeep; 0 = aus
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	float CatastrophicDamage = 0.f;

	// Gewicht (H-M5): Brueckentraglast
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0"))
	float WeightTons = 5.f;

	// Nebelwurfanlage (Z-M4): bei Beschuss automatisch eine Nebelwand zwischen Fahrzeug und Schuetzen (Salven)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0"))
	int32 SmokeLauncherSalvos = 0;

	float DamageFactorFor(const FGameplayTag& WeaponClass) const
	{
		const float* Factor = WeaponClassDamageFactors.Find(WeaponClass);
		return Factor ? *Factor : 1.f;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	TArray<FMilWeaponStationDef> WeaponStations;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cargo")
	FMilVehicleCargoParams Cargo;

	// Schiff (Kapitel B): Nahbereichsabwehr, Taeuschkoerper, Besatzungsstaerke, Seeradar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ship")
	FMilShipDefenseParams Ship;

	// Erster Sitz mit der Rolle (INDEX_NONE, wenn keiner)
	int32 FindSeat(const FGameplayTag& Role) const;
	int32 CountSeats(const FGameplayTag& Role) const;
	int32 FindZone(const FGameplayTag& Zone) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(PrimaryAssetType, GetFName()); }
};
