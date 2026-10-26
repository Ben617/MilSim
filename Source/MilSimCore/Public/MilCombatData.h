#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "MilIds.h"
#include "MilWeaponDefinition.h"
#include "MilCombatData.generated.h"

// Kampfbezogener Laufzeitzustand je Einheit (spaetere Mass-Fragmente).

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitHealth
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Health = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float MaxHealth = 100.f;

	// MilSim.Condition.{Healthy, Wounded, Incapacitated, Dead}
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.Condition"))
	FGameplayTag Condition;
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitWeaponState
{
	GENERATED_BODY()

	// Patronen je Magazin (tatsaechlicher Bestand, auch teilweise geleerte und leere Magazine)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	TArray<int32> Magazines;

	// Index des eingesetzten Magazins (INDEX_NONE = keins)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 LoadedMagazine = INDEX_NONE;

	// Zeit bis zum naechsten moeglichen Schuss
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float CooldownRemaining = 0.f;

	// > 0 waehrend des Nachladens
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float ReloadRemaining = 0.f;

	// Verbleibende Schuesse im laufenden Feuerstoss
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 BurstShotsRemaining = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bHasWeapon = false;

	bool IsReloading() const { return ReloadRemaining > 0.f; }
	int32 RoundsLoaded() const { return Magazines.IsValidIndex(LoadedMagazine) ? Magazines[LoadedMagazine] : 0; }
};

// Feuerart je Einheit (T-M2)
UENUM(BlueprintType)
enum class EMilFireMode : uint8
{
	Normal,		// Feuerdisziplin nach Einsatzregel
	Suppress,	// Niederhalten
	Neutralize,	// Unterdruecken (Feuerschlag)
};

// Phasen eines Zusatzwaffen-Auftrags (E-M6)
enum class EMilSecondaryPhase : uint8
{
	None,
	Aim,		// Anlegen/Zielen (ReadySeconds), dann Schuss
	Approach,	// Sprengladung: zum Ziel gehen
	Place,		// Sprengladung: legen (PlaceSeconds)
	Withdraw,	// Sprengladung: aus dem Wirkungsradius zuruecklaufen
};

// Zusatzwaffe je Einheit (E-M6): Definition (gemeinsame Werte, wie ein Mass-Const-Shared-Fragment), Bestand, Auftrag
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitSecondary
{
	GENERATED_BODY()

	// Data Asset (von der Einheitendefinition gehalten); nullptr = keine Zusatzwaffe
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MilSim")
	TObjectPtr<const class UMilWeaponDefinition> Weapon;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 Ammo = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Cooldown = 0.f;

	// Laufender Auftrag: Ziel (Ort bzw. Fahrzeug), Phase, Restzeit der Phase
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FVector TargetLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilVehicleId TargetVehicle;

	EMilSecondaryPhase Phase = EMilSecondaryPhase::None;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float PhaseSeconds = 0.f;

	// Steilfeuer (E-M8): Feuerauftrag, Restzeit bis aufgebaut (<= 0 = feuerbereit)
	FMilFireMission Mission;
	float SetupLeft = 0.f;

	bool IsBusy() const { return Phase != EMilSecondaryPhase::None; }
};

// Kampfverhalten je Einheit
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitCombat
{
	GENERATED_BODY()

	// Einsatzregel: MilSim.ROE.{FireAtWill, HoldFire, Aimed}
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim", meta = (Categories = "MilSim.ROE"))
	FGameplayTag ROE;

	// Feuereroeffnungsentfernung aus dem Auftrag (UT-M6); 0 = keine Vorgabe
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float FireAtRangeCm = 0.f;

	// Aktuell bekaempftes Ziel
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilUnitId Target;

	// Befohlenes Ziel (Angriffsbefehl) - wird auch bei "Feuer halten" bekaempft
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilUnitId OrderedTarget;

	// Fahrzeug als Ziel (P5-M5), nur wenn kein Soldat bekaempft wird
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilVehicleId TargetVehicle;

	// Befohlenes Fahrzeugziel (Angriffsbefehl auf ein gegnerisches Fahrzeug) - wird wie ein befohlener Soldat
	// auch bei "Feuer halten" bekaempft und bleibt bestehen, bis das Fahrzeug zerstoert oder der Befehl ersetzt ist
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilVehicleId OrderedTargetVehicle;

	// Zeit bis zur naechsten Zielsuche (gestaffelt)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float SearchCooldown = 0.f;

	// Zustand des einheiteneigenen Zufallsgenerators (reproduzierbare Streuung)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 RandomSeed = 0;

	// Feuerarten (Taktikkapitel T-M2): Niederhalten = anhaltendes Feuer auf das befohlene Ziel bzw. einen Ort (FireLocation,
	// Radius), auch ohne Sicht auf den Gegner; Unterdruecken = Feuerschlag mit erhoehter Kadenz fuer FireModeSeconds
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	EMilFireMode FireMode = EMilFireMode::Normal;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FVector FireLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float FireRadius = 0.f;

	// Unterdruecken: verbleibende Dauer; Niederhalten auf einen Ort: Zeit bis zum naechsten Schuss
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float FireModeSeconds = 0.f;

	// Handgranaten (N-M4): Bestand, Wurfpause
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 Grenades = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float GrenadeCooldown = 0.f;

	// Nebelhandgranaten (Z-M2)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	int32 SmokeGrenades = 0;

	// Nahkampf (N-M5): Gegner, auf den der Soldat einstuermt
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	FMilUnitId CloseCombatTarget;

	// Kapitel Leistung (L-M2): Zahl der Suchen in Folge, in denen nur das bisherige Ziel bestaetigt wurde
	uint8 RetainedSearches = 0;

	// Einsatzregel manuell fuer diesen Soldaten gesetzt (K-M3); sonst gilt die seines Verbandes (Vererbung)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	bool bROEOverride = false;
};
