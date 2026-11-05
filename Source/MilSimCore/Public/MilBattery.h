#pragma once

#include "CoreMinimal.h"
#include "MilBattery.generated.h"

// Batteriesalve (Kapitel KA, KA-M8 / C1). Bisher nahm eine Feueranforderung **ein** Rohr: `RequestFireMission`
// waehlte den naechsten freien Moerser und liess ihn vier Schuss abgeben. Vier Rohre eines Zuges feuerten also
// nur, wenn der Spieler vier Anforderungen stellte, und jedes schoss sich einzeln ein.
//
// Hier entsteht daraus ein Feuerauftrag an die **Batterie**: Das naechste Rohr schiesst sich ein, die uebrigen
// Rohre desselben Verbandes uebernehmen danach die Korrektur und feuern mit Zeitversatz - das Wirkungsschiessen.
// Die Rechnung ist eine reine Funktion (ohne Welt testbar); wer die Rohre sind, entscheidet das Spielmodul.
//
// **Bewusste Vereinfachung:** Die wartenden Rohre starten mit der besten Streuung der Waffe (`MinAdjust`),
// anstatt die vom einschiessenden Rohr tatsaechlich erreichte zu uebernehmen. Begruendung: Der Beobachter gibt
// die Korrektur an die Feuerstellung weiter, und welchen Wert das erste Rohr am Ende seiner Einschussschuss
// erreicht, steht beim Verteilen des Auftrags noch nicht fest.

USTRUCT(BlueprintType)
struct MILSIMCORE_API FMilBatteryParams
{
	GENERATED_BODY()

	// Aus: eine Anforderung nimmt wie bisher nur ein Rohr
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battery")
	bool bEnabled = true;

	// Hoechstens so viele Rohre an einem Auftrag (Deckel gegen ganze Artillerieregimenter auf einen Klick)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battery", meta = (ClampMin = "1"))
	int32 MaxTubes = 6;

	// Zusaetzliche Schuss des einschiessenden Rohrs, bevor die Batterie einfaellt
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battery", meta = (ClampMin = "0"))
	int32 SpotRounds = 2;

	// So lange warten die uebrigen Rohre (Einschiessen und Korrektur an die Feuerstellung)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battery", meta = (ClampMin = "0", Units = "Seconds"))
	float SpotSeconds = 10.f;

	// Zeitversatz zwischen den wartenden Rohren (Salve, nicht alle im selben Augenblick)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Battery", meta = (ClampMin = "0", Units = "Seconds"))
	float SalvoSpacingSeconds = 0.6f;
};

namespace MilSim::Battery
{
	// Auftrag fuer ein einzelnes Rohr
	struct FTubeOrder
	{
		int32 Tube = 0;				// Index in der uebergebenen Reihenfolge der Rohre (0 = einschiessendes Rohr)
		int32 Rounds = 0;			// Schuss fuer dieses Rohr
		float Delay = 0.f;			// so lange wartet es, bevor es den ersten Schuss abgibt
		float InitialAdjust = 1.f;	// Streufaktor beim ersten Schuss (1 = unkorrigiert)
	};

	// Verteilt einen Feuerauftrag auf `Tubes` Rohre (Reihenfolge: das erste ist das naechste/beste am Ziel).
	// `RoundsPerTube` ist der Umfang des Auftrags je Rohr, `MinAdjust` die beste Streuung der Waffe.
	// Deterministisch: dieselben Eingaben ergeben dieselbe Verteilung.
	MILSIMCORE_API void PlanSalvo(int32 Tubes, int32 RoundsPerTube, const FMilBatteryParams& Params, float MinAdjust,
		TArray<FTubeOrder>& OutOrders);
}
