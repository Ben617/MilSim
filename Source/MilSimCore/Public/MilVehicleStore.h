#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilCombatData.h"
#include "MilWeaponDefinition.h"
#include "MilSupply.h"
#include "MilAir.h"
#include "MilVehicleStore.generated.h"

class UMilVehicleDefinition;

// Fahrzeugspeicher (Phase 5, P5-M2): eigener Speicher mit eigener ID (Benutzerentscheidung), gleiches Muster wie
// FMilUnitStore - parallele Arrays je Fragment, stabile IDs, RemoveAtSwap. Definitionen werden vom Besitzer
// (UMilVehicleSubsystem) am Leben gehalten.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilVehicleSpawnParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim", meta = (Categories = "MilSim.Faction"))
	FGameplayTag Faction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FMilOrgId Org;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	float Yaw = 0.f;

	// Anteil gefuellter Tank 0..1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MilSim")
	float FuelFraction = 1.f;
};

struct FMilVehicleIdentity
{
	FMilVehicleId Id;
	FGameplayTag Faction;
	FMilOrgId Org;			// fuehrende Gruppe (personengebunden)
};

struct FMilVehicleTransform
{
	FVector Location = FVector::ZeroVector;
	float Yaw = 0.f;
};

struct FMilVehicleMotion
{
	float Speed = 0.f;			// cm/s entlang der Fahrzeugachse (negativ = rueckwaerts)
	float DesiredSpeed = 0.f;
	TArray<FVector> Waypoints;	// Pfad (P5-M4)
	int32 NextWaypoint = 0;
	// Fernweg (2026-11-10): erster noch nicht gegen das Navmesh gepruefte Wegpunkt; INDEX_NONE = kein Grobweg
	int32 RefinedUpTo = INDEX_NONE;
	// Sekunden, die das Fahrzeug auf einem Grobweg vor Wasser oder Hang steht (danach gibt es den Weg auf)
	float BlockedSeconds = 0.f;
	// Spieltest 2026-11-20: so lange wartet das Fahrzeug schon auf ein Fahrzeug dicht voraus (Abstand, Bruecke)
	float YieldSeconds = 0.f;
	// FK-4: so lange wartet das Fahrzeug schon vor einer Bruecke, deren Traglast mit ihm ueberschritten waere
	float BridgeWaitSeconds = 0.f;
	// Spieltest 2026-11-14: kein Kreisen um ein unerreichbares Ziel - naechster Abstand zum letzten Wegpunkt und Zeit
	// ohne Annaeherung (MilSim::VehicleMovement::StallSeconds)
	float ClosestToGoal = TNumericLimits<float>::Max();
	float StallSeconds = 0.f;
	FVector TargetLocation = FVector::ZeroVector;
	float Altitude = 0.f;		// Luftfahrzeuge: Hoehe ueber Grund (P5-M7)
	bool bAirborne = false;
	EMilAltitudeBand Band = EMilAltitudeBand::Low;	// Luftfahrzeuge (C-M1): befohlene Hoehenstufe
	EMilAltitudeBand BaseBand = EMilAltitudeBand::Low;	// Kampfhubschrauber (C-M3): Stufe vor dem Pop-up
	float PopUpLeft = 0.f;							// Restzeit des Pop-up-Angriffs (0 = im Deckungsflug)
	// Fahrzeugformationen (F-M4): Kolonne - Abstand zum Vorderfahrzeug halten; am Ziel auf FinalYaw ausrichten
	FMilVehicleId FollowVehicle;
	float FollowDistance = 0.f;
	float FinalYaw = 0.f;
	bool bHasFinalYaw = false;
	// Anlanden (B-M2): Das Boot faehrt ans Ufer und setzt dort seine Mitfahrer ab. Beaching ist der Ort an Land,
	// an dem sie aussteigen (die Rampe zeigt dorthin).
	bool bBeaching = false;
	FVector BeachTarget = FVector::ZeroVector;
};

struct FMilVehicleState
{
	float Fuel = 0.f;			// Liter
	bool bEngineOn = false;
	bool bDestroyed = false;
	bool bForcedLanding = false;	// Luftfahrzeug (C-M1): schwer beschaedigt, geht zu Boden und bleibt dort
	bool bAutonomous = false;		// vom System gefuehrt (C-M4: Einsatzflugzeug der Luftunterstuetzung, keine modellierte Besatzung)
	bool bRadarActive = true;		// Radar strahlt (C-M6): abgeschaltet erfasst es nichts, ist aber fuer Anti-Radar-Flugkoerper unsichtbar
	int32 RandomSeed = 0;		// reproduzierbarer Zufall fuer Treffer (P5-M5)
	// Fahrzeugdeck (B-M3): Dieses Fahrzeug wird von einem anderen getragen (Landungsboot, Landungsschiff).
	// Es bewegt sich nicht selbst, steht auf dem Traeger und ist nicht beschiessbar, bis es ueber die Rampe faehrt.
	FMilVehicleId Carrier;
	// Kapitel TA (TA-M2): Tarnen - Sekunden Tarnarbeit im Stand und ob gerade getarnt wird (Befehl "Tarnen")
	float CamoSeconds = 0.f;
	bool bCamouflaging = false;
	// Kapitel NA (NA-M2): Waermesignatur 0 kalt bis 1 heiss (MilSim::Perception::StepHeat)
	float Heat = 0.f;
	// NA-M4: mit Licht (Befehl "Licht an/aus") - nachts schneller, aber weithin sichtbar; Vorgabe ohne Licht
	bool bLightsOn = false;
};

