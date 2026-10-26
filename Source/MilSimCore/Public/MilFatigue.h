#pragma once

#include "CoreMinimal.h"
#include "MilFatigue.generated.h"

// Erschoepfung (Kapitel UT, UT-M4). Entscheidung des Benutzers (2026-10-26): **zunaechst nur ein Wert**, der
// bei Anstrengung steigt und in Ruhe sinkt. Rast, Verpflegung und Schlaf bleiben aussen vor.
//
// Sie wirkt auf das Tempo (ein erschoepfter Soldat wird langsamer) und auf die Treffsicherheit (die Waffe
// liegt weniger ruhig). Was ihn anstrengt: Tempo, Gelaende, Steigung und Haltung - Kriechen kostet mehr als
// Gehen, Berg auf mehr als eben.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilUnitFatigue
{
	GENERATED_BODY()

	// 0 = ausgeruht, 1 = am Ende
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, SaveGame, Category = "MilSim")
	float Value = 0.f;
};

// Werte je Einheitentyp (Teil von FMilUnitStats). PLATZHALTER-Werte, im Spieltest zu pruefen.
USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilFatigueParams
{
	GENERATED_BODY()

	// Zuwachs je Sekunde bei Marschgeschwindigkeit (gehend, eben, fester Boden)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0"))
	float PerSecondWalking = 0.002f;

	// Zuwachs je Sekunde im Laufschritt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0"))
	float PerSecondRunning = 0.012f;

	// Abbau je Sekunde im Stehen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0"))
	float RecoveryPerSecond = 0.01f;

	// Zuschlag je Grad Steigung (nur bergauf)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0"))
	float PerDegreeSlope = 0.0015f;

	// Faktor auf den Zuwachs beim Kriechen bzw. gebueckt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "1"))
	float ProneFactor = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "1"))
	float KneelingFactor = 1.6f;

	// Hoechster Abzug auf das Tempo bei voller Erschoepfung (0,35 = bis zu 35 % langsamer)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0", ClampMax = "0.9"))
	float MaxSpeedPenalty = 0.35f;

	// Hoechster Zuschlag auf die Streuung bei voller Erschoepfung (0,8 = bis zu 80 % mehr)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MilSim", meta = (ClampMin = "0"))
	float MaxDispersionPenalty = 0.8f;
};

namespace MilSim::Fatigue
{
	// Zuwachs bzw. Abbau in einem Schritt. Speed/FastSpeed = Anteil der schnellen Marschgeschwindigkeit
	// (0 = steht), SlopeDegrees nur bergauf, PostureFactor aus der Haltung.
	MILSIMCORE_API float Delta(const FMilFatigueParams& Params, float SpeedFraction, float SlopeDegrees,
		float PostureFactor, float StepSeconds);

	// Faktor auf das Tempo (1 = ausgeruht)
	MILSIMCORE_API float SpeedFactor(const FMilUnitFatigue& Fatigue, const FMilFatigueParams& Params);

	// Faktor auf die Streuung (1 = ausgeruht)
	MILSIMCORE_API float DispersionFactor(const FMilUnitFatigue& Fatigue, const FMilFatigueParams& Params);
}
