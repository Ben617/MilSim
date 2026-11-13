#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "MilAir.h"
#include "MilRealData.h"
#include "MilWeaponDefinition.generated.h"

// Simulationswerte einer Waffe (spaeter Mass-Const-Shared-Fragment).
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilWeaponStats
{
	GENERATED_BODY()

	// Munitionsart (MilSim.Ammo.*), bestimmt kompatible Magazine
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (Categories = "MilSim.Ammo"))
	FGameplayTag AmmoType;

	// Entfernung, bis zu der gezielt bekaempft wird
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Centimeters"))
	float EffectiveRange = 30000.f;

	// Groesste Schussentfernung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Centimeters"))
	float MaxRange = 60000.f;

	// Streuung (halber Kegelwinkel) unter Grundbedingungen; Haltung/Bewegung wirken spaeter als Faktor
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Degrees"))
	float DispersionDegrees = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	float RoundsPerMinute = 600.f;

	// Schuss pro Feuerstoss (1 = Einzelfeuer)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 BurstLength = 3;

	// Pause zwischen Feuerstoessen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Seconds"))
	float BurstPauseSeconds = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0"))
	float Damage = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 MagazineCapacity = 30;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Seconds"))
	float ReloadSeconds = 2.5f;

	// Ab dieser Entfernung wird ein Geschoss mit Flugzeit simuliert, darunter Sofortstrahl
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", Units = "Centimeters"))
	float ProjectileThresholdDistance = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1", Units = "CentimetersPerSecond"))
	float MuzzleVelocity = 90000.f;

	// Hoerweite eines Schusses (P5-M1): Gegner im Umkreis erhalten einen ungefaehren Kontakt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Perception", meta = (ClampMin = "0", Units = "Centimeters"))
	float ShotNoiseRange = 50000.f;

	// Durchschlag gegen Fahrzeugpanzerung (P5-M5, abstrahiert, mm); Munitionssorten einer Waffenstation ersetzen ihn
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ballistics", meta = (ClampMin = "0"))
	float Penetration = 5.f;

	// Waffenkategorie (E-M5, MilSim.WeaponClass.*): bestimmt u. a. den Schadensfaktor gegen Fahrzeuge; leer = Gewehr
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ballistics", meta = (Categories = "MilSim.WeaponClass"))
	FGameplayTag WeaponClass;

	// Lenkflugkoerper (A-M4): gelenktes Geschoss mit GuidedSpeed; nur Fahrzeuge als Ziel; Drahtlenkung (Schuetze braucht Sicht und
	// darf nicht niedergehalten sein, Nebel bricht die Lenkung) oder Feuern und Vergessen; Mindestschussweite MinRange
	// Luftziele (C-M1): bis zu welcher Hoehenstufe die Waffe wirkt (None = gar nicht)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	EMilAirReach AirReach = EMilAirReach::None;

	// Drohnenabwehr (A-M12): Kleinzielradar bzw. Luftsprenggeschoss - die Waffe trifft auch kleine, langsame Luftziele
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	bool bSmallTargetCapable = false;

	// Flugabwehr in der Hand des Soldaten (Kapitel KA, KA-M8 / C3): Luftziele zuerst bzw. nur Luftziele.
	// Fuer Waffenstationen von Fahrzeugen gibt es das seit A-M7 (`bPreferAir`/`bAirOnly` am Stationsdatensatz);
	// die Zielsuche der Soldaten kannte es nicht - ein Schuetze mit tragbarem Flugabwehr-Flugkoerper nahm die
	// naechste Infanterie ins Visier und liess den Hubschrauber ueber sich hinwegfliegen.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	bool bPreferAirTargets = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	bool bAirTargetsOnly = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Guided")
	bool bGuided = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Guided", meta = (ClampMin = "100", Units = "CentimetersPerSecond", EditCondition = "bGuided"))
	float GuidedSpeed = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Guided", meta = (EditCondition = "bGuided"))
	bool bFireAndForget = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon|Guided", meta = (ClampMin = "0", Units = "Centimeters", EditCondition = "bGuided"))
	float MinRange = 0.f;

	// Unterdrueckung durch Beinahetreffer (E-M7): Faktor, z. B. MG 2,0
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0"))
	float SuppressionFactor = 1.f;

	// Zielwahl (E-M7): Gegner mit diesen Rollen werden bevorzugt (Entfernung zaehlt nur mit PreferredTargetFactor),
	// z. B. Praezisionsgewehr gegen Fuehrer und MG-Schuetzen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (Categories = "MilSim.Role"))
	FGameplayTagContainer PreferredTargetRoles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "0", ClampMax = "1"))
	float PreferredTargetFactor = 0.3f;

	float GetShotInterval() const { return 60.f / FMath::Max(1.f, RoundsPerMinute); }
};

// Wirkung einer Zusatzwaffe (E-M6)
UENUM(BlueprintType)
enum class EMilSecondaryEffect : uint8
{
	None,
	Fragmentation,	// Spreng-/Splittergeschoss (Granatpistole): Wirkung im Radius wie eine Handgranate
	ShapedCharge,	// Hohlladung (Panzerfaust): Volltreffer auf ein Fahrzeug mit hohem Durchschlag, kleiner Radius
	Flare,			// Leuchtkugel: brennt ueber dem Ziel; Gegner im Umkreis gelten als gesehen
	Signal,			// Signal: markiert einen Ort (Feueranforderung spaeter, E-M8)
	Demolition,		// Sprengladung (Pionier): an das Ziel bringen, legen, Zeitzuender
};

