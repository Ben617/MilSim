#pragma once

#include "CoreMinimal.h"
#include "MilCloseCombat.generated.h"

// Kapitel Nahkampf und Erfahrung (N-M4/N-M5): Handgranaten und Nahkampf als reine Funktionen (testbar, reproduzierbar).

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilGrenadeParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (Units = "Centimeters"))
	float Range = 3000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (Units = "Seconds"))
	float FlightSeconds = 1.5f;

	// Voller Schaden bis LethalRadius, danach linear abnehmend bis FragRadius
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (Units = "Centimeters"))
	float LethalRadius = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (Units = "Centimeters"))
	float FragRadius = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade")
	float Damage = 150.f;

	// Unterdrueckung im Splitterradius (abnehmend)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0", ClampMax = "1"))
	float Suppression = 0.8f;

	// Schadensfaktor hinter Deckung (Hindernis zwischen Explosion und Soldat) bzw. liegend
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0", ClampMax = "1"))
	float CoverFactor = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (ClampMin = "0", ClampMax = "1"))
	float ProneFactor = 0.5f;

	// Wurfstreuung: Abweichung je Meter Wurfweite (x Erfahrung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (Units = "Centimeters"))
	float DeviationPerMeter = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade", meta = (Units = "Seconds"))
	float Cooldown = 4.f;

	// Durchschlag der Splitter gegen Koerperschutz (E-M2)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade")
	float FragmentPenetration = 2.f;

	// Wurf (E-M3): Abwurfwinkel im Bogen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Grenade")
	float ThrowAngleDegrees = 40.f;
};

// Trefferzonen (E-M2)
UENUM(BlueprintType)
enum class EMilHitZone : uint8
{
	Head,
	Torso,
	Limbs,
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilHitZoneParams
{
	GENERATED_BODY()

	// Abschaltbar (dann wirkt der Schaden unveraendert)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZones")
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZones")
	float HeadFactor = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZones")
	float TorsoFactor = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZones")
	float LimbsFactor = 0.6f;

	// Nicht durchschlagener Schutz: Restschaden (Prellung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZones", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockedFactor = 0.2f;

	// Durchschlagener Schutz mindert noch um diesen Anteil
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZones", meta = (ClampMin = "0", ClampMax = "1"))
	float PenetratedReduction = 0.2f;
};

UENUM(BlueprintType)
enum class EMilCloseCombatOutcome : uint8
{
	DefenderDown,		// Gegner ausgeschaltet (gebrochene Gegner ergeben sich)
	BothWounded,
	AttackerRepelled,	// Angreifer abgewehrt (unterdrueckt, laesst ab)
	AttackerDown,
};

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilCloseCombatParams
{
	GENERATED_BODY()

	// Automatisch im Einbruch ab dieser Entfernung; Befehl "Nahkampf" bis ChargeDistance
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat", meta = (Units = "Centimeters"))
	float TriggerDistance = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat", meta = (Units = "Centimeters"))
	float ChargeDistance = 3000.f;

	// Aufloesung ab dieser Entfernung
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat", meta = (Units = "Centimeters"))
	float ResolveDistance = 150.f;

	// Haltung des Verteidigers bzw. Angreifers (stehend 1,0)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat")
	float KneelingFactor = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat")
	float ProneFactor = 0.5f;

	// Angriff in Flanke/Ruecken (Winkel zur Blickrichtung des Verteidigers > FlankAngle)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat")
	float FlankBonus = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat")
	float FlankAngle = 100.f;

	// Je weiterem Angreifer auf denselben Gegner
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CloseCombat")
	float OutnumberBonus = 0.5f;
};

namespace MilSim::CloseCombat
{
	// Trefferzone wuerfeln (Haltung: 0 stehend, 1 kniend, 2 liegend; Splitter treffen bevorzugt den Rumpf)
	MILSIMCORE_API EMilHitZone RollHitZone(int32 PostureIndex, bool bFragment, FRandomStream& Random);
	// Schaden nach Zone und Schutz (Helm am Kopf, Weste am Rumpf)
	MILSIMCORE_API float ProtectedDamage(const FMilHitZoneParams& Params, EMilHitZone Zone, float Damage, float Penetration, float Helmet, float Vest);

	// Schaden einer Handgranate in Distance (voll bis LethalRadius, linear bis FragRadius; Deckung/liegend mindern)
	MILSIMCORE_API float GrenadeDamage(const FMilGrenadeParams& Params, float Distance, bool bCovered, bool bProne);
	// Unterdrueckung durch eine Explosion in Distance
	MILSIMCORE_API float GrenadeSuppression(const FMilGrenadeParams& Params, float Distance);

	// Staerke im Nahkampf: Erfahrung x Moral x (1 - Unterdrueckung/2) x Haltung (x Flanke, x Ueberzahl beim Angreifer)
	MILSIMCORE_API float Strength(float Skill, float Morale, float Suppression, float PostureFactor);
	MILSIMCORE_API float AttackerStrength(const FMilCloseCombatParams& Params, float BaseStrength, bool bFlank, int32 Attackers);
	// Flanke: Winkel zwischen Blickrichtung des Verteidigers und Richtung zum Angreifer groesser FlankAngle
	MILSIMCORE_API bool IsFlank(const FMilCloseCombatParams& Params, float DefenderYaw, const FVector& DefenderLocation, const FVector& AttackerLocation);
	// Ausgang (reproduzierbar ueber den Zufallsgenerator): p = A / (A + D); Gegner aus mit 0,8 p, beide verwundet mit 0,2 p,
	// Angreifer abgewehrt mit 0,5 (1 - p), Angreifer aus mit 0,5 (1 - p)
	MILSIMCORE_API EMilCloseCombatOutcome Resolve(float Attacker, float Defender, FRandomStream& Random);
}