struct FMilWeaponStationState
{
	float Yaw = 0.f;			// relativ zur Fahrzeugfront
	float Pitch = 0.f;			// Rohrerhoehung in Grad (Steilfeuer richtet sich aus, Spieltest 2026-11-13)
	TArray<int32, TInlineAllocator<3>> Rounds; // je Munitionssorte der Definition
	int32 SelectedAmmo = 0;
	// Waffe (P5-M5): Werte der Stationswaffe, Zyklus (Feuerstoss, Abklingzeit, Nachladen), Ziel
	FMilWeaponStats Stats;
	FMilUnitWeaponState Weapon;
	FMilUnitId TargetUnit;
	FMilVehicleId TargetVehicle;
	float SearchCooldown = 0.f;
	int32 RandomSeed = 0;
	int32 ShotsFired = 0;
	FMilFireMission Mission;	// Geschuetz (E-M8): Feuerauftrag
};

struct FMilVehicleRuntime
{
	TArray<FMilUnitId, TInlineAllocator<10>> Seats;					// Besetzung je Sitz (ungueltig = frei)
	TArray<float, TInlineAllocator<6>> ZoneHealth;					// je Schadensbereich der Definition
	TArray<FMilWeaponStationState, TInlineAllocator<2>> Stations;	// je Waffenstation der Definition
	FMilInventory Cargo;											// Laderaum (P6-M1)
	int32 SmokeSalvosUsed = 0;										// Nebelwurfanlage (Z-M4)
	int32 Countermeasures = 0;										// Taeuschkoerper (C-M1): Restsaetze, beim Erzeugen gesetzt
};

struct MILSIMCORE_API FMilVehicleStore
{
	FMilVehicleId Add(const UMilVehicleDefinition& Definition, const FMilVehicleSpawnParams& Params);
	bool Remove(FMilVehicleId Id);
	void Reset();

	// Speichern/Laden (SL-M1): Fahrzeug mit seiner alten Kennung wiederherstellen. Der Fahrzeugspeicher ist kein
	// reflektierter Datentyp, deshalb schreibt der Spielstand seine Felder einzeln und gibt sie hier zurueck.
	FMilVehicleId AddLoaded(const UMilVehicleDefinition& Definition, const FMilVehicleIdentity& Identity,
		const FMilVehicleTransform& Transform, const FMilVehicleMotion& Motion, const FMilVehicleState& State,
		const FMilVehicleRuntime& Runtime);

	int32 Num() const { return Identities.Num(); }
	int32 IndexOf(FMilVehicleId Id) const;
	bool Contains(FMilVehicleId Id) const { return IdToIndex.Contains(Id); }

	// Zugriff per ID (nullptr, wenn unbekannt). Zeiger nur kurzfristig verwenden: Add/Remove invalidieren sie.
	const UMilVehicleDefinition* FindDefinition(FMilVehicleId Id) const;
	const FMilVehicleIdentity* FindIdentity(FMilVehicleId Id) const;
	const FMilVehicleTransform* FindTransform(FMilVehicleId Id) const;
	FMilVehicleTransform* FindTransformMutable(FMilVehicleId Id);
	const FMilVehicleMotion* FindMotion(FMilVehicleId Id) const;
	FMilVehicleMotion* FindMotionMutable(FMilVehicleId Id);
	const FMilVehicleState* FindState(FMilVehicleId Id) const;
	FMilVehicleState* FindStateMutable(FMilVehicleId Id);
	const FMilVehicleRuntime* FindRuntime(FMilVehicleId Id) const;
	FMilVehicleRuntime* FindRuntimeMutable(FMilVehicleId Id);

	TConstArrayView<const UMilVehicleDefinition*> GetDefinitions() const { return Definitions; }
	TConstArrayView<FMilVehicleIdentity> GetIdentities() const { return Identities; }
	TConstArrayView<FMilVehicleTransform> GetTransforms() const { return Transforms; }
	TArrayView<FMilVehicleTransform> GetTransformsMutable() { return Transforms; }
	TConstArrayView<FMilVehicleTransform> GetPreviousTransforms() const { return PreviousTransforms; }
	TConstArrayView<FMilVehicleMotion> GetMotions() const { return Motions; }
	TArrayView<FMilVehicleMotion> GetMotionsMutable() { return Motions; }
	TConstArrayView<FMilVehicleState> GetStates() const { return States; }
	TArrayView<FMilVehicleState> GetStatesMutable() { return States; }
	TConstArrayView<FMilVehicleRuntime> GetRuntimes() const { return Runtimes; }
	TArrayView<FMilVehicleRuntime> GetRuntimesMutable() { return Runtimes; }

	// Vor jedem Simulationsschritt: Ausgangslage fuer die Interpolation der Darstellung
	void CapturePreviousTransforms() { PreviousTransforms = Transforms; }

	// Besatzung
	int32 FindSeatOf(FMilVehicleId Vehicle, FMilUnitId Unit) const;
	int32 CountOccupants(FMilVehicleId Vehicle) const;

	void SetOrg(FMilVehicleId Id, FMilOrgId Org);

private:
	TArray<FMilVehicleIdentity> Identities;
	TArray<const UMilVehicleDefinition*> Definitions;
	TArray<FMilVehicleTransform> Transforms;
	TArray<FMilVehicleTransform> PreviousTransforms;
	TArray<FMilVehicleMotion> Motions;
	TArray<FMilVehicleState> States;
	TArray<FMilVehicleRuntime> Runtimes;
	TMap<FMilVehicleId, int32> IdToIndex;
	FMilIdAllocator IdAllocator;
};