// Werte einer Zusatzwaffe (E-M6); Reichweite, Streuung, Muendungsgeschwindigkeit, Schaden (Volltreffer), Durchschlag
// und Waffenkategorie kommen aus FMilWeaponStats. PLATZHALTER-Werte.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilSecondaryWeaponParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary")
	EMilSecondaryEffect Effect = EMilSecondaryEffect::None;

	// Steile Flugbahn (Bogen), sonst flach
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary")
	bool bHighArc = false;

	// Sprengwirkung: voller Schaden bis LethalRadius, linear bis BlastRadius
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Centimeters"))
	float BlastRadius = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Centimeters"))
	float LethalRadius = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0"))
	float BlastDamage = 80.f;

	// Durchschlag der Splitter gegen Koerperschutz
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0"))
	float FragmentPenetration = 2.f;

	// Leuchtkugel/Signal: Dauer und Wirkungsradius; die Leuchtkugel brennt in FlareHeight ueber dem Ziel
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Seconds"))
	float EffectSeconds = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Centimeters"))
	float EffectRadius = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Centimeters"))
	float FlareHeight = 5000.f;

	// Sprengladung: Zeit zum Legen, Zeitzuender
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Seconds"))
	float PlaceSeconds = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Seconds"))
	float FuseSeconds = 8.f;

	// Anlegen/Zielen vor dem Schuss, Pause danach
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Seconds"))
	float ReadySeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary", meta = (ClampMin = "0", Units = "Seconds"))
	float Cooldown = 4.f;

	// Selbststaendiger Einsatz nach Lage (Panzerfaust gegen Fahrzeuge, Granatpistole gegen Gegner in Deckung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Secondary")
	bool bAutoUse = true;

	// Steilfeuer auf Feueranforderung (E-M8: Moerser, Geschuetz): Schuss je Auftrag, Mindestschussweite
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport")
	bool bIndirect = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "1"))
	int32 FireMissionRounds = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "0", Units = "Centimeters"))
	float MinRange = 0.f;

	// Aufbau: so lange stillstehen, bevor geschossen werden kann (Bewegung baut ab)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "0", Units = "Seconds"))
	float SetupSeconds = 0.f;

	// Bedienung: so viele handlungsfaehige Soldaten mit CrewAbility im eigenen Trupp in der Naehe (inkl. Schuetze)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "1"))
	int32 RequiredCrew = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (Categories = "MilSim.Ability"))
	FGameplayTag CrewAbility;

	// Feueranforderung ohne Funker nur aus Ruf-/Sichtweite der Waffe
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "0", Units = "Centimeters"))
	float CallRange = 30000.f;

	// Einschiessen: Streuung je Schuss auf dasselbe Ziel x AdjustPerRound bis MinAdjust; beobachtet (Signal) x ObservedFactor
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "0", ClampMax = "1"))
	float AdjustPerRound = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "0", ClampMax = "1"))
	float MinAdjust = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "FireSupport", meta = (ClampMin = "0", ClampMax = "1"))
	float ObservedFactor = 0.5f;
};

// Feuerauftrag (E-M8): Ziel, verbleibende Schuss, Einschiessen
struct FMilFireMission
{
	FVector Target = FVector::ZeroVector;
	FVector LastTarget = FVector(TNumericLimits<float>::Max());
	int32 RoundsLeft = 0;
	int32 RoundsTotal = 0;	// Schuss im Auftrag (Anzeige der Lage, Spieltest 2026-11-13)
	float AdjustFactor = 1.f;
	bool bSmoke = false;	// Z-M2: Nebelgeschosse statt Spreng
	// Batteriesalve (KA-M8): So lange wartet dieses Rohr noch, bevor es den ersten Schuss abgibt - das
	// einschiessende Rohr beginnt sofort, die uebrigen fallen nach der Korrektur mit Zeitversatz ein.
	float DelayLeft = 0.f;
	bool IsActive() const { return RoundsLeft > 0; }
	bool IsWaiting() const { return DelayLeft > 0.f; }

	// Neues Ziel: Einschiessen beginnt von vorn, ausser das Ziel liegt nahe am letzten.
	// `InitialAdjust` (KA-M8) setzt den Streufaktor fuer die Rohre, die die Korrektur des einschiessenden
	// Rohrs uebernehmen; `Delay` ihren Zeitversatz.
	void Assign(const FVector& InTarget, int32 Rounds, float KeepRadius = 5000.f, float InitialAdjust = -1.f,
		float Delay = 0.f)
	{
		if (FVector::DistSquared2D(InTarget, LastTarget) > FMath::Square(KeepRadius))
		{
			AdjustFactor = 1.f;
		}
		if (InitialAdjust >= 0.f)
		{
			AdjustFactor = InitialAdjust;
		}
		Target = InTarget;
		LastTarget = InTarget;
		RoundsLeft = Rounds;
		RoundsTotal = Rounds;
		DelayLeft = Delay;
	}
};

// Datengetriebene Waffe. Generische Typen tragen PLATZHALTER-Werte; reale Modelle (Kennung `Real`) erben von ihnen.
UCLASS(BlueprintType)
class MILSIMCORE_API UMilWeaponDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static const FPrimaryAssetType PrimaryAssetType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FText DisplayName;

	// Reales Modell (Block E Realdaten): Nation, Bezeichnung, Stand, Typvorlage, Herkunft; leer = generischer Typ
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Real")
	FMilRealIdentity Real;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FMilWeaponStats Stats;

	// Nur fuer Zusatzwaffen (E-M6): Wirkung und Einsatz
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	FMilSecondaryWeaponParams Secondary;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
